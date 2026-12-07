/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdwgr.h"
#include <cstdio>
#include <cmath>
#include <typeinfo>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <cstring>
#include <exception>
#include <functional>
#include <limits>
#include <sstream>
#include <set>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>
#include "intern/drw_dbg.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgreader.h"
#include "intern/dwgreaderR1_40.h"
#include "intern/dwgreaderR11.h"
#include "intern/dwgwriter.h"
#include "intern/dwgwriter15.h"
#include "intern/dwgwriter18.h"
#include "intern/dwgwriter21.h"
#include "intern/dwgwriter24.h"
#include "intern/dwgwriter27.h"
#include "intern/dwgwriter32.h"
#include "intern/dwgreader15.h"
#include "intern/dwgreader18.h"
#include "intern/dwgreader21.h"
#include "intern/dwgreader24.h"
#include "intern/dwgreader27.h"
#include "intern/dwgreader32.h"
#include "intern/dwg_dxf_output_transaction.h"
#include "intern/dwgsafety.h"
#include "intern/drw_reserve.h"
#include "intern/dwgutil.h"
#include "intern/dx_ac1027_material_wire.h"
#include "intern/dx_ac1027_plotstyle_wire.h"
#include "intern/dxfmaterial.h"

bool drwInspectDwgAc1024PlotStyleSourceFrame(const DRW_UnsupportedObject& raw,
                                             bool dictionary, std::uint32_t owner,
                                             std::uint32_t placeholder) noexcept {
    if (!raw.m_handle || raw.m_handle == DRW::NoHandle || !owner || owner == DRW::NoHandle
        || !placeholder || placeholder == DRW::NoHandle || raw.m_handle == owner
        || (dictionary ? (raw.m_handle == placeholder || owner == placeholder)
                       : raw.m_handle != placeholder)) return false;
    return dx_ac1024_plotstyle_wire::matches(raw, dictionary, owner, placeholder)
        || dx_ac1024_plotstyle_wire::matchesOneReactor(raw, dictionary, owner, placeholder)
        || dx_ac1024_plotstyle_wire::matchesAbsoluteOneReactor(raw, dictionary, owner, placeholder);
}

bool drwInspectDwgMaterialSourceFrame(const DRW_UnsupportedObject& raw,
                                      const DRW_Material& typed,
                                      DRW::Version version) noexcept {
    return (version == DRW::AC1024 || version == DRW::AC1027) &&
        dx_material_wire_detail::matches(raw, typed, version);
}

