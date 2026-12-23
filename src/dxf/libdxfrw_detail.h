#ifndef LIBDXFRW_DETAIL_H
#define LIBDXFRW_DETAIL_H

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

#define FIRSTHANDLE 48


namespace drw_detail {

class DxfTableRowCounterScope;
class DxfWriterStreamCaptureScope;
struct DxfDimstyleHeaderHandleSink;
struct DxfCanonicalAppIdFlagSink;
struct LightListResolverContext;
struct LightPreviewContext;
struct WipeoutPreviewContext;
class DxfDictionaryEntryAdmission;
class DxfHeaderMaterialCapture;
struct DxfRenderingPublication;
enum class RawValType;
class RawSortEntsScope;

int dictionaryEntryCode(const DRW_Dictionary::Entry& entry,
                        int defaultCode) noexcept;
bool dxfAsciiNameEquals(std::string_view left,
                        std::string_view right) noexcept;
bool isDxfHandleReferenceCode(int code);
bool validateCapturedRawDxfObject(const DRW_RawDxfObject& object,
                                  bool binaryOutput,
                                  DxfClassifierProfile profile =
                                      DxfClassifierProfile::StandaloneSafe);
bool normalizedDxfInfiniteLineDirection(const DRW_Coord& input,
                                        DRW_Coord& unit) noexcept;
bool isDxfHexText(std::string_view text);
bool isValidDxfEedVariant(const DRW_Variant *value);
bool isSafeDxfRecordText(std::string_view text);
bool hasHatchGradientDxfPayload(const DRW_Hatch& hatch);
bool isSafeDxfMTextContent(const std::string& text);
bool isUtf8ScalarText(const std::string& text);
bool isFiniteDxfCoord(const DRW_Coord& point);
bool isValidDxfExtrusionDirection(const DRW_Coord& direction);
bool isValidDxfCircleGeometry(const DRW_Circle& circle);
bool isValidDxfArcGeometry(const DRW_Arc& arc);
bool isValidDxfEllipseGeometry(const DRW_Ellipse& ellipse);
bool isValidDxfLineWeight(DRW_LW_Conv::lineWidth value);
bool hasTypedProxyGraphics(const DRW_Entity& entity) noexcept;
bool sameDxfTableVariant(const DRW_Variant& a, const DRW_Variant& b);
bool sameDxfTableEntryApplicationData(const DRW_TableEntry& original, const DRW_TableEntry& copy);
LightListResolverContext* findLightListResolver(const dxfRW* writer) noexcept;
bool matchesLightPreview(const DRW_Entity& entity, DRW::Version targetVersion,
                         const std::string& targetCodePage);
bool isValidDxfEntityFields(const DRW_Entity& entity);
bool isValidDxfAppData(const std::list<std::list<DRW_Variant>>& appData);
// A top-level application group may arrive with or without its leading
// brace. Nested openers must carry the brace. Keep this grammar identical
// in the structural preflight, the typed preflight and actual emission.
struct DxfAppGroupState {
    bool opened = false;
    int depth = 0;

    bool marker(const DRW_Variant& data) {
        if (data.type() != DRW_Variant::STRING || data.content.s == nullptr)
            return false;
        const std::string& text = *data.content.s;
        if (!opened) {
            if (text.empty() || text == "}")
                return false;
            opened = true;
            depth = 1;
            return true;
        }
        if (text == "}")
            return --depth >= 0;
        return !text.empty() && text.front() == '{'
            && ++depth <= DRW::kMaxDxfApplicationGroupNesting;
    }
};

static inline int dxfAppReferenceCode(const std::list<DRW_Variant>& group) {
    if (group.empty())
        return 0;
    const auto& opener = group.front();
    if (opener.code() != 102 || opener.type() != DRW_Variant::STRING
        || opener.content.s == nullptr)
        return 0;
    std::string_view name(*opener.content.s);
    if (!name.empty() && name.front() == '{')
        name.remove_prefix(1);
    return name == "ACAD_REACTORS" ? 330 : name == "ACAD_XDICTIONARY" ? 360 : 0;
}

static inline bool hasDxfAppReferenceGroup(
        const std::list<std::list<DRW_Variant>>& appData, int code) {
    return std::any_of(appData.begin(), appData.end(), [code](const auto& group) {
        return dxfAppReferenceCode(group) == code;
    });
}

// A matched reader owns the next group boundary, even when it rejects the
// record. Keep alias lookup separate from invoking a reader or the raw fallback.
struct DxfReadRoute {
    using Handler = bool (dxfRW::*)();
    Handler handler;
    // Keep the aliases inside each static route. The two largest sets
    // (backgrounds and render settings) use all twelve entries.
    const char* names[12];

