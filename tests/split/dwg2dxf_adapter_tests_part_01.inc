#include <cstdlib>
#include "dx_iface.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "intern/dxflayout.h"
#include "intern/dwgbufferw.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgsortentsdiagnostic.h"
#include "intern/drw_textcodec.h"
#include "libdxfrw.h"
#include "libdwgr.h"
#include "../xrecord_test_helpers.h"
#include "../appid_test_helpers.h"
#include "../layer_test_helpers.h"
#include "../material_dwg_test_helpers.h"
#include "intern/dxfmaterial.h"
#include "dx_raster_output.h"
#include "dx_standard_output.h"
#include "dx_symbol_output.h"
#include "dx_ac1024_material_eed_wire.h"
#include "dx_ac1024_byblock_material_wire.h"
#include "dx_ac1024_aerial_tile_wire.h"
#include "dx_ac1024_aerial_fbxasset_wire.h"
#include "dx_ac1024_aerial_advmaterial_wire.h"
#include "../independent_dxf_scalar_walker.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalAc1021RasterVariablesGraph(
            const dx_data& source,  dx_data& projection,
            std::uint32_t handle) {
        if (source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1021
            || source.importGeneration == 0u
            || handle != 0x2D2u
            || !source.hasNamedObjectDictionary
            || !source.namedObjectDictionary.hasCompleteDwgEntries()
            || source.dwgRasterVariables.size() != 1u)
            return false;
        const auto rasterKey = dx_data::RasterVariablesKey{
            source.importGeneration, handle};
        const auto variables = source.dwgRasterVariables.find(rasterKey);
        const auto root = std::find_if(
            source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [handle](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_IMAGE_VARS"
                    && entry.m_handle == handle;
            });
        if (variables == source.dwgRasterVariables.end()
            || variables->second.parentHandle
                != source.namedObjectDictionary.handle
            || variables->second.reactorCount() != 1
            || variables->second.reactorHandles
                != std::vector<std::uint32_t>{
                    source.namedObjectDictionary.handle}
            || variables->second.extensionDictionaryFlag() != 1u
            || root == source.namedObjectDictionary.m_entries.end()
            || std::count_if(
                source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [handle](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_IMAGE_VARS"
                        && entry.m_handle == handle;
                }) != 1
            || std::count_if(
                source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [handle](const DRW_Dictionary::Entry& entry) {
                    return entry.m_handle == handle;
                }) != 1)
            return false;
        const auto raw = source.m_opaqueDwgSourceFrames.find(rasterKey);
        if (raw == source.m_opaqueDwgSourceFrames.end()
            || source.m_opaqueDwgSourceFrameIdentities.count(rasterKey) != 1u
            || raw->second.m_version != DRW::AC1021
            || raw->second.m_handle != handle
            || !raw->second.m_isCustomClass || raw->second.m_isEntity
            || raw->second.m_className != "AcDbRasterVariables"
            || raw->second.m_recordName != "RASTERVARIABLES")
            return false;

        projection.sourceFormat = source.sourceFormat;
        projection.sourceVersion = source.sourceVersion;
        projection.importGeneration = source.importGeneration;
        projection.dwgReadOutcome = source.dwgReadOutcome;
        projection.dwgReadOutcome.opaqueViewCallbacks = 1u;
        projection.dwgReadOutcome.opaqueSourceFramesCaptured = 1u;
        projection.dwgReadOutcome.opaqueFramesOutputQualified = 0u;
        projection.headerC = source.headerC;
        projection.dwgClassCoverage = source.dwgClassCoverage;
        projection.hasNamedObjectDictionary = true;
        projection.namedObjectDictionary = source.namedObjectDictionary;
        projection.namedObjectDictionary.m_entries.erase(
            std::remove_if(
                projection.namedObjectDictionary.m_entries.begin(),
                projection.namedObjectDictionary.m_entries.end(),
                [handle](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name != "ACAD_IMAGE_VARS"
                        || entry.m_handle != handle;
                }),
            projection.namedObjectDictionary.m_entries.end());
        if (projection.namedObjectDictionary.m_entries.size() != 1u)
            return false;
        if (source.namedObjectDictionary.xDictHandle != 0u
            && source.namedObjectDictionary.xDictHandle != DRW::NoHandle) {
            const DRW_Dictionary* nodExtension = nullptr;
            for (const DRW_Dictionary& candidate : source.dictionaries) {
                if (candidate.handle
                    != source.namedObjectDictionary.xDictHandle)
                    continue;
                if (nodExtension != nullptr)
                    return false;
                nodExtension = &candidate;
            }
            if (nodExtension == nullptr
                || nodExtension->parentHandle
                    != source.namedObjectDictionary.handle)
                return false;
            projection.dictionaries.push_back(*nodExtension);
        }
        projection.dwgRasterVariables.emplace(rasterKey, variables->second);
        projection.rasterVariablesRetainedRecords = 1u;
        projection.rasterVariablesRetainedBytes =
            source.rasterVariablesRetainedBytes;
        projection.rasterVariablesCaptureFailed =
            source.rasterVariablesCaptureFailed;

        // This test projection admits one selected callback. The retained
        // bytes and CLASS evidence are copied from the physical import, while
        // unrelated source graphs remain outside the selected output request.
        projection.m_opaqueDwgSourceFrames.emplace(rasterKey, raw->second);
        projection.m_opaqueDwgSourceFrameIdentities.insert(rasterKey);
        projection.m_opaqueDwgSourceFrameRetainedBytes =
            raw->second.m_rawBytes.size();
        projection.m_classEvidenceImports = source.m_classEvidenceImports;
        projection.m_classEvidenceFailure = source.m_classEvidenceFailure;
        projection.m_classEvidenceAttempt = source.m_classEvidenceAttempt;
        projection.m_classEvidenceGeneration = source.m_classEvidenceGeneration;
        projection.m_classEvidenceHighWater = source.m_classEvidenceHighWater;
        projection.m_classEvidenceOwner = source.m_classEvidenceOwner;
        projection.m_classEvidenceBytes = source.m_classEvidenceBytes;
        projection.m_classEvidenceByteLimit = source.m_classEvidenceByteLimit;
        projection.m_classEvidenceCountLimit = source.m_classEvidenceCountLimit;
        projection.m_classEvidenceFallback = source.m_classEvidenceFallback;
        projection.m_classSourceReports = source.m_classSourceReports;
        projection.m_classSourceFailure = source.m_classSourceFailure;
        projection.m_classSourceFailureGeneration =
            source.m_classSourceFailureGeneration;

        // The selected RASTERVARIABLES object has no layer dependencies.
        // Omitting unrelated layers also omits their separate extension
        // graphs from this deliberately bounded projection.
        projection.layers.clear();
        projection.lineTypes = source.lineTypes;
        projection.dimStyles = source.dimStyles;
        projection.textStyles = source.textStyles;
        projection.appIds = source.appIds;
        projection.basicTableCaptureFailed = source.basicTableCaptureFailed;
        projection.basicTableRetainedRecords = source.basicTableRetainedRecords;
        projection.basicTableRetainedItems = source.basicTableRetainedItems;
        projection.basicTableRetainedBytes = source.basicTableRetainedBytes;
        projection.dictionaryRetainedRecords = source.dictionaryRetainedRecords;
        projection.dictionaryRetainedEntries = source.dictionaryRetainedEntries;
        projection.dictionaryRetainedBytes = source.dictionaryRetainedBytes;
        projection.dictionaryCaptureFailed = source.dictionaryCaptureFailed;
        projection.m_dwgLtypeControlPublication =
            source.m_dwgLtypeControlPublication;
        projection.m_dwgLtypeControlGeneration =
            source.m_dwgLtypeControlGeneration;
        projection.m_dwgLtypeControlPublicationSeen =
            source.m_dwgLtypeControlPublicationSeen;
        projection.m_dwgLtypeControlCaptureFailed =
            source.m_dwgLtypeControlCaptureFailed;
        // The selected route has no selected standard-object dependency.
        // Those independent typed objects remain outside this projection.
        return projection.hasCompleteOpaqueDwgSourceCapture()
            && projection.hasUnchangedDwgClassEvidence();
    }

bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalAc1021TableStyleGraph(
            const dx_data& source,  dx_data& projection) {
        if (source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1021
            || source.importGeneration == 0u
            || source.tableStyles.size() != 1u
            || !source.hasNamedObjectDictionary
            || !source.namedObjectDictionary.hasCompleteDwgEntries())
            return false;
        const DRW_TableStyle& style = source.tableStyles.front();
        const DRW_Dictionary::Entry* rootEntry = nullptr;
        std::size_t rootMatches = 0u;
        for (const DRW_Dictionary::Entry& entry :
                source.namedObjectDictionary.m_entries) {
            if (entry.m_name != "ACAD_TABLESTYLE") continue;
            rootEntry = &entry;
            ++rootMatches;
        }
        const DRW_Dictionary* owner = nullptr;
        std::size_t ownerMatches = 0u;
        for (const DRW_Dictionary& dictionary : source.dictionaries) {
            if (dictionary.handle != style.parentHandle)
                continue;
            owner = &dictionary;
            ++ownerMatches;
        }
        if (ownerMatches != 1u || owner == nullptr || rootMatches != 1u
            || rootEntry == nullptr || rootEntry->m_handle != owner->handle
            || owner->parentHandle != source.namedObjectDictionary.handle
            || !owner->hasCompleteDwgEntries()
            || owner->m_entries.size() != 1u
            || owner->m_entries.front().m_name != "Standard"
            || owner->m_entries.front().m_handle != style.handle)
            return false;
        const dx_data::StandardDwgFrameKey styleKey{
            source.importGeneration, style.handle};
        const auto styleFrame = source.m_opaqueDwgSourceFrames.find(styleKey);
        if (styleFrame == source.m_opaqueDwgSourceFrames.end()
            || source.m_opaqueDwgSourceFrameIdentities.count(styleKey) != 1u)
            return false;

        projection.sourceFormat = source.sourceFormat;
        projection.sourceVersion = source.sourceVersion;
        projection.importGeneration = source.importGeneration;
        projection.dwgReadOutcome = source.dwgReadOutcome;
        projection.headerC = source.headerC;
        projection.hasNamedObjectDictionary = true;
        projection.namedObjectDictionary = source.namedObjectDictionary;
        projection.namedObjectDictionary.m_entries.erase(
            std::remove_if(
                projection.namedObjectDictionary.m_entries.begin(),
                projection.namedObjectDictionary.m_entries.end(),
                [owner](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name != "ACAD_TABLESTYLE"
                        || entry.m_handle != owner->handle;
                }),
            projection.namedObjectDictionary.m_entries.end());
        if (projection.namedObjectDictionary.m_entries.size() != 1u)
            return false;
        projection.dictionaries.push_back(*owner);
        projection.tableStyles.push_back(style);
        projection.layers = source.layers;
        projection.lineTypes = source.lineTypes;
        projection.dimStyles = source.dimStyles;
        projection.textStyles = source.textStyles;
        projection.appIds = source.appIds;
        if (projection.namedObjectDictionary.xDictHandle != 0u) {
            const std::uint32_t handle =
                projection.namedObjectDictionary.xDictHandle;
            const DRW_Dictionary* extension = nullptr;
            std::size_t extensionMatches = 0u;
            for (const DRW_Dictionary& dictionary : source.dictionaries) {
                if (dictionary.handle != handle)
                    continue;
                extension = &dictionary;
                ++extensionMatches;
            }
            if (handle == DRW::NoHandle || extensionMatches != 1u
                || extension == nullptr
                || extension->parentHandle
                    != projection.namedObjectDictionary.handle
                || !extension->hasCompleteDwgEntries()
                || !extension->m_entries.empty())
                return false;
            const dx_data::StandardDwgFrameKey extensionKey{
                source.importGeneration, handle};
            const auto extensionFrame =
                source.m_standardDwgObjectFrames.find(extensionKey);
            if (extensionFrame == source.m_standardDwgObjectFrames.end()
                || !DxIfaceStandardDwgCaptureTestAccess::
                    standardSourceEligible(source, handle))
                return false;
            projection.dictionaries.push_back(*extension);
            projection.m_standardDwgObjectFrames.emplace(*extensionFrame);
            const auto extensionOrdinal =
                source.m_standardDwgObjectOrdinals.find(extensionKey);
            if (extensionOrdinal != source.m_standardDwgObjectOrdinals.end())
                projection.m_standardDwgObjectOrdinals.emplace(
                    *extensionOrdinal);
            projection.m_standardDwgObjectRetainedBytes +=
                extensionFrame->second.raw.m_rawBytes.size();
        }
        std::set<std::uint32_t> selectedLayerExtensionHandles;
        for (const DRW_Layer& layer : projection.layers) {
            if (layer.xDictHandle == 0u)
                continue;
            if (layer.xDictHandle == DRW::NoHandle
                || !selectedLayerExtensionHandles.insert(
                    layer.xDictHandle).second)
                return false;
            const DRW_Dictionary* extension = nullptr;
            std::size_t extensionMatches = 0u;
            for (const DRW_Dictionary& dictionary : source.dictionaries) {
                if (dictionary.handle != layer.xDictHandle)
                    continue;
                extension = &dictionary;
                ++extensionMatches;
            }
            if (extensionMatches != 1u || extension == nullptr
                || extension->parentHandle != layer.handle
                || !extension->hasCompleteDwgEntries()
                || !extension->m_entries.empty()
                || std::any_of(
                    projection.dictionaries.begin(),
                    projection.dictionaries.end(),
                    [extension](const DRW_Dictionary& dictionary) {
                        return dictionary.handle == extension->handle;
                    }))
                return false;
            const dx_data::StandardDwgFrameKey extensionKey{
                source.importGeneration, extension->handle};
            const auto extensionFrame =
                source.m_standardDwgObjectFrames.find(extensionKey);
            if (extensionFrame == source.m_standardDwgObjectFrames.end()
                || !DxIfaceStandardDwgCaptureTestAccess::
                    standardSourceEligible(source, extension->handle))
                return false;
            projection.dictionaries.push_back(*extension);
            projection.m_standardDwgObjectFrames.emplace(*extensionFrame);
            const auto extensionOrdinal =
                source.m_standardDwgObjectOrdinals.find(extensionKey);
            if (extensionOrdinal != source.m_standardDwgObjectOrdinals.end())
                projection.m_standardDwgObjectOrdinals.emplace(
                    *extensionOrdinal);
            projection.m_standardDwgObjectRetainedBytes +=
                extensionFrame->second.raw.m_rawBytes.size();
        }
        projection.basicTableCaptureFailed = source.basicTableCaptureFailed;
        projection.basicTableRetainedRecords =
            source.basicTableRetainedRecords;
        projection.basicTableRetainedItems = source.basicTableRetainedItems;
        projection.basicTableRetainedBytes = source.basicTableRetainedBytes;
        projection.dictionaryRetainedRecords =
            source.dictionaryRetainedRecords;
        projection.dictionaryRetainedEntries =
            source.dictionaryRetainedEntries;
        projection.dictionaryRetainedBytes = source.dictionaryRetainedBytes;
        projection.dictionaryCaptureFailed = source.dictionaryCaptureFailed;
        projection.m_dwgLtypeControlPublication =
            source.m_dwgLtypeControlPublication;
        projection.m_dwgLtypeControlGeneration =
            source.m_dwgLtypeControlGeneration;
        projection.m_dwgLtypeControlPublicationSeen =
            source.m_dwgLtypeControlPublicationSeen;
        projection.m_dwgLtypeControlCaptureFailed =
            source.m_dwgLtypeControlCaptureFailed;
        projection.m_opaqueDwgSourceFrames.emplace(*styleFrame);
        projection.m_opaqueDwgSourceFrameIdentities.insert(styleKey);
        projection.m_opaqueDwgSourceFrameRetainedBytes =
            styleFrame->second.m_rawBytes.size();
        const dx_data::StandardDwgFrameKey ownerKey{
            source.importGeneration, owner->handle};
        const auto ownerFrame = source.m_standardDwgObjectFrames.find(ownerKey);
        if (ownerFrame == source.m_standardDwgObjectFrames.end())
            return false;
        projection.m_standardDwgObjectFrames.emplace(*ownerFrame);
        const auto ownerOrdinal = source.m_standardDwgObjectOrdinals.find(
            ownerKey);
        if (ownerOrdinal != source.m_standardDwgObjectOrdinals.end())
            projection.m_standardDwgObjectOrdinals.emplace(*ownerOrdinal);
        projection.m_standardDwgObjectRetainedBytes =
            ownerFrame->second.raw.m_rawBytes.size();
        projection.m_standardDwgObjectMembershipEntries =
            source.m_standardDwgObjectMembershipEntries;
        projection.m_standardDwgObjectCaptureFailed =
            source.m_standardDwgObjectCaptureFailed;
        projection.m_standardDwgObjectPayloadFailed =
            source.m_standardDwgObjectPayloadFailed;
        projection.m_standardDwgNamesClosedThrough =
            source.m_standardDwgNamesClosedThrough;
        projection.m_standardDwgAppIdSources =
            source.m_standardDwgAppIdSources;
        projection.m_standardDwgLayerSources =
            source.m_standardDwgLayerSources;
        return true;
    }

bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalAc1021RecomposeDataGraph(
            const dx_data& source,  dx_data& projection) {
        if (!selectPhysicalAc1021TableStyleGraph(source, projection)
            || source.tableStyles.size() != 1u
            || source.tableStyles.front().handle != 127u
            || source.xRecords.size() < 1u)
            return false;
        dx_data cellStyleProjection;
        if (!selectPhysicalAc1021CellStyleMapGraph(
                source, cellStyleProjection)
            || cellStyleProjection.cellStyleMaps.size() != 1u)
            return false;
        for (const DRW_Dictionary& dictionary :
                cellStyleProjection.dictionaries) {
            const auto existing = std::find_if(
                projection.dictionaries.begin(),
                projection.dictionaries.end(),
                [&dictionary](const DRW_Dictionary& candidate) {
                    return candidate.handle == dictionary.handle;
                });
            if (existing == projection.dictionaries.end())
                projection.dictionaries.push_back(dictionary);
            else if (existing->parentHandle != dictionary.parentHandle
                || existing->m_entries.size() != dictionary.m_entries.size())
                return false;
        }
        for (const auto& item : cellStyleProjection.m_opaqueDwgSourceFrames) {
            const auto inserted =
                projection.m_opaqueDwgSourceFrames.emplace(item);
            if (inserted.second)
                projection.m_opaqueDwgSourceFrameRetainedBytes +=
                    item.second.m_rawBytes.size();
        }
        projection.m_opaqueDwgSourceFrameIdentities.insert(
            cellStyleProjection.m_opaqueDwgSourceFrameIdentities.begin(),
            cellStyleProjection.m_opaqueDwgSourceFrameIdentities.end());
        for (const auto& item :
                cellStyleProjection.m_standardDwgObjectFrames) {
            const auto inserted =
                projection.m_standardDwgObjectFrames.emplace(item);
            if (!inserted.second)
                continue;
            const auto ordinal =
                cellStyleProjection.m_standardDwgObjectOrdinals.find(
                    item.first);
            if (ordinal != cellStyleProjection
                    .m_standardDwgObjectOrdinals.end())
                projection.m_standardDwgObjectOrdinals.emplace(*ordinal);
            projection.m_standardDwgObjectRetainedBytes +=
                item.second.raw.m_rawBytes.size();
        }
        projection.cellStyleMaps = cellStyleProjection.cellStyleMaps;
        projection.cellStyleMapsCaptureFailed =
            cellStyleProjection.cellStyleMapsCaptureFailed;
        projection.cellStyleMapsRetainedRecords =
            cellStyleProjection.cellStyleMapsRetainedRecords;
        projection.cellStyleMapsRetainedItems =
            cellStyleProjection.cellStyleMapsRetainedItems;
        projection.cellStyleMapsRetainedBytes =
            cellStyleProjection.cellStyleMapsRetainedBytes;
        constexpr std::uint32_t recordHandle = 246776u;
        constexpr std::uint32_t tableStyleHandle = 127u;
        const std::string rootName = "ACDB_RECOMPOSE_DATA";
        const DRW_Dictionary::Entry* rootEntry = nullptr;
        std::size_t rootMatches = 0u;
        for (const DRW_Dictionary::Entry& entry :
                source.namedObjectDictionary.m_entries) {
            if (entry.m_name != rootName) continue;
            rootEntry = &entry;
            ++rootMatches;
        }
        const DRW_XRecord* record = nullptr;
        std::size_t recordMatches = 0u;
        for (const DRW_XRecord& candidate : source.xRecords) {
            if (candidate.handle != recordHandle) continue;
            record = &candidate;
            ++recordMatches;
        }
        const dx_data::StandardDwgFrameKey recordKey{
            source.importGeneration, recordHandle};
        const auto recordFrame = source.m_standardDwgObjectFrames.find(recordKey);
        const auto recordOrdinal = source.m_standardDwgObjectOrdinals.find(recordKey);
        if (rootMatches != 1u || rootEntry == nullptr
            || rootEntry->m_handle != recordHandle || recordMatches != 1u
            || record == nullptr
            || record->parentHandle != source.namedObjectDictionary.handle
            || record->reactorHandles
                != std::vector<std::uint32_t>{source.namedObjectDictionary.handle}
            || record->m_values.size() != 1u
            || record->m_dataEntries.size() != 2u
            || record->m_handleValues
                != std::vector<std::pair<int, std::uint32_t>>{{330, tableStyleHandle}}
            || recordFrame == source.m_standardDwgObjectFrames.end()
            || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                source, recordHandle))
            return false;
        const auto sourceRootPosition = std::find_if(
            source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [&rootName](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == rootName;
            });
        const auto selectedStyleRoot = std::find_if(
            projection.namedObjectDictionary.m_entries.begin(),
            projection.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_TABLESTYLE";
            });
        if (sourceRootPosition == source.namedObjectDictionary.m_entries.end()
            || selectedStyleRoot == projection.namedObjectDictionary.m_entries.end())
            return false;
        if (sourceRootPosition
                < std::find_if(
                    source.namedObjectDictionary.m_entries.begin(),
                    source.namedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "ACAD_TABLESTYLE";
                    }))
            projection.namedObjectDictionary.m_entries.insert(
                projection.namedObjectDictionary.m_entries.begin(), *rootEntry);
        else
            projection.namedObjectDictionary.m_entries.push_back(*rootEntry);
        projection.xRecords.push_back(*record);
        projection.m_standardDwgObjectFrames.emplace(*recordFrame);
        if (recordOrdinal != source.m_standardDwgObjectOrdinals.end())
            projection.m_standardDwgObjectOrdinals.emplace(*recordOrdinal);
        projection.m_standardDwgObjectRetainedBytes +=
            recordFrame->second.raw.m_rawBytes.size();
        return projection.namedObjectDictionary.hasCompleteDwgEntries()
            && projection.namedObjectDictionary.hasCompleteDxfEntries();
    }

bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalAc1021CellStyleMapGraph(
            const dx_data& source,  dx_data& projection) {
        if (source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1021
            || source.importGeneration == 0u
            || source.tableStyles.size() != 1u
            || source.cellStyleMaps.size() != 1u
            || !source.hasNamedObjectDictionary
            || !source.namedObjectDictionary.hasCompleteDwgEntries())
            return false;
        const DRW_TableStyle& style = source.tableStyles.front();
        const DRW_CellStyleMap& cellMap = source.cellStyleMaps.front();
        const auto dictionaryByHandle = [&source](std::uint32_t handle)
                -> const DRW_Dictionary* {
            const DRW_Dictionary* result = nullptr;
            for (const DRW_Dictionary& dictionary : source.dictionaries) {
                if (dictionary.handle != handle)
                    continue;
                if (result != nullptr)
                    return nullptr;
                result = &dictionary;
            }
            return result;
        };
        const DRW_Dictionary* owner = dictionaryByHandle(style.parentHandle);
        const DRW_Dictionary* extension = dictionaryByHandle(style.xDictHandle);
        const auto countEntry = [](const DRW_Dictionary& dictionary,
                                  const std::string& name,
                                  std::uint32_t handle) {
            return std::count_if(dictionary.m_entries.begin(),
                dictionary.m_entries.end(),
                [&name, handle](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == name && entry.m_handle == handle;
                });
        };
        if (style.handle == 0u || cellMap.handle == 0u
            || style.handle == cellMap.handle
            || owner == nullptr || extension == nullptr
            || style.parentHandle != owner->handle
            || style.xDictHandle != extension->handle
            || owner->parentHandle != source.namedObjectDictionary.handle
            || !owner->hasCompleteDwgEntries() || owner->m_entries.size() != 1u
            || countEntry(*owner, style.m_name, style.handle) != 1
            || extension->parentHandle != style.handle
            || !extension->hasCompleteDwgEntries()
            || extension->m_entries.size() != 1u
            || countEntry(*extension,
                "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP",
                cellMap.handle) != 1
            || cellMap.parentHandle != extension->handle
            || cellMap.reactorCount() != 1
            || cellMap.reactorHandles.size() != 1u
            || cellMap.reactorHandles.front() != extension->handle
            || countEntry(source.namedObjectDictionary, "ACAD_TABLESTYLE",
                          owner->handle) != 1)
            return false;
        const dx_data::StandardDwgFrameKey styleKey{
            source.importGeneration, style.handle};
        const dx_data::StandardDwgFrameKey mapKey{
            source.importGeneration, cellMap.handle};
        const auto styleFrame = source.m_opaqueDwgSourceFrames.find(styleKey);
        const auto mapFrame = source.m_opaqueDwgSourceFrames.find(mapKey);
        if (styleFrame == source.m_opaqueDwgSourceFrames.end()
            || mapFrame == source.m_opaqueDwgSourceFrames.end()
            || source.m_opaqueDwgSourceFrameIdentities.count(styleKey) != 1u
            || source.m_opaqueDwgSourceFrameIdentities.count(mapKey) != 1u)
            return false;

        projection.sourceFormat = source.sourceFormat;
        projection.sourceVersion = source.sourceVersion;
        projection.importGeneration = source.importGeneration;
        projection.dwgReadOutcome = source.dwgReadOutcome;
        projection.hasNamedObjectDictionary = true;
        projection.namedObjectDictionary = source.namedObjectDictionary;
        projection.namedObjectDictionary.m_entries.erase(
            std::remove_if(
                projection.namedObjectDictionary.m_entries.begin(),
                projection.namedObjectDictionary.m_entries.end(),
                [owner](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name != "ACAD_TABLESTYLE"
                        || entry.m_handle != owner->handle;
                }),
            projection.namedObjectDictionary.m_entries.end());
        if (projection.namedObjectDictionary.m_entries.size() != 1u)
            return false;
        projection.dictionaries.push_back(*owner);
        projection.dictionaries.push_back(*extension);
        projection.tableStyles.push_back(style);
        projection.cellStyleMaps.push_back(cellMap);
        projection.appIds = source.appIds;
        for (const DRW_Textstyle& textStyle : source.textStyles)
            if (!textStyle.name.empty())
                projection.textStyles.push_back(textStyle);
        std::set<std::uint32_t> requiredLineTypes;
        for (const DRW_TableStyleCellStyle& cell : cellMap.m_cellStyles)
            for (const DRW_TableStyleBorder& border : cell.m_borders)
                if (border.m_lineTypeHandle != 0u)
                    requiredLineTypes.insert(border.m_lineTypeHandle);
        for (const DRW_TableStyleRowStyle& row : style.m_rowStyles)
            for (const DRW_TableStyleBorder& border : row.m_borders)
                if (border.m_lineTypeHandle != 0u)
                    requiredLineTypes.insert(border.m_lineTypeHandle);
        for (const DRW_LType& lineType : source.lineTypes)
            if (requiredLineTypes.erase(lineType.handle) != 0u)
                projection.lineTypes.push_back(lineType);
        if (!requiredLineTypes.empty())
            return false;
        projection.basicTableCaptureFailed = source.basicTableCaptureFailed;
        projection.basicTableRetainedRecords = source.basicTableRetainedRecords;
        projection.basicTableRetainedItems = source.basicTableRetainedItems;
        projection.basicTableRetainedBytes = source.basicTableRetainedBytes;
        projection.dictionaryCaptureFailed = source.dictionaryCaptureFailed;
        projection.dictionaryRetainedRecords = 2u;
        projection.dictionaryRetainedEntries =
            owner->m_entries.size() + extension->m_entries.size();
        projection.dictionaryRetainedBytes =
            source.dictionaryRetainedBytes;
        projection.cellStyleMapsCaptureFailed =
            source.cellStyleMapsCaptureFailed;
        projection.cellStyleMapsRetainedRecords =
            source.cellStyleMapsRetainedRecords;
        projection.cellStyleMapsRetainedItems =
            source.cellStyleMapsRetainedItems;
        projection.cellStyleMapsRetainedBytes =
            source.cellStyleMapsRetainedBytes;
        projection.m_opaqueDwgSourceFrames.emplace(*styleFrame);
        projection.m_opaqueDwgSourceFrames.emplace(*mapFrame);
        projection.m_opaqueDwgSourceFrameIdentities.insert(styleKey);
        projection.m_opaqueDwgSourceFrameIdentities.insert(mapKey);
        projection.m_opaqueDwgSourceFrameRetainedBytes =
            styleFrame->second.m_rawBytes.size()
            + mapFrame->second.m_rawBytes.size();
        const dx_data::StandardDwgFrameKey ownerKey{
            source.importGeneration, owner->handle};
        const dx_data::StandardDwgFrameKey extensionKey{
            source.importGeneration, extension->handle};
        for (const dx_data::StandardDwgFrameKey& key :
                 {ownerKey, extensionKey}) {
            const auto frame = source.m_standardDwgObjectFrames.find(key);
            if (frame == source.m_standardDwgObjectFrames.end())
                return false;
            projection.m_standardDwgObjectFrames.emplace(*frame);
            const auto ordinal = source.m_standardDwgObjectOrdinals.find(key);
            if (ordinal != source.m_standardDwgObjectOrdinals.end())
                projection.m_standardDwgObjectOrdinals.emplace(*ordinal);
            projection.m_standardDwgObjectRetainedBytes +=
                frame->second.raw.m_rawBytes.size();
        }
        projection.m_standardDwgObjectMembershipEntries =
            source.m_standardDwgObjectMembershipEntries;
        projection.m_standardDwgObjectCaptureFailed =
            source.m_standardDwgObjectCaptureFailed;
        projection.m_standardDwgObjectPayloadFailed =
            source.m_standardDwgObjectPayloadFailed;
        projection.m_standardDwgNamesClosedThrough =
            source.m_standardDwgNamesClosedThrough;
        projection.m_standardDwgAppIdSources =
            source.m_standardDwgAppIdSources;
        projection.m_standardDwgLayerSources =
            source.m_standardDwgLayerSources;
        return true;
    }

bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalAc1021AcDsDecomposeDataGraph(
            const dx_data& source,  dx_data& projection) {
        constexpr std::uint32_t rootHandle = 246782u;
        constexpr std::uint32_t schemasHandle = 246783u;
        constexpr std::uint32_t recordsHandle = 246784u;
        const std::array<std::uint32_t, 5> recordHandles{
            246777u, 246778u, 246779u, 246780u, 246781u};
        if (source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1021
            || source.importGeneration == 0u
            || !selectPhysicalAc1021TableStyleGraph(source, projection)
            || !source.hasNamedObjectDictionary
            || !source.namedObjectDictionary.hasCompleteDwgEntries())
            return false;
        const auto dictionaryByHandle = [&source](std::uint32_t handle)
                -> const DRW_Dictionary* {
            const DRW_Dictionary* result = nullptr;
            for (const DRW_Dictionary& candidate : source.dictionaries) {
                if (candidate.handle != handle) continue;
                if (result != nullptr) return nullptr;
                result = &candidate;
            }
            return result;
        };
        const DRW_Dictionary* root = dictionaryByHandle(rootHandle);
        const DRW_Dictionary* schemas = dictionaryByHandle(schemasHandle);
        const DRW_Dictionary* records = dictionaryByHandle(recordsHandle);
        const auto nodRootCount = std::count_if(
            source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "AcDsDecomposeData"
                    && entry.m_handle == rootHandle;
            });
        if (nodRootCount != 1u || root == nullptr || schemas == nullptr
            || records == nullptr
            || root->parentHandle != source.namedObjectDictionary.handle
            || root->reactorHandles
                != std::vector<std::uint32_t>{
                    source.namedObjectDictionary.handle}
            || !root->hasCompleteDwgEntries()
            || root->m_entries.size() != 2u
            || root->m_entries[0].m_name != "AcDsRecords"
            || root->m_entries[0].m_handle != recordsHandle
            || root->m_entries[1].m_name != "AcDsSchemas"
            || root->m_entries[1].m_handle != schemasHandle
            || schemas->parentHandle != rootHandle
            || schemas->reactorHandles
                != std::vector<std::uint32_t>{rootHandle}
            || !schemas->hasCompleteDwgEntries()
            || schemas->m_entries.size() != recordHandles.size()
            || records->parentHandle != rootHandle
            || records->reactorHandles
                != std::vector<std::uint32_t>{rootHandle}
            || !records->hasCompleteDwgEntries()
            || !records->m_entries.empty())
            return false;

        std::vector<const DRW_XRecord*> selectedRecords;
        selectedRecords.reserve(recordHandles.size());
        std::set<std::string> schemaNames;
        for (std::size_t index = 0; index < recordHandles.size(); ++index) {
            const std::uint32_t handle = recordHandles[index];
            const DRW_Dictionary::Entry& edge = schemas->m_entries[index];
            const DRW_XRecord* selected = nullptr;
            std::size_t matches = 0u;
            for (const DRW_XRecord& candidate : source.xRecords) {
                if (candidate.handle != handle) continue;
                selected = &candidate;
                ++matches;
            }
            if (matches != 1u || selected == nullptr
                || edge.m_handle != handle || edge.m_name.empty()
                || !schemaNames.insert(edge.m_name).second
                || selected->parentHandle != schemasHandle
                || selected->reactorHandles
                    != std::vector<std::uint32_t>{schemasHandle}
                || !selected->hasDwgCommonLinkTail()
                || selected->xDictHandle != 0u
                || !selected->appData.empty() || !selected->extData.empty()
                || selected->m_rawDataValid || !selected->m_rawData.empty()
                || !DxIfaceStandardDwgCaptureTestAccess::
                    standardSourceEligible(source, handle))
                return false;
            std::vector<std::pair<int, std::uint32_t>> orderedHandleValues;
            for (const DRW_Variant& value : selected->m_dataEntries) {
                if (value.code() != 341) continue;
                if (value.type() != DRW_Variant::INTEGER64
                    || value.i64_val() <= 0
                    || value.i64_val()
                        > std::numeric_limits<std::uint32_t>::max())
                    return false;
                orderedHandleValues.emplace_back(value.code(),
                    static_cast<std::uint32_t>(value.i64_val()));
            }
            if (orderedHandleValues != selected->m_handleValues
                || (index == 0u
                    && selected->m_handleValues
                        != std::vector<std::pair<int, std::uint32_t>>{
                            {341, recordHandles[1]},
                            {341, recordHandles[2]},
                            {341, recordHandles[3]},
                            {341, recordHandles[4]}})
                || (index != 0u && !selected->m_handleValues.empty()))
                return false;
            selectedRecords.push_back(selected);
        }

        const std::string rootName = "AcDsDecomposeData";
        const DRW_Dictionary::Entry* nodRoot = nullptr;
        for (const DRW_Dictionary::Entry& entry :
                source.namedObjectDictionary.m_entries)
            if (entry.m_name == rootName && entry.m_handle == rootHandle)
                nodRoot = &entry;
        if (nodRoot == nullptr)
            return false;
        projection.namedObjectDictionary.m_entries.erase(
            std::remove_if(
                projection.namedObjectDictionary.m_entries.begin(),
                projection.namedObjectDictionary.m_entries.end(),
                [&rootName](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name != rootName;
                }),
            projection.namedObjectDictionary.m_entries.end());
        if (projection.namedObjectDictionary.m_entries.size() != 0u)
            return false;
        projection.namedObjectDictionary.m_entries.push_back(*nodRoot);

        std::set<std::uint32_t> selectedDictionaryHandles;
        projection.dictionaries.clear();
        const auto appendDictionary = [&](std::uint32_t handle,
                                          std::uint32_t expectedOwner) {
            const DRW_Dictionary* candidate = dictionaryByHandle(handle);
            if (candidate == nullptr || candidate->parentHandle != expectedOwner
                || !candidate->hasCompleteDwgEntries()
                || !selectedDictionaryHandles.insert(handle).second)
                return false;
            projection.dictionaries.push_back(*candidate);
            return true;
        };
        if (!appendDictionary(rootHandle,
                source.namedObjectDictionary.handle)
            || !appendDictionary(schemasHandle, rootHandle)
            || !appendDictionary(recordsHandle, rootHandle))
            return false;
        if (projection.namedObjectDictionary.xDictHandle != 0u
            && !appendDictionary(
                projection.namedObjectDictionary.xDictHandle,
                source.namedObjectDictionary.handle))
            return false;
        for (const DRW_Layer& layer : projection.layers)
            if (layer.xDictHandle != 0u
                && !appendDictionary(layer.xDictHandle, layer.handle))
                return false;

        projection.tableStyles.clear();
        projection.cellStyleMaps.clear();
        projection.xRecords.clear();
        for (const DRW_XRecord* record : selectedRecords) {
            if (record == nullptr)
                return false;
            projection.xRecords.push_back(*record);
        }
        projection.m_opaqueDwgSourceFrames.clear();
        projection.m_opaqueDwgSourceFrameIdentities.clear();
        projection.m_opaqueDwgSourceFrameRetainedBytes = 0u;
        projection.m_standardDwgObjectFrames.clear();
        projection.m_standardDwgObjectOrdinals.clear();
        projection.m_standardDwgObjectRetainedBytes = 0u;
        const auto includeStandardFrame = [&](std::uint32_t handle) {
            const dx_data::StandardDwgFrameKey key{
                source.importGeneration, handle};
            const auto frame = source.m_standardDwgObjectFrames.find(key);
            if (frame == source.m_standardDwgObjectFrames.end()
                || !DxIfaceStandardDwgCaptureTestAccess::
                    standardSourceEligible(source, handle)
                || !projection.m_standardDwgObjectFrames.emplace(*frame).second)
                return false;
            const auto ordinal = source.m_standardDwgObjectOrdinals.find(key);
            if (ordinal != source.m_standardDwgObjectOrdinals.end())
                projection.m_standardDwgObjectOrdinals.emplace(*ordinal);
            projection.m_standardDwgObjectRetainedBytes +=
                frame->second.raw.m_rawBytes.size();
            return true;
        };
        for (const std::uint32_t handle : selectedDictionaryHandles)
            if (!includeStandardFrame(handle)) return false;
        for (const DRW_XRecord* record : selectedRecords)
            if (record == nullptr || !includeStandardFrame(record->handle))
                return false;
        projection.m_standardDwgObjectMembershipEntries =
            source.m_standardDwgObjectMembershipEntries;
        projection.m_standardDwgObjectCaptureFailed =
            source.m_standardDwgObjectCaptureFailed;
        projection.m_standardDwgObjectPayloadFailed =
            source.m_standardDwgObjectPayloadFailed;
        projection.m_standardDwgNamesClosedThrough =
            source.m_standardDwgNamesClosedThrough;
        projection.m_standardDwgAppIdSources =
            source.m_standardDwgAppIdSources;
        projection.m_standardDwgLayerSources =
            source.m_standardDwgLayerSources;
        return projection.namedObjectDictionary.hasCompleteDwgEntries()
            && projection.namedObjectDictionary.hasCompleteDxfEntries()
            && projection.hasCompleteDwgLineTypeControlMembership();
    }

bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalAc1021SiberiaDictionaryGraph(
            const dx_data& source,  dx_data& projection) {
        constexpr std::uint32_t rootHandle = 233291u;
        constexpr std::uint32_t childHandle = 233292u;
        const std::string rootName = "Siberia";
        if (source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1021
            || source.importGeneration == 0u
            || !selectPhysicalAc1021TableStyleGraph(source, projection)
            || !source.hasNamedObjectDictionary
            || !source.namedObjectDictionary.hasCompleteDwgEntries())
            return false;
        const auto dictionaryByHandle = [&source](std::uint32_t handle)
                -> const DRW_Dictionary* {
            const DRW_Dictionary* result = nullptr;
            for (const DRW_Dictionary& candidate : source.dictionaries) {
                if (candidate.handle != handle) continue;
                if (result != nullptr) return nullptr;
                result = &candidate;
            }
            return result;
        };
        const DRW_Dictionary* root = dictionaryByHandle(rootHandle);
        const DRW_Dictionary* child = dictionaryByHandle(childHandle);
        std::size_t rootEdges = 0u;
        const DRW_Dictionary::Entry* selectedRoot = nullptr;
        for (const DRW_Dictionary::Entry& entry :
                source.namedObjectDictionary.m_entries) {
            if (entry.m_name != rootName) continue;
            ++rootEdges;
            selectedRoot = &entry;
        }
        const auto* rootFrame = standardSourceFrame(
            source, source.importGeneration, rootHandle);
        const auto* childFrame = standardSourceFrame(
            source, source.importGeneration, childHandle);
        if (rootEdges != 1u || selectedRoot == nullptr
            || selectedRoot->m_handle != rootHandle
            || root == nullptr || child == nullptr
            || root->parentHandle != source.namedObjectDictionary.handle
            || root->reactorHandles
                != std::vector<std::uint32_t>{
                    source.namedObjectDictionary.handle}
            || root->m_entries.size() != 1u
            || root->m_entries.front().m_name != "Styles"
            || root->m_entries.front().m_handle != childHandle
            || child->parentHandle != rootHandle
            || child->reactorHandles != std::vector<std::uint32_t>{rootHandle}
            || !child->m_entries.empty()
            || root->xDictHandle != 0u || child->xDictHandle != 0u
            || !root->appData.empty() || !child->appData.empty()
            || !root->extData.empty() || !child->extData.empty()
            || root->hasDataStorageBinaryData()
            || child->hasDataStorageBinaryData()
            || rootFrame == nullptr || childFrame == nullptr
            || rootFrame->m_objectType != 42u
            || childFrame->m_objectType != 42u
            || !standardSourceEligible(source, rootHandle)
            || !standardSourceEligible(source, childHandle))
            return false;

        projection.namedObjectDictionary.m_entries.clear();
        projection.namedObjectDictionary.m_entries.push_back(*selectedRoot);
        projection.dictionaries.clear();
        projection.dictionaries.push_back(*root);
        projection.dictionaries.push_back(*child);
        const auto appendDictionary = [&](std::uint32_t handle,
                                          std::uint32_t owner) {
            if (handle == 0u) return true;
            const DRW_Dictionary* candidate = dictionaryByHandle(handle);
            if (candidate == nullptr || candidate->parentHandle != owner)
                return false;
            if (std::any_of(projection.dictionaries.begin(),
                    projection.dictionaries.end(),
                    [handle](const DRW_Dictionary& dictionary) {
                        return dictionary.handle == handle;
                    }))
                return true;
            projection.dictionaries.push_back(*candidate);
            return true;
        };
        if (!appendDictionary(projection.namedObjectDictionary.xDictHandle,
                projection.namedObjectDictionary.handle))
            return false;
        for (const DRW_Layer& layer : projection.layers)
            if (!appendDictionary(layer.xDictHandle, layer.handle))
                return false;
        projection.tableStyles.clear();
        projection.cellStyleMaps.clear();
        projection.xRecords.clear();
        projection.m_opaqueDwgSourceFrames.clear();
        projection.m_opaqueDwgSourceFrameIdentities.clear();
        projection.m_opaqueDwgSourceFrameRetainedBytes = 0u;
        projection.m_standardDwgObjectFrames.clear();
        projection.m_standardDwgObjectOrdinals.clear();
        projection.m_standardDwgObjectRetainedBytes = 0u;
        for (const std::uint32_t handle : {rootHandle, childHandle}) {
            const dx_data::StandardDwgFrameKey key{
                source.importGeneration, handle};
            const auto frame = source.m_standardDwgObjectFrames.find(key);
            if (frame == source.m_standardDwgObjectFrames.end()
                || !projection.m_standardDwgObjectFrames.emplace(*frame).second)
                return false;
            const auto ordinal = source.m_standardDwgObjectOrdinals.find(key);
            if (ordinal != source.m_standardDwgObjectOrdinals.end())
                projection.m_standardDwgObjectOrdinals.emplace(*ordinal);
            projection.m_standardDwgObjectRetainedBytes +=
                frame->second.raw.m_rawBytes.size();
        }
        projection.m_standardDwgObjectMembershipEntries =
            source.m_standardDwgObjectMembershipEntries;
        projection.m_standardDwgObjectCaptureFailed =
            source.m_standardDwgObjectCaptureFailed;
        projection.m_standardDwgObjectPayloadFailed =
            source.m_standardDwgObjectPayloadFailed;
        projection.m_standardDwgNamesClosedThrough =
            source.m_standardDwgNamesClosedThrough;
        projection.m_standardDwgAppIdSources =
            source.m_standardDwgAppIdSources;
        projection.m_standardDwgLayerSources =
            source.m_standardDwgLayerSources;
        return projection.namedObjectDictionary.hasCompleteDwgEntries()
            && projection.namedObjectDictionary.hasCompleteDxfEntries()
            && projection.hasCompleteDwgLineTypeControlMembership();
    }

bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalMLineStyleGraph(
            const dx_data& source,  dx_data& projection) {
        if (source.sourceFormat != dx_source_format::DWG
            || (source.sourceVersion != DRW::AC1018
                && source.sourceVersion != DRW::AC1021
                && source.sourceVersion != DRW::AC1027)
            || source.importGeneration == 0u
            || source.mLineStyles.size() != 1u
            || !source.hasNamedObjectDictionary)
            return false;
        const bool ac1027Profile = source.sourceVersion == DRW::AC1027;
        const DRW_MLineStyle& style = source.mLineStyles.front();
        const DRW_Dictionary* owner = nullptr;
        for (const DRW_Dictionary& candidate : source.dictionaries) {
            if (candidate.handle != style.parentHandle)
                continue;
            if (owner != nullptr)
                return false;
            owner = &candidate;
        }
        const auto rootEntry = std::find_if(
            source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [&owner](const DRW_Dictionary::Entry& entry) {
                return owner != nullptr && entry.m_name == "ACAD_MLINESTYLE"
                    && entry.m_handle == owner->handle;
            });
        const dx_data::StandardDwgFrameKey styleKey{
            source.importGeneration, style.handle};
        const dx_data::StandardDwgFrameKey ownerKey{
            source.importGeneration, style.parentHandle};
        const auto styleFrame = source.m_opaqueDwgSourceFrames.find(styleKey);
        const auto ownerFrame = source.m_standardDwgObjectFrames.find(ownerKey);
        if (style.handle != 0x18u || style.parentHandle != 0x17u
            || style.xDictHandle != 0u
            || style.name != (ac1027Profile ? "Standard" : "STANDARD")
            || style.flags != 0 || !style.description.empty()
            || style.elements.size() != 2u || owner == nullptr
            || owner->parentHandle != source.namedObjectDictionary.handle
            || owner->m_entries.size() != 1u
            || owner->m_entries.front().m_name != "Standard"
            || owner->m_entries.front().m_handle != style.handle
            || owner->reactorCount() != 1
            || owner->reactorHandles
                != std::vector<std::uint32_t>{source.namedObjectDictionary.handle}
            || style.reactorCount() != 1
            || style.reactorHandles != std::vector<std::uint32_t>{owner->handle}
            || rootEntry == source.namedObjectDictionary.m_entries.end()
            || std::count_if(source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_MLINESTYLE";
                }) != 1
            || styleFrame == source.m_opaqueDwgSourceFrames.end()
            || source.m_opaqueDwgSourceFrameIdentities.count(styleKey) != 1u
            || styleFrame->second.m_handle != style.handle
            || styleFrame->second.m_objectType != 73
            || styleFrame->second.m_isEntity
            || styleFrame->second.m_version != source.sourceVersion
            || ownerFrame == source.m_standardDwgObjectFrames.end()
            || ownerFrame->second.raw.m_handle != owner->handle
            || ownerFrame->second.raw.m_objectType != dwgObjType::DICTIONARY
            || ownerFrame->second.raw.m_isEntity
            || !ownerFrame->second.payloadMatched)
            return false;
        for (std::size_t index = 0u; index < style.elements.size(); ++index) {
            const DRW_MLineElement& element = style.elements[index];
            const double expectedOffset = index == 0u ? 0.5 : -0.5;
            if (element.offset != expectedOffset || element.color != 256
                || element.colorMethod != 0xC0u
                || element.color24 != -1 || element.colorFlags != 0u
                || element.linetypeIndex != 32767
                || element.linetypeHandle != 0u || !element.linetype.empty())
                return false;
        }

        projection.sourceFormat = source.sourceFormat;
        projection.sourceVersion = source.sourceVersion;
        projection.importGeneration = source.importGeneration;
        projection.dwgReadOutcome = source.dwgReadOutcome;
        projection.hasNamedObjectDictionary = true;
        projection.namedObjectDictionary = source.namedObjectDictionary;
        projection.namedObjectDictionary.m_entries.erase(
            std::remove_if(
                projection.namedObjectDictionary.m_entries.begin(),
                projection.namedObjectDictionary.m_entries.end(),
                [&owner](const DRW_Dictionary::Entry& entry) {
                    return owner == nullptr
                        || entry.m_name != "ACAD_MLINESTYLE"
                        || entry.m_handle != owner->handle;
                }),
            projection.namedObjectDictionary.m_entries.end());
        if (projection.namedObjectDictionary.m_entries.size() != 1u)
            return false;
        projection.dictionaries.push_back(*owner);
        projection.mLineStyles.push_back(style);
        projection.lineTypes = source.lineTypes;
        std::vector<std::uint32_t> selectedLayerDictionaryHandles;
        if (source.sourceVersion == DRW::AC1018) {
            if (source.layers.size() != 1u
                || source.layers.front().name != "0"
                || source.layers.front().handle != 0x10u
                || source.layers.front().parentHandle == 0u
                || source.layers.front().xDictHandle != 0xE6u)
                return false;
            std::uint32_t layerControlHandle = 0u;
            std::uint32_t layerControlDictionary = 0u;
            if (!source.getLayerTableControlExtensionDictionary(
                    layerControlHandle, layerControlDictionary)
                || layerControlHandle != source.layers.front().parentHandle)
                return false;
            if (source.layers.front().xDictHandle == 0u
                || source.layers.front().xDictHandle == DRW::NoHandle
                || layerControlDictionary == 0u
                || layerControlDictionary == DRW::NoHandle)
                return false;
            selectedLayerDictionaryHandles.push_back(
                source.layers.front().xDictHandle);
            selectedLayerDictionaryHandles.push_back(layerControlDictionary);
            const DRW_Dictionary* layerControlExtension = nullptr;
            for (const DRW_Dictionary& dictionary : source.dictionaries) {
                if (dictionary.handle != layerControlDictionary)
                    continue;
                if (layerControlExtension != nullptr)
                    return false;
                layerControlExtension = &dictionary;
            }
            if (layerControlExtension == nullptr
                || layerControlExtension->parentHandle != layerControlHandle
                || layerControlExtension->m_entries.size() != 1u
                || layerControlExtension->m_entries.front().m_name
                    != "ACAD_LAYERSTATES")
                return false;
            selectedLayerDictionaryHandles.push_back(
                layerControlExtension->m_entries.front().m_handle);
            projection.layers.push_back(source.layers.front());
            projection.m_dwgLayerControlPublication =
                source.m_dwgLayerControlPublication;
            projection.m_dwgLayerControlGeneration =
                source.m_dwgLayerControlGeneration;
            projection.m_dwgLayerControlPublicationSeen =
                source.m_dwgLayerControlPublicationSeen;
            projection.m_dwgLayerControlCaptureFailed =
                source.m_dwgLayerControlCaptureFailed;
        }
        projection.basicTableCaptureFailed = source.basicTableCaptureFailed;
        projection.basicTableRetainedRecords =
            source.basicTableRetainedRecords;
        projection.basicTableRetainedItems = source.basicTableRetainedItems;
        projection.basicTableRetainedBytes = source.basicTableRetainedBytes;
        projection.m_dwgLtypeControlPublication =
            source.m_dwgLtypeControlPublication;
        projection.m_dwgLtypeControlGeneration =
            source.m_dwgLtypeControlGeneration;
        projection.m_dwgLtypeControlPublicationSeen =
            source.m_dwgLtypeControlPublicationSeen;
        projection.m_dwgLtypeControlCaptureFailed =
            source.m_dwgLtypeControlCaptureFailed;
        projection.mLineStyleRetainedRecords = 1u;
        projection.mLineStyleRetainedItems = source.mLineStyleRetainedItems;
        projection.mLineStyleRetainedBytes = source.mLineStyleRetainedBytes;
        projection.mLineStyleCaptureFailed = false;
        projection.namedResourceTypedRetainedRecords = 1u;
        projection.namedResourceTypedRetainedBytes =
            source.mLineStyleRetainedBytes;
        projection.namedResourceTypedCaptureFailed = false;
        projection.namedResourceTypedResourceLimitExceeded = false;
        projection.namedResourceImport = source.namedResourceImport;
        projection.namedResourceImport.scaleRange = {0u, 0u};
        projection.namedResourceImport.dictionaryVarRange = {0u, 0u};
        projection.namedResourceImport.mLineStyleRange = {0u, 1u};
        projection.namedResourceImport.mLeaderStyleRange = {0u, 0u};
        projection.namedResourceImport.rawRange = {0u, 0u};
        projection.namedResourceImport.typedRetainedRecords = 1u;
        projection.namedResourceImport.typedRetainedBytes =
            projection.namedResourceTypedRetainedBytes;
        projection.namedResourceImport.typedCaptureFailed = false;
        projection.namedResourceImport.typedResourceLimitExceeded = false;
        projection.namedResourceImport.rawCallbacks = 0u;
        projection.namedResourceImport.rawGroupCount = 0u;
        projection.namedResourceImport.retainedBytes = 0u;
        projection.namedResourceImport.resourceLimitExceeded = false;
        projection.namedResourceImport.captureFailed = false;
        projection.namedResourceImport.successful = true;
        projection.rawNamedResourceRetainedRecords = 0u;
        projection.rawNamedResourceRawGroups = 0u;
        projection.rawNamedResourceRetainedBytes = 0u;
        projection.rawNamedResourceCaptureFailed = false;
        projection.dictionaryCaptureFailed = false;
        projection.dictionaryRetainedRecords = 1u;
        projection.dictionaryRetainedEntries = owner->m_entries.size();
        projection.dictionaryRetainedBytes = source.dictionaryRetainedBytes;
        projection.m_opaqueDwgSourceFrames.emplace(*styleFrame);
        projection.m_opaqueDwgSourceFrameIdentities.insert(styleKey);
        projection.m_opaqueDwgSourceFrameRetainedBytes =
            styleFrame->second.m_rawBytes.size();
        projection.m_standardDwgObjectFrames.emplace(*ownerFrame);
        const auto ownerOrdinal = source.m_standardDwgObjectOrdinals.find(
            ownerKey);
        if (ownerOrdinal != source.m_standardDwgObjectOrdinals.end())
            projection.m_standardDwgObjectOrdinals.emplace(*ownerOrdinal);
        projection.m_standardDwgObjectRetainedBytes =
            ownerFrame->second.raw.m_rawBytes.size();
        for (const std::uint32_t handle : selectedLayerDictionaryHandles) {
            const auto dictionary = std::find_if(
                source.dictionaries.begin(), source.dictionaries.end(),
                [handle](const DRW_Dictionary& candidate) {
                    return candidate.handle == handle;
                });
            if (dictionary == source.dictionaries.end()
                || std::find_if(std::next(dictionary), source.dictionaries.end(),
                    [handle](const DRW_Dictionary& candidate) {
                        return candidate.handle == handle;
                    }) != source.dictionaries.end()
                || dictionary->handle == style.parentHandle
                || dictionary->handle == 0u
                || dictionary->handle == DRW::NoHandle
                || dictionary->parentHandle == 0u
                || dictionary->parentHandle == DRW::NoHandle
                || std::any_of(projection.dictionaries.begin(),
                    projection.dictionaries.end(),
                    [handle](const DRW_Dictionary& candidate) {
                        return candidate.handle == handle;
                    }))
                return false;
            const dx_data::StandardDwgFrameKey key{
                source.importGeneration, handle};
            const auto frame = source.m_standardDwgObjectFrames.find(key);
            if (frame == source.m_standardDwgObjectFrames.end()
                || !frame->second.payloadMatched
                || frame->second.raw.m_handle != handle
                || frame->second.raw.m_objectType != dwgObjType::DICTIONARY
                || frame->second.raw.m_isEntity
                || !projection.m_standardDwgObjectFrames.emplace(*frame).second)
                return false;
            projection.dictionaries.push_back(*dictionary);
            projection.m_standardDwgObjectRetainedBytes +=
                frame->second.raw.m_rawBytes.size();
            const auto ordinal = source.m_standardDwgObjectOrdinals.find(key);
            if (ordinal != source.m_standardDwgObjectOrdinals.end())
                projection.m_standardDwgObjectOrdinals.emplace(*ordinal);
        }
        projection.dictionaryRetainedRecords = projection.dictionaries.size();
        projection.dictionaryRetainedEntries = 0u;
        for (const DRW_Dictionary& dictionary : projection.dictionaries)
            projection.dictionaryRetainedEntries +=
                dictionary.m_entries.size();
        projection.m_standardDwgObjectMembershipEntries =
            source.m_standardDwgObjectMembershipEntries;
        projection.m_standardDwgObjectCaptureFailed = false;
        projection.m_standardDwgObjectPayloadFailed = false;
        projection.m_standardDwgNamesClosedThrough =
            source.m_standardDwgNamesClosedThrough;
        projection.m_standardDwgAppIdSources =
            source.m_standardDwgAppIdSources;
        projection.m_standardDwgLayerSources =
            source.m_standardDwgLayerSources;
        return projection.hasSingleSuccessfulNamedResourceImport();
    }