bool drwInspectDwgMaterialSourceState(const DRW_UnsupportedObject& raw,
                                      const DRW_Material& typed,
                                      DRW::Version version) noexcept {
    if (!drwInspectDwgMaterialSourceFrame(raw, typed, version)) return false;
    try {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer buffer(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
        dwgBuffer type = buffer.forkIndependent();
        if (type.getObjType(version) != raw.m_objectType || !type.isGood()) return false;
        struct SourceMaterial : DRW_Material { using DRW_Material::parseDwg; } parsed;
        if (!parsed.parseDwg(version, &buffer, raw.m_bodyBitSize) ||
            !parsed.hasCompleteDwgSemanticFields()) return false;
        return parsed.tType == typed.tType && parsed.handle == typed.handle &&
            parsed.parentHandle == typed.parentHandle && parsed.name == typed.name &&
            parsed.flags == typed.flags && parsed.xDictHandle == typed.xDictHandle &&
            parsed.reactorHandles == typed.reactorHandles &&
            parsed.reactorCount() == typed.reactorCount() &&
            parsed.extensionDictionaryFlag() == typed.extensionDictionaryFlag() &&
            parsed.hasDataStorageBinaryData() == typed.hasDataStorageBinaryData() &&
            parsed.hasDwgCommonLinkTail() == typed.hasDwgCommonLinkTail() &&
            parsed.pendingAppIdResolutions.empty() && typed.pendingAppIdResolutions.empty() &&
            parsed.pendingLayerRefResolutions.empty() && typed.pendingLayerRefResolutions.empty() &&
            parsed.appData.empty() && parsed.extData.empty() &&
            dxfMaterial::sameState(parsed, typed);
    } catch (...) { return false; }
}

bool drwInspectDwgMaterialDictionarySourceFrame(const DRW_UnsupportedObject& raw,
                                                const DRW_Dictionary& typed,
                                                std::uint32_t root,
                                                DRW::Version version) noexcept {
    return root != 0u && root != DRW::NoHandle && typed.handle != 0u &&
        typed.handle != DRW::NoHandle && typed.parentHandle == root &&
        typed.hardOwner == 0 && typed.cloning == 1 &&
        typed.reactorCount() == raw.m_numReactors &&
        typed.reactorHandles == raw.m_reactorHandles &&
        typed.xDictHandle == 0u && !typed.hasDataStorageBinaryData() &&
        typed.appData.empty() && typed.extData.empty() &&
        (version == DRW::AC1024 || version == DRW::AC1027) &&
        dx_material_wire_detail::dictionary(raw, typed, root, version);
}

bool drwInspectDwgMaterialRootSourceFrame(const DRW_UnsupportedObject& raw,
                                         const DRW_Dictionary& typed,
                                         std::uint32_t materialDictionary,
                                         DRW::Version version) noexcept {
    return version == DRW::AC1024 &&
        dx_material_wire_detail::rootDictionary(raw, typed, materialDictionary);
}

bool drwInspectDwgAc1024LayerMaterialSource(const DRW_UnsupportedObject& raw,
                                            const DRW_Layer& typed,
                                            std::uint32_t material) noexcept {
    if (raw.m_version != DRW::AC1024 || raw.m_objectType != 51 || raw.m_isEntity ||
        raw.m_isCustomClass || !raw.m_handle || raw.m_handle == DRW::NoHandle ||
        raw.m_handle != typed.handle || raw.m_parentHandle != typed.parentHandle ||
        raw.m_rawBytes.empty() || raw.m_rawBytes.size() > 1024u || !raw.m_bodyBitSize ||
        raw.m_bodyBitSize >= raw.m_rawBytes.size() * 8u || !material || material == DRW::NoHandle ||
        typed.materialHandle.rawCode != DRW::DwgHardPointer ||
        typed.materialHandle.code != DRW::DwgHardPointer || typed.materialHandle.ref != material ||
        typed.materialHandle.ref64 != material) return false;
    try {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        codec.resetAccumulatedDecodeIssues();
        dwgBuffer buffer(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
        struct SourceLayer : DRW_Layer { using DRW_Layer::parseDwg; } parsed;
        if (!parsed.parseDwg(DRW::AC1024, &buffer, raw.m_bodyBitSize) || !buffer.isGood() ||
            codec.accumulatedDecodeIssues() || parsed.handle != typed.handle ||
            parsed.parentHandle != typed.parentHandle || parsed.name != typed.name ||
            parsed.materialHandle.rawCode != DRW::DwgHardPointer ||
            parsed.materialHandle.code != DRW::DwgHardPointer ||
            parsed.materialHandle.ref != material || parsed.materialHandle.ref64 != material) return false;
        const auto findMaterial = [](const DRW_Layer& layer) -> const DRW_DwgSubrecordRange* {
            const DRW_DwgSubrecordRange* result = nullptr;
            for (const auto& span : layer.dwgHandleFieldSpans()) if (span.m_name == "material") {
                if (result) return nullptr;
                result = &span;
            }
            return result;
        };
        const auto* original = findMaterial(typed);
        const auto* current = findMaterial(parsed);
        const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
        if (!original || !current || !original->m_parseComplete || !current->m_parseComplete ||
            original->m_version != DRW::AC1024 || current->m_version != DRW::AC1024 ||
            original->m_rawHandleCode != DRW::DwgHardPointer ||
            current->m_rawHandleCode != DRW::DwgHardPointer ||
            original->m_startBit != current->m_startBit || original->m_bitSize != current->m_bitSize ||
            current->m_startBit > total || current->m_bitSize > total - current->m_startBit ||
            current->m_startBit < total - raw.m_bodyBitSize) return false;
        using namespace dx_raster_wire::detail;
        Bits bits{raw.m_rawBytes.data(), static_cast<std::uint32_t>(current->m_startBit),
                  static_cast<std::uint32_t>(current->m_startBit + current->m_bitSize)};
        const auto token = handle(bits, DRW::DwgHardPointer, raw.m_handle);
        return bits.good && bits.pos == bits.end && token.role == DRW::DwgHardPointer &&
            token.value == material;
    } catch (...) { return false; }
}

// Internal shared preflight, also enforced by the SOLID/TRACE DWG codecs.
bool drwHasDwgSingleElevation(const DRW_Trace& entity) noexcept;
bool drwHasDwgTextAlignmentElevation(const DRW_Text& text) noexcept;
bool drwHasEncodableDwgViewportAngles(const DRW_Viewport& entity) noexcept;
bool drwHasEncodableDwgHatchPatternAngles(const DRW_Hatch& entity) noexcept;

#define FIRSTHANDLE 48

namespace {
// A consumer may catch a frame-write exception inside its callback. Record
// that incomplete attempt without allocating; explicit writer transactions
// snapshot and restore the TABLE extension failure state on rollback.
class DwgFrameExceptionScope {
public:
    explicit DwgFrameExceptionScope(std::unique_ptr<dwgWriter>& writer) noexcept
        : m_writer(writer)
#if __cplusplus >= 201703L
        , m_exceptionDepth(std::uncaught_exceptions())
#endif
    {
#if __cplusplus < 201703L
        // C++14 cannot count nested exceptions; conservatively record calls
        // made while an earlier exception is already unwinding.
        if (std::uncaught_exception())
            note();
#endif
    }
    ~DwgFrameExceptionScope() noexcept {
#if __cplusplus >= 201703L
        if (std::uncaught_exceptions() > m_exceptionDepth)
            note();
#else
        if (std::uncaught_exception())
            note();
#endif
    }
    DwgFrameExceptionScope(const DwgFrameExceptionScope&) = delete;
    DwgFrameExceptionScope& operator=(const DwgFrameExceptionScope&) = delete;

private:
    void note() noexcept {
        if (auto* native = dynamic_cast<dwgWriter15*>(m_writer.get()))
            native->recordUntrackedDwgObjectFailure();
    }
    std::unique_ptr<dwgWriter>& m_writer;
#if __cplusplus >= 201703L
    int m_exceptionDepth;
#endif
};

thread_local bool g_throwNextLegacyPolylineForTest = false;
thread_local bool g_throwNextLegacyPolylineLateForTest = false;
thread_local bool g_throwNextAc1021PolylineForTest = false;
thread_local bool g_throwNextAc1021PolylineLateForTest = false;
thread_local bool g_throwNextLegacyInsertForTest = false;
thread_local bool g_throwNextLegacyInsertLateForTest = false;
thread_local bool g_throwNextLegacyBlockEntityForTest = false;
thread_local bool g_throwNextLegacyBlockEntityLateForTest = false;
thread_local bool g_throwNextFixedObjectAfterFrameForTest = false;
}
// Internal test seams: no dwgRW or consumer class layout changes.
void drwThrowNextLegacyPolylineForTest() { g_throwNextLegacyPolylineForTest = true; }
void drwThrowNextLegacyPolylineLateForTest() { g_throwNextLegacyPolylineLateForTest = true; }
void drwThrowNextAc1021PolylineForTest() { g_throwNextAc1021PolylineForTest = true; }
void drwThrowNextAc1021PolylineLateForTest() { g_throwNextAc1021PolylineLateForTest = true; }
void drwThrowNextLegacyInsertForTest() { g_throwNextLegacyInsertForTest = true; }
void drwThrowNextLegacyInsertLateForTest() { g_throwNextLegacyInsertLateForTest = true; }
void drwThrowNextLegacyBlockEntityForTest() { g_throwNextLegacyBlockEntityForTest = true; }
void drwThrowNextLegacyBlockEntityLateForTest() { g_throwNextLegacyBlockEntityLateForTest = true; }
void drwThrowNextFixedObjectAfterFrameForTest() { g_throwNextFixedObjectAfterFrameForTest = true; }

namespace {

void addObservationCount(std::size_t& total, std::size_t value,
                         bool& saturated) noexcept {
    const auto maximum = std::numeric_limits<std::size_t>::max();
    if (value > maximum - total) {
        total = maximum;
        saturated = true;
    } else {
        total += value;
    }
}

DwgReadBytePrefix observationPrefix(const std::string& source) noexcept {
    DwgReadBytePrefix result;
    result.sourceBytes = source.size();
    result.length = std::min(source.size(), result.bytes.size());
    for (std::size_t index = 0; index < result.length; ++index)
        result.bytes[index] = static_cast<std::uint8_t>(source[index]);
    return result;
}

DwgReadNamedObservations summarizeNamedObservations(
        const std::unordered_map<std::string, std::size_t>& source) noexcept {
    using Entry = std::unordered_map<std::string, std::size_t>::value_type;
    std::array<const Entry*, DwgReadObservationMaxRows> selected{};
    DwgReadNamedObservations result;
    result.sourceNames = source.size();
    const auto before = [](const Entry* lhs, const Entry* rhs) noexcept {
        return std::lexicographical_compare(
            lhs->first.begin(), lhs->first.end(),
            rhs->first.begin(), rhs->first.end(), [](char a, char b) noexcept {
                return static_cast<unsigned char>(a)
                    < static_cast<unsigned char>(b);
            });
    };
    for (const Entry& entry : source) {
        addObservationCount(result.instances, entry.second,
                            result.aggregateSaturated);
        std::size_t position = 0;
        while (position < result.retained
                && before(selected[position], &entry))
            ++position;
        if (position == selected.size())
            continue;
        const std::size_t last = std::min(result.retained, selected.size() - 1);
        for (std::size_t index = last; index > position; --index)
            selected[index] = selected[index - 1];
        selected[position] = &entry;
        if (result.retained < selected.size())
            ++result.retained;
    }
    result.omittedNames = source.size() - result.retained;
    for (std::size_t index = 0; index < result.retained; ++index) {
        result.rows[index].name = observationPrefix(selected[index]->first);
        result.rows[index].instances = selected[index]->second;
        if (result.rows[index].name.truncated())
            ++result.truncatedRetainedNames;
    }
    for (const Entry& entry : source) {
        const auto end = selected.begin() + result.retained;
        const bool retained = std::find(selected.begin(), end, &entry) != end;
        const std::size_t retainedBytes = retained
            ? std::min(entry.first.size(), DwgReadObservationMaxNameBytes) : 0;
        addObservationCount(result.omittedNameBytes,
                            entry.first.size() - retainedBytes,
                            result.aggregateSaturated);
        if (!retained)
            addObservationCount(result.omittedInstances, entry.second,
                                result.aggregateSaturated);
    }
    return result;
}

DwgReadIntegrityObservations summarizeIntegrityObservations(
        const std::vector<DwgIntegrityDiagnostic>& source,
        std::size_t upstreamDropped) noexcept {
    DwgReadIntegrityObservations result;
    result.sourceRecorded = source.size();
    result.retained = std::min(source.size(), result.rows.size());
    result.extractionOmitted = source.size() - result.retained;
    result.reportedUpstreamDropped = upstreamDropped;
    for (std::size_t index = 0; index < source.size(); ++index) {
        const DwgIntegrityDiagnostic& value = source[index];
        const auto retainedBytes = index < result.retained
            ? std::min(value.sectionName.size(), DwgReadObservationMaxNameBytes)
            : 0;
        addObservationCount(result.omittedNameBytes,
                            value.sectionName.size() - retainedBytes,
                            result.aggregateSaturated);
        if (index >= result.retained)
            continue;
        DwgReadIntegrityObservation& row = result.rows[index];
        row.version = value.version;
        row.severity = value.severity;
        row.offsetSpace = value.offsetSpace;
        row.phase = value.phase;
        row.kind = value.kind;
        row.logicalSectionId = value.logicalSectionId;
        row.sectionDescriptorId = value.sectionDescriptorId;
        row.sectionName = observationPrefix(value.sectionName);
        row.pageId = value.pageId;
        row.fileOffset = value.fileOffset;
        row.logicalHandle = value.logicalHandle;
        row.expected = value.expected;
        row.observed = value.observed;
        row.hasPageId = value.hasPageId;
        row.hasFileOffset = value.hasFileOffset;
        row.hasLogicalHandle = value.hasLogicalHandle;
        row.hasExpected = value.hasExpected;
        row.hasObserved = value.hasObserved;
        if (row.sectionName.truncated())
            ++result.truncatedRetainedNames;
    }
    return result;
}

DwgReadFrameObservations summarizeFrameObservations(
        const std::vector<DRW_DwgFrameCoverageEntry>& source,
        DRW_DwgFrameCoverageStatus status) noexcept {
    DwgReadFrameObservations result;
    result.status = status;
    result.sourceFrames = source.size();
    for (const DRW_DwgFrameCoverageEntry& entry : source) {
        const auto index = static_cast<std::size_t>(entry.m_disposition);
        if (index < result.dispositions.size())
            ++result.dispositions[index];
        else
            ++result.unrecognizedDispositions;
    }
    return result;
}

struct OperationErrorMapping {
    DRW::OperationPhase phase;
    DRW::OperationCause cause;
    const char* code;
    const char* message;
};

OperationErrorMapping mapOperationError(DRW::error value) {
    switch (value) {
    case DRW::BAD_UNKNOWN:
        return {DRW::OperationPhase::Argument,
                DRW::OperationCause::InvalidArgument,
                "invalid-argument", "an operation argument is invalid"};
    case DRW::BAD_OPEN:
        return {DRW::OperationPhase::Open, DRW::OperationCause::OpenFailure,
                "open-failure", "the input or output path could not be opened"};
    case DRW::BAD_VERSION:
        return {DRW::OperationPhase::Validation,
                DRW::OperationCause::UnsupportedVersion,
                "unsupported-version", "the requested or detected version is unsupported"};
    case DRW::BAD_READ_METADATA:
        return {DRW::OperationPhase::Metadata, DRW::OperationCause::ReadFailure,
                "read-metadata", "DWG metadata could not be read"};
    case DRW::BAD_READ_FILE_HEADER:
        return {DRW::OperationPhase::FileHeader, DRW::OperationCause::ReadFailure,
                "read-file-header", "the DWG file header could not be read"};
    case DRW::BAD_READ_HEADER:
        return {DRW::OperationPhase::Header, DRW::OperationCause::ReadFailure,
                "read-header", "the drawing header could not be read"};
    case DRW::BAD_READ_HANDLES:
        return {DRW::OperationPhase::Handles, DRW::OperationCause::ReadFailure,
                "read-handles", "the DWG handle map could not be read"};
    case DRW::BAD_READ_CLASSES:
        return {DRW::OperationPhase::Classes, DRW::OperationCause::ReadFailure,
                "read-classes", "the DWG classes section could not be read"};
    case DRW::BAD_READ_TABLES:
        return {DRW::OperationPhase::Tables, DRW::OperationCause::ReadFailure,
                "read-tables", "the drawing tables could not be read"};
    case DRW::BAD_READ_BLOCKS:
        return {DRW::OperationPhase::Blocks, DRW::OperationCause::ReadFailure,
                "read-blocks", "the drawing blocks could not be read"};
    case DRW::BAD_READ_ENTITIES:
        return {DRW::OperationPhase::Entities, DRW::OperationCause::ReadFailure,
                "read-entities", "the drawing entities could not be read"};
    case DRW::BAD_READ_OBJECTS:
        return {DRW::OperationPhase::Objects, DRW::OperationCause::ReadFailure,
                "read-objects", "the drawing objects could not be read"};
    case DRW::BAD_READ_SECTION:
        return {DRW::OperationPhase::RawSection, DRW::OperationCause::ReadFailure,
                "read-section", "a drawing section could not be read"};
    case DRW::BAD_CODE_PARSED:
        return {DRW::OperationPhase::Internal, DRW::OperationCause::ReadFailure,
                "code-parsed", "a group-code parser rejected the input"};
    case DRW::BAD_NONE:
        break;
    }
    return {DRW::OperationPhase::Internal,
            DRW::OperationCause::InternalFailure,
            "internal-failure", "an internal operation failure occurred"};
}

using Binding = DwgDataStorageWriterBinding;
using Capability = DwgDataStorageWriterCapability;
using Operation = DwgDataStorageWriterOperation;

// Keep this table next to the DWG write orchestration.  It is the single
// executable description used by the filter before it advertises a modern
// DataStorage presence bit; class ordinals remain writer-local when needed.
const Capability kDwgDataStorageWriterCapabilities[] = {
    {Binding::MLeaderStyle, Operation::WriteMLeaderStyle,
     "MLEADERSTYLE", "AcDbMLeaderStyle",
     "MLEADERSTYLE", DRW_MLeaderStyle::kDwgClassNum, 0, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::TableStyle, Operation::WriteTableStyle,
     "TABLESTYLE", "AcDbTableStyle", "TABLESTYLE",
     DRW_TableStyle::kDwgClassNum, 0, DRW::AC1015, DRW::AC1021,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::Material, Operation::WriteMaterial,
     "MATERIAL", "AcDbMaterial", "MATERIAL",
     DRW_Material::kDwgClassNum, 0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::LightList, Operation::WriteLightList,
     "LIGHTLIST", "AcDbLightList", "LIGHTLIST", 0, 0,
     DRW::AC1015, DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true,
     true},
    {Binding::Group, Operation::WriteGroup,
     "GROUP", "", "GROUP", 0, dwgObjType::GROUP, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, false, true},
    {Binding::Dictionary, Operation::WriteDictionary,
     "DICTIONARY", "", "DICTIONARY", 0, dwgObjType::DICTIONARY,
     DRW::AC1015, DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, false,
     true},
    {Binding::XRecord, Operation::WriteXRecord,
     "XRECORD", "", "XRECORD", 0, dwgObjType::XRECORD, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, false, true},
    {Binding::Layout, Operation::WriteLayout,
     "LAYOUT", "", "LAYOUT", 0, dwgObjType::LAYOUT, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, false, true},
    {Binding::MLineStyle, Operation::WriteMLineStyle,
     "MLINESTYLE", "", "MLINESTYLE", 0, dwgObjType::MLINESTYLE,
     DRW::AC1015, DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, false,
     true},
    {Binding::AcDbPlaceholder, Operation::WriteAcDbPlaceholder,
     "ACDBPLACEHOLDER", "", "ACDBPLACEHOLDER", 0,
     dwgObjType::ACDBPLACEHOLDER, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, false, true},
    {Binding::RasterVariables, Operation::WriteRasterVariables,
     "RASTERVARIABLES", "AcDbRasterVariables",
     "RASTERVARIABLES", DRW_RasterVariables::kDwgClassNum, 0, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::WipeoutVariables, Operation::WriteWipeoutVariables,
     "WIPEOUTVARIABLES", "AcDbWipeoutVariables",
     "WIPEOUTVARIABLES", DRW_WipeoutVariables::kDwgClassNum, 0,
     DRW::AC1015, DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true,
     true},
    {Binding::GeoData, Operation::WriteGeoData,
     "GEODATA", "AcDbGeoData", "GEODATA",
     DRW_GeoData::kDwgClassNum, 0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::SpatialFilter, Operation::WriteSpatialFilter,
     "SPATIAL_FILTER", "AcDbSpatialFilter",
     "SPATIAL_FILTER", DRW_SpatialFilter::kDwgClassNum, 0, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::Scale, Operation::WriteScale,
     "SCALE", "AcDbScale", "SCALE", DRW_Scale::kDwgClassNum,
     0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::IDBuffer, Operation::WriteIDBuffer,
     "IDBUFFER", "AcDbIdBuffer", "IDBUFFER",
     DRW_IDBuffer::kDwgClassNum, 0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::LayerIndex, Operation::WriteLayerIndex,
     "LAYER_INDEX", "AcDbLayerIndex", "LAYER_INDEX",
     DRW_LayerIndex::kDwgClassNum, 0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::SpatialIndex, Operation::WriteSpatialIndex,
     "SPATIAL_INDEX", "AcDbSpatialIndex",
     "SPATIAL_INDEX", DRW_SpatialIndex::kDwgClassNum, 0, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::DictionaryVar, Operation::WriteDictionaryVar,
     "DICTIONARYVAR", "AcDbDictionaryVar",
     "DICTIONARYVAR", DRW_DictionaryVar::kDwgClassNum, 0, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::DictionaryWithDefault, Operation::WriteDictionaryWithDefault,
     "ACDBDICTIONARYWDFLT",
     "AcDbDictionaryWithDefault", "ACDBDICTIONARYWDFLT",
     DRW_DictionaryWithDefault::kDwgClassNum, 0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::SortEntsTable, Operation::WriteSortEntsTable,
     "SORTENTSTABLE", "AcDbSortentsTable",
     "SORTENTSTABLE", DRW_SortEntsTable::kDwgClassNum, 0, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::FieldList, Operation::WriteFieldList,
     "FIELDLIST", "AcDbFieldList", "FIELDLIST",
     DRW_FieldList::kDwgClassNum, 0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::Field, Operation::WriteField,
     "FIELD", "AcDbField", "FIELD", DRW_Field::kDwgClassNum,
     0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::UnderlayPdf, Operation::WriteUnderlayDefinition,
     "UNDERLAYDEFINITION", "AcDbPdfDefinition",
     "PDFDEFINITION", DRW_UnderlayDefinition::kDwgClassNumPdf, 0,
     DRW::AC1015, DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true,
     true},
    {Binding::UnderlayDgn, Operation::WriteUnderlayDefinition,
     "UNDERLAYDEFINITION", "AcDbDgnDefinition",
     "DGNDEFINITION", DRW_UnderlayDefinition::kDwgClassNumDgn, 0,
     DRW::AC1015, DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true,
     true},
    {Binding::UnderlayDwf, Operation::WriteUnderlayDefinition,
     "UNDERLAYDEFINITION", "AcDbDwfDefinition",
     "DWFDEFINITION", DRW_UnderlayDefinition::kDwgClassNumDwf, 0,
     DRW::AC1015, DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true,
     true},
    {Binding::PointCloudDefinition, Operation::WritePointCloudDef,
     "POINTCLOUDDEFINITION",
     "AcDbPointCloudDef", "POINTCLOUDDEFINITION",
     DRW_PointCloudDef::kDwgClassNumDefinition, 0, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::PointCloudDefinitionEx, Operation::WritePointCloudDef,
     "POINTCLOUDDEFINITION",
     "AcDbPointCloudDefEx", "POINTCLOUDDEFINITIONEX",
     DRW_PointCloudDef::kDwgClassNumDefinitionEx, 0, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::PointCloudDefinitionReactor, Operation::WritePointCloudDef,
     "POINTCLOUDDEFINITION",
     "AcDbPointCloudDefReactor", "POINTCLOUDDEFREACTOR",
     DRW_PointCloudDef::kDwgClassNumReactor, 0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::PointCloudDefinitionReactorEx, Operation::WritePointCloudDef,
     "POINTCLOUDDEFINITION",
     "AcDbPointCloudDefReactorEx", "POINTCLOUDDEFREACTOREX",
     DRW_PointCloudDef::kDwgClassNumReactorEx, 0, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::NavisworksModelDefinition, Operation::WriteNavisworksModelDef,
     "NAVISWORKSMODELDEF",
     "AcDbNavisworksModelDef", "NAVISWORKSMODELDEF",
     DRW_NavisworksModelDef::kDwgClassNum, 0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::PointCloudColorMap, Operation::WritePointCloudColorMap,
     "POINTCLOUDCOLORMAP",
     "AcDbPointCloudColorMap", "POINTCLOUDCOLORMAP",
     DRW_PointCloudColorMap::kDwgClassNum, 0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::DbColor, Operation::WriteDbColor,
     "DBCOLOR", "AcDbColor", "DBCOLOR",
     DRW_DbColor::kDwgClassNum, 0, DRW::AC1018, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::DimensionAssociation, Operation::WriteDimensionAssociation,
     "DIMASSOC", "AcDbDimAssoc", "DIMASSOC",
     DRW_DimensionAssociation::kDwgClassNum, 0, DRW::AC1021,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::EvaluationGraph, Operation::WriteEvaluationGraph,
     "ACAD_EVALUATION_GRAPH", "AcDbEvalGraph",
     "ACAD_EVALUATION_GRAPH", DRW_EvaluationGraph::kDwgClassNum, 0,
     DRW::AC1021, DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true,
     true},
    {Binding::TvDeviceProperties, Operation::WriteTvDeviceProperties,
     "TVDEVICEPROPERTIES",
     "AcDbTvDeviceProperties", "TVDEVICEPROPERTIES",
     DRW_TvDeviceProperties::kDwgClassNum, 0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::VxControl, Operation::WriteVxControl,
     "VXCONTROL", "AcDbVxControl", "VXCONTROL",
     DRW_VxControl::kDwgClassNum, 0, DRW::AC1015, DRW::UNKNOWNV,
     DwgDataStorageWriterPhase::Objects, true, true},
    {Binding::VxTableRecord, Operation::WriteVxTableRecord,
     "VXTABLERECORD", "AcDbVxTableRecord",
     "VXTABLERECORD", DRW_VxTableRecord::kDwgClassNum, 0, DRW::AC1015,
     DRW::UNKNOWNV, DwgDataStorageWriterPhase::Objects, true, true},
};

const Capability* findDwgDataStorageWriterCapability(
    DwgDataStorageWriterBinding binding) {
    if (binding == Binding::None)
        return nullptr;
    for (const Capability& capability : kDwgDataStorageWriterCapabilities) {
        if (capability.binding == binding)
            return &capability;
    }
    return nullptr;
}

bool sameDwgDataStorageText(const char* left, const char* right) {
    return left != nullptr && right != nullptr && std::strcmp(left, right) == 0;
}

} // namespace

bool getDwgDataStorageWriterCapability(
    DwgDataStorageWriterBinding binding,
    DwgDataStorageWriterCapability& capability) {
    const Capability* found = findDwgDataStorageWriterCapability(binding);
    if (found == nullptr)
        return false;
    capability = *found;
    return true;
}

bool getDwgDataStorageWriterCapabilities(
    std::vector<DwgDataStorageWriterCapability>& capabilities) {
    capabilities.assign(std::begin(kDwgDataStorageWriterCapabilities),
                        std::end(kDwgDataStorageWriterCapabilities));
    return true;
}

DwgDataStorageWriterBinding findDwgDataStorageWriterBinding(
    const char* family, const char* className, const char* recordName) {
    if (family == nullptr || className == nullptr || recordName == nullptr)
        return Binding::None;
    for (const Capability& capability : kDwgDataStorageWriterCapabilities) {
        if (sameDwgDataStorageText(capability.family, family)
            && sameDwgDataStorageText(capability.className, className)
            && sameDwgDataStorageText(capability.recordName, recordName)) {
            return capability.binding;
        }
    }
    return Binding::None;
}

bool dwgRW::canWriteDwgDataStorageBinding(
    DwgDataStorageWriterBinding binding) const {
    DwgDataStorageWriterCapability capability;
    if (!getDwgDataStorageWriterCapability(binding, capability)
        || capability.operation
               == DwgDataStorageWriterOperation::None
        || !capability.acceptsPresenceBit
        || capability.phase != DwgDataStorageWriterPhase::Objects) {
        return false;
    }
    if (capability.minVersion != DRW::UNKNOWNV
        && version < capability.minVersion) {
        return false;
    }
    if (capability.maxVersion != DRW::UNKNOWNV
        && version > capability.maxVersion) {
        return false;
    }
    if (writer != nullptr
        && !writer->canWriteDwgDataStorageOperation(capability.operation)) {
        return false;
    }
    return true;
}

struct dwgRW::DwgEntityWriteState {
    DRW_Entity *entity {nullptr};
    std::uint32_t handle {DRW::NoHandle};
    std::uint32_t parentHandle {DRW::NoHandle};
    DRW::Space space {DRW::ModelSpace};
    std::uint8_t haveNextLinks {0};
    std::uint8_t hasDsData {0};
    std::uint8_t plotFlags {0};
    std::uint8_t ltFlags {0};
    std::uint8_t materialFlag {0};
    std::uint8_t shadowFlag {0};
    std::uint8_t hasFullVisualStyle {0};
    std::uint8_t hasFaceVisualStyle {0};
    std::uint8_t hasEdgeVisualStyle {0};
    bool hasAcDbColorH {false};
    std::uint32_t acDbColorHandle {0};
    dwgHandle lTypeH;
    dwgHandle layerH;
    std::uint32_t nextEntLink {0};
    std::uint32_t prevEntLink {0};
    bool ownerHandle {false};
    std::uint8_t xDictFlag {0};
    std::int32_t numReactors {0};
    std::uint32_t objSize {0};
    std::uint64_t dwgDataEndBit {0};
    std::int16_t oType {0};
    std::vector<DRW_Entity::PendingHandleRef> eedAppIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> eedLayerRefs;
    std::uint16_t eedCodePage {30};

    bool hasInsertState {false};
    dwgHandle insertBlockRecordHandle;
    dwgHandle insertSeqEndHandle;
    std::vector<dwgHandle> insertAttributeHandles;

    bool hasPolylineState {false};
    dwgHandle polylineSeqEndHandle;

    bool hasVertexState {false};
    DRW_Vertex::DwgSubtype vertexSubtype {DRW_Vertex::DwgSubtype::Auto};

    bool hasMLineState {false};
    std::uint32_t mlineStyleHandle {0};

    // IMAGE writes stage a local copy and publish it to the caller only after
    // all auxiliary frames succeed. Keep a complete copy for later rollback.
    std::shared_ptr<DRW_Image> imageSnapshot;
};

struct dwgRW::DwgTableWriteState {
    DRW_TableEntry *entry {nullptr};
    std::uint32_t handle {0};
    std::uint32_t parentHandle {0};
    int flags {0};
    std::vector<std::uint32_t> reactorHandles;
    std::uint32_t xDictHandle {0};
    std::vector<DRW_TableEntry::PendingHandleRef> pendingAppIdResolutions;
    std::vector<DRW_TableEntry::PendingHandleRef> pendingLayerRefResolutions;
    std::uint8_t xDictFlag {0};
    std::int32_t numReactors {0};
    std::uint8_t hasDsData {0};
    std::int16_t oType {0};
    std::uint32_t objSize {0};
    std::uint32_t handleStreamBitSize {0};
};

struct dwgRW::DwgWriteTransaction {
    dwgWriter::CompoundWriteCheckpoint checkpoint;
    bool usesWriterEntityRollback {false};
    std::function<bool()> entityFrameBatchRollback;
    std::uint64_t token {0};
    std::size_t successfulEntityWrites {0};
    std::size_t pendingTableGraphCount {std::numeric_limits<std::size_t>::max()};
    std::size_t rejectedDwgHandleCount {0};
    bool rejectedDwgHandleOverflow {false};
    WriteSkipCounters writeSkipCounters;
    bool requiredWriteFailure {false};
    bool suppressFailureCounters {false};
    bool trackCallerMutations {false};
    std::vector<DwgEntityWriteState> entityMutations;
    std::vector<DwgTableWriteState> tableMutations;
};

/*enum sections {
    secUnknown,
    secHeader,
    secTables,
    secBlocks,
    secEntities,
    secObjects
};*/

dwgRW::dwgRW(const char* name)
    : fileName{ name == nullptr ? std::string{} : std::string{name} }
{
    DRW_DBGSL(DRW_dbg::Level::None);
}

dwgRW::~dwgRW() = default;

dwgR::dwgR(const char* name)
    : implementation(name) {}

dwgR::~dwgR() = default;

// Public entries acquire this before diagnostics or session mutation. Private
// read delegation and callback-driven record operations share the admitted
// lifetime without acquiring a second scope.
class dwgRW::WholeOperationScope final {
public:
    explicit WholeOperationScope(dwgRW& owner) noexcept
        : m_owner(owner), m_admitted(!owner.m_wholeOperationActive) {
        if (m_admitted)
            m_owner.m_wholeOperationActive = true;
    }
    ~WholeOperationScope() noexcept {
        if (m_admitted)
            m_owner.m_wholeOperationActive = false;
    }
    bool admitted() const noexcept { return m_admitted; }
    WholeOperationScope(const WholeOperationScope&) = delete;
    WholeOperationScope& operator=(const WholeOperationScope&) = delete;

private:
    dwgRW& m_owner;
    const bool m_admitted;
};

dwgRW::DwgEntityWriteState dwgRW::captureEntityWriteState(
    DRW_Entity *entity) const {
    DwgEntityWriteState state;
    state.entity = entity;
    if (entity == nullptr)
        return state;

    state.handle = entity->handle;
    state.parentHandle = entity->parentHandle;
    state.space = entity->space;
    state.haveNextLinks = entity->haveNextLinks;
    state.hasDsData = entity->hasDsData;
    state.plotFlags = entity->plotFlags;
    state.ltFlags = entity->ltFlags;
    state.materialFlag = entity->materialFlag;
    state.shadowFlag = entity->shadowFlag;
    state.hasFullVisualStyle = entity->hasFullVisualStyle;
    state.hasFaceVisualStyle = entity->hasFaceVisualStyle;
    state.hasEdgeVisualStyle = entity->hasEdgeVisualStyle;
    state.hasAcDbColorH = entity->hasAcDbColorH;
    state.acDbColorHandle = entity->acDbColorHandle;
    state.lTypeH = entity->lTypeH;
    state.layerH = entity->layerH;
    state.nextEntLink = entity->nextEntLink;
    state.prevEntLink = entity->prevEntLink;
    state.ownerHandle = entity->ownerHandle;
    state.xDictFlag = entity->xDictFlag;
    state.numReactors = entity->numReactors;
    state.objSize = entity->objSize;
    state.dwgDataEndBit = entity->dwgDataEndBit;
    state.oType = entity->oType;
    state.eedAppIdRefs = entity->dwgEedAppIdWriteRefs;
    state.eedLayerRefs = entity->dwgEedLayerWriteRefs;
    state.eedCodePage = entity->dwgEedCodePage;

    if (auto *insert = dynamic_cast<DRW_Insert *>(entity)) {
        state.hasInsertState = true;
        state.insertBlockRecordHandle = insert->blockRecH;
        state.insertSeqEndHandle = insert->seqendH;
        state.insertAttributeHandles = insert->attribHandles;
    }
    if (auto *polyline = dynamic_cast<DRW_Polyline *>(entity)) {
        state.hasPolylineState = true;
        state.polylineSeqEndHandle = polyline->seqEndH;
    }
    if (auto *vertex = dynamic_cast<DRW_Vertex *>(entity)) {
        state.hasVertexState = true;
        state.vertexSubtype = vertex->m_dwgSubtype;
    }
    if (auto *mline = dynamic_cast<DRW_MLine *>(entity)) {
        state.hasMLineState = true;
        state.mlineStyleHandle = mline->styleHandle;
    }
    if (auto *image = dynamic_cast<DRW_Image *>(entity))
        state.imageSnapshot = std::make_shared<DRW_Image>(*image);
    return state;
}

dwgRW::DwgTableWriteState dwgRW::captureTableWriteState(
    DRW_TableEntry *entry) const {
    DwgTableWriteState state;
    state.entry = entry;
    if (entry != nullptr) {
        state.handle = entry->handle;
        state.parentHandle = entry->parentHandle;
        state.flags = entry->flags;
        state.reactorHandles = entry->reactorHandles;
        state.xDictHandle = entry->xDictHandle;
        state.pendingAppIdResolutions = entry->pendingAppIdResolutions;
        state.pendingLayerRefResolutions = entry->pendingLayerRefResolutions;
        state.xDictFlag = entry->xDictFlag;
        state.numReactors = entry->numReactors;
        state.hasDsData = entry->hasDsData;
        state.oType = entry->oType;
        state.objSize = entry->objSize;
        state.handleStreamBitSize = entry->handleStreamBitSize;
    }
    return state;
}

void dwgRW::restoreEntityWriteState(const DwgEntityWriteState& state) {
    DRW_Entity *entity = state.entity;
    if (entity == nullptr)
        return;

    if (state.imageSnapshot) {
        if (auto *image = dynamic_cast<DRW_Image *>(entity)) {
            *image = *state.imageSnapshot;
            return;
        }
    }

    entity->handle = state.handle;
    entity->parentHandle = state.parentHandle;
    entity->space = state.space;
    entity->haveNextLinks = state.haveNextLinks;
    entity->hasDsData = state.hasDsData;
    entity->plotFlags = state.plotFlags;
    entity->ltFlags = state.ltFlags;
    entity->materialFlag = state.materialFlag;
    entity->shadowFlag = state.shadowFlag;
    entity->hasFullVisualStyle = state.hasFullVisualStyle;
    entity->hasFaceVisualStyle = state.hasFaceVisualStyle;
    entity->hasEdgeVisualStyle = state.hasEdgeVisualStyle;
    entity->hasAcDbColorH = state.hasAcDbColorH;
    entity->acDbColorHandle = state.acDbColorHandle;
    entity->lTypeH = state.lTypeH;
    entity->layerH = state.layerH;
    entity->nextEntLink = state.nextEntLink;
    entity->prevEntLink = state.prevEntLink;
    entity->ownerHandle = state.ownerHandle;
    entity->xDictFlag = state.xDictFlag;
    entity->numReactors = state.numReactors;
    entity->objSize = state.objSize;
    entity->dwgDataEndBit = state.dwgDataEndBit;
    entity->oType = state.oType;
    entity->dwgEedAppIdWriteRefs = state.eedAppIdRefs;
    entity->dwgEedLayerWriteRefs = state.eedLayerRefs;
    entity->dwgEedCodePage = state.eedCodePage;

    if (state.hasInsertState) {
        if (auto *insert = dynamic_cast<DRW_Insert *>(entity)) {
            insert->blockRecH = state.insertBlockRecordHandle;
            insert->seqendH = state.insertSeqEndHandle;
            insert->attribHandles = state.insertAttributeHandles;
        }
    }
    if (state.hasPolylineState) {
        if (auto *polyline = dynamic_cast<DRW_Polyline *>(entity))
            polyline->seqEndH = state.polylineSeqEndHandle;
    }
    if (state.hasVertexState) {
        if (auto *vertex = dynamic_cast<DRW_Vertex *>(entity))
            vertex->m_dwgSubtype = state.vertexSubtype;
    }
    if (state.hasMLineState) {
        if (auto *mline = dynamic_cast<DRW_MLine *>(entity))
            mline->styleHandle = state.mlineStyleHandle;
    }
}

void dwgRW::restoreTableWriteState(const DwgTableWriteState& state) {
    if (state.entry == nullptr)
        return;
    state.entry->handle = state.handle;
    state.entry->parentHandle = state.parentHandle;
    state.entry->flags = state.flags;
    state.entry->reactorHandles = state.reactorHandles;
    state.entry->xDictHandle = state.xDictHandle;
    state.entry->pendingAppIdResolutions = state.pendingAppIdResolutions;
    state.entry->pendingLayerRefResolutions = state.pendingLayerRefResolutions;
    state.entry->xDictFlag = state.xDictFlag;
    state.entry->numReactors = state.numReactors;
    state.entry->hasDsData = state.hasDsData;
    state.entry->oType = state.oType;
    state.entry->objSize = state.objSize;
    state.entry->handleStreamBitSize = state.handleStreamBitSize;
}

void dwgRW::restoreEntityWriteStates(
    const std::vector<DwgEntityWriteState>& states) {
    for (auto it = states.crbegin(); it != states.crend(); ++it)
        restoreEntityWriteState(*it);
}

void dwgRW::restoreTableCallerWriteStatesNoAlloc() noexcept {
    for (auto it = m_pendingTableCallerWriteStates.rbegin();
         it != m_pendingTableCallerWriteStates.rend(); ++it) {
        DwgEntityWriteState& state = *it;
        DRW_Entity* entity = state.entity;
        if (entity == nullptr)
            continue;

        entity->handle = state.handle;
        entity->parentHandle = state.parentHandle;
        entity->space = state.space;
        entity->haveNextLinks = state.haveNextLinks;
        entity->hasDsData = state.hasDsData;
        entity->plotFlags = state.plotFlags;
        entity->ltFlags = state.ltFlags;
        entity->materialFlag = state.materialFlag;
        entity->shadowFlag = state.shadowFlag;
        entity->hasFullVisualStyle = state.hasFullVisualStyle;
        entity->hasFaceVisualStyle = state.hasFaceVisualStyle;
        entity->hasEdgeVisualStyle = state.hasEdgeVisualStyle;
        entity->hasAcDbColorH = state.hasAcDbColorH;
        entity->acDbColorHandle = state.acDbColorHandle;
        entity->lTypeH = state.lTypeH;
        entity->layerH = state.layerH;
        entity->nextEntLink = state.nextEntLink;
        entity->prevEntLink = state.prevEntLink;
        entity->ownerHandle = state.ownerHandle;
        entity->xDictFlag = state.xDictFlag;
        entity->numReactors = state.numReactors;
        entity->objSize = state.objSize;
        entity->dwgDataEndBit = state.dwgDataEndBit;
        entity->oType = state.oType;
        entity->dwgEedAppIdWriteRefs.swap(state.eedAppIdRefs);
        entity->dwgEedLayerWriteRefs.swap(state.eedLayerRefs);
        entity->dwgEedCodePage = state.eedCodePage;

        if (state.hasInsertState) {
            auto* insert = dynamic_cast<DRW_Insert*>(entity);
            if (insert != nullptr) {
                insert->blockRecH = state.insertBlockRecordHandle;
                insert->seqendH = state.insertSeqEndHandle;
                insert->attribHandles.swap(state.insertAttributeHandles);
            }
        }
    }
    m_pendingTableCallerWriteStates.clear();
}

void dwgRW::restoreTableWriteStates(
    const std::vector<DwgTableWriteState>& states) {
    for (auto it = states.crbegin(); it != states.crend(); ++it)
        restoreTableWriteState(*it);
}

void dwgRW::rememberCallerMutations(
    const std::vector<DwgEntityWriteState>& states) {
    if (states.empty() || m_dwgWriteTransactions.empty()
        || !m_dwgWriteTransactions.back()->trackCallerMutations)
        return;
    auto& mutations = m_dwgWriteTransactions.back()->entityMutations;
    mutations.insert(mutations.end(), states.cbegin(), states.cend());
}

void dwgRW::rememberCallerMutation(const DwgTableWriteState& state) {
    if (state.entry == nullptr || m_dwgWriteTransactions.empty()
        || !m_dwgWriteTransactions.back()->trackCallerMutations)
        return;
    m_dwgWriteTransactions.back()->tableMutations.push_back(state);
}

void dwgRW::forgetCallerMutations(
    const std::vector<DwgEntityWriteState>& states) {
    if (states.empty() || m_dwgWriteTransactions.empty()
        || !m_dwgWriteTransactions.back()->trackCallerMutations)
        return;
    auto& mutations = m_dwgWriteTransactions.back()->entityMutations;
    for (auto state = states.crbegin(); state != states.crend(); ++state) {
        const auto it = std::find_if(
            mutations.rbegin(), mutations.rend(),
            [&state](const DwgEntityWriteState& candidate) {
                return candidate.entity == state->entity;
            });
        if (it != mutations.rend())
            mutations.erase(std::next(it).base());
    }
}

void dwgRW::setDebug(DRW::DebugLevel lvl){
    switch (lvl){
    case DRW::DebugLevel::Debug:
        DRW_DBGSL(DRW_dbg::Level::Debug);
        break;
    case DRW::DebugLevel::None:
        DRW_DBGSL(DRW_dbg::Level::None);
    }
}

/*reads metadata and loads image preview*/
bool dwgRW::getPreview(){
    WholeOperationScope operation(*this);
    if (!operation.admitted())
        return false;
    bool isOk = false;
    beginOperationDiagnostic(DRW::OperationKind::Read);
    error = DRW::BAD_NONE;

    std::ifstream filestr;
    isOk = openFile(&filestr);
    if (!isOk)
        return false;

    isOk = reader->readMetaData();
    if (isOk) {
        isOk = reader->readPreview();
    } else
        error = DRW::BAD_READ_METADATA;
    if (!isOk && error == DRW::BAD_NONE) {
        error = DRW::BAD_READ_METADATA;
        recordOperationDiagnosticForError(error);
    } else if (error != DRW::BAD_NONE) {
        recordOperationDiagnosticForError(error);
    }

    filestr.close();
    if (reader) {
        reader.reset();
    }
    return isOk;
}

bool dwgRW::testReader(){
    WholeOperationScope operation(*this);
    if (!operation.admitted())
        return false;
    bool isOk = false;
    beginOperationDiagnostic(DRW::OperationKind::Read);

    std::ifstream filestr;
    filestr.open (std::filesystem::u8path(fileName), std::ios_base::in | std::ios::binary);
    if (!filestr.is_open() || !filestr.good() ){
        error = DRW::BAD_OPEN;
        recordOperationDiagnosticForError(error);
        return isOk;
    }

    dwgBuffer fileBuf(&filestr);
    if (fileBuf.size() > static_cast<std::uint64_t>(
            std::numeric_limits<int>::max())) {
        filestr.close();
        return false;
    }
    std::vector<std::uint8_t> tmpStrData;
    if (!DRW::resize(tmpStrData, static_cast<int>(fileBuf.size()))
        || !fileBuf.getBytes(tmpStrData.data(), fileBuf.size())) {
        filestr.close();
        return false;
    }
    dwgBuffer dataBuf(tmpStrData.data(), fileBuf.size());
    fileBuf.setPosition(0);
    DRW_DBG("\ndwgRW::testReader filebuf size: ");DRW_DBG(fileBuf.size());
    DRW_DBG("\ndwgRW::testReader dataBuf size: ");DRW_DBG(dataBuf.size());
    DRW_DBG("\n filebuf pos: ");DRW_DBG(fileBuf.getPosition());
    DRW_DBG("\n dataBuf pos: ");DRW_DBG(dataBuf.getPosition());
    DRW_DBG("\n filebuf bitpos: ");DRW_DBG(fileBuf.getBitPos());
    DRW_DBG("\n dataBuf bitpos: ");DRW_DBG(dataBuf.getBitPos());
    DRW_DBG("\n filebuf first byte : ");DRW_DBGH(fileBuf.getRawChar8());
    DRW_DBG("\n dataBuf  first byte : ");DRW_DBGH(dataBuf.getRawChar8());
    fileBuf.setBitPos(4);
    dataBuf.setBitPos(4);
    DRW_DBG("\n filebuf first byte : ");DRW_DBGH(fileBuf.getRawChar8());
    DRW_DBG("\n dataBuf  first byte : ");DRW_DBGH(dataBuf.getRawChar8());
    DRW_DBG("\n filebuf pos: ");DRW_DBG(fileBuf.getPosition());
    DRW_DBG("\n dataBuf pos: ");DRW_DBG(dataBuf.getPosition());
    DRW_DBG("\n filebuf bitpos: ");DRW_DBG(fileBuf.getBitPos());
    DRW_DBG("\n dataBuf bitpos: ");DRW_DBG(dataBuf.getBitPos());
    fileBuf.setBitPos(6);
    dataBuf.setBitPos(6);
    DRW_DBG("\n filebuf pos: ");DRW_DBG(fileBuf.getPosition());
    DRW_DBG("\n dataBuf pos: ");DRW_DBG(dataBuf.getPosition());
    DRW_DBG("\n filebuf bitpos: ");DRW_DBG(fileBuf.getBitPos());
    DRW_DBG("\n dataBuf bitpos: ");DRW_DBG(dataBuf.getBitPos());
    DRW_DBG("\n filebuf first byte : ");DRW_DBGH(fileBuf.getRawChar8());
    DRW_DBG("\n dataBuf  first byte : ");DRW_DBGH(dataBuf.getRawChar8());
    fileBuf.setBitPos(0);
    dataBuf.setBitPos(0);
    DRW_DBG("\n filebuf first byte : ");DRW_DBGH(fileBuf.getRawChar8());
    DRW_DBG("\n dataBuf  first byte : ");DRW_DBGH(dataBuf.getRawChar8());
    DRW_DBG("\n filebuf pos: ");DRW_DBG(fileBuf.getPosition());
    DRW_DBG("\n dataBuf pos: ");DRW_DBG(dataBuf.getPosition());
    DRW_DBG("\n filebuf bitpos: ");DRW_DBG(fileBuf.getBitPos());
    DRW_DBG("\n dataBuf bitpos: ");DRW_DBG(dataBuf.getBitPos());

    filestr.close();
    DRW_DBG("\n\n");
    return isOk;
}

namespace {
// Covers failures before a version-specific reader exists, as well as an
// exception leaving readInstalledReader. Observer failures never affect read.
class PlanarSourceReadScope {
public:
    explicit PlanarSourceReadScope(DRW_Interface *iface) noexcept {
        auto *candidate = dynamic_cast<DRW_DwgAc1024PlanarSourceHandler *>(iface);
        if (!candidate) return;
        try {
            if (candidate->wantsDwgAc1024PlanarSource()) sink_ = candidate;
        } catch (...) { sink_ = candidate; failed_ = true; }
    }
    ~PlanarSourceReadScope() {
        if (sink_ && !finished_) {
            try { sink_->endDwgAc1024PlanarSource(false); } catch (...) {}
        }
    }
    DRW_DwgAc1024PlanarSourceHandler *sink() const noexcept {
        return failed_ ? nullptr : sink_;
    }
    void finished() noexcept { if (!failed_) finished_ = true; }
private:
    DRW_DwgAc1024PlanarSourceHandler *sink_{nullptr};
    bool failed_{false};
    bool finished_{false};
};
}

/*start reading dwg file header and, if can read it, continue reading all*/
bool dwgRW::read(DRW_Interface *interface_, bool ext){
    WholeOperationScope operation(*this);
    if (!operation.admitted())
        return false;
    bool isOk = false;
    beginOperationDiagnostic(DRW::OperationKind::Read);
    error = DRW::BAD_NONE;
    version = DRW::UNKNOWNV;
    codePage.clear();
    applyExt = ext;
    iface = interface_;
    resetReadDiagnostics();

    if (interface_ == nullptr) {
        error = DRW::BAD_UNKNOWN;
        recordOperationDiagnosticForError(error);
        return false;
    }
    PlanarSourceReadScope planarScope(interface_);

//testReader();return false;

    std::ifstream filestr;
    isOk = openFile(&filestr);
    if (!isOk)
        return false;

    reader->m_planarSourceSink = planarScope.sink();
    isOk = readInstalledReader();
    planarScope.finished();
    filestr.close();

    return isOk;
}

bool dwgRW::readBuffer(const std::uint8_t *data, std::uint64_t size,
                       DRW_Interface *interface_, bool ext) {
    WholeOperationScope operation(*this);
    if (!operation.admitted())
        return false;
    beginOperationDiagnostic(DRW::OperationKind::Read);
    error = DRW::BAD_NONE;
    version = DRW::UNKNOWNV;
    codePage.clear();
    applyExt = ext;
    iface = interface_;
    resetReadDiagnostics();

    PlanarSourceReadScope planarScope(interface_);
    if (data == nullptr || size < 6 || interface_ == nullptr) {
        error = DRW::BAD_UNKNOWN;
        recordOperationDiagnosticForError(error);
        return false;
    }

    auto buffer = std::make_unique<dwgBuffer>(
        const_cast<std::uint8_t*>(data), size);
    if (!openBuffer(std::move(buffer)))
        return false;

    reader->m_planarSourceSink = planarScope.sink();
    const bool isOk = readInstalledReader();
    planarScope.finished();
    return isOk;
}

bool dwgRW::readInstalledReader() {
    if (!reader) {
        error = DRW::BAD_OPEN;
        recordOperationDiagnosticForError(error);
        return false;
    }

    bool isOk = reader->readMetaData();
    if (isOk) {
        isOk = reader->readFileHeader();
        if (isOk) {
            isOk = processDwg();
        } else {
            error = DRW::BAD_READ_FILE_HEADER;
            recordOperationDiagnosticForError(error);
        }
    } else {
        error = DRW::BAD_READ_METADATA;
        recordOperationDiagnosticForError(error);
    }

    captureReaderDiagnostics(isOk);
    if (isOk && error == DRW::BAD_NONE && iface != nullptr) {
        reader->deliverVerifiedXRecord(*iface);
        reader->deliverVerifiedTableCandidates(*iface);
        reader->deliverPhysicalSourceEvidence();
        reader->deliverContinuousLtypeEvidence(*iface);
        reader->deliverVerifiedTableCacheSources(*iface);
        reader->deliverDwgIsoReaderCandidateFrames(*iface);
    }
    reader->deliverPlanarSources(isOk && error == DRW::BAD_NONE);
    reader.reset();
    return isOk;
}

void dwgRW::captureReaderDiagnostics(bool readSucceeded) {
    if (!reader)
        return;

    // Capture per-entity failure count + skipped custom-class breakdown before
    // destroying the reader so the public getters (post-read) can still surface
    // them.
    m_entityParseFailures = reader->m_entityParseFailures;
    m_objectParseFailures = reader->m_objectParseFailures;
    m_danglingBlockRecords = reader->m_danglingBlockRecords.size();
    m_orphanedEntities = static_cast<size_t>(std::min<std::uint64_t>(
        reader->m_orphanedEntityRejections,
        static_cast<std::uint64_t>((std::numeric_limits<size_t>::max)())));
    m_classesCrcMismatch = reader->m_classesCrcMismatch;
    m_r2007CrcMismatch = reader->m_r2007CrcMismatch;
    m_r2004CrcMismatch = reader->m_r2004CrcMismatch;
    // The reader is discarded immediately after capture. Move the optional
    // report so diagnostic allocation cannot turn a completed parse into an
    // exception during publication.
    m_integrityDiagnostics = std::move(reader->m_integrityDiagnostics);
    m_integrityDiagnosticsDropped = reader->m_integrityDiagnosticsDropped;
    m_dataStorageLinkFailures = reader->m_dataStorageLinkFailures;
    m_dataStorageOrphanRecords = reader->m_dataStorageOrphanRecords;
    m_readFrameObservations = summarizeFrameObservations(
        reader->m_dwgSourceFrameLedger, reader->m_dwgFrameCoverageStatus);
    m_skippedCustomClasses = reader->m_skippedCustomClasses;
    m_skippedUnsupportedObjects = reader->m_skippedUnsupportedObjects;
    m_decodedProxyPrimitives = reader->m_decodedProxyPrimitives;
    m_layerNameOrder = reader->m_layerNameOrder;
    m_ltypeNameOrder = reader->m_ltypeNameOrder;
    // Keep the public source-code-page snapshot transactional. A reader may
    // have decoded metadata before a later header/table/callback failure, but
    // callers must not mistake that partial state for a successful document.
    if (readSucceeded) {
        codePage = reader->getSourceCodePageName();
        m_sourceCodePageId = reader->getSourceCodePageId();
        m_hasSourceCodePageField = reader->hasSourceCodePageField();
        m_hasRecognizedSourceCodePage = reader->hasSourceCodePage();
    } else {
        codePage.clear();
        m_sourceCodePageId = 0;
        m_hasSourceCodePageField = false;
        m_hasRecognizedSourceCodePage = false;
    }
}

void dwgRW::resetReadDiagnostics() {
    m_sourceCodePageId = 0;
    m_hasSourceCodePageField = false;
    m_hasRecognizedSourceCodePage = false;
    m_entityParseFailures = 0;
    m_objectParseFailures = 0;
    m_danglingBlockRecords = 0;
    m_orphanedEntities = 0;
    m_classesCrcMismatch = 0;
    m_r2007CrcMismatch = 0;
    m_r2004CrcMismatch = 0;
    m_integrityDiagnostics.clear();
    m_integrityDiagnosticsDropped = 0;
    m_readFrameObservations = {};
    m_dataStorageLinkFailures = 0;
    m_dataStorageOrphanRecords = 0;
    m_skippedCustomClasses.clear();
    m_skippedUnsupportedObjects.clear();
    m_decodedProxyPrimitives = 0;
    m_layerNameOrder.clear();
    m_ltypeNameOrder.clear();
}

void dwgRW::beginOperationDiagnostic(DRW::OperationKind kind) {
    m_lastDiagnostic = {};
    m_lastDiagnostic.operation = kind;
}

void dwgRW::recordOperationDiagnostic(
    DRW::OperationPhase phase, DRW::OperationCause cause, const char* code,
    const char* message, std::uint64_t offset, bool hasOffset,
    std::uint32_t handle, bool hasHandle, bool secondary) {
    DRW::OperationDiagnosticEntry entry;
    entry.phase = phase;
    entry.cause = cause;
    entry.code = code == nullptr ? std::string{} : std::string{code};
    entry.message = message == nullptr ? std::string{} : std::string{message};
    entry.offset = offset;
    entry.handle = handle;
    entry.hasOffset = hasOffset;
    entry.hasHandle = hasHandle;
    if (secondary) {
        if (m_lastDiagnostic.secondary.size()
            < DRW::OperationDiagnostic::MaxSecondaryEntries)
            m_lastDiagnostic.secondary.push_back(std::move(entry));
        return;
    }
    if (m_lastDiagnostic.failed())
        return;
    m_lastDiagnostic.phase = phase;
    m_lastDiagnostic.cause = cause;
    m_lastDiagnostic.code = std::move(entry.code);
    m_lastDiagnostic.message = std::move(entry.message);
    m_lastDiagnostic.offset = offset;
    m_lastDiagnostic.handle = handle;
    m_lastDiagnostic.hasOffset = hasOffset;
    m_lastDiagnostic.hasHandle = hasHandle;
}

void dwgRW::recordOperationDiagnosticForError(DRW::error value) {
    if (value == DRW::BAD_NONE)
        return;
    const OperationErrorMapping mapped = mapOperationError(value);
    recordOperationDiagnostic(mapped.phase, mapped.cause, mapped.code,
                              mapped.message);
}

DRW_OperationDiagnostic dwgRW::getLastDiagnostic() const {
    DRW_OperationDiagnostic result = m_lastDiagnostic;
    if (!result.failed() && error != DRW::BAD_NONE) {
        const OperationErrorMapping mapped = mapOperationError(error);
        result.phase = mapped.phase;
        result.cause = mapped.cause;
        result.code = mapped.code;
        result.message = mapped.message;
    }
    return result;
}

/**
 * Factory method which creates a reader for the specified DWG version.
 *
 * \returns nullptr if version is not supported.
*/
size_t dwgRW::getEntityParseFailures() const {
    // Prefer the dwgRW-side cache (survives reader.reset() at end of
    // read()). Fall back to live reader for the unusual case of a
    // caller querying mid-read.
    return reader ? reader->m_entityParseFailures : m_entityParseFailures;
}

size_t dwgRW::getDanglingBlockRecords() const {
    return reader ? reader->m_danglingBlockRecords.size()
                  : m_danglingBlockRecords;
}

size_t dwgRW::getOrphanedEntities() const {
    const std::uint64_t live = reader ? reader->m_orphanedEntityRejections
                                      : m_orphanedEntities;
    return static_cast<size_t>(std::min<std::uint64_t>(
        live, static_cast<std::uint64_t>((std::numeric_limits<size_t>::max)())));
}

size_t dwgRW::getObjectParseFailures() const {
    // Mirrors getEntityParseFailures: prefer the dwgRW-side cache (survives
    // reader.reset()), fall back to the live reader for a mid-read query.
    return reader ? reader->m_objectParseFailures : m_objectParseFailures;
}

size_t dwgRW::getClassesCrcMismatch() const {
    // Non-fatal CLASSES CRC mismatch count (warn-only). Same cache-then-live
    // pattern as the parse-failure getters.
    return reader ? reader->m_classesCrcMismatch : m_classesCrcMismatch;
}

size_t dwgRW::getR2007CrcMismatch() const {
    return reader ? reader->m_r2007CrcMismatch : m_r2007CrcMismatch;
}

size_t dwgRW::getR2004CrcMismatch() const {
    return reader ? reader->m_r2004CrcMismatch : m_r2004CrcMismatch;
}

size_t dwgRW::getDataStorageLinkFailures() const {
    return reader ? reader->m_dataStorageLinkFailures : m_dataStorageLinkFailures;
}

size_t dwgRW::getDataStorageOrphanRecords() const {
    return reader ? reader->m_dataStorageOrphanRecords : m_dataStorageOrphanRecords;
}

std::vector<DwgIntegrityDiagnostic> dwgRW::getIntegrityDiagnostics() const {
    return reader ? reader->m_integrityDiagnostics : m_integrityDiagnostics;
}

std::size_t dwgRW::getIntegrityDiagnosticsDropped() const {
    return reader ? reader->m_integrityDiagnosticsDropped
                  : m_integrityDiagnosticsDropped;
}

std::unordered_map<std::string, size_t> dwgRW::getSkippedCustomClasses() const {
    return reader ? reader->m_skippedCustomClasses : m_skippedCustomClasses;
}

std::unordered_map<std::string, size_t> dwgRW::getSkippedUnsupportedObjects() const {
    return reader ? reader->m_skippedUnsupportedObjects : m_skippedUnsupportedObjects;
}

DwgReadObservations dwgRW::getReadObservations() const noexcept {
    DwgReadObservations result;
    result.entityParseFailures = getEntityParseFailures();
    result.objectParseFailures = getObjectParseFailures();
    result.classesCrcMismatch = getClassesCrcMismatch();
    result.reader21CrcMismatch = getR2007CrcMismatch();
    result.reader18HeaderCrcMismatch = getR2004CrcMismatch();
    result.dataStorageLinkFailures = getDataStorageLinkFailures();
    result.dataStorageOrphanRecords = getDataStorageOrphanRecords();
    result.decodedProxyPrimitives = reader
        ? reader->m_decodedProxyPrimitives : m_decodedProxyPrimitives;
    result.skippedCustomClasses = summarizeNamedObservations(reader
        ? reader->m_skippedCustomClasses : m_skippedCustomClasses);
    result.skippedUnsupportedObjects = summarizeNamedObservations(reader
        ? reader->m_skippedUnsupportedObjects : m_skippedUnsupportedObjects);
    result.integrity = summarizeIntegrityObservations(reader
        ? reader->m_integrityDiagnostics : m_integrityDiagnostics,
        getIntegrityDiagnosticsDropped());
    result.frames = reader ? summarizeFrameObservations(
        reader->m_dwgSourceFrameLedger, reader->m_dwgFrameCoverageStatus)
        : m_readFrameObservations;
    return result;
}

void dwgRW::resetWriteSkipCounters() {
    m_writeSkipCounters = {};
    m_requiredWriteFailure = false;
    m_successfulEntityWrites = 0;
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    m_lastWriteTransaction.reset();
    m_dwgWriteTransactions.clear();
    m_pendingTableGraphValidation.clear();
    m_pendingTableCallerWriteStates.clear();
}

std::uint32_t dwgRW::allocNextHandle() {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return writer != nullptr ? writer->allocNextHandle() : 0;
}

bool dwgRW::getEmittedDwgTableRecordHandles(
    std::vector<std::uint32_t>& handles) const {
    handles.clear();
    return writer != nullptr
        && writer->getEmittedDwgTableRecordHandles(handles);
}

bool dwgRW::getEmittedDwgTableControlHandles(
    std::vector<std::uint32_t>& handles) const {
    handles.clear();
    return writer != nullptr
        && writer->getEmittedDwgTableControlHandles(handles);
}

bool dwgRW::registerDwgNamedObjectDictionaryEntry(
    const std::string& name, std::uint32_t childHandle) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool accepted = writer != nullptr
        && writer->registerDwgNamedObjectDictionaryEntry(name, childHandle);
    if (!accepted)
        markDwgWriteFailure();
    return accepted;
}

bool dwgRW::registerDwgGroupDictionaryEntry(
    const std::string& name, std::uint32_t groupHandle) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool accepted = writer != nullptr
        && writer->registerDwgGroupDictionaryEntry(name, groupHandle);
    if (!accepted)
        markDwgWriteFailure();
    return accepted;
}