    template <std::size_t N, typename Match>
    static Handler find(const DxfReadRoute (&routes)[N], Match matches) {
        for (const auto& route : routes)
            for (const char* name : route.names) {
                if (!name)
                    break;
                if (matches(name))
                    return route.handler;
            }
        return nullptr;
    }
};

bool dxfKeywordEquals(std::string_view value, const char* keyword);
std::string dxfSymbolNameKey(std::string_view value);
bool insertDxfXdataAppIdsAtomically(
        std::unordered_set<std::string>& required,
        const std::vector<std::string>& appIds);
bool hasRawDxfSelfHandle(const DRW_RawDxfObject& object);
bool isDxfFixedOutputHandle(std::uint32_t handle);
void writeDxfEntityDisplayFields(dxfWriter& writer, DRW::Version version,
                                 const DRW_Entity& entity);
inline bool validDxfObjectHandle(std::uint32_t source, std::uint32_t emitted) {
    return source == 0u || (emitted != 0u && emitted != DRW::NoHandle
                           && !isDxfFixedOutputHandle(emitted));
}
bool checkedDxfHandleOffset(std::uint32_t base, std::uint32_t delta,
                            std::uint32_t& result) noexcept;
void writeDxfBinaryChunks(dxfWriter* writer,
                          const std::vector<std::uint8_t>& data);
std::string dxfFieldHandleText(std::uint32_t handle);
bool dxfFieldValuePayloadIsSuppressed(
    DRW::Version version, const DRW_CadValue& value);
const std::vector<std::uint8_t>* dxfFieldBinaryData(
    const DRW_CadValue& value);
bool canWriteDxfFieldValue(
    DRW::Version version, const DRW_CadValue& value);
bool writeDxfBinaryChunks(dxfWriter *writer, const std::string& data);
void writeDxfBinaryChunks(dxfWriter *writer, const std::vector<std::uint8_t>& data);
RawValType classifyDxfCode(int code,
                           DxfClassifierProfile profile =
                               DxfClassifierProfile::StandaloneSafe);
bool isDxfHandleReferenceCode(int code);
bool parseRawDxfHandleLexeme(std::string_view text, std::uint64_t& value);
bool updateRawDxfApplicationDepth(const DRW_Variant& value, int& depth);
bool isDxfBinaryChunkCode(int code);
bool isDxfHexString(std::string_view text);
bool isValidDxfHandleString(std::string_view text);
bool parseDxfIntegerString(const std::string& text, std::int64_t minimum,
                           std::int64_t maximum);
bool isValidDxfDoubleString(const std::string& text);
bool isValidRawDxfNumericString(RawValType type, const std::string& text);
bool isSafeAsciiDxfLexeme(const std::string& text);
bool isValidRawDxfMaterialColorLexeme(const std::string& text);
bool isValidRawDxfLexeme(int code, RawValType type,
                         const std::string& text,
                         bool opaqueApplicationSelf = false);
bool validateRawDxfGroups(const std::vector<DRW_Variant>& groups,
                          const std::vector<UTF8STRING>& rawValues,
                          bool hasRawValues,
                          bool binaryOutput,
                          bool allowRecordBoundaries,
                          DxfClassifierProfile profile =
                              DxfClassifierProfile::StandaloneSafe,
                          bool allowMaterialUnsignedColorValues = false,
                          bool allowVisualStyleUnsignedColorValues = false,
                          std::size_t* failedGroupIndex = nullptr);
bool validateCapturedRawDxfObject(const DRW_RawDxfObject& object,
                                  bool binaryOutput,
                                  DxfClassifierProfile profile);

constexpr std::string_view legacyDynamicConstraintLayerName =
    "*LayerNameForDynamicConstraint";

constexpr std::string_view dynamicConstraintLayerName = "*ADSK_CONSTRAINTS";

class DxfTableRowCounterScope final {
public:
    DxfTableRowCounterScope(std::size_t& count, bool& active) noexcept
        : m_count(count), m_active(active) {
        m_count = 0;
        m_active = true;
    }

    ~DxfTableRowCounterScope() {
        m_active = false;
        m_count = 0;
    }

    void reset() noexcept { m_count = 0; }
    std::size_t value() const noexcept { return m_count; }

    DxfTableRowCounterScope(const DxfTableRowCounterScope&) = delete;
    DxfTableRowCounterScope& operator=(const DxfTableRowCounterScope&) = delete;

private:
    std::size_t& m_count;
    bool& m_active;
};

class DxfWriterStreamCaptureScope final {
public:
    explicit DxfWriterStreamCaptureScope(dxfWriter& writer)
        : m_writer(writer), m_parent(writer.stream()) {
        if (m_parent != nullptr) {
            m_buffer.copyfmt(*m_parent);
            m_buffer.clear();
            m_writer.setStream(&m_buffer);
        }
    }

    ~DxfWriterStreamCaptureScope() { m_writer.setStream(m_parent); }

    bool valid() const noexcept {
        return m_parent != nullptr && m_buffer.good();
    }

    std::string bytes() const { return m_buffer.str(); }

    DxfWriterStreamCaptureScope(const DxfWriterStreamCaptureScope&) = delete;
    DxfWriterStreamCaptureScope& operator=(
        const DxfWriterStreamCaptureScope&) = delete;

private:
    dxfWriter& m_writer;
    std::ostream* m_parent;
    std::ostringstream m_buffer;
};

struct DxfDimstyleHeaderHandleSink {
    const dxfRW* owner;
    std::vector<std::uint32_t>* handles;
    DxfDimstyleHeaderHandleSink* previous;
};

extern thread_local DxfDimstyleHeaderHandleSink* activeDxfDimstyleHeaderHandleSink;

struct DxfCanonicalAppIdFlagSink {
    const dxfRW* owner;
    bool seen;
    int flags;
};

extern thread_local DxfCanonicalAppIdFlagSink* activeDxfCanonicalAppIdFlagSink;

struct LightListResolverContext {
    const dxfRW* writer;
    std::map<std::uint32_t, std::uint32_t> resolved;
    bool resolving = false;
    bool failed = false;
    LightListResolverContext* previous;
};

extern thread_local LightListResolverContext* lightListResolverContext;

struct LightPreviewContext {
    const dxfRW* writer;
    const DRW_Light* entity;
    bool armed;
    bool approved;
    bool resolving;
    LightPreviewContext* previous;
};

extern thread_local LightPreviewContext* lightPreviewContext;

struct WipeoutPreviewContext {
    const dxfRW* writer;
    const DRW_Wipeout* entity;
    bool armed;
};

extern thread_local WipeoutPreviewContext wipeoutPreviewContext;

class DxfDictionaryEntryAdmission {
public:
    bool accept(std::string_view key, std::uint64_t target) {
        return m_keys.insert(dxfSymbolNameKey(key)).second
            && (target == 0 || m_targets.insert(target).second);
    }
private:
    std::unordered_set<std::string> m_keys;
    std::unordered_set<std::uint64_t> m_targets;
};

class DxfHeaderMaterialCapture final : public DxfReadRecordObserver {
    dxfReader& reader;
    DxfReadRecordObserver* previous{nullptr};
    bool attached{false}, valid{true}, active{false}, gotValue{false};
    std::size_t nextOrdinal{0}, lastOffset{0};
    static DRW_DxfPhysicalRecordSpan span(const DxfReadRecordView& value) noexcept {
        return {value.ordinal, value.beginOffset, value.endOffset, value.ignoredComment};
    }
public:
    DRW_DxfHeaderMaterialSource result;
    DxfHeaderMaterialCapture(dxfReader& input, bool enabled) noexcept : reader(input) {
        if (!enabled) return;
        DxfReadRecordView first;
        if (!reader.currentRecordView(first) || first.code != 2 ||
            !dxfKeywordEquals(first.raw, "HEADER") || !first.ordinal ||
            first.endOffset <= first.beginOffset ||
            first.ordinal == (std::numeric_limits<std::size_t>::max)()) {
            valid = false;
        } else {
            result.sectionName = span(first);
            nextOrdinal = first.ordinal + 1u;
            lastOffset = first.endOffset;
        }
        result.binary = reader.isBinary();
        previous = reader.exchangeRecordObserver(this);
        attached = true;
    }
    ~DxfHeaderMaterialCapture() override { detach(); }
    void detach() noexcept {
        if (attached) { reader.exchangeRecordObserver(previous); attached = false; }
    }
    void observe(const DxfReadRecordView& value) noexcept override {
        if (previous) previous->observe(value);
        if (!valid) return;
        if (value.ordinal != nextOrdinal || value.endOffset <= value.beginOffset ||
            value.beginOffset != lastOffset ||
            value.ordinal == (std::numeric_limits<std::size_t>::max)()) {
            valid = false;
            return;
        }
        nextOrdinal = value.ordinal + 1u;
        lastOffset = value.endOffset;
        if (value.ignoredComment) return;
        if (value.code == 0 || value.code == 9) {
            if (active && !gotValue) valid = false;
            active = false;
            if (value.code == 0) { result.endMarker = span(value); return; }
            if (value.raw == "$CMATERIAL" || value.raw == "CMATERIAL") {
                if (result.present) { valid = false; return; }
                result.present = active = true;
                gotValue = false;
                result.dollarName = value.raw == "$CMATERIAL";
                result.variableName = span(value);
            }
            return;
        }
        if (!active) return;
        if (gotValue || value.code != 347 || value.kind != DxfReadRecordView::Text ||
            value.raw.empty() || value.raw.size() > result.handleLexeme.size()) {
            valid = false;
            return;
        }
        result.value = span(value);
        result.handleLength = value.raw.size();
        std::copy(value.raw.begin(), value.raw.end(), result.handleLexeme.begin());
        gotValue = true;
    }
    void finish() noexcept {
        result.version = reader.getSourceVersion();
        result.status = valid && result.endMarker.endOffset > result.endMarker.beginOffset
            ? DRW_DxfHeaderMaterialSource::Status::Complete
            : DRW_DxfHeaderMaterialSource::Status::Malformed;
        detach();
    }
};

struct DxfRenderingPublication {
    dxfRW::DxfRenderingSourceView view;
    const DRW_DxfVisualStyleProperties* visualProperties{nullptr};
};

enum class RawValType { Str, Int16, Int32, Int64, Dbl, Bool };

class RawSortEntsScope {
public:
    explicit RawSortEntsScope(bool sortRecord) : m_sortRecord(sortRecord) {}

