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

#include "libdwgr_detail.h"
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
