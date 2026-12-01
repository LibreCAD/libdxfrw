#ifndef DX_SYMBOL_OUTPUT_H
#define DX_SYMBOL_OUTPUT_H

// Internal observations of the exact staged TABLES body. These prove primary
// record identity and scope only, never full symbol-table semantics.
#include "dxf_staged_output.h"
#include "dxf_symbol_name_key.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace dx_symbol_output {

enum class Kind { Other, Layer, AppId, LineType };
inline Kind kind(std::string_view name) noexcept {
    return name == "LAYER" ? Kind::Layer : name == "APPID" ? Kind::AppId
        : name == "LTYPE" ? Kind::LineType : Kind::Other;
}

enum class LayerReferenceFields { None, Material, MaterialAndPlotStyle };

struct LayerReferences {
    std::uint32_t handle{0u}, material{0u}, plotStyle{0u};
    bool hasMaterial{false}, hasPlotStyle{false};
};

inline bool readLayerReference(LayerReferences& row, int code, std::string_view text) {
    const bool material = code == 347;
    bool& present = material ? row.hasMaterial : row.hasPlotStyle;
    std::uint32_t& target = material ? row.material : row.plotStyle;
    if (present || text.empty() || text.size() > (material ? 16u : 8u)) return false;
    present = true;
    for (const unsigned char c : text) {
        const unsigned digit = c >= '0' && c <= '9' ? c - '0'
            : c >= 'A' && c <= 'F' ? c - 'A' + 10u
            : c >= 'a' && c <= 'f' ? c - 'a' + 10u : 16u;
        if (digit > 15u || target > (UINT32_MAX - digit) / 16u) return false;
        target = target * 16u + digit;
    }
    return true;
}

struct NameRecord {
    Kind type{Kind::Other};
    std::uint32_t handle{0}, owner{0}, tableHandle{0};
    std::uint32_t tableDictionaryHandle{0};
    std::string name;
    bool qualified{false};
    LayerReferences layerReferences;
};

struct LineTypeTargetBinding {
    std::uint32_t sourceHandle{0u};
    std::uint32_t emittedHandle{0u};
    std::string outputName;
};

struct Limits {
    std::size_t records{1000000u};
    std::size_t physicalRecords{4u * 1024u * 1024u};
    std::size_t nameWireBytes{1024u * 1024u};
    std::size_t nameBytes{512u * 1024u};
};

