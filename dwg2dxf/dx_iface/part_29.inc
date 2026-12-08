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
void dx_iface::addRawDxfObject(const DRW_RawDxfObject& data) {
    if (cData == nullptr)
        return;
    if (data.name == "SUNSTUDY") {
        std::size_t bytes = 0u;
        if (cData->sunStudyCaptureFailed || cData->importGeneration == 0u
            || (cData->m_sunStudyRawGeneration != 0u
                && cData->m_sunStudyRawGeneration != cData->importGeneration)
            || cData->rawSunStudies.size() >= SunStudyCaptureMaxRecords
            || !estimateRawDxfObjectListNodeBytes(data, bytes)
            || bytes > SunStudyCaptureMaxRetainedBytes / 2u
            || cData->sunStudyRetainedBytes > SunStudyCaptureMaxRetainedBytes
            || bytes * 2u > SunStudyCaptureMaxRetainedBytes - cData->sunStudyRetainedBytes) {
            cData->sunStudyCaptureFailed = true;
            return;
        }
        try {
            cData->rawSunStudies.push_back(data);
            try { cData->m_sunStudyRawBaselines.push_back(data); }
            catch (...) { cData->rawSunStudies.pop_back(); throw; }
            cData->m_sunStudyRawGeneration = cData->importGeneration;
            cData->sunStudyRetainedBytes += bytes * 2u;
        } catch (...) { cData->sunStudyCaptureFailed = true; }
        return;
    }
    const std::string_view normalizedName(data.name);
    if (asciiIdentifierEquals(normalizedName, "DBCOLOR")
        && cData->sourceFormat == dx_source_format::DXF) {
        if (cData->dxfDbColorRawCaptureFailed
            || cData->importGeneration == 0u
            || cData->dxfDbColorRawRetainedRecords
                >= kMaxAdapterDbColorRawRecords
            || cData->dxfDbColorRawRetainedGroups
                > kMaxAdapterDbColorRawGroups
            || data.groups.size() > kMaxAdapterDbColorRawGroups
                - cData->dxfDbColorRawRetainedGroups) {
            cData->dxfDbColorRawCaptureFailed = true;
            return;
        }
        std::size_t estimatedBytes = 0u;
        if (!estimateRawDxfObjectListNodeBytes(data, estimatedBytes)
            || cData->dxfDbColorRawRetainedBytes
                > kMaxAdapterDbColorRawRetainedBytes
            || cData->dxfDbColorRawRetainedBytes
                > kMaxAdapterDbColorRawRetainedBytes
                    - 8u * sizeof(void*)
            || estimatedBytes
                > (kMaxAdapterDbColorRawRetainedBytes
                   - cData->dxfDbColorRawRetainedBytes
                   - 8u * sizeof(void*)) / 2u) {
            cData->dxfDbColorRawCaptureFailed = true;
            return;
        }
        const dx_data::DwgDbColorKey key{
            cData->importGeneration, data.handle};
        bool rawInserted = false;
        try {
            if (cData->dxfDbColorRawObjects.count(key) != 0u
                || cData->m_dxfDbColorRawBaselines.count(key) != 0u) {
                cData->dxfDbColorRawCaptureFailed = true;
                return;
            }
            rawInserted = cData->dxfDbColorRawObjects.emplace(
                key, data).second;
            if (!rawInserted
                || !cData->m_dxfDbColorRawBaselines.emplace(
                    key, data).second) {
                if (rawInserted)
                    cData->dxfDbColorRawObjects.erase(key);
                cData->dxfDbColorRawCaptureFailed = true;
                return;
            }
            ++cData->dxfDbColorRawRetainedRecords;
            cData->dxfDbColorRawRetainedGroups += data.groups.size();
            cData->dxfDbColorRawRetainedBytes +=
                2u * estimatedBytes + 8u * sizeof(void*);
        } catch (...) {
            cData->dxfDbColorRawObjects.erase(key);
            cData->m_dxfDbColorRawBaselines.erase(key);
            cData->dxfDbColorRawCaptureFailed = true;
        }
        return;
    }
    retainTableResourceSource(data);
    observeResourceOrigin(nullptr,&data);
    observePlotStyleSource(nullptr,&data);
    observeRenderingInput(nullptr,&data);
    if (retainTableSourceRaw(data)) return;
    const bool sectionManagerRecord =
        asciiIdentifierEquals(normalizedName, "SECTIONMANAGER");
    const bool sectionSettingsRecord =
        asciiIdentifierEquals(normalizedName, "SECTIONSETTINGS")
        || asciiIdentifierEquals(normalizedName, "ACDBSECTIONSETTINGS")
        || asciiIdentifierEquals(normalizedName, "SECTION_SETTINGS");
    if (sectionManagerRecord || sectionSettingsRecord) {
        if (cData->rawSectionRecordsCaptureFailed)
            return;
        std::size_t estimatedBytes = 0u;
        if (cData->rawSectionRecords.size()
                >= SectionCaptureMaxRecords
            || cData->rawSectionRecordsRetainedGroups
                > SectionRawCaptureMaxGroups
            || data.groups.size() > SectionRawCaptureMaxGroups
                - cData->rawSectionRecordsRetainedGroups
            || !estimateRawDxfObjectListNodeBytes(data, estimatedBytes)
            || estimatedBytes > SectionRawCaptureMaxRetainedBytes / 2u
            || cData->rawSectionRecordsRetainedBytes
                > SectionRawCaptureMaxRetainedBytes
            || estimatedBytes * 2u > SectionRawCaptureMaxRetainedBytes
                - cData->rawSectionRecordsRetainedBytes) {
            cData->rawSectionRecordsCaptureFailed = true;
            return;
        }
        try {
            cData->rawSectionRecords.push_back(data);
            try {
                cData->m_rawSectionRecordBaselines.push_back(data);
            } catch (...) {
                cData->rawSectionRecords.pop_back();
                throw;
            }
            cData->rawSectionRecordsRetainedGroups += data.groups.size();
            cData->rawSectionRecordsRetainedBytes += estimatedBytes * 2u;
        } catch (...) {
            cData->rawSectionRecordsCaptureFailed = true;
        }
        return;
    }
    if (data.name.rfind("ACSH_", 0u) == 0u || data.name == "ACAD_EVALUATION_GRAPH") {
        auto& receipt = cData->acdsHistoryDxfImport;
        if (data.name.rfind("ACSH_", 0u) == 0u && receipt.historyCallbacks < kMaxAcdsDxfHistoryRecords)
            ++receipt.historyCallbacks;
        if (receipt.failed) return;
        std::size_t bytes = 0u;
        if (cData->sourceFormat != dx_source_format::DXF
            || receipt.generation != cData->importGeneration
            || receipt.callbacks >= kMaxAcdsDxfHistoryRecords
            || receipt.groups > kMaxAcdsDxfHistoryGroups
            || data.groups.size() > kMaxAcdsDxfHistoryGroups - receipt.groups
            || !estimateRawDxfObjectBytes(data, bytes)
            || receipt.bytes > DRW::kMaxDxfBinaryPayloadBytes
            || bytes > DRW::kMaxDxfBinaryPayloadBytes - receipt.bytes) {
            receipt.failed = true; return;
        }
        try {
            cData->rawAcdsHistoryObjects.push_back(data);
            ++receipt.callbacks; receipt.groups += data.groups.size(); receipt.bytes += bytes;
        } catch (...) { receipt.failed = true; }
        return;
    }
    if (data.name == "ACAD_PROXY_OBJECT") {
        if (cData->proxyObjectCaptureFailed)
            return;
        if (cData->rawProxyObjects.size() >= kMaxAdapterProxyObjectRecords) {
            cData->proxyObjectCaptureFailed = true;
            return;
        }
        std::size_t estimatedBytes = 0;
        if (!estimateRawDxfObjectListNodeBytes(data, estimatedBytes)
            || cData->proxyObjectRetainedBytes
                > kMaxAdapterProxyObjectRetainedBytes
            || estimatedBytes > kMaxAdapterProxyObjectRetainedBytes
                                   - cData->proxyObjectRetainedBytes) {
            cData->proxyObjectCaptureFailed = true;
            return;
        }
        try {
            cData->rawProxyObjects.push_back(data);
            cData->proxyObjectRetainedBytes += estimatedBytes;
        } catch (...) {
            cData->proxyObjectCaptureFailed = true;
        }
        return;
    }
    if (isDynamicBlockDxfRecordName(normalizedName)) {
        const auto reject = [this]() {
            cData->rawDynamicBlockCaptureFailed = true;
            cData->dynamicBlockCaptureFailed = true;
        };
        if (cData->rawDynamicBlockCaptureFailed)
            return;
        std::size_t estimatedBytes = 0u;
        if (cData->sourceFormat != dx_source_format::DXF
            || cData->rawDynamicBlockObjects.size()
                >= kMaxAdapterDynamicBlockRecords
            || cData->rawDynamicBlockRawGroups
                > kMaxAdapterDynamicBlockRawGroups
            || data.groups.size() > kMaxAdapterDynamicBlockRawGroups
                                      - cData->rawDynamicBlockRawGroups
            || !estimateRawDxfObjectListNodeBytes(data, estimatedBytes)
            || cData->rawDynamicBlockRetainedBytes
                > kMaxAdapterDynamicBlockRetainedBytes
            || estimatedBytes > kMaxAdapterDynamicBlockRetainedBytes
                                   - cData->rawDynamicBlockRetainedBytes) {
            reject();
            return;
        }
        try {
            cData->rawDynamicBlockObjects.push_back(data);
            ++cData->rawDynamicBlockRetainedRecords;
            cData->rawDynamicBlockRawGroups += data.groups.size();
            cData->rawDynamicBlockRetainedBytes += estimatedBytes;
        } catch (...) {
            reject();
        }
        return;
    }
    if (data.name == "VISUALSTYLE") {
        dx_visualStyleImportReceipt& receipt = cData->visualStyleImport;
        const bool trackedDxfImport =
            cData->sourceFormat == dx_source_format::DXF;
        if (cData->rawVisualStyleCaptureFailed) {
            if (trackedDxfImport)
                receipt.captureFailed = true;
            return;
        }
        if (trackedDxfImport
            && receipt.generation != cData->importGeneration) {
            cData->rawVisualStyleCaptureFailed = true;
            receipt.captureFailed = true;
            return;
        }
        const auto reject = [&](bool resourceLimit) {
            cData->rawVisualStyleCaptureFailed = true;
            if (trackedDxfImport) {
                receipt.resourceLimitExceeded = resourceLimit;
                receipt.captureFailed = !resourceLimit;
            }
        };
        if (cData->rawVisualStyleRetainedRecords
                >= kMaxAdapterRawVisualStyleRecords
            || cData->rawVisualStyleRawGroups
                > kMaxAdapterRawVisualStyleRawGroups
            || data.groups.size() > kMaxAdapterRawVisualStyleRawGroups
                                      - cData->rawVisualStyleRawGroups) {
            reject(true);
            return;
        }
        std::size_t estimatedBytes = 0;
        if (!estimateRawDxfObjectListNodeBytes(data, estimatedBytes)) {
            reject(true);
            return;
        }
        if (cData->rawVisualStyleRetainedBytes
                > kMaxAdapterRawVisualStyleRetainedBytes
            || estimatedBytes > kMaxAdapterRawVisualStyleRetainedBytes
                                   - cData->rawVisualStyleRetainedBytes) {
            reject(true);
            return;
        }
        try {
            cData->rawVisualStyleObjects.push_back(data);
            ++cData->rawVisualStyleRetainedRecords;
            cData->rawVisualStyleRawGroups += data.groups.size();
            cData->rawVisualStyleRetainedBytes += estimatedBytes;
            if (trackedDxfImport) {
                receipt.rawGroupCount += data.groups.size();
                receipt.rawRetainedBytes += estimatedBytes;
            }
        } catch (...) {
            reject(false);
        }
        return;
    }

    if (asciiIdentifierEquals(normalizedName, "SPATIAL_FILTER")) {
        dx_spatialFilterImportReceipt& receipt =
            cData->spatialFilterImport;
        if (receipt.generation != cData->importGeneration
            || cData->sourceFormat != dx_source_format::DXF)
            receipt.captureFailed = true;
        if (receipt.rawCallbacks >= kMaxAdapterSpatialFilterRecords) {
            receipt.resourceLimitExceeded = true;
            return;
        }
        ++receipt.rawCallbacks;
        if (receipt.rawGroupCount > kMaxAdapterSpatialFilterRawGroups
            || data.groups.size()
                > kMaxAdapterSpatialFilterRawGroups - receipt.rawGroupCount) {
            receipt.resourceLimitExceeded = true;
            return;
        }
        receipt.rawGroupCount += data.groups.size();
        if (receipt.resourceLimitExceeded || receipt.captureFailed)
            return;
        std::size_t estimatedBytes = 0;
        if (!estimateRawDxfObjectBytes(data, estimatedBytes)
            || receipt.retainedBytes > kMaxAdapterSpatialFilterRetainedBytes
            || estimatedBytes > kMaxAdapterSpatialFilterRetainedBytes
                                   - receipt.retainedBytes) {
            receipt.resourceLimitExceeded = true;
            return;
        }
        try {
            cData->rawSpatialFilterObjects.push_back(data);
            receipt.retainedBytes += estimatedBytes;
        } catch (...) {
            receipt.captureFailed = true;
        }
        return;
    }
    if (isAssociativeDxfName(normalizedName)
        && cData->sourceFormat == dx_source_format::DXF) {
        dx_associativeDxfImportReceipt& receipt =
            cData->associativeDxfImport;
        if (receipt.generation != cData->importGeneration)
            receipt.captureFailed = true;
        incrementAssociativeCallbackCount(receipt.rawCallbacks, receipt);
        if (data.groups.size()
            > kMaxAssociativeDxfRawGroups - receipt.rawGroupCount) {
            receipt.resourceLimitExceeded = true;
        } else {
            receipt.rawGroupCount += data.groups.size();
        }
        if (!receipt.resourceLimitExceeded && !receipt.captureFailed) {
            std::size_t estimatedBytes = 0;
            if (!estimateRawDxfObjectBytes(data, estimatedBytes)
                || receipt.retainedBytes > kMaxAssociativeDxfRetainedBytes
                || estimatedBytes > kMaxAssociativeDxfRetainedBytes
                                       - receipt.retainedBytes) {
                receipt.resourceLimitExceeded = true;
            } else {
                try {
                    cData->rawAssociativeObjects.push_back(data);
                    receipt.retainedBytes += estimatedBytes;
                } catch (...) {
                    receipt.captureFailed = true;
                }
            }
        }
        return;
    }
    if (asciiIdentifierEquals(normalizedName, "DICTIONARYWDFLT")
        || asciiIdentifierEquals(normalizedName, "ACDBDICTIONARYWDFLT")
        || asciiIdentifierEquals(normalizedName, "ACDBPLACEHOLDER")) {
        dx_dictionaryDefaultImportReceipt& receipt =
            cData->dictionaryDefaultImport;
        const bool trackedImport =
            cData->sourceFormat == dx_source_format::DXF
            && receipt.generation == cData->importGeneration;
        const auto reject = [&](bool resourceLimit) {
            cData->rawDictionaryDefaultCaptureFailed = true;
            if (trackedImport) {
                receipt.resourceLimitExceeded =
                    receipt.resourceLimitExceeded || resourceLimit;
                receipt.captureFailed = receipt.captureFailed || !resourceLimit;
            }
        };
        if (!trackedImport) {
            reject(false);
            return;
        }
        if (cData->rawDictionaryDefaultCaptureFailed) {
            receipt.captureFailed = true;
            return;
        }
        if (receipt.rawCallbacks >= kMaxAdapterDictionaryDefaultRawRecords
            || cData->rawDictionaryDefaultRetainedRecords
                >= kMaxAdapterDictionaryDefaultRawRecords) {
            reject(true);
            return;
        }
        ++receipt.rawCallbacks;
        if (cData->rawDictionaryDefaultRawGroups
                > kMaxAdapterDictionaryDefaultRawGroups
            || data.groups.size() > kMaxAdapterDictionaryDefaultRawGroups
                                      - cData->rawDictionaryDefaultRawGroups) {
            reject(true);
            return;
        }
        std::size_t estimatedBytes = 0;
        if (!estimateRawDxfObjectListNodeBytes(data, estimatedBytes)
            || cData->rawDictionaryDefaultRetainedBytes
                > kMaxAdapterDictionaryDefaultRawRetainedBytes
            || estimatedBytes
                > kMaxAdapterDictionaryDefaultRawRetainedBytes
                    - cData->rawDictionaryDefaultRetainedBytes) {
            reject(true);
            return;
        }
        try {
            if (asciiIdentifierEquals(normalizedName, "DICTIONARYWDFLT")
                || asciiIdentifierEquals(normalizedName,
                                         "ACDBDICTIONARYWDFLT"))
                cData->rawDictionaryWithDefaults.push_back(data);
            else
                cData->rawPlaceholders.push_back(data);
            ++cData->rawDictionaryDefaultRetainedRecords;
            cData->rawDictionaryDefaultRawGroups += data.groups.size();
            cData->rawDictionaryDefaultRetainedBytes += estimatedBytes;
            receipt.rawGroupCount += data.groups.size();
            receipt.retainedBytes += estimatedBytes;
        } catch (...) {
            reject(false);
        }
        return;
    }
    if (asciiIdentifierEquals(normalizedName, "MATERIAL")) {
        dx_materialImportReceipt& receipt = cData->materialImport;
        if(receipt.captureFailed||receipt.resourceLimitExceeded)return;
        if (receipt.generation != cData->importGeneration
            || cData->sourceFormat != dx_source_format::DXF) {
            receipt.captureFailed = true;
            return;
        }
        if (receipt.rawCallbacks >= kMaxAdapterMaterialRecords) {
            receipt.resourceLimitExceeded = true;
            return;
        }
        ++receipt.rawCallbacks;
        if (receipt.rawGroupCount > kMaxAdapterMaterialRawGroups
            || data.groups.size()
            > kMaxAdapterMaterialRawGroups - receipt.rawGroupCount) {
            receipt.resourceLimitExceeded = true;
            return;
        }
        receipt.rawGroupCount += data.groups.size();
        std::size_t estimatedBytes = 0;
        if (!estimateRawDxfObjectListNodeBytes(data, estimatedBytes)
            || receipt.retainedBytes > kMaxAdapterMaterialRetainedBytes
            || kMaxAdapterMaterialRetainedBytes-receipt.retainedBytes < 8u*sizeof(void*)
            || estimatedBytes > (kMaxAdapterMaterialRetainedBytes
                                   - receipt.retainedBytes-8u*sizeof(void*)) / 2u
            || cData->m_materialRawRetainedBytes > kMaxAdapterMaterialRetainedBytes
            || kMaxAdapterMaterialRetainedBytes-cData->m_materialRawRetainedBytes < 8u*sizeof(void*)
            || estimatedBytes > (kMaxAdapterMaterialRetainedBytes
                                   - cData->m_materialRawRetainedBytes-8u*sizeof(void*)) / 2u) {
            receipt.resourceLimitExceeded = true;
            return;
        }
        try {
            bool inserted=false;
            if(cData->importGeneration==1u&&!cData->m_materialBodyBaselines.count(data.handle))
                inserted=cData->m_materialBodyBaselines.emplace(data.handle,
                    std::make_shared<const DRW_RawDxfObject>(data)).second;
            try {cData->rawMaterialObjects.push_back(data);}
            catch (...) {if(inserted)cData->m_materialBodyBaselines.erase(data.handle);throw;}
            receipt.retainedBytes += 2u*estimatedBytes+8u*sizeof(void*);
            cData->m_materialRawRetainedBytes += 2u*estimatedBytes+8u*sizeof(void*);
        } catch (...) {
            receipt.captureFailed = true;
        }
        return;
    }
    if (asciiIdentifierEquals(normalizedName, "DETAILVIEWSTYLE")
        || asciiIdentifierEquals(normalizedName, "ACDBDETAILVIEWSTYLE")
        || asciiIdentifierEquals(normalizedName, "SECTIONVIEWSTYLE")
        || asciiIdentifierEquals(normalizedName, "ACDBSECTIONVIEWSTYLE")) {
        dx_modelDocViewStyleImportReceipt& receipt =
            cData->modelDocViewStyleImport;
        if (receipt.generation != cData->importGeneration
            || cData->sourceFormat != dx_source_format::DXF) {
            receipt.captureFailed = true;
            return;
        }
        if (receipt.rawCallbacks >= kMaxAdapterModelDocViewStyleRecords) {
            receipt.resourceLimitExceeded = true;
            return;
        }
        ++receipt.rawCallbacks;
        if (data.groups.size()
            > kMaxAdapterModelDocViewStyleRawGroups - receipt.rawGroupCount) {
            receipt.resourceLimitExceeded = true;
            return;
        }
        receipt.rawGroupCount += data.groups.size();
        std::size_t estimatedBytes = 0;
        if (!estimateRawDxfObjectListNodeBytes(data, estimatedBytes)
            || receipt.retainedBytes
                > kMaxAdapterModelDocViewStyleRetainedBytes
            || estimatedBytes > kMaxAdapterModelDocViewStyleRetainedBytes
                                   - receipt.retainedBytes) {
            receipt.resourceLimitExceeded = true;
            return;
        }
        try {
            if (asciiIdentifierEquals(normalizedName, "DETAILVIEWSTYLE")
                || asciiIdentifierEquals(normalizedName,
                                         "ACDBDETAILVIEWSTYLE"))
                cData->rawDetailViewStyles.push_back(data);
            else
                cData->rawSectionViewStyles.push_back(data);
            receipt.retainedBytes += estimatedBytes;
        } catch (...) {
            receipt.captureFailed = true;
        }
        return;
    }
    static constexpr std::array<const char*, 12> renderSettingsTypes{
        "RENDERSETTINGS", "ACDBRENDERSETTINGS",
        "RENDERGLOBAL", "ACDBRENDERGLOBAL",
        "RENDERENVIRONMENT", "ACDBRENDERENVIRONMENT",
        "RENDERENTRY", "ACDBRENDERENTRY",
        "RAPIDRTRENDERSETTINGS", "ACDBRAPIDRTRENDERSETTINGS",
        "MENTALRAYRENDERSETTINGS", "ACDBMENTALRAYRENDERSETTINGS"};
    static constexpr std::array<const char*, 12> backgroundTypes{
        "SOLIDBACKGROUND", "SOLID_BACKGROUND",
        "GRADIENTBACKGROUND", "GRADIENT_BACKGROUND",
        "GROUNDPLANEBACKGROUND", "GROUND_PLANE_BACKGROUND",
        "IMAGEBACKGROUND", "IMAGE_BACKGROUND",
        "IBLBACKGROUND", "IBL_BACKGROUND",
        "SKYLIGHTBACKGROUND", "SKYLIGHT_BACKGROUND"};
    static constexpr std::array<const char*, 2> sunTypes{"SUN", "ACDBSUN"};
    const bool isRenderSettings = std::any_of(
        renderSettingsTypes.begin(), renderSettingsTypes.end(),
        [normalizedName](const char* type) {
            return asciiIdentifierEquals(normalizedName, type);
        });
    const bool isBackground = std::any_of(
        backgroundTypes.begin(), backgroundTypes.end(),
        [normalizedName](const char* type) {
            return asciiIdentifierEquals(normalizedName, type);
        });
    const bool isSun = std::any_of(
        sunTypes.begin(), sunTypes.end(),
        [normalizedName](const char* type) {
            return asciiIdentifierEquals(normalizedName, type);
        });
    if (isRenderSettings || isBackground || isSun) {
        if (cData->rawRenderCompanionCaptureFailed)
            return;
        if (cData->rawRenderCompanionRetainedRecords
                >= kMaxAdapterRawRenderCompanionRecords
            || cData->rawRenderCompanionRawGroups
                > kMaxAdapterRawRenderCompanionGroups
            || data.groups.size()
                > kMaxAdapterRawRenderCompanionGroups
                    - cData->rawRenderCompanionRawGroups) {
            cData->rawRenderCompanionCaptureFailed = true;
            return;
        }
        std::size_t estimatedBytes = 0;
        if (!estimateRawDxfObjectListNodeBytes(data, estimatedBytes)
            || cData->rawRenderCompanionRetainedBytes
                > kMaxAdapterRawRenderCompanionRetainedBytes
            || estimatedBytes
                > kMaxAdapterRawRenderCompanionRetainedBytes
                    - cData->rawRenderCompanionRetainedBytes) {
            cData->rawRenderCompanionCaptureFailed = true;
            return;
        }
        try {
            if (isRenderSettings)
                cData->rawRenderSettingsObjects.push_back(data);
            else if (isBackground)
                cData->rawBackgroundObjects.push_back(data);
            else
                cData->rawSunObjects.push_back(data);
            ++cData->rawRenderCompanionRetainedRecords;
            cData->rawRenderCompanionRawGroups += data.groups.size();
            cData->rawRenderCompanionRetainedBytes += estimatedBytes;
        } catch (...) {
            cData->rawRenderCompanionCaptureFailed = true;
        }
        return;
    }
    static constexpr std::array<const char*, 4> namedResourceTypes{
        "SCALE", "DICTIONARYVAR", "MLINESTYLE", "MLEADERSTYLE"};
    if (asciiIdentifierEquals(normalizedName, "SORTENTSTABLE")
        || asciiIdentifierEquals(normalizedName, "TABLESTYLE")
        || asciiIdentifierEquals(normalizedName, "CELLSTYLEMAP")) {
        const bool isCellStyleMap =
            asciiIdentifierEquals(normalizedName, "CELLSTYLEMAP");
        if (isCellStyleMap
            && cData->sourceFormat != dx_source_format::DXF) {
            cData->rawSortTableStyleCaptureFailed = true;
            return;
        }
        const std::size_t retainedCopies = isCellStyleMap ? 2u : 1u;
        if (cData->rawSortTableStyleCaptureFailed)
            return;
        if (cData->rawSortTableStyleRetainedRecords
                > kMaxAdapterRawSortTableStyleRecords
            || retainedCopies > kMaxAdapterRawSortTableStyleRecords
                    - cData->rawSortTableStyleRetainedRecords
            || cData->rawSortTableStyleRawGroups
                > kMaxAdapterRawSortTableStyleGroups
            || data.groups.size()
                > (kMaxAdapterRawSortTableStyleGroups
                   - cData->rawSortTableStyleRawGroups) / retainedCopies) {
            cData->rawSortTableStyleCaptureFailed = true;
            return;
        }
        std::size_t estimatedBytes = 0;
        if (!estimateRawDxfObjectListNodeBytes(data, estimatedBytes)
            || cData->rawSortTableStyleRetainedBytes
                > kMaxAdapterRawSortTableStyleRetainedBytes
            || estimatedBytes
                > (kMaxAdapterRawSortTableStyleRetainedBytes
                   - cData->rawSortTableStyleRetainedBytes)
                    / retainedCopies) {
            cData->rawSortTableStyleCaptureFailed = true;
            return;
        }
        bool rawRecordPushed = false;
        try {
            if (asciiIdentifierEquals(normalizedName, "SORTENTSTABLE"))
                cData->rawSortEntsTables.push_back(data);
            else if (asciiIdentifierEquals(normalizedName, "TABLESTYLE"))
                cData->rawTableStyles.push_back(data);
            else {
                cData->rawCellStyleMaps.push_back(data);
                rawRecordPushed = true;
                cData->m_rawCellStyleMapDxfBaselines.push_back(data);
            }
        } catch (...) {
            cData->rawSortTableStyleCaptureFailed = true;
            if (rawRecordPushed)
                cData->rawCellStyleMaps.pop_back();
            return;
        }
        cData->rawSortTableStyleRetainedRecords += retainedCopies;
        cData->rawSortTableStyleRawGroups +=
            data.groups.size() * retainedCopies;
        cData->rawSortTableStyleRetainedBytes +=
            estimatedBytes * retainedCopies;
        return;
    }
    const bool isField = asciiIdentifierEquals(normalizedName, "FIELD")
        || asciiIdentifierEquals(normalizedName, "ACDBFIELD")
        || asciiIdentifierEquals(normalizedName, "ACAD_FIELD");
    const bool isFieldList =
        asciiIdentifierEquals(normalizedName, "FIELDLIST")
        || asciiIdentifierEquals(normalizedName, "ACDBFIELDLIST");
    if (isField || isFieldList) {
        dx_fieldCarrierImportReceipt& receipt = cData->fieldCarrierImport;
        const bool trackedImport = cData->sourceFormat == dx_source_format::DXF
            && cData->importGeneration != 0u
            && receipt.generation == cData->importGeneration;
        const auto reject = [&](bool resourceLimit) {
            cData->rawFieldCarrierCaptureFailed = true;
            if (trackedImport || cData->sourceFormat == dx_source_format::DXF) {
                receipt.resourceLimitExceeded =
                    receipt.resourceLimitExceeded || resourceLimit;
                receipt.captureFailed = receipt.captureFailed || !resourceLimit;
            }
        };
        if (cData->sourceFormat == dx_source_format::DWG
            || (cData->sourceFormat == dx_source_format::DXF
                && cData->importGeneration != 0u && !trackedImport)) {
            reject(false);
            return;
        }
        if (cData->rawFieldCarrierCaptureFailed) {
            if (trackedImport)
                receipt.captureFailed = true;
            return;
        }
        if (trackedImport
            && receipt.rawCallbacks >= kMaxAdapterFieldCarrierRawRecords) {
            reject(true);
            return;
        }
        if (cData->rawFieldCarrierRetainedRecords
            >= kMaxAdapterFieldCarrierRawRecords) {
            reject(true);
            return;
        }
        if (trackedImport)
            ++receipt.rawCallbacks;
        if (cData->rawFieldCarrierRawGroups
                > kMaxAdapterFieldCarrierRawGroups
            || data.groups.size() > kMaxAdapterFieldCarrierRawGroups
                                      - cData->rawFieldCarrierRawGroups) {
            reject(true);
            return;
        }
        std::size_t estimatedBytes = 0;
        if (!estimateRawDxfObjectListNodeBytes(data, estimatedBytes)
            || cData->rawFieldCarrierRetainedBytes
                > kMaxAdapterFieldCarrierRawRetainedBytes
            || estimatedBytes > kMaxAdapterFieldCarrierRawRetainedBytes
                                   - cData->rawFieldCarrierRetainedBytes) {
            reject(true);
            return;
        }
        try {
            if (isField)
                cData->rawFields.push_back(data);
            else
                cData->rawFieldLists.push_back(data);
            ++cData->rawFieldCarrierRetainedRecords;
            cData->rawFieldCarrierRawGroups += data.groups.size();
            cData->rawFieldCarrierRetainedBytes += estimatedBytes;
            if (trackedImport) {
                receipt.rawGroupCount += data.groups.size();
                receipt.retainedBytes += estimatedBytes;
            }
        } catch (...) {
            reject(false);
        }
        return;
    }
    if (std::any_of(namedResourceTypes.begin(), namedResourceTypes.end(),
            [normalizedName](const char* type) {
                return asciiIdentifierEquals(normalizedName, type);
            })) {
        dx_namedResourceImportReceipt& receipt = cData->namedResourceImport;
        const bool trackedImport =
            cData->sourceFormat == dx_source_format::DXF
            && cData->importGeneration != 0u
            && receipt.generation == cData->importGeneration;
        const auto reject = [&](bool resourceLimit) {
            cData->rawNamedResourceCaptureFailed = true;
            if (trackedImport || cData->sourceFormat == dx_source_format::DXF) {
                receipt.resourceLimitExceeded =
                    receipt.resourceLimitExceeded || resourceLimit;
                receipt.captureFailed =
                    receipt.captureFailed || !resourceLimit;
            }
        };
        if (cData->sourceFormat == dx_source_format::DWG
            || (cData->sourceFormat == dx_source_format::DXF
                && cData->importGeneration != 0u && !trackedImport)) {
            reject(false);
            return;
        }
        if (cData->rawNamedResourceCaptureFailed) {
            if (trackedImport)
                receipt.captureFailed = true;
            return;
        }
        if ((trackedImport
                && receipt.rawCallbacks
                    >= kMaxAdapterRawNamedResourceRecords)
            || cData->rawNamedResourceRetainedRecords
                >= kMaxAdapterRawNamedResourceRecords) {
            reject(true);
            return;
        }
        if (cData->rawNamedResourceRawGroups
                > kMaxAdapterRawNamedResourceGroups
            || data.groups.size() > kMaxAdapterRawNamedResourceGroups
                                      - cData->rawNamedResourceRawGroups) {
            reject(true);
            return;
        }
        std::size_t estimatedBytes = 0u;
        if (!estimateRawDxfObjectListNodeBytes(data, estimatedBytes)
            || cData->rawNamedResourceRetainedBytes
                > kMaxAdapterRawNamedResourceRetainedBytes
            || estimatedBytes > kMaxAdapterRawNamedResourceRetainedBytes
                                   - cData->rawNamedResourceRetainedBytes) {
            reject(true);
            return;
        }
        const bool captureBaseline = trackedImport && cData->importGeneration == 1u
            && data.m_version >= DRW::AC1014
            && (asciiIdentifierEquals(normalizedName, "DICTIONARYVAR")
                || asciiIdentifierEquals(normalizedName, "SCALE")
                || asciiIdentifierEquals(normalizedName, "MLINESTYLE")
                || asciiIdentifierEquals(normalizedName, "MLEADERSTYLE"));
        auto& bodyBaselines = asciiIdentifierEquals(normalizedName, "SCALE")
            ? cData->m_scaleBodyBaselines : asciiIdentifierEquals(normalizedName, "MLINESTYLE")
                ? cData->m_mlineStyleBodyBaselines : asciiIdentifierEquals(normalizedName, "MLEADERSTYLE")
                    ? cData->m_mleaderStyleBodyBaselines : cData->m_dictionaryVarBodyBaselines;
        dxfRW::DxfReadContext sourceContext;
        if (captureBaseline && (!cData->m_tableDxfSource.entitiesReadInput
            || !cData->m_tableDxfSource.entitiesReadInput->getDxfReadContext(sourceContext)
            || sourceContext.sourceVersion != data.m_version
            || sourceContext.binary == data.hasRawValues || sourceContext.codecCodePage.size() > 128u)) {
            reject(false);
            return;
        }
        const std::size_t baselineOverhead = 8u * sizeof(void*)
            + sizeof(dx_data::NamedResourceBodyBaseline) - sizeof(DRW_RawDxfObject)
            + sourceContext.codecCodePage.size();
        if (captureBaseline
            && (cData->m_namedResourceBaselineBytes > kMaxAdapterRawNamedResourceRetainedBytes
                || kMaxAdapterRawNamedResourceRetainedBytes - cData->m_namedResourceBaselineBytes < baselineOverhead
                || estimatedBytes > kMaxAdapterRawNamedResourceRetainedBytes
                    - cData->m_namedResourceBaselineBytes - baselineOverhead)) {
            reject(true);
            return;
        }
        try {
            bool inserted = false;
            if (captureBaseline) {
                inserted = bodyBaselines.emplace(data.handle,
                    std::make_shared<const dx_data::NamedResourceBodyBaseline>(data,sourceContext)).second;
                if (!inserted) { reject(false); return; }
            }
            try { cData->rawNamedResourceObjects.push_back(data); }
            catch (...) {
                if (inserted) bodyBaselines.erase(data.handle);
                throw;
            }
            if (inserted) cData->m_namedResourceBaselineBytes += estimatedBytes + baselineOverhead;
            ++cData->rawNamedResourceRetainedRecords;
            cData->rawNamedResourceRawGroups += data.groups.size();
            cData->rawNamedResourceRetainedBytes += estimatedBytes;
            if (trackedImport) {
                ++receipt.rawCallbacks;
                receipt.rawGroupCount += data.groups.size();
                receipt.retainedBytes += estimatedBytes;
            }
        } catch (...) {
            reject(false);
        }
        return;
    }
}