bool dwgRW::getEmittedDwgNamedObjectDictionaryEntries(
    std::vector<DRW::DwgNamedObjectDictionaryEntry>& entries) const {
    entries.clear();
    return writer != nullptr
        && writer->getEmittedDwgNamedObjectDictionaryEntries(entries);
}

bool dwgRW::getEmittedDwgBlockWriteResult(
    DRW::DwgBlockWriteResult& result) const {
    result = {};
    return writer != nullptr
        && writer->getEmittedDwgBlockWriteResult(result);
}

bool dwgRW::getLastDwgObjectHandleOccurrences(
    std::vector<DRW::DwgObjectHandleOccurrence>& occurrences) const {
    occurrences.clear();
    if (m_lastDwgObjectFrameValid) {
        occurrences = m_lastDwgObjectFrame.occurrences;
        return true;
    }
    return writer != nullptr
        && writer->getLastDwgObjectHandleOccurrences(occurrences);
}

bool dwgRW::getLastDwgObjectFrame(
    DRW::DwgObjectFrameReceipt& frame) const {
    frame = {};
    if (m_lastDwgObjectFrameValid) {
        frame = m_lastDwgObjectFrame;
        return true;
    }
    return writer != nullptr && writer->getLastDwgObjectFrame(frame);
}

bool dwgRW::getLastDwgCompoundEntityWriteReceipt(
    DRW::DwgCompoundEntityWriteReceipt& receipt) const {
    receipt = {};
    if (!m_lastDwgCompoundEntityWriteReceipt.valid)
        return false;
    receipt = m_lastDwgCompoundEntityWriteReceipt;
    return true;
}

bool dwgRW::setDwgObjectFrameProvenance(
    std::uint16_t classNumber, std::uint16_t writerOperation,
    std::uint64_t admissionToken) {
    if (writer == nullptr)
        return false;
    writer->setDwgObjectFrameProvenance(
        classNumber, writerOperation, admissionToken);
    return true;
}

std::uint16_t dwgRW::getDwgTypedClassNumber(
    const char* className, const char* recordName,
    std::uint16_t fallback) const {
    if (writer == nullptr || className == nullptr || recordName == nullptr)
        return fallback;
    return writer->typedDwgClassNum(className, recordName, fallback);
}

bool dwgRW::getDwgClassInstanceClass(
    std::uint32_t handle, std::uint16_t& classNumber) const {
    classNumber = 0;
    return writer != nullptr
        && writer->getDwgClassInstanceClass(handle, classNumber);
}

bool dwgRW::hasDwgClassDefinition(std::uint16_t classNumber) const {
    return writer != nullptr && writer->hasDwgClassDefinition(classNumber);
}

void dwgRW::clearDwgObjectFrameProvenance() {
    if (writer != nullptr)
        writer->clearDwgObjectFrameProvenance();
}

bool dwgRW::rollbackLastDwgObjectWrite(bool restoreCallerState) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || !m_lastWriteTransaction)
        return false;

    const auto& transaction = *m_lastWriteTransaction;
    if (transaction.entityFrameBatchRollback) {
        if (!transaction.entityFrameBatchRollback())
            return false;
    } else if (transaction.usesWriterEntityRollback) {
        if (!writer->rollbackLastEntityWrite())
            return false;
    } else {
        writer->rollbackCompoundWrite(transaction.checkpoint);
    }
    if (restoreCallerState)
        restoreEntityWriteStates(transaction.entityMutations);
    if (transaction.pendingTableGraphCount <= m_pendingTableGraphValidation.size())
        m_pendingTableGraphValidation.resize(transaction.pendingTableGraphCount);
    forgetCallerMutations(transaction.entityMutations);
    m_lastWriteTransaction.reset();
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    if (m_successfulEntityWrites != 0)
        --m_successfulEntityWrites;
    return true;
}

std::uint64_t dwgRW::beginDwgWriteTransaction(bool suppressFailureCounters,
                                              bool trackCallerMutations,
                                              bool includeAdmissionState) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || m_nextDwgWriteTransaction == 0)
        return 0;

    const std::uint64_t token = m_nextDwgWriteTransaction++;
    auto transaction = std::make_unique<DwgWriteTransaction>();
    transaction->checkpoint = includeAdmissionState
        ? writer->checkpointPublicTransaction()
        : writer->checkpointCompoundWrite();
    transaction->token = token;
    transaction->successfulEntityWrites = m_successfulEntityWrites;
    transaction->pendingTableGraphCount = m_pendingTableGraphValidation.size();
    if (const auto* native = dynamic_cast<const dwgWriter15*>(writer.get())) {
        transaction->rejectedDwgHandleCount = native->rejectedDwgHandleCount();
        transaction->rejectedDwgHandleOverflow = native->rejectedDwgHandleOverflow();
    }
    transaction->writeSkipCounters = m_writeSkipCounters;
    transaction->requiredWriteFailure = m_requiredWriteFailure;
    transaction->suppressFailureCounters = suppressFailureCounters;
    transaction->trackCallerMutations = trackCallerMutations;
    m_dwgWriteTransactions.push_back(std::move(transaction));

    // An explicit scope supersedes any implicit last-write scope. The
    // transaction stack owns the rollback boundary while it is active.
    m_lastWriteTransaction.reset();
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    return token;
}

bool dwgRW::commitDwgWriteTransaction(std::uint64_t token) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (token == 0 || m_dwgWriteTransactions.empty()
        || m_dwgWriteTransactions.back()->token != token)
        return false;

    auto transaction = std::move(m_dwgWriteTransactions.back());
    m_dwgWriteTransactions.pop_back();
    if (!m_dwgWriteTransactions.empty()
        && m_dwgWriteTransactions.back()->trackCallerMutations) {
        auto& parent = *m_dwgWriteTransactions.back();
        parent.entityMutations.insert(parent.entityMutations.end(),
                                      transaction->entityMutations.cbegin(),
                                      transaction->entityMutations.cend());
        parent.tableMutations.insert(parent.tableMutations.end(),
                                     transaction->tableMutations.cbegin(),
                                     transaction->tableMutations.cend());
    }
    m_lastWriteTransaction.reset();
    return true;
}

bool dwgRW::rollbackDwgWriteTransaction(std::uint64_t token) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (token == 0 || m_dwgWriteTransactions.empty()
        || m_dwgWriteTransactions.back()->token != token)
        return false;

    const DwgWriteTransaction& transaction = *m_dwgWriteTransactions.back();
    const std::size_t successfulEntityWrites =
        transaction.successfulEntityWrites;
    const WriteSkipCounters writeSkipCounters = transaction.writeSkipCounters;
    const bool requiredWriteFailure = transaction.requiredWriteFailure;
    const bool suppressFailureCounters = transaction.suppressFailureCounters;
    const bool trackCallerMutations = transaction.trackCallerMutations;
    const std::size_t pendingTableGraphCount = transaction.pendingTableGraphCount;
    const std::size_t rejectedDwgHandleCount = transaction.rejectedDwgHandleCount;
    const bool rejectedDwgHandleOverflow = transaction.rejectedDwgHandleOverflow;
    const auto entityMutations = transaction.entityMutations;
    const auto tableMutations = transaction.tableMutations;
    writer->rollbackCompoundWrite(transaction.checkpoint);
    if (auto* native = dynamic_cast<dwgWriter15*>(writer.get()))
        native->restoreRejectedDwgHandles(rejectedDwgHandleCount,
                                           rejectedDwgHandleOverflow);
    if (pendingTableGraphCount <= m_pendingTableGraphValidation.size())
        m_pendingTableGraphValidation.resize(pendingTableGraphCount);
    m_dwgWriteTransactions.pop_back();
    m_lastWriteTransaction.reset();
    if (suppressFailureCounters)
        m_writeSkipCounters = writeSkipCounters;
    m_requiredWriteFailure = requiredWriteFailure;
    m_successfulEntityWrites = successfulEntityWrites;
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    if (trackCallerMutations) {
        restoreTableWriteStates(tableMutations);
        restoreEntityWriteStates(entityMutations);
    }
    return true;
}

bool dwgRW::recordWriteResult(WriteSkipKind kind, bool ok,
                              bool knownObjectFailure) {
    if (ok)
        return true;

    // The bounded legacy chain cannot tolerate skipped callbacks, including
    // malformed compounds rejected before they reach encodeEntity().
    const auto* native = dynamic_cast<const dwgWriter15*>(writer.get());
    if (native != nullptr && native->legacyModelChainActive())
        markDwgWriteFailure();
    // A failed public write without captured identity may have targeted a
    // TABLE extension handle before the common frame boundary. Keep that
    // profile fail-closed while preserving ordinary soft-failure behavior.
    if (!knownObjectFailure) {
        if (auto* mutableNative = dynamic_cast<dwgWriter15*>(writer.get()))
            mutableNative->recordUntrackedDwgObjectFailure();
    }

    switch (kind) {
    case WriteSkipKind::Entity:
        ++m_writeSkipCounters.entityWrites;
        break;
    case WriteSkipKind::TableRecord:
        ++m_writeSkipCounters.tableRecordWrites;
        break;
    case WriteSkipKind::Object:
        ++m_writeSkipCounters.objectWrites;
        break;
    case WriteSkipKind::ClassRegistration:
        ++m_writeSkipCounters.classRegistrations;
        break;
    case WriteSkipKind::RawObject:
        ++m_writeSkipCounters.rawObjectWrites;
        break;
    case WriteSkipKind::RawSection:
        ++m_writeSkipCounters.rawSectionWrites;
        break;
    case WriteSkipKind::BlockDefinition:
        ++m_writeSkipCounters.blockDefinitions;
        break;
    }
    return false;
}

bool dwgRW::writeObjectTransaction(
    WriteSkipKind kind, const std::function<bool()>& write,
    bool allowIdempotentNoFrame) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return writeObjectTransaction(
        kind, nullptr, write, allowIdempotentNoFrame);
}

bool dwgRW::writeObjectTransaction(
    WriteSkipKind kind, DRW_TableEntry *mutationTarget,
    const std::function<bool()>& write, bool allowIdempotentNoFrame) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || !write)
        return recordWriteResult(kind, false);

    // A direct OBJECT call starts a new implicit scope. Do not leave an
    // earlier entity checkpoint armed for rollback after this object.
    m_lastWriteTransaction.reset();
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    const auto checkpoint = writer->checkpointCompoundWrite();
    const std::vector<DwgTableWriteState> mutations = mutationTarget != nullptr
        ? std::vector<DwgTableWriteState>{captureTableWriteState(mutationTarget)}
        : std::vector<DwgTableWriteState>{};
    DRW::DwgObjectFrameReceipt frame;
    const bool wrote = write();
    const bool hasFrame = wrote && writer->getLastDwgObjectFrame(frame);
    const std::size_t outputSize = writer->buffer().size();
    // Receipts describe the most recently committed frame, so a no-op may
    // leave an older receipt available. Ordinary OBJECT writes must append
    // bytes and publish a new generation in this transaction; the only
    // current idempotent no-frame writer is MLINESTYLE's duplicate-name path.
    const bool emittedFrame = hasFrame && frame.valid
        && frame.generation != 0
        && frame.generation != checkpoint.lastDwgObjectFrameGeneration
        && outputSize > checkpoint.bufferSize;
    const bool acceptedNoFrame = allowIdempotentNoFrame && wrote
        && outputSize == checkpoint.bufferSize;
    const bool ok = emittedFrame || acceptedNoFrame;
    if (!ok) {
        writer->rollbackCompoundWrite(checkpoint);
        restoreTableWriteStates(mutations);
    } else if (!mutations.empty()) {
        rememberCallerMutation(mutations.front());
    }
    return recordWriteResult(kind, ok);
}

