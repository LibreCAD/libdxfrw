/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw_preamble.h"
#line 82
#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"

namespace {
struct DxfDimstyleVariableSpec {
    int code;
    DRW_Variant::TYPE type;
    DRW::Version minimumVersion;
};
}

namespace {
constexpr DxfDimstyleVariableSpec kDxfDimstyleVariableSpecs[] = {
    {3, DRW_Variant::STRING, DRW::AC1009},
    {4, DRW_Variant::STRING, DRW::AC1009},
    {5, DRW_Variant::STRING, DRW::AC1009},
    {6, DRW_Variant::STRING, DRW::AC1009},
    {7, DRW_Variant::STRING, DRW::AC1009},
    {40, DRW_Variant::DOUBLE, DRW::AC1009},
    {41, DRW_Variant::DOUBLE, DRW::AC1009},
    {42, DRW_Variant::DOUBLE, DRW::AC1009},
    {43, DRW_Variant::DOUBLE, DRW::AC1009},
    {44, DRW_Variant::DOUBLE, DRW::AC1009},
    {45, DRW_Variant::DOUBLE, DRW::AC1009},
    {46, DRW_Variant::DOUBLE, DRW::AC1009},
    {47, DRW_Variant::DOUBLE, DRW::AC1009},
    {48, DRW_Variant::DOUBLE, DRW::AC1009},
    {49, DRW_Variant::DOUBLE, DRW::AC1021},
    {50, DRW_Variant::DOUBLE, DRW::AC1021},
    {69, DRW_Variant::INTEGER, DRW::AC1021},
    {70, DRW_Variant::INTEGER, DRW::AC1021},
    {71, DRW_Variant::INTEGER, DRW::AC1009},
    {72, DRW_Variant::INTEGER, DRW::AC1009},
    {73, DRW_Variant::INTEGER, DRW::AC1009},
    {74, DRW_Variant::INTEGER, DRW::AC1009},
    {75, DRW_Variant::INTEGER, DRW::AC1009},
    {76, DRW_Variant::INTEGER, DRW::AC1009},
    {77, DRW_Variant::INTEGER, DRW::AC1009},
    {78, DRW_Variant::INTEGER, DRW::AC1009},
    {79, DRW_Variant::INTEGER, DRW::AC1015},
    {90, DRW_Variant::INTEGER, DRW::AC1021},
    {140, DRW_Variant::DOUBLE, DRW::AC1009},
    {141, DRW_Variant::DOUBLE, DRW::AC1009},
    {142, DRW_Variant::DOUBLE, DRW::AC1009},
    {143, DRW_Variant::DOUBLE, DRW::AC1009},
    {144, DRW_Variant::DOUBLE, DRW::AC1009},
    {145, DRW_Variant::DOUBLE, DRW::AC1009},
    {146, DRW_Variant::DOUBLE, DRW::AC1009},
    {147, DRW_Variant::DOUBLE, DRW::AC1009},
    {148, DRW_Variant::DOUBLE, DRW::AC1015},
    {170, DRW_Variant::INTEGER, DRW::AC1009},
    {171, DRW_Variant::INTEGER, DRW::AC1009},
    {172, DRW_Variant::INTEGER, DRW::AC1009},
    {173, DRW_Variant::INTEGER, DRW::AC1009},
    {174, DRW_Variant::INTEGER, DRW::AC1009},
    {175, DRW_Variant::INTEGER, DRW::AC1009},
    {176, DRW_Variant::INTEGER, DRW::AC1009},
    {177, DRW_Variant::INTEGER, DRW::AC1009},
    {178, DRW_Variant::INTEGER, DRW::AC1009},
    {179, DRW_Variant::INTEGER, DRW::AC1015},
    {270, DRW_Variant::INTEGER, DRW::AC1012},
    {271, DRW_Variant::INTEGER, DRW::AC1012},
    {272, DRW_Variant::INTEGER, DRW::AC1012},
    {273, DRW_Variant::INTEGER, DRW::AC1012},
    {274, DRW_Variant::INTEGER, DRW::AC1012},
    {275, DRW_Variant::INTEGER, DRW::AC1012},
    {276, DRW_Variant::INTEGER, DRW::AC1015},
    {277, DRW_Variant::INTEGER, DRW::AC1015},
    {278, DRW_Variant::INTEGER, DRW::AC1015},
    {279, DRW_Variant::INTEGER, DRW::AC1015},
    {280, DRW_Variant::INTEGER, DRW::AC1012},
    {281, DRW_Variant::INTEGER, DRW::AC1012},
    {282, DRW_Variant::INTEGER, DRW::AC1012},
    {283, DRW_Variant::INTEGER, DRW::AC1012},
    {284, DRW_Variant::INTEGER, DRW::AC1012},
    {285, DRW_Variant::INTEGER, DRW::AC1012},
    {286, DRW_Variant::INTEGER, DRW::AC1012},
    {287, DRW_Variant::INTEGER, DRW::AC1012},
    {288, DRW_Variant::INTEGER, DRW::AC1012},
    {289, DRW_Variant::INTEGER, DRW::AC1015},
    {290, DRW_Variant::INTEGER, DRW::AC1021},
    {295, DRW_Variant::INTEGER, DRW::AC1024},
    {340, DRW_Variant::STRING, DRW::AC1012},
    {341, DRW_Variant::STRING, DRW::AC1015},
    {342, DRW_Variant::STRING, DRW::AC1015},
    {343, DRW_Variant::STRING, DRW::AC1015},
    {344, DRW_Variant::STRING, DRW::AC1015},
    {345, DRW_Variant::STRING, DRW::AC1021},
    {346, DRW_Variant::STRING, DRW::AC1021},
    {347, DRW_Variant::STRING, DRW::AC1021},
    {371, DRW_Variant::INTEGER, DRW::AC1015},
    {372, DRW_Variant::INTEGER, DRW::AC1015},
};
}

namespace {
int closestDxfAci(std::int32_t rgb24) noexcept;
}
namespace {
int dxfLayerColor(const DRW_Layer& layer) noexcept;
}
namespace {
bool samePendingDxfTableReferences(const DRW_TableEntry& left, const DRW_TableEntry& right);
}
namespace {
bool dxfDimstyleVariableIsBoolean(int code);
}
namespace {
const DxfDimstyleVariableSpec* findDxfDimstyleVariableSpec(int code);
}

namespace {
int closestDxfAci(std::int32_t rgb24) noexcept{
    const std::uint32_t rgb = static_cast<std::uint32_t>(rgb24) & 0xFFFFFFu;
    const int red = static_cast<int>((rgb >> 16) & 0xFFu);
    const int green = static_cast<int>((rgb >> 8) & 0xFFu);
    const int blue = static_cast<int>(rgb & 0xFFu);
    int closestIndex = 1;
    int closestDistance = std::numeric_limits<int>::max();
    for (int index = 1; index <= 255; ++index) {
        const int distance = std::abs(red - DRW::dxfColors[index][0])
            + std::abs(green - DRW::dxfColors[index][1])
            + std::abs(blue - DRW::dxfColors[index][2]);
        if (distance < closestDistance) {
            closestDistance = distance;
            closestIndex = index;
        }
    }
    return closestIndex;
}
}

namespace {
int dxfLayerColor(const DRW_Layer& layer) noexcept{
    if (layer.color == static_cast<int>(DRW::ColorByLayer)
        || layer.color == -static_cast<int>(DRW::ColorByLayer)) {
        const int aci = closestDxfAci(layer.color24);
        return layer.color < 0 ? -aci : aci;
    }
    return layer.color;
}
}

namespace {
bool samePendingDxfTableReferences(const DRW_TableEntry& left, const DRW_TableEntry& right){
    const auto same = [](const std::vector<DRW_TableEntry::PendingHandleRef>& a,
                         const std::vector<DRW_TableEntry::PendingHandleRef>& b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (a[i].indexInExtData != b[i].indexInExtData
                || a[i].handleRef != b[i].handleRef || a[i].rawHandleRef != b[i].rawHandleRef
                || a[i].useRawHandleRef != b[i].useRawHandleRef) return false;
        }
        return true;
    };
    return same(left.pendingAppIdResolutions, right.pendingAppIdResolutions)
        && same(left.pendingLayerRefResolutions, right.pendingLayerRefResolutions);
}
}

namespace {
bool dxfDimstyleVariableIsBoolean(int code){
    return code == 290 || code == 295;
}
}

namespace {
const DxfDimstyleVariableSpec* findDxfDimstyleVariableSpec(int code){
    for (const DxfDimstyleVariableSpec& spec : kDxfDimstyleVariableSpecs) {
        if (spec.code == code)
            return &spec;
    }
    return nullptr;
}
}