// The visitor runs before another row is decoded. It must copy/charge any
// values it retains; neither a section-sized copy nor a row inventory is made.
// A false result invalidates ALL tentative observations made by this call.
// All known kinds reach the visitor; select an explicit kind rather than
// interpreting every non-Layer row as AppId. LineType is name/scope evidence,
// not a qualification of its dash pattern or recursive dependencies.
template <class Visitor> bool inspect(
        const dxfRW::DxfTablesWriteView& view, Visitor&& visit,
        Limits limits = {}, LayerReferenceFields layerFields = LayerReferenceFields::None) {
    if ((layerFields != LayerReferenceFields::None
         && view.bytes.size() > 4u * DRW::kMaxDxfBinaryPayloadBytes)
        || view.bytes.size() > static_cast<std::size_t>((std::numeric_limits<std::streamoff>::max)())) return false;
    dx_standard_output::InputBuffer buffer(view.bytes);
    std::istream input(&buffer);
    auto budget = std::make_shared<DxfReadRetainedBudget>(DRW::kMaxDxfBinaryPayloadBytes);
    auto reader = dx_standard_output::readerFor(input, view, budget);
    if (!reader) return false;
    reader->setRecordBudget(limits.physicalRecords);
    enum class Mode { None, Header, Row, End } mode{Mode::None};
    std::string tableName;
    NameRecord row;
    unsigned names = 0u, handles = 0u, owners = 0u, subclasses = 0u;
    unsigned capacity = 0u, flags = 0u, depth = 0u;
    std::size_t records = 0u;
    std::uint32_t tableHandle = 0u, tableDictionaryHandle = 0u;
    std::uint32_t handle = 0u, owner = 0u;
    unsigned tableDictionaryHandles = 0u;
    bool active = false, valid = true, xdata = false, tableQualified = false;
    bool inLayerTableXDictionary = false, inLayerSubclass = false;
    bool sawLayer = false, sawAppId = false, sawLineType = false;
    const auto finish = [&]() {
        if (depth != 0u) return false;
        if (mode == Mode::Header) {
            if (names != 1u || tableName.empty()) return false;
            if (tableDictionaryHandles > 1u
                || (tableDictionaryHandles == 1u
                    && tableDictionaryHandle == 0u)) valid = false;
            const auto type = kind(tableName);
            if ((type == Kind::Layer && sawLayer) || (type == Kind::AppId && sawAppId)
                || (type == Kind::LineType && sawLineType)) return false;
            sawLayer = sawLayer || type == Kind::Layer;
            sawAppId = sawAppId || type == Kind::AppId;
            sawLineType = sawLineType || type == Kind::LineType;
            tableHandle = handle;
            const bool hasOwner = type == Kind::LineType ? view.version >= DRW::AC1014
                : view.version > DRW::AC1014;
            tableQualified = valid && handles == 1u && handle != 0u
                && subclasses == 1u && capacity == 1u
                && owners == (hasOwner ? 1u : 0u) && owner == 0u;
        } else if (mode == Mode::Row && row.type != Kind::Other) {
            row.handle = handle; row.owner = owner; row.tableHandle = tableHandle;
            row.tableDictionaryHandle = tableDictionaryHandle;
            row.layerReferences.handle = handle;
            const bool hasOwner = row.type == Kind::Layer || row.type == Kind::LineType
                || view.version > DRW::AC1014;
            row.qualified = tableQualified && valid && handles == 1u && handle != 0u
                && names == 1u && !row.name.empty() && subclasses == 2u && flags == 1u
                && owners == (hasOwner ? 1u : 0u)
                && (hasOwner ? owner == tableHandle : owner == 0u);
            if (!visit(static_cast<const NameRecord&>(row))) return false;
        }
        return true;
    };
    while (buffer.position() < view.bytes.size()) {
        int code = 0;
        if (!reader->readRec(&code)) return false;
        if (code == 0) {
            if (!finish() || records >= limits.records) return false;
            ++records;
            const auto name = reader->getStringView();
            if (name == "TABLE") {
                if (active) return false;
                active = true; mode = Mode::Header; tableName.clear(); tableQualified = false;
                tableDictionaryHandle = 0u; tableDictionaryHandles = 0u;
                inLayerTableXDictionary = false;
            } else if (name == "ENDTAB") {
                if (!active) return false;
                active = false; mode = Mode::End;
            } else {
                if (!active || tableName.empty() || name != tableName) return false;
                mode = Mode::Row;
            }
            row = {}; row.type = kind(tableName);
            names = handles = owners = subclasses = capacity = flags = depth = 0u;
            handle = owner = 0u; valid = true; xdata = false; inLayerSubclass = false;
            continue;
        }
        if (mode != Mode::Header && mode != Mode::Row) return false;
        const bool inspectLayer = mode == Mode::Row && row.type == Kind::Layer
            && layerFields != LayerReferenceFields::None;
        // Application metadata cannot spoof the primary name/identity/owner.
        if (code == 102) {
            const auto marker = reader->getStringView();
            if (!marker.empty() && marker.front() == '{') {
                if (depth >= 32u) return false;
                if (mode == Mode::Header && tableName == "LAYER"
                    && depth == 0u && marker == "{ACAD_XDICTIONARY") {
                    if (inLayerTableXDictionary) valid = false;
                    inLayerTableXDictionary = true;
                }
                ++depth;
            } else if (marker == "}" && depth != 0u) {
                if (depth == 1u && inLayerTableXDictionary)
                    inLayerTableXDictionary = false;
                --depth;
            }
            else return false;
            continue;
        }
        if (depth != 0u) {
            if (mode == Mode::Header && tableName == "LAYER"
                && inLayerTableXDictionary && code == 360) {
                if (++tableDictionaryHandles != 1u
                    || !reader->isValidHandleString()) valid = false;
                else tableDictionaryHandle = reader->getHandleString();
            }
            continue;
        }
        if (code == 1001 || (inspectLayer && code >= 1000)) xdata = true;
        if (xdata) {
            if (code < 1000) {
                if (inspectLayer) return false;
                valid = false;
            }
            continue;
        }
        if (code == 2) {
            if (++names != 1u) { valid = false; continue; }
            if (mode == Mode::Header) {
                const auto name = reader->getStringView();
                if (name.empty() || name.size() > 128u) return false;
                tableName.assign(name);
            } else if (row.type != Kind::Other) {
                if (subclasses != 2u) valid = false;
                if (reader->getStringView().size() > limits.nameWireBytes) return false;
                const auto before = reader->textReadObservations().issueDecodeCalls;
                row.name = reader->getUtf8String();
                const auto after = reader->textReadObservations();
                if (row.name.size() > limits.nameBytes) return false;
                if (after.counterSaturated || after.issueDecodeCalls != before) valid = false;
                const auto selection = reader->declaredCodePageSelection().kind;
                if (view.version < DRW::AC1021 && selection != DRW_CodePageKind::Canonical
                    && selection != DRW_CodePageKind::ExactAlias) valid = false;
            }
        } else if (code == 5) {
            if (++handles != 1u || !reader->isValidHandleString()
                || (inspectLayer && subclasses != 0u)) valid = false;
            else handle = reader->getHandleString();
        } else if (code == 330) {
            // The self handle and owning 330 belong to the common symbol
            // entry. Application-group handles were consumed above.
            if (++owners != 1u || !reader->isValidHandleString()
                || (inspectLayer && subclasses != 0u)) valid = false;
            else owner = reader->getHandleString();
        } else if (code == 100) {
            ++subclasses;
            const auto marker = reader->getStringView();
            inLayerSubclass = inspectLayer && marker == "AcDbLayerTableRecord";
            if (mode == Mode::Header) {
                if (subclasses != 1u || marker != "AcDbSymbolTable") valid = false;
            } else if (row.type != Kind::Other) {
                if ((subclasses == 1u && marker != "AcDbSymbolTableRecord")
                    || (subclasses == 2u && marker != (row.type == Kind::Layer
                        ? "AcDbLayerTableRecord" : row.type == Kind::AppId
                            ? "AcDbRegAppTableRecord" : "AcDbLinetypeTableRecord"))
                    || subclasses > 2u) valid = false;
            }
        } else if (inspectLayer && (code == 347 || (code == 390
                   && layerFields == LayerReferenceFields::MaterialAndPlotStyle))) {
            if (!inLayerSubclass || !readLayerReference(row.layerReferences, code,
                                                        reader->getStringView())) return false;
        } else if (code == 70) {
            if (mode == Mode::Header) {
                if (++capacity != 1u || reader->getInt32() < 0) valid = false;
            } else if (++flags != 1u) valid = false;
        }
    }
    return records != 0u && !active && mode == Mode::End && finish()
        && !budget->exceeded() && !reader->recordBudgetExceeded();
}