bool dwgRW::writeFixedObjectFrameTransaction(
    WriteSkipKind kind, dwgWriter15 *objectWriter,
    const DRW_TableEntry *object, DRW_TableEntry *mutationTarget,
    const std::function<bool()>& write) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (objectWriter == nullptr || object == nullptr || !write)
        return recordWriteResult(kind, false);

    // Fixed, single-frame OBJECTs have no deferred object/GROUP/style ledger
    // effects. For a registered custom-class handle, retain only its small
    // class-instance ledger state rather than cloning the document-wide maps.
    const dwgWriter::DwgClassInstanceCheckpoint classCheckpoint =
        objectWriter->checkpointDwgClassInstance(object->handle);
    if (object->handle != 0
        && objectWriter->m_dwgClassInstanceHandleOwners.find(object->handle)
               != objectWriter->m_dwgClassInstanceHandleOwners.end()
        && !classCheckpoint.valid) {
        return mutationTarget != nullptr
            ? writeObjectTransaction(kind, mutationTarget, write)
            : writeObjectTransaction(kind, write);
    }

    // A direct OBJECT call starts a new implicit scope. Do not leave an
    // earlier entity checkpoint armed for rollback after this object.
    m_lastWriteTransaction.reset();
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    const DwgTableWriteState mutation = mutationTarget != nullptr
        ? captureTableWriteState(mutationTarget)
        : DwgTableWriteState{};
    const dwgWriter15::EntityFrameCheckpoint checkpoint =
        objectWriter->checkpointEntityFrame();
    DRW::DwgObjectFrameReceipt frame;
    const bool wrote = write();
    if (wrote && g_throwNextFixedObjectAfterFrameForTest) {
        g_throwNextFixedObjectAfterFrameForTest = false;
        throw std::bad_alloc();
    }
    const bool hasFrame = wrote
        && objectWriter->getLastDwgObjectFrame(frame);
    const bool ok = hasFrame && frame.valid
        && frame.generation != 0
        && frame.generation != checkpoint.lastDwgObjectFrameGeneration
        && objectWriter->buffer().size() > checkpoint.bufferSize;
    if (!ok) {
        objectWriter->rollbackEntityFrame(checkpoint, true);
        if (object->handle != 0u && object->handle != DRW::NoHandle)
            objectWriter->recordRejectedDwgHandle(object->handle);
        else
            objectWriter->recordUntrackedDwgObjectFailure();
        objectWriter->rollbackDwgClassInstance(classCheckpoint);
        if (mutationTarget != nullptr)
            restoreTableWriteState(mutation);
    } else if (mutationTarget != nullptr) {
        rememberCallerMutation(mutation);
    }
    return recordWriteResult(kind, ok, true);
}

bool dwgRW::encodeEntityForWrite(DRW_Entity *ent,
                                 DRW_Entity *mutationTarget) {
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    m_lastWriteTransaction.reset();
    if (writer == nullptr || ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);

    // The legacy MTEXT column carrier is intentionally not serializable yet.
    // Latch the whole operation even if a consumer ignores an entity-write
    // failure; this also covers inherited point/line/text entry points.
    if (dynamic_cast<const DRW_MTextLegacyColumns*>(ent) != nullptr) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }

    // SOLID/TRACE encode only one elevation. A rejected mismatch must not
    // disappear from the document when a legacy callback ignores false.
    if ((typeid(*ent) == typeid(DRW_Trace) || typeid(*ent) == typeid(DRW_Solid))
        && !drwHasDwgSingleElevation(static_cast<const DRW_Trace&>(*ent))) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }

    // 3DFACE stores its four edge-visibility flags in a bounded BS field.
    // Keep this in the DWG route as well as the DXF writer: the encoder's
    // unsigned narrowing cast must not turn invalid caller values into a
    // different, apparently valid edge mask.
    if (typeid(*ent) == typeid(DRW_3Dface)) {
        const int flags = static_cast<const DRW_3Dface*>(ent)->invisibleflag;
        if (flags < DRW_3Dface::NoEdge || flags > DRW_3Dface::AllEdges) {
            markDwgWriteFailure();
            return recordWriteResult(WriteSkipKind::Entity, false);
        }
    }

    // TEXT's active alignment point shares the encoded elevation.  Preserve
    // custom subclass codecs while latching refusal for the built-in codec,
    // including calls through the inherited point and line facade entries.
    if (typeid(*ent) == typeid(DRW_Text)
        && !drwHasDwgTextAlignmentElevation(static_cast<const DRW_Text&>(*ent))) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }

    // The same built-in HATCH codec can be reached through writeHatch or
    // the inherited writePoint route. Do not let an ignored failed write
    // silently omit a pattern whose angle cannot be represented.
    if (typeid(*ent) == typeid(DRW_Hatch)
        && !drwHasEncodableDwgHatchPatternAngles(static_cast<const DRW_Hatch&>(*ent))) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }

    // VIEWPORT has a separate virtual codec, also reachable via writePoint.
    // Preserve custom derived codecs while latching the built-in refusal.
    if (version > DRW::AC1014 && typeid(*ent) == typeid(DRW_Viewport)
        && !drwHasEncodableDwgViewportAngles(static_cast<const DRW_Viewport&>(*ent))) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }

    if (mutationTarget == nullptr)
        mutationTarget = ent;
    std::vector<DwgEntityWriteState> mutations {
        captureEntityWriteState(mutationTarget)
    };
    auto* native = dynamic_cast<dwgWriter15*>(writer.get());
    const bool legacyBlock = native != nullptr && native->legacyBlockContentWriting();
    dwgWriter::CompoundWriteCheckpoint legacyCheckpoint;
    if (legacyBlock) legacyCheckpoint = writer->checkpointCompoundWrite();
    const bool tracksMutations = legacyBlock && !m_dwgWriteTransactions.empty()
        && m_dwgWriteTransactions.back()->trackCallerMutations;
    const std::size_t originalMutationCount = tracksMutations
        ? m_dwgWriteTransactions.back()->entityMutations.size() : 0u;
    const auto undoLegacyException = [&]() noexcept {
        try { writer->rollbackCompoundWrite(legacyCheckpoint); }
        catch (...) { writer->markObjectWriteFailure(); }
        for (auto it = mutations.rbegin(); it != mutations.rend(); ++it) {
            auto appRefs = std::move(it->eedAppIdRefs);
            auto layerRefs = std::move(it->eedLayerRefs);
            try { restoreEntityWriteState(*it); }
            catch (...) { writer->markObjectWriteFailure(); }
            if (it->entity != nullptr) {
                it->entity->dwgEedAppIdWriteRefs.swap(appRefs);
                it->entity->dwgEedLayerWriteRefs.swap(layerRefs);
            }
        }
        if (tracksMutations && !m_dwgWriteTransactions.empty()) {
            auto& tracked = m_dwgWriteTransactions.back()->entityMutations;
            if (tracked.size() >= originalMutationCount) tracked.resize(originalMutationCount);
        }
        m_lastWriteTransaction.reset();
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_lastDwgCompoundEntityWriteReceipt = {};
        m_lastSuccessfulEntityHandle = 0;
        markDwgWriteFailure();
    };
    struct LegacyBlockExceptionGuard {
        const decltype(undoLegacyException)& undo; bool enabled; int depth;
        ~LegacyBlockExceptionGuard() noexcept {
            if (enabled && std::uncaught_exceptions() > depth) undo();
        }
    } exceptionGuard{undoLegacyException, legacyBlock, std::uncaught_exceptions()};
    const bool usesWriterEntityRollback =
        writer->supportsLastEntityWriteRollback();
    dwgWriter::CompoundWriteCheckpoint checkpoint;
    if (!usesWriterEntityRollback)
        checkpoint = writer->checkpointCompoundWrite();
    if (!writer->encodeEntity(ent)) {
        // Writers advertising retained entity rollback own the atomic frame
        // contract. Unknown/custom writers keep the facade's full fallback.
        if (!usesWriterEntityRollback)
            writer->rollbackCompoundWrite(checkpoint);
        restoreEntityWriteStates(mutations);
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    if (legacyBlock && g_throwNextLegacyBlockEntityForTest) {
        g_throwNextLegacyBlockEntityForTest = false;
        throw std::bad_alloc();
    }

    if (!writer->getLastDwgObjectFrame(m_lastDwgObjectFrame)) {
        if (usesWriterEntityRollback)
            writer->rollbackLastEntityWrite();
        else
            writer->rollbackCompoundWrite(checkpoint);
        restoreEntityWriteStates(mutations);
        writer->markObjectWriteFailure();
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_lastDwgCompoundEntityWriteReceipt = {};
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    if (m_failAfterFirstBlockOwnedEntityForTest) {
        m_failAfterFirstBlockOwnedEntityForTest = false;
        if (usesWriterEntityRollback)
            writer->rollbackLastEntityWrite();
        else
            writer->rollbackCompoundWrite(checkpoint);
        restoreEntityWriteStates(mutations);
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    auto transaction = std::make_unique<DwgWriteTransaction>();
    transaction->usesWriterEntityRollback = usesWriterEntityRollback;
    transaction->pendingTableGraphCount = m_pendingTableGraphValidation.size();
    if (!usesWriterEntityRollback)
        transaction->checkpoint = std::move(checkpoint);
    transaction->entityMutations = mutations;
    rememberCallerMutations(mutations);
    if (legacyBlock && g_throwNextLegacyBlockEntityLateForTest) {
        g_throwNextLegacyBlockEntityLateForTest = false;
        throw std::bad_alloc();
    }
    m_lastWriteTransaction = std::move(transaction);
    m_lastDwgObjectFrameValid = true;
    ++m_successfulEntityWrites;
    m_lastSuccessfulEntityHandle = ent->handle;
    return recordWriteResult(WriteSkipKind::Entity, true);
}

bool dwgRW::write(DRW_Interface *interface_, DRW::Version ver, bool bin) {
    WholeOperationScope operation(*this);
    if (!operation.admitted())
        return false;
    try {
    // The 'bin' parameter is accepted only for signature symmetry with
    // dxfRW::write — DWG is always binary on disk.
    (void)bin;
    beginOperationDiagnostic(DRW::OperationKind::Write);
    const auto eedLayerByteOrder = m_dwgWriteEedLayerByteOrder;
    resetWriteSkipCounters();
    struct TableCallerStateRollback final {
        std::function<void()> rollback;
        bool committed {false};
        ~TableCallerStateRollback() noexcept {
            if (!committed && rollback) {
                try {
                    rollback();
                } catch (...) {
                    // The stored states are bounded to TABLE common/handle
                    // fields; a rollback allocation failure must not escape
                    // while unwinding a failed file operation.
                }
            }
        }
    } tableCallerStateRollback{
        [this] {
            restoreTableCallerWriteStatesNoAlloc();
        }};
    if (ver != DRW::AC1015 && ver != DRW::AC1018 && ver != DRW::AC1021 &&
        ver != DRW::AC1024 && ver != DRW::AC1027 &&
        ver != DRW::AC1032) {
        error = DRW::BAD_VERSION;
        recordOperationDiagnosticForError(error);
        return false;
    }
    if (eedLayerByteOrder == DRW::DwgEedLayerByteOrder::BigEndian && ver != DRW::AC1015) {
        error = DRW::BAD_VERSION;
        recordOperationDiagnostic(DRW::OperationPhase::Argument,
            DRW::OperationCause::UnsupportedVersion, "dwg-eed-layer-byte-order",
            "big-endian EED layer output is currently supported only for R2000");
        return false;
    }
    if (interface_ == nullptr) {
        error = DRW::BAD_UNKNOWN;
        recordOperationDiagnosticForError(error);
        return false;
    }
    if (m_handleReservationFailed) {
        error = DRW::BAD_OPEN;
        recordOperationDiagnostic(
            DRW::OperationPhase::Argument,
            DRW::OperationCause::ResourceLimit,
            "handle-reservation", "a reserved DWG handle could not be allocated");
        return false;
    }
    iface = interface_;
    version = ver;
    error = DRW::BAD_NONE;

    DwgDxfOutputTransaction output(fileName, std::ios::binary);
    if (!output.open()) {
        error = DRW::BAD_OPEN;
        recordOperationDiagnosticForError(error);
        return false;
    }
    std::ofstream& filestr = output.stream();

    // Let the caller populate the header vars first.  Mirror of
    // dxfRW::write at libdxfrw.cpp:152-153.  The iface is allowed to
    // ignore the callback — in that case `header` keeps its default
    // (empty) state and the encoder emits per-var defaults.
    iface->writeHeader(header);
    if (m_requiredWriteFailure) {
        error = DRW::BAD_OPEN;
        recordOperationDiagnostic(
            DRW::OperationPhase::Callback, DRW::OperationCause::WriteFailure,
            "header-callback-failure", "the header callback rejected DWG output");
        return false;
    }

    if (ver == DRW::AC1032)
        writer = std::make_unique<dwgWriter32>(&filestr, &header);
    else if (ver == DRW::AC1027)
        writer = std::make_unique<dwgWriter27>(&filestr, &header);
    else if (ver == DRW::AC1024)
        writer = std::make_unique<dwgWriter24>(&filestr, &header);
    else if (ver == DRW::AC1021)
        writer = std::make_unique<dwgWriter21>(&filestr, &header);
    else if (ver == DRW::AC1018)
        writer = std::make_unique<dwgWriter18>(&filestr, &header);
    else
        writer = std::make_unique<dwgWriter15>(&filestr, &header);

    writer->setEedLayerByteOrder(eedLayerByteOrder);

    // Seed caller-reserved handles into the writer's HandleAllocator BEFORE
    // any defineBlock()/next() mint (writeBlocks runs below).  Without this a
    // block-record handle minted from 0x30 can collide with a fixed-type
    // OBJECT's preserved low handle → duplicate object-map entry →
    // writeDwgHandles() fails → BAD_OPEN aborts the whole save. (P3 #1)
    for (std::uint32_t h : m_reservedHandles)
        writer->reserveHandle(h);

    iface->writeDwgClasses();
    // Plan legacy entity neighbors before any graph allocates output handles.
    auto* legacyChainProvider = dynamic_cast<DRW_DwgLegacyModelChainProvider*>(iface);
    auto* legacyPolylineProvider = dynamic_cast<DRW_DwgLegacyPolylineChainProvider*>(iface);
    auto* legacyInsertProvider = dynamic_cast<DRW_DwgLegacyInsertChainProvider*>(iface);
    auto* legacyBlockProvider = dynamic_cast<DRW_DwgLegacyBlockContentProvider*>(iface);
    if (!m_requiredWriteFailure && (legacyPolylineProvider || legacyInsertProvider) && !legacyChainProvider)
        markDwgWriteFailure();
    if (!m_requiredWriteFailure && legacyBlockProvider && (!legacyChainProvider || !legacyInsertProvider))
        markDwgWriteFailure();
    if (!m_requiredWriteFailure && legacyChainProvider) {
        auto* native = dynamic_cast<dwgWriter15*>(writer.get());
        const auto polylines = legacyPolylineProvider
            ? legacyPolylineProvider->dwgLegacyPolylineChains()
            : std::vector<DRW_DwgLegacyPolylineChain>{};
        const auto block = legacyInsertProvider
            ? legacyInsertProvider->dwgLegacyEmptyBlock() : DRW_DwgLegacyEmptyBlock{};
        const auto inserts = legacyInsertProvider
            ? legacyInsertProvider->dwgLegacyInsertChains() : std::vector<DRW_DwgLegacyInsertChain>{};
        const auto blockContent = legacyBlockProvider
            ? legacyBlockProvider->dwgLegacyBlockContent() : std::vector<DRW_DwgLegacyModelChainEntry>{};
        if (legacyBlockProvider && blockContent.empty()) markDwgWriteFailure();
        if (native == nullptr || !native->stageLegacyModelChain(
                legacyChainProvider->dwgLegacyModelChain(), polylines, block, inserts, blockContent))
            markDwgWriteFailure();
    }

    // A separate provider interface makes synthesis explicit and preserves
    // existing consumers' class/NOD registration timing and default output.
    auto* plotStyleProvider =
        dynamic_cast<DRW_DwgDefaultPlotStyleProvider*>(iface);
    if (!m_requiredWriteFailure && plotStyleProvider
        && plotStyleProvider->wantsDwgDefaultPlotStyleGraph()) {
        auto* native = dynamic_cast<dwgWriter15*>(writer.get());
        std::uint32_t dictionary = 0, placeholder = 0;
        if (native == nullptr || !native->stageDefaultDwgPlotStyleGraph()
            || !native->defaultDwgPlotStyleGraphHandles(dictionary, placeholder)) {
            markDwgWriteFailure();
        } else {
            plotStyleProvider->dwgDefaultPlotStyleGraphPlanned(dictionary, placeholder);
        }
    }

    auto* materialProvider = dynamic_cast<DRW_DwgDefaultMaterialProvider*>(iface);
    if (!m_requiredWriteFailure && materialProvider
        && materialProvider->wantsDwgDefaultMaterialGraph()) {
        auto* native = dynamic_cast<dwgWriter15*>(writer.get());
        if (native == nullptr || !native->stageDefaultDwgMaterialGraph()) {
            markDwgWriteFailure();
        } else {
            const auto& h = native->defaultDwgMaterialGraphHandles();
            if (!materialProvider->dwgDefaultMaterialOpaqueReferencesAbsent(
                    h[0], h[1], h[2], h[3]))
                markDwgWriteFailure();
            else
                materialProvider->dwgDefaultMaterialGraphPlanned(h[0], h[1], h[2], h[3]);
        }
    }

    // Section emit order (mirror of dxfRW::write).  Per-section helpers
    // emit framing; the iface callbacks drive caller-side enumeration
    // of entities/blocks/objects into the object stream between
    // writeDwgObjects (control objects + table records) and
    // writeDwgHandles (object map).
    const auto recordEmitStageFailure = [this](const char* code,
                                                const char* message) {
        if (!m_lastDiagnostic.failed())
            recordOperationDiagnostic(
                DRW::OperationPhase::Emit, DRW::OperationCause::WriteFailure,
                code, message);
    };
    bool ok = true;
    if (m_requiredWriteFailure) {
        ok = false;
        recordEmitStageFailure(
            "dwg-required-callback",
            "a required DWG write callback failed before section emission");
    }
    if (ok && !writer->prepareDwgClassManifest()) {
        ok = false;
        recordEmitStageFailure(
            "dwg-class-manifest",
            "DWG class manifest preparation failed");
    }
    if (ok && !writer->writeFileHeaderStub()) {
        ok = false;
        recordEmitStageFailure(
            "dwg-file-header",
            "DWG file header generation failed");
    }
    if (ok && (ver == DRW::AC1021 || ver == DRW::AC1024 || ver == DRW::AC1027)
        && dynamic_cast<DRW_DwgCanonicalLayerProvider*>(iface) != nullptr) {
        auto* canonicalWriter = dynamic_cast<dwgWriter15*>(writer.get());
        if (canonicalWriter == nullptr || !canonicalWriter->freezeCanonicalLayerNameMode()) {
            ok = false;
            recordEmitStageFailure("dwg-layer-name-mode", "DWG layer name mode could not be frozen");
        }
    }
    if (ok && !writer->writeDwgHeader()) {
        ok = false;
        recordEmitStageFailure(
            "dwg-header",
            "DWG HEADER section generation failed");
    }
    if (ok && !writer->writeDwgClasses()) {
        ok = false;
        recordEmitStageFailure(
            "dwg-classes",
            "DWG CLASSES section generation failed");
    }
    if (ok)
        writer->freezeDwgClasses();
    if (ok) {
        // Collect user-defined table records before emitting the objects
        // section.  Each iface callback calls back into dwgRW::add*() which
        // forwards to the writer's pending lists.  Order matters: LTypes
        // before Layers so ltype→handle resolution works in emitLayerRecord.
        iface->writeLTypes();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeLayers();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeTextstyles();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeViews();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeUCSs();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeVports();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeDimstyles();
        if (m_requiredWriteFailure)
            ok = false;
        ok = ok && writer->collectPendingTableEedAppIds();
        if (ok)
            iface->collectDwgAppIds();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeAppId();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            ok = writer->writeDwgObjects();
    }
    if (!ok)
        recordEmitStageFailure(
            "dwg-table-emission",
            "DWG table and control-object emission failed");
    if (ok) {
        // Caller-driven object-stream content. writeBlocks fires first so the
        // caller can define and populate user blocks. The object callback
        // must also run before BLOCK_RECORD objects are emitted: raw entity
        // replay records its handle in the owning block list.
        iface->writeBlocks();
        ok = !m_requiredWriteFailure;
        if (!ok)
            recordEmitStageFailure(
                "dwg-block-callback",
                "DWG block callback reported a required write failure");
        if (ok)
            iface->writeEntities();
        ok = ok && !m_requiredWriteFailure;
        if (!ok)
            recordEmitStageFailure(
                "dwg-entity-callback",
                "DWG entity callback reported a required write failure");
        if (ok)
            iface->writeObjects();
        ok = ok && !m_requiredWriteFailure;
        if (!ok)
            recordEmitStageFailure(
                "dwg-object-callback",
                "DWG object callback reported a required write failure");
        if (ok && !writer->completeDeferredDwgObjects()) {
            ok = false;
            recordEmitStageFailure(
                "dwg-deferred-objects",
                "DWG deferred object graph completion failed");
        }
        if (ok && !m_pendingTableGraphValidation.empty()) {
            const auto* native = dynamic_cast<const dwgWriter15*>(writer.get());
            const bool tableGraphsClosed = native != nullptr
                && std::all_of(
                    m_pendingTableGraphValidation.cbegin(),
                    m_pendingTableGraphValidation.cend(),
                    [native](const DRW_Table& table) {
                        return native->hasClosedAc1018TableBlockGraph(table);
                    });
            if (!tableGraphsClosed) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-table-graph-closure",
                    "TABLE output is missing its closed *T block or TABLESTYLE dictionary graph");
            }
        }
        if (ok) {
            const bool filterFinalized = iface->finalizeDwgWrite();
            if (!filterFinalized || m_requiredWriteFailure) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-filter-finalize",
                    "DWG adapter finalization rejected the write");
            }
            DwgClassInstanceCountFailure classCountFailure;
            if (ok && !writer->validateDwgClassInstanceCounts(
                          &classCountFailure)) {
                ok = false;
                char detail[192]{};
                switch (classCountFailure.kind) {
                case DwgClassInstanceCountFailure::Kind::RawInstanceHandlesPending:
                    std::snprintf(
                        detail, sizeof(detail),
                        "DWG raw class %u instance handle 0x%X was not consumed",
                        static_cast<unsigned>(classCountFailure.classNum),
                        static_cast<unsigned>(classCountFailure.handle));
                    break;
                case DwgClassInstanceCountFailure::Kind::MissingClassDefinition:
                    std::snprintf(
                        detail, sizeof(detail),
                        "DWG class %u handle 0x%X has no enabled definition",
                        static_cast<unsigned>(classCountFailure.classNum),
                        static_cast<unsigned>(classCountFailure.handle));
                    break;
                case DwgClassInstanceCountFailure::Kind::UnemittedRegisteredHandle:
                    std::snprintf(
                        detail, sizeof(detail),
                        "DWG class %u handle 0x%X was registered but not emitted",
                        static_cast<unsigned>(classCountFailure.classNum),
                        static_cast<unsigned>(classCountFailure.handle));
                    break;
                case DwgClassInstanceCountFailure::Kind::DeclaredCountMismatch:
                    std::snprintf(
                        detail, sizeof(detail),
                        "DWG class %u declares %d instances but emitted %u",
                        static_cast<unsigned>(classCountFailure.classNum),
                        classCountFailure.declaredCount,
                        static_cast<unsigned>(classCountFailure.emittedCount));
                    break;
                case DwgClassInstanceCountFailure::Kind::None:
                    std::snprintf(
                        detail, sizeof(detail),
                        "DWG registered class instance counts are inconsistent");
                    break;
                }
                recordEmitStageFailure("dwg-class-counts", detail);
            }
            if (ok && !writer->validateDwgClassInstanceFrames()) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-class-frames",
                    "DWG registered class instance frames are inconsistent");
            }
            if (ok && writer->hasEntityEedWriteFailure()) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-entity-eed",
                    "DWG entity extended data could not be emitted");
            }
            if (ok && writer->hasObjectEedWriteFailure()) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-object-eed",
                    "DWG object extended data could not be emitted");
            }
            if (ok && !writer->emitDeferredBlockControl()) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-block-control",
                    "DWG deferred block control could not be emitted");
            }
        }
        if (ok) {
            const bool structureFinalized = iface->finalizeDwgWriteStructure();
            if (!structureFinalized || m_requiredWriteFailure) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-structure-finalize",
                    "DWG adapter structure finalization rejected the write");
            }
            if (ok && !writer->validateDwgNamedObjectDictionaryEntries()) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-nod-entries",
                    "DWG named-object dictionary entries are inconsistent");
            }
        }
    }
    if (!ok)
        recordEmitStageFailure(
            "dwg-content-emission",
            "DWG block, entity, or object emission failed");
    if (ok && !writer->finalizeHeaderHandseed()) {
        ok = false;
        recordEmitStageFailure(
            "dwg-header-handseed",
            "DWG HEADER handseed finalization failed");
    }
    const bool handlesOk = ok && writer->writeDwgHandles();
    if (ok && !handlesOk)
        recordEmitStageFailure(
            "dwg-handles",
            "DWG handle-map generation failed");
    const bool secondHeaderOk = handlesOk && writer->writeSecondHeader();
    if (handlesOk && !secondHeaderOk)
        recordEmitStageFailure(
            "dwg-second-header",
            "DWG auxiliary header generation failed");
    const bool finalOk = secondHeaderOk && writer->finalize();
    if (secondHeaderOk && !finalOk)
        recordEmitStageFailure(
            "dwg-finalize",
            "DWG file finalization failed");
    ok = finalOk;
    writer.reset();
    if (ok && !filestr.fail()) {
        if (!output.commit()) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Commit,
                DRW::OperationCause::CommitFailure,
                "commit-failure", "DWG output could not be published");
            ok = false;
        }
    } else {
        output.abort();
    }
    if (!ok)
    {
        if (!m_lastDiagnostic.failed())
            recordOperationDiagnostic(
                DRW::OperationPhase::Emit, DRW::OperationCause::WriteFailure,
                "emit-failure", "DWG output generation failed");
        error = DRW::BAD_OPEN;
    }
    tableCallerStateRollback.committed = ok;
    return ok;
}
catch (const std::exception&) {
    writer.reset();
    recordOperationDiagnostic(
        DRW::OperationPhase::Callback, DRW::OperationCause::CallbackException,
        "callback-exception", "a consumer callback threw during DWG write");
    error = DRW::BAD_OPEN;
    return false;
}
catch (...) {
    writer.reset();
    recordOperationDiagnostic(
        DRW::OperationPhase::Callback, DRW::OperationCause::CallbackException,
        "callback-exception", "a consumer callback threw during DWG write");
    error = DRW::BAD_OPEN;
    return false;
}

}

