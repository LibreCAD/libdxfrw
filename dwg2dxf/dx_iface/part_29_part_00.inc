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
void dx_iface::captureDxfResourceRawObject(const DRW_RawDxfObject& data, const std::string_view& normalizedName) {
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

void dx_iface::captureDxfRenderingRawObject(const DRW_RawDxfObject& data, const std::string_view& normalizedName) {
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
    captureDxfResourceRawObject(data, normalizedName);
}

void dx_iface::captureDxfStructuralRawObject(const DRW_RawDxfObject& data, const std::string_view& normalizedName) {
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
    captureDxfRenderingRawObject(data, normalizedName);
}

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
    captureDxfStructuralRawObject(data, normalizedName);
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

namespace {

bool parseSortEntsHandle(const DRW_Variant& value,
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
}

bool rawSortEntsMatchesTyped(const DRW_RawDxfObject& raw,
                             const DRW_SortEntsTable& table) {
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
                    || !parseSortEntsHandle(value, handle))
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
            if (sawSelf || !parseSortEntsHandle(group, handle)
                || handle != table.handle)
                return false;
            sawSelf = true;
            continue;
        }
        if (group.code() == 330) {
            std::uint32_t handle = 0;
            if (!parseSortEntsHandle(group, handle))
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
                || !parseSortEntsHandle(group, pendingHandle)
                || pendingHandle != table.m_entityHandles[pairIndex])
                return false;
            pendingEntity = true;
            continue;
        }
        if (body && group.code() == 5) {
            std::uint32_t sortKey = 0;
            if (!pendingEntity || pairIndex >= table.m_sortHandles.size()
                || !parseSortEntsHandle(group, sortKey)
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
}

bool sortEntsGraphWorkWithinBounds(const dx_data& data,
        std::size_t maxSourceRecords, std::size_t maxSortPairs,
        std::size_t maxRawGroups, std::size_t& sourceEntityCount) {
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
        const auto admitRawGroups = [&rawGroups, &admitCount, maxRawGroups](
                std::size_t count) {
            return admitCount(count, maxRawGroups, rawGroups);
        };
        if (!admitCount(data.sortEntsTables.size(), maxSourceRecords,
                        sourceRecords)
            || !admitCount(data.rawSortEntsTables.size(), maxSourceRecords,
                           sourceRecords)
            || !admitCount(data.dwgSortEntsMemberships.size(),
                           maxSourceRecords, sourceRecords)
            || !admitCount(data.blockRecords.size(), maxSourceRecords,
                           sourceRecords)
            || !admitCount(data.dictionaries.size(), maxSourceRecords,
                           sourceRecords))
            return false;
        const auto inspectBlockCount = [&](const dx_ifaceBlock* block) {
            return block != nullptr
                && admitCount(1u, maxSourceRecords, sourceRecords)
                && admitCount(block->ent.size(), maxSourceRecords,
                              sourceRecords)
                && admitCount(block->ent.size(), maxSourceRecords,
                              sourceEntities);
        };
        if (!inspectBlockCount(data.mBlock))
            return false;
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!inspectBlockCount(block))
                return false;
        }
        for (const DRW_SortEntsTable& table : data.sortEntsTables) {
            if (!admitCount(table.m_entityHandles.size(), maxSortPairs,
                            sortPairs))
                return false;
        }
        for (const DRW_RawDxfObject& raw : data.rawSortEntsTables) {
            if (!admitRawGroups(raw.groups.size()))
                return false;
        }

        sourceEntityCount = sourceEntities;
        return true;
    }
}