// Bind every expected source LTYPE to exactly one serialized LTYPE row. The
// caller supplies handles from the writer's source-target registry; this
// routine checks the staged row handle, spelling, table and owner against the
// actual TABLES body. It makes no claim about dash-pattern semantics.
inline bool inspectLineTypeTargetBindings(
        const dxfRW::DxfTablesWriteView& view,
        const std::vector<LineTypeTargetBinding>& expected,
        Limits limits = {}) {
    if (expected.size() > limits.records)
        return false;
    try {
        std::unordered_map<std::uint32_t, const LineTypeTargetBinding*> byHandle;
        std::unordered_set<std::uint32_t> sourceHandles;
        std::unordered_set<std::string> expectedNames;
        byHandle.reserve(expected.size());
        sourceHandles.reserve(expected.size());
        expectedNames.reserve(expected.size());
        for (const LineTypeTargetBinding& target : expected) {
            std::string key;
            if (target.sourceHandle == 0u
                || target.sourceHandle == DRW::NoHandle
                || target.emittedHandle == 0u
                || target.emittedHandle == DRW::NoHandle
                || target.outputName.empty()
                || !sourceHandles.insert(target.sourceHandle).second
                || !nameKey(target.outputName, key)
                || !expectedNames.insert(key).second
                || !byHandle.emplace(target.emittedHandle, &target).second)
                return false;
        }

        std::unordered_set<std::uint32_t> observedHandles;
        std::unordered_set<std::string> observedNames;
        observedHandles.reserve(expected.size());
        observedNames.reserve(expected.size());
        std::size_t observedRows = 0u;
        const bool scanned = inspect(view, [&](const NameRecord& row) {
            if (row.type != Kind::LineType)
                return true;
            if (++observedRows > expected.size())
                return false;
            const auto target = byHandle.find(row.handle);
            std::string key;
            if (target == byHandle.end()
                || !nameKey(row.name, key)
                || row.name != target->second->outputName
                || !observedNames.insert(key).second
                || !observedHandles.insert(row.handle).second
                || !row.qualified || row.tableHandle != 0x5u
                || row.owner != (view.version >= DRW::AC1014 ? 0x5u : 0u))
                return false;
            return true;
        }, limits);
        return scanned && observedRows == expected.size()
            && observedHandles.size() == expected.size()
            && observedNames.size() == expected.size();
    } catch (...) {
        return false;
    }
}

// The visitor sees only physical group-347/390 values in LAYER subclass
// scope. This observes staged fields; it does not prove target closure.
template<class Visitor> bool inspectLayerReferences(
        const dxfRW::DxfTablesWriteView& view, bool inspectPlot, Visitor&& visit) {
    return dx_standard_output::inspectSelected(view,
        [](std::string_view name,std::uint32_t){return name=="LAYER";},
        [&](const auto& shape,std::string_view body) {
            dx_standard_output::RecordCursor cursor(body,view);
            dx_standard_output::RecordCursor::Token token;
            LayerReferences row;row.handle=shape.handle;
            unsigned depth=0u;bool layer=false,xdata=false;
            while(!cursor.done()) {
                if(!cursor.next(token))return false;
                if(token.code==102) {
                    if(token.text=="}"){if(!depth)return false;--depth;}
                    else if(!token.text.empty()&&token.text.front()=='{') {
                        if(++depth>DRW::kMaxDxfApplicationGroupNesting)return false;
                    } else return false;
                    continue;
                }
                if(depth)continue;
                if(token.code>=1000){xdata=true;continue;}
                if(xdata)return false;
                if(token.code==100)layer=token.text=="AcDbLayerTableRecord";
                else if(token.code==347||(inspectPlot&&token.code==390)) {
                    if (!layer || !readLayerReference(row, token.code, token.text)) return false;
                }
            }
            return depth==0u&&visit(row);
        });
}

} // namespace dx_symbol_output
#endif