void dx_iface::addUnmodeledDxfObject(const DRW_RawDxfObject& data) {
    if (cData != nullptr) {
        cData->unmodeledDxfObjectSeen = true;
        if (asciiIdentifierEquals(data.name, "TABLECONTENT")
            || asciiIdentifierEquals(data.name, "ACDBTABLECONTENT"))
            cData->standaloneTableContentPresent = true;
        if (asciiIdentifierEquals(data.name, "TABLEGEOMETRY")
            || asciiIdentifierEquals(data.name, "ACDBTABLEGEOMETRY"))
            cData->standaloneTableGeometryPresent = true;
    }
}

void dx_iface::addRawDxfEntity(const DRW_RawDxfObject& data) {
    observeDxfEntitiesRaw(data,DRW_DxfEntitiesCallback::addRawDxfEntity);
    observeDxfBlockDeliveryValue(0,data.handle,data.parentHandle,DRW_DxfBlockCallback::addRawDxfEntity,&data);
    if (cData == nullptr)
        return;
    if (cData->rawDxfEntityCaptureFailed)
        return;
    if (currentBlock == nullptr
        || cData->rawDxfEntityRetainedRecords
            >= kMaxAdapterRawDxfEntityRecords
        || cData->rawDxfEntityRawGroups
            > kMaxAdapterRawDxfEntityRawGroups
        || data.groups.size() > kMaxAdapterRawDxfEntityRawGroups
                                      - cData->rawDxfEntityRawGroups) {
        cData->rawDxfEntityCaptureFailed = true;
        return;
    }

    std::size_t rawObjectBytes = 0;
    if (!estimateRawDxfObjectBytes(data, rawObjectBytes)
        || rawObjectBytes < sizeof(DRW_RawDxfObject)) {
        cData->rawDxfEntityCaptureFailed = true;
        return;
    }
    std::size_t estimatedBytes =
        rawObjectBytes - sizeof(DRW_RawDxfObject);
    if (!addAssociativeRetainedBytes(
            sizeof(dx_ifaceRawEntityEvent), estimatedBytes)
        || cData->rawDxfEntityRetainedBytes
            > kMaxAdapterRawDxfEntityRetainedBytes
        || estimatedBytes > kMaxAdapterRawDxfEntityRetainedBytes
                               - cData->rawDxfEntityRetainedBytes) {
        cData->rawDxfEntityCaptureFailed = true;
        return;
    }

    try {
        currentBlock->rawEntities.push_back(
            {currentBlock->ent.size(), data});
        ++cData->rawDxfEntityRetainedRecords;
        cData->rawDxfEntityRawGroups += data.groups.size();
        cData->rawDxfEntityRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->rawDxfEntityCaptureFailed = true;
    }
}