    bool accept(const DRW_Variant& value) {
        m_sortKey = false;
        m_blockOwner = false;
        m_entityReference = false;
        const int code = value.code();
        if (code == 0) {
            if (!complete() || value.type() != DRW_Variant::STRING)
                return false;
            *this = RawSortEntsScope(
                dxfKeywordEquals(value.c_str(), "SORTENTSTABLE"));
            return true;
        }
        if (!m_sortRecord)
            return true;
        if (code == 102 && value.type() == DRW_Variant::STRING) {
            const char* const rawText = value.c_str();
            if (rawText == nullptr)
                return false;
            const std::string_view text(rawText);
            if (!text.empty() && text.front() == '{')
                ++m_appDepth;
            else if (text == "}" && m_appDepth != 0)
                --m_appDepth;
            return true;
        }
        if (m_appDepth != 0)
            return true;
        if (code == 100 && value.type() == DRW_Variant::STRING) {
            const char* const rawText = value.c_str();
            if (rawText == nullptr)
                return false;
            if (std::string_view(rawText) == "AcDbSortentsTable") {
                if (m_bodySeen)
                    return false;
                m_body = true;
                m_bodySeen = true;
            } else if (m_body) {
                if (!m_owner || m_pendingEntity)
                    return false;
                m_body = false;
                m_otherSubclass = true;
            }
            return true;
        }
        if (!m_body || (code != 330 && code != 331 && code != 5))
            return true;
        std::uint64_t handle = 0;
        if (value.type() != DRW_Variant::STRING
            || !parseRawDxfHandleLexeme(value.c_str(), handle))
            return false;
        if (code == 330) {
            if (m_owner || m_pendingEntity || m_entries != 0 || handle == 0)
                return false;
            m_owner = true;
            m_blockOwner = true;
        } else if (code == 331) {
            if (!m_owner || m_pendingEntity
                || m_entries >= DRW_SortEntsTable::kMaxEntries)
                return false;
            m_pendingEntity = true;
            m_entityReference = true;
        } else {
            if (!m_pendingEntity)
                return false;
            m_sortKey = true;
            m_pendingEntity = false;
            ++m_entries;
        }
        return true;
    }