// Per-entity write API — invoked from the caller's `writeEntities`
// iface callback.  Each forwards to the writer's `encodeEntity` (a
// virtual on the base `dwgWriter`).  Returns false if the writer isn't
// ready (e.g., caller invoked outside `writeEntities`).
bool dwgRW::writePoint(DRW_Point *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeLine(DRW_Line *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::write3DLine(DRW_3DLine *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeCircle(DRW_Circle *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeArc(DRW_Arc *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeEllipse(DRW_Ellipse *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeText(DRW_Text *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeRText(DRW_RText *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeArcAlignedText(DRW_ArcAlignedText *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeLWPolyline(DRW_LWPolyline *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeRay(DRW_Ray *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeXline(DRW_Xline *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeTrace(DRW_Trace *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeSolid(DRW_Solid *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::write3dface(DRW_3Dface *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeInsert(DRW_Insert *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    m_lastWriteTransaction.reset();
    if (writer == nullptr || ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);

    auto* legacyWriter = dynamic_cast<dwgWriter15*>(writer.get());
    const bool legacyChain = legacyWriter != nullptr && legacyWriter->legacyModelChainActive();
    const auto* legacyPlan = legacyChain ? legacyWriter->legacyInsertPlan(ent->handle) : nullptr;
    if (legacyChain) {
        const auto& block = legacyWriter->m_legacyEmptyBlock;
        const auto finiteCoord = [](const DRW_Coord& p) {
            return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
        };
        const auto plainAscii = [](const std::string& value) {
            return std::all_of(value.begin(), value.end(), [](unsigned char c) {
                return c >= 0x20u && c <= 0x7eu;
            });
        };
        if (legacyPlan == nullptr || !legacyWriter->m_legacyEmptyBlockActive
            || legacyWriter->findUserBlock(block.blockRecordHandle) == nullptr
            || ent->name != block.name || ent->space != DRW::ModelSpace
            || ent->parentHandle != DRW::NoHandle || ent->seqEndEntity != nullptr
            || !ent->attribHandles.empty() || ent->attlist.size() != legacyPlan->attributeHandles.size()
            || (ent->blockRecH.ref != 0u && ent->blockRecH.ref != block.blockRecordHandle)
            || (ent->blockRecH.ref64 != 0u && ent->blockRecH.ref64 != block.blockRecordHandle)
            || (ent->seqendH.ref != 0u && ent->seqendH.ref != legacyPlan->seqendHandle)
            || (ent->seqendH.ref64 != 0u && ent->seqendH.ref64 != legacyPlan->seqendHandle)
            || ent->colcount != 1 || ent->rowcount != 1 || ent->colspace != 0.0 || ent->rowspace != 0.0
            || !std::isfinite(ent->xscale) || ent->xscale <= 0.0
            || !std::isfinite(ent->yscale) || ent->yscale <= 0.0
            || !std::isfinite(ent->zscale) || ent->zscale <= 0.0
            || !(ent->extPoint.x == 0.0
                 && ((ent->extPoint.y == 0.0 && (ent->extPoint.z == 1.0 || ent->extPoint.z == -1.0))
                     || (ent->extPoint.y == 1.0 && ent->extPoint.z == 0.0)))
            || !finiteCoord(ent->basePoint) || ent->basePoint.z != 0.0 || !std::isfinite(ent->angle))
            return recordWriteResult(WriteSkipKind::Entity, false);
        const auto plainTag = [](const std::string& value) {
            return !value.empty() && std::all_of(value.begin(), value.end(), [](unsigned char c) {
                return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                    || c == '_' || c == '-' || c == '$';
            });
        };
        std::set<std::string> tags;
        for (std::size_t i = 0; i < ent->attlist.size(); ++i) {
            const auto& attrib = ent->attlist[i];
            const DRW_Attrib* attribPtr = attrib.get();
            if (!attribPtr || typeid(*attribPtr) != typeid(DRW_Attrib)
                || attrib->handle != legacyPlan->attributeHandles[i]
                || (attrib->parentHandle != DRW::NoHandle && attrib->parentHandle != ent->handle)
                || attrib->space != DRW::ModelSpace || !plainTag(attrib->tag)
                || !plainAscii(attrib->text)
                || attrib->style != "STANDARD"
                || (attrib->styleH.ref != 0u && attrib->styleH.ref != DRW::DwgStandardTextStyleHandle)
                || (attrib->styleH.ref64 != 0u && attrib->styleH.ref64 != DRW::DwgStandardTextStyleHandle)
                || attrib->lockPosition || attrib->attVersion != 0u || attrib->m_attributeType != 1u
                || attrib->attribFlags != 0u || attrib->m_fieldLength != 0 || attrib->textgen != 0
                || attrib->alignH != DRW_Text::HLeft || attrib->alignV != DRW_Text::VBaseLine
                || attrib->mtext != nullptr || !attrib->m_r2018OuterAnnotativeData.empty()
                || attrib->m_r2018OuterAnnotativeUnknown != 0u
                || attrib->m_r2018OuterAnnotativeAppHandle != 0u
                || !attrib->m_r2018OuterAnnotativeAppIdName.empty()
                || attrib->keepDuplicateRecords != 0u || attrib->hasDxfXrecord
                || !finiteCoord(attrib->basePoint) || !finiteCoord(attrib->secPoint)
                || attrib->basePoint.z != 0.0
                || attrib->secPoint.x != attrib->basePoint.x
                || attrib->secPoint.y != attrib->basePoint.y
                || attrib->secPoint.z != attrib->basePoint.z
                || attrib->extPoint.x != 0.0 || attrib->extPoint.y != 0.0 || attrib->extPoint.z != 1.0
                || !std::isfinite(attrib->height) || attrib->height <= 0.0
                || attrib->widthscale != 1.0 || !std::isfinite(attrib->angle)
                || attrib->oblique != 0.0 || attrib->thickness != 0.0)
                return recordWriteResult(WriteSkipKind::Entity, false);
            std::string upper = attrib->tag;
            std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) {
                return static_cast<char>(c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c);
            });
            if (!tags.insert(std::move(upper)).second)
                return recordWriteResult(WriteSkipKind::Entity, false);
        }
        if (legacyWriter->m_legacyInsertWriting)
            return recordWriteResult(WriteSkipKind::Entity, false);
    }
    struct LegacyInsertScope {
        bool* active;
        ~LegacyInsertScope() { if (active != nullptr) *active = false; }
    } legacyScope{legacyChain ? &legacyWriter->m_legacyInsertWriting : nullptr};
    if (legacyScope.active != nullptr) *legacyScope.active = true;

    const bool hasCallerAttributes = !ent->attlist.empty();
    const bool hasEmptyLegacySequence =
        !hasCallerAttributes && ent->attribHandles.size() == 2u
        && ent->attribHandles[0].ref == DRW::NoHandle
        && ent->attribHandles[1].ref == DRW::NoHandle
        && ent->seqendH.ref != DRW::NoHandle;
    const bool hasNoSequence =
        !hasCallerAttributes && ent->attribHandles.empty()
        && ent->seqendH.ref == DRW::NoHandle;
    const bool preserveEmptyLegacy = hasEmptyLegacySequence
        && version < DRW::AC1018;

    // A modern/ordinary INSERT without ATTRIB or SEQEND is one entity frame.
    // The writer already retains bounded frame rollback including block-owner
    // and insert-reference membership; avoid a full document-ledger snapshot
    // while preserving the pre-allocation caller state for both implicit and
    // explicit outer transaction rollback.
    if (hasNoSequence && writer->supportsLastEntityWriteRollback()) {
        const DwgEntityWriteState originalState =
            captureEntityWriteState(ent);
        if (ent->handle == 0)
            ent->handle = writer->allocNextHandle();
        else
            writer->reserveHandle(ent->handle);
        if (ent->handle == DRW::NoHandle) {
            restoreEntityWriteState(originalState);
            return recordWriteResult(WriteSkipKind::Entity, false);
        }
        ent->seqendH = {};
        if (!encodeEntityForWrite(ent)) {
            restoreEntityWriteState(originalState);
            return false;
        }

        const std::vector<DwgEntityWriteState> emittedMutations =
            m_lastWriteTransaction->entityMutations;
        forgetCallerMutations(emittedMutations);
        m_lastWriteTransaction->entityMutations = {originalState};
        rememberCallerMutations(m_lastWriteTransaction->entityMutations);
        return true;
    }

    std::vector<DwgEntityWriteState> mutations;
    mutations.reserve(1 + ent->attlist.size());
    mutations.push_back(captureEntityWriteState(ent));
    for (const auto& attrib : ent->attlist) {
        if (attrib != nullptr)
            mutations.push_back(captureEntityWriteState(attrib.get()));
    }
    auto *objectWriter = dynamic_cast<dwgWriter15 *>(writer.get());
    bool useEntityFrameBatchRollback =
        !legacyChain && (hasCallerAttributes || preserveEmptyLegacy)
        && objectWriter != nullptr
        && writer->supportsLastEntityWriteRollback();
    std::vector<dwgWriter15::EntityFrameCheckpoint> frameCheckpoints;
    if (useEntityFrameBatchRollback)
        frameCheckpoints.reserve(ent->attlist.size() + 2u);

    dwgWriter::CompoundWriteCheckpoint checkpoint;
    bool hasCheckpoint = false;
    if (!useEntityFrameBatchRollback) {
        checkpoint = writer->checkpointCompoundWrite();
        hasCheckpoint = true;
    }
    const bool tracksMutations = legacyChain && !m_dwgWriteTransactions.empty()
        && m_dwgWriteTransactions.back()->trackCallerMutations;
    const std::size_t originalMutationCount = tracksMutations
        ? m_dwgWriteTransactions.back()->entityMutations.size() : 0u;
    const auto undoLegacyException = [&]() noexcept {
        try { writer->rollbackCompoundWrite(checkpoint); }
        catch (...) { writer->markObjectWriteFailure(); }
        for (auto it = mutations.rbegin(); it != mutations.rend(); ++it) {
            auto appRefs = std::move(it->eedAppIdRefs);
            auto layerRefs = std::move(it->eedLayerRefs);
            auto attribHandles = std::move(it->insertAttributeHandles);
            try { restoreEntityWriteState(*it); }
            catch (...) { writer->markObjectWriteFailure(); }
            if (it->entity != nullptr) {
                it->entity->dwgEedAppIdWriteRefs.swap(appRefs);
                it->entity->dwgEedLayerWriteRefs.swap(layerRefs);
                if (it->hasInsertState) {
                    auto* insert = dynamic_cast<DRW_Insert*>(it->entity);
                    if (insert != nullptr) insert->attribHandles.swap(attribHandles);
                }
            }
        }
        if (tracksMutations && !m_dwgWriteTransactions.empty()) {
            auto& tracked = m_dwgWriteTransactions.back()->entityMutations;
            if (tracked.size() >= originalMutationCount) tracked.resize(originalMutationCount);
        }
        m_lastWriteTransaction.reset();
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_lastDwgCompoundEntityWriteReceipt = {};
        markDwgWriteFailure();
    };
    struct LegacyExceptionGuard {
        const decltype(undoLegacyException)& undo; bool enabled; int depth;
        ~LegacyExceptionGuard() noexcept {
            if (enabled && std::uncaught_exceptions() > depth) undo();
        }
    } exceptionGuard{undoLegacyException, legacyChain, std::uncaught_exceptions()};
    const auto fail = [&]() {
        if (useEntityFrameBatchRollback) {
            if (!frameCheckpoints.empty()
                && !objectWriter->rollbackEntityFrameBatch(frameCheckpoints))
                writer->markObjectWriteFailure();
        } else if (hasCheckpoint) {
            writer->rollbackCompoundWrite(checkpoint);
        }
        restoreEntityWriteStates(mutations);
        m_lastWriteTransaction.reset();
        m_lastDwgCompoundEntityWriteReceipt = {};
        return recordWriteResult(WriteSkipKind::Entity, false);
    };

    if (hasEmptyLegacySequence && version >= DRW::AC1018)
        return fail();
    if (!hasCallerAttributes && !preserveEmptyLegacy && !hasNoSequence)
        return fail();

    if (ent->handle == 0)
        ent->handle = writer->allocNextHandle();
    else
        writer->reserveHandle(ent->handle);

    if (ent->handle == DRW::NoHandle)
        return fail();
    if (preserveEmptyLegacy && ent->seqendH.ref == ent->handle)
        return fail();

    if (ent->attlist.size() > dwgSafety::MaxOwnedObjectCount)
        return fail();

    if (hasCallerAttributes) {
        ent->attribHandles.clear();
        std::vector<dwgHandle> actualAttribHandles;
        actualAttribHandles.reserve(ent->attlist.size());
        std::unordered_set<std::uint32_t> childHandles;
        childHandles.reserve(ent->attlist.size());
        for (const auto& attrib : ent->attlist) {
            if (!attrib)
                return fail();
            if (attrib->handle == 0)
                attrib->handle = writer->allocNextHandle();
            else
                writer->reserveHandle(attrib->handle);
            if (attrib->handle == ent->handle
                || !childHandles.insert(attrib->handle).second)
                return fail();
            attrib->parentHandle = ent->handle;
            attrib->space = ent->space;
            dwgHandle handle;
            handle.code = 5;
            handle.ref = attrib->handle;
            handle.ref64 = attrib->handle;
            for (std::uint32_t value = attrib->handle; value != 0; value >>= 8)
                ++handle.size;
            actualAttribHandles.push_back(handle);
        }

        if (ent->seqendH.ref == DRW::NoHandle)
            ent->seqendH.ref = legacyChain ? legacyPlan->seqendHandle : writer->allocNextHandle();
        else
            writer->reserveHandle(ent->seqendH.ref);
        if (ent->seqendH.ref == ent->handle
            || std::any_of(actualAttribHandles.cbegin(), actualAttribHandles.cend(),
                           [&](const dwgHandle& handle) {
                               return handle.ref == ent->seqendH.ref;
                           }))
            return fail();

        if (version < DRW::AC1018) {
            // R13-R2000 stores only the first and last ATTRIB handles. A
            // single attribute therefore appears twice on the wire.
            ent->attribHandles.push_back(actualAttribHandles.front());
            ent->attribHandles.push_back(actualAttribHandles.back());
        } else {
            ent->attribHandles = std::move(actualAttribHandles);
        }
    } else if (!preserveEmptyLegacy) {
        ent->seqendH = {};
    }

    if (useEntityFrameBatchRollback) {
        const auto hasClassAssociatedFrame = [objectWriter](
                std::uint32_t handle) {
            if (objectWriter == nullptr || handle == 0)
                return false;
            std::uint16_t classNumber = 0;
            return objectWriter->getDwgClassInstanceClass(handle, classNumber);
        };
        useEntityFrameBatchRollback =
            !hasClassAssociatedFrame(ent->handle)
            && !hasClassAssociatedFrame(ent->seqendH.ref);
        for (const auto& attrib : ent->attlist) {
            if (useEntityFrameBatchRollback
                && hasClassAssociatedFrame(attrib->handle))
                useEntityFrameBatchRollback = false;
        }
    }
    if (!useEntityFrameBatchRollback && !hasCheckpoint) {
        // Class-associated frames mutate the class-instance ledger, which the
        // bounded per-frame rollback does not own. Retain the comprehensive
        // fallback for that less common route.
        checkpoint = writer->checkpointCompoundWrite();
        hasCheckpoint = true;
    }

    DRW::DwgCompoundEntityWriteReceipt receipt;
    receipt.parentHandle = ent->handle;
    receipt.parentOwnerHandle = ent->parentHandle;
    const auto appendFrame = [&receipt](
            DRW::DwgCompoundEntityFrameRole role,
            const DRW::DwgObjectFrameReceipt& frame,
            std::uint32_t expectedHandle) {
        if (!frame.valid || frame.generation == 0 || expectedHandle == 0
            || frame.objectHandle != expectedHandle)
            return false;
        for (const DRW::DwgCompoundEntityFrameReceipt& existing :
             receipt.frames) {
            if (existing.frame.objectHandle == expectedHandle)
                return false;
        }
        receipt.frames.push_back({role, frame});
        return true;
    };

    // BLOCK_RECORD.entMap is an ordered ownership list in R2004+.  Emit the
    // owner before its ATTRIB children so a reader can consume the sequence
    // transactionally instead of encountering orphan children first.
    if (!writer->encodeEntity(ent))
        return fail();
    DRW::DwgObjectFrameReceipt parentFrame;
    if (useEntityFrameBatchRollback)
        frameCheckpoints.push_back(objectWriter->m_lastEntityFrameCheckpoint);
    if (!writer->getLastDwgObjectFrame(parentFrame)
        || !appendFrame(DRW::DwgCompoundEntityFrameRole::Parent,
                        parentFrame, ent->handle))
        return fail();

    for (const auto& attrib : ent->attlist) {
        if (!writer->encodeEntity(attrib.get()))
            return fail();
        if (useEntityFrameBatchRollback)
            frameCheckpoints.push_back(objectWriter->m_lastEntityFrameCheckpoint);
        DRW::DwgObjectFrameReceipt attributeFrame;
        if (!writer->getLastDwgObjectFrame(attributeFrame)
            || !appendFrame(DRW::DwgCompoundEntityFrameRole::Attribute,
                            attributeFrame, attrib->handle))
            return fail();
    }
    if (legacyChain && g_throwNextLegacyInsertForTest) {
        g_throwNextLegacyInsertForTest = false;
        throw std::bad_alloc();
    }
    if (hasCallerAttributes || preserveEmptyLegacy) {
        DRW_SeqEnd seqEnd;
        seqEnd.handle = ent->seqendH.ref;
        seqEnd.parentHandle = ent->handle;
        seqEnd.space = ent->space;
        if (consumeCompoundSeqEndFailureForTest()
            || !writer->encodeEntity(&seqEnd))
            return fail();
        if (useEntityFrameBatchRollback)
            frameCheckpoints.push_back(objectWriter->m_lastEntityFrameCheckpoint);
        DRW::DwgObjectFrameReceipt seqEndFrame;
        if (!writer->getLastDwgObjectFrame(seqEndFrame)
            || !appendFrame(DRW::DwgCompoundEntityFrameRole::SeqEnd,
                            seqEndFrame, ent->seqendH.ref))
            return fail();
    }
    receipt.valid = true;
    if (legacyChain) {
        auto transaction = std::make_unique<DwgWriteTransaction>();
        transaction->entityMutations = mutations;
        rememberCallerMutations(mutations);
        if (g_throwNextLegacyInsertLateForTest) {
            g_throwNextLegacyInsertLateForTest = false;
            throw std::bad_alloc();
        }
        static_assert(std::is_nothrow_move_assignable<dwgWriter::CompoundWriteCheckpoint>::value,
                      "legacy INSERT transaction commit must not throw");
        static_assert(std::is_nothrow_move_assignable<DRW::DwgObjectFrameReceipt>::value,
                      "legacy INSERT frame receipt commit must not throw");
        static_assert(std::is_nothrow_move_assignable<DRW::DwgCompoundEntityWriteReceipt>::value,
                      "legacy INSERT compound receipt commit must not throw");
        transaction->checkpoint = std::move(checkpoint);
        m_lastDwgObjectFrame = std::move(parentFrame);
        m_lastDwgObjectFrameValid = true;
        m_lastDwgCompoundEntityWriteReceipt = std::move(receipt);
        m_lastWriteTransaction = std::move(transaction);
        ++m_successfulEntityWrites;
        m_lastSuccessfulEntityHandle = ent->handle;
        return recordWriteResult(WriteSkipKind::Entity, true);
    }
    ++m_successfulEntityWrites;
    m_lastSuccessfulEntityHandle = ent->handle;
    m_lastDwgObjectFrame = std::move(parentFrame);
    m_lastDwgObjectFrameValid = true;
    m_lastDwgCompoundEntityWriteReceipt = std::move(receipt);
    auto transaction = std::make_unique<DwgWriteTransaction>();
    if (useEntityFrameBatchRollback) {
        transaction->entityFrameBatchRollback =
            [objectWriter, frameCheckpoints = std::move(frameCheckpoints)]() {
                return objectWriter->rollbackEntityFrameBatch(frameCheckpoints);
            };
    } else {
        transaction->checkpoint = std::move(checkpoint);
    }
    transaction->entityMutations = mutations;
    rememberCallerMutations(mutations);
    m_lastWriteTransaction = std::move(transaction);
    return recordWriteResult(WriteSkipKind::Entity, true);
}

bool dwgRW::registerTableEntityClassForWrite(DRW_Table *table) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    auto* native = dynamic_cast<dwgWriter15*>(writer.get());
    if (table == nullptr || native == nullptr || m_dwgWriteTransactions.empty()
        || !m_dwgWriteTransactions.back()->trackCallerMutations)
        return false;

    const auto checkpoint = writer->checkpointCompoundWrite();
    std::vector<DwgEntityWriteState> mutations;
    mutations.push_back(captureEntityWriteState(table));
    try {
        if (!native->registerTableEntityClass(table)) {
            writer->rollbackCompoundWrite(checkpoint);
            restoreEntityWriteStates(mutations);
            return false;
        }
        rememberCallerMutations(mutations);
        return true;
    } catch (...) {
        try {
            writer->rollbackCompoundWrite(checkpoint);
        } catch (...) {
            writer->markObjectWriteFailure();
        }
        restoreEntityWriteStates(mutations);
        throw;
    }
}

bool dwgRW::registerTableEntityClass(DRW_Table *table) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || table == nullptr || version != DRW::AC1018)
        return false;
    const auto callerState = std::find_if(
        m_pendingTableCallerWriteStates.cbegin(),
        m_pendingTableCallerWriteStates.cend(),
        [table](const DwgEntityWriteState& state) {
            return state.entity == table;
        });
    if (callerState == m_pendingTableCallerWriteStates.cend()) {
        try {
            m_pendingTableCallerWriteStates.push_back(
                captureEntityWriteState(table));
        } catch (...) {
            return false;
        }
    }
    const std::uint64_t transaction = beginDwgWriteTransaction(
        true, true, true);
    if (transaction == 0u)
        return false;
    try {
        if (!registerTableEntityClassForWrite(table)) {
            (void)rollbackDwgWriteTransaction(transaction);
            return false;
        }
        if (!commitDwgWriteTransaction(transaction)) {
            (void)rollbackDwgWriteTransaction(transaction);
            return false;
        }
        return true;
    } catch (...) {
        if (!m_dwgWriteTransactions.empty()
            && m_dwgWriteTransactions.back()->token == transaction)
            (void)rollbackDwgWriteTransaction(transaction);
        throw;
    }
}

// Writer-only codec: ordinary direct TABLE encoding keeps rejecting non-null
// extension dictionaries. Final publication still requires graph closure.
class DRW_DwgTableExtensionWriterAccess final : public DRW_Table {
public:
    explicit DRW_DwgTableExtensionWriterAccess(const DRW_Table& source)
        : DRW_Table(source) {}
    bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                   std::uint32_t bs, dwgBufferW *strBuf,
                   dwgBufferW *handleBuf) override {
        return encodeDwgWithExtension(version, buf, bs, strBuf, handleBuf, true);
    }
};

bool dwgRW::writeTable(DRW_Table *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);
    auto* native = dynamic_cast<dwgWriter15*>(writer.get());
    if (native == nullptr || version != DRW::AC1018
        || !ent->m_hasSemanticContent || !ent->m_semanticContentComplete
        || ent->getDwgClassNum() < 500u
        || !writer->hasDwgClassDefinition(ent->getDwgClassNum())) {
        markDwgWriteFailure();
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "unsupported-table-dwg-profile",
            "DWG TABLE output requires a complete AC1018 table and a class registered before manifest freeze",
            0, false, ent->handle, ent->handle != 0);
        return recordWriteResult(WriteSkipKind::Entity, false);
    }

    if (ent->xDictHandle == 0u) {
        if (!encodeEntityForWrite(ent))
            return false;
    } else {
        // The TABLE codec admits only the exact AC1018 empty-mask range
        // signature; it reconstructs those known zero bits from typed fields.
        // Unknown, handle-bearing, or incomplete retained ranges are rejected
        // by the codec before any frame is staged.
        if (typeid(*ent) != typeid(DRW_Table)) {
            markDwgWriteFailure();
            return recordWriteResult(WriteSkipKind::Entity, false);
        }
        bool stagedWritten = false;
        bool encodingStarted = false;
        bool checkpointReady = false;
        dwgWriter::CompoundWriteCheckpoint checkpoint;
        try {
            DRW_DwgTableExtensionWriterAccess staged(*ent);
            checkpoint = writer->checkpointCompoundWrite();
            checkpointReady = true;
            // Retained rollback pointers always refer to the caller, not the
            // short-lived codec copy.
            encodingStarted = true;
            if (!encodeEntityForWrite(&staged, ent)) {
                markDwgWriteFailure();
                return false;
            }
            stagedWritten = true;
            DwgEntityWriteState written = captureEntityWriteState(&staged);
            written.entity = ent;
            restoreEntityWriteState(written);
        } catch (...) {
            if (stagedWritten)
                (void)rollbackLastDwgObjectWrite(true);
            else if (encodingStarted && checkpointReady)
                writer->rollbackCompoundWrite(checkpoint);
            markDwgWriteFailure();
            return recordWriteResult(WriteSkipKind::Entity, false);
        }
    }
    try {
        m_pendingTableGraphValidation.push_back(*ent);
    } catch (...) {
        (void)rollbackLastDwgObjectWrite(true);
        markDwgWriteFailure();
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ResourceLimit,
            "table-graph-validation-staging",
            "TABLE graph closure could not be retained for final validation",
            0, false, ent->handle, ent->handle != 0);
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    return true;
}

bool dwgRW::writeMText(DRW_MText *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeSpline(DRW_Spline *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeHelix(DRW_Helix *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeAttrib(DRW_Attrib *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    (void)ent;
    markDwgWriteFailure();
    return recordWriteResult(WriteSkipKind::Entity, false);
}

bool dwgRW::writeAttdef(DRW_Attdef *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || !writer->hasActiveBlockContent()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeHatch(DRW_Hatch *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool written = encodeEntityForWrite(ent);
    // A gradient is a semantic color payload, not an optional decoration. If
    // its supported CMC projection fails, fail the whole staged DWG write so
    // an adapter cannot publish the rest of the drawing with the HATCH
    // silently omitted. Non-gradient entity skip behavior remains unchanged.
    if (!written && ent != nullptr && ent->isGradient != 0)
        markDwgWriteFailure();
    return written;
}

bool dwgRW::writeMPolygon(DRW_MPolygon *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool written = encodeEntityForWrite(ent);
    const bool hasFillColorState = ent != nullptr
        && (ent->fillColorAci < 0 || ent->fillColorAci > 256
            || ent->fillColorRgb != -1
            || !ent->fillColorName.empty()
            || !ent->fillColorBookName.empty());
    if (!written && ent != nullptr
        && (ent->isGradient != 0 || hasFillColorState))
        // Do not publish an otherwise successful drawing after an MPOLYGON's
        // required fill-color state was refused (e.g. a legacy target cannot
        // represent CMC names/RGB, or its scalar/RGB pair is inconsistent).
        markDwgWriteFailure();
    return written;
}

bool dwgRW::writeDimension(DRW_Dimension *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeTolerance(DRW_Tolerance *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeLight(DRW_Light *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeCamera(DRW_Camera *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeGeoPositionMarker(DRW_GeoPositionMarker *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeSectionObject(DRW_SectionObject *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeMLine(DRW_MLine *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeUnderlay(DRW_Underlay *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);
    // Entity custom class must be in CLASSES before the body is encoded.
    if (!registerUnderlayEntityClass(ent->kind))
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return encodeEntityForWrite(ent);
}

bool dwgRW::registerNavisworksModelEntityClass() {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerNavisworksModelEntityClass());
}

bool dwgRW::registerUnderlayEntityClass(DRW_Underlay::Kind kind) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerUnderlayEntityClass(kind));
}

bool dwgRW::writePolyline(DRW_Polyline *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    m_lastWriteTransaction.reset();
    if (writer == nullptr || ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);
    std::vector<DwgEntityWriteState> mutations;
    mutations.reserve(1 + ent->vertlist.size());
    mutations.push_back(captureEntityWriteState(ent));
    for (const auto& vertex : ent->vertlist) {
        if (vertex != nullptr)
            mutations.push_back(captureEntityWriteState(vertex.get()));
    }
    auto *objectWriter = dynamic_cast<dwgWriter15 *>(writer.get());
    const bool legacyChain = objectWriter != nullptr && objectWriter->legacyModelChainActive();
    const DRW_DwgLegacyPolylineChain* legacyPlan = legacyChain
        ? objectWriter->legacyPolylinePlan(ent->handle) : nullptr;
    if (legacyChain) {
        const bool is3d = (ent->flags & 8) != 0;
        if (legacyPlan == nullptr || ent->space != DRW::ModelSpace
            || ent->parentHandle != DRW::NoHandle || (ent->flags & ~(1 | 8)) != 0
            || ent->seqEndEntity != nullptr || ent->curvetype != 0 || ent->basePoint.x != 0.0 || ent->basePoint.y != 0.0
            || ent->vertexcount != 0 || ent->facecount != 0 || ent->smoothM != 0 || ent->smoothN != 0
            || (is3d && (ent->basePoint.z != 0.0 || ent->extPoint.x != 0.0
                         || ent->extPoint.y != 0.0 || ent->extPoint.z != 1.0
                         || ent->defstawidth != 0.0 || ent->defendwidth != 0.0
                         || ent->thickness != 0.0))
            || ent->vertlist.size() != legacyPlan->vertexHandles.size()
            || (ent->dwgSeqEndHandle() != 0u
                && ent->dwgSeqEndHandle() != legacyPlan->seqendHandle))
            return recordWriteResult(WriteSkipKind::Entity, false);
        for (std::size_t i = 0; i < ent->vertlist.size(); ++i) {
            const auto& vertex = ent->vertlist[i];
            if (!vertex || vertex->handle != legacyPlan->vertexHandles[i]
                || (vertex->parentHandle != DRW::NoHandle
                    && vertex->parentHandle != ent->handle)
                || vertex->space != DRW::ModelSpace || vertex->identifier != 0
                || vertex->vindex1 != 0 || vertex->vindex2 != 0
                || vertex->vindex3 != 0 || vertex->vindex4 != 0
                || (is3d ? ((vertex->flags != 0 && vertex->flags != 32)
                             || vertex->stawidth != 0.0 || vertex->endwidth != 0.0
                             || vertex->bulge != 0.0 || vertex->tgdir != 0.0)
                         : (vertex->flags != 0 || vertex->stawidth < 0.0
                            || vertex->basePoint.z != ent->basePoint.z)))
                return recordWriteResult(WriteSkipKind::Entity, false);
        }
    }
    if (legacyChain && objectWriter->m_legacyPolylineWriting)
        return recordWriteResult(WriteSkipKind::Entity, false);
    struct LegacyPolylineScope {
        bool* active;
        ~LegacyPolylineScope() { if (active != nullptr) *active = false; }
    } legacyScope{legacyChain ? &objectWriter->m_legacyPolylineWriting : nullptr};
    if (legacyScope.active != nullptr) *legacyScope.active = true;
    const bool ac1021ModelChildProfile = version == DRW::AC1021
        && objectWriter != nullptr && !legacyChain
        && objectWriter->m_activeUserBlockRecordHandle == 0u
        && ent->space == DRW::ModelSpace
        && (ent->flags & (16 | 64)) == 0
        && (ent->parentHandle == DRW::NoHandle
            || ent->parentHandle == DRW::DwgModelSpaceBlockRecordHandle);
    const auto activeBlock = objectWriter != nullptr
        ? objectWriter->m_activeUserBlockRecordHandle : 0u;
    const bool modelScope = activeBlock == 0u && ent->space == DRW::ModelSpace
        && (ent->parentHandle == DRW::NoHandle
            || ent->parentHandle == DRW::DwgModelSpaceBlockRecordHandle);
    const bool paperScope = activeBlock == 0u && ent->space == DRW::PaperSpace
        && (ent->parentHandle == DRW::NoHandle
            || ent->parentHandle == DRW::DwgPaperSpaceBlockRecordHandle);
    const auto* activeOwner = activeBlock != 0u ? objectWriter->findUserBlock(activeBlock) : nullptr;
    const bool namedScope = activeOwner != nullptr
        && activeOwner->ownerKind == dwgWriter15::BlockOwnerKind::OrdinaryBlock
        && ent->space == DRW::ModelSpace
        && (ent->parentHandle == DRW::NoHandle || ent->parentHandle == activeBlock);
    // GROUP vertex qualification remains tied to the model-only predicate;
    // these additional scopes qualify only the compound membership treatment.
    const bool ac1021ChildProfile = ac1021ModelChildProfile
        || (version == DRW::AC1021 && objectWriter != nullptr && !legacyChain
            && (ent->flags & (16 | 64)) == 0 && (paperScope || namedScope));
    // ODA §§20.2 and 20.4.52 give these children to their compound parent.
    // Producer frames confirm this for MESH and PFACE in the built-in spaces
    // and ordinary named blocks.
    const bool surfaceChildProfile = (version == DRW::AC1018
        || version == DRW::AC1021 || version == DRW::AC1024 || version == DRW::AC1027
        || version == DRW::AC1032)
        && objectWriter != nullptr && !legacyChain
        && (modelScope || paperScope || namedScope)
        && (ent->flags & (16 | 64)) != 0 && typeid(*ent) == typeid(DRW_Polyline)
        && !ent->vertlist.empty()
        && std::all_of(ent->vertlist.cbegin(), ent->vertlist.cend(), [](const auto& vertex) {
            return vertex && typeid(*vertex) == typeid(DRW_Vertex);
        });
    const bool modernChildProfile = (version == DRW::AC1018 || version == DRW::AC1024)
        && objectWriter != nullptr && !legacyChain
        && (ent->flags & (16 | 64)) == 0 && (modelScope || paperScope || namedScope);
    const bool guardedChildProfile = ac1021ChildProfile || modernChildProfile || surfaceChildProfile;
    bool useEntityFrameBatchRollback = !legacyChain && objectWriter != nullptr
        && writer->supportsLastEntityWriteRollback() && !guardedChildProfile;
    dwgWriter::CompoundWriteCheckpoint checkpoint;
    if (legacyChain) checkpoint = writer->checkpointCompoundWrite();
    bool checkpointSet = legacyChain;
    if (!useEntityFrameBatchRollback && !checkpointSet) {
        checkpoint = writer->checkpointCompoundWrite();
        checkpointSet = true;
    }
    const bool guardedPolyline = legacyChain || guardedChildProfile;
    const bool tracksMutations = guardedPolyline && !m_dwgWriteTransactions.empty()
        && m_dwgWriteTransactions.back()->trackCallerMutations;
    const std::size_t originalMutationCount = tracksMutations
        ? m_dwgWriteTransactions.back()->entityMutations.size() : 0u;
    const auto undoPolylineException = [&]() noexcept {
        try { writer->rollbackCompoundWrite(checkpoint); }
        catch (...) { writer->markObjectWriteFailure(); }
        // POLYLINE/VERTEX snapshots contain no image or INSERT state. Move
        // their saved EED vectors aside so primitive restoration needs no
        // allocation, then swap the complete original raw references back.
        for (auto it = mutations.rbegin(); it != mutations.rend(); ++it) {
            auto appRefs = std::move(it->eedAppIdRefs);
            auto layerRefs = std::move(it->eedLayerRefs);
            try { restoreEntityWriteState(*it); }
            catch (...) { writer->markObjectWriteFailure(); }
            if (it->entity != nullptr) {
                it->entity->dwgEedAppIdWriteRefs.swap(appRefs);
                it->entity->dwgEedLayerWriteRefs.swap(layerRefs);
            }
        }
        if (tracksMutations && !m_dwgWriteTransactions.empty()) {
            auto& tracked = m_dwgWriteTransactions.back()->entityMutations;
            if (tracked.size() >= originalMutationCount) tracked.resize(originalMutationCount);
        }
        m_lastWriteTransaction.reset();
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_lastDwgCompoundEntityWriteReceipt = {};
        markDwgWriteFailure();
    };
    struct PolylineExceptionGuard {
        const decltype(undoPolylineException)& undo;
        bool enabled;
        int depth;
        ~PolylineExceptionGuard() noexcept {
            if (enabled && std::uncaught_exceptions() > depth) undo();
        }
    } exceptionGuard{undoPolylineException, guardedPolyline, std::uncaught_exceptions()};
    std::vector<dwgWriter15::EntityFrameCheckpoint> frameCheckpoints;
    if (useEntityFrameBatchRollback)
        frameCheckpoints.reserve(ent->vertlist.size() + 2u);
    const auto fail = [&]() {
        if (useEntityFrameBatchRollback) {
            if (!frameCheckpoints.empty()
                && !objectWriter->rollbackEntityFrameBatch(frameCheckpoints))
                writer->markObjectWriteFailure();
        } else {
            writer->rollbackCompoundWrite(checkpoint);
        }
        restoreEntityWriteStates(mutations);
        m_lastWriteTransaction.reset();
        m_lastDwgCompoundEntityWriteReceipt = {};
        return recordWriteResult(WriteSkipKind::Entity, false);
    };
    if (ent->vertlist.size() > dwgSafety::MaxOwnedObjectCount
        || ent->vertlist.size()
               > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
        return fail();

    // Pre-allocate the polyline handle before vertex handles so entity-sweep
    // ordering can stage the parent and its owned children as one aggregate.
    if (ent->handle == 0)
        ent->handle = writer->allocNextHandle();
    else
        writer->reserveHandle(ent->handle);
    const bool isPolyface = (ent->flags & 64) != 0;
    const bool isMesh = (ent->flags & 16) != 0;
    const bool is3D = (ent->flags & 8) != 0;
    std::unordered_set<std::uint32_t> childHandles;
    childHandles.reserve(ent->vertlist.size() + 1);
    // Reserve all child handles before encoding the parent. This preserves the
    // owner-first BLOCK_RECORD.entMap order without changing caller handles.
    for (auto& v : ent->vertlist) {
        if (!v)
            return fail();
        v->parentHandle = ent->handle;
        v->space = ent->space;
        if (v->dwgSubtype() == DRW_Vertex::DwgSubtype::Auto) {
            if (isPolyface) {
                v->setDwgSubtype((v->flags & 64) != 0
                    ? DRW_Vertex::DwgSubtype::Polyface
                    : DRW_Vertex::DwgSubtype::PolyfaceFace);
            } else if (isMesh) {
                v->setDwgSubtype(DRW_Vertex::DwgSubtype::Mesh);
            } else if (is3D) {
                v->setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex3D);
            } else {
                v->setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
            }
        }
        if (!ent->isDwgVertexCompatible(*v))
            return fail();
        if (v->handle == 0)
            v->handle = writer->allocNextHandle();
        else
            writer->reserveHandle(v->handle);
        if (v->handle == ent->handle
            || !childHandles.insert(v->handle).second)
            return fail();
    }
    DRW_SeqEnd seqEnd;
    seqEnd.handle = legacyChain ? legacyPlan->seqendHandle : writer->allocNextHandle();
    seqEnd.parentHandle = ent->handle;
    seqEnd.space = ent->space;
    if (seqEnd.handle == ent->handle
        || !childHandles.insert(seqEnd.handle).second)
        return fail();
    ent->setDwgSeqEndHandle(seqEnd.handle);

    const auto hasClassAssociatedFrame = [objectWriter](std::uint32_t handle) {
        if (objectWriter == nullptr || handle == 0)
            return false;
        std::uint16_t classNumber = 0;
        return objectWriter->getDwgClassInstanceClass(handle, classNumber);
    };
    if (useEntityFrameBatchRollback
        && hasClassAssociatedFrame(ent->handle))
        useEntityFrameBatchRollback = false;
    if (useEntityFrameBatchRollback) {
        for (const auto& vertex : ent->vertlist) {
            if (hasClassAssociatedFrame(vertex->handle)) {
                useEntityFrameBatchRollback = false;
                break;
            }
        }
    }
    if (useEntityFrameBatchRollback
        && hasClassAssociatedFrame(seqEnd.handle))
        useEntityFrameBatchRollback = false;
    if (!useEntityFrameBatchRollback && !checkpointSet)
        checkpoint = writer->checkpointCompoundWrite();

    // The parent must be the first entry in a modern BLOCK_RECORD ownership
    // list; its handle references are already complete because all children
    // and the SEQEND were reserved above.
    DRW::DwgCompoundEntityWriteReceipt receipt;
    receipt.parentHandle = ent->handle;
    receipt.parentOwnerHandle = ent->parentHandle;
    const auto appendFrame = [&receipt](
        DRW::DwgCompoundEntityFrameRole role,
        const DRW::DwgObjectFrameReceipt& frame, std::uint32_t expectedHandle) {
        if (!frame.valid || frame.generation == 0 || expectedHandle == 0
            || frame.objectHandle != expectedHandle) {
            return false;
        }
        for (const auto& existing : receipt.frames) {
            if (existing.frame.objectHandle == expectedHandle)
                return false;
        }
        receipt.frames.push_back({role, frame});
        return true;
    };

    bool parentEncoded;
    if (!surfaceChildProfile) {
        parentEncoded = writer->encodeEntity(ent);
    } else if (version == DRW::AC1018) {
        parentEncoded = objectWriter->encodeEntityWithSurface(ent, ent);
    } else {
        auto* surfaceWriter = dynamic_cast<dwgWriter24*>(objectWriter);
        parentEncoded = surfaceWriter != nullptr && surfaceWriter->encodeEntity(ent, true);
    }
    if (!parentEncoded)
        return fail();
    if (useEntityFrameBatchRollback)
        frameCheckpoints.push_back(objectWriter->m_lastEntityFrameCheckpoint);
    DRW::DwgObjectFrameReceipt parentFrame;
    if (!writer->getLastDwgObjectFrame(parentFrame)
        || !appendFrame(DRW::DwgCompoundEntityFrameRole::Parent, parentFrame,
                        ent->handle))
        return fail();
    const auto parentOwnsEmittedChildren = [&]() {
        if (!ac1021ModelChildProfile || typeid(*ent) != typeid(DRW_Polyline)
            || parentFrame.version != DRW::AC1021)
            return false;
        auto token = parentFrame.occurrences.crbegin();
        const auto nextOwned = [&token, &parentFrame](std::uint32_t handle) {
            while (token != parentFrame.occurrences.crend()
                   && token->stream != DRW::DwgObjectHandleStream::Handles)
                ++token;
            if (token == parentFrame.occurrences.crend()
                || token->token.code != 3u || token->token.reference != handle)
                return false;
            ++token;
            return true;
        };
        if (!nextOwned(seqEnd.handle)) return false;
        for (auto vertex = ent->vertlist.crbegin(); vertex != ent->vertlist.crend(); ++vertex) {
            const DRW_Vertex* const entry = vertex->get();
            if (!entry || typeid(*entry) != typeid(DRW_Vertex)
                || !nextOwned(entry->handle)) return false;
        }
        return true;
    };
    const bool qualifyGroupVertices = parentOwnsEmittedChildren()
        && !objectWriter->m_pendingDwgGroupDictionaryEntries.empty()
        && objectWriter->ensurePendingDwgDictionaryIndexes()
        && !objectWriter->m_pendingDwgGroupHandles.empty();
    std::vector<std::pair<std::uint32_t, std::uint32_t>> qualifiedGroupVertices;
    const auto encodePolylineChild = [&](DRW_Entity* child) {
        // Bind the permit to this writer and exact child, only for the
        // duration of encoding. The modern writer consumes it before any
        // callbacks so a reentrant write cannot inherit it.
        struct ScopedChildPermit {
            DRW_Entity*& slot;
            DRW_Entity* previous;
            ~ScopedChildPermit() { slot = previous; }
        };
        if (!guardedChildProfile)
            return writer->encodeEntity(child);
        ScopedChildPermit permit{objectWriter->m_ac1021PolylineChildPermit,
                                 objectWriter->m_ac1021PolylineChildPermit};
        permit.slot = child;
        return writer->encodeEntity(child);
    };
    for (auto& v : ent->vertlist) {
        const auto emittedReactors = qualifyGroupVertices && v->reactorHandles.size() == 1u
            ? v->reactorHandles : std::vector<std::uint32_t>{};
        if (!encodePolylineChild(v.get()))
            return fail();
        if (useEntityFrameBatchRollback)
            frameCheckpoints.push_back(objectWriter->m_lastEntityFrameCheckpoint);
        DRW::DwgObjectFrameReceipt vertexFrame;
        if (!writer->getLastDwgObjectFrame(vertexFrame)
            || !appendFrame(DRW::DwgCompoundEntityFrameRole::Vertex,
                            vertexFrame, v->handle)) {
            return fail();
        }
        if (qualifyGroupVertices && !emittedReactors.empty()
            && v->reactorHandles == emittedReactors
            && vertexFrame.version == DRW::AC1021) {
            std::size_t ordinal = 0u;
            bool exactCommonHandles = true;
            for (const auto& occurrence : vertexFrame.occurrences) {
                if (occurrence.stream != DRW::DwgObjectHandleStream::Handles)
                    continue;
                if (ordinal <= emittedReactors.size()) {
                    const auto expected = ordinal == 0u ? ent->handle
                        : emittedReactors[ordinal - 1u];
                    if (occurrence.token.code != 4u
                        || occurrence.token.reference != expected)
                        exactCommonHandles = false;
                }
                ++ordinal;
            }
            if (exactCommonHandles && ordinal > emittedReactors.size()) {
                const auto group = emittedReactors.front();
                if (objectWriter->m_pendingDwgGroupHandles.count(group) == 1u
                    && group != v->handle && group != ent->handle
                    && objectWriter->m_pendingDwgGroupHandles.count(v->handle) == 0u) {
                    if (objectWriter->m_ac1021PolylineGroupVertexLedger.size()
                            >= dwgSafety::MaxDwgReadObjectCount
                        || qualifiedGroupVertices.size()
                        >= dwgSafety::MaxDwgReadObjectCount
                            - objectWriter->m_ac1021PolylineGroupVertexLedger.size())
                        return fail();
                    qualifiedGroupVertices.emplace_back(v->handle, group);
                }
            }
        }
    }
    if (legacyChain && g_throwNextLegacyPolylineForTest) {
        g_throwNextLegacyPolylineForTest = false;
        throw std::bad_alloc();
    }
    if (guardedChildProfile && g_throwNextAc1021PolylineForTest) {
        g_throwNextAc1021PolylineForTest = false;
        throw std::bad_alloc();
    }
    if (consumeCompoundSeqEndFailureForTest()
        || !encodePolylineChild(&seqEnd))
        return fail();
    if (useEntityFrameBatchRollback)
        frameCheckpoints.push_back(objectWriter->m_lastEntityFrameCheckpoint);
    DRW::DwgObjectFrameReceipt seqEndFrame;
    if (!writer->getLastDwgObjectFrame(seqEndFrame)
        || !appendFrame(DRW::DwgCompoundEntityFrameRole::SeqEnd,
                        seqEndFrame, seqEnd.handle)
        || receipt.frames.size() != ent->vertlist.size() + 2) {
        return fail();
    }
    receipt.valid = true;
    for (const auto& edge : qualifiedGroupVertices) {
        objectWriter->m_ac1021PolylineGroupVertexLedger.push_back(edge);
        if (!objectWriter->m_ac1021PolylineGroupVertexIndex.insert(edge).second) {
            objectWriter->m_ac1021PolylineGroupVertexLedger.pop_back();
            return fail();
        }
    }
    if (guardedPolyline) {
        // All potentially throwing work precedes moving the rollback
        // checkpoint or publishing success/receipt state.
        auto transaction = std::make_unique<DwgWriteTransaction>();
        transaction->entityMutations = mutations;
        rememberCallerMutations(mutations);
        if (legacyChain && g_throwNextLegacyPolylineLateForTest) {
            g_throwNextLegacyPolylineLateForTest = false;
            throw std::bad_alloc();
        }
        if (guardedChildProfile && g_throwNextAc1021PolylineLateForTest) {
            g_throwNextAc1021PolylineLateForTest = false;
            throw std::bad_alloc();
        }
        static_assert(std::is_nothrow_move_assignable<dwgWriter::CompoundWriteCheckpoint>::value,
                      "polyline transaction commit must not throw");
        static_assert(std::is_nothrow_move_assignable<DRW::DwgObjectFrameReceipt>::value,
                      "polyline frame receipt commit must not throw");
        static_assert(std::is_nothrow_move_assignable<DRW::DwgCompoundEntityWriteReceipt>::value,
                      "polyline compound receipt commit must not throw");
        transaction->checkpoint = std::move(checkpoint);
        m_lastDwgObjectFrame = std::move(parentFrame);
        m_lastDwgObjectFrameValid = true;
        m_lastDwgCompoundEntityWriteReceipt = std::move(receipt);
        m_lastWriteTransaction = std::move(transaction);
        ++m_successfulEntityWrites;
        m_lastSuccessfulEntityHandle = ent->handle;
        return recordWriteResult(WriteSkipKind::Entity, true);
    }
    ++m_successfulEntityWrites;
    m_lastSuccessfulEntityHandle = ent->handle;
    m_lastDwgObjectFrame = std::move(parentFrame);
    m_lastDwgObjectFrameValid = true;
    m_lastDwgCompoundEntityWriteReceipt = std::move(receipt);
    auto transaction = std::make_unique<DwgWriteTransaction>();
    if (useEntityFrameBatchRollback) {
        transaction->entityFrameBatchRollback =
            [objectWriter, frameCheckpoints = std::move(frameCheckpoints)]() {
                return objectWriter->rollbackEntityFrameBatch(frameCheckpoints);
            };
    } else {
        transaction->checkpoint = std::move(checkpoint);
    }
    transaction->entityMutations = mutations;
    rememberCallerMutations(mutations);
    m_lastWriteTransaction = std::move(transaction);
    return recordWriteResult(WriteSkipKind::Entity, true);
}

bool dwgRW::writeLeader(DRW_Leader *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeMLeader(DRW_MLeader *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeViewport(DRW_Viewport *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

// Phase 6.1 — SHAPE passthrough (no native LibreCAD entity).
bool dwgRW::writeShape(DRW_Shape *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

// Phase 6.2 — OLE2FRAME passthrough (opaque payload preserved by encodeDwg).
bool dwgRW::writeOle2Frame(DRW_Ole2Frame *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

// Legacy OLEFRAME passthrough. The typed encoder retains the bounded opaque
// payload while the raw unsupported carrier keeps exact source bytes available
// for same-version replay when the high-level filter needs it.
bool dwgRW::writeOleFrame(DRW_OleFrame *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

// Table-record add* methods — forward to dwgWriter15 via dynamic_cast since
// the add*() API lives on dwgWriter15 (all concrete writers derive from it).
// Declared early so entity writers (IMAGE / IMAGEDEF) can reuse it.
static dwgWriter15 *asWriter15(std::unique_ptr<dwgWriter> &w) {
    return dynamic_cast<dwgWriter15 *>(w.get());
}

void dwgRW::setDwgWriteFailurePointForTest(
    DwgWriteFailurePoint point) {
    if (point == DwgWriteFailurePoint::AfterFirstBlockOwnedEntity) {
        m_failAfterFirstBlockOwnedEntityForTest = true;
        return;
    }
    if (auto *w = asWriter15(writer); w != nullptr)
        w->setWriteFailurePointForTest(static_cast<std::uint8_t>(point));
}

bool dwgRW::writeDwgObjectsForTest() {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return writer != nullptr && writer->writeDwgObjects();
}

bool dwgRW::emitDeferredBlockControlForTest() {
    return writer != nullptr && writer->emitDeferredBlockControl();
}

bool dwgRW::writeMesh(DRW_Mesh *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent != nullptr && !ent->propertyOverrides.empty()) {
        // The current DWG encoder only has a verified base-cage mapping.
        // Abort the entire save as well as this entity call so a consumer
        // cannot ignore the per-entity result and publish a lossy file.
        markDwgWriteFailure();
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "unsupported-mesh-property-overrides",
            "DWG MESH property overrides have no verified encoding",
            0, false, ent->handle, ent->handle != 0);
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeWipeout(DRW_Wipeout *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);
    // WIPEOUT is fixed entity type 1109; no CLASSES registration is needed.
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeImageDef(DRW_ImageDef *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    auto *w = asWriter15(writer);
    if (w == nullptr || object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, object,
        [w, object] { return w->writeImageDef(*object); });
}

bool dwgRW::writeImageDefinitionReactor(DRW_ImageDefinitionReactor *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    auto *w = asWriter15(writer);
    if (w == nullptr || object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, object,
        [w, object] { return w->writeImageDefinitionReactor(*object); });
}

bool dwgRW::registerPointCloudDefObjectClass(DRW_PointCloudDef *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerPointCloudDefObjectClass(object->m_kind,
                                                  object->handle));
}

bool dwgRW::writePointCloudDef(DRW_PointCloudDef *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, object,
        [w, object] { return w->writePointCloudDef(*object); });
}

bool dwgRW::registerNavisworksModelDefObjectClass(
    DRW_NavisworksModelDef *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerNavisworksModelDefObjectClass(object->handle));
}

bool dwgRW::writeNavisworksModelDef(DRW_NavisworksModelDef *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, object,
        [w, object] { return w->writeNavisworksModelDef(*object); });
}

bool dwgRW::registerPointCloudColorMapObjectClass(
    DRW_PointCloudColorMap *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerPointCloudColorMapObjectClass(object->handle));
}

bool dwgRW::writePointCloudColorMap(DRW_PointCloudColorMap *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, object,
        [w, object] { return w->writePointCloudColorMap(*object); });
}

bool dwgRW::registerImageDefReactorObjectClass(
    DRW_ImageDefinitionReactor *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    const std::uint32_t handle = object != nullptr ? object->handle : 0;
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerImageDefReactorObjectClass(handle));
}

bool dwgRW::writeImage(DRW_Image *ent, const std::string *fileName, const DRW_ImageDef *definition,
                       const DRW_ImageDefinitionReactor *reactorDefinition) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);

    dwgWriter::CompoundWriteCheckpoint compoundCheckpoint;
    bool hasCompoundWrite = false;
    bool hasImageFrame = false;
    bool imageEncodingStarted = false;
    dwgWriter15::EntityFrameCheckpoint entityCheckpoint;
    dwgWriter15 *entityCheckpointWriter = nullptr;
    std::uint64_t precedingFrameGeneration = 0u;
    const auto successfulWritesBefore = m_successfulEntityWrites;
    const auto rollbackCompoundImage = [&]() {
        if (writer == nullptr)
            return;
        if (hasCompoundWrite)
            writer->rollbackCompoundWrite(compoundCheckpoint);
        else if (entityCheckpointWriter != nullptr)
            entityCheckpointWriter->rollbackEntityFrame(entityCheckpoint, true);
        else
            return;
        if (hasImageFrame && m_lastWriteTransaction) {
            restoreEntityWriteStates(m_lastWriteTransaction->entityMutations);
            forgetCallerMutations(m_lastWriteTransaction->entityMutations);
        }
        m_lastWriteTransaction.reset();
        m_lastSuccessfulEntityHandle = 0;
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_lastDwgCompoundEntityWriteReceipt = {};
        m_successfulEntityWrites = successfulWritesBefore;
        hasCompoundWrite = false;
        entityCheckpointWriter = nullptr;
    };

    try {
        // Keep caller-visible handle/reference and inferred clip fields staged
        // until the complete IMAGE transaction has been accepted.
        DRW_Image image = *ent;

        // When a path is provided, emit IMAGEDEF + reactor and wire handles so
        // re-read delivers both the entity frame and linkImage().
        if (fileName != nullptr && !fileName->empty()) {
            auto *w = asWriter15(writer);
            if (w == nullptr)
                return recordWriteResult(WriteSkipKind::Entity, false);

            // Reject unsupported retained DataStorage state before taking the
            // document-wide compound snapshot; this preflight cannot mutate the
            // writer and should not copy its existing ledgers on a known refusal.
            if ((definition != nullptr && definition->hasDataStorageBinaryData()) ||
                (reactorDefinition != nullptr && reactorDefinition->hasDataStorageBinaryData()) ||
                (definition != nullptr &&
                 definition->reactorHandles.size() >= dwgSafety::MaxReactorCount) ||
                (reactorDefinition != nullptr &&
                 reactorDefinition->reactorHandles.size() > dwgSafety::MaxReactorCount))
                return recordWriteResult(WriteSkipKind::Object, false);

            // IMAGE is a compound write: IMAGEDEF and IMAGEDEF_REACTOR must not
            // survive if the final IMAGE frame is rejected. Keep one boundary
            // around all three frames and retain it for the public rollback API.
            compoundCheckpoint = writer->checkpointCompoundWrite();
            hasCompoundWrite = true;

            DRW_ImageDef imageDef;
            if (definition != nullptr)
                imageDef = *definition;
            imageDef.handle = 0;
            imageDef.name = *fileName;
            if (definition == nullptr) {
                imageDef.u = image.sizeu;
                imageDef.v = image.sizev;
                imageDef.up = 1.0;
                imageDef.vp = 1.0;
                imageDef.loaded = 1;
                imageDef.resolution = 0;
            }
            if (imageDef.parentHandle == 0)
                imageDef.parentHandle = 0xC; // named object dictionary default owner

            DRW_ImageDefinitionReactor reactor;
            if (reactorDefinition != nullptr)
                reactor = *reactorDefinition;
            if (reactorDefinition == nullptr)
                reactor.m_classVersion = 2;

            // Reserve retained targets before minting any companion identities.
            // A forward reference is not an emitted record, but it must not be
            // reused as the new IMAGE/IMAGEDEF/REACTOR's own identity.
            auto sourceReactors = imageDef.reactorHandles;
            std::sort(sourceReactors.begin(), sourceReactors.end());
            if ((!sourceReactors.empty() && sourceReactors.front() == 0u) ||
                std::adjacent_find(sourceReactors.begin(), sourceReactors.end()) !=
                    sourceReactors.end()) {
                rollbackCompoundImage();
                return recordWriteResult(WriteSkipKind::Object, false);
            }
            const auto reserveReference = [w](std::uint32_t reference) {
                if (reference != 0u)
                    w->reserveHandle(reference);
            };
            reserveReference(image.handle);
            reserveReference(imageDef.parentHandle);
            reserveReference(imageDef.xDictHandle);
            reserveReference(reactor.xDictHandle);
            for (const auto reference : sourceReactors)
                reserveReference(reference);
            for (const auto reference : reactor.reactorHandles)
                reserveReference(reference);

            // IMAGEDEF's common preamble must count its generated reactor. Keep
            // the original definition/IMAGE/reactor allocation order, but allocate
            // all three before emitting the first frame or any common count.
            imageDef.handle = w->allocNextHandle();
            if (image.handle == 0u)
                image.handle = w->allocNextHandle();
            reactor.handle = w->allocNextHandle();
            reactor.parentHandle = image.handle;
            imageDef.reactorHandles.push_back(reactor.handle);
            DRW::DwgObjectFrameReceipt imageDefFrame;
            if (!w->writeImageDef(imageDef) || !w->getLastDwgObjectFrame(imageDefFrame) ||
                !imageDefFrame.valid || imageDefFrame.objectHandle != imageDef.handle ||
                imageDefFrame.version != version || imageDefFrame.generation == 0u ||
                imageDefFrame.generation == compoundCheckpoint.lastDwgObjectFrameGeneration) {
                rollbackCompoundImage();
                return recordWriteResult(WriteSkipKind::Object, false);
            }

            if (!w->writeImageDefinitionReactor(reactor)) {
                rollbackCompoundImage();
                return recordWriteResult(WriteSkipKind::Object, false);
            }
            DRW::DwgObjectFrameReceipt reactorFrame;
            if (!w->getLastDwgObjectFrame(reactorFrame) || !reactorFrame.valid ||
                reactorFrame.objectHandle != reactor.handle || reactorFrame.version != version ||
                reactorFrame.generation == 0u ||
                reactorFrame.generation == imageDefFrame.generation) {
                // The outer IMAGE checkpoint already owns the complete
                // IMAGEDEF/REACTOR/IMAGE rollback, including the class-instance
                // ledgers registered by the reactor. Require the intermediate
                // frame receipt here without taking a second full snapshot.
                rollbackCompoundImage();
                return recordWriteResult(WriteSkipKind::Object, false);
            }

            image.ref = imageDef.handle;
            image.m_imageDefReactorHandle = reactor.handle;
            precedingFrameGeneration = reactorFrame.generation;
        } else if (image.ref == 0u || image.m_imageDefReactorHandle == 0u) {
            return recordWriteResult(WriteSkipKind::Entity, false);
        }

        // IMAGE uses fixed oType 101 — no custom class registration.
        if (image.m_clipBoundaryType == 0 && image.clipPath.empty()) {
            // Default full-image rectangle so encodeDwg accepts a fresh IMAGE.
            image.m_clipBoundaryType = 1;
            image.clipPath = {DRW_Coord{-0.5, -0.5, 0.0},
                              DRW_Coord{image.sizeu - 0.5, image.sizev - 0.5, 0.0}};
        }
        // Unknown writers without the compact entity rollback contract need an
        // outer fallback boundary even when companions were supplied separately.
        if (!hasCompoundWrite && writer != nullptr && !writer->supportsLastEntityWriteRollback()) {
            compoundCheckpoint = writer->checkpointCompoundWrite();
            hasCompoundWrite = true;
        }
        if (!hasCompoundWrite && asWriter15(writer) != nullptr) {
            entityCheckpointWriter = asWriter15(writer);
            entityCheckpoint = entityCheckpointWriter->checkpointEntityFrame();
        }
        imageEncodingStarted = true;
        if (!encodeEntityForWrite(&image, ent)) {
            rollbackCompoundImage();
            return false;
        }
        hasImageFrame = true;
        if (!m_lastWriteTransaction || !m_lastDwgObjectFrameValid || !m_lastDwgObjectFrame.valid ||
            m_lastDwgObjectFrame.objectHandle != image.handle ||
            m_lastDwgObjectFrame.version != version || m_lastDwgObjectFrame.generation == 0u ||
            m_lastDwgObjectFrame.generation == precedingFrameGeneration) {
            if (!hasCompoundWrite)
                (void)rollbackLastDwgObjectWrite();
            rollbackCompoundImage();
            return recordWriteResult(WriteSkipKind::Entity, false);
        }
        *ent = image;
        if (hasCompoundWrite) {
            // The companions precede the entity, so retain the outer boundary
            // instead of the entity-only rollback. Move only after publication.
            m_lastWriteTransaction->checkpoint = std::move(compoundCheckpoint);
            m_lastWriteTransaction->usesWriterEntityRollback = false;
        }
        hasCompoundWrite = false;
        entityCheckpointWriter = nullptr;
        return true;
    } catch (...) {
        if (!hasCompoundWrite && imageEncodingStarted) {
            if (hasImageFrame || m_lastWriteTransaction)
                (void)rollbackLastDwgObjectWrite();
            else if (writer != nullptr && writer->supportsLastEntityWriteRollback())
                writer->rollbackLastEntityWrite();
        }
        rollbackCompoundImage();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
}

bool dwgRW::writePointCloud(DRW_PointCloud *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writePointCloudEx(DRW_PointCloudEx *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeNavisworksModel(DRW_NavisworksModel *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);
    if (!registerNavisworksModelEntityClass())
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeSurface(DRW_Surface *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr || ent->getDwgClassNum() == 0)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return encodeEntityForWrite(ent);
}

bool dwgRW::registerSurfaceEntityClass(DRW_Surface *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || ent == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerSurfaceEntityClass(ent));
}

bool dwgRW::registerDwgEntityClassInstance(std::uint16_t classNumber,
                                           std::uint32_t handle) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || handle == 0)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (handle == std::numeric_limits<std::uint32_t>::max())
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    writer->reserveHandle(handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerDwgEntityClassInstance(classNumber, handle));
}

std::uint32_t dwgRW::defineBlock(const std::string& name, const DRW_Coord& basePoint,
                           int insUnits) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr) {
        (void)recordWriteResult(WriteSkipKind::BlockDefinition, false);
        return 0;
    }
    const std::uint32_t handle = writer->defineBlock(name, basePoint, insUnits);
    (void)recordWriteResult(WriteSkipKind::BlockDefinition, handle != 0);
    return handle;
}

std::uint32_t dwgRW::defineBlock(const DRW_Block_Record& record) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr) {
        (void)recordWriteResult(WriteSkipKind::BlockDefinition, false);
        return 0;
    }
    const std::uint32_t handle = writer->defineBlock(record);
    (void)recordWriteResult(WriteSkipKind::BlockDefinition, handle != 0);
    return handle;
}

bool dwgRW::beginBlockContent(std::uint32_t blockRecordHandle) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool ok = writer != nullptr && writer->beginBlockContent(blockRecordHandle);
    if (!ok) {
        if (auto* native = dynamic_cast<dwgWriter15*>(writer.get()))
            native->recordUntrackedDwgObjectFailure();
    }
    return ok;
}

bool dwgRW::endBlockContent() {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool ok = writer != nullptr && writer->endBlockContent();
    if (!ok) {
        if (auto* native = dynamic_cast<dwgWriter15*>(writer.get()))
            native->recordUntrackedDwgObjectFailure();
    }
    return ok;
}

bool dwgRW::addLType(DRW_LType *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const std::uint32_t handle = w->addLType(*ent);
    if (handle != 0) {
        ent->handle = handle;
        rememberCallerMutation(mutation);
    } else {
        restoreTableWriteState(mutation);
    }
    return recordWriteResult(WriteSkipKind::TableRecord, handle != 0);
}
bool dwgRW::addLayer(DRW_Layer *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    std::uint32_t handle = 0u;
    bool canonicalRequested = false;
    try {
        auto* provider = dynamic_cast<DRW_DwgCanonicalLayerProvider*>(iface);
        canonicalRequested = provider != nullptr && provider->wantsDwgCanonicalLayerNulls(*ent);
        if (canonicalRequested) {
            const auto& xref = ent->xrefBlockHandle;
            std::uint32_t material = 0u, plot = 0u;
            bool hasMaterial = false, hasPlot = false;
            const bool r2007 = version == DRW::AC1021;
            const bool r2013 = version == DRW::AC1027;
            std::uint32_t stagedPlotDictionary = 0u, stagedPlotPlaceholder = 0u;
            const auto& unknown = ent->unknownHandle;
            if ((version != DRW::AC1024 && !r2007 && !r2013)
                || !w->canonicalLayerNameValid(ent->name)
                || !w->canonicalLayerNameAvailable(ent->name)
                || unknown.ref != 0u || unknown.ref64 != 0u || unknown.size != 0u
                || (unknown.code != 0u && unknown.code != DRW::DwgHardPointer)
                || (unknown.rawCode != 0u && unknown.rawCode != DRW::DwgHardPointer)
                || (!r2013 && (unknown.code != 0u || unknown.rawCode != 0u))
                || ent->hasDwgCommonLinkTail()
                || !ent->dwgHandleFieldSpans().empty()
                || ent->reactorCount() != 0 || !ent->reactorHandles.empty()
                || ent->xDictHandle != 0u || ent->extensionDictionaryFlag() > 1u
                || ent->hasDataStorageBinaryData() || !ent->appData.empty()
                || !ent->extData.empty() || !ent->pendingAppIdResolutions.empty()
                || !ent->pendingLayerRefResolutions.empty()
                || xref.ref != 0u || xref.ref64 != 0u || xref.size != 0u
                || (xref.code != 0u && xref.code != DRW::DwgHardPointer)
                || (xref.rawCode != 0u && xref.rawCode != DRW::DwgHardPointer)
                || !ent->getDxfMaterialHandle(material, hasMaterial) || !hasMaterial
                || !ent->getDxfPlotStyleHandle(plot, hasPlot) || !hasPlot
                || ((r2007 || r2013) && (!w->defaultDwgPlotStyleGraphHandles(
                                  stagedPlotDictionary, stagedPlotPlaceholder)
                              || stagedPlotDictionary == 0u
                              || stagedPlotPlaceholder != plot))
                || material == 0u || material == DRW::NoHandle
                || plot == 0u || plot == DRW::NoHandle || material == plot
                || material != ent->materialHandle.ref || plot != ent->plotStyleHandle.ref
                || !w->defaultDwgMaterialGraphActive()
                || material != w->defaultDwgMaterialGraphHandles()[3]) {
                markDwgWriteFailure();
                return recordWriteResult(WriteSkipKind::TableRecord, false);
            }
            DRW_Layer canonical(*ent);
            canonical.setDwgCommonObjectState(0, 1u, false);
            canonical.xrefBlockHandle.code = DRW::DwgHardPointer;
            if (r2013)
                canonical.unknownHandle.code = DRW::DwgHardPointer;
            handle = w->addLayer(canonical);
            if (handle != 0u && !w->bindCanonicalLayer(handle, plot)) {
                markDwgWriteFailure();
                handle = 0u;
            }
        } else {
            if (w->hasCanonicalLayers() && !w->canonicalLayerNameAvailable(ent->name)) {
                markDwgWriteFailure();
                return recordWriteResult(WriteSkipKind::TableRecord, false);
            }
            handle = w->addLayer(*ent);
        }
    } catch (...) {
        restoreTableWriteState(mutation);
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    }
    if (handle != 0) {
        ent->handle = handle;
        rememberCallerMutation(mutation);
    } else {
        restoreTableWriteState(mutation);
        if (canonicalRequested) markDwgWriteFailure();
    }
    return recordWriteResult(WriteSkipKind::TableRecord, handle != 0);
}
bool dwgRW::addTextstyle(DRW_Textstyle *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const std::uint32_t handle = w->addTextstyle(*ent);
    if (handle != 0) {
        ent->handle = handle;
        rememberCallerMutation(mutation);
    } else {
        restoreTableWriteState(mutation);
    }
    return recordWriteResult(WriteSkipKind::TableRecord, handle != 0);
}
bool dwgRW::addUCS(DRW_UCS *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const bool ok = w->addUcs(*ent);
    if (ok)
        rememberCallerMutation(mutation);
    else
        restoreTableWriteState(mutation);
    return recordWriteResult(WriteSkipKind::TableRecord, ok);
}
bool dwgRW::addView(DRW_View *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const bool ok = w->addView(*ent);
    if (ok)
        rememberCallerMutation(mutation);
    else
        restoreTableWriteState(mutation);
    return recordWriteResult(WriteSkipKind::TableRecord, ok);
}
bool dwgRW::addVport(DRW_Vport *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const bool ok = w->addVport(*ent);
    if (ok)
        rememberCallerMutation(mutation);
    else
        restoreTableWriteState(mutation);
    return recordWriteResult(WriteSkipKind::TableRecord, ok);
}
bool dwgRW::addViewportEntityHeader(DRW_ViewportEntityHeader *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const bool ok = w->addViewportEntityHeader(*ent);
    if (ok)
        rememberCallerMutation(mutation);
    else
        restoreTableWriteState(mutation);
    return recordWriteResult(WriteSkipKind::TableRecord, ok);
}
bool dwgRW::addDimstyle(DRW_Dimstyle *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const std::uint32_t handle = w->addDimstyle(*ent);
    if (handle != 0) {
        ent->handle = handle;
        rememberCallerMutation(mutation);
    } else {
        restoreTableWriteState(mutation);
    }
    return recordWriteResult(WriteSkipKind::TableRecord, handle != 0);
}
bool dwgRW::addAppId(DRW_AppId *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const std::uint32_t handle = w->addAppId(*ent);
    if (handle != 0) {
        ent->handle = handle;
        rememberCallerMutation(mutation);
    } else {
        restoreTableWriteState(mutation);
    }
    return recordWriteResult(WriteSkipKind::TableRecord, handle != 0);
}

bool dwgRW::writeAcDbPlaceholder(DRW_AcDbPlaceholder *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);

    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeAcDbPlaceholder(*object); });
}

bool dwgRW::writeVbaProject(DRW_VbaProject *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeVbaProject(*object); });
}