void DxIfaceStandardDwgCaptureTestAccess::retainDictionaries(dx_data& data,
                                   const std::set<std::uint32_t>& keep) {
        for (auto it = data.m_standardDwgObjectFrames.begin();
             it != data.m_standardDwgObjectFrames.end();) {
            if (keep.count(it->first.second) == 0u)
                it = data.m_standardDwgObjectFrames.erase(it);
            else
                ++it;
        }
        for (auto it = data.m_standardDwgObjectOrdinals.begin();
             it != data.m_standardDwgObjectOrdinals.end();) {
            if (keep.count(it->first.second) == 0u)
                it = data.m_standardDwgObjectOrdinals.erase(it);
            else
                ++it;
        }
        data.m_standardDwgObjectLocations.clear();
        for (auto it = data.m_opaqueDwgSourceFrames.begin();
             it != data.m_opaqueDwgSourceFrames.end();) {
            if (keep.count(it->first.second) == 0u)
                it = data.m_opaqueDwgSourceFrames.erase(it);
            else
                ++it;
        }
        for (auto it = data.m_opaqueDwgSourceFrameIdentities.begin();
             it != data.m_opaqueDwgSourceFrameIdentities.end();) {
            if (keep.count(it->second) == 0u)
                it = data.m_opaqueDwgSourceFrameIdentities.erase(it);
            else
                ++it;
        }
    }

bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalGeoDataGraph(dx_data& data,
                                           std::uint32_t dictionary,
                                           std::uint32_t object) {
        if (data.sourceFormat != dx_source_format::DWG
            || data.sourceVersion != DRW::AC1027
            || data.geoDataObjects.size() != 1u || !data.m_dwgGeoHostSeen
            || data.m_dwgGeoHostDictionary != dictionary)
            return false;
        data.layouts.clear(); data.VPorts.clear(); data.views.clear();
        data.visualStyles.clear(); data.rawVisualStyleObjects.clear();
        data.detailViewStyles.clear(); data.sectionViewStyles.clear();
        data.rawDetailViewStyles.clear(); data.rawSectionViewStyles.clear();
        data.materials.clear(); data.backgrounds.clear();
        data.rawBackgroundObjects.clear(); data.renderSettings.clear();
        data.rawRenderSettingsObjects.clear();
        data.dictionaryWithDefaults.clear();
        data.rawDictionaryWithDefaults.clear();
        data.placeholders.clear(); data.rawPlaceholders.clear();
        data.tableStyles.clear(); data.cellStyleMaps.clear();
        data.rawCellStyleMaps.clear(); data.plotSettings.clear();
        data.scales.clear(); data.dictionaryVars.clear();
        data.rawNamedResourceObjects.clear(); data.mLineStyles.clear();
        data.mLeaderStyles.clear(); data.dwgRasterVariables.clear();
        data.dwgWipeoutVariables.clear();
        data.hasNamedObjectDictionary = false;
        data.dictionaries.remove_if([dictionary](const DRW_Dictionary& row) {
            return row.handle != dictionary;
        });
        for (auto it = data.m_standardDwgObjectFrames.begin();
             it != data.m_standardDwgObjectFrames.end();) {
            if (it->first.second != dictionary) it = data.m_standardDwgObjectFrames.erase(it);
            else ++it;
        }
        for (auto it = data.m_opaqueDwgSourceFrames.begin();
             it != data.m_opaqueDwgSourceFrames.end();) {
            if (it->first.second != object) it = data.m_opaqueDwgSourceFrames.erase(it);
            else ++it;
        }
        for (auto it = data.m_opaqueDwgSourceFrameIdentities.begin();
             it != data.m_opaqueDwgSourceFrameIdentities.end();) {
            if (it->second != dictionary && it->second != object)
                it = data.m_opaqueDwgSourceFrameIdentities.erase(it);
            else ++it;
        }
        return data.dictionaries.size() == 1u;
    }

bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalDbColorGraph(const dx_data& source,
            dx_data& projection,  std::uint32_t colorHandle,
            std::uint32_t dictionaryHandle,  std::uint32_t appIdHandle) {
        if (source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1021
            || source.importGeneration == 0u
            || !source.hasNamedObjectDictionary
            || source.namedObjectDictionary.handle == 0u
            || source.dwgDbColorObjects.size() != 1u
            || source.dwgDbColorEedSources.size() != 1u)
            return false;
        const dx_data::DwgDbColorKey colorKey{
            source.importGeneration, colorHandle};
        const dx_data::StandardDwgFrameKey dictionaryKey{
            source.importGeneration, dictionaryHandle};
        const dx_data::StandardDwgFrameKey appIdKey{
            source.importGeneration, appIdHandle};
        const auto color = source.dwgDbColorObjects.find(colorKey);
        const auto colorEed = source.dwgDbColorEedSources.find(colorKey);
        const auto rawColor = source.m_opaqueDwgSourceFrames.find(colorKey);
        const auto dictionaryFrame =
            source.m_standardDwgObjectFrames.find(dictionaryKey);
        const auto appSource = source.m_standardDwgAppIdSources.find(appIdKey);
        const auto app = std::find_if(source.appIds.begin(), source.appIds.end(),
            [appIdHandle](const DRW_AppId& value) {
                return value.handle == appIdHandle;
            });
        const auto dictionary = std::find_if(source.dictionaries.begin(),
            source.dictionaries.end(), [dictionaryHandle](
                const DRW_Dictionary& value) {
                return value.handle == dictionaryHandle;
            });
        if (color == source.dwgDbColorObjects.end()
            || colorEed == source.dwgDbColorEedSources.end()
            || rawColor == source.m_opaqueDwgSourceFrames.end()
            || dictionaryFrame == source.m_standardDwgObjectFrames.end()
            || appSource == source.m_standardDwgAppIdSources.end()
            || !appSource->second || app == source.appIds.end()
            || dictionary == source.dictionaries.end()
            || color->second.parentHandle != dictionaryHandle
            || dictionary->parentHandle != source.namedObjectDictionary.handle
            || app->name != "ACAD")
            return false;

        projection.sourceFormat = source.sourceFormat;
        projection.sourceVersion = source.sourceVersion;
        projection.importGeneration = source.importGeneration;
        projection.dwgReadOutcome = source.dwgReadOutcome;
        projection.hasNamedObjectDictionary = true;
        projection.namedObjectDictionary = source.namedObjectDictionary;
        projection.namedObjectDictionary.m_entries.erase(
            std::remove_if(projection.namedObjectDictionary.m_entries.begin(),
                projection.namedObjectDictionary.m_entries.end(),
                [dictionaryHandle](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name != "ACAD_COLOR"
                        || entry.m_handle != dictionaryHandle;
                }), projection.namedObjectDictionary.m_entries.end());
        if (projection.namedObjectDictionary.m_entries.size() != 1u)
            return false;
        projection.dictionaries.push_back(*dictionary);
        projection.appIds.push_back(*app);
        projection.dwgDbColorObjects.emplace(colorKey, color->second);
        const auto appearance = source.dwgDbColors.find(colorKey);
        if (appearance == source.dwgDbColors.end())
            return false;
        projection.dwgDbColors.emplace(colorKey, appearance->second);
        projection.dwgDbColorEedSources.emplace(colorKey, colorEed->second);
        projection.dwgDbColorRetainedRecords = 1u;
        projection.dwgDbColorObjectRetainedRecords = 1u;
        projection.dwgDbColorReferenceRetainedRecords = 0u;
        projection.dwgDbColorCaptureFailed = false;
        projection.dwgDbColorEedRetainedBytes =
            source.dwgDbColorEedRetainedBytes;
        projection.dwgDbColorEedCaptureFailed = false;
        projection.m_standardDwgNamesClosedThrough =
            source.m_standardDwgNamesClosedThrough;
        projection.m_standardDwgAppIdSources.emplace(appIdKey,
            appSource->second);
        projection.m_standardDwgObjectFrames.emplace(dictionaryKey,
            dictionaryFrame->second);
        projection.m_opaqueDwgSourceFrames.emplace(colorKey,
            rawColor->second);
        projection.m_opaqueDwgSourceFrameIdentities.insert(colorKey);
        projection.m_standardDwgObjectCaptureFailed = false;
        projection.m_standardDwgObjectPayloadFailed = false;
        return projection.hasCompleteDwgDbColorTypedCapture()
            && projection.hasCompleteDwgDbColorAppearanceBindings()
            && projection.dwgDbColorEedSources.size() == 1u;
    }

bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalModelDocViewStyleGraph(
            const dx_data& source,  dx_data& projection) {
        if (source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1021
            || source.importGeneration == 0u
            || source.detailViewStyles.size() != 2u
            || source.sectionViewStyles.size() != 2u
            || !source.hasSingleSuccessfulModelDocViewStyleImport()
            || !source.hasClosedModelDocViewStyleResourceReferences()
            || !source.hasCompleteDwgLineTypeControlMembership())
            return false;

        const std::array<std::uint32_t, 6> dictionaryHandles{
            0x21Bu, 0x219u, 246841u, 246835u, 246839u, 246833u};
        const std::array<std::uint32_t, 4> xrecordHandles{
            246842u, 246836u, 246840u, 246834u};
        const std::array<std::uint32_t, 4> styleHandles{
            0x18081u, 0x18082u, 0x21Au, 0x21Cu};
        projection.sourceFormat = source.sourceFormat;
        projection.sourceVersion = source.sourceVersion;
        projection.importGeneration = source.importGeneration;
        projection.dwgReadOutcome = source.dwgReadOutcome;
        projection.headerC = source.headerC;
        projection.hasNamedObjectDictionary = source.hasNamedObjectDictionary;
        projection.namedObjectDictionary = source.namedObjectDictionary;
        projection.lineTypes = source.lineTypes;
        projection.textStyles = source.textStyles;
        projection.detailViewStyles = source.detailViewStyles;
        projection.sectionViewStyles = source.sectionViewStyles;
        projection.modelDocViewStyleImport = source.modelDocViewStyleImport;
        projection.modelDocViewStyleImport.dictionaryRange = {0u, 6u};
        projection.modelDocViewStyleTypedRetainedRecords =
            source.modelDocViewStyleTypedRetainedRecords;
        projection.modelDocViewStyleTypedRetainedItems =
            source.modelDocViewStyleTypedRetainedItems;
        projection.modelDocViewStyleTypedRetainedBytes =
            source.modelDocViewStyleTypedRetainedBytes;
        projection.modelDocViewStyleTypedCaptureFailed = false;
        projection.modelDocViewStyleTypedResourceLimitExceeded = false;

        projection.namedObjectDictionary.m_entries.erase(
            std::remove_if(
                projection.namedObjectDictionary.m_entries.begin(),
                projection.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return (entry.m_name != "ACAD_DETAILVIEWSTYLE"
                            || entry.m_handle != 0x21Bu)
                        && (entry.m_name != "ACAD_SECTIONVIEWSTYLE"
                            || entry.m_handle != 0x219u);
                }),
            projection.namedObjectDictionary.m_entries.end());
        if (projection.namedObjectDictionary.m_entries.size() != 2u)
            return false;

        for (const std::uint32_t handle : dictionaryHandles) {
            const auto dictionary = std::find_if(
                source.dictionaries.begin(), source.dictionaries.end(),
                [handle](const DRW_Dictionary& row) {
                    return row.handle == handle;
                });
            const auto frame = source.m_standardDwgObjectFrames.find(
                {source.importGeneration, handle});
            if (dictionary == source.dictionaries.end()
                || frame == source.m_standardDwgObjectFrames.end())
                return false;
            projection.dictionaries.push_back(*dictionary);
            projection.m_standardDwgObjectFrames.emplace(*frame);
            const auto ordinal = source.m_standardDwgObjectOrdinals.find(
                {source.importGeneration, handle});
            if (ordinal != source.m_standardDwgObjectOrdinals.end())
                projection.m_standardDwgObjectOrdinals.emplace(*ordinal);
        }
        for (const std::uint32_t handle : styleHandles) {
            const auto raw = source.m_opaqueDwgSourceFrames.find(
                {source.importGeneration, handle});
            if (raw == source.m_opaqueDwgSourceFrames.end())
                return false;
            projection.m_opaqueDwgSourceFrames.emplace(*raw);
            projection.m_opaqueDwgSourceFrameIdentities.insert(raw->first);
        }
        for (const std::uint32_t handle : xrecordHandles) {
            const auto record = std::find_if(source.xRecords.begin(),
                source.xRecords.end(), [handle](const DRW_XRecord& row) {
                    return row.handle == handle;
                });
            const auto frame = source.m_standardDwgObjectFrames.find(
                {source.importGeneration, handle});
            if (record == source.xRecords.end()
                || frame == source.m_standardDwgObjectFrames.end())
                return false;
            projection.xRecords.push_back(*record);
            projection.m_standardDwgObjectFrames.emplace(*frame);
            const auto ordinal = source.m_standardDwgObjectOrdinals.find(
                {source.importGeneration, handle});
            if (ordinal != source.m_standardDwgObjectOrdinals.end())
                projection.m_standardDwgObjectOrdinals.emplace(*ordinal);
        }
        projection.xRecordRetainedRecords = projection.xRecords.size();
        projection.xRecordRetainedItems = source.xRecordRetainedItems;
        projection.xRecordRetainedBytes = source.xRecordRetainedBytes;
        projection.m_standardDwgObjectCaptureFailed = false;
        projection.m_standardDwgObjectPayloadFailed = false;
        projection.m_standardDwgNamesClosedThrough =
            source.m_standardDwgNamesClosedThrough;
        projection.dictionaryCaptureFailed = false;
        projection.xRecordCaptureFailed = false;
        projection.dictionaryRetainedRecords =
            source.dictionaryRetainedRecords;
        projection.dictionaryRetainedEntries =
            source.dictionaryRetainedEntries;
        projection.dictionaryRetainedBytes = source.dictionaryRetainedBytes;

        // Keep the complete source LTYPE control/table because it is a
        // dependency of the selected styles. Other named-resource families
        // are intentionally absent from this selected projection.
        projection.m_dwgLtypeControlPublication =
            source.m_dwgLtypeControlPublication;
        projection.m_dwgLtypeControlGeneration =
            source.m_dwgLtypeControlGeneration;
        projection.m_dwgLtypeControlPublicationSeen =
            source.m_dwgLtypeControlPublicationSeen;
        projection.m_dwgLtypeControlCaptureFailed =
            source.m_dwgLtypeControlCaptureFailed;
        projection.basicTableCaptureFailed = source.basicTableCaptureFailed;

        projection.namedResourceImport = source.namedResourceImport;
        projection.namedResourceImport.scaleRange = {0u, 0u};
        projection.namedResourceImport.dictionaryVarRange = {0u, 0u};
        projection.namedResourceImport.mLineStyleRange = {0u, 0u};
        projection.namedResourceImport.mLeaderStyleRange = {0u, 0u};
        projection.namedResourceImport.rawRange = {0u, 0u};
        projection.namedResourceImport.typedRetainedRecords = 0u;
        projection.namedResourceImport.typedRetainedBytes = 0u;
        projection.namedResourceImport.typedCaptureFailed = false;
        projection.namedResourceImport.typedResourceLimitExceeded = false;
        projection.namedResourceImport.rawCallbacks = 0u;
        projection.namedResourceImport.rawGroupCount = 0u;
        projection.namedResourceImport.retainedBytes = 0u;
        projection.namedResourceImport.resourceLimitExceeded = false;
        projection.namedResourceImport.captureFailed = false;
        projection.namedResourceImport.successful = true;
        projection.namedResourceTypedRetainedRecords = 0u;
        projection.namedResourceTypedRetainedBytes = 0u;
        projection.namedResourceTypedCaptureFailed = false;
        projection.namedResourceTypedResourceLimitExceeded = false;
        projection.mLineStyleRetainedRecords = 0u;
        projection.mLineStyleRetainedItems = 0u;
        projection.mLineStyleRetainedBytes = 0u;
        projection.mLineStyleCaptureFailed = false;
        projection.rawNamedResourceRetainedRecords = 0u;
        projection.rawNamedResourceRawGroups = 0u;
        projection.rawNamedResourceRetainedBytes = 0u;
        projection.rawNamedResourceCaptureFailed = false;
        projection.m_dwgLtypeControlPublication =
            source.m_dwgLtypeControlPublication;
        return projection.hasSingleSuccessfulModelDocViewStyleImport()
            && projection.hasClosedModelDocViewStyleResourceReferences()
            && projection.hasCompleteDwgLineTypeControlMembership();
    }

bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalDictionaryDefaultGraph(
            const dx_data& source,  dx_data& projection) {
        if (source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1021
            || source.importGeneration == 0u
            || !source.hasSingleSuccessfulDictionaryDefaultImport()
            || !source.hasNamedObjectDictionary
            || source.dictionaryWithDefaults.size() != 1u
            || source.placeholders.size() != 1u)
            return false;

        const DRW_DictionaryWithDefault& dictionary =
            source.dictionaryWithDefaults.front();
        const DRW_AcDbPlaceholder& placeholder = source.placeholders.front();
        if (dictionary.handle != 0x0eu || placeholder.handle != 0x0fu
            || dictionary.parentHandle != source.namedObjectDictionary.handle
            || !dictionary.hasCompleteDwgEntries()
            || dictionary.m_entries.size() != 1u
            || dictionary.m_entries.front().m_name != "Normal"
            || dictionary.m_entries.front().m_handle != placeholder.handle
            || dictionary.m_defaultEntryHandle != placeholder.handle
            || placeholder.parentHandle != dictionary.handle)
            return false;

        const auto sourceRoot = std::find_if(
            source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [&dictionary](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_PLOTSTYLENAME"
                    && entry.m_handle == dictionary.handle;
            });
        if (sourceRoot == source.namedObjectDictionary.m_entries.end()
            || std::count_if(
                source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_PLOTSTYLENAME";
                }) != 1)
            return false;

        const dx_data::StandardDwgFrameKey dictionaryKey{
            source.importGeneration, dictionary.handle};
        const dx_data::StandardDwgFrameKey placeholderKey{
            source.importGeneration, placeholder.handle};
        const auto dictionaryFrame = source.m_opaqueDwgSourceFrames.find(
            dictionaryKey);
        const auto placeholderFrame = source.m_opaqueDwgSourceFrames.find(
            placeholderKey);
        if (dictionaryFrame == source.m_opaqueDwgSourceFrames.end()
            || placeholderFrame == source.m_opaqueDwgSourceFrames.end()
            || source.m_opaqueDwgSourceFrameIdentities.count(dictionaryKey) != 1u
            || source.m_opaqueDwgSourceFrameIdentities.count(placeholderKey) != 1u)
            return false;

        projection.sourceFormat = source.sourceFormat;
        projection.sourceVersion = source.sourceVersion;
        projection.importGeneration = source.importGeneration;
        projection.dwgReadOutcome = source.dwgReadOutcome;
        projection.headerC = source.headerC;
        projection.lineTypes = source.lineTypes;
        projection.hasNamedObjectDictionary = true;
        projection.namedObjectDictionary = source.namedObjectDictionary;
        projection.namedObjectDictionary.m_entries.erase(
            std::remove_if(
                projection.namedObjectDictionary.m_entries.begin(),
                projection.namedObjectDictionary.m_entries.end(),
                [&dictionary](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name != "ACAD_PLOTSTYLENAME"
                        || entry.m_handle != dictionary.handle;
                }),
            projection.namedObjectDictionary.m_entries.end());
        projection.dictionaryWithDefaults.push_back(dictionary);
        projection.placeholders.push_back(placeholder);
        projection.dictionaryDefaultImport = source.dictionaryDefaultImport;
        projection.dictionaryDefaultTypedRetainedRecords =
            source.dictionaryDefaultTypedRetainedRecords;
        projection.dictionaryDefaultTypedRetainedItems =
            source.dictionaryDefaultTypedRetainedItems;
        projection.dictionaryDefaultTypedRetainedBytes =
            source.dictionaryDefaultTypedRetainedBytes;
        projection.dictionaryDefaultTypedCaptureFailed = false;
        projection.rawDictionaryDefaultRetainedRecords = 0u;
        projection.rawDictionaryDefaultRawGroups = 0u;
        projection.rawDictionaryDefaultRetainedBytes = 0u;
        projection.rawDictionaryDefaultCaptureFailed = false;
        projection.m_dwgLtypeControlPublication =
            source.m_dwgLtypeControlPublication;
        projection.m_dwgLtypeControlGeneration =
            source.m_dwgLtypeControlGeneration;
        projection.m_dwgLtypeControlPublicationSeen =
            source.m_dwgLtypeControlPublicationSeen;
        projection.m_dwgLtypeControlCaptureFailed =
            source.m_dwgLtypeControlCaptureFailed;
        projection.basicTableCaptureFailed = source.basicTableCaptureFailed;
        projection.m_opaqueDwgSourceFrames.emplace(*dictionaryFrame);
        projection.m_opaqueDwgSourceFrames.emplace(*placeholderFrame);
        projection.m_opaqueDwgSourceFrameIdentities.insert(dictionaryKey);
        projection.m_opaqueDwgSourceFrameIdentities.insert(placeholderKey);
        return projection.namedObjectDictionary.m_entries.size() == 1u
            && projection.hasSingleSuccessfulDictionaryDefaultImport();
    }