void dx_iface::addProxyEntity(const DRW_ProxyEntity& data) {
    if (cData == nullptr || cData->sourceFormat == dx_source_format::DXF)
        return;
    cData->dwgProxyEntityPresent = true;
    DRW_ProxyEntity retained(data);
    if ((!retained.proxyGraphics.empty() || retained.numProxyGraph != 0)
        && !retained.authorizeParsedDwgProxyGraphicsReplay()) {
        cData->typedEntityCaptureFailed = true;
        return;
    }
    retainTypedEntity<DRW_ProxyEntity>(std::move(retained));
}

bool dx_iface::validateSortEntsGraph(const dx_data& data, bool debug) {
    constexpr std::size_t kMaxSourceRecords = 1000000u;
    constexpr std::size_t kMaxSortPairs = 1000000u;
    static constexpr std::size_t kMaxRawGroups = 4000000u;
    m_sortDictionaryHandles.clear();
    m_sortOwnerHandles.clear();
    m_sortDictionaryOutputs.clear();
    m_sortEmissionTables.clear();
    m_dwgSortEntsOutputSources.clear();
    m_dwgOmittedSortEntsOutputSources.clear();
    m_dwgSortEntsOutputSourceOwner = nullptr;
    m_dwgSortEntsOutputGeneration = 0u;
    m_dwgSortEntsOutputInspected = false;
    std::string validationStage = "preconditions";
    const auto reject = [this, &validationStage, debug]() {
        if (debug)
            std::cerr << "SORTENTSTABLE graph validation rejected at: "
                      << validationStage << '\n';
        m_sortDictionaryHandles.clear();
        m_sortOwnerHandles.clear();
        m_sortDictionaryOutputs.clear();
        m_sortEmissionTables.clear();
        m_dwgSortEntsOutputSources.clear();
        m_dwgOmittedSortEntsOutputSources.clear();
        m_dwgSortEntsOutputSourceOwner = nullptr;
        m_dwgSortEntsOutputGeneration = 0u;
        m_dwgSortEntsOutputInspected = false;
        return false;
    };
    const bool dwgSource = data.sourceFormat == dx_source_format::DWG;
    if (data.sortEntsTables.empty() && data.rawSortEntsTables.empty()
        && data.dwgSortEntsMemberships.empty())
        return true;
    if (data.sortEntsCaptureFailed)
        return reject();
    // DWG tables carry an ordered parser-validated membership receipt instead
    // of a raw DXF companion. DXF tables retain their source-ordered raw pair
    // agreement contract; the two evidence routes must not be conflated.
    if ((dwgSource
            && (!data.rawSortEntsTables.empty()
                || data.dwgSortEntsMemberships.size()
                    != data.sortEntsTables.size()))
        || (!dwgSource && !data.dwgSortEntsMemberships.empty()))
        return reject();
    if (data.sortEntsTables.size() != data.rawSortEntsTables.size()
        && data.sourceFormat == dx_source_format::DXF)
        return reject();

    const auto parseHandle = [](const DRW_Variant& value,
                                std::uint32_t& handle) {
        if (value.type() != DRW_Variant::STRING || value.c_str() == nullptr)
            return false;
        const std::string text(value.c_str());
        if (text.empty() || text.size() > 8u)
            return false;
        std::uint32_t parsed = 0;
        const auto result = std::from_chars(text.data(),
                                            text.data() + text.size(),
                                            parsed, 16);
        if (result.ec != std::errc{}
            || result.ptr != text.data() + text.size())
            return false;
        handle = parsed;
        return true;
    };
    const auto rawMatchesTyped = [&parseHandle](
            const DRW_RawDxfObject& raw, const DRW_SortEntsTable& table) {
        if (raw.name != "SORTENTSTABLE" || raw.handle != table.handle
            || raw.parentHandle != table.parentHandle || raw.groups.size() < 4u
            || (raw.hasRawValues
                && raw.rawValues.size() != raw.groups.size()))
            return false;
        bool body = false;
        bool sawSelf = false;
        bool sawParent = false;
        bool sawObjectClass = false;
        bool sawBlockOwner = false;
        bool pendingEntity = false;
        bool sawReactors = false;
        bool sawXDictionary = false;
        std::uint32_t pendingHandle = 0;
        std::size_t pairIndex = 0;
        for (std::size_t groupIndex = 0u;
             groupIndex < raw.groups.size(); ++groupIndex) {
            const DRW_Variant& group = raw.groups[groupIndex];
            if (group.code() == 102) {
                if (body || group.type() != DRW_Variant::STRING
                    || group.content.s == nullptr)
                    return false;
                const std::string& marker = *group.content.s;
                const bool reactors = marker == "{ACAD_REACTORS";
                const bool xDictionary = marker == "{ACAD_XDICTIONARY";
                if ((!reactors && !xDictionary)
                    || (reactors && sawReactors)
                    || (xDictionary && sawXDictionary))
                    return false;
                const int referenceCode = reactors ? 330 : 360;
                std::vector<std::uint32_t> references;
                bool closed = false;
                for (++groupIndex; groupIndex < raw.groups.size();
                     ++groupIndex) {
                    const DRW_Variant& value = raw.groups[groupIndex];
                    if (value.code() == 102) {
                        if (value.type() != DRW_Variant::STRING
                            || value.content.s == nullptr
                            || *value.content.s != "}")
                            return false;
                        closed = true;
                        break;
                    }
                    std::uint32_t handle = 0u;
                    if (value.code() != referenceCode
                        || !parseHandle(value, handle))
                        return false;
                    references.push_back(handle);
                }
                if (!closed)
                    return false;
                if (reactors) {
                    if (references.empty()
                        || references != table.reactorHandles)
                        return false;
                    sawReactors = true;
                } else {
                    if (references.size() != 1u
                        || references.front() != table.xDictHandle)
                        return false;
                    sawXDictionary = true;
                }
                continue;
            }
            if (group.code() == 100) {
                if (group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr)
                    return false;
                const std::string marker(group.c_str());
                if (marker == "AcDbObject" && !body && !sawObjectClass) {
                    sawObjectClass = true;
                    continue;
                }
                if (marker != "AcDbSortentsTable" || body
                    || !sawSelf || !sawParent)
                    return false;
                body = true;
                continue;
            }
            if (group.code() == 5 && !body) {
                std::uint32_t handle = 0;
                if (sawSelf || !parseHandle(group, handle)
                    || handle != table.handle)
                    return false;
                sawSelf = true;
                continue;
            }
            if (group.code() == 330) {
                std::uint32_t handle = 0;
                if (!parseHandle(group, handle))
                    return false;
                if (!body) {
                    if (sawParent || handle != table.parentHandle)
                        return false;
                    sawParent = true;
                } else {
                    if (sawBlockOwner || pendingEntity
                        || pairIndex != 0u
                        || handle != table.m_blockOwnerHandle)
                        return false;
                    sawBlockOwner = true;
                }
                continue;
            }
            if (body && group.code() == 331) {
                if (!sawBlockOwner || pendingEntity
                    || pairIndex >= table.m_entityHandles.size()
                    || !parseHandle(group, pendingHandle)
                    || pendingHandle != table.m_entityHandles[pairIndex])
                    return false;
                pendingEntity = true;
                continue;
            }
            if (body && group.code() == 5) {
                std::uint32_t sortKey = 0;
                if (!pendingEntity || pairIndex >= table.m_sortHandles.size()
                    || !parseHandle(group, sortKey)
                    || sortKey != table.m_sortHandles[pairIndex])
                    return false;
                pendingEntity = false;
                ++pairIndex;
                continue;
            }
            // The bounded typed emitter below writes only the standard object
            // header/subclass and SORTENTSTABLE pairs. Until every optional
            // raw extension has a typed-equivalent proof, do not drop it.
            return false;
        }
        return body && sawSelf && sawParent && sawBlockOwner
            && !pendingEntity && pairIndex == table.m_entityHandles.size()
            && pairIndex == table.m_sortHandles.size();
    };

    try {
        validationStage = "aggregate graph-work bounds";
        std::size_t sourceRecords = 0;
        std::size_t sourceEntities = 0;
        std::size_t sortPairs = 0;
        std::size_t rawGroups = 0;
        const auto admitCount = [](std::size_t count, std::size_t limit,
                                   std::size_t& total) {
            if (count > limit || total > limit - count)
                return false;
            total += count;
            return true;
        };
        const auto admitRawGroups = [&rawGroups, &admitCount](std::size_t count) {
            return admitCount(count, kMaxRawGroups, rawGroups);
        };
        if (!admitCount(data.sortEntsTables.size(), kMaxSourceRecords,
                        sourceRecords)
            || !admitCount(data.rawSortEntsTables.size(), kMaxSourceRecords,
                           sourceRecords)
            || !admitCount(data.dwgSortEntsMemberships.size(),
                           kMaxSourceRecords, sourceRecords)
            || !admitCount(data.blockRecords.size(), kMaxSourceRecords,
                           sourceRecords)
            || !admitCount(data.dictionaries.size(), kMaxSourceRecords,
                           sourceRecords))
            return reject();
        const auto inspectBlockCount = [&](const dx_ifaceBlock* block) {
            return block != nullptr
                && admitCount(1u, kMaxSourceRecords, sourceRecords)
                && admitCount(block->ent.size(), kMaxSourceRecords,
                              sourceRecords)
                && admitCount(block->ent.size(), kMaxSourceRecords,
                              sourceEntities);
        };
        if (!inspectBlockCount(data.mBlock))
            return reject();
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!inspectBlockCount(block))
                return reject();
        }
        for (const DRW_SortEntsTable& table : data.sortEntsTables) {
            if (!admitCount(table.m_entityHandles.size(), kMaxSortPairs,
                            sortPairs))
                return reject();
        }
        for (const DRW_RawDxfObject& raw : data.rawSortEntsTables) {
            if (!admitRawGroups(raw.groups.size()))
                return reject();
        }

        validationStage = "DWG receipt identity index";
        std::unordered_map<std::uint32_t,
            const DRW_DwgSortEntsMembership*> dwgReceiptsByHandle;
        dwgReceiptsByHandle.reserve(data.dwgSortEntsMemberships.size());
        for (const DRW_DwgSortEntsMembership& receipt :
             data.dwgSortEntsMemberships) {
            if (receipt.m_tableHandle == 0
                || receipt.m_tableHandle == DRW::NoHandle
                || receipt.m_blockOwnerHandle == 0
                || receipt.m_blockOwnerHandle == DRW::NoHandle
                || receipt.m_version != data.sourceVersion
                || receipt.m_version == DRW::UNKNOWNV
                || !receipt.m_hasSourceLocation
                || receipt.m_sourceOffsetSpace
                    == DRW_DwgFrameOffsetSpace::Unknown
                || !receipt.m_complete
                || receipt.m_recordName != "SORTENTSTABLE"
                || receipt.m_className != "AcDbSortentsTable"
                || !receipt.m_classStreamOrdinal.has_value()
                || receipt.m_entries.size() > DRW_SortEntsTable::kMaxEntries
                || !dwgReceiptsByHandle.emplace(
                    receipt.m_tableHandle, &receipt).second)
                return reject();
            for (std::size_t index = 0;
                 index < receipt.m_entries.size(); ++index) {
                const DRW_DwgSortEntsMembership::Entry& entry =
                    receipt.m_entries[index];
                if (entry.m_entityHandle == DRW::NoHandle
                    || entry.m_ordinal != index
                    || entry.m_sortFallsBackToEntity
                        != (entry.m_sortHandle == DRW::NoHandle))
                    return reject();
            }
        }

        validationStage = "DXF raw-carrier identity index";
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawByHandle;
        rawByHandle.reserve(data.rawSortEntsTables.size());
        for (const DRW_RawDxfObject& raw : data.rawSortEntsTables) {
            if (raw.handle == 0 || raw.handle == DRW::NoHandle
                || !rawByHandle.emplace(raw.handle, &raw).second)
                return reject();
        }

        validationStage = "BLOCK_RECORD owner identity index";
        std::unordered_map<std::uint32_t, const DRW_Block_Record*> owners;
        std::unordered_map<std::string, std::uint32_t> ownerNames;
        owners.reserve(data.blockRecords.size());
        ownerNames.reserve(data.blockRecords.size());
        for (const DRW_Block_Record& record : data.blockRecords) {
            const std::string key = layoutSymbolKey(record.name);
            if (record.handle == 0 || record.handle == DRW::NoHandle
                || key.empty()
                || !owners.emplace(record.handle, &record).second
                || !ownerNames.emplace(key, record.handle).second)
                return reject();
        }

        validationStage = "extension DICTIONARY identity index";
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> dictionaries;
        dictionaries.reserve(data.dictionaries.size());
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle == 0 || dictionary.handle == DRW::NoHandle
                || !dictionaries.emplace(dictionary.handle, &dictionary).second)
                return reject();
        }

        validationStage = "retained entity owner census";
        struct SortEntityOwner {
            std::uint32_t owner{0};
            const DRW_Entity* entity{nullptr};
        };
        std::unordered_map<std::uint32_t, SortEntityOwner> entities;
        std::unordered_map<std::uint32_t,
            std::vector<const DRW_Entity*>> orderedEntitiesByOwner;
        std::unordered_set<std::uint32_t> unresolvedOwnerHandleClaims;
        std::unordered_set<std::string> unresolvedPhysicalOwnerNames;
        bool unresolvedMainPaperEntity = false;
        bool unresolvedMainModelEntity = false;
        entities.reserve(sourceEntities);
        orderedEntitiesByOwner.reserve(data.blockRecords.size());
        unresolvedOwnerHandleClaims.reserve(sourceEntities);
        unresolvedPhysicalOwnerNames.reserve(data.blocks.size() + 1u);
        const auto inspectEntities = [&](const dx_ifaceBlock& block,
                                         bool mainContainer) {
            for (const DRW_Entity* entity : block.ent) {
                if (entity == nullptr || entity->handle == 0
                    || entity->handle == DRW::NoHandle)
                    return false;
                std::uint32_t owner = entity->parentHandle;
                const std::string physicalOwner = layoutSymbolKey(
                    mainContainer
                        ? (entity->space == DRW::PaperSpace
                            ? "*PAPER_SPACE" : "*MODEL_SPACE")
                        : block.name);
                if (owner == 0 || owner == DRW::NoHandle) {
                    if (mainContainer) {
                        const char* name = entity->space == DRW::PaperSpace
                            ? "*PAPER_SPACE" : "*MODEL_SPACE";
                        const auto found = ownerNames.find(layoutSymbolKey(name));
                        if (found == ownerNames.end())
                            owner = 0;
                        else
                            owner = found->second;
                    } else if (block.parentHandle != 0
                               && block.parentHandle != DRW::NoHandle) {
                        owner = block.parentHandle;
                    } else {
                        const auto found = ownerNames.find(
                            layoutSymbolKey(block.name));
                        if (found == ownerNames.end())
                            owner = 0;
                        else
                            owner = found->second;
                    }
                } else {
                    const auto sourceOwner = owners.find(owner);
                    if (sourceOwner == owners.end()
                        || layoutSymbolKey(sourceOwner->second->name)
                            != physicalOwner
                        || (!mainContainer
                            && block.parentHandle != 0
                            && block.parentHandle != DRW::NoHandle
                            && block.parentHandle != owner))
                        owner = 0;
                }
                const auto sourceOwner = owners.find(owner);
                if (sourceOwner == owners.end()
                    || layoutSymbolKey(sourceOwner->second->name)
                        != physicalOwner)
                    owner = 0;
                if (!entities.emplace(entity->handle,
                        SortEntityOwner{owner, entity}).second)
                    return false;
                if (owner != 0)
                    orderedEntitiesByOwner[owner].push_back(entity);
                else {
                    if (entity->parentHandle != 0
                        && entity->parentHandle != DRW::NoHandle)
                        unresolvedOwnerHandleClaims.insert(entity->parentHandle);
                    if (mainContainer) {
                        unresolvedMainPaperEntity = unresolvedMainPaperEntity
                            || entity->space == DRW::PaperSpace;
                        unresolvedMainModelEntity = unresolvedMainModelEntity
                            || entity->space == DRW::ModelSpace;
                    } else {
                        unresolvedPhysicalOwnerNames.insert(
                            layoutSymbolKey(block.name));
                    }
                }
            }
            return true;
        };
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block == nullptr || !inspectEntities(*block, false))
                return reject();
        }
        if (data.mBlock == nullptr || !inspectEntities(*data.mBlock, true))
            return reject();

        validationStage = "SORTENTSTABLE owner/target closure";
        std::unordered_set<std::uint32_t> sortHandles;
        std::unordered_set<std::uint32_t> sortOwners;
        std::unordered_set<std::uint32_t> sortDictionaries;
        std::size_t emittedSortPairs = 0;
        for (const DRW_SortEntsTable& table : data.sortEntsTables) {
            validationStage = "SORTENTSTABLE header identity/owner fields";
            std::string reactorHandles;
            for (const std::uint32_t reactor : table.reactorHandles) {
                reactorHandles += (reactorHandles.empty() ? "" : ",")
                    + std::to_string(reactor);
            }
            DRW_DBG("SORTENTSTABLE header: table="
                    + std::to_string(table.handle) + " parent="
                    + std::to_string(table.parentHandle) + " owner="
                    + std::to_string(table.m_blockOwnerHandle) + " targets="
                    + std::to_string(table.m_entityHandles.size())
                    + " keys=" + std::to_string(table.m_sortHandles.size())
                    + " reactors="
                    + std::to_string(table.reactorHandles.size())
                    + " reactor-handles=" + reactorHandles
                    + " appdata=" + std::to_string(table.appData.size())
                    + " xdict=" + std::to_string(table.xDictHandle));
            if (table.handle == 0 || table.handle == DRW::NoHandle
                || table.parentHandle == 0
                || table.parentHandle == DRW::NoHandle
                || table.m_blockOwnerHandle == 0
                || table.m_blockOwnerHandle == DRW::NoHandle
                || table.m_entityHandles.size() != table.m_sortHandles.size()
                || table.m_entityHandles.size() > DRW_SortEntsTable::kMaxEntries
                || !sortHandles.insert(table.handle).second
                || !sortOwners.insert(table.m_blockOwnerHandle).second
                || entities.count(table.handle) != 0
                || (dwgSource && !table.appData.empty())
                || (!dwgSource
                    && !hasConsistentDxfCommonAppData(table))
                || !table.extData.empty()
                || table.reactorHandles.size() > 1u
                || table.xDictHandle != 0) {
                if (debug) {
                    std::cerr << "  SORTENTSTABLE header details: handle="
                              << table.handle << " parent="
                              << table.parentHandle << " owner="
                              << table.m_blockOwnerHandle << " pairs="
                              << table.m_entityHandles.size() << '/'
                              << table.m_sortHandles.size() << " appdata="
                              << table.appData.size() << " extdata="
                              << table.extData.size() << " reactors="
                              << table.reactorHandles.size() << " xdict="
                              << table.xDictHandle << '\n';
                    for (const auto& group : table.appData) {
                        std::cerr << "    appdata-group:";
                        for (const DRW_Variant& value : group) {
                            std::cerr << ' ' << value.code() << '=';
                            if (value.type() == DRW_Variant::STRING
                                && value.content.s)
                                std::cerr << *value.content.s;
                            else
                                std::cerr << "<non-string>";
                        }
                        std::cerr << '\n';
                    }
                }
                return reject();
            }
            const DRW_DwgSortEntsMembership* dwgReceipt = nullptr;
            if (dwgSource) {
                validationStage = "DWG table/receipt pair agreement";
                const auto receipt = dwgReceiptsByHandle.find(table.handle);
                if (receipt == dwgReceiptsByHandle.end()
                    || receipt->second->m_blockOwnerHandle
                        != table.m_blockOwnerHandle
                    || receipt->second->m_entries.size()
                        != table.m_entityHandles.size())
                    return reject();
                dwgReceipt = receipt->second;
                for (std::size_t index = 0;
                     index < table.m_entityHandles.size(); ++index) {
                    const DRW_DwgSortEntsMembership::Entry& entry =
                        dwgReceipt->m_entries[index];
                    if (entry.m_entityHandle
                            != table.m_entityHandles[index]
                        || entry.m_sortHandle != table.m_sortHandles[index])
                        return reject();
                }
                dwgReceiptsByHandle.erase(receipt);
            }
            validationStage = "DXF raw table companion agreement";
            const auto raw = rawByHandle.find(table.handle);
            if (raw != rawByHandle.end()) {
                if (!rawMatchesTyped(*raw->second, table)) {
                    if (debug) {
                        std::cerr << "  SORTENTSTABLE raw mismatch handle="
                                  << table.handle << " name="
                                  << raw->second->name << " groups=";
                        for (const DRW_Variant& group :
                             raw->second->groups) {
                            std::cerr << ' ' << group.code() << '=';
                            if (group.type() == DRW_Variant::STRING
                                && group.content.s)
                                std::cerr << *group.content.s;
                            else if (group.type() == DRW_Variant::INTEGER)
                                std::cerr << group.i_val();
                            else
                                std::cerr << "<value>";
                        }
                        std::cerr << '\n';
                    }
                    return reject();
                }
                rawByHandle.erase(raw);
            } else if (data.sourceFormat == dx_source_format::DXF) {
                return reject();
            }

            validationStage = "SORTENTSTABLE BLOCK_RECORD/DICTIONARY resolution";
            const auto owner = owners.find(table.m_blockOwnerHandle);
            if (owner == owners.end())
                return reject();
            const DRW_Block_Record& record = *owner->second;
            const std::string ownerName = layoutSymbolKey(record.name);
            if (ownerName != "*MODEL_SPACE" && ownerName != "*PAPER_SPACE") {
                // Dropping nonempty ordering pairs changes draw order, even
                // when the owner is an additional paper-space layout. Only
                // the bounded empty-table projection below can be a no-op.
                if (!table.m_entityHandles.empty())
                    return reject();
                // This output profile only qualifies the canonical two
                // model/paper-space BLOCK_RECORD names. Retain the source
                // record for diagnostics, but remove its table entry
                // from the emitted extension dictionary so output has no
                // dangling reference to an intentionally omitted table.
                const auto dictionary = dictionaries.find(table.parentHandle);
                if (record.xDictHandle != table.parentHandle
                    || dictionary == dictionaries.end()
                    || dictionary->second->parentHandle != record.handle)
                    return reject();
                auto projected = m_sortDictionaryOutputs.find(
                    table.parentHandle);
                if (projected == m_sortDictionaryOutputs.end()) {
                    const auto inserted = m_sortDictionaryOutputs.emplace(
                        table.parentHandle, *dictionary->second);
                    if (!inserted.second)
                        return reject();
                    projected = inserted.first;
                }
                const std::size_t oldEntryCount =
                    projected->second.m_entries.size();
                projected->second.m_entries.erase(std::remove_if(
                    projected->second.m_entries.begin(),
                    projected->second.m_entries.end(), [](
                        const DRW_Dictionary::Entry& entry) {
                            return layoutSymbolKey(entry.m_name)
                                == "ACAD_SORTENTS";
                    }), projected->second.m_entries.end());
                if (oldEntryCount == projected->second.m_entries.size())
                    return reject();
                if (!projected->second.m_entries.empty())
                    m_sortDictionaryHandles.push_back(table.parentHandle);
                continue;
            }
            const auto dictionary = dictionaries.find(table.parentHandle);
            if (dictionary == dictionaries.end())
                return reject();
            const DRW_Dictionary* extensionModel = dictionary->second;
            if (m_selectedDwgAssociativeSource == &data) {
                const auto projection =
                    m_selectedDwgAssociativeDictionaryOutputs.find(
                        dictionary->first);
                if (projection
                    != m_selectedDwgAssociativeDictionaryOutputs.end())
                    extensionModel = &projection->second;
            }
            const DRW_Dictionary& extension = *extensionModel;
            validationStage = "SORTENTSTABLE extension DICTIONARY reciprocity";
            const bool ac1024DynamicBlockOwner =
                hasAc1024DynamicBlockOwnerDictionary(data, extension.handle);
            DRW_DBG("SORTENTSTABLE owner graph: record="
                    + std::to_string(record.handle) + "/" + record.name
                    + " record-xdict=" + std::to_string(record.xDictHandle)
                    + " dictionary=" + std::to_string(extension.handle)
                    + " dictionary-owner="
                    + std::to_string(extension.parentHandle)
                    + " dictionary-xdict="
                    + std::to_string(extension.xDictHandle)
                    + " dictionary-reactors="
                    + std::to_string(extension.reactorHandles.size())
                    + " dictionary-appdata="
                    + std::to_string(extension.appData.size())
                    + " dictionary-extdata="
                    + std::to_string(extension.extData.size())
                    + " entries="
                    + std::to_string(extension.m_entries.size())
                    + " complete="
                    + std::to_string(extension.hasCompleteDxfEntries()));
            if (extension.m_entries.size() > DRW_Dictionary::kMaxEntries)
                return reject();
            for (const DRW_Dictionary::Entry& entry : extension.m_entries)
                DRW_DBG("SORTENTSTABLE owner dictionary entry: name="
                        + entry.m_name + " handle="
                        + std::to_string(entry.m_handle));
            const DRW_Dictionary::Entry* associativeNetworkEntry = nullptr;
            std::size_t sortEntsEntryCount = 0;
            std::unordered_set<std::string> extensionKeys;
            extensionKeys.reserve(extension.m_entries.size());
            for (const DRW_Dictionary::Entry& entry : extension.m_entries) {
                const std::string key = layoutSymbolKey(entry.m_name);
                if (key.empty() || !extensionKeys.insert(key).second)
                    return reject();
                if (key == "ACAD_SORTENTS") {
                    ++sortEntsEntryCount;
                    if (entry.m_handle != table.handle)
                        return reject();
                } else if (key == "ACAD_ASSOCNETWORK") {
                    if (associativeNetworkEntry != nullptr)
                        return reject();
                    associativeNetworkEntry = &entry;
                } else if ((key == "ACAD_ENHANCEDBLOCK"
                            || key
                                == "ACDBDYNAMICBLOCKROUNDTRIPPURGEPREVENTER")
                           && ac1024DynamicBlockOwner) {
                    // Owner/target relationships are structurally validated
                    // above. The dynamic-block output gate separately
                    // requires a complete writable source profile.
                } else {
                    return reject();
                }
            }
            if ((!table.reactorHandles.empty()
                    && table.reactorHandles.front() != extension.handle)
                || record.xDictHandle != extension.handle
                || extension.parentHandle != record.handle
                || extension.xDictHandle != 0
                || !extension.reactorHandles.empty()
                || !extension.appData.empty() || !extension.extData.empty()
                || !extension.hasCompleteDxfEntries()
                || sortEntsEntryCount != 1u
                || entities.count(extension.handle) != 0
                || extension.handle == table.handle
                || extension.handle == record.handle
                || !sortDictionaries.insert(extension.handle).second)
                return reject();
            if (associativeNetworkEntry != nullptr) {
                validationStage =
                    "SORTENTSTABLE ACAD_ASSOCNETWORK subdictionary closure";
                const std::uint32_t subdictionaryHandle =
                    associativeNetworkEntry->m_handle;
                const auto subdictionary = dictionaries.find(
                    subdictionaryHandle);
                if (subdictionary != dictionaries.end()) {
                    const DRW_Dictionary& nested = *subdictionary->second;
                    DRW_DBG("SORTENTSTABLE associative candidate: handle="
                            + std::to_string(nested.handle) + " parent="
                            + std::to_string(nested.parentHandle)
                            + " xdict=" + std::to_string(nested.xDictHandle)
                            + " reactors="
                            + std::to_string(nested.reactorHandles.size())
                            + " entries="
                            + std::to_string(nested.m_entries.size())
                            + " dwg-complete="
                            + std::to_string(nested.hasCompleteDwgEntries()));
                    if (nested.m_entries.size() == 1u) {
                        const DRW_Dictionary::Entry& entry =
                            nested.m_entries.front();
                        DRW_DBG("SORTENTSTABLE associative candidate entry: name="
                                + entry.m_name + " handle="
                                + std::to_string(entry.m_handle));
                    }
                }
                const DRW_Dictionary* nested =
                    subdictionary == dictionaries.end()
                        ? nullptr : subdictionary->second;
                if (nested != nullptr) {
                    DRW_DBG("SORTENTSTABLE associative closure fields: "
                            "parent-match="
                            + std::to_string(
                                nested->parentHandle == extension.handle)
                            + " xdict=" + std::to_string(nested->xDictHandle)
                            + " reactors="
                            + std::to_string(nested->reactorHandles.size())
                            + " reactor0="
                            + std::to_string(nested->reactorHandles.empty()
                                ? 0u : nested->reactorHandles.front())
                            + " appdata="
                            + std::to_string(nested->appData.size())
                            + " extdata="
                            + std::to_string(nested->extData.size())
                            + " entries="
                            + std::to_string(nested->m_entries.size())
                            + " complete="
                            + std::to_string(dwgSource
                                ? nested->hasCompleteDwgEntries()
                                : nested->hasCompleteDxfEntries()));
                }
                if (subdictionaryHandle == 0
                    || subdictionaryHandle == DRW::NoHandle
                    || subdictionaryHandle == extension.handle
                    || subdictionaryHandle == table.handle
                    || subdictionaryHandle == record.handle
                    || entities.count(subdictionaryHandle) != 0
                    || nested == nullptr
                    || nested->parentHandle != extension.handle
                    || nested->xDictHandle != 0
                    || nested->reactorHandles.size() != 1u
                    || nested->reactorHandles.front() != extension.handle
                    || (dwgSource && !nested->appData.empty())
                    || (!dwgSource
                        && !hasConsistentDxfCommonAppData(*nested))
                    || !nested->extData.empty()
                    || nested->m_entries.size() != 1u
                    || (dwgSource
                        ? !nested->hasCompleteDwgEntries()
                        : !nested->hasCompleteDxfEntries()))
                    return reject();
                const DRW_Dictionary::Entry& networkEntry =
                    nested->m_entries.front();
                if (layoutSymbolKey(networkEntry.m_name)
                        != "ACAD_ASSOCNETWORK"
                    || networkEntry.m_handle == 0
                    || networkEntry.m_handle == DRW::NoHandle
                    || networkEntry.m_handle == subdictionaryHandle
                    || networkEntry.m_handle == extension.handle
                    || networkEntry.m_handle == table.handle
                    || networkEntry.m_handle == record.handle)
                    return reject();
                DRW_DBG("SORTENTSTABLE associative subdictionary: handle="
                        + std::to_string(subdictionaryHandle) + " parent="
                        + std::to_string(nested->parentHandle)
                        + " network="
                        + std::to_string(networkEntry.m_handle)
                        + " reactor="
                        + std::to_string(nested->reactorHandles.front()));
                validationStage =
                    "SORTENTSTABLE ACAD_ASSOCNETWORK typed nested-network route";
                const std::vector<DRW_AssociativeObject>&
                    associativeObjects = dwgSource
                        ? data.dwgAssociativeObjects
                        : data.associativeObjects;
                const auto findAssociativeNetwork =
                    [&associativeObjects](std::uint32_t handle)
                        -> const DRW_AssociativeObject* {
                    const DRW_AssociativeObject* result = nullptr;
                    for (const DRW_AssociativeObject& candidate :
                         associativeObjects) {
                        if (candidate.handle != handle
                            || layoutSymbolKey(candidate.m_recordName)
                                != "ACDBASSOCNETWORK")
                            continue;
                        if (result != nullptr)
                            return nullptr;
                        result = &candidate;
                    }
                    return result;
                };
                const DRW_AssociativeObject* childNetwork =
                    findAssociativeNetwork(networkEntry.m_handle);
                const DRW_AssociativeObject* rootNetwork =
                    childNetwork == nullptr ? nullptr
                    : findAssociativeNetwork(
                        childNetwork->m_owningNetworkHandle);
                const DRW_Dictionary* rootAssociativeDictionary = nullptr;
                std::size_t rootDictionaryEntries = 0u;
                if (data.hasNamedObjectDictionary) {
                    for (const DRW_Dictionary::Entry& entry :
                         data.namedObjectDictionary.m_entries) {
                        if (layoutSymbolKey(entry.m_name)
                            != "ACAD_ASSOCNETWORK")
                            continue;
                        ++rootDictionaryEntries;
                        const auto dictionary = dictionaries.find(
                            entry.m_handle);
                        if (dictionary != dictionaries.end())
                            rootAssociativeDictionary =
                                dictionary->second;
                    }
                }
                std::size_t rootNetworkEntries = 0u;
                if (rootAssociativeDictionary != nullptr) {
                    for (const DRW_Dictionary::Entry& entry :
                         rootAssociativeDictionary->m_entries) {
                        if (layoutSymbolKey(entry.m_name)
                                == "ACAD_ASSOCNETWORK"
                            && rootNetwork != nullptr
                            && entry.m_handle == rootNetwork->handle)
                            ++rootNetworkEntries;
                    }
                }
                const std::size_t nestedNetworkActionEdges =
                    rootNetwork == nullptr ? 0u
                    : static_cast<std::size_t>(std::count_if(
                        rootNetwork->m_actions.begin(),
                        rootNetwork->m_actions.end(),
                        [childNetwork](
                                const DRW_AssociativeHandleRef& action) {
                            return !action.m_isOwned
                                && action.m_handle == childNetwork->handle;
                        }));
                if (childNetwork == nullptr || rootNetwork == nullptr
                    || childNetwork->parentHandle != subdictionaryHandle
                    || childNetwork->m_owningNetworkHandle
                        != rootNetwork->handle
                    || rootNetwork->m_owningNetworkHandle != 0u
                    || rootDictionaryEntries != 1u
                    || rootAssociativeDictionary == nullptr
                    || rootAssociativeDictionary->parentHandle
                        != data.namedObjectDictionary.handle
                    || rootNetwork->parentHandle
                        != rootAssociativeDictionary->handle
                    || rootNetworkEntries != 1u
                    || nestedNetworkActionEdges != 1u
                    || !childNetwork->m_networkFieldsParsed
                    || !rootNetwork->m_networkFieldsParsed
                    || !sortDictionaries.insert(
                        subdictionaryHandle).second)
                    return reject();
                // Preserve the nested dictionary along with the SORTENTSTABLE
                // extension dictionary. The later associative graph preflight
                // still has to close and serialize the network target.
                m_sortDictionaryHandles.push_back(subdictionaryHandle);
            }
            m_sortDictionaryHandles.push_back(extension.handle);
            m_sortOwnerHandles.push_back(record.handle);

            validationStage = "SORTENTSTABLE named BLOCK owner container";
            if (ownerName != "*MODEL_SPACE" && ownerName != "*PAPER_SPACE") {
                const auto block = std::find_if(data.blocks.begin(),
                    data.blocks.end(), [&record](const dx_ifaceBlock* item) {
                        return item != nullptr
                            && layoutSymbolKey(item->name)
                                == layoutSymbolKey(record.name)
                            && item->parentHandle == record.handle;
                    });
                if (block == data.blocks.end())
                    return reject();
            }

            const auto ownerEntities = orderedEntitiesByOwner.find(
                table.m_blockOwnerHandle);
            const std::size_t ownerEntityCount =
                ownerEntities == orderedEntitiesByOwner.end()
                    ? 0u : ownerEntities->second.size();
            struct ExplicitSortKeys {
                explicit ExplicitSortKeys(std::uint32_t value)
                    : key(value), count(1u) {}

                std::uint32_t key;
                std::size_t count;
            };
            std::unordered_map<std::uint32_t, ExplicitSortKeys> sourceKeys;
            sourceKeys.reserve(std::min(table.m_entityHandles.size(),
                                        ownerEntityCount));
            validationStage = "SORTENTSTABLE target entity membership";
            for (std::size_t index = 0;
                 index < table.m_entityHandles.size(); ++index) {
                const std::uint32_t target = table.m_entityHandles[index];
                const std::uint32_t key = dwgReceipt != nullptr
                        && dwgReceipt->m_entries[index]
                            .m_sortFallsBackToEntity
                    ? target : table.m_sortHandles[index];
                const auto entity = entities.find(target);
                if (target == 0 || target == DRW::NoHandle
                    || entity == entities.end()
                    || entity->second.entity->eType == DRW::UNKNOWN
                    || entity->second.owner != table.m_blockOwnerHandle)
                    return reject();
                const auto inserted = sourceKeys.emplace(
                    target, ExplicitSortKeys(key));
                if (!inserted.second) {
                    ExplicitSortKeys& existing = inserted.first->second;
                    if (existing.key != key || existing.count == kMaxSortPairs)
                        return reject();
                    ++existing.count;
                }
            }

            // A sparse existing DXF table implicitly orders omitted entities
            // by their source handle. Carry that key explicitly so a later
            // handle remap cannot change the order. Emit one target's repeated
            // identical source pairs together, then walk the owner's source
            // traversal to make equal-key ties stable without inventing new
            // tie-break keys.
            const bool paperSpaceOwner = ownerName.rfind("*PAPER_SPACE", 0) == 0;
            validationStage = "SORTENTSTABLE complete owner traversal";
            if (unresolvedOwnerHandleClaims.count(table.m_blockOwnerHandle) != 0
                || (paperSpaceOwner && unresolvedMainPaperEntity)
                || (ownerName == "*MODEL_SPACE" && unresolvedMainModelEntity)
                || unresolvedPhysicalOwnerNames.count(ownerName) != 0)
                return reject();
            std::size_t emissionCount = 0;
            validationStage = "SORTENTSTABLE projected pair budget";
            if (ownerEntities != orderedEntitiesByOwner.end()) {
                for (const DRW_Entity* entity : ownerEntities->second) {
                    if (entity == nullptr || entity->eType == DRW::UNKNOWN)
                        continue;
                    const auto explicitKeys = sourceKeys.find(entity->handle);
                    const std::size_t pairCount = explicitKeys == sourceKeys.end()
                        ? 1u : explicitKeys->second.count;
                    if (pairCount > DRW_SortEntsTable::kMaxEntries
                            - emissionCount
                        || emissionCount > kMaxSortPairs - emittedSortPairs
                        || pairCount > kMaxSortPairs - emittedSortPairs
                            - emissionCount)
                        return reject();
                    emissionCount += pairCount;
                }
            }
            if (emissionCount < table.m_entityHandles.size())
                return reject();
            emittedSortPairs += emissionCount;

            // The projected SORTENTSTABLE has the same table-entry metadata
            // but a different draw-order pair list. Copy the base only so
            // source-sized vectors are not transiently duplicated and then
            // discarded before the projected vectors are reserved.
            DRW_SortEntsTable emission;
            validationStage = "SORTENTSTABLE output pair projection";
            static_cast<DRW_TableEntry&>(emission) =
                static_cast<const DRW_TableEntry&>(table);
            emission.m_blockOwnerHandle = table.m_blockOwnerHandle;
            emission.m_entityHandles.reserve(emissionCount);
            emission.m_sortHandles.reserve(emissionCount);
            if (ownerEntities != orderedEntitiesByOwner.end()) {
                for (const DRW_Entity* entity : ownerEntities->second) {
                    if (entity == nullptr || entity->eType == DRW::UNKNOWN)
                        continue;
                    const auto explicitKeys = sourceKeys.find(entity->handle);
                    if (explicitKeys == sourceKeys.end()) {
                        emission.m_entityHandles.push_back(entity->handle);
                        emission.m_sortHandles.push_back(entity->handle);
                    } else {
                        for (std::size_t repeat = 0;
                             repeat < explicitKeys->second.count; ++repeat) {
                            emission.m_entityHandles.push_back(entity->handle);
                            emission.m_sortHandles.push_back(
                                explicitKeys->second.key);
                        }
                    }
                }
            }
            if (emission.m_entityHandles.size() != emissionCount
                || emission.m_sortHandles.size() != emissionCount)
                return reject();
            m_sortEmissionTables.push_back(std::move(emission));
        }
        validationStage = "unmatched source carrier closure";
        if (!rawByHandle.empty() || !dwgReceiptsByHandle.empty())
            return reject();
        for (const std::uint32_t handle : sortHandles) {
            if (sortDictionaries.count(handle) != 0
                || sortOwners.count(handle) != 0
                || entities.count(handle) != 0)
                return reject();
        }
        for (const std::uint32_t handle : sortDictionaries) {
            if (sortOwners.count(handle) != 0
                || entities.count(handle) != 0)
                return reject();
        }
        if (data.sourceFormat == dx_source_format::DWG
            && (data.sourceVersion == DRW::AC1021
                || data.sourceVersion == DRW::AC1024)
            && data.dwgReadOutcome.attempted) {
            std::unordered_map<std::uint32_t,
                const DRW_DwgSortEntsMembership*> memberships;
            std::unordered_map<std::uint32_t, const DRW_SortEntsTable*>
                emissions;
            memberships.reserve(data.dwgSortEntsMemberships.size());
            emissions.reserve(m_sortEmissionTables.size());
            for (const DRW_DwgSortEntsMembership& membership :
                 data.dwgSortEntsMemberships)
                if (!memberships.emplace(membership.m_tableHandle,
                                         &membership).second)
                    return reject();
            for (const DRW_SortEntsTable& emission : m_sortEmissionTables)
                if (!emissions.emplace(emission.handle, &emission).second)
                    return reject();

            for (const DRW_SortEntsTable& table : data.sortEntsTables) {
                const auto membership = memberships.find(table.handle);
                const auto emission = emissions.find(table.handle);
                if (membership == memberships.end())
                    continue;
                const auto dictionary = dictionaries.find(table.parentHandle);
                const auto blockOwner = owners.find(
                    table.m_blockOwnerHandle);
                const auto frame = data.m_opaqueDwgSourceFrames.find(
                    {data.importGeneration, table.handle});
                const DRW_DwgSortEntsMembership& sourceMembership =
                    *membership->second;
                const auto ownerFrame =
                    data.m_standardDwgObjectFrames.find(
                        {data.importGeneration, table.parentHandle});
                const DRW_Dictionary* ownerFrameBaseline =
                    ownerFrame != data.m_standardDwgObjectFrames.end()
                        && ownerFrame->second.typedBaseline
                    ? dynamic_cast<const DRW_Dictionary*>(
                        ownerFrame->second.typedBaseline.get())
                    : nullptr;
                const bool sourceBound =
                    dictionary != dictionaries.end()
                    && blockOwner != owners.end()
                    && frame != data.m_opaqueDwgSourceFrames.end()
                    && ownerFrame
                        != data.m_standardDwgObjectFrames.end()
                    && ownerFrame->second.generation
                        == data.importGeneration
                    && ownerFrame->second.payloadMatched
                    && ownerFrameBaseline != nullptr
                    && ownerFrame->second.raw.m_handle
                        == table.parentHandle
                    && ownerFrame->second.raw.m_objectType
                        == dwgObjType::DICTIONARY
                    && ownerFrame->second.raw.m_version
                        == data.sourceVersion
                    && !ownerFrame->second.raw.m_isEntity
                    && !ownerFrame->second.raw.m_isCustomClass
                    && ownerFrame->second.raw.m_recordName.empty()
                    && ownerFrame->second.raw.m_className.empty()
                    && standardDwgModelsEqual(
                        *ownerFrameBaseline, *dictionary->second,
                        data.sourceVersion, dwgObjType::DICTIONARY)
                    && table.handle != 0u
                    && table.handle != DRW::NoHandle
                    && table.hasCompleteDwgEntries()
                    && sourceMembership.m_complete
                    && sourceMembership.m_hasSourceLocation
                    && sourceMembership.m_classStreamOrdinal.has_value()
                    && sourceMembership.m_version == data.sourceVersion
                    && sourceMembership.m_tableHandle == table.handle
                    && sourceMembership.m_recordName == "SORTENTSTABLE"
                    && sourceMembership.m_className
                        == "AcDbSortentsTable"
                    && sourceMembership.m_blockOwnerHandle
                        == table.m_blockOwnerHandle
                    && sourceMembership.m_resolvedType
                        == frame->second.m_objectType
                    && frame->second.m_handle == table.handle
                    && frame->second.m_version == data.sourceVersion
                    && asciiIdentifierEquals(
                        frame->second.m_recordName, "SORTENTSTABLE")
                    && frame->second.m_className
                        == "AcDbSortentsTable"
                    && dictionary->second->parentHandle
                        == table.m_blockOwnerHandle
                    && blockOwner->second->xDictHandle
                        == dictionary->second->handle;
                if (!sourceBound) {
                    if (emission != emissions.end())
                        return reject();
                    continue;
                }
                const std::string ownerName = layoutSymbolKey(
                    blockOwner->second->name);
                const bool modelOrPaperSpace = ownerName == "*MODEL_SPACE"
                    || ownerName == "*PAPER_SPACE";
                if (emission != emissions.end()) {
                    if (!modelOrPaperSpace)
                        return reject();
                    DwgSortEntsOutputSource source;
                    source.table = table;
                    source.emission = *emission->second;
                    source.membership = sourceMembership;
                    source.ownerDictionary = *dictionary->second;
                    source.ownerBlock = *blockOwner->second;
                    source.objectType = frame->second.m_objectType;
                    source.recordName = frame->second.m_recordName;
                    source.className = frame->second.m_className;
                    if (!m_dwgSortEntsOutputSources.emplace(
                            table.handle, std::move(source)).second)
                        return reject();
                    continue;
                }

                if (modelOrPaperSpace || !table.m_entityHandles.empty()
                    || !table.m_sortHandles.empty()
                    || !table.extData.empty() || !table.appData.empty()
                    || table.xDictHandle != 0u
                    || (!table.reactorHandles.empty()
                        && table.reactorHandles
                            != std::vector<std::uint32_t>{
                                table.parentHandle})
                    || !sourceMembership.m_entries.empty())
                    continue;
                const std::size_t sortEntryCount = std::count_if(
                    dictionary->second->m_entries.begin(),
                    dictionary->second->m_entries.end(), [&table](
                        const DRW_Dictionary::Entry& entry) {
                        return layoutSymbolKey(entry.m_name)
                                == "ACAD_SORTENTS"
                            && entry.m_handle == table.handle;
                    });
                const std::size_t allSortEntryCount = std::count_if(
                    dictionary->second->m_entries.begin(),
                    dictionary->second->m_entries.end(), [](
                        const DRW_Dictionary::Entry& entry) {
                        return layoutSymbolKey(entry.m_name)
                            == "ACAD_SORTENTS";
                    });
                const auto projected = m_sortDictionaryOutputs.find(
                    dictionary->second->handle);
                if (sortEntryCount != 1u || allSortEntryCount != 1u
                    || projected == m_sortDictionaryOutputs.end())
                    continue;
                DRW_Dictionary expectedProjection = *dictionary->second;
                expectedProjection.m_entries.erase(std::remove_if(
                    expectedProjection.m_entries.begin(),
                    expectedProjection.m_entries.end(), [](
                        const DRW_Dictionary::Entry& entry) {
                        return layoutSymbolKey(entry.m_name)
                            == "ACAD_SORTENTS";
                    }), expectedProjection.m_entries.end());
                if (!standardDwgModelsEqual(
                        expectedProjection, projected->second,
                        data.sourceVersion, dwgObjType::DICTIONARY))
                    continue;

                DwgOmittedSortEntsOutputSource source;
                source.table = table;
                source.membership = sourceMembership;
                source.ownerDictionary = *dictionary->second;
                source.projectedOwnerDictionary = projected->second;
                source.ownerBlock = *blockOwner->second;
                source.objectType = frame->second.m_objectType;
                source.recordName = frame->second.m_recordName;
                source.className = frame->second.m_className;
                if (!m_dwgOmittedSortEntsOutputSources.emplace(
                        table.handle, std::move(source)).second)
                    return reject();
            }
            if (!m_dwgSortEntsOutputSources.empty()
                || !m_dwgOmittedSortEntsOutputSources.empty()) {
                m_dwgSortEntsOutputSourceOwner = &data;
                m_dwgSortEntsOutputGeneration = data.importGeneration;
            }
        }
        return true;
    } catch (...) {
        return reject();
    }
}