    bool complete() const noexcept {
        return !m_sortRecord
            || (m_bodySeen && m_owner && !m_pendingEntity && m_appDepth == 0);
    }
    bool isSortKey() const noexcept { return m_sortKey; }
    bool isBlockOwner() const noexcept { return m_blockOwner; }
    bool isEntityReference() const noexcept { return m_entityReference; }
    bool isOpaqueHandleReference() const noexcept {
        return m_sortRecord && (m_appDepth != 0 || m_otherSubclass);
    }

private:
    bool m_sortRecord{false}, m_body{false}, m_bodySeen{false}, m_owner{false};
    bool m_pendingEntity{false}, m_sortKey{false}, m_otherSubclass{false};
    bool m_blockOwner{false}, m_entityReference{false};
    std::size_t m_entries{0}, m_appDepth{0};
};

constexpr unsigned char dxfAsciiUpper(unsigned char value){
    return value >= 'a' && value <= 'z'
        ? static_cast<unsigned char>(value - 'a' + 'A') : value;
}
template <typename Range, typename GetPointer>
static inline bool validateDxfXdataGroups(const Range& values, GetPointer getPointer,
                            std::vector<std::string>* appIds = nullptr){
    std::unordered_set<std::string> seenAppIds;
    std::size_t nesting = 0;
    bool inApplication = false;
    if (appIds != nullptr)
        appIds->clear();
    if (values.empty())
        return true;
    for (const auto& storedValue : values) {
        const DRW_Variant* value = getPointer(storedValue);
        if (value == nullptr)
            return false;
        if (value->code() == 1001) {
            if (value->type() != DRW_Variant::STRING
                || value->content.s == nullptr
                || value->content.s->empty() || nesting != 0)
                return false;
            if (appIds != nullptr) {
                std::string appId = dxfSymbolNameKey(*value->content.s);
                if (!seenAppIds.insert(appId).second)
                    return false;
                appIds->push_back(std::move(appId));
            } else if (!seenAppIds.insert(
                           dxfSymbolNameKey(*value->content.s)).second) {
                return false;
            }
            inApplication = true;
            continue;
        }
        if (!inApplication)
            return false;
        if (value->code() != 1002)
            continue;
        if (value->type() != DRW_Variant::STRING
            || value->content.s == nullptr)
            return false;
        if (*value->content.s == "{") {
            if (nesting >= DRW::kMaxDxfApplicationGroupNesting)
                return false;
            ++nesting;
        } else if (*value->content.s == "}") {
            if (nesting == 0)
                return false;
            --nesting;
        } else {
            return false;
        }
    }
    return inApplication && nesting == 0;
}
template <typename HandleRemapper>
static inline bool writeDxfFieldValue(dxfWriter* writer, DRW::Version version,
                        const DRW_CadValue& value,
                        const HandleRemapper& remapHandle,
                        bool mtextContent = false){
    if (writer == nullptr || !canWriteDxfFieldValue(version, value))
        return false;

    bool written = (version <= DRW::AC1018
                    || writer->writeInt32(93, value.m_formatFlags))
        && writer->writeInt32(90, value.m_dataType);
    if (!dxfFieldValuePayloadIsSuppressed(version, value)) {
        switch (value.m_dataType) {
        case 0:
        case 1:
            written = written && writer->writeInt32(91, value.m_value.i_val());
            break;
        case 2:
            written = written && writer->writeDouble(140, value.m_value.d_val());
            break;
        case 4:
            written = written && (mtextContent
                ? writer->writeUtf8MTextChunks(value.m_value.c_str(), 2, 1, 250u, 250u)
                : writer->writeUtf8String(1, value.m_value.c_str()));
            break;
        case 8: {
            const std::vector<std::uint8_t>* data = dxfFieldBinaryData(value);
            written = written && writer->writeInt32(
                92, static_cast<std::int32_t>(data->size()));
            if (written && !data->empty())
                writeDxfBinaryChunks(writer, *data);
            written = written && !writer->hasWriteError();
            break;
        }
        case 16:
        case 32: {
            const std::uint32_t dataSize = value.m_dataSize != 0
                ? value.m_dataSize
                : static_cast<std::uint32_t>(value.m_dataType == 16 ? 16 : 24);
            const DRW_Coord* coord = value.m_value.coord();
            written = written && writer->writeInt32(
                92, static_cast<std::int32_t>(dataSize))
                && writer->writeDouble(11, coord->x)
                && writer->writeDouble(21, coord->y);
            if (value.m_dataType == 32)
                written = written && writer->writeDouble(31, coord->z);
            break;
        }
        case 64: {
            const std::uint32_t handle = value.m_handle != 0
                ? value.m_handle
                : static_cast<std::uint32_t>(value.m_value.type()
                                               == DRW_Variant::INTEGER
                    ? value.m_value.i_val() : 0);
            if (handle == 0u || handle == DRW::NoHandle)
                return false;
            const std::uint32_t emittedHandle = remapHandle(handle);
            if (emittedHandle == 0u || emittedHandle == DRW::NoHandle)
                return false;
            written = written && writer->writeString(
                330, dxfFieldHandleText(emittedHandle));
            break;
        }
        default:
            return false;
        }
    }
    if (version > DRW::AC1018) {
        written = written && writer->writeInt32(94, value.m_unitType)
            && writer->writeUtf8String(300, value.m_formatString)
            && (value.m_unitType == 12
                || writer->writeUtf8String(302, value.m_valueString));
    }
    return written && (version <= DRW::AC1018
        || writer->writeUtf8String(304, "ACVALUE_END"));
}

} // namespace drw_detail

class dxfRW::RecordStateScope final {
public:
    class ObjectSection;
    enum class ObjectOrder { AppDataFirst, OwnerFirst, CheckedOwnerFirst };
    template<class Body>
    static bool writeObject(dxfRW& output, DRW_TableEntry& entry, const char* name,
                            ObjectOrder order, Body body);

    explicit RecordStateScope(dxfRW& owner, DRW_TableEntry *entry = nullptr)
        : m_owner(owner), m_entity(nullptr), m_entry(entry),
          m_handle(entry != nullptr ? entry->handle : 0),
          m_name(entry != nullptr ? entry->name : std::string()),
          m_mutationCheckpoint(owner.m_dxfWriteMutations.size()),
          m_lineTypesBefore(owner.m_writingContext.lineTypesMap.size()),
          m_pendingLTypeStylesBefore(owner.m_pendingLTypeStyleReferences.size()),
          m_pendingBlockRecordsBefore(owner.m_pendingBlockRecords.size()),
          m_wlayer0Before(owner.wlayer0),
          m_dimstyleStdBefore(owner.dimstyleStd),
          m_writingBlockBefore(owner.writingBlock),
          m_collectingBlockRecordsBefore(owner.m_collectingBlockRecords),
          m_imageDefBefore(owner.imageDef.size()),
          m_currHandleBefore(owner.currHandle),
          m_currentDxfBlockNameBefore(owner.m_currentDxfBlockName),
          m_dxfBlockSectionActiveBefore(owner.m_dxfBlockSectionActive),
          m_dxfBlockSectionCompleteBefore(owner.m_dxfBlockSectionComplete) {
        ++m_owner.m_recordStateScopeDepth;
    }

    explicit RecordStateScope(dxfRW& owner, DRW_Entity *entity)
        : m_owner(owner), m_entity(entity), m_entry(nullptr),
          m_handle(entity != nullptr ? entity->handle : 0),
          m_name(),
          m_mutationCheckpoint(owner.m_dxfWriteMutations.size()),
          m_lineTypesBefore(owner.m_writingContext.lineTypesMap.size()),
          m_pendingLTypeStylesBefore(owner.m_pendingLTypeStyleReferences.size()),
          m_pendingBlockRecordsBefore(owner.m_pendingBlockRecords.size()),
          m_wlayer0Before(owner.wlayer0),
          m_dimstyleStdBefore(owner.dimstyleStd),
          m_writingBlockBefore(owner.writingBlock),
          m_collectingBlockRecordsBefore(owner.m_collectingBlockRecords),
          m_imageDefBefore(owner.imageDef.size()),
          m_currHandleBefore(owner.currHandle),
          m_currentDxfBlockNameBefore(owner.m_currentDxfBlockName),
          m_dxfBlockSectionActiveBefore(owner.m_dxfBlockSectionActive),
          m_dxfBlockSectionCompleteBefore(owner.m_dxfBlockSectionComplete) {
        ++m_owner.m_recordStateScopeDepth;
    }

    RecordStateScope(const RecordStateScope&) = delete;
    RecordStateScope& operator=(const RecordStateScope&) = delete;

    ~RecordStateScope() {
        rollback();
        --m_owner.m_recordStateScopeDepth;
    }