bool dwgRW::writeDbColor(DRW_DbColor *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeDbColor(*object); });
}

bool dwgRW::registerDbColorObjectClass(DRW_DbColor *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerDbColorObjectClass(object->handle));
}

bool dwgRW::registerPlotSettingsObjectClass(std::uint32_t handle) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (handle != 0)
        writer->reserveHandle(handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerPlotSettingsObjectClass(handle));
}

bool dwgRW::validateDwgClassInstanceCounts() const {
    return writer != nullptr && writer->validateDwgClassInstanceCounts();
}

bool dwgRW::registerDimensionAssociationObjectClass(
    DRW_DimensionAssociation *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerDimensionAssociationObjectClass(object->handle));
}

bool dwgRW::writeDimensionAssociation(DRW_DimensionAssociation *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeDimensionAssociation(*object); });
}

bool dwgRW::registerEvaluationGraphObjectClass(
    DRW_EvaluationGraph *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerEvaluationGraphObjectClass(object->handle));
}

bool dwgRW::writeEvaluationGraph(DRW_EvaluationGraph *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeEvaluationGraph(*object); });
}

bool dwgRW::writeBlockRepresentationData(
    DRW_BlockRepresentationData *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeBlockRepresentationData(*object); });
}

bool dwgRW::registerSunObjectClass(DRW_Sun *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerSunObjectClass(object->handle));
}

