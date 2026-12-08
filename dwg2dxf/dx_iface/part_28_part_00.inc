/******************************************************************************
**  dwg2dxf - Program to convert dwg/dxf to dxf(ascii & binary)              **
**                                                                           **
**  Copyright (C) 2015 José F. Soriano, rallazz@gmail.com                    **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include <iostream>
#include <algorithm>
#include <charconv>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include "../dx_iface.h"
#include "../dx_partial_dwg_integrity.h"
#include "intern/dwgreader.h"
#include "intern/dwg_table_model.h"
#include "../dwg_table_projection_ac1018_candidate.h"
#include "../dx_ac1024_byblock_material_wire.h"
#include "../dx_ac1024_material_eed_wire.h"
#include "../dx_ac1024_aerial_appid_wire.h"
#include "../dx_ac1024_aerial_tile_wire.h"
#include "../dx_ac1024_mechanical_tile_wire.h"
#include "../dx_ac1024_aerial_fbxasset_wire.h"
#include "../dx_ac1024_aerial_advmaterial_wire.h"
#include "../dx_ac1014_dictionaryvar_wire.h"
#include "../dx_legacy_mlinestyle_wire.h"
#include "../dx_ac1021_dictionaryvar_wire.h"
#include "../dx_ac1024_dictionaryvar_wire.h"
#include "../dx_current_tablestyle_reference.h"
#include "../dx_ac1024_mentalray_wire.h"
#include "../dx_ac1024_mleaderstyle_wire.h"
#include "../dx_ac1024_mlinestyle_wire.h"
#include "../dx_ac1024_renderglobal_wire.h"
#include "../dx_ac1024_tablestyle_wire.h"
#include "../dx_ac1024_visualstyle_wire.h"
#include "../dx_ac1027_plotstyle_wire.h"
#include "../dx_ac1027_material_wire.h"
#include "../dx_ac1027_layer_wire.h"
#include "../dx_wide_dictionary_source.h"
#include "../dx_raster_dwg_wire.h"
#include "../dx_layerstates_dwg_wire.h"
#include "../dx_mline_dictionary_source_live.h"
#include "../dx_sunstudy_dxf_profile.h"
#include "../dx_mline_layer_source_live.h"
#include "intern/dwg_ac1024_oda_line_source.h"
#include "../dx_mline_ltype_source_live.h"
#include "../dx_legacy_blockref_source_relation.h"
#include "../dx_layout_associations.h"
#include "../dx_legacy_layout_wire.h"
#include "../dx_legacy_block_record_wire.h"
#include "../dx_standard_output.h"
#include "../dx_material_body.h"
#include "../dx_legacy_identity_join.h"
#include "../dx_legacy_attribute_compound_join.h"
#include "../dx_raster_output.h"
#include "../dx_symbol_output.h"
#include "../dx_symbol_name_key.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/drw_dbg.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/sabheader.h"
#include "intern/dwgreader.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfmleadercolor.h"
void dx_iface::addPlotSettings(const DRW_PlotSettings* data) {
    if (cData == nullptr || data == nullptr
        || cData->plotSettingsCaptureFailed)
        return;
    if (cData->plotSettingsRetainedRecords
        >= PlotSettingsCaptureMaxRecords) {
        cData->plotSettingsCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimatePlotSettingsTypedBytes(*data, estimatedBytes)
        || cData->plotSettingsRetainedBytes
            > PlotSettingsCaptureMaxRetainedBytes
        || estimatedBytes > PlotSettingsCaptureMaxRetainedBytes
                                - cData->plotSettingsRetainedBytes) {
        cData->plotSettingsCaptureFailed = true;
        return;
    }

    const bool retainDwgSource = cData->sourceFormat == dx_source_format::DWG
        && cData->dwgReadOutcome.attempted
        && cData->importGeneration != 0u;
    std::size_t sourceEstimate = 0u;
    dx_data::StandardDwgFrameKey sourceKey{};
    if (retainDwgSource) {
        sourceKey = {cData->importGeneration, data->handle};
        const std::size_t mapNodeOverhead = sizeof(std::pair<
                const dx_data::StandardDwgFrameKey,
                dx_data::DwgPlotSettingsSourceFrame>)
            - sizeof(DRW_PlotSettings) + 4u * sizeof(void*);
        sourceEstimate = estimatedBytes;
        if (data->handle == 0u || data->handle == DRW::NoHandle
            || cData->m_dwgPlotSettingsSources.size()
                >= PlotSettingsCaptureMaxRecords
            || cData->m_dwgPlotSettingsSources.count(sourceKey) != 0u
            || !addAssociativeRetainedBytes(mapNodeOverhead, sourceEstimate)
            || cData->plotSettingsRetainedBytes
                > PlotSettingsCaptureMaxRetainedBytes - estimatedBytes
            || sourceEstimate > PlotSettingsCaptureMaxRetainedBytes
                - cData->plotSettingsRetainedBytes - estimatedBytes) {
            cData->m_dwgPlotSettingsSourceCaptureFailed = true;
            cData->plotSettingsCaptureFailed = true;
            return;
        }
    }

    try {
        const std::size_t callbackOrdinal = cData->plotSettings.size();
        cData->plotSettings.push_back(*data);
        ++cData->plotSettingsRetainedRecords;
        cData->plotSettingsRetainedBytes += estimatedBytes;
        if (retainDwgSource) {
            dx_data::DwgPlotSettingsSourceFrame source;
            source.typedBaseline = *data;
            source.callbackOrdinal = callbackOrdinal;
            const auto inserted = cData->m_dwgPlotSettingsSources.emplace(
                sourceKey, std::move(source));
            if (!inserted.second) {
                cData->m_dwgPlotSettingsSourceCaptureFailed = true;
                cData->plotSettingsCaptureFailed = true;
                return;
            }
            cData->plotSettingsRetainedBytes += sourceEstimate;
            cData->m_dwgPlotSettingsSourceRetainedBytes += sourceEstimate;
        }
    } catch (...) {
        cData->plotSettingsCaptureFailed = true;
        if (retainDwgSource)
            cData->m_dwgPlotSettingsSourceCaptureFailed = true;
    }
}

void dx_iface::addDataStorage(const DRW_DataStorageSection& data) {
    if (cData == nullptr || cData->dataStorageCaptureFailed)
        return;
    if (cData->dataStorageRetainedSections
        >= DataStorageCaptureMaxSections) {
        cData->dataStorageCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateDataStorageSectionBytes(data, estimatedBytes)
        || cData->dataStorageRetainedBytes
            > DataStorageCaptureMaxRetainedBytes
        || estimatedBytes > DataStorageCaptureMaxRetainedBytes
                                - cData->dataStorageRetainedBytes) {
        cData->dataStorageCaptureFailed = true;
        return;
    }

    try {
        cData->dataStorageSections.push_back(data);
        ++cData->dataStorageRetainedSections;
        cData->dataStorageRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->dataStorageCaptureFailed = true;
    }
}

void dx_iface::addDataStorage(DRW_DataStorageSection&& data) {
    if (cData == nullptr || cData->dataStorageCaptureFailed)
        return;
    if (cData->dataStorageRetainedSections
        >= DataStorageCaptureMaxSections) {
        cData->dataStorageCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateDataStorageSectionBytes(data, estimatedBytes)
        || cData->dataStorageRetainedBytes
            > DataStorageCaptureMaxRetainedBytes
        || estimatedBytes > DataStorageCaptureMaxRetainedBytes
                                - cData->dataStorageRetainedBytes) {
        cData->dataStorageCaptureFailed = true;
        return;
    }

    try {
        cData->dataStorageSections.push_back(std::move(data));
        ++cData->dataStorageRetainedSections;
        cData->dataStorageRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->dataStorageCaptureFailed = true;
    }
}

void dx_iface::addBlockRecord(const DRW_Block_Record& data) {
    retainTableResource(dx_tableResourceFamily::BlockRecord,data);
    observeStructuralSource(data,false);
    if (cData == nullptr)
        return;
    if (cData->sourceFormat == dx_source_format::DWG
        && cData->importGeneration != 0u
        && sameAsciiName(data.name, "*Model_Space")) {
        if (cData->m_dwgGeoHostSeen) {
            cData->m_dwgGeoHostCaptureFailed = true;
        } else {
            cData->m_dwgGeoHostSeen = true;
            cData->m_dwgGeoHostGeneration = cData->importGeneration;
            cData->m_dwgGeoHostHandle = data.handle;
            cData->m_dwgGeoHostParent = static_cast<std::uint32_t>(data.parentHandle);
            cData->m_dwgGeoHostDictionary = data.xDictHandle;
            cData->m_dwgGeoHostProfile = data.flags == 64 && !data.xrefUnloaded
                && data.insUnits == 0 && data.canExplode && data.blockScaling == 0
                && data.basePoint.x == 0.0 && data.basePoint.y == 0.0
                && data.basePoint.z == 0.0 && data.xrefIndex == -1
                && data.xrefBlockHandle.ref == 0u && data.xrefPath.empty()
                && data.description.empty() && data.previewData.empty()
                && data.insertCount == 0u && data.insertHandles.empty()
                && data.reactorCount() == 0 && data.reactorHandles.empty()
                && data.extensionDictionaryFlag() == 0u
                && !data.hasDataStorageBinaryData() && data.appData.empty()
                && data.extData.empty();
        }
    }
    retainBasicTableTyped(cData, cData->blockRecords, data,
        estimateBlockRecordTypedBytes);
}

void dx_iface::addDimStyle(const DRW_Dimstyle& data) {
    if (cData == nullptr)
        return;
    retainBasicTableTyped(cData, cData->dimStyles, data,
        estimateDimStyleTypedBytes);
}

bool dx_iface::mayOmitUnreferencedEmptyTextStyle(
        const DRW_Textstyle& style) const noexcept {
    if (cData == nullptr
        || cData->sourceFormat != dx_source_format::Unknown
        || !style.name.empty() || style.handle == 0
        || style.handle == DRW::NoHandle || !style.extData.empty())
        return false;

    // A DXF STYLE row needs a name. Drop the invalid row only when the
    // retained projection proves that no modeled text, shape linetype, or
    // text-style-bearing object depends on its handle. Object families with
    // uninspected style links keep the route fail-closed; this does not prove
    // whole-document reference closure.
    if (!cData->rawSectionRecords.empty() || !cData->rawSunStudies.empty()
        || !cData->rawDetailViewStyles.empty()
        || !cData->rawSectionViewStyles.empty()
        || !cData->rawCellStyleMaps.empty()
        || !cData->rawSortEntsTables.empty() || !cData->rawFields.empty()
        || !cData->rawFieldLists.empty()
        || !cData->rawDictionaryWithDefaults.empty()
        || !cData->rawPlaceholders.empty() || !cData->tableStyles.empty()
        || !cData->tableContents.empty() || !cData->mLeaderStyles.empty()
        || !cData->rawTableStyles.empty()
        || !cData->rawRenderSettingsObjects.empty()
        || !cData->rawBackgroundObjects.empty() || !cData->rawSunObjects.empty()
        || !cData->rawMaterialObjects.empty()
        || !cData->rawVisualStyleObjects.empty()
        || !cData->rawAssociativeObjects.empty()
        || !cData->rawSpatialFilterObjects.empty()
        || !cData->rawNamedResourceObjects.empty()
        || !cData->rawProxyObjects.empty()
        || !cData->rawAcdsHistoryObjects.empty()
        || !cData->rawDynamicBlockObjects.empty())
        return false;

    const auto blockHasReference = [&style](const dx_ifaceBlock* block) {
        if (block == nullptr || !block->rawEntities.empty())
            return true;
        for (const DRW_Entity* entity : block->ent) {
            if (entity == nullptr || !entity->extData.empty()
                || !entity->appData.empty())
                return true;
            if (const auto* text = dynamic_cast<const DRW_Text*>(entity))
                if (text->styleH.ref == style.handle)
                    return true;
            if (const auto* leader =
                    dynamic_cast<const DRW_MLeader*>(entity))
                if (leader->styleTextStyleHandle.ref == style.handle
                    || leader->context.textStyleHandle.ref == style.handle)
                    return true;
            if (dynamic_cast<const DRW_Table*>(entity) != nullptr)
                return true;
            if (const auto* insert = dynamic_cast<const DRW_Insert*>(entity)) {
                for (const auto& attribute : insert->attlist) {
                    if (attribute == nullptr
                        || attribute->styleH.ref == style.handle
                        || !attribute->extData.empty()
                        || !attribute->appData.empty())
                        return true;
                }
            }
        }
        return false;
    };
    if (blockHasReference(cData->mBlock))
        return false;
    for (const dx_ifaceBlock* block : cData->blocks)
        if (blockHasReference(block))
            return false;

    for (const DRW_LType& lineType : cData->lineTypes)
        for (const DRW_LTypeSegment& segment : lineType.segments)
            if (segment.shapeFlags != 0
                && segment.styleHandle.ref == style.handle)
                return false;
    for (const DRW_Dimstyle& dimensionStyle : cData->dimStyles)
        if (dimensionStyle.dimtxstyH.ref == style.handle
            || !dimensionStyle.extData.empty())
            return false;
    return true;
}

void dx_iface::addTextStyle(const DRW_Textstyle& data) {
    retainTableResource(dx_tableResourceFamily::TextStyle,data);
    observeResourceOrigin(&data,nullptr);
    if (cData == nullptr)
        return;
    retainBasicTableTyped(cData, cData->textStyles, data,
        estimateTextStyleTypedBytes);
}

void dx_iface::addNamedObjectDictionary(const DRW_Dictionary& data) {
    retainTableResource(dx_tableResourceFamily::Dictionary,data);
    observeStructuralSource(data,false);
    if (cData == nullptr)
        return;
    dx_associativeDxfImportReceipt& receipt =
        cData->associativeDxfImport;
    if (receipt.namedObjectDictionaryCallbackSeen)
        receipt.namedObjectDictionaryCallbackAmbiguous = true;
    receipt.namedObjectDictionaryCallbackSeen = true;
    retainDictionaryTyped(cData, data, 0u, [this, &data]() {
        cData->namedObjectDictionary = data;
        cData->hasNamedObjectDictionary = true;
    });
}

void dx_iface::addXRecord(const DRW_XRecord& data) {
    retainTableResource(dx_tableResourceFamily::XRecord,data);
    observeResourceOrigin(&data,nullptr);
    retainTableSourceXRecord(data);
    retainDxfXRecordCompatibilitySource(cData, data);
    retainXRecordTyped(cData, data);
}

void dx_iface::addMaterial(const DRW_Material& data) {
    retainMaterialTyped(cData, data);
}

void dx_iface::addDwgDbColorEedSource(
        DRW::Version version, std::uint32_t objectHandle,
        const std::vector<DRW_TableEntry::PendingHandleRef>& appIds,
        const std::vector<DRW_TableEntry::PendingHandleRef>& layers) noexcept {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || !cData->dwgReadOutcome.attempted
        || cData->dwgDbColorEedCaptureFailed)
        return;
    const auto reject = [this]() noexcept {
        cData->dwgDbColorEedCaptureFailed = true;
    };
    using MapValue = std::pair<const dx_data::DwgDbColorKey,
                               dx_data::DwgDbColorEedSource>;
    constexpr std::size_t maxBytes = DwgDbColorCaptureMaxRetainedBytes;
    constexpr std::size_t overhead = sizeof(MapValue) + 4u * sizeof(void*);
    constexpr std::size_t slot = sizeof(DRW_TableEntry::PendingHandleRef);
    if (cData->importGeneration == 0u || version == DRW::UNKNOWNV
        || objectHandle == 0u || objectHandle == DRW::NoHandle
        || cData->dwgDbColorEedSources.size() >= DwgDbColorCaptureMaxRecords
        || cData->dwgDbColorEedRetainedBytes > maxBytes
        || overhead > maxBytes - cData->dwgDbColorEedRetainedBytes
        || appIds.size() > DRW_TableEntry::kMaxExtendedDataItems
        || layers.size() > DRW_TableEntry::kMaxExtendedDataItems
        || appIds.size() > DRW_TableEntry::kMaxExtendedDataItems - layers.size()
        || appIds.size() > (maxBytes - overhead) / slot
        || layers.size() > (maxBytes - overhead - appIds.size() * slot) / slot) {
        reject();
        return;
    }
    const std::size_t bytes = overhead + (appIds.size() + layers.size()) * slot;
    if (bytes > maxBytes - cData->dwgDbColorEedRetainedBytes) {
        reject();
        return;
    }
    try {
        const dx_data::DwgDbColorKey key{cData->importGeneration, objectHandle};
        dx_data::DwgDbColorEedSource source;
        source.version = version;
        source.appIds = appIds;
        source.layers = layers;
        if (!cData->dwgDbColorEedSources.emplace(key, std::move(source)).second) {
            reject();
            return;
        }
    } catch (...) {
        reject();
        return;
    }
    cData->dwgDbColorEedRetainedBytes += bytes;
}

void dx_iface::addDbColor(const DRW_DbColor& data) {
    if (cData == nullptr)
        return;

    if (cData->sourceFormat == dx_source_format::DXF) {
        if (cData->importGeneration == 0u || data.handle == 0u
            || data.handle == DRW::NoHandle || data.rgb < -1
            || data.rgb > 0x00FFFFFF
            || cData->dxfDbColorCaptureFailed
            || cData->dxfDbColorObjectRetainedRecords
                >= DwgDbColorCaptureMaxRecords) {
            cData->dxfDbColorCaptureFailed = true;
            return;
        }
        std::size_t bytes = 0u;
        if (!estimateDbColorTypedBytes(data, bytes)
            || cData->dxfDbColorObjectRetainedBytes
                > DwgDbColorCaptureMaxRetainedBytes
            || bytes > DwgDbColorCaptureMaxRetainedBytes
                - cData->dxfDbColorObjectRetainedBytes) {
            cData->dxfDbColorCaptureFailed = true;
            return;
        }
        const dx_data::DwgDbColorKey key{
            cData->importGeneration, data.handle};
        try {
            if (!cData->dxfDbColorObjects.emplace(key, data).second) {
                cData->dxfDbColorCaptureFailed = true;
                return;
            }
        } catch (...) {
            cData->dxfDbColorCaptureFailed = true;
            return;
        }
        ++cData->dxfDbColorObjectRetainedRecords;
        cData->dxfDbColorObjectRetainedBytes += bytes;
        return;
    }

    if (cData->sourceFormat != dx_source_format::DWG
        || !cData->dwgReadOutcome.attempted
        || cData->dwgDbColorCaptureFailed)
        return;

    const auto reject = [this]() {
        cData->dwgDbColorCaptureFailed = true;
        cData->typedEntityCaptureFailed = true;
    };
    if (cData->importGeneration == 0u || data.handle == 0u
        || data.handle == DRW::NoHandle
        || data.rgb < -1 || data.rgb > 0x00FFFFFF
        || cData->dwgDbColorRetainedRecords
            >= DwgDbColorCaptureMaxRecords) {
        reject();
        return;
    }

    constexpr std::size_t maxDisplayNameBytes = 1024u * 1024u;
    if (data.name.size() > maxDisplayNameBytes
        || data.bookName.size() > maxDisplayNameBytes
        || data.name.size() > maxDisplayNameBytes - data.bookName.size()) {
        reject();
        return;
    }
    std::size_t typedObjectBytes = 0u;
    if (cData->dwgDbColorObjectRetainedRecords
            >= DwgDbColorCaptureMaxRecords
        || !estimateDbColorTypedBytes(data, typedObjectBytes)
        || cData->dwgDbColorObjectRetainedBytes
            > DwgDbColorCaptureMaxRetainedBytes
        || typedObjectBytes > DwgDbColorCaptureMaxRetainedBytes
            - cData->dwgDbColorObjectRetainedBytes) {
        reject();
        return;
    }
    const std::size_t displayNameBytes = data.name.size()
        + data.bookName.size()
        + (data.bookName.empty() ? 0u : 1u);
    constexpr std::size_t appearanceMapNodeOverhead = 4u * sizeof(void*);
    constexpr std::size_t appearanceBaseBytes =
        sizeof(std::pair<const dx_data::DwgDbColorKey,
                         dx_data::DwgDbColorAppearance>)
        + appearanceMapNodeOverhead;
    if (displayNameBytes > DwgDbColorCaptureMaxRetainedBytes
            - appearanceBaseBytes
        || cData->dwgDbColorRetainedBytes
            > DwgDbColorCaptureMaxRetainedBytes
        || appearanceBaseBytes + displayNameBytes
            > DwgDbColorCaptureMaxRetainedBytes
                - cData->dwgDbColorRetainedBytes) {
        reject();
        return;
    }

    const dx_data::DwgDbColorKey key{
        cData->importGeneration, data.handle};
    if (cData->dwgDbColors.find(key) != cData->dwgDbColors.end()
        || cData->dwgDbColorObjects.find(key)
            != cData->dwgDbColorObjects.end()) {
        reject();
        return;
    }

    std::shared_ptr<const DRW_DbColor> eedBaseline;
    std::size_t eedBaselineBytes = 0u;
    auto eedSource = cData->dwgDbColorEedSources.find(key);
    if (eedSource != cData->dwgDbColorEedSources.end()
        && !cData->dwgDbColorEedCaptureFailed) {
        constexpr std::size_t sharedOverhead = 2u * sizeof(void*);
        if (eedSource->second.typedBaseline
            || typedObjectBytes > DwgDbColorCaptureMaxRetainedBytes
                - sharedOverhead
            || cData->dwgDbColorEedRetainedBytes
                > DwgDbColorCaptureMaxRetainedBytes
            || typedObjectBytes + sharedOverhead
                > DwgDbColorCaptureMaxRetainedBytes
                    - cData->dwgDbColorEedRetainedBytes) {
            cData->dwgDbColorEedCaptureFailed = true;
        } else {
            try {
                eedBaseline = std::make_shared<const DRW_DbColor>(data);
                eedBaselineBytes = typedObjectBytes + sharedOverhead;
            } catch (...) {
                cData->dwgDbColorEedCaptureFailed = true;
            }
        }
    }

    dx_data::DwgDbColorAppearance appearance;
    appearance.rgb = data.rgb;
    try {
        if (!data.bookName.empty()) {
            appearance.displayName.reserve(displayNameBytes);
            appearance.displayName.append(data.bookName);
            appearance.displayName.push_back('$');
        }
        appearance.displayName.append(data.name);
    } catch (...) {
        reject();
        return;
    }

    const auto references = cData->dwgDbColorEntityReferences.equal_range(key);
    const std::size_t referenceCount = static_cast<std::size_t>(
        std::distance(references.first, references.second));
    struct Patch {
        DRW_Entity* entity{nullptr};
        std::int32_t rgb{-1};
        bool setRgb{false};
        bool setName{false};
        UTF8STRING displayName;
    };
    if (referenceCount > DwgDbColorPatchMaxRetainedBytes / sizeof(Patch)) {
        reject();
        return;
    }
    std::size_t patchBytes = referenceCount * sizeof(Patch);
    std::vector<Patch> patches;
    try {
        patches.reserve(referenceCount);
        for (auto reference = references.first;
             reference != references.second; ++reference) {
            DRW_Entity* entity = reference->second;
            if (entity == nullptr || !entity->hasDwgAcDbColorHandle()
                || entity->dwgAcDbColorHandle() != data.handle) {
                reject();
                return;
            }
            Patch patch;
            patch.entity = entity;
            patch.setRgb = appearance.rgb >= 0 && entity->color24 == -1;
            patch.rgb = appearance.rgb;
            patch.setName = !appearance.displayName.empty()
                && entity->colorName.empty();
            if (patch.setName) {
                if (appearance.displayName.size()
                    > DwgDbColorPatchMaxRetainedBytes - patchBytes) {
                    reject();
                    return;
                }
                patchBytes += appearance.displayName.size();
                patch.displayName = appearance.displayName;
            }
            if (patch.setRgb || patch.setName)
                patches.push_back(std::move(patch));
        }
    } catch (...) {
        reject();
        return;
    }

    bool objectInserted = false;
    try {
        const auto object = cData->dwgDbColorObjects.emplace(key, data);
        if (!object.second) {
            reject();
            return;
        }
        objectInserted = true;
        const auto inserted = cData->dwgDbColors.emplace(
            key, std::move(appearance));
        if (!inserted.second) {
            cData->dwgDbColorObjects.erase(key);
            reject();
            return;
        }
    } catch (...) {
        if (objectInserted)
            cData->dwgDbColorObjects.erase(key);
        reject();
        return;
    }

    if (eedBaseline) {
        eedSource->second.typedBaseline = std::move(eedBaseline);
        cData->dwgDbColorEedRetainedBytes += eedBaselineBytes;
    }

    for (Patch& patch : patches) {
        if (patch.setRgb)
            patch.entity->color24 = patch.rgb;
        if (patch.setName)
            patch.entity->colorName.swap(patch.displayName);
    }
    ++cData->dwgDbColorRetainedRecords;
    cData->dwgDbColorRetainedBytes += appearanceBaseBytes + displayNameBytes;
    ++cData->dwgDbColorObjectRetainedRecords;
    cData->dwgDbColorObjectRetainedBytes += typedObjectBytes;
}

bool dx_iface::hasUnchangedDwgDbColorEedDependencies(
        const dx_data& data) const noexcept {
    if (data.sourceFormat != dx_source_format::DWG
        || data.importGeneration == 0u || !data.dwgReadOutcome.attempted
        || !data.dwgReadOutcome.operationSucceeded
        || data.dwgReadOutcome.sourceVersion != data.sourceVersion
        || data.dwgDbColorCaptureFailed || data.dwgDbColorEedCaptureFailed
        || data.m_standardDwgObjectCaptureFailed
        || data.m_standardDwgNamesClosedThrough < data.importGeneration
        || data.appIds.size() > DwgDbColorCaptureMaxRecords
        || data.layers.size() > DwgDbColorCaptureMaxRecords)
        return false;
    try {
        std::map<std::uint32_t, const DRW_AppId*> apps;
        std::map<std::uint32_t, const DRW_Layer*> layers;
        std::map<std::string, const DRW_AppId*> appsByName;
        std::map<std::string, const DRW_Layer*> layersByName;
        std::size_t indexBytes = 0u;
        static constexpr std::size_t rowOverhead = 16u * sizeof(void*)
            + sizeof(std::uint32_t) + sizeof(std::string);
        const auto indexRows = [&indexBytes](
                const auto& rows, auto& byHandle, auto& byName) {
            for (const auto& row : rows) {
                // Live rows are caller-mutable; bound their normalized name
                // copies and both temporary indexes before allocating them.
                if (indexBytes > DwgDbColorCaptureMaxRetainedBytes
                    || rowOverhead > DwgDbColorCaptureMaxRetainedBytes - indexBytes
                    || row.name.size() > DwgDbColorCaptureMaxRetainedBytes
                        - indexBytes - rowOverhead)
                    return false;
                indexBytes += rowOverhead + row.name.size();
                const auto handle = byHandle.emplace(row.handle, &row);
                if (!handle.second)
                    handle.first->second = nullptr;
                std::string key;
                if (!dx_symbol_output::nameKey(row.name, key))
                    continue;
                const auto named = byName.emplace(std::move(key), &row);
                if (!named.second)
                    named.first->second = nullptr;
            }
            return true;
        };
        if (!indexRows(data.appIds, apps, appsByName)
            || !indexRows(data.layers, layers, layersByName))
            return false;
        const char* page = data.sourceVersion > DRW::AC1018 ? "UTF-16"
            : data.dwgReadOutcome.sourceCodePageFieldPresent
                && data.dwgReadOutcome.sourceCodePageRecognized
                ? dwgCodePageName(data.dwgReadOutcome.sourceCodePageId)
                : nullptr;
        if (page == nullptr)
            return false;
        const auto firstEvidence = data.dwgDbColorEedSources.lower_bound(
            {data.importGeneration, 0u});
        for (auto evidence = firstEvidence;
             evidence != data.dwgDbColorEedSources.end()
                 && evidence->first.first == data.importGeneration;
             ++evidence) {
            if (data.dwgDbColorObjects.count(evidence->first) != 1u)
                return false;
        }
        const auto sourceRecord = data.dwgDbColorObjects.lower_bound(
            {data.importGeneration, 0u});
        for (auto current = sourceRecord;
             current != data.dwgDbColorObjects.end()
                 && current->first.first == data.importGeneration;
             ++current) {
            const auto evidence = data.dwgDbColorEedSources.find(current->first);
            const auto raw = data.m_opaqueDwgSourceFrames.find(current->first);
            if (evidence == data.dwgDbColorEedSources.end()
                || raw == data.m_opaqueDwgSourceFrames.end()
                || evidence->second.version != data.sourceVersion
                || !evidence->second.typedBaseline
                || raw->second.m_version != data.sourceVersion
                || raw->second.m_handle != current->first.second
                || !raw->second.m_isCustomClass || raw->second.m_isEntity
                || !sameAsciiName(raw->second.m_className, "AcDbColor")
                || !sameAsciiName(raw->second.m_recordName, "DBCOLOR")
                || !raw->second.m_commonHandleDataValidated
                || !drwDwgCommonLinkEvidenceValidated(
                    raw->second.m_commonLinkEvidence))
                return false;
            const DRW_DbColor& baseline = *evidence->second.typedBaseline;
            const DRW_DbColor& live = current->second;
            if (live.handle != current->first.second
                || raw->second.m_parentHandle != baseline.parentHandle
                || raw->second.m_reactorHandles != baseline.reactorHandles
                || raw->second.m_xDictHandle != baseline.xDictHandle
                || raw->second.m_numReactors != baseline.reactorCount()
                || raw->second.m_xDictFlag != baseline.extensionDictionaryFlag()
                || !standardDwgCommonEqual(baseline, live, data.sourceVersion, true)
                || baseline.rgb != live.rgb || baseline.bookName != live.bookName
                || baseline.colorIndex != live.colorIndex
                || baseline.colorMethod != live.colorMethod
                || baseline.colorDwgFlags != live.colorDwgFlags
                || baseline.colorDwgIndex != live.colorDwgIndex
                || baseline.colorDwgMetadataPresent != live.colorDwgMetadataPresent
                || baseline.hasDxfColorIndex() != live.hasDxfColorIndex())
                return false;
            std::vector<std::uint8_t> indexed(baseline.extData.size(), 0u);
            for (const auto& reference : evidence->second.appIds) {
                if (reference.indexInExtData >= indexed.size()
                    || indexed[reference.indexInExtData] != 0u
                    || reference.handleRef == 0u
                    || reference.handleRef == DRW::NoHandle
                    || reference.useRawHandleRef || reference.rawHandleRef != 0u)
                    return false;
                const DRW_Variant* value = baseline.extData[reference.indexInExtData];
                const auto immutable = data.m_standardDwgAppIdSources.find(
                    {data.importGeneration, reference.handleRef});
                const auto row = apps.find(reference.handleRef);
                std::string nameKey;
                if (value == nullptr || value->code() != 1001
                    || value->type() != DRW_Variant::STRING || !value->content.s
                    || immutable == data.m_standardDwgAppIdSources.end()
                    || !immutable->second || row == apps.end() || !row->second
                    || !immutable->second->hasUnchangedDwgSourceName()
                    || !immutable->second->hasBoundDwgNameProfile(data.sourceVersion, page)
                    || immutable->second->dwgNameDecodeIssues() != 0u
                    || *value->content.s != immutable->second->name
                    || row->second->name != immutable->second->name
                    || !row->second->sameDwgNameSource(*immutable->second)
                    || !dx_symbol_output::nameKey(row->second->name, nameKey))
                    return false;
                const auto byName = appsByName.find(nameKey);
                if (byName == appsByName.end() || byName->second != row->second)
                    return false;
                indexed[reference.indexInExtData] = 1u;
            }
            for (const auto& reference : evidence->second.layers) {
                if (reference.indexInExtData >= indexed.size()
                    || indexed[reference.indexInExtData] != 0u
                    || reference.handleRef == 0u
                    || reference.handleRef == DRW::NoHandle
                    || reference.useRawHandleRef || reference.rawHandleRef != 0u)
                    return false;
                const DRW_Variant* value = baseline.extData[reference.indexInExtData];
                const auto immutable = data.m_standardDwgLayerSources.find(
                    {data.importGeneration, reference.handleRef});
                const auto row = layers.find(reference.handleRef);
                std::string nameKey;
                if (value == nullptr || value->code() != 1003
                    || value->type() != DRW_Variant::STRING || !value->content.s
                    || !value->isLayerRef()
                    || value->rawDwgLayerReference() != reference.handleRef
                    || immutable == data.m_standardDwgLayerSources.end()
                    || !immutable->second || row == layers.end() || !row->second
                    || !immutable->second->hasUnchangedDwgSourceName()
                    || !immutable->second->hasBoundDwgNameProfile(data.sourceVersion, page)
                    || immutable->second->dwgNameDecodeIssues() != 0u
                    || *value->content.s != immutable->second->name
                    || row->second->name != immutable->second->name
                    || !row->second->sameDwgNameSource(*immutable->second)
                    || !dx_symbol_output::nameKey(row->second->name, nameKey))
                    return false;
                const auto byName = layersByName.find(nameKey);
                if (byName == layersByName.end() || byName->second != row->second)
                    return false;
                indexed[reference.indexInExtData] = 2u;
            }
            for (std::size_t index = 0; index < baseline.extData.size(); ++index) {
                const DRW_Variant* value = baseline.extData[index];
                if (value == nullptr
                    || (value->code() == 1001 && indexed[index] != 1u)
                    || (value->code() == 1003 && indexed[index] != 2u))
                    return false;
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

void dx_iface::addGeoData(const DRW_GeoData& data) {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || !cData->dwgReadOutcome.attempted)
        return;
    if (cData->geoDataCaptureFailed)
        return;
    const auto reject = [this]() {
        cData->geoDataCaptureFailed = true;
    };
    if (cData->importGeneration == 0u || data.handle == 0u
        || data.handle == DRW::NoHandle
        || cData->geoDataRetainedRecords >= kMaxAdapterGeoDataRecords) {
        reject();
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateGeoDataTypedBytes(data, estimatedBytes)
        || cData->geoDataRetainedBytes > kMaxAdapterGeoDataRetainedBytes
        || estimatedBytes > kMaxAdapterGeoDataRetainedBytes
                                - cData->geoDataRetainedBytes) {
        reject();
        return;
    }
    const dx_data::GeoDataKey key{cData->importGeneration, data.handle};
    bool insertedSourceRole = false;
    try {
        const auto sourceRole = cData->m_dwgGeoDataSourceRoles.emplace(
            key, std::make_pair(data.m_version, data.m_hostBlockHandle));
        if (!sourceRole.second) {
            reject();
            return;
        }
        insertedSourceRole = true;
        const auto inserted = cData->geoDataObjects.emplace(key, data);
        if (!inserted.second) {
            cData->m_dwgGeoDataSourceRoles.erase(key);
            reject();
            return;
        }
        ++cData->geoDataRetainedRecords;
        cData->geoDataRetainedBytes += estimatedBytes;
    } catch (...) {
        if (insertedSourceRole)
            cData->m_dwgGeoDataSourceRoles.erase(key);
        reject();
    }
}

void dx_iface::addDimensionAssociation(
        const DRW_DimensionAssociation& data) {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || !cData->dwgReadOutcome.attempted
        || cData->dimensionAssociationCaptureFailed)
        return;
    const auto reject = [this]() {
        cData->dimensionAssociationCaptureFailed = true;
    };
    if (cData->importGeneration == 0u || data.handle == 0u
        || data.handle == DRW::NoHandle
        || cData->dimensionAssociationsRetainedRecords
            >= kMaxAdapterDimensionAssociationRecords) {
        reject();
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateDimensionAssociationTypedBytes(data, estimatedBytes)
        || cData->dimensionAssociationsRetainedBytes
            > kMaxAdapterDimensionAssociationRetainedBytes
        || estimatedBytes > kMaxAdapterDimensionAssociationRetainedBytes
                - cData->dimensionAssociationsRetainedBytes) {
        reject();
        return;
    }

    const dx_data::DimensionAssociationKey key{
        cData->importGeneration, data.handle};
    try {
        const auto inserted = cData->dwgDimensionAssociations.emplace(key, data);
        if (!inserted.second) {
            reject();
            return;
        }
        ++cData->dimensionAssociationsRetainedRecords;
        cData->dimensionAssociationsRetainedBytes += estimatedBytes;
    } catch (...) {
        reject();
    }
}

void dx_iface::addRasterVariables(const DRW_RasterVariables& data) {
    if (cData == nullptr)
        return;
    const bool isDxf = cData->sourceFormat == dx_source_format::DXF;
    if (isDxf) {
        if (cData->importGeneration == 0u || data.handle == 0u
            || data.handle == DRW::NoHandle
            || cData->dxfRasterVariablesCaptureFailed
            || cData->dxfRasterVariablesRetainedRecords
                >= kMaxAdapterRasterVariablesRecords) {
            cData->dxfRasterVariablesCaptureFailed = true;
            return;
        }
        std::size_t bytes = 0u;
        if (!estimateRasterVariablesTypedBytes(data, bytes)
            || cData->dxfRasterVariablesRetainedBytes
                > kMaxAdapterRasterVariablesRetainedBytes
            || bytes > kMaxAdapterRasterVariablesRetainedBytes
                - cData->dxfRasterVariablesRetainedBytes) {
            cData->dxfRasterVariablesCaptureFailed = true;
            return;
        }
        const dx_data::RasterVariablesKey key{
            cData->importGeneration, data.handle};
        try {
            if (!cData->dxfRasterVariables.emplace(key, data).second) {
                cData->dxfRasterVariablesCaptureFailed = true;
                return;
            }
        } catch (...) {
            cData->dxfRasterVariablesCaptureFailed = true;
            return;
        }
        ++cData->dxfRasterVariablesRetainedRecords;
        cData->dxfRasterVariablesRetainedBytes += bytes;
        return;
    }
    if (cData->sourceFormat != dx_source_format::DWG
        || !cData->dwgReadOutcome.attempted
        || cData->rasterVariablesCaptureFailed)
        return;
    const auto reject = [this]() {
        cData->rasterVariablesCaptureFailed = true;
    };
    if (cData->importGeneration == 0u || data.handle == 0u
        || data.handle == DRW::NoHandle
        || cData->rasterVariablesRetainedRecords
            >= kMaxAdapterRasterVariablesRecords) {
        reject();
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateRasterVariablesTypedBytes(data, estimatedBytes)
        || cData->rasterVariablesRetainedBytes
            > kMaxAdapterRasterVariablesRetainedBytes
        || estimatedBytes > kMaxAdapterRasterVariablesRetainedBytes
                - cData->rasterVariablesRetainedBytes) {
        reject();
        return;
    }

    const dx_data::RasterVariablesKey key{
        cData->importGeneration, data.handle};
    try {
        const auto inserted = cData->dwgRasterVariables.emplace(key, data);
        if (!inserted.second) {
            reject();
            return;
        }
        ++cData->rasterVariablesRetainedRecords;
        cData->rasterVariablesRetainedBytes += estimatedBytes;
    } catch (...) {
        reject();
    }
}

void dx_iface::addWipeoutVariables(const DRW_WipeoutVariables& data) {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || !cData->dwgReadOutcome.attempted
        || cData->wipeoutVariablesCaptureFailed)
        return;
    const auto reject = [this]() {
        cData->wipeoutVariablesCaptureFailed = true;
    };
    if (cData->importGeneration == 0u || data.handle == 0u
        || data.handle == DRW::NoHandle
        || cData->wipeoutVariablesRetainedRecords
            >= kMaxAdapterWipeoutVariablesRecords) {
        reject();
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateWipeoutVariablesTypedBytes(data, estimatedBytes)
        || cData->wipeoutVariablesRetainedBytes
            > kMaxAdapterWipeoutVariablesRetainedBytes
        || estimatedBytes > kMaxAdapterWipeoutVariablesRetainedBytes
                - cData->wipeoutVariablesRetainedBytes) {
        reject();
        return;
    }

    const dx_data::WipeoutVariablesKey key{
        cData->importGeneration, data.handle};
    try {
        const auto inserted = cData->dwgWipeoutVariables.emplace(key, data);
        if (!inserted.second) {
            reject();
            return;
        }
        ++cData->wipeoutVariablesRetainedRecords;
        cData->wipeoutVariablesRetainedBytes += estimatedBytes;
    } catch (...) {
        reject();
    }
}

void dx_iface::addBackground(const DRW_Background& data) {
    if (cData == nullptr)
        return;
    retainBackgroundSunTyped(cData, cData->backgrounds, data,
        [](const DRW_Background& value, std::size_t& retainedBytes) {
            return estimateBackgroundTypedBytes(value, retainedBytes);
        });
}

void dx_iface::addSun(const DRW_Sun& data) {
    if (cData == nullptr)
        return;
    retainBackgroundSunTyped(cData, cData->suns, data,
        [](const DRW_Sun& value, std::size_t& retainedBytes) {
            return estimateSunTypedBytes(value, retainedBytes);
        });
}

void dx_iface::addVisualStyle(const DRW_VisualStyle& data) {
    observeRenderingInput(&data,nullptr);
    retainVisualStyleTyped(cData, data);
}

void dx_iface::addField(const DRW_Field& data) {
    retainTableResource(dx_tableResourceFamily::Field,data);
    observeResourceOrigin(&data,nullptr);
    constexpr std::size_t listNodeLinkBytes = 2u * sizeof(void*);
    if (cData == nullptr || cData->fieldCarrierTypedCaptureFailed)
        return;
    dx_fieldCarrierImportReceipt& receipt = cData->fieldCarrierImport;
    const bool trackedImport = cData->sourceFormat == dx_source_format::DXF
        && cData->importGeneration != 0u
        && receipt.generation == cData->importGeneration;
    const auto reject = [&](bool resourceLimit) {
        cData->fieldCarrierTypedCaptureFailed = true;
        if (trackedImport || cData->sourceFormat == dx_source_format::DXF) {
            receipt.typedResourceLimitExceeded =
                receipt.typedResourceLimitExceeded || resourceLimit;
            receipt.typedCaptureFailed =
                receipt.typedCaptureFailed || !resourceLimit;
        }
    };
    if (cData->sourceFormat == dx_source_format::DXF
        && cData->importGeneration != 0u && !trackedImport) {
        reject(false);
        return;
    }
    if (cData->fieldCarrierTypedRetainedRecords
            >= kMaxAdapterFieldTypedRecords
        || (trackedImport
            && receipt.typedCallbacks >= kMaxAdapterFieldTypedRecords)) {
        reject(true);
        return;
    }

    std::size_t estimatedBytes = 0u;
    std::size_t itemCount = 0u;
    if (!estimateFieldTypedBytes(data, estimatedBytes, itemCount)
        || estimatedBytes > kMaxAdapterFieldTypedRetainedBytes
                                - listNodeLinkBytes) {
        reject(true);
        return;
    }
    estimatedBytes += listNodeLinkBytes;
    if (cData->fieldCarrierTypedItemCount
            > kMaxAdapterFieldTypedItems
        || itemCount > kMaxAdapterFieldTypedItems
                            - cData->fieldCarrierTypedItemCount
        || cData->fieldCarrierTypedRetainedBytes
            > kMaxAdapterFieldTypedRetainedBytes
        || estimatedBytes > kMaxAdapterFieldTypedRetainedBytes
                                - cData->fieldCarrierTypedRetainedBytes
        || (trackedImport
            && (receipt.typedItemCount > kMaxAdapterFieldTypedItems
                || itemCount > kMaxAdapterFieldTypedItems
                                  - receipt.typedItemCount
                || receipt.typedRetainedBytes
                    > kMaxAdapterFieldTypedRetainedBytes
                || estimatedBytes > kMaxAdapterFieldTypedRetainedBytes
                                      - receipt.typedRetainedBytes))) {
        reject(true);
        return;
    }

    try {
        cData->fields.push_back(data);
        ++cData->fieldCarrierTypedRetainedRecords;
        cData->fieldCarrierTypedItemCount += itemCount;
        cData->fieldCarrierTypedRetainedBytes += estimatedBytes;
        if (trackedImport) {
            ++receipt.typedCallbacks;
            receipt.typedItemCount += itemCount;
            receipt.typedRetainedBytes += estimatedBytes;
        }
    } catch (...) {
        reject(false);
    }
}

void dx_iface::addFieldList(const DRW_FieldList& data) {
    constexpr std::size_t listNodeLinkBytes = 2u * sizeof(void*);
    if (cData == nullptr || cData->fieldCarrierTypedCaptureFailed)
        return;
    dx_fieldCarrierImportReceipt& receipt = cData->fieldCarrierImport;
    const bool trackedImport = cData->sourceFormat == dx_source_format::DXF
        && cData->importGeneration != 0u
        && receipt.generation == cData->importGeneration;
    const auto reject = [&](bool resourceLimit) {
        cData->fieldCarrierTypedCaptureFailed = true;
        if (trackedImport || cData->sourceFormat == dx_source_format::DXF) {
            receipt.typedResourceLimitExceeded =
                receipt.typedResourceLimitExceeded || resourceLimit;
            receipt.typedCaptureFailed =
                receipt.typedCaptureFailed || !resourceLimit;
        }
    };
    if (cData->sourceFormat == dx_source_format::DXF
        && cData->importGeneration != 0u && !trackedImport) {
        reject(false);
        return;
    }
    if (cData->fieldCarrierTypedRetainedRecords
            >= kMaxAdapterFieldTypedRecords
        || (trackedImport
            && receipt.typedCallbacks >= kMaxAdapterFieldTypedRecords)) {
        reject(true);
        return;
    }

    std::size_t estimatedBytes = 0u;
    std::size_t itemCount = 0u;
    if (!estimateFieldListTypedBytes(data, estimatedBytes, itemCount)
        || estimatedBytes > kMaxAdapterFieldTypedRetainedBytes
                                - listNodeLinkBytes) {
        reject(true);
        return;
    }
    estimatedBytes += listNodeLinkBytes;
    if (cData->fieldCarrierTypedItemCount
            > kMaxAdapterFieldTypedItems
        || itemCount > kMaxAdapterFieldTypedItems
                            - cData->fieldCarrierTypedItemCount
        || cData->fieldCarrierTypedRetainedBytes
            > kMaxAdapterFieldTypedRetainedBytes
        || estimatedBytes > kMaxAdapterFieldTypedRetainedBytes
                                - cData->fieldCarrierTypedRetainedBytes
        || (trackedImport
            && (receipt.typedItemCount > kMaxAdapterFieldTypedItems
                || itemCount > kMaxAdapterFieldTypedItems
                                  - receipt.typedItemCount
                || receipt.typedRetainedBytes
                    > kMaxAdapterFieldTypedRetainedBytes
                || estimatedBytes > kMaxAdapterFieldTypedRetainedBytes
                                      - receipt.typedRetainedBytes))) {
        reject(true);
        return;
    }

    try {
        cData->fieldLists.push_back(data);
        ++cData->fieldCarrierTypedRetainedRecords;
        cData->fieldCarrierTypedItemCount += itemCount;
        cData->fieldCarrierTypedRetainedBytes += estimatedBytes;
        if (trackedImport) {
            ++receipt.typedCallbacks;
            receipt.typedItemCount += itemCount;
            receipt.typedRetainedBytes += estimatedBytes;
        }
    } catch (...) {
        reject(false);
    }
}

void dx_iface::addProxyObject(const DRW_ProxyObject& data) {
    if (cData == nullptr || cData->proxyObjectCaptureFailed)
        return;
    if (cData->proxyObjects.size() >= kMaxAdapterProxyObjectRecords) {
        cData->proxyObjectCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0;
    if (!estimateProxyObjectTypedBytes(data, estimatedBytes)
        || cData->proxyObjectRetainedBytes
            > kMaxAdapterProxyObjectRetainedBytes
        || estimatedBytes > kMaxAdapterProxyObjectRetainedBytes
                               - cData->proxyObjectRetainedBytes) {
        cData->proxyObjectCaptureFailed = true;
        return;
    }
    try {
        cData->proxyObjects.push_back(data);
        cData->proxyObjectRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->proxyObjectCaptureFailed = true;
    }
}

void dx_iface::addRawDxfSection(const DRW_RawDxfSection& section) {
    if (cData == nullptr)
        return;
    const bool protectAcdsSource = cData->sourceFormat == dx_source_format::DXF
        && cData->dxfReadOutcome.attempted
        && sameAsciiName(section.m_name, "ACDSDATA");
    if (m_tableSourceReadData == cData && cData->dxfReadOutcome.attempted) {
        const auto* codec = cData->m_tableDxfSource.entitiesReadInput;
        const auto* expected = codec ? codec->dxfActiveAcdsSource() : nullptr;
        if ((expected != nullptr || sameAsciiName(section.m_name,"ACDSDATA"))
            && (expected == nullptr || expected != &section)) {
            cData->m_acdsRawDxfSectionCaptureFailed = true;
            cData->rawDxfSectionCaptureFailed = true;
            return;
        }
    }
    const auto reject = [this, protectAcdsSource]() noexcept {
        cData->rawDxfSectionCaptureFailed = true;
        if (protectAcdsSource)
            cData->m_acdsRawDxfSectionCaptureFailed = true;
    };
    if (cData->rawDxfSectionCaptureFailed) {
        reject();
        return;
    }
    if (protectAcdsSource && cData->importGeneration == 0u) {
        reject();
        return;
    }
    const std::size_t owners = protectAcdsSource ? 2u : 1u;
    if (cData->rawDxfSectionRetainedRecords
            >= RawDxfSectionCaptureMaxRecords
        || cData->rawDxfSectionRetainedGroups
            > RawDxfSectionCaptureMaxGroups
        || section.m_groups.size() > RawDxfSectionCaptureMaxGroups / owners
        || section.m_groups.size() * owners > RawDxfSectionCaptureMaxGroups
                - cData->rawDxfSectionRetainedGroups) {
        reject();
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateRawDxfSectionBytes(section, estimatedBytes)) {
        reject();
        return;
    }
    const std::size_t baselineBytes = estimatedBytes;
    if ((protectAcdsSource
            && (!addAssociativeRetainedBytes(baselineBytes, estimatedBytes)
                || !addAssociativeRetainedBytes(
                    sizeof(dx_data::AcdsRawDxfSectionBaseline) - sizeof(DRW_RawDxfSection)
                        + 2u * sizeof(void*), estimatedBytes)))
        || cData->rawDxfSectionRetainedBytes
            > RawDxfSectionCaptureMaxRetainedBytes
        || estimatedBytes > RawDxfSectionCaptureMaxRetainedBytes
                               - cData->rawDxfSectionRetainedBytes) {
        reject();
        return;
    }

    try {
        if (protectAcdsSource)
            cData->m_acdsRawDxfSectionBaselines.push_back({
                cData->importGeneration, cData->rawDxfSections.size(), section});
        try {
            cData->rawDxfSections.push_back(section);
        } catch (...) {
            if (protectAcdsSource)
                cData->m_acdsRawDxfSectionBaselines.pop_back();
            throw;
        }
        ++cData->rawDxfSectionRetainedRecords;
        cData->rawDxfSectionRetainedGroups += section.m_groups.size() * owners;
        cData->rawDxfSectionRetainedBytes += estimatedBytes;
    } catch (...) {
        reject();
    }
}