    void commit(bool preserveEntityHandle = false) noexcept {
        if (m_entity != nullptr && !preserveEntityHandle)
            m_entity->handle = m_handle;
        m_committed = true;
    }

private:
    void rollback() noexcept {
        if (m_committed)
            return;
        if (m_entry != nullptr) {
            m_entry->handle = m_handle;
            using std::swap;
            swap(m_entry->name, m_name);
        }
        if (m_entity != nullptr)
            m_entity->handle = m_handle;
        while (m_owner.m_dxfWriteMutations.size() > m_mutationCheckpoint) {
            const DxfWriteMutation& mutation =
                m_owner.m_dxfWriteMutations.back();
            switch (mutation.kind) {
            case DxfWriteMutationKind::BlockMapInsert:
                m_owner.blockMap.erase(mutation.key);
                break;
            case DxfWriteMutationKind::TextStyleMapSet: {
                const auto it = m_owner.textStyleMap.find(mutation.key);
                if (mutation.hadPrevious) {
                    if (it != m_owner.textStyleMap.end())
                        it->second = mutation.previousHandle;
                } else {
                    m_owner.textStyleMap.erase(mutation.key);
                }
                break;
            }
            case DxfWriteMutationKind::SourceTextStyleNameInsert:
                m_owner.m_sourceTextStyleNamesByHandle.erase(
                    mutation.handle);
                break;
            case DxfWriteMutationKind::SourceLinetypeTargetInsert:
                m_owner.m_sourceLinetypeTargetsByHandle.erase(
                    mutation.handle);
                break;
            case DxfWriteMutationKind::SourceHandleInsert:
                m_owner.m_writingContext.sourceHandleToMintedMap.erase(
                    mutation.handle);
                break;
            case DxfWriteMutationKind::SourceTableRecordInsert:
                m_owner.m_writingContext.sourceHandleToWrittenTableMap.erase(
                    mutation.handle);
                break;
            case DxfWriteMutationKind::SourceTableIdentityInsert:
                m_owner.m_writtenDxfSourceTableHandles.erase(mutation.handle);
                m_owner.m_writtenDxfTableSourceHandles.erase(mutation.previousHandle);
                break;
            case DxfWriteMutationKind::ViewTableIdentityInsert:
                m_owner.m_writtenDxfViewTableSources.erase(mutation.handle);
                break;
            case DxfWriteMutationKind::SourceHandleErase:
                m_owner.m_writingContext.sourceHandleToMintedMap.emplace(
                    mutation.handle, mutation.previousHandle);
                break;
            case DxfWriteMutationKind::AmbiguousSourceHandleInsert:
                m_owner.m_writingContext.ambiguousSourceHandles.erase(
                    mutation.handle);
                break;
            case DxfWriteMutationKind::WrittenSourceEntityHandleInsert:
                m_owner.m_writingContext.writtenSourceEntityHandles.erase(
                    mutation.handle);
                break;
            case DxfWriteMutationKind::SourceObjectIdentityInsert:
                m_owner.m_writingContext.sourceHandleToWrittenObjectMap.erase(
                    mutation.handle);
                break;
            case DxfWriteMutationKind::WrittenDxfFieldSourceHandleInsert:
                m_owner.m_writtenDxfFieldSourceHandles.erase(mutation.handle);
                break;
            case DxfWriteMutationKind::ModelerSourceHandleInsert:
                m_owner.m_writingContext.modelerSourceHandleToMintedMap.erase(
                    mutation.handle);
                break;
            case DxfWriteMutationKind::ImageReactorInsert:
                if (mutation.imageDef != nullptr)
                    mutation.imageDef->reactors.erase(mutation.key);
                break;
            case DxfWriteMutationKind::ImageSourceReactorInsert: {
                const auto found = m_owner.m_regeneratedImageSourceReactors.find(mutation.imageDef);
                if (found != m_owner.m_regeneratedImageSourceReactors.end()) {
                    found->second.erase(mutation.handle);
                    if (found->second.empty()) m_owner.m_regeneratedImageSourceReactors.erase(found);
                }
                break;
            }
            case DxfWriteMutationKind::EmittedDxfBlockBodyInsert:
                m_owner.m_emittedDxfBlockBodyNames.erase(mutation.key);
                break;
            case DxfWriteMutationKind::EmittedDxfDimStyleNameInsert:
                m_owner.m_emittedDxfDimStyleNames.erase(mutation.key);
                break;
            case DxfWriteMutationKind::PendingDxfDimensionPictureBlockInsert:
                m_owner.m_pendingDxfDimensionPictureBlocks.erase(
                    mutation.key);
                break;
            case DxfWriteMutationKind::PendingDxfInsertBodyTargetInsert:
                m_owner.m_pendingDxfInsertBodyTargets.erase(mutation.key);
                break;
            case DxfWriteMutationKind::PendingDxfDimstyleBlockResourceInsert:
                m_owner.m_pendingDxfDimstyleBlockResources.erase(
                    mutation.key);
                break;
            }
            m_owner.m_dxfWriteMutations.pop_back();
        }
        m_owner.m_writingContext.lineTypesMap.resize(m_lineTypesBefore);
        m_owner.m_pendingLTypeStyleReferences.resize(m_pendingLTypeStylesBefore);
        m_owner.m_pendingBlockRecords.resize(m_pendingBlockRecordsBefore);
        m_owner.wlayer0 = m_wlayer0Before;
        m_owner.dimstyleStd = m_dimstyleStdBefore;
        m_owner.writingBlock = m_writingBlockBefore;
        m_owner.m_collectingBlockRecords = m_collectingBlockRecordsBefore;
        while (m_owner.imageDef.size() > m_imageDefBefore) {
            delete m_owner.imageDef.back();
            m_owner.imageDef.pop_back();
        }
        m_owner.currHandle = m_currHandleBefore;
        using std::swap;
        swap(m_owner.m_currentDxfBlockName, m_currentDxfBlockNameBefore);
        m_owner.m_dxfBlockSectionActive = m_dxfBlockSectionActiveBefore;
        m_owner.m_dxfBlockSectionComplete = m_dxfBlockSectionCompleteBefore;
        m_committed = true;
    }

    dxfRW& m_owner;
    DRW_Entity *m_entity;
    DRW_TableEntry *m_entry;
    std::uint32_t m_handle;
    std::string m_name;
    std::size_t m_mutationCheckpoint;
    std::size_t m_lineTypesBefore;
    std::size_t m_pendingLTypeStylesBefore;
    std::size_t m_pendingBlockRecordsBefore;
    bool m_wlayer0Before;
    bool m_dimstyleStdBefore;
    bool m_writingBlockBefore;
    bool m_collectingBlockRecordsBefore;
    std::size_t m_imageDefBefore;
    std::uint32_t m_currHandleBefore;
    std::string m_currentDxfBlockNameBefore;
    bool m_dxfBlockSectionActiveBefore;
    bool m_dxfBlockSectionCompleteBefore;
    bool m_committed {false};
};