bool dxfRW::writeLineType(DRW_LType *ent){
    if (!preflightTableEntry(ent))
        return false;
    const std::string strname = dxfSymbolNameKey(ent->name);
    //do not write linetypes handled by library
    if (strname == "BYLAYER" || strname == "BYBLOCK" || strname == "CONTINUOUS") {
        // These fixed rows have no pattern. The callback comes after their
        // emission, so a supplied pattern cannot be preserved on this route.
        if (ent->size != 0 || ent->length != 0.0 || ent->alignment != 'A'
            || !ent->path.empty() || !ent->segments.empty() || !ent->shapeHandles.empty())
            return failDxfWrite();
        RecordStateScope state(*this, ent);
        const auto cached = std::find_if(
            m_canonicalLineTypeMetadata.cbegin(),
            m_canonicalLineTypeMetadata.cend(),
            [&strname](const DRW_LType& candidate) {
                return dxfSymbolNameKey(candidate.name) == strname;
            });
        // The fixed row was emitted before this callback. Nondefault flags
        // can be retained only when supplied in the predeclared metadata.
        if (ent->flags != 0
            && (cached == m_canonicalLineTypeMetadata.cend()
                || cached->flags != ent->flags))
            return failDxfWrite();
        const std::string_view defaultDescription = strname == "CONTINUOUS"
            ? std::string_view("Solid line") : std::string_view{};
        if (!ent->desc.empty() && std::string_view(ent->desc) != defaultDescription
            && (cached == m_canonicalLineTypeMetadata.cend()
                || cached->desc != ent->desc))
            return failDxfWrite();
        const bool hasMetadata = !ent->appData.empty() || !ent->extData.empty()
            || !ent->reactorHandles.empty() || ent->xDictHandle != 0;
        if (hasMetadata && cached == m_canonicalLineTypeMetadata.cend()) {
            m_writeError = true;
            return false;
        }
        if (cached != m_canonicalLineTypeMetadata.cend()
            && (cached->handle != ent->handle
                || cached->xDictHandle != ent->xDictHandle
                || cached->reactorHandles != ent->reactorHandles
                || cached->reactorCount() != ent->reactorCount()
                || cached->extensionDictionaryFlag() != ent->extensionDictionaryFlag()
                || !sameDxfTableEntryApplicationData(*cached, *ent)
                || !samePendingDxfTableReferences(*cached, *ent))) {
            m_writeError = true;
            return false;
        }
        if (version > DRW::AC1009) {
            const std::uint32_t fixedHandle = strname == "BYBLOCK"
                ? 0x14u : strname == "BYLAYER" ? 0x15u : 0x16u;
            if (!recordSourceLinetypeTarget(
                    ent->handle, strname, fixedHandle))
                return false;
        }
        state.commit();
        return true;
    }
    if (ent->path.size() >
            static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())) {
        m_writeError = true;
        return false;
    }
    // update() normalizes path/segments and recomputes size/length, but it is
    // mutating. Work on a copy so a failed write never changes caller state.
    DRW_LType normalized = *ent;
    if (!normalized.update()
        || normalized.path.size() >
            static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())
        || !normalized.validateDxf()) {
        m_writeError = true;
        return false;
    }
    const bool hasComplexSegments = std::any_of(
        normalized.segments.cbegin(), normalized.segments.cend(),
        [](const DRW_LTypeSegment& segment) {
            return segment.shapeFlags != 0;
        });
    // The Autodesk Release 12 DXF reference describes LTYPE using only
    // groups 49 for dash lengths. Complex text/shape elements (group 74 and
    // their associated fields) are not representable in AC1009.
    if (version <= DRW::AC1009 && hasComplexSegments) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    bool result = true;
    const auto write = [&result](bool ok) { result = ok && result; };
    // Autodesk's current ObjectARX table names group 9 explicitly and gives
    // it a 255-character maximum (fewer for Unicode). A separate group-range
    // table documents 2049 for codes 0-9 in AutoCAD 2000+, so use the direct
    // code-9 bound until a qualifying native profile resolves the discrepancy.
    constexpr std::size_t kMaxLTypeTextEncodedBytes = 255u;
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009 && !allocateDxfHandle(allocatedHandle))
        return false;
    if (version > DRW::AC1009 && ent->handle != 0
        && ent->handle != DRW::NoHandle
        && !bindSourceEntityHandle(ent->handle, allocatedHandle)) {
        m_writeError = true;
        return false;
    }
    if (version > DRW::AC1009
        && !recordSourceLinetypeTarget(ent->handle, strname,
                                       allocatedHandle))
        return false;
    write(writer->writeString(0, "LTYPE"));
    if (version > DRW::AC1009) {
        write(writer->writeString(5, toHexStr(allocatedHandle)));
        m_writingContext.lineTypesMap.emplace_back(
            strname, allocatedHandle);
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1009) {
        if (version > DRW::AC1012) {
            write(writer->writeString(330, "5"));
        }
        write(writer->writeString(100, "AcDbSymbolTableRecord"));
        write(writer->writeString(100, "AcDbLinetypeTableRecord"));
        write(writer->writeUtf8String(2, normalized.name));
    } else
        write(writer->writeUtf8Caps(2, normalized.name));
    write(writer->writeInt16(70, normalized.flags));
    write(writer->writeUtf8String(3, normalized.desc));
    write(writer->writeInt16(72, normalized.alignment));
    write(writer->writeInt16(73, normalized.size));
    write(writer->writeDouble(40, normalized.length));

    for (std::size_t i = 0; i < normalized.segments.size(); ++i) {
        const DRW_LTypeSegment& segment = normalized.segments[i];
        write(writer->writeDouble(49, segment.length));
        if (version > DRW::AC1009) {
            write(writer->writeInt16(74, segment.shapeFlags));
            if (segment.shapeFlags != 0) {
                std::uint32_t emittedStyleHandle = 0;
                if (segment.styleHandle.ref != 0) {
                    auto style =
                        m_writingContext.sourceHandleToWrittenTableMap.find(
                            segment.styleHandle.ref);
                    if (style == m_writingContext.sourceHandleToWrittenTableMap.end()
                        && m_dxfWriteAttemptActive && m_dxfTableRowCountActive) {
                        if (preallocateTableRecordHandle(segment.styleHandle.ref) == 0)
                            return failDxfWrite();
                        style = m_writingContext.sourceHandleToWrittenTableMap.find(
                            segment.styleHandle.ref);
                    }
                    if (style == m_writingContext.sourceHandleToWrittenTableMap.end()
                        || style->second == 0)
                        return failDxfWrite();
                    emittedStyleHandle = style->second;
                    if (m_dxfWriteAttemptActive && m_dxfTableRowCountActive)
                        m_pendingLTypeStyleReferences.emplace_back(
                            segment.styleHandle.ref, emittedStyleHandle);
                }
                write(writer->writeInt16(75, segment.complexShapeCode));
                write(writer->writeString(
                    340, toHexStr(emittedStyleHandle)));
                write(writer->writeDouble(46, segment.scale));
                write(writer->writeDouble(50, segment.rotation * ARAD));
                write(writer->writeDouble(44, segment.xOffset));
                write(writer->writeDouble(45, segment.yOffset));
                if ((segment.shapeFlags & 0x02) != 0)
                    write(writer->writeUtf8StringBounded(
                        9, segment.text, kMaxLTypeTextEncodedBytes));
            }
        }
    }
    if (!ent->extData.empty())
        result = writeExtData(ent->extData) && result;
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (!preflightDxfWrite() || !recordDxfTableRow() || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::recordDxfTableRow() noexcept {
    if (!m_dxfTableRowCountActive)
        return true;
    if (!DRW::intern::dxfTableCapacityFitsGroup70(
            m_dxfTableRowCount + 1u)) {
        m_writeError = true;
        return false;
    }
    ++m_dxfTableRowCount;
    return true;
}

bool dxfRW::writeLayer(DRW_Layer *ent){
    std::uint32_t material = 0u;
    bool hasMaterial = false;
    std::uint32_t plotStyle = 0u;
    bool hasPlotStyle = false;
    const auto* sourceBoundAudited = dynamic_cast<const DRW_Ac1027BoundLayer*>(ent);
    const auto* sourceBound1024 = dynamic_cast<const DRW_Ac1024BoundLayer*>(ent);
    const bool sourceBound = sourceBoundAudited != nullptr || sourceBound1024 != nullptr;
    const auto sourcePlotStyle = sourceBoundAudited ? sourceBoundAudited->sourcePlotStyle
        : sourceBound1024 ? sourceBound1024->sourcePlotStyle : 0u;
    if (!preflightTableEntry(ent)
        || !ent->validateDxf()
        || !ent->getDxfMaterialHandle(material, hasMaterial)
        || !ent->getDxfPlotStyleHandle(plotStyle, hasPlotStyle)
        || (hasMaterial && version < DRW::AC1021)
        || (ent->color24 >= 0 && version <= DRW::AC1015)
        || (!ent->colorName.empty() && version <= DRW::AC1015)
        // R13/R14 DWG VIEW records lack both fields; an ODA R14
        // DXF-to-DWG roundtrip also drops them. Refuse their loss.
        || (version <= DRW::AC1014
            && (!ent->plotF
                || ent->lWeight != DRW_LW_Conv::widthDefault
                || (hasPlotStyle && plotStyle != 0x0Fu)))
        || (sourceBound && hasPlotStyle && plotStyle != sourcePlotStyle)) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this, static_cast<DRW_TableEntry*>(ent));
    DxfWriterRecordScope record(*writer);
    bool result = true;
    const auto write = [&result](bool ok) { result = ok && result; };
    std::uint32_t allocatedHandle = 0;
    const bool isLayerZero = !wlayer0 && ent->name == "0";
    if (version > DRW::AC1009) {
        if (isLayerZero) {
            allocatedHandle = 0x10u;
            if (ent->handle != 0 && ent->handle != DRW::NoHandle) {
                const auto planned = m_writingContext.sourceHandleToWrittenTableMap.find(ent->handle);
                if (planned != m_writingContext.sourceHandleToWrittenTableMap.end()) {
                    if (planned->second != allocatedHandle) return failDxfWrite();
                } else if (!bindSourceEntityHandle(ent->handle, allocatedHandle)) return failDxfWrite();
            }
        } else if (ent->handle == 0 || ent->handle == DRW::NoHandle) {
            if (!allocateDxfHandle(allocatedHandle))
                return false;
        } else {
            allocatedHandle = preallocateTableRecordHandle(ent->handle);
            if (allocatedHandle == 0)
                return false;
        }
    }
    write(writer->writeString(0, "LAYER"));
    if (isLayerZero) {
        wlayer0 = true;
        if (version > DRW::AC1009) {
            write(writer->writeString(5, "10"));
        }
    } else {
        if (version > DRW::AC1009) {
            write(writer->writeString(5, toHexStr(allocatedHandle)));
        }
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1012) {
        write(writer->writeString(330, "2"));
    }
    if (version > DRW::AC1009) {
        write(writer->writeString(100, "AcDbSymbolTableRecord"));
        write(writer->writeString(100, "AcDbLayerTableRecord"));
        write(writer->writeUtf8String(2, ent->name));
    } else {
        write(writer->writeUtf8Caps(2, ent->name));
    }
    // R2007+ material hard pointer: preserve supplied presence, including
    // explicit null, and emit the final target identity.
    if (hasMaterial) {
        const auto target = material
            ? (m_referenceResolver ? resolveReference(material)
                                   : remapObjectHandle(material))
            : 0u;
        if (material && (!target || target == DRW::NoHandle))
            return failDxfWrite();
        write(writer->writeString(347, toHexStr(target)));
    }
    write(writer->writeInt16(70, ent->flags));
    // A C2 DWG LAYER has exact RGB but no source ACI. 256 is an internal
    // sentinel, not a legal LAYER group-62 value, so write the closest valid
    // palette index as a compatibility fallback and retain RGB in group 420
    // whenever the target DXF version supports truecolor.
    write(writer->writeInt16(62, dxfLayerColor(*ent)));
    if (version > DRW::AC1015 && ent->color24 >= 0) {
        write(writer->writeInt32(420, ent->color24));
    }
    if (version > DRW::AC1015 && !ent->colorName.empty()) {
        write(writer->writeUtf8String(430, ent->colorName));
    }
    const UTF8STRING outputLineType = (ent->flags & 0x10u) != 0u
        ? UTF8STRING("CONTINUOUS") : ent->lineType;
    if (version > DRW::AC1009) {
        write(writer->writeUtf8String(6, outputLineType));
        // plot (290), lineweight (370) and plotstyle handle (390) are R2000+
        // LAYER fields (ezdxf acdb_symbol_table_record: all DXF2000); they did
        // not exist in R13/R14, so emitting them there is non-conformant.
        if (version > DRW::AC1014) {
            // Emit the plot flag unconditionally, matching lineweight (370) and
            // plotstyle (390) below and AutoCAD/ezdxf, which always write every
            // R2000+ LAYER field. The previous code wrote 290 only when plotF
            // was false and relied on "absent => true"; that dropped an explicit
            // "290 1" written by a strict external tool on re-save and was
            // inconsistent with the sibling fields. Reading is unaffected:
            // DRW_Layer defaults plotF=true, so legacy files without 290 still
            // load as plot-on.
            write(writer->writeBool(290, ent->plotF));
            write(writer->writeInt16(370,
                                     DRW_LW_Conv::lineWidth2dxfInt(ent->lWeight)));
            if (sourceBound) {
                if ((sourceBoundAudited != nullptr && version != DRW::AC1027
                        && version != DRW::AC1032)
                    || (sourceBound1024 != nullptr && version != DRW::AC1024)
                    || !m_requireResolvedBlockOwners
                    || sourcePlotStyle == 0u || sourcePlotStyle == DRW::NoHandle)
                    return failDxfWrite();
                const auto target = m_referenceResolver
                    ? resolveReference(sourcePlotStyle)
                    : remapObjectHandle(sourcePlotStyle);
                if (target == 0u || target == DRW::NoHandle
                    || (m_dxfDefaultPlotPlaceholder != 0u
                        && target == m_dxfDefaultPlotPlaceholder))
                    return failDxfWrite();
                write(writer->writeString(390, toHexStr(target)));
            } else {
                std::uint32_t sourcePlotStyle = 0u;
                bool hasPlotStyle = false;
                if (!ent->getDxfPlotStyleHandle(sourcePlotStyle,
                                                hasPlotStyle))
                    return failDxfWrite();
                if (!hasPlotStyle) {
                    // Bind the ordinary default to the planned placeholder.
                    // Caller-provided plot-style graphs keep their old route.
                    const auto target = m_dxfDefaultPlotPlaceholder != 0u
                        ? m_dxfDefaultPlotPlaceholder : m_dxfCallerPlotPlaceholderTarget;
                    write(writer->writeString(390, target != 0u ? toHexStr(target) : "F"));
                } else if (sourcePlotStyle == 0u) {
                    write(writer->writeString(390, "0"));
                } else if (m_dxfCallerPlotPlaceholderTarget != 0u
                           && sourcePlotStyle == m_dxfCallerPlotPlaceholderSource) {
                    if (m_referenceResolver
                        && resolveReference(sourcePlotStyle) != m_dxfCallerPlotPlaceholderTarget)
                        return failDxfWrite();
                    write(writer->writeString(390, toHexStr(m_dxfCallerPlotPlaceholderTarget)));
                } else if (sourcePlotStyle == 0x0Fu) {
                    // F is a source handle, not a symbolic default. An active
                    // resolver may still explicitly preserve that identity;
                    // accept it only when the output's Normal placeholder
                    // also remains F. A changed target is an ordinary resolved
                    // graph edge and must not collapse onto either default
                    // placeholder.
                    const std::uint32_t target = m_referenceResolver
                        ? resolveReference(sourcePlotStyle) : sourcePlotStyle;
                    if (target == 0u || target == DRW::NoHandle)
                        return failDxfWrite();
                    if (target == sourcePlotStyle) {
                        if ((m_dxfDefaultPlotPlaceholder != 0u
                             && m_dxfDefaultPlotPlaceholder != target)
                            || m_dxfCallerPlotPlaceholderTarget == target)
                            return failDxfWrite();
                    } else if (target == m_dxfDefaultPlotPlaceholder
                               || (m_dxfCallerPlotPlaceholderTarget != 0u
                                   && target == m_dxfCallerPlotPlaceholderTarget)) {
                        return failDxfWrite();
                    }
                    write(writer->writeString(390, toHexStr(target)));
                } else {
                    // A nondefault group-390 value is a graph edge. Do not
                    // emit its source handle (or silently replace it with F)
                    // unless the caller closes that edge in the output graph.
                    if (!m_referenceResolver)
                        return failDxfWrite();
                    const std::uint32_t target =
                        resolveReference(sourcePlotStyle);
                    if (target == 0u || target == DRW::NoHandle
                        || (m_dxfDefaultPlotPlaceholder != 0u
                            && target == m_dxfDefaultPlotPlaceholder)
                        || (m_dxfCallerPlotPlaceholderTarget != 0u
                            && target == m_dxfCallerPlotPlaceholderTarget))
                        return failDxfWrite();
                    write(writer->writeString(390, toHexStr(target)));
                }
            }
        }
    } else
        write(writer->writeUtf8Caps(6, outputLineType));
    if (!ent->extData.empty()){
        write(writeExtData(ent->extData));
    }
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (!preflightDxfWrite() || !recordDxfTableRow()
        || (version > DRW::AC1009 && ent->handle != 0u && ent->handle != DRW::NoHandle
            && !bindDxfWriteSourceTableHandle(ent->handle, allocatedHandle, isLayerZero))
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeTextstyle(DRW_Textstyle *ent){
    if (!preflightTableEntry(ent)
        || !ent->validateDxf()) {
        m_writeError = true;
        return false;
    }
    // R12 has no standalone font-family projection. Only the recognized ACAD
    // font XDATA can carry a nondefault value through the legacy path.
    if (version <= DRW::AC1009 && ent->fontFamily != 0
        && dxfStyleFont::flags(ent->extData) == nullptr)
        return failDxfWrite();
    RecordStateScope state(*this, static_cast<DRW_TableEntry*>(ent));
    DxfWriterRecordScope record(*writer);
    bool result = true;
    const auto write = [&result](bool ok) { result = ok && result; };
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009) {
        if (ent->handle == 0) {
            if (!allocateDxfHandle(allocatedHandle))
                return false;
        } else {
            allocatedHandle = preallocateTableRecordHandle(ent->handle);
            if (allocatedHandle == 0)
                return false;
        }
    }
    write(writer->writeString(0, "STYLE"));
    //stringstream cause crash in OS/X, bug#3597944
    const std::string name = dxfSymbolNameKey(ent->name);
    if (!dimstyleStd) {
        if (name == "STANDARD"){
            dimstyleStd = true;
        }
    }
    if (version > DRW::AC1009) {
        write(writer->writeString(5, toHexStr(allocatedHandle)));
        const auto existing = textStyleMap.find(name);
        const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
        if (m_recordStateScopeDepth != 0) {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::TextStyleMapSet, name, 0,
                existing == textStyleMap.end() ? 0 : existing->second,
                existing != textStyleMap.end()});
        }
        try {
            textStyleMap[name] = allocatedHandle;
        } catch (...) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            throw;
        }
        if (ent->handle != 0 && ent->handle != DRW::NoHandle) {
            const std::size_t sourceNameCheckpoint =
                m_dxfWriteMutations.size();
            try {
                if (m_recordStateScopeDepth != 0) {
                    m_dxfWriteMutations.push_back({
                        DxfWriteMutationKind::SourceTextStyleNameInsert,
                        {}, ent->handle, 0, false});
                }
                const auto inserted = m_sourceTextStyleNamesByHandle.emplace(
                    ent->handle, name);
                if (!inserted.second) {
                    m_dxfWriteMutations.resize(sourceNameCheckpoint);
                    m_writeError = true;
                    return false;
                }
            } catch (...) {
                m_sourceTextStyleNamesByHandle.erase(ent->handle);
                m_dxfWriteMutations.resize(sourceNameCheckpoint);
                m_writeError = true;
                return false;
            }
        }
        }

    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1012) {
        write(writer->writeString(330, "3"));
    }
    if (version > DRW::AC1009) {
        write(writer->writeString(100, "AcDbSymbolTableRecord"));
        write(writer->writeString(100, "AcDbTextStyleTableRecord"));
        write(writer->writeUtf8String(2, ent->name));
    } else {
        write(writer->writeUtf8Caps(2, ent->name));
    }
    write(writer->writeInt16(70, ent->flags));
    write(writer->writeDouble(40, ent->height));
    write(writer->writeDouble(41, ent->width));
    write(writer->writeDouble(50, ent->oblique));
    write(writer->writeInt16(71, ent->genFlag));
    write(writer->writeDouble(42, ent->lastHeight));
    if (version > DRW::AC1009) {
        write(writer->writeUtf8String(3, ent->font));
        write(writer->writeUtf8String(4, ent->bigFont));
        if (ent->fontFamily != 0)
            write(writer->writeInt32(1071, ent->fontFamily));
    } else {
        write(writer->writeUtf8Caps(3, ent->font));
        write(writer->writeUtf8Caps(4, ent->bigFont));
    }
    if (!ent->extData.empty()) {
        const auto* fontFlags=dxfStyleFont::flags(ent->extData);
        const DRW_Variant projected(1071,ent->fontFamily);
        // Keep recognized ACAD font metadata consistent with an edited font
        // projection. Borrow all other values unchanged; never mutate/copy the
        // caller's sequence or mask malformed original flag variants.
        result = writeExtDataRange(ent->extData,[&](const DRW_Variant* value) {
            return fontFlags&&value==fontFlags?&projected:value;
        }) && result;
    }
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (!preflightDxfWrite() || !recordDxfTableRow()
        || (version > DRW::AC1009 && ent->handle != 0u && ent->handle != DRW::NoHandle
            && !bindDxfWriteSourceTableHandle(ent->handle, allocatedHandle))
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeVport(DRW_Vport *ent){
    const DRW_Vport defaultVport;
    const bool hasShadePlotFields = ent != nullptr
        && (ent->hasDxfShadePlotMode || ent->shadePlotMode != 0
            || ent->hasDxfShadePlotHandle || ent->shadePlotHandle != 0);
    const bool hasUcsReferences = ent != nullptr
        && (ent->namedUcsHandle != 0 || ent->baseUcsHandle != 0);
    const bool hasPreR2000Fields = ent != nullptr
        && (ent->renderMode != defaultVport.renderMode
            || ent->ucsPerVP != defaultVport.ucsPerVP
            || ent->ucsOrigin.x != defaultVport.ucsOrigin.x
            || ent->ucsOrigin.y != defaultVport.ucsOrigin.y
            || ent->ucsOrigin.z != defaultVport.ucsOrigin.z
            || ent->ucsXAxis.x != defaultVport.ucsXAxis.x
            || ent->ucsXAxis.y != defaultVport.ucsXAxis.y
            || ent->ucsXAxis.z != defaultVport.ucsXAxis.z
            || ent->ucsYAxis.x != defaultVport.ucsYAxis.x
            || ent->ucsYAxis.y != defaultVport.ucsYAxis.y
            || ent->ucsYAxis.z != defaultVport.ucsYAxis.z
            || ent->ucsElevation != defaultVport.ucsElevation
            || ent->ucsOrthoType != defaultVport.ucsOrthoType);
    const bool hasPreR2007Fields = ent != nullptr
        && (ent->gridBehavior != defaultVport.gridBehavior
            || ent->gridMajorLines != defaultVport.gridMajorLines
            || ent->useDefaultLighting != defaultVport.useDefaultLighting
            || ent->defaultLightingType != defaultVport.defaultLightingType
            || ent->brightness != defaultVport.brightness
            || ent->contrast != defaultVport.contrast);
    const bool hasPreR2007References = ent != nullptr
        && (ent->backgroundHandle != 0 || ent->visualStyleHandle != 0
            || ent->shadePlotHandle != 0 || ent->m_sunHandle != 0);
    const bool entryValid = preflightTableEntry(ent);
    const bool payloadValid = ent != nullptr && ent->validateDxf(version);
    const bool shadeVersionValid = !hasShadePlotFields
        || version >= DRW::AC1021;
    const bool ucsVersionValid = !hasUcsReferences
        || version > DRW::AC1014;
    const bool r2000VersionValid = !hasPreR2000Fields
        || version > DRW::AC1014;
    const bool r2007VersionValid = !hasPreR2007Fields
        || version >= DRW::AC1021;
    const bool r2007ReferenceVersionValid = !hasPreR2007References
        || version >= DRW::AC1021;
    const bool orthoValid = ent != nullptr && ent->ucsOrthoType >= 0
        && ent->ucsOrthoType <= 6
        && (ent->baseUcsHandle == 0 || ent->ucsOrthoType != 0);
    const bool shadeTargetValid = ent != nullptr
        && ent->shadePlotMode <= 3;
    const bool backgroundTargetValid = ent != nullptr
        && (ent->backgroundHandle == 0
            || std::find(m_resolvedBackgroundHandles.begin(),
                         m_resolvedBackgroundHandles.end(),
                         ent->backgroundHandle)
                != m_resolvedBackgroundHandles.end());
    const bool sunTargetValid = ent != nullptr
        && (ent->m_sunHandle == 0
            || (version >= DRW::AC1021
                && std::find(m_resolvedSunHandles.begin(),
                             m_resolvedSunHandles.end(), ent->m_sunHandle)
                    != m_resolvedSunHandles.end()));
    if (!entryValid || !payloadValid || !shadeVersionValid
        || !ucsVersionValid || !r2000VersionValid || !r2007VersionValid
        || !r2007ReferenceVersionValid || !orthoValid || !shadeTargetValid
        || !backgroundTargetValid || !sunTargetValid) {
        m_writeError = true;
        return false;
    }
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    const std::uint32_t emittedNamedUcsHandle =
        version > DRW::AC1014 && ent->namedUcsHandle != 0u
            ? emittedReference(ent->namedUcsHandle) : 0u;
    const std::uint32_t emittedBaseUcsHandle =
        version > DRW::AC1014 && ent->baseUcsHandle != 0u
            ? emittedReference(ent->baseUcsHandle) : 0u;
    const std::uint32_t emittedBackgroundHandle =
        version > DRW::AC1018 && ent->backgroundHandle != 0u
            ? emittedReference(ent->backgroundHandle) : 0u;
    const std::uint32_t emittedVisualStyleHandle =
        version > DRW::AC1018 && ent->visualStyleHandle != 0u
            ? emittedReference(ent->visualStyleHandle) : 0u;
    const std::uint32_t emittedShadePlotHandle =
        version > DRW::AC1018 && ent->shadePlotHandle != 0u
            ? emittedReference(ent->shadePlotHandle) : 0u;
    const std::uint32_t emittedSunHandle =
        version > DRW::AC1018 && ent->m_sunHandle != 0u
            ? emittedReference(ent->m_sunHandle) : 0u;
    const auto isResolvedOptional = [](std::uint32_t source,
                                       std::uint32_t emitted) {
        return source == 0u
            || (source != DRW::NoHandle && emitted != 0u
                && emitted != DRW::NoHandle);
    };
    if ((version > DRW::AC1014
         && (!isResolvedOptional(ent->namedUcsHandle,
                                 emittedNamedUcsHandle)
             || !isResolvedOptional(ent->baseUcsHandle,
                                    emittedBaseUcsHandle)))
        || (version > DRW::AC1018
            && (!isResolvedOptional(ent->backgroundHandle,
                                    emittedBackgroundHandle)
                || !isResolvedOptional(ent->visualStyleHandle,
                                       emittedVisualStyleHandle)
                || !isResolvedOptional(ent->shadePlotHandle,
                                       emittedShadePlotHandle)
                || !isResolvedOptional(ent->m_sunHandle, emittedSunHandle))))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    // Preserve named configurations even if they precede the active one.
    // An unnamed first active viewport remains a legacy shorthand used by
    // callers that relied on the writer supplying the mandatory name.
    const bool active = dxfSymbolNameKey(ent->name) == "*ACTIVE"
        || (ent->name.empty() && !dimstyleStd);
    const std::string emittedName = active && !dimstyleStd ? "*ACTIVE" : ent->name;
    if (active) {
        dimstyleStd = true;
    }
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009) {
        if (ent->m_sunHandle != 0) {
            if (ent->handle == 0 || ent->handle == DRW::NoHandle) {
                m_writeError = true;
                return false;
            }
            allocatedHandle = preallocateTableRecordHandle(ent->handle);
            if (allocatedHandle == 0)
                return false;
        } else if (ent->handle != 0 && ent->handle != DRW::NoHandle) {
            // LAYOUT group 331 and other retained references may target a
            // VPORT table row. Register its emitted handle even when the row
            // has no SUN owner edge, so later object references are remapped.
            allocatedHandle = preallocateTableRecordHandle(ent->handle);
            if (allocatedHandle == 0)
                return false;
        } else if (!allocateDxfHandle(allocatedHandle)) {
            return false;
        }
    }
    writer->writeString(0, "VPORT");
    if (version > DRW::AC1009) {
        writer->writeString(5, toHexStr(allocatedHandle));
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1009) {
        if (version > DRW::AC1012)
            writer->writeString(330, "8");
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbViewportTableRecord");
        writer->writeUtf8String(2, emittedName);
    } else
        writer->writeUtf8Caps(2, emittedName);
    writer->writeInt16(70, ent->flags);
    writer->writeDouble(10, ent->lowerLeft.x);
    writer->writeDouble(20, ent->lowerLeft.y);
    writer->writeDouble(11, ent->UpperRight.x);
    writer->writeDouble(21, ent->UpperRight.y);
    writer->writeDouble(12, ent->center.x);
    writer->writeDouble(22, ent->center.y);
    writer->writeDouble(13, ent->snapBase.x);
    writer->writeDouble(23, ent->snapBase.y);
    writer->writeDouble(14, ent->snapSpacing.x);
    writer->writeDouble(24, ent->snapSpacing.y);
    writer->writeDouble(15, ent->gridSpacing.x);
    writer->writeDouble(25, ent->gridSpacing.y);
    writer->writeDouble(16, ent->viewDir.x);
    writer->writeDouble(26, ent->viewDir.y);
    writer->writeDouble(36, ent->viewDir.z);
    writer->writeDouble(17, ent->viewTarget.x);
    writer->writeDouble(27, ent->viewTarget.y);
    writer->writeDouble(37, ent->viewTarget.z);
    writer->writeDouble(40, ent->height);
    writer->writeDouble(41, ent->ratio);
    writer->writeDouble(42, ent->lensHeight);
    writer->writeDouble(43, ent->frontClip);
    writer->writeDouble(44, ent->backClip);
    writer->writeDouble(50, ent->snapAngle);
    writer->writeDouble(51, ent->twistAngle);
    writer->writeInt16(71, ent->viewMode);
    writer->writeInt16(72, ent->circleZoom);
    writer->writeInt16(73, ent->fastZoom);
    writer->writeInt16(74, ent->ucsIcon);
    writer->writeInt16(75, ent->snap);
    writer->writeInt16(76, ent->grid);
    writer->writeInt16(77, ent->snapStyle);
    writer->writeInt16(78, ent->snapIsopair);
    if (version > DRW::AC1014) {
        writer->writeInt16(281, static_cast<int>(ent->renderMode));
        writer->writeInt16(65, ent->ucsPerVP ? 1 : 0);
        writer->writeDouble(110, ent->ucsOrigin.x);
        writer->writeDouble(120, ent->ucsOrigin.y);
        writer->writeDouble(130, ent->ucsOrigin.z);
        writer->writeDouble(111, ent->ucsXAxis.x);
        writer->writeDouble(121, ent->ucsXAxis.y);
        writer->writeDouble(131, ent->ucsXAxis.z);
        writer->writeDouble(112, ent->ucsYAxis.x);
        writer->writeDouble(122, ent->ucsYAxis.y);
        writer->writeDouble(132, ent->ucsYAxis.z);
        writer->writeInt16(79, ent->ucsOrthoType);
        writer->writeDouble(146, ent->ucsElevation);
        if (ent->namedUcsHandle != 0)
            writer->writeString(345, toHexStr(emittedNamedUcsHandle));
        if (ent->baseUcsHandle != 0)
            writer->writeString(346, toHexStr(emittedBaseUcsHandle));
        if (version > DRW::AC1018) {
            writer->writeInt16(60, ent->gridBehavior);
            writer->writeInt16(61, ent->gridMajorLines);
            writer->writeBool(292, ent->useDefaultLighting ? 1 : 0);
            writer->writeInt16(282, ent->defaultLightingType);
            writer->writeDouble(141, ent->brightness);
            writer->writeDouble(142, ent->contrast);
            writer->writeInt16(63, static_cast<int>(ent->ambientColor));
            if (ent->ambientColorRgb >= 0)
                writer->writeInt32(421, ent->ambientColorRgb);
            if (!ent->ambientColorName.empty())
                writer->writeUtf8String(431, ent->ambientColorName);
            if (ent->backgroundHandle != 0)
                writer->writeString(332, toHexStr(emittedBackgroundHandle));
            if (ent->hasDxfShadePlotMode || ent->shadePlotMode != 0)
                writer->writeInt16(170, ent->shadePlotMode);
            if (ent->hasDxfShadePlotHandle || ent->shadePlotHandle != 0)
                writer->writeString(333, toHexStr(emittedShadePlotHandle));
            if (ent->visualStyleHandle != 0)
                writer->writeString(348, toHexStr(emittedVisualStyleHandle));
            if (ent->m_sunHandle != 0)
                writer->writeString(361, toHexStr(emittedSunHandle));
    }
    }
    bool result = !writer->hasWriteError();
    if (!ent->extData.empty())
        result = writeExtData(ent->extData) && result;
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (!preflightDxfWrite() || !recordDxfTableRow()
        || (version > DRW::AC1009 && ent->handle != 0u && ent->handle != DRW::NoHandle
            && !bindDxfWriteSourceTableHandle(ent->handle, allocatedHandle))
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

namespace {

// A source handle, its name and the emitted row must all identify the same
// record. Resolve STYLE and BLOCK_RECORD against their respective maps.
struct DxfDimstyleRows {
    const std::unordered_map<std::uint32_t, std::string>& names;
    const std::map<std::uint32_t, std::uint32_t>& targets;
    const std::unordered_map<std::string, std::uint32_t>& rows;

    bool matches(std::uint32_t source, std::uint32_t emitted) const {
        const auto target = targets.find(source);
        return target != targets.end() && target->second == emitted;
    }

    std::uint32_t lookup(std::uint32_t source, std::string& key) const {
        const auto name = names.find(source);
        if (name == names.end())
            return 0;
        const auto row = rows.find(name->second);
        if (row == rows.end() || !matches(source, row->second))
            return 0;
        key = name->second;
        return row->second;
    }
};

bool validDimstyleJogAngle(double value) {
    return std::isfinite(value) && (value == 0.0 || (value >= 5.0 && value <= 90.0));
}

bool validDimstyleOverride(const std::string& key, const DRW_Variant& value,
                           const DxfDimstyleVariableSpec& spec, DRW::Version version) {
    // For targets without these fields only the documented defaults may be
    // omitted. Other inactive variables retain their legacy omission policy.
    if (version < spec.minimumVersion) {
        switch (value.code()) {
        case 49: // DIMFXL
        case 50: // DIMJOGANG
        case 148: // DIMALTRND
            return value.type() == DRW_Variant::DOUBLE && std::isfinite(value.d_val())
                && value.d_val() == (value.code() == 49 ? 1.0 : 0.0);
        case 70:
            if (key != "$DIMTFILLCLR")
                return false;
            [[fallthrough]];
        case 69: // DIMTFILL
        case 90: // DIMARCSYM
        case 290: // DIMFXLON
        case 295: // DIMTXTDIRECTION
            return value.type() == DRW_Variant::INTEGER && value.i_val() == 0;
        default:
            return true;
        }
    }
    if (value.type() != spec.type)
        return false;
    switch (value.code()) {
    case 50:
        return validDimstyleJogAngle(value.d_val());
    case 69:
    case 90:
        return value.i_val() >= 0 && value.i_val() <= 2;
    case 70:
        // The second group 70 is the fill ACI. Other aliases would overwrite flags.
        return key == "$DIMTFILLCLR" && value.i_val() >= 0 && value.i_val() <= 256;
    default:
        if (dxfDimstyleVariableIsBoolean(value.code()))
            return value.i_val() == 0 || value.i_val() == 1;
        return (value.type() != DRW_Variant::STRING || value.content.s != nullptr)
            && (value.type() != DRW_Variant::DOUBLE || std::isfinite(value.d_val()));
    }
}

template<class LinetypeTargets, class Reject>
struct DxfDimstyleOutput {
    const DRW_Dimstyle& style;
    const DRW::Version& version;
    bool strict;
    DxfDimstyleRows styles;
    DxfDimstyleRows blocks;
    const LinetypeTargets& linetypes;
    const DRW_WritingContext& context;
    const Reject& reject;

    int legacyUnit = style.dimunit;
    int legacyFit = style.dimfit;
    std::set<int> codes{};
    std::map<int, const DRW_Variant*> resources{};
    std::uint32_t styleHandle = 0;
    bool hasStyleHandle = false;
    std::map<int, std::uint32_t> arrows{};
    std::map<int, std::uint32_t> lines{};
    std::map<int, std::string> compatibleArrowNames{};
    std::vector<std::string> pendingArrows{};

    bool hasFillMetadata() const {
        return style.dimtfillclrRgb != -1 || style.dimtfillclrFlags != 0
            || style.dimtfillclrRawIndex != 0 || !style.dimtfillclrName.empty()
            || !style.dimtfillclrBookName.empty();
    }

    bool defaultFillColor() const {
        // Both explicit BYBLOCK and untagged ACI 0 represent the default.
        return style.dimtfillclr == 0 && !hasFillMetadata()
            && (style.dimtfillclrMethod == 0 || style.dimtfillclrMethod == dwgColor::BYBLOCK);
    }

    bool fillColorHasProjection() const {
        if (hasFillMetadata())
            return false;
        switch (style.dimtfillclrMethod) {
        case 0: return style.dimtfillclr >= 0 && style.dimtfillclr <= 256;
        case dwgColor::BYBLOCK: return style.dimtfillclr == 0;
        case dwgColor::ACI: return style.dimtfillclr > 0 && style.dimtfillclr < 256;
        case dwgColor::BYLAYER: return style.dimtfillclr == 256;
        default: return false;
        }
    }

    bool validate() {
        if (!style.canWriteDxfDimensionColors()
            || (version < DRW::AC1015 && !style.resolveLegacyDxfDimensionVariables(legacyUnit, legacyFit))
            || (version > DRW::AC1018 && style.dimfxlon != 0 && style.dimfxlon != 1)
            || !validDimstyleJogAngle(style.dimjogang)
            || style.dimtfill < 0 || style.dimtfill > 2
            || style.dimarcsym < 0 || style.dimarcsym > 2 || !fillColorHasProjection())
            return false;
        if (version < DRW::AC1021
            && ((style.dimtfill != 0 && !style.get("$DIMTFILL"))
                || (style.dimarcsym != 0 && !style.get("$DIMARCSYM"))
                || (style.dimjogang != 0.0 && !style.get("$DIMJOGANG"))
                || (!defaultFillColor() && !style.get("$DIMTFILLCLR"))))
            return false;

        for (const auto& item : style.vars) {
            const auto* value = item.second;
            const auto* spec = value ? findDxfDimstyleVariableSpec(value->code()) : nullptr;
            if (!spec || !validDimstyleOverride(item.first, *value, *spec, version))
                return false;
            if (version < spec->minimumVersion)
                continue;
            const int code = value->code();
            codes.insert(code);
            if (version > DRW::AC1009 && code >= 340 && code <= 347
                && !resources.emplace(code, value).second)
                return reject("duplicate-dimstyle-resource-reference",
                    "DIMSTYLE contains duplicate resource handle fields");
        }
        return (version >= DRW::AC1021 || style.dimfxl == 1.0)
            && (version >= DRW::AC1015 || style.dimaltrnd == 0.0)
            && (version >= DRW::AC1021 || style.dimfxlon == 0)
            && (version >= DRW::AC1024 || style.dimtxtdirection == 0);
    }

    static bool hasSource(std::uint32_t source) {
        return source != 0 && source != DRW::NoHandle;
    }

    static bool matchesHandle(std::string_view value, std::uint32_t source) {
        std::uint64_t parsed = 0;
        return parseRawDxfHandleLexeme(value, parsed) && parsed == source;
    }

    std::string_view resourceName(int code, std::string_view fallback) const {
        const auto field = resources.find(code);
        if (field != resources.end() && field->second->c_str()[0] != '\0')
            return field->second->c_str();
        return fallback;
    }

    bool resolveStyle() {
        auto name = resourceName(340, style.dimtxsty);
        const auto source = style.dimtxstyH.ref;
        if (hasSource(source)) {
            const auto original = styles.names.find(source);
            if (original == styles.names.end())
                return reject("unresolved-dimstyle-text-style",
                    "DIMSTYLE group-340 source handle has no emitted STYLE row");
            const auto key = dxfSymbolNameKey(name);
            if (!key.empty() && key != original->second && !matchesHandle(name, source))
                return reject("dimstyle-text-style-identity-mismatch",
                    "DIMSTYLE text-style name and source handle disagree");
            name = original->second;
        }
        const auto key = dxfSymbolNameKey(name);
        const auto row = styles.rows.find(key);
        if (key.empty() || row == styles.rows.end())
            return reject("unresolved-dimstyle-text-style",
                "DIMSTYLE group-340 name has no emitted STYLE table row");
        if (hasSource(source) && !styles.matches(source, row->second))
            return reject("dimstyle-text-style-identity-mismatch",
                "DIMSTYLE group-340 does not resolve to the emitted STYLE row");
        styleHandle = row->second;
        hasStyleHandle = true;
        return true;
    }

    bool resolveArrow(int code, std::string_view fallback, std::uint32_t source) {
        const auto name = resourceName(code, fallback);
        auto key = dxfSymbolNameKey(name);
        if (hasSource(source)) {
            const auto original = blocks.names.find(source);
            if (original == blocks.names.end())
                return reject("unresolved-dimstyle-arrow-block",
                    "DIMSTYLE arrow handle has no source BLOCK_RECORD");
            if (!key.empty() && key != original->second && !matchesHandle(name, source))
                return reject("dimstyle-arrow-block-identity-mismatch",
                    "DIMSTYLE arrow name and source handle disagree");
            key = original->second;
        }
        if (key == "0" || key == "_CLOSEDFILLED" || key == "CLOSEDFILLED") {
            if (hasSource(source))
                return reject("dimstyle-arrow-block-identity-mismatch",
                    "closed-filled arrow sentinel has a nonzero BLOCK_RECORD handle");
            arrows[code] = 0;
            return true;
        }
        if (key.empty())
            return true; // An unset arrow uses the format default.
        const auto block = blocks.rows.find(key);
        if (block == blocks.rows.end())
            return reject("unresolved-dimstyle-arrow-block",
                "DIMSTYLE arrow name has no planned BLOCK_RECORD");
        if (hasSource(source) && !blocks.matches(source, block->second))
            return reject("dimstyle-arrow-block-identity-mismatch",
                "DIMSTYLE arrow does not resolve to its emitted BLOCK_RECORD");
        arrows[code] = block->second;
        pendingArrows.push_back(std::move(key));
        return true;
    }

    bool resolveLinetype(int code, const dwgHandle& source) {
        const auto name = resourceName(code, {});
        const auto key = dxfSymbolNameKey(name);
        std::uint32_t emitted = 0;
        if (hasSource(source.ref)) {
            const auto row = linetypes.find(source.ref);
            if (row == linetypes.end())
                return reject("unresolved-dimstyle-linetype",
                    "DIMSTYLE linetype handle has no emitted LTYPE row");
            if (!key.empty() && key != row->second.name && !matchesHandle(name, source.ref))
                return reject("dimstyle-linetype-identity-mismatch",
                    "DIMSTYLE linetype name and source handle disagree");
            emitted = row->second.emittedHandle;
        } else if (key == "BYBLOCK") {
            emitted = 0x14u;
        } else if (key == "BYLAYER") {
            emitted = 0x15u;
        } else if (key == "CONTINUOUS") {
            emitted = 0x16u;
        } else if (!key.empty() && key != "0") {
            bool found = false;
            for (const auto& row : context.lineTypesMap) {
                if (row.first != key)
                    continue;
                if (found && emitted != row.second)
                    return reject("ambiguous-dimstyle-linetype",
                        "DIMSTYLE linetype name maps to multiple emitted LTYPE rows");
                emitted = row.second;
                found = true;
            }
            if (!found)
                return reject("unresolved-dimstyle-linetype",
                    "DIMSTYLE linetype name has no emitted LTYPE row");
        } else if (key != "0") {
            // Preserve an explicit zero, distinct from an absent reference.
            if (!style.hasDxfDimensionLinetypeReference(code))
                return true;
            if (source.code != 5)
                return reject("invalid-dimstyle-linetype-reference",
                    "DIMSTYLE linetype reference is present but malformed");
        }
        lines[code] = emitted;
        return true;
    }

    bool resolveCompatible(int code, const dwgHandle& source, std::string_view fallback) {
        const auto field = resources.find(code);
        const std::string_view token = field == resources.end()
            ? fallback : std::string_view(*field->second->content.s);
        if (field != resources.end() && token.empty())
            return true;
        const bool literal = matchesHandle(token, source.ref);
        auto& handles = code <= 344 ? arrows : lines;
        if (source.ref == 0) {
            // Even an over-wide hex token is a literal handle, never a STYLE
            // name. Test its spelling separately from bounded handle parsing.
            if (code == 340 && source.code == 0 && !token.empty()
                && !std::all_of(token.begin(), token.end(), [](char c) {
                    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F')
                        || (c >= 'a' && c <= 'f');
                })) {
                const auto row = styles.rows.find(dxfSymbolNameKey(token));
                if (row == styles.rows.end())
                    return reject("unresolved-dimstyle-text-style",
                        "DIMSTYLE group-340 name has no emitted STYLE row");
                styleHandle = row->second;
                hasStyleHandle = true;
            }
            if (code >= 341 && source.code == 5 && (token.empty() || literal))
                handles[code] = 0;
            return true;
        }

        std::uint32_t emitted = 0;
        std::string key;
        if (code <= 344) {
            emitted = (code == 340 ? styles : blocks).lookup(source.ref, key);
        } else {
            const auto row = linetypes.find(source.ref);
            if (row != linetypes.end()) {
                key = row->second.name;
                emitted = row->second.emittedHandle;
            }
        }
        if (emitted && (token.empty() || literal || dxfSymbolNameKey(token) == key)) {
            if (code == 340) {
                styleHandle = emitted;
                hasStyleHandle = true;
            } else {
                handles[code] = emitted;
                if (code <= 344) {
                    compatibleArrowNames[code] = key;
                    pendingArrows.push_back(key);
                }
            }
        } else if (code >= 341 && source.code == 5
                   && (literal || (code >= 345 && field == resources.end()))) {
            // Only compatible transport retains explicit unresolved references.
            handles[code] = source.ref;
        }
        return true;
    }

    bool resolveResources() {
        if (version <= DRW::AC1009)
            return true;
        if (strict && hasSource(style.xrefBlockHandle.ref))
            return reject("unresolved-dimstyle-xref-block",
                "DIMSTYLE external-reference block has no emitted target identity");
        const auto resolve = [&](int code, const dwgHandle& source, std::string_view name = {}) {
            if (!strict)
                return resolveCompatible(code, source, name);
            if (code == 340)
                return resolveStyle();
            if (code <= 344)
                return resolveArrow(code, name, source.ref);
            return resolveLinetype(code, source);
        };
        return resolve(340, style.dimtxstyH, style.dimtxsty)
            && (version <= DRW::AC1014
                || (resolve(341, style.dimldrblkH, style.dimldrblk)
                    && resolve(342, style.dimblkH, style.dimblk)
                    && resolve(343, style.dimblk1H, style.dimblk1)
                    && resolve(344, style.dimblk2H, style.dimblk2)))
            && (version < DRW::AC1021
                || (resolve(345, style.dimltypeH) && resolve(346, style.dimltex1H)
                    && resolve(347, style.dimltex2H)));
    }

    void writeScalars(dxfWriter& writer) const {
        const auto text = [&](int code, const UTF8STRING& value) {
            if (version == DRW::AC1009 || !value.empty())
                writer.writeUtf8String(code, value);
        };
        text(3, style.dimpost);
        text(4, style.dimapost);
        text(5, style.dimblk);
        text(6, style.dimblk1);
        text(7, style.dimblk2);

        // LibreCAD supplies overrides in vars while the scalar members can
        // retain reset defaults. Emit each overridden code only in writeVariables.
        const auto real = [&](int code, double value) {
            if (!codes.count(code))
                writer.writeDouble(code, value);
        };
        const auto integer = [&](int code, int value) {
            if (!codes.count(code))
                writer.writeInt16(code, value);
        };
        real(40, style.dimscale);
        real(41, style.dimasz);
        real(42, style.dimexo);
        real(43, style.dimdli);
        real(44, style.dimexe);
        real(45, style.dimrnd);
        real(46, style.dimdle);
        real(47, style.dimtp);
        real(48, style.dimtm);
        if (version >= DRW::AC1021)
            real(49, style.dimfxl);
        if (version >= DRW::AC1021 && style.dimjogang != 0.0)
            real(50, style.dimjogang);
        real(140, style.dimtxt);
        real(141, style.dimcen);
        real(142, style.dimtsz);
        real(143, style.dimaltf);
        real(144, style.dimlfac);
        real(145, style.dimtvp);
        real(146, style.dimtfac);
        real(147, style.dimgap);
        if (version > DRW::AC1014) {
            real(148, style.dimaltrnd);
        }
        integer(71, style.dimtol);
        integer(72, style.dimlim);
        integer(73, style.dimtih);
        integer(74, style.dimtoh);
        integer(75, style.dimse1);
        integer(76, style.dimse2);
        integer(77, style.dimtad);
        integer(78, style.dimzin);
        if (version >= DRW::AC1021) {
            integer(69, style.dimtfill);
            if (!codes.count(90))
                writer.writeInt32(90, style.dimarcsym);
            if (!defaultFillColor() || style.hasDxfDimensionFillColor())
                integer(70, style.dimtfillclr);
        }
        if (version > DRW::AC1014) {
            integer(79, style.dimazin);
        }
        integer(170, style.dimalt);
        integer(171, style.dimaltd);
        integer(172, style.dimtofl);
        integer(173, style.dimsah);
        integer(174, style.dimtix);
        integer(175, style.dimsoxd);
        integer(176, style.dimclrd);
        integer(177, style.dimclre);
        integer(178, style.dimclrt);
        if (version > DRW::AC1014) {
            integer(179, style.dimadec);
        }
        if (version > DRW::AC1009) {
            if (version < DRW::AC1015)
                integer(270, legacyUnit);
            integer(271, style.dimdec);
            integer(272, style.dimtdec);
            integer(273, style.dimaltu);
            integer(274, style.dimalttd);
            integer(275, style.dimaunit);
        }
        if (version > DRW::AC1014) {
            integer(276, style.dimfrac);
            integer(277, style.dimlunit);
            integer(278, style.dimdsep);
            integer(279, style.dimtmove);
        }
        if (version > DRW::AC1009) {
            integer(280, style.dimjust);
            integer(281, style.dimsd1);
            integer(282, style.dimsd2);
            integer(283, style.dimtolj);
            integer(284, style.dimtzin);
            integer(285, style.dimaltz);
            integer(286, style.dimaltttz);
            if (version < DRW::AC1015)
                integer(287, legacyFit);
            integer(288, style.dimupt);
        }
        if (version > DRW::AC1014) {
            integer(289, style.dimatfit);
        }
        if (version > DRW::AC1018 && style.dimfxlon != 0
            && !codes.count(290))
            writer.writeBool(290, style.dimfxlon != 0);
        if (version >= DRW::AC1024 && !codes.count(295))
            writer.writeBool(295, style.dimtxtdirection != 0);
    }

    static void writeHandle(dxfWriter& writer, int code, std::uint32_t handle) {
        writer.writeUtf8String(code, dxfFieldHandleText(handle));
    }

    void writeReferences(dxfWriter& writer) const {
        if (version > DRW::AC1009 && !codes.count(340)) {
            if (hasStyleHandle) {
                writeHandle(writer, 340, styleHandle);
            } else {
                const auto row = styles.rows.find(dxfSymbolNameKey(style.dimtxsty));
                if (row != styles.rows.end())
                    writeHandle(writer, 340, row->second);
            }
        }
        if (version > DRW::AC1014) {
            const auto writeArrow = [&](int code, const UTF8STRING& name) {
                if (codes.count(code))
                    return;
                const auto emitted = arrows.find(code);
                if (emitted != arrows.end()) {
                    writeHandle(writer, code, emitted->second);
                } else if (!strict) {
                    const auto block = blocks.rows.find(dxfSymbolNameKey(name));
                    if (block != blocks.rows.end())
                        writeHandle(writer, code, block->second);
                }
            };
            writeArrow(341, style.dimldrblk);
            writeArrow(342, style.dimblk);
            writeArrow(343, style.dimblk1);
            writeArrow(344, style.dimblk2);
            if (!codes.count(371))
                writer.writeInt16(371, style.dimlwd);
            if (!codes.count(372))
                writer.writeInt16(372, style.dimlwe);
        }
        for (const auto& line : lines)
            writeHandle(writer, line.first, line.second);
    }

    void writeVariables(dxfWriter& writer) const {
        for (const auto& item : style.vars) {
            const DRW_Variant* value = item.second;
            if (!value)
                continue;
            const int code = value->code();
            if (code == 50 && value->type() == DRW_Variant::DOUBLE && value->d_val() == 0.0)
                continue;
            const auto* spec = findDxfDimstyleVariableSpec(code);
            if (!spec || version < spec->minimumVersion)
                continue;
            if (code == 340 && hasStyleHandle) {
                writeHandle(writer, code, styleHandle);
                continue;
            }
            if (code >= 341 && code <= 344) {
                const auto emitted = arrows.find(code);
                if (emitted != arrows.end()) {
                    writeHandle(writer, code, emitted->second);
                    continue;
                }
            }
            if (code >= 340 && code <= 347 && (strict || lines.count(code)))
                continue;
            if (!strict && version > DRW::AC1014 && code >= 5 && code <= 7) {
                const auto name = compatibleArrowNames.find(code + 337);
                if (name != compatibleArrowNames.end()) {
                    writer.writeUtf8String(code, name->second);
                    continue;
                }
            }
            switch (value->type()) {
            case DRW_Variant::STRING:
                // syncStructToVars supplies empty optional references. Keep
                // explicit "0" and nonempty source lexemes distinct from absence.
                if (code < 341 || code > 347 || value->c_str()[0] != '\0')
                    writer.writeUtf8String(code, value->c_str());
                break;
            case DRW_Variant::INTEGER:
                if (dxfDimstyleVariableIsBoolean(code))
                    writer.writeBool(code, value->i_val() != 0);
                else if (code == 90)
                    writer.writeInt32(code, value->i_val());
                else
                    writer.writeInt16(code, value->i_val());
                break;
            case DRW_Variant::INTEGER64: writer.writeInt64(code, value->i64_val()); break;
            case DRW_Variant::DOUBLE: writer.writeDouble(code, value->d_val()); break;
            default: break;
            }
        }
    }
};

} // namespace

bool dxfRW::writeDimstyle(DRW_Dimstyle *ent) {
    if (!preflightTableEntry(ent))
        return false;
    const auto reject = [this, ent](const char* code, const char* message) {
        recordOperationDiagnostic(DRW::OperationPhase::Tables,
            DRW::OperationCause::ValidationFailure, code, message, 0,
            false, ent->handle, ent->handle != DRW::NoHandle);
        return false;
    };
    DxfDimstyleOutput<decltype(m_sourceLinetypeTargetsByHandle), decltype(reject)> output{
        *ent, version, m_requireResolvedBlockOwners && version > DRW::AC1009,
        {m_sourceTextStyleNamesByHandle, m_writingContext.sourceHandleToWrittenTableMap, textStyleMap},
        {m_sourceBlockRecordNamesByHandle, m_sourceBlockRecordHandles, blockMap},
        m_sourceLinetypeTargetsByHandle, m_writingContext, reject};
    if (!output.validate() || !output.resolveResources())
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    for (const auto& name : output.pendingArrows) {
        if (!recordPendingDxfDimstyleBlockResource(name, ent->handle))
            return false;
    }
    DxfWriterRecordScope record(*writer);
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009 && !allocateDxfHandle(allocatedHandle))
        return false;
    writer->writeString(0, "DIMSTYLE");
    if (!dimstyleStd && dxfSymbolNameKey(ent->name) == "STANDARD")
        dimstyleStd = true;
    if (version > DRW::AC1009)
        writer->writeString(105, toHexStr(allocatedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1012)
        writer->writeString(330, "A");
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbDimStyleTableRecord");
        writer->writeUtf8String(2, ent->name);
    } else {
        writer->writeUtf8Caps(2, ent->name);
    }
    writer->writeInt16(70, ent->flags);
    output.writeScalars(*writer);
    output.writeReferences(*writer);
    output.writeVariables(*writer);
    if ((!ent->extData.empty() && !writeExtData(ent->extData))
        || writer->hasWriteError() || !recordEmittedDxfDimStyleName(ent->name)
        || !preflightDxfWrite() || !recordDxfTableRow() || !record.commit())
        return failDxfWrite();
    if (version == DRW::AC1024) {
        for (DxfDimstyleHeaderHandleSink* sink =
                 activeDxfDimstyleHeaderHandleSink;
             sink != nullptr; sink = sink->previous) {
            if (sink->owner == this) {
                sink->handles->push_back(allocatedHandle);
                break;
            }
        }
    }
    state.commit();
    return true;
}

bool dxfRW::writeView(DRW_View *ent){
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    const bool hasUcsReferences = ent != nullptr
        && (ent->namedUCS_ID != 0 || ent->baseUCS_ID != 0);
    const bool hasLiveSectionReference = ent != nullptr
        && ent->m_liveSectionHandle != 0u;
    if (!preflightTableEntry(ent)
        || !ent->validateDxf(version)
        // VIEW group 79 is part of the UCS payload only when group 72 is set.
        // Do not reject ordinary no-UCS records because the model's legacy
        // default orthographic type is nonzero; the field is not serialized.
        || (!ent->hasUCS && hasUcsReferences)
        || (version <= DRW::AC1014
            && (ent->hasUCS || ent->renderMode != 0u))
        || (ent->hasUCS
            && (ent->ucsOrthoType < 0 || ent->ucsOrthoType > 6))
        || (ent->baseUCS_ID != 0 && ent->ucsOrthoType == 0)
        || (ent->m_backgroundHandle != 0
            && std::find(m_resolvedBackgroundHandles.begin(),
                         m_resolvedBackgroundHandles.end(),
                         ent->m_backgroundHandle)
                == m_resolvedBackgroundHandles.end())
        || (ent->m_sunHandle != 0
            && (version < DRW::AC1021
                || std::find(m_resolvedSunHandles.begin(),
                             m_resolvedSunHandles.end(), ent->m_sunHandle)
                    == m_resolvedSunHandles.end()))
        || (hasLiveSectionReference
            && (version < DRW::AC1021
                || std::find(m_resolvedLiveSectionHandles.begin(),
                             m_resolvedLiveSectionHandles.end(),
                             ent->m_liveSectionHandle)
                    == m_resolvedLiveSectionHandles.end()))) {
        m_writeError = true;
        return false;
    }
    // R2007 added camera plottability, viewport lighting, and the background
    // and visual-style references. Do not silently discard populated state
    // when targeting an earlier VIEW table schema.
    if (version <= DRW::AC1018
        && (ent->cameraPlottable || !ent->m_useDefaultLights
            || ent->m_defaultLightingType != 1u
            || ent->m_brightness != 0.0 || ent->m_contrast != 0.0
            || ent->m_backgroundHandle != 0u
            || ent->m_visualStyleHandle != 0u)) {
        m_writeError = true;
        return false;
    }
    const std::uint32_t emittedBackgroundHandle =
        version > DRW::AC1018 && ent->m_backgroundHandle != 0u
            ? emittedReference(ent->m_backgroundHandle) : 0u;
    const std::uint32_t emittedVisualStyleHandle =
        version > DRW::AC1018 && ent->m_visualStyleHandle != 0u
            ? emittedReference(ent->m_visualStyleHandle) : 0u;
    const std::uint32_t emittedBaseUcsHandle =
        version > DRW::AC1009 && ent->hasUCS && ent->baseUCS_ID != 0u
            ? emittedReference(ent->baseUCS_ID) : 0u;
    const std::uint32_t emittedNamedUcsHandle =
        version > DRW::AC1009 && ent->hasUCS && ent->namedUCS_ID != 0u
            ? emittedReference(ent->namedUCS_ID) : 0u;
    const std::uint32_t emittedLiveSectionHandle =
        hasLiveSectionReference
            ? emittedReference(ent->m_liveSectionHandle) : 0u;
    const std::uint32_t emittedSunHandle =
        version > DRW::AC1018 && ent->m_sunHandle != 0u
            ? emittedReference(ent->m_sunHandle) : 0u;
    if ((ent->m_backgroundHandle != 0u
         && version > DRW::AC1018
         && (emittedBackgroundHandle == 0u
             || emittedBackgroundHandle == DRW::NoHandle))
        || (ent->m_visualStyleHandle != 0u
            && version > DRW::AC1018
            && (emittedVisualStyleHandle == 0u
                || emittedVisualStyleHandle == DRW::NoHandle))
        || (ent->baseUCS_ID != 0u && ent->hasUCS
            && version > DRW::AC1009
            && (emittedBaseUcsHandle == 0u
                || emittedBaseUcsHandle == DRW::NoHandle))
        || (ent->namedUCS_ID != 0u && ent->hasUCS
            && version > DRW::AC1009
            && (emittedNamedUcsHandle == 0u
                || emittedNamedUcsHandle == DRW::NoHandle))
        || (hasLiveSectionReference
            && (emittedLiveSectionHandle == 0u
                || emittedLiveSectionHandle == DRW::NoHandle))
        || (ent->m_sunHandle != 0u
            && (emittedSunHandle == 0u || emittedSunHandle == DRW::NoHandle)))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009) {
        const bool hasSourceHandle = ent->handle != 0u
            && ent->handle != DRW::NoHandle;
        if (hasSourceHandle) {
            const auto existing =
                m_writingContext.sourceHandleToWrittenTableMap.find(
                    ent->handle);
            if (m_writtenDxfViewTableSources.count(ent->handle) != 0u
                || m_writtenDxfSourceTableHandles.count(ent->handle) != 0u)
                return failDxfWrite();
            allocatedHandle = existing ==
                    m_writingContext.sourceHandleToWrittenTableMap.end()
                ? preallocateTableRecordHandle(ent->handle)
                : existing->second;
            if (allocatedHandle == 0u)
                return false;
        } else if (!allocateDxfHandle(allocatedHandle)) {
            return false;
        }
    }
    bool result = writer->writeString(0, "VIEW");
    if (version > DRW::AC1009) {
        writer->writeString(5, toHexStr(allocatedHandle));
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1009) {
        if (version > DRW::AC1012)
            writer->writeString(330, "6");
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbViewTableRecord");
        writer->writeUtf8String(2, ent->name);
    } else
        writer->writeUtf8Caps(2, ent->name);
    writer->writeInt16(70, ent->flags);
    writer->writeDouble(40, ent->size.y);
    writer->writeDouble(10, ent->center.x);
    writer->writeDouble(20, ent->center.y);
    writer->writeDouble(41, ent->size.x);
    writer->writeDouble(11, ent->viewDirectionFromTarget.x);
    writer->writeDouble(21, ent->viewDirectionFromTarget.y);
    writer->writeDouble(31, ent->viewDirectionFromTarget.z);
    writer->writeDouble(12, ent->targetPoint.x);
    writer->writeDouble(22, ent->targetPoint.y);
    writer->writeDouble(32, ent->targetPoint.z);
    writer->writeDouble(42, ent->lensLen);
    writer->writeDouble(43, ent->frontClippingPlaneOffset);
    writer->writeDouble(44, ent->backClippingPlaneOffset);
    writer->writeDouble(50, ent->twistAngle);
    writer->writeInt16(71, ent->viewMode);
    if (version > DRW::AC1009) {
        writer->writeInt16(281, static_cast<int>(ent->renderMode));
        // Boolean semantics do not change the 60-79 DXF wire width: these
        // flags are 16-bit integers, including in binary DXF.
        writer->writeInt16(72, ent->hasUCS ? 1 : 0);
        if (ent->hasUCS) {
            writer->writeDouble(110, ent->ucsOrigin.x);
            writer->writeDouble(120, ent->ucsOrigin.y);
            writer->writeDouble(130, ent->ucsOrigin.z);
            writer->writeDouble(111, ent->ucsXAxis.x);
            writer->writeDouble(121, ent->ucsXAxis.y);
            writer->writeDouble(131, ent->ucsXAxis.z);
            writer->writeDouble(112, ent->ucsYAxis.x);
            writer->writeDouble(122, ent->ucsYAxis.y);
            writer->writeDouble(132, ent->ucsYAxis.z);
            writer->writeInt16(79, ent->ucsOrthoType);
            writer->writeDouble(146, ent->ucsElevation);
        }
        if (version > DRW::AC1018)
            writer->writeInt16(73, ent->cameraPlottable ? 1 : 0);
    }
    if (version > DRW::AC1018) {
        writer->writeBool(292, ent->m_useDefaultLights);
        writer->writeInt16(282, ent->m_defaultLightingType);
        writer->writeDouble(141, ent->m_brightness);
        writer->writeDouble(142, ent->m_contrast);
        writer->writeInt16(63, static_cast<int>(ent->m_ambientColor));
        if (ent->m_backgroundHandle != 0)
            writer->writeString(332, toHexStr(emittedBackgroundHandle));
        if (hasLiveSectionReference)
            writer->writeString(334, toHexStr(emittedLiveSectionHandle));
        if (ent->m_visualStyleHandle != 0)
            writer->writeString(348, toHexStr(emittedVisualStyleHandle));
        if (ent->m_sunHandle != 0)
            writer->writeString(361, toHexStr(emittedSunHandle));
    }
    if (version > DRW::AC1009 && ent->hasUCS) {
        if (ent->baseUCS_ID != 0)
            writer->writeString(346, toHexStr(emittedBaseUcsHandle));
        if (ent->namedUCS_ID != 0)
            writer->writeString(345, toHexStr(emittedNamedUcsHandle));
    }
    if (!ent->extData.empty())
        result = writeExtData(ent->extData) && result;
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (version > DRW::AC1009 && ent->handle != 0u
        && ent->handle != DRW::NoHandle) {
        if (!bindDxfWriteSourceTableHandle(ent->handle, allocatedHandle))
            return false;
        const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
        try {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::ViewTableIdentityInsert, {},
                ent->handle, allocatedHandle, false});
            if (!m_writtenDxfViewTableSources.insert(ent->handle).second) {
                m_dxfWriteMutations.resize(mutationCheckpoint);
                return failDxfWrite();
            }
        } catch (...) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            return failDxfWrite();
        }
    }
    if (!preflightDxfWrite() || !recordDxfTableRow() || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeUCS(DRW_UCS *ent){
    if (ent == nullptr)
        return failDxfWrite();
    const auto isZeroPoint = [](const DRW_Coord& point) {
        return point.x == 0.0 && point.y == 0.0 && point.z == 0.0;
    };
    const auto samePoint = [](const DRW_Coord& left,
                              const DRW_Coord& right) {
        return left.x == right.x && left.y == right.y
            && left.z == right.z;
    };
    const bool hasLegacyOrigin = !isZeroPoint(ent->orthoOrigin);
    const bool hasOptions = !ent->orthographicOptions.empty();
    const bool oldTarget = version <= DRW::AC1014;
    // orthographicOptions is the canonical repeated DXF tuple vector.
    // orthoOrigin remains a compatibility projection of its first point. A
    // zero legacy field is also the default for vector-only API callers; a
    // conflicting nonzero mirror is ambiguous and must not be silently lost.
    const bool conflictingLegacyOrigin = hasOptions && hasLegacyOrigin
        && !samePoint(ent->orthoOrigin,
                      ent->orthographicOptions.front().point);
    const bool legacyOriginWithoutOption = !hasOptions && hasLegacyOrigin;
    if (ent->orthoType != 0 || ent->baseUcsHandle.ref != 0
        || (oldTarget && (hasOptions || hasLegacyOrigin
                          || ent->elevation != 0.0))
        || conflictingLegacyOrigin || legacyOriginWithoutOption)
        return failDxfWrite();
    if (!preflightTableEntry(ent)
        || !ent->validateDxf()) {
        return failDxfWrite();
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    bool result = true;
    const auto write = [&result](bool ok) { result = ok && result; };
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009) {
        allocatedHandle = remapObjectHandle(ent->handle);
        if (allocatedHandle != 0) {
            if (isDxfFixedOutputHandle(allocatedHandle)
                || !reserveHandle(allocatedHandle))
                return false;
        } else if (!allocateDxfHandle(allocatedHandle)) {
            return false;
        }
    }
    write(writer->writeString(0, "UCS"));
    if (version > DRW::AC1009) {
        write(writer->writeString(5, toHexStr(allocatedHandle)));
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1009) {
        if (version > DRW::AC1012)
            write(writer->writeString(330, "7"));
        write(writer->writeString(100, "AcDbSymbolTableRecord"));
        write(writer->writeString(100, "AcDbUCSTableRecord"));
        write(writer->writeUtf8String(2, ent->name));
    } else
        write(writer->writeUtf8Caps(2, ent->name));
    write(writer->writeInt16(70, ent->flags));
    write(writer->writeDouble(10, ent->origin.x));
    write(writer->writeDouble(20, ent->origin.y));
    write(writer->writeDouble(30, ent->origin.z));
    write(writer->writeDouble(11, ent->xAxisDirection.x));
    write(writer->writeDouble(21, ent->xAxisDirection.y));
    write(writer->writeDouble(31, ent->xAxisDirection.z));
    write(writer->writeDouble(12, ent->yAxisDirection.x));
    write(writer->writeDouble(22, ent->yAxisDirection.y));
    write(writer->writeDouble(32, ent->yAxisDirection.z));
    if (version > DRW::AC1014) {
        // The UCS DXF table-record contract documents group 79 as zero.
        // Nonzero shared/DWG state is refused above until its DXF mapping is
        // resolved independently from the repeated group-71 option tuples.
        write(writer->writeInt16(79, 0));
        write(writer->writeDouble(146, ent->elevation));
        for (const DRW_UCSOrthoPoint& option : ent->orthographicOptions) {
            write(writer->writeInt16(71, option.type));
            write(writer->writeDouble(13, option.point.x));
            write(writer->writeDouble(23, option.point.y));
            write(writer->writeDouble(33, option.point.z));
        }
    }
    if (!ent->extData.empty())
        result = writeExtData(ent->extData) && result;
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (!preflightDxfWrite() || !recordDxfTableRow() || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeAppId(DRW_AppId *ent){
    // APPID DXF records define groups 2 and 70 (plus the R2000+ subclass
    // marker).  unknown71 is retained for DWG compatibility only; group 71
    // has no documented APPID meaning, so do not emit an unqualified field.
    if (ent != nullptr && ent->unknown71 != 0)
        return failDxfWrite();
    if (!preflightTableEntry(ent)
        || !ent->validateDxf()) {
        m_writeError = true;
        return false;
    }
    const std::string strname = dxfSymbolNameKey(ent->name);
    // The built-in is serialized by writeTables before this callback. Bind
    // only that actual route, never a synthetic row requested elsewhere.
    if (strname == "ACAD") {
        // Non-flag metadata cannot be added to the already-written built-in
        // row. Its fixed-width flags can be backpatched after the callback.
        if (!ent->appData.empty() || !ent->extData.empty()
            || !ent->reactorHandles.empty() || ent->reactorCount() != 0
            || ent->xDictHandle != 0 || !ent->pendingAppIdResolutions.empty()
            || !ent->pendingLayerRefResolutions.empty())
            return failDxfWrite();
        auto* flagSink = activeDxfCanonicalAppIdFlagSink;
        if (flagSink == nullptr || flagSink->owner != this) {
            if (ent->flags != 0) return failDxfWrite();
        } else {
            if (flagSink->seen && flagSink->flags != ent->flags)
                return failDxfWrite();
            flagSink->seen = true;
            flagSink->flags = ent->flags;
        }
        if (version <= DRW::AC1009 || ent->handle == 0u || ent->handle == DRW::NoHandle)
            return true;
        if (m_registeredDxfXdataAppIds.count("ACAD") != 1u) return failDxfWrite();
        RecordStateScope state(*this);
        if (!bindDxfWriteSourceTableHandle(ent->handle, 0x12u)) return false;
        state.commit();
        return true;
    }
    if (m_registeredDxfXdataAppIds.count(strname) != 0) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009) {
        if (ent->handle == 0u || ent->handle == DRW::NoHandle) {
            if (!allocateDxfHandle(allocatedHandle)) return false;
        } else {
            allocatedHandle = preallocateTableRecordHandle(ent->handle);
            if (allocatedHandle == 0u) return false;
        }
    }
    bool result = writer->writeString(0, "APPID");
    if (version > DRW::AC1009) {
        result = writer->writeString(5, toHexStr(allocatedHandle)) && result;
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1009) {
        if (version > DRW::AC1014) {
            result = writer->writeString(330, "9") && result;
        }
        result = writer->writeString(100, "AcDbSymbolTableRecord") && result;
        result = writer->writeString(100, "AcDbRegAppTableRecord") && result;
        result = writer->writeUtf8String(2, ent->name) && result;
    } else {
        result = writer->writeUtf8Caps(2, ent->name) && result;
    }
    result = writer->writeInt16(70, ent->flags) && result;
    if (!ent->extData.empty())
        result = writeExtData(ent->extData) && result;
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (!preflightDxfWrite() || !recordDxfTableRow()
        || (version > DRW::AC1009 && ent->handle != 0u && ent->handle != DRW::NoHandle
            && !bindDxfWriteSourceTableHandle(ent->handle, allocatedHandle))
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    try {
        if (!m_registeredDxfXdataAppIds.insert(strname).second) {
            m_writeError = true;
            return false;
        }
    } catch (...) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

std::uint32_t dxfRW::remapEntityHandle(std::uint32_t sourceHandle) const {
    const auto it = m_writingContext.sourceHandleToMintedMap.find(sourceHandle);
    return it == m_writingContext.sourceHandleToMintedMap.end()
        ? sourceHandle : it->second;
}