bool dwgRW::writeSun(DRW_Sun *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeSun(*object); });
}

bool dwgRW::registerMLeaderStyleObjectClass(DRW_MLeaderStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerMLeaderStyleObjectClass(object->handle));
}

bool dwgRW::writeMLeaderStyle(DRW_MLeaderStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeMLeaderStyle(*object); });
}

bool dwgRW::registerTableStyleObjectClass(DRW_TableStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerTableStyleObjectClass(object->handle));
}

bool dwgRW::writeTableStyle(DRW_TableStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeTableStyle(*object); });
}

bool dwgRW::registerCellStyleMapObjectClass(DRW_CellStyleMap *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerCellStyleMapObjectClass(object->handle));
}

bool dwgRW::writeCellStyleMap(DRW_CellStyleMap *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeCellStyleMap(*object); });
}

bool dwgRW::registerTableContentObjectClass(DRW_TableContentObject *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr || getVersion() != DRW::AC1021)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerTableContentObjectClass(object->handle));
}

bool dwgRW::writeTableContent(DRW_TableContentObject *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || getVersion() != DRW::AC1021)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeTableContent(*object); });
}

bool dwgRW::writeTableStyleCellStyleMapGraph(
    DRW_TableStyle *tableStyle, DRW_Dictionary *extensionDictionary,
    DRW_CellStyleMap *cellStyleMap) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (tableStyle == nullptr || extensionDictionary == nullptr
        || cellStyleMap == nullptr || writer == nullptr
        || getVersion() != DRW::AC1021) {
        return recordWriteResult(WriteSkipKind::Object, false);
    }

    static constexpr char kCellStyleMapKey[] =
        "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP";
    const std::uint32_t tableStyleHandle = tableStyle->handle;
    const std::uint32_t dictionaryHandle = extensionDictionary->handle;
    const std::uint32_t cellStyleMapHandle = cellStyleMap->handle;
    if (tableStyleHandle == 0u || dictionaryHandle == 0u
        || cellStyleMapHandle == 0u
        || tableStyleHandle == dictionaryHandle
        || tableStyleHandle == cellStyleMapHandle
        || dictionaryHandle == cellStyleMapHandle
        || tableStyle->parentHandle == 0u
        || tableStyle->xDictHandle != dictionaryHandle
        // In the DWG common-object header, zero means the hard xdictionary
        // handle follows; one suppresses it.
        || tableStyle->extensionDictionaryFlag() != 0u
        || extensionDictionary->parentHandle != tableStyleHandle
        || extensionDictionary->hardOwner != 1
        || cellStyleMap->parentHandle != dictionaryHandle) {
        return recordWriteResult(WriteSkipKind::Object, false);
    }

    const auto canonicalKeyCount = std::count_if(
        extensionDictionary->m_entries.cbegin(),
        extensionDictionary->m_entries.cend(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == kCellStyleMapKey;
        });
    const auto targetHandleCount = std::count_if(
        extensionDictionary->m_entries.cbegin(),
        extensionDictionary->m_entries.cend(),
        [cellStyleMapHandle](const DRW_Dictionary::Entry& entry) {
            return entry.m_handle == cellStyleMapHandle;
        });
    if (canonicalKeyCount != 1 || targetHandleCount != 1) {
        return recordWriteResult(WriteSkipKind::Object, false);
    }
    const auto canonicalEntry = std::find_if(
        extensionDictionary->m_entries.cbegin(),
        extensionDictionary->m_entries.cend(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == kCellStyleMapKey;
        });
    if (canonicalEntry == extensionDictionary->m_entries.cend()
        || canonicalEntry->m_handle != cellStyleMapHandle) {
        return recordWriteResult(WriteSkipKind::Object, false);
    }

    auto *objectWriter = asWriter15(writer);
    if (objectWriter == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [objectWriter, tableStyle, extensionDictionary, cellStyleMap] {
            return objectWriter->writeTableStyle(*tableStyle)
                && objectWriter->writeDictionary(*extensionDictionary)
                && objectWriter->writeCellStyleMap(*cellStyleMap);
        });
}

bool dwgRW::registerMaterialObjectClass(DRW_Material *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (auto* w = asWriter15(writer); w && w->defaultDwgMaterialGraphActive()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    }
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerMaterialObjectClass(object->handle));
}

bool dwgRW::writeMaterial(DRW_Material *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (auto* w = asWriter15(writer); w && w->defaultDwgMaterialGraphActive()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Object, false);
    }
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    if (object->requiresRawDxfMaterialReplay()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Object, false);
    }
    if (version > DRW::AC1018
        && !((version == DRW::AC1024
              && object->canReplayAc1024AutoCad2016DefaultDwgBody())
             || (version == DRW::AC1027
                 && object->canReplayAc1027DefaultDwgBody()))) {
        // A caller that ignores this per-object refusal must not publish a
        // drawing missing a modern MATERIAL body or detached map strings.
        markDwgWriteFailure();
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::WriteFailure,
            "material-modern-profile",
            "MATERIAL output is outside the exact source-bound replay profiles",
            0, false, object->handle, object->handle != 0);
        return recordWriteResult(WriteSkipKind::Object, false);
    }
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeMaterial(*object); });
}