class dxfRW::WholeOperationScope final {
public:
    explicit WholeOperationScope(dxfRW& owner) noexcept
        : m_owner(owner), m_admitted(!owner.m_wholeOperationActive) {
        if (m_admitted) {
            m_owner.m_wholeOperationActive = true;
            m_owner.m_readTokenBudgetActive = false;
            m_owner.m_readInputByteBudgetActive = false;
            m_owner.m_readDecodeWorkBudgetActive = false;
            m_owner.m_readTextObservationsActive = false;
        } else if (m_owner.m_dxfWriteInspecting) {
            // A read/write attempted by a write inspector invalidates the
            // outer attempt even if the callback ignores the nested false
            // result. Ordinary callbacks and the consumer finalizer keep
            // their established non-mutating whole-operation rejection.
            m_owner.m_writeError = true;
        }
    }
    ~WholeOperationScope() noexcept {
        if (m_admitted) {
            if (m_owner.m_readTextObservationsActive && m_owner.reader != nullptr)
                m_owner.m_textReadObservations = m_owner.reader->textReadObservations();
            m_owner.m_readTextObservationsActive = false;
            m_owner.m_dxfWriteFinalizing = false;
            m_owner.m_readTokenBudgetActive = false;
            m_owner.m_readInputByteBudgetActive = false;
            m_owner.m_readDecodeWorkBudgetActive = false;
            m_owner.m_wholeOperationActive = false;
        }
    }
    bool admitted() const noexcept { return m_admitted; }
    WholeOperationScope(const WholeOperationScope&) = delete;
    WholeOperationScope& operator=(const WholeOperationScope&) = delete;

private:
    dxfRW& m_owner;
    const bool m_admitted;
};

class dxfRW::WriteAttemptScope final {
public:
    struct File;
    explicit WriteAttemptScope(dxfRW& owner) noexcept : m_owner(owner) {
        // A rejected nested operation is never admitted to this scope, so it
        // cannot erase the last report. Every admitted attempt, including an
        // early validation failure, starts with a fresh omission snapshot.
        m_owner.m_leftOut.clear();
        m_owner.m_dxfWriteAttemptActive = true;
        m_owner.m_dxfNoRawSectionsSelected = m_owner.m_dxfNoRawSectionsPolicy;
        m_owner.m_mPolygonPolylinePathsOnlySelected = m_owner.m_mPolygonPolylinePathsOnly;
        m_owner.m_dxfNoRawSectionsObserved = false;

    }
    ~WriteAttemptScope() noexcept {
        if (!m_committed) {
            // Constructed before any record scope: their journals and borrowed
            // records have already unwound. Dispose the writer before deleting
            // session-owned definitions; never retain caller pointers here.
            m_owner.writer.reset();
            m_owner.m_writeError = true;
            m_owner.discardDxfWriteResults();
        }
        m_owner.m_dxfNoRawSectionsSelected = false;
        m_owner.m_dxfNoRawSectionsObserved = false;
        m_owner.m_dxfWriteAttemptActive = false;
    }
    void commit() noexcept { m_committed = true; }
    WriteAttemptScope(const WriteAttemptScope&) = delete;
    WriteAttemptScope& operator=(const WriteAttemptScope&) = delete;
private:
    dxfRW& m_owner;
    bool m_committed {false};
};

class dxfRW::EntityRecordScope final {
public:
    EntityRecordScope(dxfRW& owner, DRW_Entity *entity,
                      bool preserveEntityHandle = false)
        : m_owner(owner), m_writer(owner.writer.get()), m_state(owner, entity),
          m_record(*owner.writer),
          m_preserveEntityHandle(preserveEntityHandle) {}

    EntityRecordScope(dxfRW& owner, DRW_TableEntry *entry)
        : m_owner(owner), m_writer(owner.writer.get()), m_state(owner, entry),
          m_record(*owner.writer) {}

    EntityRecordScope(const EntityRecordScope&) = delete;
    EntityRecordScope& operator=(const EntityRecordScope&) = delete;

    bool commit() noexcept {
        if (m_finished)
            return m_succeeded;
        m_finished = true;
        if (m_owner.m_writeError || m_writer == nullptr) {
            return false;
        }
        if (m_writer->hasWriteError()) {
            // Record-scope abort restores the writer's prior local error bit.
            // Preserve the failure on the enclosing dxfRW operation before
            // that cleanup, or a failed staged entity could be silently
            // omitted while the whole drawing continues to publish.
            m_owner.m_writeError = true;
            return false;
        }
        try {
            if (!m_record.commit()) {
                m_owner.m_writeError = true;
                return false;
            }
            m_state.commit(m_preserveEntityHandle);
            m_succeeded = true;
            return true;
        } catch (...) {
            m_owner.m_writeError = true;
            return false;
        }
    }

    ~EntityRecordScope() noexcept {
        commit();
    }

private:
    dxfRW& m_owner;
    dxfWriter *m_writer;
    RecordStateScope m_state;
    DxfWriterRecordScope m_record;
    bool m_preserveEntityHandle {false};
    bool m_finished {false};
    bool m_succeeded {false};
};

using drw_detail::canWriteDxfFieldValue;
using drw_detail::checkedDxfHandleOffset;
using drw_detail::classifyDxfCode;
using drw_detail::dictionaryEntryCode;
using drw_detail::dxfAsciiNameEquals;
using drw_detail::dxfAsciiUpper;
using drw_detail::dxfFieldBinaryData;
using drw_detail::dxfFieldHandleText;
using drw_detail::dxfFieldValuePayloadIsSuppressed;
using drw_detail::dxfKeywordEquals;
using drw_detail::dxfSymbolNameKey;
using drw_detail::findLightListResolver;
using drw_detail::hasHatchGradientDxfPayload;
using drw_detail::hasTypedProxyGraphics;
using drw_detail::insertDxfXdataAppIdsAtomically;
using drw_detail::isDxfFixedOutputHandle;
using drw_detail::isDxfHandleReferenceCode;
using drw_detail::isDxfHexString;
using drw_detail::isDxfHexText;
using drw_detail::isFiniteDxfCoord;
using drw_detail::isSafeAsciiDxfLexeme;
using drw_detail::isSafeDxfMTextContent;
using drw_detail::isSafeDxfRecordText;
using drw_detail::isUtf8ScalarText;
using drw_detail::isValidDxfAppData;
using drw_detail::isValidDxfArcGeometry;
using drw_detail::isValidDxfCircleGeometry;
using drw_detail::isValidDxfDoubleString;
using drw_detail::isValidDxfEedVariant;
using drw_detail::isValidDxfEllipseGeometry;
using drw_detail::isValidDxfEntityFields;
using drw_detail::isValidDxfExtrusionDirection;
using drw_detail::isValidDxfHandleString;
using drw_detail::isValidDxfLineWeight;
using drw_detail::isValidRawDxfLexeme;
using drw_detail::isValidRawDxfMaterialColorLexeme;
using drw_detail::isValidRawDxfNumericString;
using drw_detail::matchesLightPreview;
using drw_detail::normalizedDxfInfiniteLineDirection;
using drw_detail::parseDxfIntegerString;
using drw_detail::hasRawDxfSelfHandle;
using drw_detail::parseRawDxfHandleLexeme;
using drw_detail::sameDxfTableEntryApplicationData;
using drw_detail::sameDxfTableVariant;
using drw_detail::updateRawDxfApplicationDepth;
using drw_detail::validateCapturedRawDxfObject;
using drw_detail::validateDxfXdataGroups;
using drw_detail::validateRawDxfGroups;
using drw_detail::writeDxfBinaryChunks;
using drw_detail::writeDxfFieldValue;