bool DxIfaceStandardDwgCaptureTestAccess::selectPhysicalAc1021MLeaderStyleGraph(
            const dx_data& source,  dx_data& projection) {
        if (source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1021
            || source.importGeneration == 0u
            || !source.hasSingleSuccessfulNamedResourceImport()
            || !source.hasNamedObjectDictionary
            || source.mLeaderStyles.size() != 1u)
            return false;
        const DRW_MLeaderStyle& style = source.mLeaderStyles.front();
        const bool childrenRoomProfile = style.handle == 0x12Eu;
        const bool poolDetailProfile = style.handle == 0x7784Du;
        if ((!childrenRoomProfile && !poolDetailProfile)
            || style.leaderLineTypeHandle.ref == 0u
            || style.leaderLineTypeHandle.ref64
                != style.leaderLineTypeHandle.ref
            || style.leaderLineTypeHandle.rawCode != DRW::DwgHardPointer
            || style.textStyleHandle.ref == 0u
            || style.arrowHeadBlockHandle.ref != 0u
            || style.blockHandle.ref != 0u)
            return false;
        const auto root = std::find_if(
            source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLEADERSTYLE";
            });
        if (root == source.namedObjectDictionary.m_entries.end())
            return false;
        if (poolDetailProfile
            && (root->m_handle != 0x7784Cu
                || !source.m_dwgLtypeControlCaptureFailed
                || source.m_dwgLtypeControlPublicationSeen
                || source.m_dwgLtypeControlGeneration != 0u))
            return false;
        const auto owner = std::find_if(source.dictionaries.begin(),
            source.dictionaries.end(), [&root](const DRW_Dictionary& row) {
                return row.handle == root->m_handle;
            });
        const auto appId = std::find_if(source.appIds.begin(),
            source.appIds.end(), [](const DRW_AppId& row) {
                return row.name == "ACAD_MLEADERVER";
            });
        if (owner == source.dictionaries.end()
            || appId == source.appIds.end()
            || std::count_if(source.appIds.begin(), source.appIds.end(),
                [](const DRW_AppId& row) {
                    return row.name == "ACAD_MLEADERVER";
                }) != 1u)
            return false;

        const auto ltype = std::find_if(source.lineTypes.begin(),
            source.lineTypes.end(), [&style](const DRW_LType& row) {
                return row.handle == style.leaderLineTypeHandle.ref;
            });
        const auto textStyle = std::find_if(source.textStyles.begin(),
            source.textStyles.end(), [&style](const DRW_Textstyle& row) {
                return row.handle == style.textStyleHandle.ref;
            });
        const auto ownerFrame = source.m_standardDwgObjectFrames.find(
            {source.importGeneration, owner->handle});
        const auto styleFrame = source.m_opaqueDwgSourceFrames.find(
            {source.importGeneration, style.handle});
        if (ltype == source.lineTypes.end()
            || textStyle == source.textStyles.end()
            || ownerFrame == source.m_standardDwgObjectFrames.end()
            || styleFrame == source.m_opaqueDwgSourceFrames.end())
            return false;

        projection.sourceFormat = source.sourceFormat;
        projection.sourceVersion = source.sourceVersion;
        projection.importGeneration = source.importGeneration;
        projection.dwgReadOutcome = source.dwgReadOutcome;
        projection.hasNamedObjectDictionary = true;
        projection.namedObjectDictionary = source.namedObjectDictionary;
        projection.namedObjectDictionary.m_entries.erase(
            std::remove_if(
                projection.namedObjectDictionary.m_entries.begin(),
                projection.namedObjectDictionary.m_entries.end(),
                [&root](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name != "ACAD_MLEADERSTYLE"
                        || entry.m_handle != root->m_handle;
                }),
            projection.namedObjectDictionary.m_entries.end());
        projection.dictionaries.push_back(*owner);
        projection.mLeaderStyles.push_back(style);
        if (childrenRoomProfile) {
            projection.lineTypes = source.lineTypes;
        } else {
            if (ltype->parentHandle != DRW::DwgLtypeControlHandle
                || ltype->name != "BYBLOCK"
                || !ltype->path.empty() || !ltype->segments.empty()
                || !ltype->shapeHandles.empty() || ltype->size != 0
                || !ltype->extData.empty()
                || !ltype->pendingAppIdResolutions.empty()
                || !ltype->pendingLayerRefResolutions.empty())
                return false;
            projection.lineTypes.push_back(*ltype);
            projection.m_dwgLtypeDependencySubsetGeneration =
                source.importGeneration;
            projection.m_dwgLtypeDependencySubsetControl =
                DRW::DwgLtypeControlHandle;
            projection.m_dwgLtypeDependencySubsetSources.push_back(*ltype);
        }
        projection.textStyles.push_back(*textStyle);
        projection.appIds.push_back(*appId);
        projection.dxfClasses = source.dxfClasses;

        projection.namedResourceImport = source.namedResourceImport;
        projection.namedResourceImport.scaleRange = {0u, 0u};
        projection.namedResourceImport.dictionaryVarRange = {0u, 0u};
        projection.namedResourceImport.mLineStyleRange = {0u, 0u};
        projection.namedResourceImport.mLeaderStyleRange = {0u, 1u};
        projection.namedResourceImport.rawRange = {0u, 0u};
        projection.namedResourceImport.typedRetainedRecords = 1u;
        projection.namedResourceImport.typedRetainedBytes =
            source.namedResourceTypedRetainedBytes;
        projection.namedResourceImport.typedCaptureFailed = false;
        projection.namedResourceImport.typedResourceLimitExceeded = false;
        projection.namedResourceImport.rawCallbacks = 0u;
        projection.namedResourceImport.rawGroupCount = 0u;
        projection.namedResourceImport.retainedBytes = 0u;
        projection.namedResourceImport.resourceLimitExceeded = false;
        projection.namedResourceImport.captureFailed = false;
        projection.namedResourceImport.successful = true;
        projection.namedResourceTypedRetainedRecords = 1u;
        projection.namedResourceTypedRetainedBytes =
            source.namedResourceTypedRetainedBytes;
        projection.namedResourceTypedCaptureFailed = false;
        projection.namedResourceTypedResourceLimitExceeded = false;
        projection.rawNamedResourceRetainedRecords = 0u;
        projection.rawNamedResourceRawGroups = 0u;
        projection.rawNamedResourceRetainedBytes = 0u;
        projection.rawNamedResourceCaptureFailed = false;
        projection.mLineStyleRetainedRecords = 0u;
        projection.mLineStyleRetainedItems = 0u;
        projection.mLineStyleRetainedBytes = 0u;
        projection.mLineStyleCaptureFailed = false;

        projection.m_standardDwgObjectFrames.emplace(*ownerFrame);
        const auto ownerOrdinal = source.m_standardDwgObjectOrdinals.find(
            {source.importGeneration, owner->handle});
        if (ownerOrdinal != source.m_standardDwgObjectOrdinals.end())
            projection.m_standardDwgObjectOrdinals.emplace(*ownerOrdinal);
        projection.m_standardDwgNamesClosedThrough =
            source.m_standardDwgNamesClosedThrough;
        projection.m_standardDwgObjectCaptureFailed = false;
        projection.m_standardDwgObjectPayloadFailed = false;
        projection.dictionaryRetainedRecords =
            source.dictionaryRetainedRecords;
        projection.dictionaryRetainedEntries =
            source.dictionaryRetainedEntries;
        projection.dictionaryRetainedBytes = source.dictionaryRetainedBytes;
        projection.basicTableRetainedRecords =
            source.basicTableRetainedRecords;
        projection.basicTableRetainedItems = source.basicTableRetainedItems;
        projection.basicTableRetainedBytes = source.basicTableRetainedBytes;
        projection.basicTableCaptureFailed = source.basicTableCaptureFailed;
        projection.m_dwgLtypeControlPublication =
            source.m_dwgLtypeControlPublication;
        projection.m_dwgLtypeControlGeneration =
            source.m_dwgLtypeControlGeneration;
        projection.m_dwgLtypeControlPublicationSeen =
            source.m_dwgLtypeControlPublicationSeen;
        projection.m_dwgLtypeControlCaptureFailed =
            source.m_dwgLtypeControlCaptureFailed;
        projection.m_opaqueDwgSourceFrames.emplace(*styleFrame);
        projection.m_opaqueDwgSourceFrameIdentities.insert(styleFrame->first);
        return projection.namedObjectDictionary.m_entries.size() == 1u
            && projection.hasSingleSuccessfulNamedResourceImport()
            && (childrenRoomProfile
                ? projection.hasCompleteDwgLineTypeControlMembership()
                : projection.hasBoundedDwgLinetypeDependencySubset());
    }

bool DxIfaceStandardDwgCaptureTestAccess::makeLayerStateOutputProjection(
            const dx_data& source,  dx_data& projection,
            const std::vector<std::uint32_t>& dictionaryHandles,
            std::uint32_t xrecordHandle) {
        if (source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1024
            || source.importGeneration == 0u
            || dictionaryHandles.empty() || xrecordHandle == 0u
            || xrecordHandle == DRW::NoHandle)
            return false;
        if (!source.hasNamedObjectDictionary
            || std::count_if(
                source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_SCALELIST";
                }) != 1u)
            return false;

        // This is a test-only projection of the witnessed source graph. Keep
        // the real LAYER control publication, complete LAYER/LTYPE tables,
        // and the selected ACAD_SCALELIST dependency. Omit unrelated roots
        // (including the known invalid SUN owner outlier) while exercising
        // the production fileExport path without weakening whole-source
        // admission.
        projection.sourceFormat = source.sourceFormat;
        projection.sourceVersion = source.sourceVersion;
        projection.importGeneration = source.importGeneration;
        projection.dwgReadOutcome = source.dwgReadOutcome;
        projection.headerC = source.headerC;
        projection.lineTypes = source.lineTypes;
        projection.layers = source.layers;
        projection.dimStyles = source.dimStyles;
        projection.textStyles = source.textStyles;
        projection.appIds = source.appIds;
        projection.scales = source.scales;
        projection.namedObjectDictionary = source.namedObjectDictionary;
        projection.hasNamedObjectDictionary =
            source.hasNamedObjectDictionary;
        projection.namedObjectDictionary.m_entries.erase(
            std::remove_if(
                projection.namedObjectDictionary.m_entries.begin(),
                projection.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name != "ACAD_SCALELIST";
                }),
            projection.namedObjectDictionary.m_entries.end());
        projection.namedResourceImport = source.namedResourceImport;
        projection.namedResourceImport.scaleRange = {
            0u, projection.scales.size()};
        projection.namedResourceImport.dictionaryVarRange = {0u, 0u};
        projection.namedResourceImport.mLineStyleRange = {0u, 0u};
        projection.namedResourceImport.mLeaderStyleRange = {0u, 0u};
        projection.namedResourceImport.typedRetainedRecords =
            projection.scales.size();
        // The source aggregate also accounts for families omitted from this
        // test projection, so retain it as a conservative upper bound.
        projection.namedResourceTypedRetainedRecords =
            projection.scales.size();
        projection.namedResourceTypedRetainedBytes =
            source.namedResourceTypedRetainedBytes;
        projection.namedResourceImport.typedRetainedBytes =
            projection.namedResourceTypedRetainedBytes;
        const auto detachUnrelatedTableObjects = [](auto& rows) {
            for (auto& row : rows) {
                row.xDictHandle = 0u;
                row.reactorHandles.clear();
            }
        };
        detachUnrelatedTableObjects(projection.lineTypes);
        detachUnrelatedTableObjects(projection.layers);
        detachUnrelatedTableObjects(projection.dimStyles);
        detachUnrelatedTableObjects(projection.textStyles);
        detachUnrelatedTableObjects(projection.appIds);
        projection.basicTableRetainedRecords =
            source.basicTableRetainedRecords;
        projection.basicTableRetainedItems = source.basicTableRetainedItems;
        projection.basicTableRetainedBytes = source.basicTableRetainedBytes;
        projection.basicTableCaptureFailed = source.basicTableCaptureFailed;
        projection.dictionaryCaptureFailed = source.dictionaryCaptureFailed;
        projection.xRecordCaptureFailed = source.xRecordCaptureFailed;

        projection.m_dwgLayerControlPublication =
            source.m_dwgLayerControlPublication;
        projection.m_dwgLayerControlGeneration =
            source.m_dwgLayerControlGeneration;
        projection.m_dwgLayerControlPublicationSeen =
            source.m_dwgLayerControlPublicationSeen;
        projection.m_dwgLayerControlCaptureFailed =
            source.m_dwgLayerControlCaptureFailed;
        projection.m_dwgLtypeControlPublication =
            source.m_dwgLtypeControlPublication;
        projection.m_dwgLtypeControlGeneration =
            source.m_dwgLtypeControlGeneration;
        projection.m_dwgLtypeControlPublicationSeen =
            source.m_dwgLtypeControlPublicationSeen;
        projection.m_dwgLtypeControlCaptureFailed =
            source.m_dwgLtypeControlCaptureFailed;

        std::set<std::uint32_t> requestedDictionaries(
            dictionaryHandles.begin(), dictionaryHandles.end());
        projection.dictionaries = source.dictionaries;
        projection.xRecords = source.xRecords;
        for (const DRW_Dictionary& dictionary : projection.dictionaries)
            requestedDictionaries.erase(dictionary.handle);
        if (!requestedDictionaries.empty())
            return false;
        if (std::count_if(projection.xRecords.begin(),
                          projection.xRecords.end(),
                [xrecordHandle](const DRW_XRecord& record) {
                    return record.handle == xrecordHandle;
                }) != 1u)
            return false;

        // Keep the physical import's immutable source receipts for each
        // dictionary/XRECORD model retained in the projection. The graph
        // walker needs the recursively reachable dictionary/XRECORD targets,
        // while unrelated typed object families remain outside this test.
        projection.dictionaryRetainedRecords =
            source.dictionaryRetainedRecords;
        projection.dictionaryRetainedEntries =
            source.dictionaryRetainedEntries;
        projection.dictionaryRetainedBytes = source.dictionaryRetainedBytes;
        projection.xRecordRetainedRecords = source.xRecordRetainedRecords;
        projection.xRecordRetainedItems = source.xRecordRetainedItems;
        projection.xRecordRetainedBytes = source.xRecordRetainedBytes;
        const auto retainFrame = [&source, &projection](
                std::uint32_t handle) {
            const dx_data::StandardDwgFrameKey key{
                source.importGeneration, handle};
            const auto frame = source.m_standardDwgObjectFrames.find(key);
            if (frame != source.m_standardDwgObjectFrames.end())
                projection.m_standardDwgObjectFrames.emplace(*frame);
            if (source.m_opaqueDwgSourceFrameIdentities.count(key) != 0u)
                projection.m_opaqueDwgSourceFrameIdentities.insert(key);
            const auto raw = source.m_opaqueDwgSourceFrames.find(key);
            if (raw != source.m_opaqueDwgSourceFrames.end())
                projection.m_opaqueDwgSourceFrames.emplace(*raw);
        };
        for (const DRW_Dictionary& dictionary : projection.dictionaries)
            retainFrame(dictionary.handle);
        for (const DRW_XRecord& record : projection.xRecords)
            retainFrame(record.handle);
        for (const DRW_Scale& scale : projection.scales)
            retainFrame(scale.handle);
        return true;
    }