bool dwgRW::registerLightListObjectClass(DRW_LightList *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerLightListObjectClass(object->handle));
}

bool dwgRW::writeLightList(DRW_LightList *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeLightList(*object); });
}

bool dwgRW::registerBackgroundObjectClass(DRW_Background *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerBackgroundObjectClass(object->m_kind, object->handle));
}

bool dwgRW::writeBackground(DRW_Background *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeBackground(*object); });
}

bool dwgRW::registerSunStudyObjectClass(DRW_SunStudy *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerSunStudyObjectClass(object->handle));
}

bool dwgRW::writeSunStudy(DRW_SunStudy *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeSunStudy(*object); });
}

bool dwgRW::registerMotionPathObjectClass(DRW_MotionPath *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerMotionPathObjectClass(object->handle));
}

bool dwgRW::writeMotionPath(DRW_MotionPath *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeMotionPath(*object); });
}

bool dwgRW::registerCurvePathObjectClass(DRW_CurvePath *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerCurvePathObjectClass(object->handle));
}

bool dwgRW::writeCurvePath(DRW_CurvePath *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeCurvePath(*object); });
}

bool dwgRW::registerPointPathObjectClass(DRW_PointPath *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerPointPathObjectClass(object->handle));
}

bool dwgRW::writePointPath(DRW_PointPath *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writePointPath(*object); });
}

bool dwgRW::registerObjectPtrObjectClass(DRW_ObjectPtr *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerObjectPtrObjectClass(object->handle));
}

bool dwgRW::writeObjectPtr(DRW_ObjectPtr *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeObjectPtr(*object); });
}

bool dwgRW::registerPartialViewingIndexObjectClass(
    DRW_PartialViewingIndex *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerPartialViewingIndexObjectClass(object->handle));
}

bool dwgRW::writePartialViewingIndex(DRW_PartialViewingIndex *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writePartialViewingIndex(*object); });
}

bool dwgRW::registerRenderSettingsObjectClass(DRW_RenderSettings *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerRenderSettingsObjectClass(object->m_kind,
                                                   object->handle));
}

bool dwgRW::writeRenderSettings(DRW_RenderSettings *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeRenderSettings(*object); });
}

bool dwgRW::registerVisualStyleObjectClass(DRW_VisualStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerVisualStyleObjectClass(object->handle));
}

bool dwgRW::writeVisualStyle(DRW_VisualStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeVisualStyle(*object); });
}

bool dwgRW::writeDictionary(DRW_Dictionary *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    if (w->conflictsDefaultDwgPlotStyleDictionary(*object)
        || w->conflictsDefaultDwgMaterialDictionary(*object)) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Object, false);
    }
    const bool wrote = writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeDictionary(*object); });
    if (!wrote && object->handle != 0u
        && std::any_of(m_pendingTableGraphValidation.cbegin(),
                       m_pendingTableGraphValidation.cend(),
                       [object](const DRW_Table& table) {
                           return table.xDictHandle == object->handle;
                       }))
        markDwgWriteFailure();
    return wrote;
}

bool dwgRW::writeXRecord(DRW_XRecord *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeXRecord(*object); });
}

bool dwgRW::writePlotSettings(DRW_PlotSettings *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    // The explicit-handle path emits one frame, consumes its registered class
    // instance, and may append one deferred dictionary entry. Its compact
    // checkpoint captures both effects. The zero-handle path records a
    // class-wide emission count with no handle key, so retain the comprehensive
    // transaction until that count has a bounded checkpoint.
    if (object->handle != 0) {
        return writeFixedObjectFrameTransaction(
            WriteSkipKind::Object, w, object, nullptr,
            [w, object] { return w->writePlotSettings(*object); });
    }
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writePlotSettings(*object); });
}

bool dwgRW::writeLayout(DRW_Layout *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeLayout(*object); });
}

bool dwgRW::writeGroup(DRW_Group *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    const bool written = writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeGroup(*object); });
    if (!written)
        markDwgWriteFailure();
    return written;
}

bool dwgRW::writeMLineStyle(DRW_MLineStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeMLineStyle(*object); }, true);
}

bool dwgRW::registerRasterVariablesObjectClass(DRW_RasterVariables *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerRasterVariablesObjectClass(object->handle));
}

bool dwgRW::writeRasterVariables(DRW_RasterVariables *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeRasterVariables(*object); });
}

bool dwgRW::registerWipeoutVariablesObjectClass(DRW_WipeoutVariables *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerWipeoutVariablesObjectClass(object->handle));
}

bool dwgRW::registerWipeoutEntityClass() {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerWipeoutEntityClass());
}

bool dwgRW::writeWipeoutVariables(DRW_WipeoutVariables *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeWipeoutVariables(*object); });
}

bool dwgRW::registerGeoDataObjectClass(DRW_GeoData *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerGeoDataObjectClass(object->handle));
}

bool dwgRW::writeGeoData(DRW_GeoData *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeGeoData(*object); });
}

bool dwgRW::registerSpatialFilterObjectClass(DRW_SpatialFilter *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerSpatialFilterObjectClass(object->handle));
}

bool dwgRW::writeSpatialFilter(DRW_SpatialFilter *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeSpatialFilter(*object); });
}

// PR 8d.2a — five small no-storage OBJECTS families.  Same wrapper shape as
// the PR 8d.1b/c/d trio (RasterVariables/GeoData/SpatialFilter).
bool dwgRW::registerScaleObjectClass(DRW_Scale *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerScaleObjectClass(object->handle));
}

bool dwgRW::writeScale(DRW_Scale *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeScale(*object); });
}

bool dwgRW::registerIDBufferObjectClass(DRW_IDBuffer *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerIDBufferObjectClass(object->handle));
}

bool dwgRW::writeIDBuffer(DRW_IDBuffer *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeIDBuffer(*object); });
}

bool dwgRW::registerLayerIndexObjectClass(DRW_LayerIndex *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerLayerIndexObjectClass(object->handle));
}

bool dwgRW::writeLayerIndex(DRW_LayerIndex *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeLayerIndex(*object); });
}

bool dwgRW::registerSpatialIndexObjectClass(DRW_SpatialIndex *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerSpatialIndexObjectClass(object->handle));
}

bool dwgRW::writeSpatialIndex(DRW_SpatialIndex *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeSpatialIndex(*object); });
}

bool dwgRW::registerDictionaryVarObjectClass(DRW_DictionaryVar *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerDictionaryVarObjectClass(object->handle));
}

bool dwgRW::writeDictionaryVar(DRW_DictionaryVar *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeDictionaryVar(*object); });
}

// PR 8d.2b — four larger no-storage OBJECTS families.  Same wrapper shape as
// the PR 8d.2a trio.
bool dwgRW::registerDictionaryWithDefaultObjectClass(DRW_DictionaryWithDefault *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerDictionaryWithDefaultObjectClass(object->handle));
}

bool dwgRW::writeDictionaryWithDefault(DRW_DictionaryWithDefault *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    if (w->conflictsDefaultDwgPlotStyleDictionary(
            *object, object->m_defaultEntryHandle, true)
        || w->conflictsDefaultDwgMaterialDictionary(*object, object->m_defaultEntryHandle)) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Object, false);
    }
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeDictionaryWithDefault(*object); });
}

bool dwgRW::registerSortEntsTableObjectClass(DRW_SortEntsTable *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerSortEntsTableObjectClass(object->handle));
}

bool dwgRW::writeSortEntsTable(DRW_SortEntsTable *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeSortEntsTable(*object); });
}

bool dwgRW::registerFieldListObjectClass(DRW_FieldList *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerFieldListObjectClass(object->handle));
}

bool dwgRW::writeFieldList(DRW_FieldList *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeFieldList(*object); });
}

bool dwgRW::registerFieldObjectClass(DRW_Field *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (consumeFieldClassRegistrationFailureForTest())
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerFieldObjectClass(object->handle));
}

bool dwgRW::writeField(DRW_Field *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeField(*object); });
}

bool dwgRW::registerUnderlayDefinitionObjectClass(
    DRW_UnderlayDefinition *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerUnderlayDefinitionObjectClass(object->kind,
                                                      object->handle));
}

bool dwgRW::writeUnderlayDefinition(DRW_UnderlayDefinition *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeUnderlayDefinition(*object); });
}

bool dwgRW::registerRawDwgObjectClass(const DRW_UnsupportedObject *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    const bool registered = writer->registerRawObjectClass(*object);
    if (registered && object->m_handle != 0)
        writer->reserveHandle(object->m_handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration, registered);
}

bool dwgRW::writeRawDwgObject(DRW_UnsupportedObject *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (auto* w = asWriter15(writer); w && w->defaultDwgMaterialGraphActive()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::RawObject, false);
    }
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::RawObject, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::RawObject, false);
    const bool written = w->replayRawObject(*object, nullptr);
    if (!written)
        w->rollbackRawObjectClassInstance(*object);
    return recordWriteResult(WriteSkipKind::RawObject, written);
}

bool dwgRW::writeRawDwgObject(
    DRW_UnsupportedObject *object,
    const DRW_ModelerGeometry *typedModeler) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (auto* w = asWriter15(writer); w && w->defaultDwgMaterialGraphActive()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::RawObject, false);
    }
    if (object == nullptr || typedModeler == nullptr)
        return recordWriteResult(WriteSkipKind::RawObject, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::RawObject, false);
    const bool written = w->replayRawObject(*object, typedModeler);
    if (!written)
        w->rollbackRawObjectClassInstance(*object);
    return recordWriteResult(WriteSkipKind::RawObject, written);
}

bool dwgRW::writeRawDwgSection(const DRW_RawDwgSection *section) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (auto* w = asWriter15(writer); w && w->defaultDwgMaterialGraphActive()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::RawSection, false);
    }
    if (section == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::RawSection, false);
    return recordWriteResult(WriteSkipKind::RawSection,
                             writer->addRawDwgSection(*section));
}

bool dwgRW::registerSectionObjectClass(DRW_Section *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerSectionObjectClass(object->m_kind, object->handle));
}

bool dwgRW::writeSection(const DRW_Section *section) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (section == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, section] { return w->writeSection(*section); });
}

bool dwgRW::registerTvDevicePropertiesObjectClass(
    DRW_TvDeviceProperties *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerTvDevicePropertiesObjectClass(object->handle));
}

bool dwgRW::writeTvDeviceProperties(DRW_TvDeviceProperties *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeTvDeviceProperties(*object); });
}

bool dwgRW::registerVxControlObjectClass(DRW_VxControl *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerVxControlObjectClass(object->handle));
}

bool dwgRW::writeVxControl(DRW_VxControl *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeVxControl(*object); });
}

bool dwgRW::registerVxTableRecordObjectClass(DRW_VxTableRecord *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerVxTableRecordObjectClass(object->handle));
}

bool dwgRW::writeVxTableRecord(DRW_VxTableRecord *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeVxTableRecord(*object); });
}

std::unique_ptr<dwgReader> dwgRW::createReaderForVersion(
    DRW::Version version, std::unique_ptr<dwgBuffer> buffer, dwgRW *p)
{
    switch ( version ) {
       // unsupported (no parser exists)
       case DRW::UNKNOWNV:
       case DRW::MC00:
       case DRW::AC12:
       case DRW::AC150:
       case DRW::AC1002:
           break;          // R2.5: same family as R2.6, but no corpus fixture
                           //       to validate -> left rejected for now.
       case DRW::AC14:     // R1.40: dedicated pre-R2.0b reader (different
                           //   container: no @0x14 section pointers / no
                           //   per-record size or CRC; entity stream @0x202).
           return std::unique_ptr< dwgReader >( new dwgReaderR1_40(std::move(buffer), p) );
       case DRW::AC210:    // R2.10, R2.6, R9: same pre-R13 container as R10 (the
       case DRW::AC1003:   //   SINCE(R_2_0b)/PRE(R_10) branch). dwgReaderR11
       case DRW::AC1004:   //   handles them via `version`-gated deltas (1B LTYPE
                           //   handle, 2D LINE/POINT/3DLINE bodies, elevation-
                           //   for-all). Validated vs dwgread.
       case DRW::AC1006:   // R10: 1B LTYPE handle; bodies read 3D unless HAS_ELEVATION.
       case DRW::AC1009:   // R11: 2B LTYPE handle + 2-byte table `used` field.
           return std::unique_ptr< dwgReader >( new dwgReaderR11(std::move(buffer), p) );

       case DRW::AC1012:
       case DRW::AC1014:
       case DRW::AC1015:
           return std::unique_ptr< dwgReader >( new dwgReader15(std::move(buffer), p) );

       case DRW::AC1018:
           return std::unique_ptr< dwgReader >( new dwgReader18(std::move(buffer), p) );

       case DRW::AC1021:
           return std::unique_ptr< dwgReader >( new dwgReader21(std::move(buffer), p) );

       case DRW::AC1024:
           return std::unique_ptr< dwgReader >( new dwgReader24(std::move(buffer), p) );

       case DRW::AC1027:
           return std::unique_ptr< dwgReader >( new dwgReader27(std::move(buffer), p) );

       case DRW::AC1032:
           return std::unique_ptr< dwgReader >( new dwgReader32(std::move(buffer), p) );
           break;
    }
    return nullptr;
}

/* Open the file and stores it in filestr, install the correct reader version.
 * If fail opening file, error are set as DRW::BAD_OPEN
 * If not are DWG or are unsupported version, error are set as DRW::BAD_VERSION
 * and closes filestr.
 * Return true on succeed or false on fail
*/
bool dwgRW::openFile(std::ifstream *filestr){
    bool isOk = false;
    DRW_DBG("dwgRW::read 1\n");
    filestr->open (std::filesystem::u8path(fileName), std::ios_base::in | std::ios::binary);
    if (!filestr->is_open() || !filestr->good() ){
        error = DRW::BAD_OPEN;
        recordOperationDiagnosticForError(error);
        return isOk;
    }

    auto buffer = std::make_unique<dwgBuffer>(filestr);
    isOk = openBuffer(std::move(buffer));
    if (!isOk)
        filestr->close();

    return isOk;
}

bool dwgRW::openBuffer(std::unique_ptr<dwgBuffer> buffer) {
    bool isOk = false;
    if (!buffer || buffer->size() < 6) {
        error = DRW::BAD_VERSION;
        recordOperationDiagnosticForError(error);
        return false;
    }

    version = sniffVersion(buffer.get());
    reader = createReaderForVersion(version, std::move(buffer), this);

    if (!reader) {
        error = DRW::BAD_VERSION;
        recordOperationDiagnosticForError(error);
    } else
        isOk = true;

    return isOk;
}

DRW::Version dwgRW::sniffVersion(dwgBuffer *buffer) {
    if (buffer == nullptr || buffer->size() < 6)
        return DRW::UNKNOWNV;

    char line[7];
    for (int i = 0; i < 6; ++i)
        line[i] = static_cast<char>(buffer->getRawChar8());
    line[6]='\0';
    DRW_DBG("dwgRW::read 2\n");
    DRW_DBG("dwgRW::read line version: ");
    DRW_DBG(line);
    DRW_DBG("\n");

    // check version line against known version strings
    DRW::Version sniffedVersion = DRW::UNKNOWNV;
    for ( auto it = DRW::dwgVersionStrings.begin(); it != DRW::dwgVersionStrings.end(); ++it )
    {
        if ( std::strncmp( line, it->first, sizeof(line) ) == 0 ) {
            sniffedVersion = it->second;
            break;
        }
    }

    buffer->resetPosition();
    return sniffedVersion;
}

/********* Reader Process *********/

bool dwgRW::processDwg() {
    DRW_DBG("dwgRW::processDwg() start processing dwg\n");
    bool ret = false;
    bool ret2 = false;
    bool classReadCompleted = false;
    DRW_Header hdr;
    bool coverageFinalized = false;
    bool classCoverageFinalized = false;
    const auto finalizeCoverage = [this, &coverageFinalized](bool completed) noexcept {
        if (coverageFinalized)
            return;
        coverageFinalized = true;
        reader->finalizeDwgFrameCoverageNoThrow(*iface, completed);
    };
    const auto finalizeClassCoverage =
        [this, &classCoverageFinalized, &classReadCompleted]() noexcept {
            if (classCoverageFinalized)
                return;
            classCoverageFinalized = true;
            reader->finalizeDwgClassCoverageNoThrow(
                *iface, classReadCompleted);
        };

    try {
    reader->clearDwgIsoReaderCandidateFrames();
    if (iface != nullptr) {
        auto* candidateRequest =
            dynamic_cast<DwgIsoReaderCandidateRequest*>(iface);
        if (candidateRequest != nullptr) {
            DwgIsoReaderCandidateRequest::FrameHandles handles{};
            if (candidateRequest->dwgIsoReaderCandidateFrameHandles(handles))
                (void)reader->requestDwgIsoReaderCandidateFrames(handles);
        }
    }
    reader->prepareDwgClassSource(dynamic_cast<DRW_DwgClassSourceHandler*>(iface));
    reader->prepareDwgStyleEedSource(
        dynamic_cast<DRW_DwgStyleEedSourceHandler*>(iface));
    reader->prepareVerifiedTableCandidateSink(
        dynamic_cast<DwgVerifiedTableCandidateSink*>(iface));
    reader->beginDwgClassCoverage();
    ret = reader->readDwgHeader(hdr);
    if (ret)
        ret = reader->readDwgTemplate(hdr);
    if (!ret) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Header, DRW::OperationCause::ReadFailure,
            "read-header", "the DWG header could not be read");
        error = DRW::BAD_READ_HEADER;
    }

    ret2 = reader->readDwgClasses();
    classReadCompleted = ret2;
    if (ret && !ret2) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Classes, DRW::OperationCause::ReadFailure,
            "read-classes", "the DWG classes section could not be read");
        error = DRW::BAD_READ_CLASSES;
        ret = ret2;
    }

    ret2 = reader->readDwgHandles();
    if (ret && !ret2) {
        if (reader->readObjectBudgetExceeded()) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Validation,
                DRW::OperationCause::ResourceLimit,
                "dwg-object-budget",
                "the aggregate DWG object-map budget was exhausted");
        } else {
            recordOperationDiagnostic(
                DRW::OperationPhase::Handles,
                DRW::OperationCause::ReadFailure,
                "read-handles", "the DWG handle map could not be read");
        }
        error = DRW::BAD_READ_HANDLES;
        ret = ret2;
    }

    // readDwgTables/Blocks/Entities/Objects all depend on a valid header,
    // classes map and object handle map from the phases above -- on a
    // corrupted file where one of those already failed (ret is false),
    // running them anyway walks whatever ended up in ObjectMap (empty,
    // partial, or built from garbage offsets) and pays full CRC/decompress
    // cost per bogus "entity"/"object" before each is individually reported
    // as a parse failure. `ret &&` short-circuits the call once ret is
    // false, turning that multi-second futile parse into a fast, clear
    // error return; the already-set error code (from whichever phase failed
    // first) is preserved, matching the existing "first failure wins"
    // pattern below.
    reader->setAc1024LayerCaptureEnabled(
        dynamic_cast<DRW_DwgAc1024LayerSourceHandler*>(iface) != nullptr);
    ret2 = ret && reader->readDwgTables(hdr);
    if (ret && !ret2) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Tables, DRW::OperationCause::ReadFailure,
            "read-tables", "the drawing tables could not be read");
        error = DRW::BAD_READ_TABLES;
        ret = ret2;
    }

    if (ret) {
    reader->resolveDwgHeaderCurrentReferences(hdr);
    // The DWG header parser stores drawing variables, but $DWGCODEPAGE is a
    // file-envelope identity rather than a bit-stream header variable. Add it
    // immediately before publication so every DRW_Interface consumer receives
    // the same canonical source name, including non-dwg2dxf adapters.
    if (reader->hasSourceCodePage()) {
        hdr.addStr("$DWGCODEPAGE", reader->getSourceCodePageName(), 3);
    }
    try {
    iface->addHeader(&hdr);
    if (auto* sink = dynamic_cast<DRW_DwgHeaderMaterialSourceHandler*>(iface)) {
        const auto source = reader->ac1027HeaderMaterialSource();
        if (source) sink->addDwgHeaderMaterialSource(DRW::AC1027, *source);
        if (const auto* layer = reader->ac1027DefaultLayerSource())
            sink->addDwgAc1027DefaultLayerSource(*layer);
    }
    if (auto* sink = dynamic_cast<DRW_DwgAc1024HeaderMaterialSourceHandler*>(iface)) {
        const auto source = reader->ac1024HeaderMaterialSource();
        if (source) sink->addDwgAc1024HeaderMaterialSource(*source);
    }
    if (auto* sink = dynamic_cast<DRW_DwgAc1024LayerSourceHandler*>(iface))
        for (const auto& layer : reader->ac1024LayerSources())
            sink->addDwgAc1024LayerSource(layer);
    } catch (...) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Callback,
            DRW::OperationCause::CallbackException,
            "callback-exception", "a consumer callback threw while publishing the DWG header");
        error = DRW::BAD_READ_HEADER;
        ret = false;
    }
    }

    if (ret) {
    try {
    for (auto it=reader->ltypemap.begin(); it!=reader->ltypemap.end(); ++it) {
        DRW_LType *lt = it->second;
        iface->addLType(const_cast<DRW_LType&>(*lt) );
    }
    for (auto it=reader->layermap.begin(); it!=reader->layermap.end(); ++it) {
        DRW_Layer *ly = it->second;
        iface->addLayer(const_cast<DRW_Layer&>(*ly));
    }

    if (auto* sink = dynamic_cast<DRW_DwgProxyGraphicsResourceOrderHandler*>(iface))
        sink->addDwgProxyGraphicsResourceOrder(
            reader->m_layerNameOrder, reader->m_ltypeNameOrder);

    for (auto it=reader->stylemap.begin(); it!=reader->stylemap.end(); ++it) {
        DRW_Textstyle *ly = it->second;
        reader->publishDwgStyleEedSource(*ly);
        iface->addTextStyle(const_cast<DRW_Textstyle&>(*ly));
    }

    for (auto it=reader->dimstylemap.begin(); it!=reader->dimstylemap.end(); ++it) {
        DRW_Dimstyle *ly = it->second;
        iface->addDimStyle(const_cast<DRW_Dimstyle&>(*ly));
    }

    for (auto it=reader->vportmap.begin(); it!=reader->vportmap.end(); ++it) {
        DRW_Vport *ly = it->second;
        iface->addVport(const_cast<DRW_Vport&>(*ly));
    }

    for (auto it=reader->appIdmap.begin(); it!=reader->appIdmap.end(); ++it) {
        DRW_AppId *ly = it->second;
        iface->addAppId(const_cast<DRW_AppId&>(*ly));
    }

    for (auto it=reader->viewmap.begin(); it!=reader->viewmap.end(); ++it) {
        DRW_View *vw = it->second;
        iface->addView(const_cast<DRW_View&>(*vw));
    }

    for (auto it=reader->ucsmap.begin(); it!=reader->ucsmap.end(); ++it) {
        DRW_UCS *u = it->second;
        iface->addUCS(const_cast<DRW_UCS&>(*u));
    }
    } catch (...) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Callback,
            DRW::OperationCause::CallbackException,
            "callback-exception", "a consumer callback threw while publishing DWG tables");
        error = DRW::BAD_READ_TABLES;
        ret = false;
    }
    if (ret && !reader->publishDeferredTableFramePublications(*iface)) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Emit, DRW::OperationCause::ReadFailure,
            "publish-tables", "deferred DWG table publication failed");
        error = DRW::BAD_READ_TABLES;
        ret = false;
    }
    }

    if (ret) {
        try {
            ret2 = reader->readDwgBlocks(*iface);
        } catch (...) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Callback,
                DRW::OperationCause::CallbackException,
                "callback-exception", "a consumer callback threw while publishing DWG blocks");
            error = DRW::BAD_READ_BLOCKS;
            ret = false;
        }
    }
    if (ret && !ret2) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Blocks, DRW::OperationCause::ReadFailure,
            "read-blocks", "the DWG blocks could not be read");
        error = DRW::BAD_READ_BLOCKS;
        ret = ret2;
    }

    if (ret) {
        try {
            ret2 = reader->readDwgEntities(*iface);
        } catch (...) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Callback,
                DRW::OperationCause::CallbackException,
                "callback-exception", "a consumer callback threw while publishing DWG entities");
            error = DRW::BAD_READ_ENTITIES;
            ret = false;
        }
    }
    if (ret && !ret2 && !reader->entitySweepFailureContained()) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Entities, DRW::OperationCause::ReadFailure,
            "read-entities", "the DWG entities could not be read");
        error = DRW::BAD_READ_ENTITIES;
        ret = ret2;
    }

    if (ret) {
        try {
            ret2 = reader->readDwgObjects(*iface);
        } catch (...) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Callback,
                DRW::OperationCause::CallbackException,
                "callback-exception", "a consumer callback threw while publishing DWG objects");
            error = DRW::BAD_READ_OBJECTS;
            ret = false;
        }
    }
    if (ret && !ret2) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Objects, DRW::OperationCause::ReadFailure,
            "read-objects", "the DWG objects could not be read");
        error = DRW::BAD_READ_OBJECTS;
        ret = ret2;
    }

    if (ret) {
        try {
        for (const DRW_RawDwgSection& section : reader->m_rawDwgSections)
            iface->addRawDwgSection(section);
        for (DRW_DataStorageSection& storage : reader->m_dataStorageSections)
            iface->addDataStorage(std::move(storage));
        } catch (...) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Callback,
                DRW::OperationCause::CallbackException,
                "callback-exception", "a consumer callback threw while publishing raw DWG sections");
            error = DRW::BAD_READ_OBJECTS;
            ret = false;
        }
    }

    finalizeClassCoverage();
    finalizeCoverage(ret);
    return ret;
    } catch (...) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Internal, DRW::OperationCause::ReadFailure,
            "read-section", "an exception escaped DWG section processing");
        if (error == DRW::BAD_NONE)
            error = DRW::BAD_READ_SECTION;
        finalizeClassCoverage();
        finalizeCoverage(false);
        return false;
    }
}