using drw_detail::DxfCanonicalAppIdFlagSink;
using drw_detail::DxfDictionaryEntryAdmission;
using drw_detail::DxfDimstyleHeaderHandleSink;
using drw_detail::DxfHeaderMaterialCapture;
using drw_detail::DxfRenderingPublication;
using drw_detail::DxfTableRowCounterScope;
using drw_detail::DxfWriterStreamCaptureScope;
using drw_detail::LightListResolverContext;
using drw_detail::LightPreviewContext;
using drw_detail::RawSortEntsScope;
using drw_detail::RawValType;
using drw_detail::WipeoutPreviewContext;

using drw_detail::legacyDynamicConstraintLayerName;
using drw_detail::dynamicConstraintLayerName;
using drw_detail::activeDxfDimstyleHeaderHandleSink;
using drw_detail::activeDxfCanonicalAppIdFlagSink;
using drw_detail::lightListResolverContext;
using drw_detail::lightPreviewContext;
using drw_detail::wipeoutPreviewContext;

template <class Inspector>
bool dxfRW::commitDxfWriteSection(DxfWriterRecordScope& record,
                                  Inspector&& inspector){
    if (!m_dxfStagedOutputAuthentication)
        return record.commit(std::forward<Inspector>(inspector));
    return record.commit(std::forward<Inspector>(inspector),
        [this](std::streamoff offset, std::string_view bytes) {
            return verifyDxfStagedOutputRange(offset, bytes);
        });
}