bool dx_data::hasSingleSuccessfulNamedResourceImport() const {
    constexpr std::size_t kMaxIndexedNamedResources = 1000000u;
    const dx_namedResourceImportReceipt& receipt = namedResourceImport;
    if (!receipt.successful || receipt.captureFailed
        || receipt.resourceLimitExceeded || receipt.typedCaptureFailed
        || receipt.typedResourceLimitExceeded
        || namedResourceTypedCaptureFailed
        || namedResourceTypedResourceLimitExceeded
        || mLineStyleCaptureFailed
        || rawNamedResourceCaptureFailed
        || importGeneration != 1
        || receipt.generation != importGeneration
        || receipt.sourceVersion == DRW::UNKNOWNV
        || sourceFormat != receipt.sourceFormat
        || sourceVersion != receipt.sourceVersion
        || receipt.rawRange.begin != 0
        || receipt.rawRange.end != rawNamedResourceObjects.size()
        || mLineStyleRetainedRecords > kMaxAdapterMLineStyleRecords
        || mLineStyleRetainedItems > kMaxAdapterMLineStyleItems
        || mLineStyleRetainedBytes
            > kMaxAdapterMLineStyleRetainedBytes
        || mLineStyleRetainedRecords != mLineStyles.size()
        || namedResourceTypedRetainedRecords
            > kMaxAdapterNamedResourceTypedRecords
        || namedResourceTypedRetainedBytes
            > kMaxAdapterNamedResourceTypedRetainedBytes
        || receipt.rawCallbacks > kMaxAdapterRawNamedResourceRecords
        || receipt.rawGroupCount > kMaxAdapterRawNamedResourceGroups
        || receipt.retainedBytes
            > kMaxAdapterRawNamedResourceRetainedBytes
        || rawNamedResourceRetainedRecords
            > kMaxAdapterRawNamedResourceRecords
        || rawNamedResourceRawGroups > kMaxAdapterRawNamedResourceGroups
        || rawNamedResourceRetainedBytes
            > kMaxAdapterRawNamedResourceRetainedBytes
        || rawNamedResourceRetainedRecords != rawNamedResourceObjects.size())
        return false;

    const std::array<std::size_t, 4> currentSizes{
        scales.size(), dictionaryVars.size(), mLineStyles.size(),
        mLeaderStyles.size()};
    const std::array<dx_importedRecordRange, 4> typedRanges{
        receipt.scaleRange, receipt.dictionaryVarRange,
        receipt.mLineStyleRange, receipt.mLeaderStyleRange};
    std::size_t typedCount = 0;
    for (std::size_t index = 0; index < currentSizes.size(); ++index) {
        const dx_importedRecordRange& range = typedRanges[index];
        if (range.begin != 0 || range.end != currentSizes[index])
            return false;
        if (currentSizes[index] > kMaxIndexedNamedResources - typedCount)
            return false;
        typedCount += currentSizes[index];
    }
    const std::size_t rawCount = receipt.rawRange.end - receipt.rawRange.begin;
    if (typedCount > kMaxIndexedNamedResources
        || rawCount > kMaxIndexedNamedResources)
        return false;
    if (namedResourceTypedRetainedRecords != typedCount
        || receipt.typedRetainedRecords != typedCount
        || receipt.typedRetainedBytes != namedResourceTypedRetainedBytes)
        return false;

    if (receipt.sourceFormat == dx_source_format::DXF) {
        if (!dxfReadOutcome.attempted || !dxfReadOutcome.readReturned
            || !dxfReadOutcome.operationSucceeded
            || dxfReadOutcome.sourceVersion != receipt.sourceVersion
            || typedCount != rawCount
            || receipt.rawCallbacks != rawCount
            || rawNamedResourceRetainedRecords != rawCount)
            return false;
    } else if (receipt.sourceFormat == dx_source_format::DWG) {
        if (!dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
            || dwgReadOutcome.sourceVersion != receipt.sourceVersion
            || receipt.rawRange.end != receipt.rawRange.begin
            || receipt.rawCallbacks != 0u || receipt.rawGroupCount != 0u
            || receipt.retainedBytes != 0u
            || rawNamedResourceRetainedRecords != 0u
            || rawNamedResourceRawGroups != 0u
            || rawNamedResourceRetainedBytes != 0u)
            return false;
        return true;
    } else {
        return false;
    }

    // Family IDs are part of the key so equal numeric handles in distinct
    // DXF object classes cannot alias one another.
    std::unordered_map<std::uint64_t, std::uint32_t> expected;
    expected.reserve(typedCount);
    const auto addTyped = [&expected](const auto& record, std::uint32_t family) {
        if (record.handle == 0 || record.handle == DRW::NoHandle
            || record.parentHandle == 0 || record.parentHandle == DRW::NoHandle)
            return false;
        const std::uint64_t key = (static_cast<std::uint64_t>(family) << 32)
            | record.handle;
        return expected.emplace(key, record.parentHandle).second;
    };
    for (const DRW_Scale& record : scales)
        if (!addTyped(record, 1u)) return false;
    for (const DRW_DictionaryVar& record : dictionaryVars)
        if (!addTyped(record, 2u)) return false;
    for (const DRW_MLineStyle& record : mLineStyles)
        if (!addTyped(record, 3u)) return false;
    for (const DRW_MLeaderStyle& record : mLeaderStyles)
        if (!addTyped(record, 4u)) return false;
    if (expected.size() != rawCount)
        return false;

    const auto familyForName = [](const std::string& input) {
        std::string name = input;
        for (char& character : name) {
            if (character >= 'a' && character <= 'z')
                character = static_cast<char>(character - 'a' + 'A');
        }
        if (name == "SCALE") return 1u;
        if (name == "DICTIONARYVAR") return 2u;
        if (name == "MLINESTYLE") return 3u;
        if (name == "MLEADERSTYLE") return 4u;
        return 0u;
    };
    for (const DRW_RawDxfObject& raw : rawNamedResourceObjects) {
        const std::uint32_t family = familyForName(raw.name);
        if (family == 0 || raw.m_version != receipt.sourceVersion
            || raw.handle == 0 || raw.handle == DRW::NoHandle
            || raw.parentHandle == 0 || raw.parentHandle == DRW::NoHandle
            || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
            return false;
        const std::uint64_t key = (static_cast<std::uint64_t>(family) << 32)
            | raw.handle;
        const auto typed = expected.find(key);
        if (typed == expected.end() || typed->second != raw.parentHandle)
            return false;
        expected.erase(typed);
    }
    return expected.empty();
}

bool dx_data::hasSingleSuccessfulMaterialImport() const {
    const dx_materialImportReceipt& receipt = materialImport;
    if (!receipt.successful || importGeneration != 1
        || receipt.generation != importGeneration
        || receipt.sourceVersion == DRW::UNKNOWNV
        || sourceFormat != receipt.sourceFormat
        || sourceVersion != receipt.sourceVersion
        || receipt.typedRange.begin != 0
        || receipt.typedRange.end != materials.size()
        || receipt.rawRange.begin != 0
        || receipt.rawRange.end != rawMaterialObjects.size()
        || receipt.resourceLimitExceeded || receipt.captureFailed
        || materialCaptureFailed
        || materialRetainedRecords > kMaxAdapterMaterialTypedRecords
        || materialRetainedBytes > kMaxAdapterMaterialTypedRetainedBytes
        || receipt.typedRange.end > kMaxAdapterMaterialRecords
        || receipt.rawRange.end > kMaxAdapterMaterialRecords
        || receipt.rawGroupCount > kMaxAdapterMaterialRawGroups
        || receipt.retainedBytes > kMaxAdapterMaterialRetainedBytes)
        return false;

    const std::size_t typedCount =
        receipt.typedRange.end - receipt.typedRange.begin;
    const std::size_t rawCount = receipt.rawRange.end - receipt.rawRange.begin;
    if (receipt.sourceFormat == dx_source_format::DWG) {
        return dwgReadOutcome.attempted && dwgReadOutcome.operationSucceeded
            && dwgReadOutcome.sourceVersion == receipt.sourceVersion
            && rawCount == 0u && receipt.rawCallbacks == 0u
            && receipt.rawGroupCount == 0u && receipt.retainedBytes == 0u;
    }
    if (receipt.sourceFormat != dx_source_format::DXF
        || !dxfReadOutcome.attempted || !dxfReadOutcome.readReturned
        || !dxfReadOutcome.operationSucceeded
        || dxfReadOutcome.sourceVersion != receipt.sourceVersion
        || rawCount != typedCount || receipt.rawCallbacks != rawCount)
        return false;

    try {
        std::unordered_map<std::uint32_t, std::uint32_t> expectedOwners;
        expectedOwners.reserve(typedCount);
        for (const DRW_Material& material : materials) {
            if (material.handle == 0 || material.handle == DRW::NoHandle
                || material.parentHandle == 0
                || material.parentHandle == DRW::NoHandle
                || !expectedOwners.emplace(material.handle,
                                           material.parentHandle).second)
                return false;
        }
        if (expectedOwners.size() != rawCount)
            return false;

        for (const DRW_RawDxfObject& raw : rawMaterialObjects) {
            if (!sameAsciiName(raw.name, "MATERIAL")
                || raw.m_version != receipt.sourceVersion
                || raw.handle == 0 || raw.handle == DRW::NoHandle
                || raw.parentHandle == 0
                || raw.parentHandle == DRW::NoHandle
                || (raw.hasRawValues
                    && raw.rawValues.size() != raw.groups.size()))
                return false;
            const auto typed = expectedOwners.find(raw.handle);
            if (typed == expectedOwners.end()
                || typed->second != raw.parentHandle)
                return false;
            expectedOwners.erase(typed);
        }
        return expectedOwners.empty();
    } catch (...) {
        return false;
    }
}

bool dx_data::hasSingleSuccessfulModelDocViewStyleImport() const {
    const dx_modelDocViewStyleImportReceipt& receipt =
        modelDocViewStyleImport;
    const auto rangeMatches = [](const dx_importedRecordRange& range,
                                 std::size_t size) {
        return range.begin == 0u && range.end == size;
    };
    if (!receipt.successful || importGeneration != 1u
        || receipt.generation != importGeneration
        || receipt.sourceVersion == DRW::UNKNOWNV
        || sourceFormat != receipt.sourceFormat
        || sourceVersion != receipt.sourceVersion
        || !rangeMatches(receipt.detailRange, detailViewStyles.size())
        || !rangeMatches(receipt.sectionRange, sectionViewStyles.size())
        || !rangeMatches(receipt.rawDetailRange, rawDetailViewStyles.size())
        || !rangeMatches(receipt.rawSectionRange, rawSectionViewStyles.size())
        || receipt.resourceLimitExceeded || receipt.captureFailed
        || receipt.typedResourceLimitExceeded || receipt.typedCaptureFailed
        || modelDocViewStyleTypedResourceLimitExceeded
        || modelDocViewStyleTypedCaptureFailed
        || detailViewStyles.size() > kMaxAdapterModelDocViewStyleRecords
        || sectionViewStyles.size() > kMaxAdapterModelDocViewStyleRecords
        || modelDocViewStyleTypedRetainedRecords
            > kMaxAdapterModelDocViewStyleRecords
        || modelDocViewStyleTypedRetainedItems
            > kMaxAdapterModelDocViewStyleTypedItems
        || modelDocViewStyleTypedRetainedBytes
            > kMaxAdapterModelDocViewStyleRetainedBytes
        || rawDetailViewStyles.size() > kMaxAdapterModelDocViewStyleRecords
        || rawSectionViewStyles.size() > kMaxAdapterModelDocViewStyleRecords
        || receipt.rawGroupCount > kMaxAdapterModelDocViewStyleRawGroups
        || receipt.retainedBytes > kMaxAdapterModelDocViewStyleRetainedBytes)
        return false;

    const std::size_t typedCount = detailViewStyles.size()
        + sectionViewStyles.size();
    const std::size_t rawCount = rawDetailViewStyles.size()
        + rawSectionViewStyles.size();
    if (modelDocViewStyleTypedRetainedRecords != typedCount
        || receipt.typedCallbacks != typedCount
        || receipt.typedItemCount != modelDocViewStyleTypedRetainedItems
        || receipt.typedRetainedBytes
            != modelDocViewStyleTypedRetainedBytes)
        return false;
    if (receipt.sourceFormat == dx_source_format::DWG) {
        return dwgReadOutcome.attempted && dwgReadOutcome.operationSucceeded
            && dwgReadOutcome.sourceVersion == receipt.sourceVersion
            && receipt.nameAssociationsResolved
            && receipt.dictionaryRange.begin
                <= receipt.dictionaryRange.end
            && receipt.dictionaryRange.end == dictionaries.size()
            && rawCount == 0u && receipt.rawCallbacks == 0u
            && receipt.rawGroupCount == 0u && receipt.retainedBytes == 0u;
    }
    if (receipt.sourceFormat != dx_source_format::DXF
        || !dxfReadOutcome.attempted || !dxfReadOutcome.readReturned
        || !dxfReadOutcome.operationSucceeded
        || dxfReadOutcome.sourceVersion != receipt.sourceVersion
        || rawCount != typedCount || receipt.rawCallbacks != rawCount)
        return false;

    try {
        std::unordered_map<std::uint32_t, std::uint32_t> detailOwners;
        std::unordered_map<std::uint32_t, std::uint32_t> sectionOwners;
        detailOwners.reserve(detailViewStyles.size());
        sectionOwners.reserve(sectionViewStyles.size());
        const auto addTyped = [](const auto& records, auto& owners) {
            for (const auto& record : records) {
                if (record.handle == 0 || record.handle == DRW::NoHandle
                    || record.parentHandle == 0
                    || record.parentHandle == DRW::NoHandle
                    || !owners.emplace(record.handle,
                                       record.parentHandle).second)
                    return false;
            }
            return true;
        };
        if (!addTyped(detailViewStyles, detailOwners)
            || !addTyped(sectionViewStyles, sectionOwners))
            return false;

        const auto matchesRaw = [&receipt](
                const auto& rawRecords, auto& owners,
                const char* canonicalName, const char* aliasName) {
            for (const DRW_RawDxfObject& raw : rawRecords) {
                if ((!sameAsciiName(raw.name, canonicalName)
                        && !sameAsciiName(raw.name, aliasName))
                    || raw.m_version != receipt.sourceVersion
                    || !visualStyleRawIdentityMatches(raw))
                    return false;
                const auto typed = owners.find(raw.handle);
                if (typed == owners.end()
                    || typed->second != raw.parentHandle)
                    return false;
                owners.erase(typed);
            }
            return owners.empty();
        };
        return matchesRaw(rawDetailViewStyles, detailOwners,
                          "DETAILVIEWSTYLE", "ACDBDETAILVIEWSTYLE")
            && matchesRaw(rawSectionViewStyles, sectionOwners,
                          "SECTIONVIEWSTYLE", "ACDBSECTIONVIEWSTYLE");
    } catch (...) {
        return false;
    }
}

bool dx_data::resolveDwgModelDocViewStyleNames() {
    dx_modelDocViewStyleImportReceipt& receipt = modelDocViewStyleImport;
    receipt.nameAssociationsResolved = false;
    if (sourceFormat != dx_source_format::DWG
        || importGeneration == 0u || receipt.generation != importGeneration
        || sourceVersion == DRW::UNKNOWNV
        || !dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
        || dwgReadOutcome.sourceVersion != sourceVersion
        || receipt.detailRange.begin > detailViewStyles.size()
        || receipt.sectionRange.begin > sectionViewStyles.size()
        || receipt.dictionaryRange.begin > dictionaries.size())
        return false;

    receipt.dictionaryRange.end = dictionaries.size();
    const std::size_t detailEnd = detailViewStyles.size();
    const std::size_t sectionEnd = sectionViewStyles.size();
    if (receipt.detailRange.begin == detailEnd
        && receipt.sectionRange.begin == sectionEnd) {
        receipt.nameAssociationsResolved = true;
        return true;
    }

    if (!associativeDxfImport.namedObjectDictionaryCallbackSeen
        || associativeDxfImport.namedObjectDictionaryCallbackAmbiguous
        || !hasNamedObjectDictionary
        || namedObjectDictionary.handle == 0
        || namedObjectDictionary.handle == DRW::NoHandle
        || !namedObjectDictionary.hasCompleteDwgEntries())
        return false;

    struct StyleNameAssignment {
        DRW_TableEntry* style{nullptr};
        const std::string* name{nullptr};
    };
    try {
        std::unordered_map<std::uint32_t, const DRW_Dictionary*>
            dictionariesByHandle;
        std::unordered_set<std::uint32_t> ambiguousDictionaryHandles;
        const std::size_t dictionaryCount = receipt.dictionaryRange.end
            - receipt.dictionaryRange.begin;
        dictionariesByHandle.reserve(dictionaryCount);
        std::size_t dictionaryIndex = 0u;
        for (const DRW_Dictionary& dictionary : dictionaries) {
            if (dictionaryIndex++ < receipt.dictionaryRange.begin)
                continue;
            if (dictionary.handle == 0
                || dictionary.handle == DRW::NoHandle)
                continue;
            const auto inserted = dictionariesByHandle.emplace(
                dictionary.handle, &dictionary);
            if (!inserted.second)
                ambiguousDictionaryHandles.insert(dictionary.handle);
        }

        std::vector<StyleNameAssignment> assignments;
        assignments.reserve((detailEnd - receipt.detailRange.begin)
                           + (sectionEnd - receipt.sectionRange.begin));
        std::unordered_set<std::uint32_t> styleHandles;
        styleHandles.reserve(assignments.capacity());
        std::unordered_set<std::uint32_t> childDictionaryHandles;
        childDictionaryHandles.reserve(2u);

        const auto resolveFamily = [&](const char* rootKey,
                                       auto& styles,
                                       std::size_t begin) {
            const std::size_t styleCount = styles.size() - begin;
            std::size_t styleIndex = 0u;
            if (styleCount == 0u)
                return true;

            const DRW_Dictionary::Entry* rootEntry = nullptr;
            std::size_t rootMatches = 0u;
            for (const DRW_Dictionary::Entry& entry :
                    namedObjectDictionary.m_entries) {
                if (!sameAsciiName(entry.m_name, rootKey))
                    continue;
                rootEntry = &entry;
                ++rootMatches;
            }
            if (rootMatches != 1u || rootEntry == nullptr
                || rootEntry->m_handle == 0
                || rootEntry->m_handle == DRW::NoHandle
                || std::count_if(namedObjectDictionary.m_entries.begin(),
                                 namedObjectDictionary.m_entries.end(),
                    [rootEntry](const DRW_Dictionary::Entry& entry) {
                        return entry.m_handle == rootEntry->m_handle;
                    }) != 1)
                return false;

            const std::uint32_t dictionaryHandle = rootEntry->m_handle;
            const auto dictionary = dictionariesByHandle.find(
                dictionaryHandle);
            if (dictionaryHandle == namedObjectDictionary.handle
                || styleHandles.count(dictionaryHandle) != 0u
                || dictionary == dictionariesByHandle.end()
                || ambiguousDictionaryHandles.count(dictionaryHandle) != 0u
                || dictionary->second == nullptr
                || dictionary->second->parentHandle
                    != namedObjectDictionary.handle
                || !dictionary->second->hasCompleteDwgEntries()
                || !childDictionaryHandles.insert(dictionaryHandle).second)
                return false;

            std::unordered_set<std::uint32_t> targetHandles;
            targetHandles.reserve(styleCount);
            styleIndex = 0u;
            for (const auto& style : styles) {
                if (styleIndex++ < begin)
                    continue;
                if (style.handle == 0 || style.handle == DRW::NoHandle
                    || style.handle == namedObjectDictionary.handle
                    || childDictionaryHandles.count(style.handle) != 0u
                    || style.parentHandle != dictionaryHandle
                    || !styleHandles.insert(style.handle).second
                    || !targetHandles.insert(style.handle).second)
                    return false;
            }

            struct EntryTarget {
                const std::string* name{nullptr};
                std::size_t matches{0u};
            };
            std::unordered_map<std::uint32_t, EntryTarget> namesByHandle;
            namesByHandle.reserve(styleCount);
            for (const DRW_Dictionary::Entry& entry :
                    dictionary->second->m_entries) {
                const auto target = targetHandles.find(entry.m_handle);
                if (target == targetHandles.end())
                    continue;
                EntryTarget& mapping = namesByHandle[entry.m_handle];
                if (mapping.matches++ == 0u)
                    mapping.name = &entry.m_name;
            }

            std::vector<const std::string*> resolvedNames;
            resolvedNames.reserve(styleCount);
            styleIndex = 0u;
            for (auto& style : styles) {
                if (styleIndex++ < begin)
                    continue;
                const auto mapping = namesByHandle.find(style.handle);
                if (mapping == namesByHandle.end()
                    || mapping->second.matches != 1u
                    || mapping->second.name == nullptr
                    || mapping->second.name->empty()
                    || (!style.name.empty()
                        && style.name != *mapping->second.name))
                    return false;
                resolvedNames.push_back(mapping->second.name);
                assignments.push_back({&style, mapping->second.name});
            }
            const auto lessAsciiName = [](const std::string* left,
                                          const std::string* right) {
                const std::size_t shared =
                    std::min(left->size(), right->size());
                for (std::size_t index = 0u; index < shared; ++index) {
                    unsigned char a = static_cast<unsigned char>((*left)[index]);
                    unsigned char b = static_cast<unsigned char>((*right)[index]);
                    if (a >= 'a' && a <= 'z')
                        a = static_cast<unsigned char>(a - 'a' + 'A');
                    if (b >= 'a' && b <= 'z')
                        b = static_cast<unsigned char>(b - 'a' + 'A');
                    if (a != b)
                        return a < b;
                }
                return left->size() < right->size();
            };
            std::sort(resolvedNames.begin(), resolvedNames.end(),
                      lessAsciiName);
            for (std::size_t index = 1u; index < resolvedNames.size(); ++index) {
                if (sameAsciiName(*resolvedNames[index - 1u],
                                  *resolvedNames[index]))
                    return false;
            }
            return true;
        };

        if (!resolveFamily("ACAD_DETAILVIEWSTYLE", detailViewStyles,
                           receipt.detailRange.begin)
            || !resolveFamily("ACAD_SECTIONVIEWSTYLE", sectionViewStyles,
                              receipt.sectionRange.begin))
            return false;

        std::size_t additionalNameBytes = 0u;
        std::size_t newNameCount = 0u;
        for (const StyleNameAssignment& assignment : assignments) {
            if (assignment.style == nullptr || assignment.name == nullptr)
                return false;
            if (assignment.style->name.empty()) {
                if (!addAssociativeRetainedBytes(assignment.name->size(),
                                                 additionalNameBytes))
                    return false;
                ++newNameCount;
            }
        }
        if (modelDocViewStyleTypedRetainedBytes
                > kMaxAdapterModelDocViewStyleRetainedBytes
            || additionalNameBytes
                > kMaxAdapterModelDocViewStyleRetainedBytes
                    - modelDocViewStyleTypedRetainedBytes)
            return false;

        std::vector<std::string> preparedNames;
        std::vector<std::size_t> preparedNameAssignments;
        preparedNames.reserve(newNameCount);
        preparedNameAssignments.reserve(newNameCount);
        for (std::size_t index = 0u; index < assignments.size(); ++index) {
            if (assignments[index].style->name.empty()) {
                preparedNames.push_back(*assignments[index].name);
                preparedNameAssignments.push_back(index);
            }
        }
        for (std::size_t index = 0u; index < preparedNames.size(); ++index) {
            const std::size_t assignmentIndex =
                preparedNameAssignments[index];
            assignments[assignmentIndex].style->name =
                std::move(preparedNames[index]);
        }
        modelDocViewStyleTypedRetainedBytes += additionalNameBytes;
        receipt.typedRetainedBytes = modelDocViewStyleTypedRetainedBytes;
        receipt.nameAssociationsResolved = true;
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_data::hasClosedModelDocViewStyleResourceReferences() const {
    if (!hasSingleSuccessfulModelDocViewStyleImport())
        return false;

    constexpr int kLinetype = 0;
    constexpr int kBlockRecord = 1;
    constexpr int kTextStyle = 2;
    try {
        std::unordered_map<std::uint32_t, std::size_t> lineTypeTargets;
        std::unordered_map<std::uint32_t, std::size_t> blockRecordTargets;
        std::unordered_map<std::uint32_t, std::size_t> textStyleTargets;
        const auto addTarget = [](auto& targets, std::uint32_t handle) {
            if (handle != 0 && handle != DRW::NoHandle)
                ++targets[handle];
        };
        for (const DRW_LType& lineType : lineTypes)
            addTarget(lineTypeTargets, lineType.handle);
        for (const DRW_Block_Record& record : blockRecords)
            addTarget(blockRecordTargets, record.handle);
        for (const DRW_Textstyle& textStyle : textStyles)
            addTarget(textStyleTargets, textStyle.handle);

        const auto count = [](const auto& targets, std::uint32_t handle) {
            const auto found = targets.find(handle);
            return found == targets.end() ? 0u : found->second;
        };
        const auto hasUniqueTarget = [&](std::uint32_t handle,
                                         int expectedKind) {
            if (handle == 0)
                return true;
            if (handle == DRW::NoHandle)
                return false;
            const std::size_t lineTypeCount = count(lineTypeTargets, handle);
            const std::size_t blockRecordCount =
                count(blockRecordTargets, handle);
            const std::size_t textStyleCount = count(textStyleTargets, handle);
            const std::size_t total = lineTypeCount + blockRecordCount
                + textStyleCount;
            const std::size_t expected = expectedKind == kLinetype
                ? lineTypeCount : expectedKind == kBlockRecord
                    ? blockRecordCount : textStyleCount;
            return total == 1u && expected == 1u;
        };

        for (const DRW_DetailViewStyle& style : detailViewStyles) {
            if (!hasUniqueTarget(style.m_identifierStyleHandle, kTextStyle)
                || !hasUniqueTarget(style.m_arrowSymbolHandle, kBlockRecord)
                || !hasUniqueTarget(style.m_boundaryLineTypeHandle, kLinetype)
                || !hasUniqueTarget(style.m_viewLabelTextStyleHandle,
                                    kTextStyle)
                || !hasUniqueTarget(style.m_connectionLineTypeHandle,
                                    kLinetype)
                || !hasUniqueTarget(style.m_borderLineTypeHandle, kLinetype))
                return false;
        }
        for (const DRW_SectionViewStyle& style : sectionViewStyles) {
            if (!hasUniqueTarget(style.m_identifierStyleHandle, kTextStyle)
                || !hasUniqueTarget(style.m_arrowStartSymbolHandle,
                                    kBlockRecord)
                || !hasUniqueTarget(style.m_arrowEndSymbolHandle,
                                    kBlockRecord)
                || !hasUniqueTarget(style.m_planeLineTypeHandle, kLinetype)
                || !hasUniqueTarget(style.m_bendLineTypeHandle, kLinetype)
                || !hasUniqueTarget(style.m_viewLabelTextStyleHandle,
                                    kTextStyle))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}