bool DxIfaceStandardDwgCaptureTestAccess::makeEmptyAc1021LayerStateProjection(dx_data& data,
                                                     std::uint32_t& control,
                                                     std::uint32_t& extension) {
        if (data.sourceFormat != dx_source_format::DWG
            || data.sourceVersion != DRW::AC1021
            || data.importGeneration == 0u
            || !data.getLayerTableControlExtensionDictionary(
                control, extension)
            || control == 0u || extension == 0u)
            return false;
        const auto extensionDictionary = std::find_if(
            data.dictionaries.begin(), data.dictionaries.end(),
            [extension](const DRW_Dictionary& candidate) {
                return candidate.handle == extension;
            });
        if (extensionDictionary == data.dictionaries.end()
            || extensionDictionary->parentHandle != control
            || (extensionDictionary->m_entries.size() != 1u
                && extensionDictionary->m_entries.size() != 3u))
            return false;

        std::set<std::uint32_t> dictionaries{extension};
        const std::set<std::string> expectedRoots =
            extensionDictionary->m_entries.size() == 1u
            ? std::set<std::string>{"ACAD_LAYERSTATES"}
            : std::set<std::string>{"ACAD_LAYERFILTERS",
                                    "ACAD_LAYERSTATES",
                                    "ACLYDICTIONARY"};
        std::set<std::string> actualRoots;
        for (const DRW_Dictionary::Entry& root :
             extensionDictionary->m_entries) {
            actualRoots.insert(root.m_name);
            dictionaries.insert(root.m_handle);
            const auto child = std::find_if(data.dictionaries.begin(),
                data.dictionaries.end(), [&root](const DRW_Dictionary& value) {
                    return value.handle == root.m_handle;
                });
            if (child == data.dictionaries.end()
                || child->parentHandle != extension
                || !child->m_entries.empty())
                return false;
        }
        if (actualRoots != expectedRoots)
            return false;

        data.fields.clear(); data.fieldLists.clear(); data.rawFields.clear();
        data.rawFieldLists.clear(); data.fieldCarrierTypedCaptureFailed = false;
        data.rawFieldCarrierCaptureFailed = false; data.fieldCarrierImport = {};
        const auto removeInvalidFrozenLayers = [&data](dx_ifaceBlock* block) {
            if (block == nullptr) return;
            for (DRW_Entity* entity : block->ent) {
                auto* viewport = dynamic_cast<DRW_Viewport*>(entity);
                if (viewport == nullptr) continue;
                viewport->frozenLayerHandles.erase(
                    std::remove_if(viewport->frozenLayerHandles.begin(),
                        viewport->frozenLayerHandles.end(), [&data](
                            std::uint32_t handle) {
                            return handle == 0u || handle == DRW::NoHandle
                                || std::count_if(data.layers.begin(),
                                    data.layers.end(), [handle](
                                        const DRW_Layer& layer) {
                                        return layer.handle == handle;
                                    }) != 1;
                        }), viewport->frozenLayerHandles.end());
            }
        };
        removeInvalidFrozenLayers(data.mBlock);
        for (dx_ifaceBlock* block : data.blocks)
            removeInvalidFrozenLayers(block);

        std::set<std::uint32_t> sortDictionaryHandles;
        for (const DRW_SortEntsTable& table : data.sortEntsTables) {
            sortDictionaryHandles.insert(table.parentHandle);
            for (const DRW_Dictionary& dictionary : data.dictionaries) {
                if (dictionary.handle != table.parentHandle) continue;
                for (const DRW_Dictionary::Entry& entry : dictionary.m_entries)
                    if (entry.m_name != "ACAD_SORTENTS")
                        sortDictionaryHandles.insert(entry.m_handle);
            }
        }
        for (DRW_Block_Record& record : data.blockRecords) {
            record.xDictHandle = 0u;
            record.reactorHandles.clear();
            record.insertHandles.clear();
        }
        data.dictionaries.erase(std::remove_if(data.dictionaries.begin(),
            data.dictionaries.end(), [&sortDictionaryHandles](
                const DRW_Dictionary& dictionary) {
                return sortDictionaryHandles.count(dictionary.handle) != 0u;
            }), data.dictionaries.end());
        data.sortEntsTables.clear(); data.rawSortEntsTables.clear();
        data.dwgSortEntsMemberships.clear(); data.sortEntsCaptureFailed = false;

        const auto clearBlockEntities = [](dx_ifaceBlock* block) {
            if (block == nullptr) return;
            for (DRW_Entity* entity : block->ent) delete entity;
            block->ent.clear(); block->rawEntities.clear();
        };
        clearBlockEntities(data.mBlock);
        for (dx_ifaceBlock* block : data.blocks) clearBlockEntities(block);

        const auto detachTableObjects = [](auto& rows) {
            for (auto& row : rows) {
                row.xDictHandle = 0u;
                row.reactorHandles.clear();
            }
        };
        detachTableObjects(data.lineTypes); detachTableObjects(data.layers);
        data.dimStyles.clear();
        detachTableObjects(data.textStyles); detachTableObjects(data.appIds);
        for (DRW_Layout& layout : data.layouts) {
            layout.viewportHandles.clear(); layout.viewportCount = 0;
            layout.lastActiveViewportHandle.ref = 0u;
            layout.xDictHandle = 0u; layout.reactorHandles.clear();
            if (layout.shadePlotMode == 4) {
                layout.shadePlotMode = 0;
                layout.shadePlotHandle.ref = 0u;
            }
        }
        data.VPorts.clear(); data.views.clear();
        data.visualStyles.clear(); data.rawVisualStyleObjects.clear();
        data.detailViewStyles.clear(); data.sectionViewStyles.clear();
        data.rawDetailViewStyles.clear(); data.rawSectionViewStyles.clear();
        for (const char* name : {"$INTERFEREOBJVS", "$INTERFEREVPVS",
                                 "$DRAGVS"}) {
            const auto headerReference = data.headerC.vars.find(name);
            if (headerReference != data.headerC.vars.end()) {
                delete headerReference->second;
                data.headerC.vars.erase(headerReference);
            }
        }
        data.dynamicBlockObjects.clear(); data.evaluationGraphs.clear();
        data.dictionaryWithDefaults.clear(); data.dictionaryDefaultImport = {};
        data.dictionaryVars.clear(); data.rawNamedResourceObjects.clear();
        data.mLineStyles.clear(); data.mLeaderStyles.clear();
        data.scales.clear();
        data.dwgDbColors.clear(); data.dwgDbColorObjects.clear();
        data.dwgDbColorEntityReferences.clear();
        data.dwgDbColorRetainedRecords = 0u;
        data.dwgDbColorRetainedBytes = 0u;
        data.dwgDbColorObjectRetainedRecords = 0u;
        data.dwgDbColorObjectRetainedBytes = 0u;
        data.dwgDbColorReferenceRetainedRecords = 0u;
        data.dwgDbColorReferenceRetainedBytes = 0u;
        data.dwgDbColorCaptureFailed = false;
        data.dwgDbColorEedSources.clear();
        data.dwgDbColorEedRetainedBytes = 0u;
        data.dwgDbColorEedCaptureFailed = false;
        data.dwgRasterVariables.clear();
        data.rasterVariablesRetainedRecords = 0u;
        data.rasterVariablesRetainedBytes = 0u;
        data.rasterVariablesCaptureFailed = false;
        data.dwgWipeoutVariables.clear();
        data.wipeoutVariablesRetainedRecords = 0u;
        data.wipeoutVariablesRetainedBytes = 0u;
        data.wipeoutVariablesCaptureFailed = false;
        for (DRW_DwgClassCoverageEntry& classEntry :
                data.dwgClassCoverage.m_entries) {
            if (classEntry.m_className == "AcDbRasterVariables"
                || classEntry.m_className == "AcDbWipeoutVariables")
                classEntry.m_instanceCount = 0;
        }
        data.tableStyles.clear(); data.tableStylesRetainedRecords = 0u;
        data.tableStylesRetainedItems = 0u; data.tableStylesRetainedBytes = 0u;
        data.tableStylesCaptureFailed = false;
        data.cellStyleMaps.clear(); data.cellStyleMapsRetainedRecords = 0u;
        data.cellStyleMapsRetainedItems = 0u;
        data.cellStyleMapsRetainedBytes = 0u;
        data.cellStyleMapsCaptureFailed = false;
        data.rawCellStyleMaps.clear();
        data.m_rawCellStyleMapDxfBaselines.clear();
        data.namedResourceImport.scaleRange = {0u, 0u};
        data.namedResourceImport.dictionaryVarRange = {0u, 0u};
        data.namedResourceImport.mLineStyleRange = {0u, 0u};
        data.namedResourceImport.mLeaderStyleRange = {0u, 0u};
        data.namedResourceImport.typedRetainedRecords = 0u;
        data.namedResourceTypedRetainedRecords = 0u;
        data.namedResourceTypedRetainedBytes = 0u;
        data.namedResourceImport.typedRetainedBytes = 0u;
        data.mLineStyleRetainedRecords = 0u;
        data.mLineStyleRetainedItems = 0u;
        data.mLineStyleRetainedBytes = 0u;
        data.rawNamedResourceRetainedRecords = 0u;
        data.rawNamedResourceRawGroups = 0u;
        data.rawNamedResourceRetainedBytes = 0u;
        data.xRecords.clear(); data.rawDictionaryWithDefaults.clear();
        data.placeholders.clear(); data.rawPlaceholders.clear();
        data.proxyObjects.clear(); data.materials.clear();
        data.renderSettings.clear(); data.backgrounds.clear(); data.suns.clear();
        data.visualStyles.clear(); data.groups.clear();
        data.acshHistoryObjects.clear();
        data.dwgDimensionAssociations.clear();

        if (!data.hasNamedObjectDictionary)
            return false;
        data.namedObjectDictionary.m_entries.erase(
            std::remove_if(data.namedObjectDictionary.m_entries.begin(),
                data.namedObjectDictionary.m_entries.end(),
                [&dictionaries](const DRW_Dictionary::Entry& entry) {
                    const bool keep = entry.m_name == "ACAD_LAYOUT";
                    if (keep) dictionaries.insert(entry.m_handle);
                    return !keep;
                }), data.namedObjectDictionary.m_entries.end());
        data.dictionaries.erase(std::remove_if(data.dictionaries.begin(),
            data.dictionaries.end(), [&dictionaries](
                const DRW_Dictionary& dictionary) {
                return dictionaries.count(dictionary.handle) == 0u;
            }), data.dictionaries.end());
        retainDictionaries(data, dictionaries);
        return true;
    }