template <typename Range, typename GetPointer>
bool dxfRW::writeExtDataRange(const Range& ed, GetPointer getPointer){
    if (!preflightDxfWrite()) {
        m_writeError = true;
        return false;
    }

    // Validate the complete EED vector before emitting its first group.  EED
    // is appended to an already-open record, so validating as we write can
    // leave a syntactically incomplete record when a later variant is bad.
    const auto isValid = [](const DRW_Variant* value) {
        if (!isValidDxfEedVariant(value)) return false;
        return value->code() != 1070
            || (value->content.i >= std::numeric_limits<std::int16_t>::min()
                && value->content.i <= std::numeric_limits<std::uint16_t>::max());
    };
    for (const auto& storedValue : ed) {
        const DRW_Variant* value = getPointer(storedValue);
        if (binFile && value != nullptr && value->code() == 1070
            && value->type() == DRW_Variant::INTEGER
            && value->content.i > std::numeric_limits<std::int16_t>::max()) {
            // Binary DXF carries the bits but no signedness marker; typed
            // readback canonicalizes them to int16_t. Preserve callers' exact
            // numeric value by refusing this projection before any XDATA is
            // written. Opaque/raw writers still transport the two-byte bits.
            recordOperationDiagnostic(DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "xdata-1070-binary-numeric-loss",
                "a positive group-1070 value above 32767 cannot survive typed Binary DXF readback");
            m_writeError = true;
            return false;
        }
        if (!isValid(value)) {
            m_writeError = true;
            return false;
        }
    }

    try {
        std::vector<std::string> applicationIds;
        if (!validateDxfXdataGroups(ed, getPointer, &applicationIds)) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "xdata-group-structure",
                "XDATA must have unique APPID groups and balanced controls");
            m_writeError = true;
            return false;
        }
        if (!insertDxfXdataAppIdsAtomically(
                m_requiredDxfXdataAppIds, applicationIds)) {
            m_writeError = true;
            return false;
        }
    } catch (...) {
        m_writeError = true;
        return false;
    }

    // The public typed XDATA strings are semantic UTF-8, not source bytes.
    // Validate the selected encoded representation before the first group is
    // emitted: source-codepage bytes and lossy supplementary fallbacks cannot
    // be silently published as successful text conversion. Tolerant reading
    // and opaque raw replay remain separate contracts.
    try {
        DRW_TextCodec verification;
        verification.setVersion(version, true);
        verification.setCodePage(writer->getCodePage(), true);
        for (const auto& storedValue : ed) {
            const DRW_Variant* value = getPointer(storedValue);
            const int code = value->code();
            if (code != 1000 && code != 1001 && code != 1003)
                continue;
            const std::string& text = *value->content.s;
            if (!isUtf8ScalarText(text) || !isSafeDxfRecordText(text)) {
                recordOperationDiagnostic(DRW::OperationPhase::Validation,
                    DRW::OperationCause::ValidationFailure, "xdata-text-encoding",
                    "typed XDATA text must contain valid UTF-8 scalar values");
                m_writeError = true;
                return false;
            }
            std::string encodedStorage;
            std::string_view encoded(text.data(), text.size());
            if (!writer->usesCompatibleModernDxfUtf8() || !binFile) {
                encodedStorage = writer->fromUtf8String(text);
                encoded = std::string_view(encodedStorage.data(),
                                           encodedStorage.size());
            }
            if ((code == 1000 && encoded.size() > 255u)
                || (code == 1001 && encoded.size() > 31u)) {
                recordOperationDiagnostic(DRW::OperationPhase::Validation,
                    DRW::OperationCause::ValidationFailure, "xdata-text-length",
                    "encoded XDATA text exceeds its group byte limit");
                m_writeError = true;
                return false;
            }
            if (verification.toUtf8(encoded, !binFile) != text) {
                recordOperationDiagnostic(DRW::OperationPhase::Validation,
                    DRW::OperationCause::ValidationFailure, "xdata-text-encoding",
                    "typed XDATA text cannot be represented losslessly by the target codec");
                m_writeError = true;
                return false;
            }
        }
    } catch (...) {
        m_writeError = true;
        return false;
    }

    bool success = true;
    const auto recordResult = [&success, this](bool result) {
        if (!result) {
            success = false;
            m_writeError = true;
        }
    };
    const auto writeBinaryHex = [this](std::string_view hex) {
        if (!isDxfHexText(hex)
            || hex.size() / 2u > DRW::kMaxDxfBinaryPayloadBytes)
            return false;
        if (hex.empty())
            return writer->writeString(1004, std::string_view{});
        constexpr std::size_t kHexChunkLength = 2u * 127u;
        for (std::size_t offset = 0; offset < hex.size();
             offset += kHexChunkLength) {
            const std::size_t count = std::min(kHexChunkLength,
                                               hex.size() - offset);
            if (!writer->writeString(1004, hex.substr(offset, count)))
                return false;
        }
        return true;
    };
    const auto writeBinaryBytes = [this](
            const std::vector<std::uint8_t>& bytes) {
        if (bytes.size() > DRW::kMaxDxfBinaryPayloadBytes)
            return false;
        if (bytes.empty())
            return writer->writeString(1004, std::string_view{});
        static constexpr char hexDigits[] = "0123456789ABCDEF";
        constexpr std::size_t kChunkBytes = 127u;
        char encoded[kChunkBytes * 2u];
        for (std::size_t offset = 0; offset < bytes.size();
             offset += kChunkBytes) {
            const std::size_t count = std::min(kChunkBytes,
                                               bytes.size() - offset);
            for (std::size_t i = 0; i < count; ++i) {
                const std::uint8_t byte = bytes[offset + i];
                encoded[2u * i] = hexDigits[byte >> 4u];
                encoded[2u * i + 1u] = hexDigits[byte & 0x0Fu];
            }
            if (!writer->writeString(
                    1004, std::string_view(encoded, count * 2u)))
                return false;
        }
        return true;
    };

    try {
        for (const auto& storedValue : ed) {
            const DRW_Variant* it = getPointer(storedValue);
            if (it == nullptr) {
                recordResult(false);
                continue;
            }
            switch (it->code()) {
                case 1000:
                case 1001:
                case 1003: {
                    const int cc = it->code();
                    if (it->type() != DRW_Variant::STRING
                        || it->content.s == nullptr) {
                        recordResult(false);
                        break;
                    }
                    recordResult(writer->writeUtf8String(
                        cc, *it->content.s));
                    break;
                }
                case 1002:
                    recordResult(writer->writeString(1002, *it->content.s));
                    break;
                case 1005: {
                    if (it->type() != DRW_Variant::STRING
                        || it->content.s == nullptr) {
                        recordResult(false);
                        break;
                    }
                    const std::string& text = *it->content.s;
                    std::uint32_t sourceHandle = 0;
                    const bool validHandle = DxfHex::parse(
                        text.data(), text.data() + text.size(), sourceHandle);
                    if (m_referenceResolver) {
                        if (validHandle && sourceHandle != 0u) {
                            const std::uint32_t emitted =
                                resolveReference(sourceHandle);
                            recordResult(writer->writeString(
                                1005, toHexStr(emitted)));
                        } else {
                            // A literal zero is not an absent optional edge;
                            // malformed legacy spellings are opaque data.
                            // Match the bundled facade's resolver contract.
                            recordResult(writer->writeString(1005, text));
                        }
                        break;
                    }
                    if (!validHandle) {
                        recordResult(false);
                        break;
                    }
                    const std::string outputHandle = toHexStr(
                        remapObjectHandle(sourceHandle));
                    recordResult(writer->writeString(1005, outputHandle));
                    break;
                }
                case 1004:
                    // DXF code 1004 is binary chunk data; emitted as a
                    // hex-encoded string. Both BINARY (from DWG path) and
                    // STRING (from a DXF round-trip that already hex-encoded
                    // the bytes) variants are accepted.
                    if (it->type() == DRW_Variant::BINARY) {
                        const std::vector<std::uint8_t>* bytes =
                            it->content.b;
                        if (bytes == nullptr
                            || bytes->size() > DRW::kMaxDxfBinaryPayloadBytes) {
                            recordResult(false);
                            break;
                        }
                        recordResult(writeBinaryBytes(*bytes));
                    } else if (it->type() == DRW_Variant::STRING
                               && it->content.s != nullptr
                               && isDxfHexText(*it->content.s)) {
                        recordResult(writeBinaryHex(*it->content.s));
                    } else {
                        recordResult(false);
                    }
                    break;
                case 1010:
                case 1011:
                case 1012:
                case 1013:
                    if (it->type() != DRW_Variant::COORD
                        || it->content.v == nullptr
                        || !std::isfinite(it->content.v->x)
                        || !std::isfinite(it->content.v->y)
                        || !std::isfinite(it->content.v->z)) {
                        recordResult(false);
                        break;
                    }
                    recordResult(writer->writeDouble(
                        it->code(), it->content.v->x));
                    recordResult(writer->writeDouble(
                        it->code()+10, it->content.v->y));
                    recordResult(writer->writeDouble(
                        it->code()+20, it->content.v->z));
                    break;
                case 1040:
                case 1041:
                case 1042:
                    recordResult(it->type() == DRW_Variant::DOUBLE
                        && std::isfinite(it->content.d)
                        && writer->writeDouble(it->code(), it->content.d));
                    break;
                case 1070:
                    recordResult(it->type() == DRW_Variant::INTEGER
                        && writer->writeInt16(it->code(), it->content.i));
                    break;
                case 1071:
                    if (it->type() == DRW_Variant::INTEGER) {
                        recordResult(writer->writeInt32(
                            it->code(), it->content.i));
                    } else if (it->type() == DRW_Variant::INTEGER64) {
                        const std::int64_t value = it->content.i64;
                        recordResult(
                            value >= std::numeric_limits<std::int32_t>::min()
                            && value <= std::numeric_limits<std::int32_t>::max()
                            && writer->writeInt32(
                                it->code(), static_cast<std::int32_t>(value)));
                    } else {
                        recordResult(false);
                    }
                    break;
                default:
                    break;
            }
        }
    } catch (...) {
        m_writeError = true;
        return false;
    }
    return success && !writer->hasWriteError();
}

template <typename T, typename AddFn>
bool dxfRW::processRawCapturedObject(const char* debugName, AddFn addTyped){
    DRW_DBG(debugName);
    int code;
    T data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            addTyped(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

#endif // LIBDXFRW_DETAIL_H
