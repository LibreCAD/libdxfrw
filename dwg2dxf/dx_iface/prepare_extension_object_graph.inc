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
bool dx_iface::prepareExtensionObjectGraph(dx_data* data,
                                           bool includeNamedObjectRoot) {
    if (m_selectedDwgAssociativeSource != nullptr
        && (data != m_selectedDwgAssociativeSource
            || !hasUnchangedSelectedDwgAssociativeNetworks())) {
        m_extensionGraphFailure = ExtensionGraphFailure::InvalidGraph;
        m_extensionGraphFailureDetail =
            "selected associative root source/projection changed before graph planning";
        return false;
    }
    m_extensionDictionaryHandles.clear();
    m_extensionDictionaryOwnerSources.clear();
    m_extensionDictionaryOwnerSourceOwner = nullptr;
    m_extensionDictionaryOwnerSourceGeneration = 0u;
    m_extensionAssociativeHandles.clear();
    m_extensionBlockRepresentationDataHandles.clear();
    m_extensionBlockRepresentationDataSources.clear();
    m_extensionBlockRepresentationDataOutputInspected = false;
    m_extensionBlockRepresentationDataOutputDebug = false;
    m_dxfAssociativeGeometrySources.clear();
    m_dxfAssociativeGeometryOutputProofs.clear();
    m_dxfAssociativeGeometrySourceOwner = nullptr;
    m_dxfAssociativeGeometrySourceGeneration = 0u;
    m_dxfAssociativeGeometrySourceBytes = 0u;
    m_dxfAssociativeGeometryOutputInspected = false;
    m_dxfAssociativeValueSources.clear();
    m_dxfAssociativeValueOutputProofs.clear();
    m_dxfAssociativeValueSourceOwner = nullptr;
    m_dxfAssociativeValueSourceGeneration = 0u;
    m_dxfAssociativeValueSourceBytes = 0u;
    m_dxfAssociativeValueOutputInspected = false;
    m_dwgAssociativeVariableSources.clear();
    m_dwgAssociativeVariableNetworks.clear();
    m_dwgAssociativeVariableDictionaries.clear();
    m_dwgAssociativeVariableOutputProofs.clear();
    m_dwgAssociativeVariableGraphOutputProofs.clear();
    m_dwgAssociativeVariableSourceOwner = nullptr;
    m_dwgAssociativeVariableSourceGeneration = 0u;
    m_dwgAssociativeVariableSourceBytes = 0u;
    m_dwgAssociativeVariableOutputVersion = DRW::UNKNOWNV;
    m_dwgAssociativeVariableOutputBinary = false;
    m_dwgAssociativeVariablesInspected = false;
    m_dwgAssociativeDimensionDependencies.clear();
    m_dwgAssociativeDimensionDependencyOutputProofs.clear();
    m_dwgAssociativeDimensionDependencySourceOwner = nullptr;
    m_dwgAssociativeDimensionDependencySourceGeneration = 0u;
    m_dwgAssociativeDimensionDependencySourceBytes = 0u;
    m_dwgAssociativeDimensionDependencyOutputVersion = DRW::UNKNOWNV;
    m_dwgAssociativeDimensionDependencyOutputBinary = false;
    m_dwgAssociativeDimensionDependenciesInspected = false;
    m_extensionDictionaryWithDefaultHandles.clear();
    m_extensionPlaceholderHandles.clear();
    m_extensionXRecordHandles.clear();
    m_extensionDictionaryVarHandles.clear();
    m_customDxfDictionaryVarHandles.clear();
    m_extensionScaleHandles.clear();
    m_extensionMLineStyleHandles.clear();
    m_extensionMLeaderStyleHandles.clear();
    m_extensionVisualStyleHandles.clear();
    m_extensionDbColorHandles.clear();
    m_extensionMaterialHandles.clear();
    m_extensionMaterialSources.clear();
    m_extensionMaterialDictionaryHandles.clear();
    m_extensionMaterialDictionaries.clear();
    m_extensionMaterialSourceOwner = nullptr;
    m_extensionMaterialSourceVersion = DRW::UNKNOWNV;
    m_extensionMaterialSourceGeneration = 0u;
    m_extensionMaterialSourceBytes = 0u;
    m_extensionTableStyleHandles.clear();
    m_dwgTableStyleOutputSources.clear();
    m_dwgTableStyleDictionarySources.clear();
    m_dwgTableStyleCellMapDictionarySources.clear();
    m_dwgTableStyleCellMapSources.clear();
    m_dwgTableStyleNamedObjectDictionarySource = DRW_Dictionary{};
    m_dwgTableStyleRootSourceCaptured = false;
    m_dwgTableStyleOutputSourceOwner = nullptr;
    m_dwgTableStyleOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgTableStyleOutputSourceGeneration = 0u;
    m_dwgTableStylesInspected = false;
    m_dwgDetailViewStyleOutputSources.clear();
    m_dwgSectionViewStyleOutputSources.clear();
    m_dwgModelDocViewStyleDictionarySources.clear();
    m_dwgModelDocViewStyleXRecordSources.clear();
    m_dwgModelDocViewStyleNamedObjectDictionarySource = DRW_Dictionary{};
    m_dwgModelDocViewStyleOutputOwner = nullptr;
    m_dwgModelDocViewStyleOutputGeneration = 0u;
    m_dwgModelDocViewStyleRootCaptured = false;
    m_dwgModelDocViewStylesInspected = false;
    m_dwgDictionaryDefaultOutputSources.clear();
    m_dwgDictionaryDefaultOutputSourceOwner = nullptr;
    m_dwgDictionaryDefaultOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgDictionaryDefaultOutputGeneration = 0u;
    m_dwgDictionaryDefaultOutputInspected = false;
    m_ac1027DefaultLayerInspected = false;
    m_ac1024DefaultLayersInspected = false;
    m_extensionCellStyleMapHandles.clear();
    m_extensionTableStyleBaseIds.clear();
    m_extensionDetailViewStyleHandles.clear();
    m_extensionSectionViewStyleHandles.clear();
    m_extensionPlotSettingsHandles.clear();
    m_extensionRasterVariablesHandles.clear();
    m_extensionWipeoutVariablesHandles.clear();
    m_extensionSunStudyHandles.clear();
    m_extensionRenderSettingsHandles.clear();
    m_dwgRenderSettingsInspected = false;
    m_extensionGraphStats = {};
    m_extensionGraphFailure = ExtensionGraphFailure::None;
    m_extensionGraphFailureDetail.clear();
    std::string inventoryFamily = "extension graph";
    std::uint32_t activeGraphHandle = 0u;
    std::uint32_t activeGraphSourceHandle = 0u;
    const char* activeGraphPhase = "inventory";
    const auto reject = [this, &inventoryFamily, &activeGraphHandle,
                         &activeGraphSourceHandle, &activeGraphPhase](
            ExtensionGraphFailure reason = ExtensionGraphFailure::InvalidGraph,
            const std::string& detail = std::string()) {
        // No partial traversal result may leak into a later export attempt.
        m_extensionDictionaryHandles.clear();
        m_extensionDictionaryOwnerSources.clear();
        m_extensionDictionaryOwnerSourceOwner = nullptr;
        m_extensionDictionaryOwnerSourceGeneration = 0u;
        m_extensionAssociativeHandles.clear();
        m_extensionBlockRepresentationDataHandles.clear();
        m_extensionBlockRepresentationDataSources.clear();
        m_extensionBlockRepresentationDataOutputInspected = false;
        m_extensionBlockRepresentationDataOutputDebug = false;
        m_dxfAssociativeGeometrySources.clear();
        m_dxfAssociativeGeometryOutputProofs.clear();
        m_dxfAssociativeGeometrySourceOwner = nullptr;
        m_dxfAssociativeGeometrySourceGeneration = 0u;
        m_dxfAssociativeGeometrySourceBytes = 0u;
        m_dxfAssociativeGeometryOutputInspected = false;
        m_dxfAssociativeValueSources.clear();
        m_dxfAssociativeValueOutputProofs.clear();
        m_dxfAssociativeValueSourceOwner = nullptr;
        m_dxfAssociativeValueSourceGeneration = 0u;
        m_dxfAssociativeValueSourceBytes = 0u;
        m_dxfAssociativeValueOutputInspected = false;
        m_dwgAssociativeVariableSources.clear();
        m_dwgAssociativeVariableNetworks.clear();
        m_dwgAssociativeVariableDictionaries.clear();
        m_dwgAssociativeVariableOutputProofs.clear();
        m_dwgAssociativeVariableGraphOutputProofs.clear();
        m_dwgAssociativeVariableSourceOwner = nullptr;
        m_dwgAssociativeVariableSourceGeneration = 0u;
        m_dwgAssociativeVariableSourceBytes = 0u;
        m_dwgAssociativeVariableOutputVersion = DRW::UNKNOWNV;
        m_dwgAssociativeVariableOutputBinary = false;
        m_dwgAssociativeVariablesInspected = false;
        m_dwgAssociativeDimensionDependencies.clear();
        m_dwgAssociativeDimensionDependencyOutputProofs.clear();
        m_dwgAssociativeDimensionDependencySourceOwner = nullptr;
        m_dwgAssociativeDimensionDependencySourceGeneration = 0u;
        m_dwgAssociativeDimensionDependencySourceBytes = 0u;
        m_dwgAssociativeDimensionDependencyOutputVersion = DRW::UNKNOWNV;
        m_dwgAssociativeDimensionDependencyOutputBinary = false;
        m_dwgAssociativeDimensionDependenciesInspected = false;
        m_extensionDictionaryWithDefaultHandles.clear();
        m_extensionPlaceholderHandles.clear();
        m_extensionXRecordHandles.clear();
        m_extensionDictionaryVarHandles.clear();
        m_customDxfDictionaryVarHandles.clear();
        m_extensionScaleHandles.clear();
        m_extensionMLineStyleHandles.clear();
        m_extensionMLeaderStyleHandles.clear();
        m_extensionVisualStyleHandles.clear();
        m_extensionDbColorHandles.clear();
        m_extensionMaterialHandles.clear();
        m_extensionMaterialSources.clear();
        m_extensionMaterialDictionaryHandles.clear();
        m_extensionMaterialDictionaries.clear();
        m_extensionMaterialSourceOwner = nullptr;
        m_extensionMaterialSourceVersion = DRW::UNKNOWNV;
        m_extensionMaterialSourceGeneration = 0u;
        m_extensionMaterialSourceBytes = 0u;
        m_extensionTableStyleHandles.clear();
        m_dwgTableStyleOutputSources.clear();
        m_dwgTableStyleDictionarySources.clear();
        m_dwgTableStyleCellMapDictionarySources.clear();
        m_dwgTableStyleCellMapSources.clear();
        m_dwgTableStyleNamedObjectDictionarySource = DRW_Dictionary{};
        m_dwgTableStyleRootSourceCaptured = false;
        m_dwgTableStyleOutputSourceOwner = nullptr;
        m_dwgTableStyleOutputSourceVersion = DRW::UNKNOWNV;
        m_dwgTableStyleOutputSourceGeneration = 0u;
        m_dwgTableStylesInspected = false;
        m_dwgDetailViewStyleOutputSources.clear();
        m_dwgSectionViewStyleOutputSources.clear();
        m_dwgModelDocViewStyleDictionarySources.clear();
        m_dwgModelDocViewStyleXRecordSources.clear();
        m_dwgModelDocViewStyleNamedObjectDictionarySource = DRW_Dictionary{};
        m_dwgModelDocViewStyleOutputOwner = nullptr;
        m_dwgModelDocViewStyleOutputGeneration = 0u;
        m_dwgModelDocViewStyleRootCaptured = false;
        m_dwgModelDocViewStylesInspected = false;
        m_dwgDictionaryDefaultOutputSources.clear();
        m_dwgDictionaryDefaultOutputSourceOwner = nullptr;
        m_dwgDictionaryDefaultOutputSourceVersion = DRW::UNKNOWNV;
        m_dwgDictionaryDefaultOutputGeneration = 0u;
        m_dwgDictionaryDefaultOutputInspected = false;
        m_extensionCellStyleMapHandles.clear();
        m_extensionTableStyleBaseIds.clear();
        m_extensionDetailViewStyleHandles.clear();
        m_extensionSectionViewStyleHandles.clear();
        m_extensionPlotSettingsHandles.clear();
        m_extensionRasterVariablesHandles.clear();
        m_extensionWipeoutVariablesHandles.clear();
        m_extensionSunStudyHandles.clear();
        m_extensionRenderSettingsHandles.clear();
        if (m_extensionGraphFailure == ExtensionGraphFailure::None) {
            m_extensionGraphFailure = reason;
            if (!detail.empty()) {
                m_extensionGraphFailureDetail = detail;
            } else {
                m_extensionGraphFailureDetail = inventoryFamily;
                if (activeGraphHandle != 0u
                    && activeGraphHandle != DRW::NoHandle) {
                    m_extensionGraphFailureDetail += " at handle ";
                    m_extensionGraphFailureDetail +=
                        std::to_string(activeGraphHandle);
                    m_extensionGraphFailureDetail += " during ";
                    m_extensionGraphFailureDetail += activeGraphPhase;
                    if (activeGraphSourceHandle != 0u
                        && activeGraphSourceHandle != DRW::NoHandle) {
                        m_extensionGraphFailureDetail += " from handle ";
                        m_extensionGraphFailureDetail +=
                            std::to_string(activeGraphSourceHandle);
                    }
                }
            }
        }
        return false;
    };
    const auto examineEdge = [this, &reject]() {
        if (m_extensionGraphStats.examinedEdges >= m_extensionGraphLimits.maxEdges)
            return reject(ExtensionGraphFailure::EdgeLimit);
        ++m_extensionGraphStats.examinedEdges;
        return true;
    };
    const auto examineSourceRecord = [this, &reject]() {
        if (m_extensionGraphStats.sourceRecords >= m_extensionGraphLimits.maxSourceRecords)
            return reject(ExtensionGraphFailure::SourceRecordLimit);
        ++m_extensionGraphStats.sourceRecords;
        return true;
    };
    const auto preflightEdgeCandidateCount = [this, &reject](
            std::size_t candidateCount, const char* detail) {
        if (m_extensionGraphStats.examinedEdges
                > m_extensionGraphLimits.maxEdges
            || candidateCount > m_extensionGraphLimits.maxEdges
                - m_extensionGraphStats.examinedEdges)
            return reject(ExtensionGraphFailure::EdgeLimit, detail);
        return true;
    };
    const auto examineXRecordPayloadSlot = [this, &reject]() {
        if (m_extensionGraphStats.inspectedXRecordPayloadSlots
            >= m_extensionGraphLimits.maxXRecordPayloadSlots)
            return reject(ExtensionGraphFailure::XRecordPayloadLimit,
                "XRECORD payload-slot inspection limit");
        ++m_extensionGraphStats.inspectedXRecordPayloadSlots;
        return true;
    };
    if (data == nullptr)
        return reject();

    if (data->sourceFormat == dx_source_format::DWG
        && data->sourceVersion == DRW::AC1024) {
        std::uint32_t controlHandle = 0u;
        std::uint32_t dictionaryHandle = 0u;
        if (!data->getLayerTableControlExtensionDictionary(
                controlHandle, dictionaryHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "Layer TABLE control identity or LAYER membership is incomplete");
        if (dictionaryHandle != 0u
            && !hasCurrentDwgLayerControlSourceProof(*data))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "AC1024 LAYER_CONTROL XDictionary requires the current adapter-session source-frame proof");
    }

    if (data->sourceFormat == dx_source_format::DWG
        && data->importGeneration != 0u) {
        const auto color = data->dwgDbColorObjects.lower_bound(
            {data->importGeneration, 0u});
        if (color != data->dwgDbColorObjects.end()
            && color->first.first == data->importGeneration) {
            inventoryFamily = "DBCOLOR source/output qualification";
            if (!hasUnchangedDwgDbColorEedDependencies(*data))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DWG DBCOLOR source EED, APPID, or LAYER dependency is missing, ambiguous, or modified");
        }
    }
    if (data->sourceFormat == dx_source_format::DXF
        && data->dxfDbColorCaptureFailed)
        return reject(ExtensionGraphFailure::InvalidGraph,
            "DXF DBCOLOR typed source identity capture is incomplete");
    if (data->sourceFormat == dx_source_format::DXF
        && data->dxfDbColorRawCaptureFailed)
        return reject(ExtensionGraphFailure::InvalidGraph,
            "DXF DBCOLOR raw source identity capture is incomplete");
    if (data->sourceFormat == dx_source_format::DXF) {
        std::size_t typedRecords = 0u;
        std::size_t rawRecords = 0u;
        const auto typedBegin = data->dxfDbColorObjects.lower_bound(
            {data->importGeneration, 0u});
        for (auto typed = typedBegin;
             typed != data->dxfDbColorObjects.end()
                 && typed->first.first == data->importGeneration;
             ++typed) {
            ++typedRecords;
            const auto raw = data->dxfDbColorRawObjects.find(typed->first);
            if (typed->second.handle != typed->first.second
                || raw == data->dxfDbColorRawObjects.end()
                || raw->second.handle != typed->first.second
                || raw->second.parentHandle != typed->second.parentHandle
                || !asciiIdentifierEquals(raw->second.name, "DBCOLOR")
                || raw->second.m_version != data->sourceVersion)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DXF DBCOLOR typed identity lacks one matching raw source carrier");
        }
        const auto rawBegin = data->dxfDbColorRawObjects.lower_bound(
            {data->importGeneration, 0u});
        for (auto raw = rawBegin;
             raw != data->dxfDbColorRawObjects.end()
                 && raw->first.first == data->importGeneration;
             ++raw)
            ++rawRecords;
        if (typedRecords != rawRecords)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DXF DBCOLOR typed/raw source carrier census differs");
    }
    if (data->sourceFormat == dx_source_format::DXF
        && data->dxfRasterVariablesCaptureFailed)
        return reject(ExtensionGraphFailure::InvalidGraph,
            "DXF RASTERVARIABLES source identity capture is incomplete");

    std::uint64_t headerPlotStyleHandle = 0;
    bool hasHeaderPlotStyleHandle = false;
    if (!data->headerC.getDxfPlotStyleIdHandle(
            headerPlotStyleHandle, hasHeaderPlotStyleHandle))
        return reject(ExtensionGraphFailure::InvalidGraph,
            "HEADER $CEPSNID is malformed or ambiguous");
    const bool hasNonNullHeaderPlotStyle = hasHeaderPlotStyleHandle
        && headerPlotStyleHandle != 0;
    if (hasNonNullHeaderPlotStyle) {
        const auto dollarType = data->headerC.vars.find("$CEPSNTYPE");
        const auto bareType = data->headerC.vars.find("CEPSNTYPE");
        const auto type = dollarType != data->headerC.vars.end()
            ? dollarType : bareType;
        if (headerPlotStyleHandle
                > (std::numeric_limits<std::uint32_t>::max)()
            || (dollarType != data->headerC.vars.end()
                && bareType != data->headerC.vars.end())
            || type == data->headerC.vars.end() || type->second == nullptr
            || type->second->type() != DRW_Variant::INTEGER
            || type->second->content.i != 3)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "HEADER $CEPSNID requires a representable group-390 target and $CEPSNTYPE 3");
    }

    try {
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> dictionaries;
        std::unordered_map<std::uint32_t, const DRW_SortEntsTable*>
            sortEntsOutput;
        std::unordered_map<std::uint32_t, const DRW_Group*> groups;
        std::unordered_map<std::uint32_t,
                           const DRW_DictionaryWithDefault*>
            dictionariesWithDefault;
        std::unordered_map<std::uint32_t, const DRW_AcDbPlaceholder*>
            placeholders;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawDictionariesWithDefault;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawPlaceholders;
        std::unordered_map<std::uint32_t, const DRW_XRecord*> xrecords;
        std::unordered_map<std::uint32_t, const DRW_Material*> materials;
        std::unordered_map<std::uint32_t,
                           const DRW_UnderlayDefinition*>
            underlayDefinitions;
        std::unordered_map<std::uint32_t,
                           const DRW_AssociativeObject*> associativeRecords;
        std::unordered_map<std::uint32_t,
                           const DRW_DimensionAssociation*>
            dimensionAssociations;
        std::unordered_map<std::uint32_t,
                           const DRW_DynamicBlockObject*>
            dynamicBlockObjectsByHandle;
        std::unordered_map<std::uint32_t, const DRW_Entity*>
            associativeEntityTargets;
        std::unordered_map<std::uint32_t, const DRW_DictionaryVar*> dictionaryVars;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawDictionaryVars;
        std::unordered_map<std::uint32_t, const DRW_Scale*> scales;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawScales;
        std::unordered_map<std::uint32_t, const DRW_MLineStyle*> mlineStyles;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawMLineStyles;
        std::unordered_map<std::uint32_t, const DRW_MLeaderStyle*> mleaderStyles;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawMLeaderStyles;
        std::unordered_map<std::uint32_t, const DRW_VisualStyle*> visualStyles;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawVisualStyles;
        std::unordered_map<std::uint32_t, const DRW_TableStyle*> tableStyles;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawTableStyles;
        std::unordered_map<std::uint32_t, const DRW_CellStyleMap*>
            cellStyleMaps;
        std::unordered_map<std::uint32_t, const DRW_CellStyleMap*>
            cellStyleMapDxfBaselines;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawCellStyleMaps;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawCellStyleMapDxfBaselines;
        std::unordered_map<std::uint32_t, const DRW_DetailViewStyle*>
            detailViewStyles;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawDetailViewStyles;
        std::unordered_map<std::uint32_t, const DRW_SectionViewStyle*>
            sectionViewStyles;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawSectionViewStyles;
        std::unordered_map<std::uint32_t, const DRW_PlotSettings*> plotSettings;
        std::unordered_map<std::uint32_t, const DRW_RasterVariables*>
            rasterVariables;
        std::unordered_map<std::uint32_t, const DRW_WipeoutVariables*>
            wipeoutVariables;
        std::unordered_map<std::uint32_t, const DRW_SunStudy*> sunStudies;
        std::unordered_map<std::uint32_t, const DRW_RenderSettings*> renderSettings;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawRenderSettings;
        std::unordered_map<std::uint32_t,
                           const DRW_BlockRepresentationData*>
            blockRepresentationData;
        std::unordered_map<std::uint32_t, const DRW_DbColor*> dbColors;
        std::unordered_set<std::uint32_t> sourceHandles;
        std::unordered_set<std::uint32_t> selectedAcdsHistoryOwners;
        std::unordered_set<std::uint32_t> sourceEntityHandles;
        std::unordered_set<std::uint32_t> layerHandles;
        std::unordered_set<std::uint32_t> linetypeHandles;
        std::unordered_set<std::uint32_t> groupReferenceHandles;
        std::unordered_map<std::uint32_t, const DRW_TableEntry*> imageDefinitionOwners;
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> generatedDictionaryOwners;
        std::map<dx_data::ImageDefinitionKey, dx_data::ImageDefinitionKey> sourceImageReactors;
        const DRW_Dictionary* rootedImageDictionary = nullptr;
        const DRW_Dictionary* rootedGroupDictionary = nullptr;
        std::unordered_set<std::uint32_t> backgroundHandles;
        std::unordered_set<std::uint32_t> blockDelimiterHandles;
        std::unordered_set<std::uint32_t> blockRecordHandles;
        std::unordered_map<std::uint32_t, std::uint32_t>
            extensionDictionaryOwners;
        std::unordered_map<std::uint32_t,
            ExtensionDictionaryOwnerSource::Kind> extensionOwnerKinds;
        if (includeNamedObjectRoot && data->hasNamedObjectDictionary) {
            inventoryFamily = "named-object dictionary root";
            const std::uint32_t rootHandle =
                data->namedObjectDictionary.handle;
            if (rootHandle == 0 || rootHandle == DRW::NoHandle
                || !sourceHandles.insert(rootHandle).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate NOD handle "
                    + std::to_string(rootHandle));
        }
        inventoryFamily = "LAYER records";
        for (const DRW_Layer& layer : data->layers) {
            if (!examineSourceRecord())
                return false;
            if (layer.handle != 0u && layer.handle != DRW::NoHandle
                && !layerHandles.insert(layer.handle).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "duplicate LAYER source handle "
                    + std::to_string(layer.handle));
        }
        inventoryFamily = "LTYPE records";
        for (const DRW_LType& lineType : data->lineTypes) {
            if (!examineSourceRecord())
                return false;
            if (lineType.handle == 0)
                continue;
            if (!sourceHandles.insert(lineType.handle).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "duplicate source handle " + std::to_string(lineType.handle)
                    + " while indexing LTYPE records");
            linetypeHandles.insert(lineType.handle);
        }
        inventoryFamily = "associative object identities";
        const std::vector<DRW_AssociativeObject>* associativeObjects = nullptr;
        if (data->sourceFormat == dx_source_format::DWG)
            associativeObjects = &data->dwgAssociativeObjects;
        else if (data->sourceFormat == dx_source_format::DXF)
            associativeObjects = &data->associativeObjects;
        if (associativeObjects != nullptr) {
            for (const DRW_AssociativeObject& object : *associativeObjects) {
                if (!examineSourceRecord())
                    return false;
                if (object.handle == 0u || object.handle == DRW::NoHandle
                    || !sourceHandles.insert(object.handle).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "invalid, duplicate, or colliding associative source handle "
                        + std::to_string(object.handle));
                if (!associativeRecords.emplace(object.handle, &object).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "duplicate associative source handle "
                        + std::to_string(object.handle));
            }
        }
        if (data->sourceFormat == dx_source_format::DWG) {
            inventoryFamily = "DWG DIMASSOC identities";
            if (data->dimensionAssociationCaptureFailed)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DWG DIMASSOC callback capture is incomplete");
            const auto first = data->dwgDimensionAssociations.lower_bound(
                {data->importGeneration, 0u});
            for (auto current = first;
                 current != data->dwgDimensionAssociations.end()
                     && current->first.first == data->importGeneration;
                 ++current) {
                if (!examineSourceRecord())
                    return false;
                const DRW_DimensionAssociation& association =
                    current->second;
                if (data->importGeneration == 0u
                    || current->first.second == 0u
                    || current->first.second == DRW::NoHandle
                    || association.handle != current->first.second
                    || !sourceHandles.insert(association.handle).second
                    || !dimensionAssociations.emplace(
                        association.handle, &association).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "invalid, duplicate, or colliding DWG DIMASSOC identity "
                        + std::to_string(current->first.second));
            }
        }
        const bool allowDxfAssociativeTraversal =
            data->sourceFormat == dx_source_format::DXF
            && data->sourceVersion == DRW::AC1024
            && hasCompleteDxfAssociativeCarrierPairs(*data);
        const bool hasGeometryDependencies = associativeObjects != nullptr
            && std::any_of(associativeObjects->begin(),
                           associativeObjects->end(),
                [](const DRW_AssociativeObject& object) {
                    return layoutSymbolKey(object.m_recordName)
                        == "ACDBASSOCGEOMDEPENDENCY";
                });
        if (hasGeometryDependencies
            && (data->sourceFormat == dx_source_format::DWG
                || allowDxfAssociativeTraversal)) {
            inventoryFamily = "associative geometry-dependent entity targets";
            const auto indexEntityTargets = [&](const dx_ifaceBlock* block) {
                if (block == nullptr)
                    return true;
                for (const DRW_Entity* entity : block->ent) {
                    if (!examineSourceRecord())
                        return false;
                    if (entity == nullptr)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "null entity in associative dependency target inventory");
                    if (entity->handle == 0u
                        || entity->handle == DRW::NoHandle)
                        continue;
                    if (!associativeEntityTargets.emplace(
                            entity->handle, entity).second)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "duplicate entity identity in associative dependency target inventory: "
                            + std::to_string(entity->handle));
                }
                return true;
            };
            if (!indexEntityTargets(data->mBlock))
                return false;
            for (const dx_ifaceBlock* block : data->blocks) {
                if (block != data->mBlock && !indexEntityTargets(block))
                    return false;
            }
        }
        inventoryFamily = "DICTIONARY records";
        for (const DRW_Dictionary& dictionary : data->dictionaries) {
            if (!examineSourceRecord())
                return false;
            if (dictionary.handle == 0)
                continue;
            if (!sourceHandles.insert(dictionary.handle).second
                || !dictionaries.emplace(dictionary.handle, &dictionary).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "duplicate or ambiguous DICTIONARY handle "
                    + std::to_string(dictionary.handle));
        }
        inventoryFamily = "point-cloud definition/reactor identities";
        for (const DRW_PointCloudDef& object :
             data->pointCloudDefinitions) {
            if (!examineSourceRecord())
                return false;
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !sourceHandles.insert(object.handle).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or colliding point-cloud object source handle "
                    + std::to_string(object.handle));
        }
        inventoryFamily = "UNDERLAY definition identities";
        for (const auto& definition : data->underlayDefinitions) {
            if (definition.first.first != data->importGeneration)
                continue;
            if (!examineSourceRecord())
                return false;
            if (definition.first.second == 0u
                || definition.first.second == DRW::NoHandle
                || definition.second.handle != definition.first.second
                || definition.second.kind < DRW_UnderlayDefinition::PDF
                || definition.second.kind > DRW_UnderlayDefinition::DWF
                || definition.second.filename.empty()
                || !sourceHandles.insert(definition.first.second).second
                || !underlayDefinitions.emplace(
                    definition.first.second, &definition.second).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate UNDERLAY definition identity");
        }
        inventoryFamily = "SORTENTSTABLE output identities";
        sortEntsOutput.reserve(m_sortEmissionTables.size());
        for (const DRW_SortEntsTable& table : m_sortEmissionTables) {
            if (!examineSourceRecord()
                || table.handle == 0u || table.handle == DRW::NoHandle
                || !sortEntsOutput.emplace(table.handle, &table).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate SORTENTSTABLE output identity");
        }
        if (data->sourceFormat == dx_source_format::DXF
            || data->sourceFormat == dx_source_format::DWG) {
            inventoryFamily = "MATERIAL identity and common-metadata owners";
            for (const auto& material : data->materials) {
                if (!examineSourceRecord()) return false;
                if (material.handle == 0u || material.handle == DRW::NoHandle
                    || !sourceHandles.insert(material.handle).second
                    || !materials.emplace(material.handle, &material).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "invalid or colliding MATERIAL source identity");
            }
        }
        if (data->sourceFormat == dx_source_format::DWG) {
            inventoryFamily = "DBCOLOR identity and common-metadata owners";
            for (const auto& color : data->dwgDbColorObjects) {
                if (color.first.first != data->importGeneration)
                    continue;
                if (!examineSourceRecord())
                    return false;
                if (color.first.second == 0u
                    || color.first.second == DRW::NoHandle
                    || color.second.handle != color.first.second
                    || !sourceHandles.insert(color.first.second).second
                    || !dbColors.emplace(color.first.second,
                        &color.second).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "invalid or colliding DBCOLOR source identity");
            }
        } else if (data->sourceFormat == dx_source_format::DXF) {
            inventoryFamily = "DXF DBCOLOR typed graph identities";
            for (const auto& color : data->dxfDbColorObjects) {
                if (color.first.first != data->importGeneration)
                    continue;
                if (!examineSourceRecord())
                    return false;
                if (color.first.second == 0u
                    || color.first.second == DRW::NoHandle
                    || color.second.handle != color.first.second
                    || !sourceHandles.insert(color.first.second).second
                    || !dbColors.emplace(color.first.second,
                        &color.second).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "invalid or colliding DXF DBCOLOR source identity");
            }
        }
        inventoryFamily = "GROUP common-metadata owners";
        for (const DRW_Group& group : data->groups) {
            if (!examineSourceRecord()) return false;
            if (group.handle == 0u || group.handle == DRW::NoHandle) {
                if (group.xDictHandle != 0u || !group.reactorHandles.empty())
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "GROUP common metadata requires an addressable source owner");
                continue;
            }
            if (!sourceHandles.insert(group.handle).second
                || !groups.emplace(group.handle, &group).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "duplicate GROUP source handle in extension inventory");
        }
        if (!groups.empty()) {
            // GROUP bodies are emitted by the codec, outside this extension
            // DFS. XRECORD references may name them only through a unique,
            // reciprocal NOD -> ACAD_GROUP dictionary -> GROUP identity.
            // Build the join once: do not scan all keys per payload reference.
            const DRW_Dictionary* groupDictionary = nullptr;
            std::size_t nameBytes = 0u;
            if (data->hasNamedObjectDictionary) {
                if (!preflightEdgeCandidateCount(data->namedObjectDictionary.m_entries.size(),
                        "GROUP reference NOD lookup limit")) return false;
                for (const auto& entry : data->namedObjectDictionary.m_entries) {
                    if (!examineEdge()) return false;
                    if (!addStringPayloadBytes(entry.m_name, nameBytes))
                        return reject(ExtensionGraphFailure::SourceRecordLimit, "GROUP reference name byte budget");
                }
                // Bound names before the root validator normalizes them.
                if (validateNamedObjectRootForExport(*data, "ACAD_GROUP", true)) {
                    for (const auto& entry : data->namedObjectDictionary.m_entries) {
                        if (asciiIdentifierEquals(entry.m_name, "ACAD_GROUP")) {
                            const auto found = dictionaries.find(entry.m_handle);
                            if (found != dictionaries.end()) groupDictionary = found->second;
                        }
                    }
                }
            }
            rootedGroupDictionary = groupDictionary;
            std::unordered_map<std::uint32_t, const DRW_Dictionary::Entry*> entries;
            std::unordered_set<std::string> names;
            bool complete = groupDictionary != nullptr && !groupDictionary->countCap
                && (groupDictionary->hasCompleteDwgEntries() || groupDictionary->hasCompleteDxfEntries());
            if (complete) {
                if (!preflightEdgeCandidateCount(groupDictionary->m_entries.size(),
                        "GROUP reference dictionary lookup limit")) return false;
                for (const auto& entry : groupDictionary->m_entries) {
                    if (!examineEdge()) return false;
                    if (!addStringPayloadBytes(entry.m_name, nameBytes))
                        return reject(ExtensionGraphFailure::SourceRecordLimit, "GROUP reference name byte budget");
                    if (entry.m_handle == 0u || entry.m_name.empty()
                        || !entries.emplace(entry.m_handle, &entry).second
                        || !names.insert(layoutSymbolKey(entry.m_name)).second) complete = false;
                }
            }
            inventoryFamily = "GROUP reference targets";
            for (const auto& group : data->groups) {
                if (group.handle == 0u || group.handle == DRW::NoHandle) continue;
                if (!complete || data->groupCaptureFailed || data->groupNameResolutionFailed) continue;
                if (!addStringPayloadBytes(group.name, nameBytes))
                    return reject(ExtensionGraphFailure::SourceRecordLimit, "GROUP reference name byte budget");
                const auto entry = entries.find(group.handle);
                if (entry != entries.end() && group.parentHandle == groupDictionary->handle
                    && group.name == entry->second->m_name)
                    groupReferenceHandles.insert(group.handle);
            }
        }
        inventoryFamily = "DICTIONARYWDFLT records";
        for (const DRW_DictionaryWithDefault& dictionary :
             data->dictionaryWithDefaults) {
            if (!examineSourceRecord())
                return false;
            if (dictionary.handle == 0 || dictionary.handle == DRW::NoHandle
                || !sourceHandles.insert(dictionary.handle).second
                || !dictionariesWithDefault.emplace(dictionary.handle,
                                                      &dictionary).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate DICTIONARYWDFLT handle "
                    + std::to_string(dictionary.handle));
        }
        inventoryFamily = "raw DICTIONARYWDFLT carrier records";
        for (const DRW_RawDxfObject& object :
             data->rawDictionaryWithDefaults) {
            if (!examineSourceRecord())
                return false;
            const auto typed = dictionariesWithDefault.find(object.handle);
            const std::string name = normalizedObjectName(object.name);
            if ((name != "DICTIONARYWDFLT"
                 && name != "ACDBDICTIONARYWDFLT")
                || !visualStyleRawIdentityMatches(object)
                || typed == dictionariesWithDefault.end()
                || typed->second->parentHandle != object.parentHandle
                || !rawDictionariesWithDefault.emplace(object.handle,
                                                        &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw DICTIONARYWDFLT carrier identity/owner mismatch at handle "
                    + std::to_string(object.handle));
        }
        inventoryFamily = "ACDBPLACEHOLDER records";
        for (const DRW_AcDbPlaceholder& placeholder : data->placeholders) {
            if (!examineSourceRecord())
                return false;
            if (placeholder.handle == 0
                || placeholder.handle == DRW::NoHandle
                || !sourceHandles.insert(placeholder.handle).second
                || !placeholders.emplace(placeholder.handle,
                                         &placeholder).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate ACDBPLACEHOLDER handle "
                    + std::to_string(placeholder.handle));
        }
        inventoryFamily = "raw ACDBPLACEHOLDER carrier records";
        for (const DRW_RawDxfObject& object : data->rawPlaceholders) {
            if (!examineSourceRecord())
                return false;
            const std::string name = normalizedObjectName(object.name);
            if (name != "ACDBPLACEHOLDER"
                || object.handle == 0 || object.handle == DRW::NoHandle
                || !sourceHandles.insert(object.handle).second
                || !rawPlaceholders.emplace(object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate raw ACDBPLACEHOLDER handle "
                    + std::to_string(object.handle));
        }
        const bool typedDwgDictionaryDefaultRoute =
            data->sourceFormat == dx_source_format::DWG;
        const bool hasDictionaryDefaultRecords =
            !dictionariesWithDefault.empty() || !placeholders.empty()
            || !rawDictionariesWithDefault.empty() || !rawPlaceholders.empty();
        if (hasNonNullHeaderPlotStyle
            && dictionariesWithDefault.size() != 1u)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "HEADER $CEPSNID requires one closed ACAD_PLOTSTYLENAME default object");
        if (hasDictionaryDefaultRecords
            && data->sourceFormat != dx_source_format::DWG
            && data->sourceFormat != dx_source_format::DXF)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DICTIONARYWDFLT requires an identified DXF or DWG source");
        if ((typedDwgDictionaryDefaultRoute
             && (!rawDictionariesWithDefault.empty()
                 || !rawPlaceholders.empty()))
            || (!typedDwgDictionaryDefaultRoute
                && (rawDictionariesWithDefault.size()
                        != dictionariesWithDefault.size()
                    || !placeholders.empty()))) {
            inventoryFamily = "DICTIONARYWDFLT/PLACEHOLDER origin carriers";
            return reject();
        }
        if ((!dictionariesWithDefault.empty() || !placeholders.empty()
             || !rawDictionariesWithDefault.empty()
             || !rawPlaceholders.empty())
            && !data->hasSingleSuccessfulDictionaryDefaultImport()) {
            inventoryFamily = "DICTIONARYWDFLT/PLACEHOLDER import evidence";
            return reject(ExtensionGraphFailure::InvalidGraph,
                "dictionary-default output requires one successful import receipt");
        }
        if ((dictionariesWithDefault.empty()
             && (!placeholders.empty() || !rawDictionariesWithDefault.empty()
                 || !rawPlaceholders.empty()))
            || (!dictionariesWithDefault.empty()
                && rawDictionariesWithDefault.size()
                    != (typedDwgDictionaryDefaultRoute
                        ? 0u : dictionariesWithDefault.size())))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "orphan dictionary-default carrier records are not exportable");
        if (!dictionariesWithDefault.empty()) {
            if (dictionariesWithDefault.size() != 1u
                || (typedDwgDictionaryDefaultRoute
                    ? placeholders.size() != 1u
                    : rawPlaceholders.size() != 1u))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "only one complete rooted DICTIONARYWDFLT/default PLACEHOLDER pair is supported");
            if (!includeNamedObjectRoot || !data->hasNamedObjectDictionary)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DICTIONARYWDFLT requires the validated NOD root");
            const DRW_DictionaryWithDefault& dictionary =
                *dictionariesWithDefault.begin()->second;
            std::size_t canonicalRootEntries = 0;
            std::size_t aliases = 0;
            if (!preflightEdgeCandidateCount(
                    data->namedObjectDictionary.m_entries.size(),
                    "DICTIONARYWDFLT NOD entry inspection limit"))
                return false;
            for (const DRW_Dictionary::Entry& entry :
                 data->namedObjectDictionary.m_entries) {
                if (entry.m_handle != dictionary.handle)
                    continue;
                ++aliases;
                if (normalizedObjectName(entry.m_name)
                    == "ACAD_PLOTSTYLENAME")
                    ++canonicalRootEntries;
            }
            if (canonicalRootEntries != 1u || aliases != 1u)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DICTIONARYWDFLT must be rooted exactly once by ACAD_PLOTSTYLENAME");
            const std::uint32_t defaultHandle =
                dictionary.m_defaultEntryHandle;
            if (hasNonNullHeaderPlotStyle
                && headerPlotStyleHandle != defaultHandle)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "HEADER $CEPSNID does not target the admitted default PLACEHOLDER");
            if (typedDwgDictionaryDefaultRoute) {
                const auto placeholder = placeholders.find(defaultHandle);
                if (placeholder == placeholders.end()
                    || placeholder->second->parentHandle != dictionary.handle
                    || placeholder->second->xDictHandle != 0
                    || placeholder->second->reactorHandles.size() > 1u
                    || (!placeholder->second->reactorHandles.empty()
                        && placeholder->second->reactorHandles.front()
                            != dictionary.handle)
                    || !placeholder->second->appData.empty()
                    || !placeholder->second->extData.empty())
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "DWG default PLACEHOLDER reactors must resolve only to its admitted owner dictionary");
            } else {
                const auto placeholder = rawPlaceholders.find(defaultHandle);
                if (placeholder == rawPlaceholders.end()
                    || placeholder->second->parentHandle != dictionary.handle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "DXF default PLACEHOLDER must be raw-retained under its DICTIONARYWDFLT owner");
                RawAcDbPlaceholderReferences references;
                if (!parseRawAcDbPlaceholderReferences(
                        *placeholder->second, references)
                    || references.owner != dictionary.handle
                    || references.reactors.size() > 1u
                    || (!references.reactors.empty()
                        && references.reactors.front() != dictionary.handle))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "raw default PLACEHOLDER references must resolve only to its admitted owner dictionary");
            }
        }
        inventoryFamily = "XRECORD records";
        for (const DRW_XRecord& record : data->xRecords) {
            if (!examineSourceRecord())
                return false;
            if (record.handle == 0)
                continue;
            if (!sourceHandles.insert(record.handle).second
                || !xrecords.emplace(record.handle, &record).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "duplicate or ambiguous XRECORD handle "
                    + std::to_string(record.handle));
        }
        inventoryFamily = "DICTIONARYVAR records";
        for (const DRW_DictionaryVar& value : data->dictionaryVars) {
            if (!examineSourceRecord())
                return false;
            if (value.handle == 0)
                continue;
            if (value.handle == DRW::NoHandle
                || !sourceHandles.insert(value.handle).second
                || !dictionaryVars.emplace(value.handle, &value).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate DICTIONARYVAR handle "
                    + std::to_string(value.handle));
        }
        inventoryFamily = "SCALE records";
        for (const DRW_Scale& value : data->scales) {
            if (!examineSourceRecord())
                return false;
            if (value.handle == 0)
                continue;
            if (value.handle == DRW::NoHandle
                || !sourceHandles.insert(value.handle).second
                || !scales.emplace(value.handle, &value).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate SCALE handle "
                    + std::to_string(value.handle));
        }
        inventoryFamily = "MLINESTYLE records";
        for (const DRW_MLineStyle& style : data->mLineStyles) {
            if (!examineSourceRecord())
                return false;
            if (style.handle == 0 || style.handle == DRW::NoHandle
                || !sourceHandles.insert(style.handle).second
                || !mlineStyles.emplace(style.handle, &style).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate MLINESTYLE handle "
                    + std::to_string(style.handle));
        }
        inventoryFamily = "MLEADERSTYLE records";
        for (const DRW_MLeaderStyle& style : data->mLeaderStyles) {
            if (!examineSourceRecord())
                return false;
            if (style.handle == 0 || style.handle == DRW::NoHandle
                || !sourceHandles.insert(style.handle).second
                || !mleaderStyles.emplace(style.handle, &style).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate MLEADERSTYLE handle "
                    + std::to_string(style.handle));
        }
        inventoryFamily = "raw named-resource carrier records";
        for (const DRW_RawDxfObject& object : data->rawNamedResourceObjects) {
            if (!examineSourceRecord())
                return false;
            const std::string_view name(object.name);
            if (asciiIdentifierEquals(name, "DICTIONARYVAR")) {
                const auto typed = dictionaryVars.find(object.handle);
                if (!visualStyleRawIdentityMatches(object)
                    || typed == dictionaryVars.end()
                    || typed->second->parentHandle != object.parentHandle
                    || !rawDictionaryVars.emplace(object.handle, &object).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "raw DICTIONARYVAR carrier identity/owner mismatch at handle "
                        + std::to_string(object.handle));
            } else if (asciiIdentifierEquals(name, "SCALE")) {
                const auto typed = scales.find(object.handle);
                if (!visualStyleRawIdentityMatches(object)
                    || typed == scales.end()
                    || typed->second->parentHandle != object.parentHandle
                    || !rawScales.emplace(object.handle, &object).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "raw SCALE carrier identity/owner mismatch at handle "
                        + std::to_string(object.handle));
            } else if (asciiIdentifierEquals(name, "MLINESTYLE")) {
                const auto typed = mlineStyles.find(object.handle);
                if (!visualStyleRawIdentityMatches(object)
                    || typed == mlineStyles.end()
                    || typed->second->parentHandle != object.parentHandle
                    || !rawMLineStyles.emplace(object.handle, &object).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "raw MLINESTYLE carrier identity/owner mismatch at handle "
                        + std::to_string(object.handle));
            } else if (asciiIdentifierEquals(name, "MLEADERSTYLE")) {
                const auto typed = mleaderStyles.find(object.handle);
                if (!visualStyleRawIdentityMatches(object)
                    || typed == mleaderStyles.end()
                    || typed->second->parentHandle != object.parentHandle
                    || !rawMLeaderStyles.emplace(object.handle, &object).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "raw MLEADERSTYLE carrier identity/owner mismatch at handle "
                        + std::to_string(object.handle));
            } else {
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw named-resource carrier has an unsupported family at handle "
                    + std::to_string(object.handle));
            }
        }
        const bool typedDwgDictionaryVarRoute =
            data->sourceFormat == dx_source_format::DWG;
        if ((typedDwgDictionaryVarRoute && !rawDictionaryVars.empty())
            || (!typedDwgDictionaryVarRoute
                && rawDictionaryVars.size() != dictionaryVars.size())) {
            inventoryFamily = "DICTIONARYVAR carrier coverage";
            return reject();
        }
        const bool typedDwgScaleRoute =
            data->sourceFormat == dx_source_format::DWG;
        if ((typedDwgScaleRoute && !rawScales.empty())
            || (!typedDwgScaleRoute && rawScales.size() != scales.size())) {
            inventoryFamily = "SCALE carrier coverage";
            return reject();
        }
        const bool typedDwgMLineStyleRoute =
            data->sourceFormat == dx_source_format::DWG;
        if ((typedDwgMLineStyleRoute && !rawMLineStyles.empty())
            || (!typedDwgMLineStyleRoute
                && rawMLineStyles.size() != mlineStyles.size())) {
            inventoryFamily = "MLINESTYLE carrier coverage";
            return reject();
        }
        const bool typedDwgMLeaderStyleRoute =
            data->sourceFormat == dx_source_format::DWG;
        if ((typedDwgMLeaderStyleRoute && !rawMLeaderStyles.empty())
            || (!typedDwgMLeaderStyleRoute
                && rawMLeaderStyles.size() != mleaderStyles.size())) {
            inventoryFamily = "MLEADERSTYLE carrier coverage";
            return reject();
        }
        inventoryFamily = "VISUALSTYLE records";
        for (const DRW_VisualStyle& style : data->visualStyles) {
            if (!examineSourceRecord())
                return false;
            if (style.handle == 0 || style.handle == DRW::NoHandle
                || !sourceHandles.insert(style.handle).second
                || !visualStyles.emplace(style.handle, &style).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate VISUALSTYLE handle "
                    + std::to_string(style.handle));
        }
        inventoryFamily = "raw VISUALSTYLE carrier records";
        for (const DRW_RawDxfObject& object : data->rawVisualStyleObjects) {
            if (!examineSourceRecord())
                return false;
            const auto typed = visualStyles.find(object.handle);
            if (object.name != "VISUALSTYLE" || object.handle == 0
                || object.handle == DRW::NoHandle
                || !visualStyleRawIdentityMatches(object)
                || typed == visualStyles.end()
                || typed->second->parentHandle != object.parentHandle
                || !rawVisualStyles.emplace(object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw VISUALSTYLE carrier identity/owner mismatch at handle "
                    + std::to_string(object.handle));
        }
        const bool typedDwgVisualStyleRoute =
            data->sourceFormat == dx_source_format::DWG
            && data->hasCompleteDwgVisualStyleSourceProfile();
        if ((typedDwgVisualStyleRoute && !rawVisualStyles.empty())
            || (!typedDwgVisualStyleRoute
                && rawVisualStyles.size() != visualStyles.size())) {
            inventoryFamily = "VISUALSTYLE carrier coverage";
            return reject();
        }
        inventoryFamily = "TABLESTYLE records";
        for (const DRW_TableStyle& style : data->tableStyles) {
            if (!examineSourceRecord())
                return false;
            if (style.handle == 0 || style.handle == DRW::NoHandle
                || !sourceHandles.insert(style.handle).second
                || !tableStyles.emplace(style.handle, &style).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate TABLESTYLE handle "
                    + std::to_string(style.handle));
        }
        inventoryFamily = "raw TABLESTYLE carrier records";
        for (const DRW_RawDxfObject& object : data->rawTableStyles) {
            if (!examineSourceRecord())
                return false;
            const auto typed = tableStyles.find(object.handle);
            if (object.name != "TABLESTYLE"
                || !visualStyleRawIdentityMatches(object)
                || typed == tableStyles.end()
                || typed->second->parentHandle != object.parentHandle
                || !rawTableStyles.emplace(object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw TABLESTYLE carrier identity/owner mismatch at handle "
                    + std::to_string(object.handle));
        }
        const bool typedDwgTableStyleRoute =
            data->sourceFormat == dx_source_format::DWG;
        if ((typedDwgTableStyleRoute && !rawTableStyles.empty())
            || (!typedDwgTableStyleRoute
                && rawTableStyles.size() != tableStyles.size())) {
            inventoryFamily = "TABLESTYLE carrier coverage";
            return reject();
        }
        inventoryFamily = "CELLSTYLEMAP records";
        for (const DRW_CellStyleMap& map : data->cellStyleMaps) {
            if (!examineSourceRecord())
                return false;
            if (map.tType != DRW::CELLSTYLEMAP || map.handle == 0
                || map.handle == DRW::NoHandle
                || !sourceHandles.insert(map.handle).second
                || !cellStyleMaps.emplace(map.handle, &map).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate CELLSTYLEMAP handle "
                    + std::to_string(map.handle));
        }
        if (data->sourceFormat == dx_source_format::DXF) {
            inventoryFamily = "CELLSTYLEMAP typed DXF baseline";
            if (data->m_cellStyleMapDxfBaselineCaptureFailed
                || data->m_cellStyleMapDxfBaselineRetainedRecords
                    != data->m_cellStyleMapDxfBaselines.size()
                || data->m_cellStyleMapDxfBaselineRetainedRecords
                    != data->cellStyleMaps.size())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "CELLSTYLEMAP typed DXF baseline coverage is incomplete");
            std::size_t measuredBaselineItems = 0u;
            std::size_t measuredBaselineBytes = 0u;
            for (const DRW_CellStyleMap& baseline :
                 data->m_cellStyleMapDxfBaselines) {
                if (!examineSourceRecord())
                    return false;
                const auto current = cellStyleMaps.find(baseline.handle);
                std::size_t baselineBytes = 0u;
                std::size_t baselineItems = 0u;
                if (baseline.tType != DRW::CELLSTYLEMAP
                    || current == cellStyleMaps.end()
                    || !retainedCellStyleMapsEqual(
                        *current->second, baseline,
                        /*compareCellStyleNames=*/false,
                        /*compareCellStyleClasses=*/false)
                    || !estimateCellStyleMapTypedBytes(
                        baseline, baselineBytes, baselineItems)
                    || baselineItems > kMaxAdapterCellStyleMapItems
                    || baselineBytes
                        > kMaxAdapterCellStyleMapRetainedBytes
                    || measuredBaselineItems
                        > kMaxAdapterCellStyleMapItems - baselineItems
                    || measuredBaselineBytes
                        > kMaxAdapterCellStyleMapRetainedBytes - baselineBytes
                    || !cellStyleMapDxfBaselines.emplace(
                        baseline.handle, &baseline).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "CELLSTYLEMAP typed projection changed or baseline identity is ambiguous at handle "
                        + std::to_string(baseline.handle));
                measuredBaselineItems += baselineItems;
                measuredBaselineBytes += baselineBytes;
            }
            if (data->cellStyleMapsRetainedRecords
                    != data->cellStyleMaps.size()
                || data->cellStyleMapsRetainedItems
                    > kMaxAdapterCellStyleMapItems
                || data->cellStyleMapsRetainedBytes
                    > kMaxAdapterCellStyleMapRetainedBytes
                || measuredBaselineItems
                    != data->m_cellStyleMapDxfBaselineRetainedItems
                || measuredBaselineBytes
                    != data->m_cellStyleMapDxfBaselineRetainedBytes
                || measuredBaselineItems
                    > kMaxAdapterCellStyleMapItems
                        - data->cellStyleMapsRetainedItems
                || measuredBaselineBytes
                    > kMaxAdapterCellStyleMapRetainedBytes
                        - data->cellStyleMapsRetainedBytes)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "CELLSTYLEMAP typed DXF baseline accounting mismatch");
            inventoryFamily = "raw CELLSTYLEMAP DXF carriers";
            if (data->m_rawCellStyleMapDxfBaselines.size()
                    != data->rawCellStyleMaps.size())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "CELLSTYLEMAP raw DXF baseline coverage is incomplete");
            for (const DRW_RawDxfObject& object :
                 data->rawCellStyleMaps) {
                if (!examineSourceRecord())
                    return false;
                const auto typed = cellStyleMaps.find(object.handle);
                if (object.name != "CELLSTYLEMAP"
                    || object.m_version == DRW::UNKNOWNV
                    || object.m_version != data->sourceVersion
                    || !visualStyleRawIdentityMatches(object)
                    || typed == cellStyleMaps.end()
                    || typed->second->parentHandle != object.parentHandle
                    || !rawCellStyleMaps.emplace(
                        object.handle, &object).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "raw CELLSTYLEMAP carrier identity/owner mismatch at handle "
                        + std::to_string(object.handle));
            }
            for (const DRW_RawDxfObject& baseline :
                 data->m_rawCellStyleMapDxfBaselines) {
                if (!examineSourceRecord())
                    return false;
                const auto current = rawCellStyleMaps.find(baseline.handle);
                if (current == rawCellStyleMaps.end()
                    || !retainedRawDxfObjectsEqual(*current->second,
                                                   baseline)
                    || !rawCellStyleMapDxfBaselines.emplace(
                        baseline.handle, &baseline).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "raw CELLSTYLEMAP carrier changed or baseline identity is ambiguous at handle "
                        + std::to_string(baseline.handle));
            }
            if (cellStyleMapDxfBaselines.size() != cellStyleMaps.size()
                || rawCellStyleMaps.size() != cellStyleMaps.size()
                || rawCellStyleMapDxfBaselines.size()
                    != rawCellStyleMaps.size()) {
                inventoryFamily = "CELLSTYLEMAP DXF carrier coverage";
                return reject();
            }
        } else if (data->sourceFormat == dx_source_format::DWG) {
            if (!data->rawCellStyleMaps.empty()
                || !data->m_cellStyleMapDxfBaselines.empty()
                || !data->m_rawCellStyleMapDxfBaselines.empty()
                || data->m_cellStyleMapDxfBaselineCaptureFailed)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DWG-origin CELLSTYLEMAP has unexpected DXF replay state");
        } else if (!data->cellStyleMaps.empty()
                   || !data->rawCellStyleMaps.empty()
                   || !data->m_cellStyleMapDxfBaselines.empty()
                   || !data->m_rawCellStyleMapDxfBaselines.empty()) {
            return reject(ExtensionGraphFailure::InvalidGraph,
                "CELLSTYLEMAP requires a qualified DXF or DWG source format");
        }
        std::unordered_map<std::uint32_t,
                           std::vector<const DRW_TableStyle*>>
            tableStyleExtensionOwners;
        for (const auto& item : tableStyles) {
            if (item.second->xDictHandle != 0
                && item.second->xDictHandle != DRW::NoHandle)
                tableStyleExtensionOwners[item.second->xDictHandle]
                    .push_back(item.second);
        }
        inventoryFamily = "DETAILVIEWSTYLE records";
        for (const DRW_DetailViewStyle& style : data->detailViewStyles) {
            if (!examineSourceRecord())
                return false;
            if (style.handle == 0 || style.handle == DRW::NoHandle
                || !sourceHandles.insert(style.handle).second
                || !detailViewStyles.emplace(style.handle, &style).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate DETAILVIEWSTYLE handle "
                    + std::to_string(style.handle));
        }
        inventoryFamily = "raw DETAILVIEWSTYLE carrier records";
        for (const DRW_RawDxfObject& object : data->rawDetailViewStyles) {
            if (!examineSourceRecord())
                return false;
            const auto typed = detailViewStyles.find(object.handle);
            const std::string name = normalizedObjectName(object.name);
            if ((name != "DETAILVIEWSTYLE"
                    && name != "ACDBDETAILVIEWSTYLE")
                || !visualStyleRawIdentityMatches(object)
                || typed == detailViewStyles.end()
                || typed->second->parentHandle != object.parentHandle
                || object.m_version != data->sourceVersion
                || !rawDetailViewStyles.emplace(object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw DETAILVIEWSTYLE carrier identity/owner/version mismatch at handle "
                    + std::to_string(object.handle));
        }
        inventoryFamily = "SECTIONVIEWSTYLE records";
        for (const DRW_SectionViewStyle& style : data->sectionViewStyles) {
            if (!examineSourceRecord())
                return false;
            if (style.handle == 0 || style.handle == DRW::NoHandle
                || !sourceHandles.insert(style.handle).second
                || !sectionViewStyles.emplace(style.handle, &style).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate SECTIONVIEWSTYLE handle "
                    + std::to_string(style.handle));
        }
        inventoryFamily = "raw SECTIONVIEWSTYLE carrier records";
        for (const DRW_RawDxfObject& object : data->rawSectionViewStyles) {
            if (!examineSourceRecord())
                return false;
            const auto typed = sectionViewStyles.find(object.handle);
            const std::string name = normalizedObjectName(object.name);
            if ((name != "SECTIONVIEWSTYLE"
                    && name != "ACDBSECTIONVIEWSTYLE")
                || !visualStyleRawIdentityMatches(object)
                || typed == sectionViewStyles.end()
                || typed->second->parentHandle != object.parentHandle
                || object.m_version != data->sourceVersion
                || !rawSectionViewStyles.emplace(object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw SECTIONVIEWSTYLE carrier identity/owner/version mismatch at handle "
                    + std::to_string(object.handle));
        }
        const bool hasModelDocViewStyleRecords =
            !detailViewStyles.empty() || !sectionViewStyles.empty()
            || !rawDetailViewStyles.empty() || !rawSectionViewStyles.empty();
        const bool completeDxfStyleCarriers =
            data->sourceFormat == dx_source_format::DXF
            && rawDetailViewStyles.size() == detailViewStyles.size()
            && rawSectionViewStyles.size() == sectionViewStyles.size();
        const bool typedDwgStylesOnly =
            data->sourceFormat == dx_source_format::DWG
            && rawDetailViewStyles.empty() && rawSectionViewStyles.empty();
        if (hasModelDocViewStyleRecords
            && (!data->hasSingleSuccessfulModelDocViewStyleImport()
                || (!completeDxfStyleCarriers && !typedDwgStylesOnly))) {
            inventoryFamily = "ModelDocViewStyle source carrier coverage";
            return reject(ExtensionGraphFailure::InvalidGraph,
                "ModelDocViewStyle output requires complete DXF carriers or a typed-only DWG capture");
        }
        inventoryFamily = "standalone PLOTSETTINGS records";
        for (const DRW_PlotSettings& settings : data->plotSettings) {
            if (!examineSourceRecord())
                return false;
            if (settings.handle == 0 || settings.handle == DRW::NoHandle
                || !sourceHandles.insert(settings.handle).second
                || !plotSettings.emplace(settings.handle, &settings).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate standalone PLOTSETTINGS handle "
                    + std::to_string(settings.handle));
        }
        inventoryFamily = "standalone RASTERVARIABLES records";
        if (data->sourceFormat == dx_source_format::DWG) {
            const auto first = data->dwgRasterVariables.lower_bound(
                {data->importGeneration, 0u});
            for (auto current = first;
                 current != data->dwgRasterVariables.end()
                     && current->first.first == data->importGeneration;
                 ++current) {
                if (!examineSourceRecord())
                    return false;
                const DRW_RasterVariables& variables = current->second;
                if (current->first.second == 0u
                    || current->first.second == DRW::NoHandle
                    || variables.handle != current->first.second
                    || !sourceHandles.insert(variables.handle).second
                    || !rasterVariables.emplace(
                        variables.handle, &variables).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "invalid, duplicate, or colliding RASTERVARIABLES identity");
            }
        } else if (data->sourceFormat == dx_source_format::DXF) {
            const auto first = data->dxfRasterVariables.lower_bound(
                {data->importGeneration, 0u});
            for (auto current = first;
                 current != data->dxfRasterVariables.end()
                     && current->first.first == data->importGeneration;
                 ++current) {
                if (!examineSourceRecord())
                    return false;
                const DRW_RasterVariables& variables = current->second;
                if (current->first.second == 0u
                    || current->first.second == DRW::NoHandle
                    || variables.handle != current->first.second
                    || !sourceHandles.insert(variables.handle).second
                    || !rasterVariables.emplace(
                        variables.handle, &variables).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "invalid, duplicate, or colliding DXF RASTERVARIABLES identity");
            }
        }
        inventoryFamily = "standalone WIPEOUTVARIABLES records";
        if (data->sourceFormat == dx_source_format::DWG) {
            const auto first = data->dwgWipeoutVariables.lower_bound(
                {data->importGeneration, 0u});
            for (auto current = first;
                 current != data->dwgWipeoutVariables.end()
                     && current->first.first == data->importGeneration;
                 ++current) {
                if (!examineSourceRecord())
                    return false;
                const DRW_WipeoutVariables& variables = current->second;
                if (current->first.second == 0u
                    || current->first.second == DRW::NoHandle
                    || variables.handle != current->first.second
                    || !sourceHandles.insert(variables.handle).second
                    || !wipeoutVariables.emplace(
                        variables.handle, &variables).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "invalid, duplicate, or colliding WIPEOUTVARIABLES identity");
            }
        }
        inventoryFamily = "SUNSTUDY records";
        if (!data->sunStudies.empty()) {
            if (!data->hasBoundDxfSunStudyGraph())
                return reject(ExtensionGraphFailure::InvalidGraph, "unqualified SUNSTUDY source graph");
            for (const auto& study : data->sunStudies) {
                if (!examineSourceRecord() || !sourceHandles.insert(study.handle).second
                    || !sunStudies.emplace(study.handle, &study).second)
                    return reject(ExtensionGraphFailure::InvalidGraph, "duplicate SUNSTUDY identity");
            }
        }
        inventoryFamily = "standalone RenderSettings records";
        for (const DRW_RenderSettings& settings : data->renderSettings) {
            if (!examineSourceRecord())
                return false;
            if (settings.handle == 0 || settings.handle == DRW::NoHandle
                || !sourceHandles.insert(settings.handle).second
                || !renderSettings.emplace(settings.handle, &settings).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate RenderSettings handle "
                    + std::to_string(settings.handle));
        }
        inventoryFamily = "raw RenderSettings carrier records";
        for (const DRW_RawDxfObject& object : data->rawRenderSettingsObjects) {
            if (!examineSourceRecord())
                return false;
            const auto typed = renderSettings.find(object.handle);
            if (!visualStyleRawIdentityMatches(object)
                || typed == renderSettings.end()
                || typed->second->parentHandle != object.parentHandle
                || !renderSettingsNameMatchesKind(object.name,
                                                   typed->second->m_kind)
                || !rawRenderSettings.emplace(object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw RenderSettings carrier identity/type/owner mismatch at handle "
                    + std::to_string(object.handle));
        }
        if (renderSettings.size() != rawRenderSettings.size()) {
            inventoryFamily = "RenderSettings typed/raw carrier coverage";
            return reject();
        }
        inventoryFamily = "dynamic-block object records";
        for (const DRW_DynamicBlockObject& object : data->dynamicBlockObjects) {
            if (!examineSourceRecord())
                return false;
            if (object.handle == 0 || object.handle == DRW::NoHandle
                || !sourceHandles.insert(object.handle).second
                || !dynamicBlockObjectsByHandle.emplace(
                    object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate dynamic-block object handle "
                    + std::to_string(object.handle));
        }
        inventoryFamily = "BLOCKREPRESENTATIONDATA source identities";
        for (const DRW_BlockRepresentationData& object :
             data->blockRepresentationData) {
            if (!examineSourceRecord())
                return false;
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !sourceHandles.insert(object.handle).second
                || !blockRepresentationData.emplace(
                    object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate BLOCKREPRESENTATIONDATA handle "
                    + std::to_string(object.handle));
        }
        inventoryFamily = "EvaluationGraph records";
        for (const DRW_EvaluationGraph& graph : data->evaluationGraphs) {
            if (!examineSourceRecord())
                return false;
            if (graph.handle == 0
                || !sourceHandles.insert(graph.handle).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate EvaluationGraph handle "
                    + std::to_string(graph.handle));
        }
        inventoryFamily = "selected raw ACSH records";
        for (const auto& raw : m_acdsDxfHistoryObjects) {
            if (!examineSourceRecord()) return false;
            if (raw.name != "ACAD_EVALUATION_GRAPH" && !sourceHandles.insert(raw.handle).second)
                return reject(ExtensionGraphFailure::InvalidGraph, "selected ACSH handle collision");
            if (raw.name == "ACSH_HISTORY_CLASS") selectedAcdsHistoryOwners.insert(raw.handle);
        }
        inventoryFamily = "Background records";
        for (const DRW_Background& background : data->backgrounds) {
            if (!examineSourceRecord())
                return false;
            if (background.handle == 0
                || background.handle == DRW::NoHandle
                || !sourceHandles.insert(background.handle).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate Background handle "
                    + std::to_string(background.handle));
            backgroundHandles.insert(background.handle);
        }

        inventoryFamily = "BLOCK and ENDBLK delimiter roots";
        const auto indexDelimiter = [&](const DRW_Block& delimiter,
                                        const char* kind) {
            if (!examineSourceRecord())
                return false;
            const bool hasReferences = delimiter.xDictHandle != 0
                || !delimiter.reactorHandles.empty();
            if (delimiter.handle == 0 || delimiter.handle == DRW::NoHandle) {
                if (hasReferences)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        std::string(kind)
                        + " has retained references but no source handle");
                return true;
            }
            if (!sourceHandles.insert(delimiter.handle).second
                || !blockDelimiterHandles.insert(delimiter.handle).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "duplicate source handle "
                    + std::to_string(delimiter.handle)
                    + " while indexing " + kind);
            return true;
        };
        for (const dx_ifaceBlock* block : data->blocks) {
            if (block == nullptr)
                continue;
            if (!indexDelimiter(*block, "BLOCK"))
                return false;
            if (block->hasEndBlockData
                && !indexDelimiter(block->endBlockData, "ENDBLK"))
                return false;
        }
        if (!data->evaluationGraphs.empty()
            && data->dataStorageSections.empty()) {
            inventoryFamily = "EvaluationGraph BLOCK_RECORD owners";
            for (const DRW_Block_Record& record : data->blockRecords) {
                if (!examineSourceRecord())
                    return false;
                if (record.handle == 0 || record.handle == DRW::NoHandle
                    || !sourceHandles.insert(record.handle).second
                    || !blockRecordHandles.insert(record.handle).second) {
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "invalid or duplicate BLOCK_RECORD handle in "
                        "EvaluationGraph owner inventory");
                }
            }
            inventoryFamily = "EvaluationGraph entity expression targets";
            const auto indexEntityHandles = [&](const dx_ifaceBlock* block) {
                if (block == nullptr)
                    return true;
                for (const DRW_Entity* entity : block->ent) {
                    if (!examineSourceRecord())
                        return false;
                    if (entity == nullptr)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "null entity in EvaluationGraph target inventory");
                    if (entity->handle == 0 || entity->handle == DRW::NoHandle)
                        continue;
                    if (!sourceHandles.insert(entity->handle).second
                        || !sourceEntityHandles.insert(entity->handle).second)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "duplicate source handle in EvaluationGraph target inventory: "
                            + std::to_string(entity->handle));
                }
                return true;
            };
            if (!indexEntityHandles(data->mBlock))
                return false;
            for (const dx_ifaceBlock* block : data->blocks) {
                if (block != data->mBlock && !indexEntityHandles(block))
                    return false;
            }
        }

        // Generated NOD/GROUP records are emitted outside DFS; their common
        // references are not optional merely because their bodies are rebuilt.
        if (data->hasNamedObjectDictionary) {
            const auto& nod = data->namedObjectDictionary;
            const DRW_Dictionary* groupDictionary = nullptr;
            std::size_t ownerNameBytes = 0u;
            inventoryFamily = "generated NOD/GROUP owner lookup";
            if (nod.m_entries.size() > DRW_Dictionary::kMaxEntries
                || !preflightEdgeCandidateCount(nod.m_entries.size(),
                    "generated NOD/GROUP owner lookup limit")) return reject();
            for (const auto& entry : nod.m_entries) {
                if (!examineEdge()) return false;
                if (!addStringPayloadBytes(entry.m_name, ownerNameBytes))
                    return reject(ExtensionGraphFailure::SourceRecordLimit,
                        "generated NOD/GROUP owner name byte budget");
                if (!asciiIdentifierEquals(entry.m_name, "ACAD_GROUP")) continue;
                const auto found = dictionaries.find(entry.m_handle);
                if (groupDictionary || found == dictionaries.end()) return reject();
                groupDictionary = found->second;
            }
            const bool commonReferences = nod.xDictHandle || !nod.reactorHandles.empty()
                || (groupDictionary && (groupDictionary->xDictHandle || !groupDictionary->reactorHandles.empty()));
            // An included generated root is also a valid incoming reactor
            // target when it has no outgoing common links of its own. Keep
            // the same bounded identity/completeness checks for that binding.
            if (commonReferences || includeNamedObjectRoot) {
                inventoryFamily = "generated NOD/GROUP common owners";
                if (!examineSourceRecord() || !validateNamedObjectRootForExport(*data, "ACAD_GROUP")
                    || !nod.hasCompleteDwgEntries() || !nod.hasCompleteDxfEntries()
                    || (groupDictionary && (!groupDictionary->hasCompleteDwgEntries() || !groupDictionary->hasCompleteDxfEntries())))
                    return reject();
                const auto header = data->headerC.dwgNamedObjectDictionaryReference();
                if (header && (!DRW_Header::isUsableDwgNamedObjectDictionaryReference(*header)
                    || (header->ref64 && header->ref64 != nod.handle))) return reject();
                if (!includeNamedObjectRoot && !sourceHandles.insert(nod.handle).second) return reject();
                generatedDictionaryOwners.emplace(nod.handle, &nod);
                if (groupDictionary) generatedDictionaryOwners.emplace(groupDictionary->handle, groupDictionary);
            }
        }

        // The generated IMAGE dictionary is deliberately outside this DFS, but
        // selected IMAGEDEF extension dictionaries are real source graph roots.
        // Use the same generation-qualified entity selection as the image plan;
        // the temporary callback index is not an authoritative emission list.
        {
            std::map<dx_data::ImageDefinitionKey, const DRW_ImageDef*> selected;
            if (!collectRootedImageDefinitions(*data, rootedImageDictionary, selected, examineSourceRecord, examineEdge))
                return reject(ExtensionGraphFailure::InvalidGraph, "IMAGEDEF dictionary inventory is incomplete, ambiguous, or cross-generation");
            bool hasImageCommonReferences = false;
            const auto selectImages = [&](const dx_ifaceBlock* block) {
                if (block == nullptr) return true;
                for (const DRW_Entity* entity : block->ent) {
                    if (!examineSourceRecord()) return false;
                    if (entity == nullptr || entity->eType != DRW::IMAGE) continue;
                    const auto* image = dynamic_cast<const dx_ifaceImg*>(entity);
                    if (image == nullptr) return reject();
                    const auto* definition = data->findImageDefinition(
                        image->sourceImportGeneration, image->ref);
                    if (definition == nullptr) continue; // image-plan validation owns this refusal
                    const dx_data::ImageDefinitionKey key{image->sourceImportGeneration, image->ref};
                    if (selected.count(key) == 0u) {
                        if (selected.size() >= ImageDefinitionCaptureMaxRecords
                            || !examineSourceRecord())
                            return reject(ExtensionGraphFailure::SourceRecordLimit,
                                "IMAGEDEF selected owner inventory limit");
                        selected.emplace(key, definition);
                    }
                    hasImageCommonReferences = hasImageCommonReferences || definition->xDictHandle != 0u;
                    if (image->m_imageDefReactorHandle != 0u) {
                        if (!examineSourceRecord()) return false;
                        const dx_data::ImageDefinitionKey reactorKey{
                            image->sourceImportGeneration, image->m_imageDefReactorHandle};
                        const auto found = data->imageDefinitionReactors.find(reactorKey);
                        if (found == data->imageDefinitionReactors.end()
                            || image->m_imageDefReactorHandle == image->ref
                            || sourceHandles.count(image->m_imageDefReactorHandle) != 0u
                            || found->second.handle != reactorKey.second
                            || image->handle == 0u || image->handle == DRW::NoHandle || found->second.parentHandle != image->handle
                            || found->second.m_classVersion != 2
                            || found->second.hasDataStorageBinaryData()
                            || !found->second.pendingAppIdResolutions.empty()
                            || !found->second.pendingLayerRefResolutions.empty()
                            || sourceImageReactors.size() >= ImageDefinitionCaptureMaxRecords
                            || !sourceImageReactors.emplace(reactorKey, key).second)
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                "IMAGE source reactor is missing, ambiguous, nonreciprocal, or has unsupported metadata");
                        hasImageCommonReferences = hasImageCommonReferences
                            || found->second.xDictHandle != 0u || !found->second.reactorHandles.empty();
                        unsigned reactorGroups = 0u, dictionaryGroups = 0u;
                        for (const auto& group : found->second.appData) {
                            const auto name = dx_standard_output::appName(group);
                            if ((name == "ACAD_REACTORS" && (++reactorGroups != 1u
                                    || !dx_standard_output::reservedGroupExact(group, found->second, true)))
                                || (name == "ACAD_XDICTIONARY" && (++dictionaryGroups != 1u
                                    || !dx_standard_output::reservedGroupExact(group, found->second, false))))
                                return reject(ExtensionGraphFailure::InvalidGraph,
                                    "selected IMAGEDEF_REACTOR common appdata disagrees with its typed links");
                        }
                    }
                }
                return true;
            };
            inventoryFamily = "IMAGEDEF selected extension owners";
            if (!data->imageDefinitions.empty()) {
                if (!selectImages(data->mBlock)) return false;
                for (const dx_ifaceBlock* block : data->blocks)
                    if (block != data->mBlock && !selectImages(block)) return false;
            }
            for (const auto& entry : selected) {
                hasImageCommonReferences = hasImageCommonReferences || entry.second->xDictHandle != 0u;
                for (const auto reactor : entry.second->reactorHandles) {
                    if (!examineEdge()) return false;
                    const auto found = sourceImageReactors.find({entry.first.first, reactor});
                    if (found == sourceImageReactors.end() || found->second != entry.first)
                        hasImageCommonReferences = true;
                }
            }
            if (hasImageCommonReferences || rootedImageDictionary) {
                // Global source aliases exist only for the owned, current-
                // generation image dictionary. Never guess a cross-generation
                // extension owner from its low-word handle or equal filename.
                if (!data->hasNamedObjectDictionary
                    || !preflightEdgeCandidateCount(data->namedObjectDictionary.m_entries.size(),
                        "IMAGEDEF source dictionary root inspection limit")
                    || !validateNamedObjectRootForExport(*data, "ACAD_IMAGE_DICT", true))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "IMAGEDEF extensions require a unique rooted source image dictionary");
                const DRW_Dictionary* imageDictionary = nullptr;
                for (const auto& entry : data->namedObjectDictionary.m_entries) {
                    if (!examineEdge()) return false;
                    if (!asciiIdentifierEquals(entry.m_name, "ACAD_IMAGE_DICT")) continue;
                    const auto found = dictionaries.find(entry.m_handle);
                    if (found != dictionaries.end()) imageDictionary = found->second;
                }
                if (imageDictionary == nullptr
                    || imageDictionary->parentHandle != data->namedObjectDictionary.handle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "IMAGEDEF source image dictionary is missing or nonreciprocal");
                for (const auto& entry : selected) {
                    const auto& definition = *entry.second;
                    // Preserve the established authored multi-key IMAGE route:
                    // it has no native import/root authority to compose. Only
                    // isolated, reference-free authored companions may use it.
                    if (data->sourceFormat == dx_source_format::Unknown && entry.first.first != data->importGeneration
                        && !definition.xDictHandle && definition.reactorHandles.empty()) continue;
                    if (entry.first.first != data->importGeneration
                        || definition.handle == 0u || definition.handle == DRW::NoHandle
                        || definition.handle != entry.first.second
                        || definition.parentHandle != imageDictionary->handle
                        || !sourceHandles.insert(definition.handle).second
                        || !imageDefinitionOwners.emplace(definition.handle, &definition).second)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "IMAGEDEF extension owner is ambiguous, nonreciprocal, or cross-generation");
                }
                for (const auto& entry : sourceImageReactors) {
                    const auto& reactor = data->imageDefinitionReactors.at(entry.first);
                    if (entry.first.first != data->importGeneration
                        || !sourceHandles.insert(reactor.handle).second
                        || !imageDefinitionOwners.emplace(reactor.handle, &reactor).second)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "selected IMAGEDEF_REACTOR extension owner is ambiguous or cross-generation");
                }
                // Generated image dictionary metadata is emitted outside DFS,
                // but its extension/reactor targets must participate in closure.
                imageDefinitionOwners.emplace(imageDictionary->handle, imageDictionary);
            }
        }

        std::unordered_set<std::uint32_t> visiting;
        std::unordered_set<std::uint32_t> visitedDictionaries;
        std::unordered_set<std::uint32_t> visitedDictionariesWithDefault;
        std::unordered_set<std::uint32_t> visitedXRecords;
        std::unordered_set<std::uint32_t> visitedDictionaryVars;
        // Count actual dictionary-entry roles separately from reactor visits.
        // A custom DXF variable needs one containing entry, not just a reachable
        // owner or an unrelated reference to the variable object.
        std::unordered_map<std::uint32_t, unsigned> dictionaryVarMemberships;
        std::unordered_set<std::uint32_t> visitedScales;
        std::unordered_set<std::uint32_t> visitedMLineStyles;
        std::unordered_set<std::uint32_t> visitedMLeaderStyles;
        std::unordered_set<std::uint32_t> visitedVisualStyles;
        std::unordered_set<std::uint32_t> visitedTableStyles;
        std::unordered_set<std::uint32_t> visitedCellStyleMaps;
        std::unordered_map<std::uint32_t, std::size_t>
            cellStyleMapsPerTableStyle;
        std::unordered_set<std::uint32_t> visitedDetailViewStyles;
        std::unordered_set<std::uint32_t> visitedSectionViewStyles;
        std::unordered_set<std::uint32_t> visitedPlotSettings;
        std::unordered_set<std::uint32_t> visitedRasterVariables;
        std::unordered_set<std::uint32_t> visitedWipeoutVariables;
        std::unordered_set<std::uint32_t> visitedSunStudies;
        std::unordered_set<std::uint32_t> visitedRenderSettings;
        std::unordered_set<std::uint32_t> visitedMaterials;
        std::unordered_set<std::uint32_t> visitedDbColors;
        std::unordered_set<std::uint32_t> visitedUnderlayDefinitions;
        std::unordered_set<std::uint32_t> visitedAssociatives;
        std::unordered_set<std::uint32_t> visitedDimensionAssociations;
        std::uint32_t selectedLayerStateScaleNodHandle = 0u;
        std::uint32_t selectedLayerStateScaleDictionaryHandle = 0u;
        bool selectedLayerStateScaleFramesChecked = false;
        bool selectedLayerStateScaleFramesMatched = false;
        std::unordered_set<std::uint32_t>
            selectedBlockRepresentationData;
        enum class Phase {
            Enter, ExtensionDictionary, Reactors, AssociativeActions,
            DefaultEntry, Entries, Leave
        };
        struct Frame {
            std::uint32_t handle;
            const DRW_Dictionary* dictionary{nullptr};
            const DRW_XRecord* record{nullptr};
            const DRW_DictionaryVar* dictionaryVar{nullptr};
            const DRW_Scale* scale{nullptr};
            const DRW_VisualStyle* visualStyle{nullptr};
            const DRW_TableStyle* tableStyle{nullptr};
            Phase phase{Phase::Enter};
            std::size_t index{0};
            const DRW_MLineStyle* mlineStyle{nullptr};
            const DRW_MLeaderStyle* mleaderStyle{nullptr};
            const DRW_PlotSettings* plotSettings{nullptr};
            const DRW_RasterVariables* rasterVariables{nullptr};
            const DRW_WipeoutVariables* wipeoutVariables{nullptr};
            const DRW_SunStudy* sunStudy{nullptr};
            const DRW_RenderSettings* renderSettings{nullptr};
            const DRW_DictionaryWithDefault* dictionaryWithDefault{nullptr};
            const DRW_DetailViewStyle* detailViewStyle{nullptr};
            const DRW_SectionViewStyle* sectionViewStyle{nullptr};
            const DRW_Material* material{nullptr};
            const DRW_DbColor* dbColor{nullptr};
            const DRW_AssociativeObject* associative{nullptr};
            const DRW_DimensionAssociation* dimensionAssociation{nullptr};
            const DRW_UnderlayDefinition* underlayDefinition{nullptr};
        };
        std::vector<Frame> frames;
        const auto queueTarget = [&](std::uint32_t handle, bool requireDictionary) {
            if (activeGraphHandle != 0u
                && activeGraphHandle != DRW::NoHandle
                && activeGraphHandle != handle)
                activeGraphSourceHandle = activeGraphHandle;
            activeGraphHandle = handle;
            activeGraphPhase = requireDictionary
                ? "required dictionary lookup" : "reactor target lookup";
            const auto underlayDefinition = underlayDefinitions.find(handle);
            if (!requireDictionary
                && underlayDefinition != underlayDefinitions.end()) {
                Frame frame{handle};
                frame.underlayDefinition = underlayDefinition->second;
                frames.push_back(frame);
                return true;
            }
            const auto material = materials.find(handle);
            if (!requireDictionary && material != materials.end()) {
                Frame frame{handle}; frame.material = material->second;
                frames.push_back(frame);
                return true;
            }
            const auto dbColor = dbColors.find(handle);
            if (!requireDictionary && dbColor != dbColors.end()) {
                Frame frame{handle}; frame.dbColor = dbColor->second;
                frames.push_back(frame);
                return true;
            }
            const auto associative = associativeRecords.find(handle);
            if (!requireDictionary
                && (data->sourceFormat == dx_source_format::DWG
                    || allowDxfAssociativeTraversal)
                && associative != associativeRecords.end()) {
                Frame frame{handle};
                frame.associative = associative->second;
                frames.push_back(frame);
                return true;
            }
            const auto dimensionAssociation =
                dimensionAssociations.find(handle);
            if (!requireDictionary
                && dimensionAssociation != dimensionAssociations.end()) {
                Frame frame{handle};
                frame.dimensionAssociation =
                    dimensionAssociation->second;
                frames.push_back(frame);
                return true;
            }
            const auto dictionaryWithDefault =
                dictionariesWithDefault.find(handle);
            if (dictionaryWithDefault != dictionariesWithDefault.end()) {
                if (requireDictionary)
                    return reject();
                Frame frame{handle, nullptr, nullptr, nullptr, nullptr,
                            nullptr, nullptr, Phase::Enter, 0};
                frame.dictionaryWithDefault =
                    dictionaryWithDefault->second;
                frames.push_back(frame);
                return true;
            }
            const auto dictionary = dictionaries.find(handle);
            if (dictionary != dictionaries.end()) {
                if (handle == 0xCu || handle == 0xDu)
                    return reject();
                frames.push_back({handle, dictionary->second, nullptr, nullptr,
                                  nullptr, nullptr, nullptr, Phase::Enter, 0});
                return true;
            }
            const auto record = xrecords.find(handle);
            if (record != xrecords.end()) {
                if (requireDictionary)
                    return reject();
                frames.push_back({handle, nullptr, record->second, nullptr,
                                  nullptr, nullptr, nullptr, Phase::Enter, 0});
                return true;
            }
            const auto dictionaryVar = dictionaryVars.find(handle);
            if (!requireDictionary && dictionaryVar != dictionaryVars.end()) {
                frames.push_back({handle, nullptr, nullptr,
                                  dictionaryVar->second, nullptr, nullptr, nullptr,
                                  Phase::Enter, 0});
                return true;
            }
            const auto scale = scales.find(handle);
            if (!requireDictionary && scale != scales.end()) {
                frames.push_back({handle, nullptr, nullptr, nullptr,
                                  scale->second, nullptr, nullptr,
                                  Phase::Enter, 0});
                return true;
            }
            const auto mlineStyle = mlineStyles.find(handle);
            if (!requireDictionary && mlineStyle != mlineStyles.end()) {
                Frame frame{handle, nullptr, nullptr, nullptr, nullptr,
                            nullptr, nullptr, Phase::Enter, 0};
                frame.mlineStyle = mlineStyle->second;
                frames.push_back(frame);
                return true;
            }
            const auto mleaderStyle = mleaderStyles.find(handle);
            if (!requireDictionary && mleaderStyle != mleaderStyles.end()) {
                Frame frame{handle, nullptr, nullptr, nullptr, nullptr,
                            nullptr, nullptr, Phase::Enter, 0};
                frame.mleaderStyle = mleaderStyle->second;
                frames.push_back(frame);
                return true;
            }
            const auto visualStyle = visualStyles.find(handle);
            if (!requireDictionary && visualStyle != visualStyles.end()) {
                frames.push_back({handle, nullptr, nullptr, nullptr,
                                  nullptr, visualStyle->second, nullptr,
                                  Phase::Enter, 0});
                return true;
            }
            const auto tableStyle = tableStyles.find(handle);
            if (!requireDictionary) {
                const auto detailViewStyle = detailViewStyles.find(handle);
                if (detailViewStyle != detailViewStyles.end()) {
                    Frame frame{handle, nullptr, nullptr, nullptr, nullptr,
                                nullptr, nullptr, Phase::Enter, 0};
                    frame.detailViewStyle = detailViewStyle->second;
                    frames.push_back(frame);
                    return true;
                }
                const auto sectionViewStyle = sectionViewStyles.find(handle);
                if (sectionViewStyle != sectionViewStyles.end()) {
                    Frame frame{handle, nullptr, nullptr, nullptr, nullptr,
                                nullptr, nullptr, Phase::Enter, 0};
                    frame.sectionViewStyle = sectionViewStyle->second;
                    frames.push_back(frame);
                    return true;
                }
                const auto plotSettingsTarget = plotSettings.find(handle);
                if (plotSettingsTarget != plotSettings.end()) {
                    Frame frame{handle, nullptr, nullptr, nullptr, nullptr,
                                nullptr, nullptr, Phase::Enter, 0};
                    frame.plotSettings = plotSettingsTarget->second;
                    frames.push_back(frame);
                    return true;
                }
                const auto rasterVariablesTarget = rasterVariables.find(handle);
                if (rasterVariablesTarget != rasterVariables.end()) {
                    Frame frame{handle, nullptr, nullptr, nullptr, nullptr,
                                nullptr, nullptr, Phase::Enter, 0};
                    frame.rasterVariables = rasterVariablesTarget->second;
                    frames.push_back(frame);
                    return true;
                }
                const auto wipeoutVariablesTarget =
                    wipeoutVariables.find(handle);
                if (wipeoutVariablesTarget != wipeoutVariables.end()) {
                    Frame frame{handle, nullptr, nullptr, nullptr, nullptr,
                                nullptr, nullptr, Phase::Enter, 0};
                    frame.wipeoutVariables = wipeoutVariablesTarget->second;
                    frames.push_back(frame);
                    return true;
                }
                const auto sunStudyTarget = sunStudies.find(handle);
                if (sunStudyTarget != sunStudies.end()) {
                    Frame frame{handle}; frame.sunStudy = sunStudyTarget->second;
                    frames.push_back(frame);
                    return true;
                }
                const auto renderSettingsTarget = renderSettings.find(handle);
                if (renderSettingsTarget != renderSettings.end()) {
                    Frame frame{handle, nullptr, nullptr, nullptr, nullptr,
                                nullptr, nullptr, Phase::Enter, 0};
                    frame.renderSettings = renderSettingsTarget->second;
                    frames.push_back(frame);
                    return true;
                }
            }
            if (requireDictionary || tableStyle == tableStyles.end())
                return reject();
            frames.push_back({handle, nullptr, nullptr, nullptr, nullptr,
                              nullptr, tableStyle->second, Phase::Enter, 0});
            return true;
        };
        const auto findDictionaryEntryTargetOwner =
            [&](std::uint32_t handle, std::size_t& matches) {
                std::uint32_t owner = DRW::NoHandle;
                matches = 0;
                const auto addOwner = [&](const auto& records) {
                    const auto found = records.find(handle);
                    if (found != records.end()) {
                        ++matches;
                        owner = found->second->parentHandle;
                    }
                };
                addOwner(dictionaries);
                addOwner(dictionariesWithDefault);
                addOwner(xrecords);
                addOwner(dictionaryVars);
                addOwner(scales);
                addOwner(mlineStyles);
                addOwner(mleaderStyles);
                addOwner(visualStyles);
                addOwner(tableStyles);
                addOwner(detailViewStyles);
                addOwner(sectionViewStyles);
                addOwner(plotSettings);
                addOwner(rasterVariables);
                addOwner(wipeoutVariables);
                addOwner(sunStudies);
                addOwner(renderSettings);
                addOwner(materials);
                addOwner(dbColors);
                addOwner(associativeRecords);
                addOwner(dimensionAssociations);
                addOwner(blockRepresentationData);
                addOwner(underlayDefinitions);
                return owner;
            };
        const auto visit = [&](std::uint32_t handle, bool requireDictionary) {
            activeGraphPhase = "target queueing";
            if (!queueTarget(handle, requireDictionary))
                return false;
            while (!frames.empty()) {
                Frame& frame = frames.back();
                activeGraphHandle = frame.handle;
                switch (frame.phase) {
                case Phase::Enter:
                    activeGraphPhase = "record entry";
                    break;
                case Phase::ExtensionDictionary:
                    activeGraphPhase = "extension dictionary edge";
                    break;
                case Phase::Reactors:
                    activeGraphPhase = "reactor edge";
                    break;
                case Phase::AssociativeActions:
                    activeGraphPhase = "associative action edge";
                    break;
                case Phase::DefaultEntry:
                    activeGraphPhase = "default dictionary entry";
                    break;
                case Phase::Entries:
                    activeGraphPhase = "dictionary entry";
                    break;
                case Phase::Leave:
                    activeGraphPhase = "record completion";
                    break;
                }
                const DRW_TableEntry* entryPointer = nullptr;
                if (frame.dictionaryWithDefault != nullptr)
                    entryPointer = frame.dictionaryWithDefault;
                else if (frame.dictionary != nullptr)
                    entryPointer = frame.dictionary;
                else if (frame.record != nullptr)
                    entryPointer = frame.record;
                else if (frame.dictionaryVar != nullptr)
                    entryPointer = frame.dictionaryVar;
                else if (frame.scale != nullptr)
                    entryPointer = frame.scale;
                else if (frame.visualStyle != nullptr)
                    entryPointer = frame.visualStyle;
                else if (frame.tableStyle != nullptr)
                    entryPointer = frame.tableStyle;
                else if (frame.detailViewStyle != nullptr)
                    entryPointer = frame.detailViewStyle;
                else if (frame.sectionViewStyle != nullptr)
                    entryPointer = frame.sectionViewStyle;
                else if (frame.plotSettings != nullptr)
                    entryPointer = frame.plotSettings;
                else if (frame.rasterVariables != nullptr)
                    entryPointer = frame.rasterVariables;
                else if (frame.wipeoutVariables != nullptr)
                    entryPointer = frame.wipeoutVariables;
                else if (frame.sunStudy != nullptr)
                    entryPointer = frame.sunStudy;
                else if (frame.mlineStyle != nullptr)
                    entryPointer = frame.mlineStyle;
                else if (frame.mleaderStyle != nullptr)
                    entryPointer = frame.mleaderStyle;
                else if (frame.renderSettings != nullptr)
                    entryPointer = frame.renderSettings;
                else if (frame.material != nullptr)
                    entryPointer = frame.material;
                else if (frame.dbColor != nullptr)
                    entryPointer = frame.dbColor;
                else if (frame.associative != nullptr)
                    entryPointer = frame.associative;
                else if (frame.dimensionAssociation != nullptr)
                    entryPointer = frame.dimensionAssociation;
                else if (frame.underlayDefinition != nullptr)
                    entryPointer = frame.underlayDefinition;
                if (entryPointer == nullptr)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "extension graph frame has no typed record");
                const DRW_TableEntry& entry = *entryPointer;
                switch (frame.phase) {
                case Phase::Enter: {
                    if (visiting.count(frame.handle) != 0)
                        return reject(); // Containment/extension edge, not a reactor.
                    const bool visited = frame.dictionaryWithDefault != nullptr
                        ? visitedDictionariesWithDefault.count(frame.handle) != 0
                        : frame.dictionary != nullptr
                        ? visitedDictionaries.count(frame.handle) != 0
                        : frame.record != nullptr
                            ? visitedXRecords.count(frame.handle) != 0
                            : frame.dictionaryVar != nullptr
                                ? visitedDictionaryVars.count(frame.handle) != 0
                                : frame.scale != nullptr
                                    ? visitedScales.count(frame.handle) != 0
                                : frame.mlineStyle != nullptr
                                    ? visitedMLineStyles.count(frame.handle) != 0
                                : frame.mleaderStyle != nullptr
                                    ? visitedMLeaderStyles.count(frame.handle) != 0
                                    : frame.visualStyle != nullptr
                                    ? visitedVisualStyles.count(frame.handle) != 0
                                    : frame.tableStyle != nullptr
                                        ? visitedTableStyles.count(frame.handle) != 0
                                        : frame.detailViewStyle != nullptr
                                            ? visitedDetailViewStyles.count(frame.handle) != 0
                                        : frame.sectionViewStyle != nullptr
                                            ? visitedSectionViewStyles.count(frame.handle) != 0
                                        : frame.plotSettings != nullptr
                                            ? visitedPlotSettings.count(frame.handle) != 0
                                        : frame.rasterVariables != nullptr
                                            ? visitedRasterVariables.count(frame.handle) != 0
                                        : frame.wipeoutVariables != nullptr
                                            ? visitedWipeoutVariables.count(frame.handle) != 0
                                        : frame.sunStudy != nullptr
                                            ? visitedSunStudies.count(frame.handle) != 0
                                        : frame.material != nullptr
                                            ? visitedMaterials.count(frame.handle) != 0
                                        : frame.dbColor != nullptr
                                            ? visitedDbColors.count(frame.handle) != 0
                                        : frame.underlayDefinition != nullptr
                                            ? visitedUnderlayDefinitions.count(frame.handle) != 0
                                        : frame.dimensionAssociation != nullptr
                                            ? visitedDimensionAssociations.count(frame.handle) != 0
                                            : frame.renderSettings != nullptr
                                                ? visitedRenderSettings.count(frame.handle) != 0
                                                : visitedAssociatives.count(frame.handle) != 0;
                    if (visited) {
                        frames.pop_back();
                        break;
                    }
                    if (m_extensionGraphStats.visitedNodes >= m_extensionGraphLimits.maxNodes)
                        return reject(ExtensionGraphFailure::NodeLimit);
                    ++m_extensionGraphStats.visitedNodes;
                    if (frame.associative != nullptr) {
                        const DRW_AssociativeObject& object =
                            *frame.associative;
                        const auto completePrefix = [&object](
                                DRW_AssociativePrefixStatus::Kind kind,
                                std::uint16_t classVersion,
                                std::size_t handles,
                                std::size_t values,
                                std::int32_t count) {
                            return std::count_if(
                                object.m_prefixStatuses.begin(),
                                object.m_prefixStatuses.end(),
                                [kind, classVersion, handles, values, count](
                                        const DRW_AssociativePrefixStatus& status) {
                                    return status.m_kind == kind
                                        && status.m_status
                                            == DRW_AssociativePrefixStatus::ParseStatus::Complete
                                        && status.m_classVersion == classVersion
                                        && status.m_decodedHandleCount == handles
                                        && status.m_decodedValueCount == values
                                        && status.m_decodedCountValue == count;
                                }) == 1;
                        };
                        const auto completeValueDependency = [data](
                                const DRW_AssociativeObject& candidate) {
                            const bool valueKindMatches =
                                candidate.m_valueDependencyValueCode == 40
                                    ? candidate.m_valueDependencyValueKind
                                        == DRW_AssociativeObject::EvalVariantKind::Real
                                        && std::isfinite(
                                            candidate.m_valueDependencyValueReal)
                                    : candidate.m_valueDependencyValueCode == 90
                                        && candidate.m_valueDependencyValueKind
                                            == DRW_AssociativeObject::EvalVariantKind::Int32;
                            return candidate.m_valueDependencyFieldsParsed
                                && candidate.m_valueDependencyClassVersion == 0
                                && valueKindMatches
                                && (data->sourceFormat == dx_source_format::DXF
                                    ? candidate.m_dependencyFieldsParsed
                                    : candidate.m_prefixStatuses.size() == 2u
                                        && std::count_if(
                                            candidate.m_prefixStatuses.begin(),
                                            candidate.m_prefixStatuses.end(),
                                            [&candidate](
                                                    const DRW_AssociativePrefixStatus& status) {
                                                return status.m_kind
                                                        == DRW_AssociativePrefixStatus::Kind::AcDbAssocValueDependency
                                                    && status.m_status
                                                        == DRW_AssociativePrefixStatus::ParseStatus::Complete
                                                    && status.m_classVersion == 0u
                                                    && status.m_decodedHandleCount == 0u
                                                    && status.m_decodedValueCount == 3u
                                                    && status.m_decodedCountValue
                                                        == candidate.m_valueDependencyValueCode;
                                            }) == 1);
                        };
                        const auto variableOwnsDependency = [](
                                const DRW_AssociativeObject& variable,
                                std::uint32_t dependencyHandle) {
                            return variable.m_variableOwnedDependenciesParsed
                                && std::count_if(
                                    variable.m_variableOwnedDependencies.begin(),
                                    variable.m_variableOwnedDependencies.end(),
                                    [dependencyHandle](
                                            const DRW_AssociativeHandleRef& ref) {
                                        return ref.m_isOwned
                                            && ref.m_handle == dependencyHandle;
                                    }) == 1;
                        };
                        const auto validVariableOwnedDependencies =
                            [&](const DRW_AssociativeObject& variable) {
                                const std::size_t count =
                                    variable.m_variableOwnedDependencies.size();
                                if (!variable.m_variableOwnedDependenciesParsed
                                    || count > 1u
                                    || variable.m_variableSuffixMarkerPresent
                                        != (count == 1u)
                                    || (variable.m_variableSuffixMarkerPresent
                                        && variable.m_variableSuffixMarker != 0))
                                    return false;
                                for (const DRW_AssociativeHandleRef& ref :
                                     variable.m_variableOwnedDependencies) {
                                    if (!examineEdge() || !ref.m_isOwned
                                        || ref.m_handle == 0u
                                        || ref.m_handle == DRW::NoHandle
                                        || ref.m_handle == variable.handle)
                                        return false;
                                    const auto child = associativeRecords.find(
                                        ref.m_handle);
                                    if (child == associativeRecords.end()
                                        || layoutSymbolKey(
                                            child->second->m_recordName)
                                            != "ACDBASSOCVALUEDEPENDENCY"
                                        || child->second->parentHandle
                                            != variable.handle
                                        || !child->second->m_dependencyFieldsParsed
                                        || !child->second->m_dependencyWireComplete
                                        || child->second->m_classVersion != 1u
                                        || !completeValueDependency(
                                            *child->second))
                                        return false;
                                }
                                return true;
                            };
                        const bool commonMetadataAdmitted =
                            data->sourceFormat == dx_source_format::DXF
                            ? hasConsistentDxfCommonAppData(object)
                            : object.appData.empty()
                                && object.xDictHandle == 0u;
                        if (data->sourceVersion != DRW::AC1024
                            || !commonMetadataAdmitted
                            || object.extData.size()
                                > DRW::kMaxDxfBinaryPayloadBytes)
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                "associative graph output requires the bounded AC1024 typed profile with source-consistent common metadata");

                        if (layoutSymbolKey(object.m_recordName)
                            == "ACDBASSOCNETWORK") {
                            const bool completeNetworkPrefixes =
                                data->sourceFormat == dx_source_format::DXF
                                ? object.m_networkFieldsParsed
                                : object.m_prefixStatuses.size() == 2u
                                    && completePrefix(
                                        DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
                                        1u, 2u, 0u, 0)
                                    && completePrefix(
                                        DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
                                        1u, object.m_actions.size(), 0u,
                                        static_cast<std::int32_t>(
                                            object.m_actions.size()));
                            const bool rootNetwork =
                                object.m_owningNetworkHandle == 0u;
                            const bool sortDictionaryOwnedNetwork =
                                std::find(m_sortDictionaryHandles.begin(),
                                          m_sortDictionaryHandles.end(),
                                          static_cast<std::uint32_t>(
                                              object.parentHandle))
                                    != m_sortDictionaryHandles.end();
                            const auto selectedChildDictionary =
                                m_selectedDwgAssociativeSource == data
                                    ? m_selectedDwgAssociativeChildDictionaries.find(
                                        object.handle)
                                    : m_selectedDwgAssociativeChildDictionaries.end();
                            const bool selectedDictionaryOwnedNetwork =
                                selectedChildDictionary
                                    != m_selectedDwgAssociativeChildDictionaries.end()
                                && selectedChildDictionary->second
                                    == static_cast<std::uint32_t>(
                                        object.parentHandle)
                                && object.m_owningNetworkHandle
                                    == m_selectedDwgAssociativeRootHandle;
                            const auto hasReciprocalNetworkDictionary =
                                [&dictionaries, data](
                                    const DRW_AssociativeObject& network) {
                                if (network.parentHandle <= 0
                                    || static_cast<std::uint64_t>(
                                           network.parentHandle)
                                        > std::numeric_limits<std::uint32_t>::max())
                                    return false;
                                const std::uint32_t dictionaryHandle =
                                    static_cast<std::uint32_t>(
                                        network.parentHandle);
                                const auto dictionaryAt =
                                    dictionaries.find(dictionaryHandle);
                                if (dictionaryAt == dictionaries.end())
                                    return false;
                                const DRW_Dictionary& dictionary =
                                    *dictionaryAt->second;
                                if (dictionary.countCap
                                    || dictionary.m_entries.size()
                                        > DRW_Dictionary::kMaxEntries
                                    || dictionary.parentHandle == 0u
                                    || dictionary.parentHandle == DRW::NoHandle
                                    || !(data->sourceFormat
                                             == dx_source_format::DWG
                                         ? dictionary.hasCompleteDwgEntries()
                                         : dictionary.hasCompleteDxfEntries()))
                                    return false;
                                std::size_t matchingKeys = 0u;
                                std::size_t matchingTargets = 0u;
                                for (const DRW_Dictionary::Entry& entry :
                                     dictionary.m_entries) {
                                    if (layoutSymbolKey(entry.m_name)
                                        != "ACAD_ASSOCNETWORK")
                                        continue;
                                    ++matchingKeys;
                                    if (entry.m_handle == network.handle)
                                        ++matchingTargets;
                                }
                                return matchingKeys == 1u
                                    && matchingTargets == 1u
                                    && network.reactorHandles
                                        == std::vector<std::uint32_t>{
                                            dictionaryHandle};
                            };
                            const auto sourceBoundDictionaryOwnedNetwork =
                                [&associativeRecords, &dictionaries, data,
                                 &hasReciprocalNetworkDictionary](
                                    const DRW_AssociativeObject& network) {
                                if (network.m_owningNetworkHandle == 0u
                                    || !hasReciprocalNetworkDictionary(network))
                                    return false;
                                const auto networkDictionary =
                                    network.parentHandle <= 0
                                        || static_cast<std::uint64_t>(
                                               network.parentHandle)
                                            > std::numeric_limits<std::uint32_t>::max()
                                    ? dictionaries.end()
                                    : dictionaries.find(
                                          static_cast<std::uint32_t>(
                                              network.parentHandle));
                                if (networkDictionary == dictionaries.end()
                                    || networkDictionary->second->parentHandle
                                        == 0u
                                    || networkDictionary->second->parentHandle
                                        == DRW::NoHandle
                                    || networkDictionary->second->reactorHandles
                                        .size() != 1u
                                    || networkDictionary->second->reactorHandles
                                        .front()
                                            != networkDictionary->second
                                                ->parentHandle)
                                    return false;
                                const std::uint32_t ownerDictionaryHandle =
                                    static_cast<std::uint32_t>(
                                        networkDictionary->second->parentHandle);
                                const auto ownerDictionary =
                                    dictionaries.find(ownerDictionaryHandle);
                                if (ownerDictionary == dictionaries.end()
                                    || ownerDictionary->second->countCap
                                    || ownerDictionary->second->m_entries.size()
                                        > DRW_Dictionary::kMaxEntries
                                    || !(data->sourceFormat
                                             == dx_source_format::DWG
                                         ? ownerDictionary->second
                                               ->hasCompleteDwgEntries()
                                         : ownerDictionary->second
                                               ->hasCompleteDxfEntries()))
                                    return false;
                                std::size_t ownerKeys = 0u;
                                std::size_t ownerTargets = 0u;
                                for (const DRW_Dictionary::Entry& entry :
                                     ownerDictionary->second->m_entries) {
                                    if (layoutSymbolKey(entry.m_name)
                                        != "ACAD_ASSOCNETWORK")
                                        continue;
                                    ++ownerKeys;
                                    if (entry.m_handle
                                        == networkDictionary->first)
                                        ++ownerTargets;
                                }
                                const bool blockRecordOwnsDictionary =
                                    std::any_of(
                                        data->blockRecords.begin(),
                                        data->blockRecords.end(),
                                        [&ownerDictionaryHandle,
                                         &ownerDictionary](
                                            const DRW_Block_Record& record) {
                                            return record.handle
                                                    == ownerDictionary->second
                                                        ->parentHandle
                                                && record.xDictHandle
                                                    == ownerDictionaryHandle;
                                        });
                                if (ownerKeys != 1u || ownerTargets != 1u
                                    || !blockRecordOwnsDictionary)
                                    return false;
                                const auto owner = associativeRecords.find(
                                    network.m_owningNetworkHandle);
                                if (owner == associativeRecords.end()
                                    || layoutSymbolKey(
                                           owner->second->m_recordName)
                                        != "ACDBASSOCNETWORK")
                                    return false;
                                const std::size_t reciprocalActions =
                                    static_cast<std::size_t>(std::count_if(
                                        owner->second->m_actions.begin(),
                                        owner->second->m_actions.end(),
                                        [&network](
                                            const DRW_AssociativeHandleRef& ref) {
                                            return ref.m_handle == network.handle
                                                && !ref.m_isOwned;
                                        }));
                                return reciprocalActions == 1u;
                            };
                            if (!object.m_networkFieldsParsed
                                || object.m_classVersion != 1u
                                || object.m_networkVersion != 0
                                || (!rootNetwork
                                    && !sortDictionaryOwnedNetwork
                                    && !selectedDictionaryOwnedNetwork
                                    && !sourceBoundDictionaryOwnedNetwork(object))
                                || object.m_actionBodyHandle != 0u
                                || object.m_maxDependencyIndex != 0
                                || !object.m_dependencies.empty()
                                || !object.m_ownedParams.empty()
                                || !object.m_ownedActions.empty()
                                || object.m_valueParamCount != 0u
                                || object.m_valueParamsParsed
                                || object.m_actionParamPrefixParsed
                                || object.m_singleDependencyActionParamParsed
                                || object.m_compoundActionParamParsed
                                || object.m_actions.size()
                                    > m_extensionGraphLimits.maxEdges
                                || !completeNetworkPrefixes)
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "ACDBASSOCNETWORK source profile mismatch: parsed="
                                    + std::to_string(object.m_networkFieldsParsed)
                                    + " classVersion="
                                    + std::to_string(object.m_classVersion)
                                    + " networkVersion="
                                    + std::to_string(object.m_networkVersion)
                                    + " owningNetwork="
                                    + std::to_string(object.m_owningNetworkHandle)
                                    + " parent="
                                    + std::to_string(object.parentHandle)
                                    + " actionBody="
                                    + std::to_string(object.m_actionBodyHandle)
                                    + " maxDependencyIndex="
                                    + std::to_string(object.m_maxDependencyIndex)
                                    + " dependencies="
                                    + std::to_string(object.m_dependencies.size())
                                    + " ownedParams="
                                    + std::to_string(object.m_ownedParams.size())
                                    + " ownedActions="
                                    + std::to_string(object.m_ownedActions.size())
                                    + " actions="
                                    + std::to_string(object.m_actions.size())
                                    + " prefixStatuses="
                                    + std::to_string(object.m_prefixStatuses.size()));
                            std::unordered_set<std::uint32_t> actionHandles;
                            actionHandles.reserve(object.m_actions.size());
                            for (const DRW_AssociativeHandleRef& action :
                                 object.m_actions) {
                                if (m_selectedDwgAssociativeSource == data
                                    && object.handle
                                        == m_selectedDwgAssociativeRootHandle
                                    && m_selectedDwgAssociativeChildDictionaries
                                           .count(action.m_handle) == 0u)
                                    continue;
                                if (!examineEdge()
                                    || action.m_handle == 0u
                                    || action.m_handle == DRW::NoHandle
                                    || !actionHandles.insert(
                                        action.m_handle).second) {
                                    return reject(
                                        ExtensionGraphFailure::InvalidGraph,
                                        "ACDBASSOCNETWORK contains an invalid, duplicate, or non-owned action reference");
                                }
                                const auto target = associativeRecords.find(
                                    action.m_handle);
                                const bool variableTarget =
                                    target != associativeRecords.end()
                                    && layoutSymbolKey(
                                        target->second->m_recordName)
                                        == "ACDBASSOCVARIABLE";
                                const bool groupTarget =
                                    target != associativeRecords.end()
                                    && layoutSymbolKey(
                                        target->second->m_recordName)
                                        == "ACDBASSOC2DCONSTRAINTGROUP";
                                const bool nestedNetworkTarget =
                                    target != associativeRecords.end()
                                    && layoutSymbolKey(
                                        target->second->m_recordName)
                                        == "ACDBASSOCNETWORK"
                                    && !action.m_isOwned
                                    && target->second->m_owningNetworkHandle
                                        == object.handle
                                    && (std::find(
                                            m_sortDictionaryHandles.begin(),
                                            m_sortDictionaryHandles.end(),
                                            static_cast<std::uint32_t>(
                                                target->second->parentHandle))
                                            != m_sortDictionaryHandles.end()
                                        || (m_selectedDwgAssociativeSource
                                                == data
                                            && object.handle
                                                == m_selectedDwgAssociativeRootHandle
                                            && m_selectedDwgAssociativeChildDictionaries
                                                .count(action.m_handle) == 1u
                                            && m_selectedDwgAssociativeChildDictionaries
                                                .at(action.m_handle)
                                                == static_cast<std::uint32_t>(
                                                    target->second->parentHandle))
                                        || hasReciprocalNetworkDictionary(
                                            *target->second));
                                const bool ownedActionTarget =
                                    action.m_isOwned
                                    && (variableTarget || groupTarget)
                                    && target->second->parentHandle
                                        == object.handle
                                    && target->second->m_owningNetworkHandle
                                        == object.handle;
                                if (!nestedNetworkTarget
                                    && !ownedActionTarget)
                                    return reject(
                                        ExtensionGraphFailure::InvalidGraph,
                                        "ACDBASSOCNETWORK action target is outside the AC1024 owned child or source-bound non-owned nested-network profile: network="
                                        + std::to_string(object.handle)
                                        + " target="
                                        + std::to_string(action.m_handle)
                                        + " owned="
                                        + std::to_string(action.m_isOwned));
                            }
                        } else if (layoutSymbolKey(object.m_recordName)
                                   == "ACDBASSOC2DCONSTRAINTGROUP") {
                            const auto network = associativeRecords.find(
                                object.m_owningNetworkHandle);
                            const std::size_t ownedMemberships =
                                network == associativeRecords.end() ? 0u
                                : static_cast<std::size_t>(std::count_if(
                                    network->second->m_actions.begin(),
                                    network->second->m_actions.end(),
                                    [&object](const DRW_AssociativeHandleRef& ref) {
                                        return ref.m_handle == object.handle
                                            && ref.m_isOwned;
                                    }));
                            std::unordered_set<std::uint32_t> actionHandles;
                            actionHandles.reserve(
                                object.m_constraintActions.size());
                            std::unordered_map<std::uint32_t,
                                const DRW_AssociativeObject*> actionTargets;
                            actionTargets.reserve(
                                object.m_constraintActions.size());
                            std::unordered_map<std::uint32_t, std::size_t>
                                inlineActionReferences;
                            inlineActionReferences.reserve(
                                object.m_constraintActions.size());
                            std::size_t expectedGroupHandleCount =
                                object.m_constraintActions.size();
                            if (expectedGroupHandleCount
                                > m_extensionGraphLimits.maxEdges)
                                return reject(
                                    ExtensionGraphFailure::EdgeLimit);
                            for (const DRW_AssociativeConstraintNode& node :
                                 object.m_constraintNodes) {
                                const std::size_t nodeHandleCount =
                                    static_cast<std::size_t>(
                                        node.m_hasGeometryDependency)
                                    + static_cast<std::size_t>(
                                        node.m_hasValueDependencyHandle)
                                    + static_cast<std::size_t>(
                                        node.m_hasDimensionDependencyHandle);
                                if (nodeHandleCount
                                    > m_extensionGraphLimits.maxEdges
                                        - expectedGroupHandleCount)
                                    return reject(
                                        ExtensionGraphFailure::EdgeLimit);
                                expectedGroupHandleCount += nodeHandleCount;
                            }
                            const bool completeConstraintGroupPrefixes =
                                data->sourceFormat == dx_source_format::DXF
                                ? object.m_actionPrefixParsed
                                    && object.m_constraintGroupBodyParsed
                                    && object.m_constraintActionsParsed
                                    && object.m_constraintNodesParsed
                                : object.m_prefixStatuses.size() == 2u
                                    && completePrefix(
                                        DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
                                        1u, 2u, 0u, 0)
                                    && completePrefix(
                                        DRW_AssociativePrefixStatus::Kind::AcDbAssoc2dConstraintGroup,
                                        1u, expectedGroupHandleCount,
                                        object.m_constraintNodes.size(),
                                        object.m_constraintNodeCount);
                            const auto classIs = [](
                                    const DRW_AssociativeConstraintNode& node,
                                    const char* className) {
                                return layoutSymbolKey(node.m_className)
                                    == layoutSymbolKey(className);
                            };
                            const auto addNodeActionReference = [&] (
                                    bool present, std::uint64_t reference,
                                    const char* expectedRecord,
                                    bool nullAllowed) {
                                if (!present)
                                    return true;
                                if (reference == 0u)
                                    return nullAllowed;
                                if (reference == DRW::NoHandle
                                    || reference
                                        > std::numeric_limits<std::uint32_t>::max())
                                    return false;
                                const auto handle = static_cast<std::uint32_t>(
                                    reference);
                                const auto action = actionTargets.find(handle);
                                if (action == actionTargets.end()
                                    || layoutSymbolKey(
                                        action->second->m_recordName)
                                        != layoutSymbolKey(expectedRecord)
                                    || action->second->parentHandle
                                        != object.handle)
                                    return false;
                                ++inlineActionReferences[handle];
                                return inlineActionReferences[handle] == 1u;
                            };
                            static constexpr const char* kGeometricalClasses[] = {
                                "AcCenterPointConstraint",
                                "AcColinearConstraint",
                                "AcConcentricConstraint",
                                "AcEqualCurvatureConstraint",
                                "AcEqualDistanceConstraint",
                                "AcEqualHelpParameterConstraint",
                                "AcEqualLengthConstraint",
                                "AcEqualRadiusConstraint",
                                "AcParallelConstraint",
                                "AcFixedConstraint",
                                "AcMidpointConstraint",
                                "AcNormalConstraint",
                                "AcPerpendicularConstraint",
                                "AcPointCoincidenceConstraint",
                                "AcPointCurveConstraint",
                                "AcSymmetricConstraint",
                                "AcTangentConstraint"};
                            if (!object.m_constraintGroupBodyParsed
                                || object.m_constraintGroupVersion
                                    != (data->sourceFormat
                                            == dx_source_format::DXF
                                        ? 2 : 0)
                                || !object.m_constraintActionsParsed
                                || !object.m_constraintNextNodeIdRead
                                || !object.m_constraintNodesParsed
                                || object.m_constraintActionCount < 0
                                || object.m_constraintNodeCount < 0
                                || static_cast<std::size_t>(
                                    object.m_constraintActionCount)
                                    != object.m_constraintActions.size()
                                || static_cast<std::size_t>(
                                    object.m_constraintNodeCount)
                                    != object.m_constraintNodes.size()
                                || object.m_constraintGroupReference != 0u
                                || object.m_classVersion != 1u
                                || object.m_owningNetworkHandle == 0u
                                || object.parentHandle
                                    != object.m_owningNetworkHandle
                                || network == associativeRecords.end()
                                || layoutSymbolKey(
                                    network->second->m_recordName)
                                    != "ACDBASSOCNETWORK"
                                || ownedMemberships != 1u
                                || object.m_actionBodyHandle != 0u
                                || object.m_maxDependencyIndex < 0
                                || static_cast<std::size_t>(
                                    object.m_maxDependencyIndex)
                                    > m_extensionGraphLimits.maxEdges
                                || !object.m_dependencies.empty()
                                || !object.m_ownedParams.empty()
                                || !object.m_ownedActions.empty()
                                || object.m_valueParamCount != 0u
                                || object.m_valueParamsParsed
                                || object.m_actionParamPrefixParsed
                                || object.m_singleDependencyActionParamParsed
                                || object.m_compoundActionParamParsed
                                || !object.m_actions.empty()
                                || !completeConstraintGroupPrefixes)
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "ACDBASSOC2DCONSTRAINTGROUP is outside the fully consumed AC1024 inline constraint-node profile");

                            for (const std::uint32_t actionHandle :
                                 object.m_constraintActions) {
                                if (!examineEdge() || actionHandle == 0u
                                    || actionHandle == DRW::NoHandle
                                    || !actionHandles.insert(
                                        actionHandle).second)
                                    return reject(
                                        ExtensionGraphFailure::InvalidGraph,
                                        "ACDBASSOC2DCONSTRAINTGROUP contains an invalid or duplicate action reference");
                                const auto action = associativeRecords.find(
                                    actionHandle);
                                if (action == associativeRecords.end()
                                    || (layoutSymbolKey(
                                            action->second->m_recordName)
                                            != "ACDBASSOCGEOMDEPENDENCY"
                                        && layoutSymbolKey(
                                            action->second->m_recordName)
                                            != "ACDBASSOCVALUEDEPENDENCY"
                                        && layoutSymbolKey(
                                            action->second->m_recordName)
                                            != "ACDBASSOCDEPENDENCY")
                                    || action->second->parentHandle
                                        != object.handle)
                                    return reject(
                                        ExtensionGraphFailure::InvalidGraph,
                                        "ACDBASSOC2DCONSTRAINTGROUP action is not an owned AC1024 dependency");
                                actionTargets.emplace(actionHandle,
                                                      action->second);
                            }
                            for (const DRW_AssociativeConstraintNode& node :
                                 object.m_constraintNodes) {
                                using DataKind =
                                    DRW_AssociativeConstraintNode::DataKind;
                                bool classAndFlagsValid =
                                    node.m_classDataParsed
                                    && !node.m_hasActiveFlag;
                                const bool noGeometry =
                                    !node.m_hasGeometryDependency;
                                const bool noValue =
                                    !node.m_hasValueDependencyHandle;
                                const bool noDimension =
                                    !node.m_hasDimensionDependencyHandle;
                                switch (node.m_dataKind) {
                                case DataKind::Geometrical:
                                    classAndFlagsValid = classAndFlagsValid
                                        && std::any_of(
                                            std::begin(kGeometricalClasses),
                                            std::end(kGeometricalClasses),
                                            [&](const char* name) {
                                                return classIs(node, name);
                                            })
                                        && noGeometry && noValue && noDimension
                                        && !node.m_hasDatumLineIndex
                                        && !node.m_hasPoint
                                        && !node.m_hasDistance
                                        && !node.m_hasReserved
                                        && !node.m_hasRigidSetReservedFlag
                                        && !node.m_hasRigidSetTransform;
                                    break;
                                case DataKind::Horizontal:
                                case DataKind::Vertical:
                                    classAndFlagsValid = classAndFlagsValid
                                        && classIs(node,
                                            node.m_dataKind
                                                == DataKind::Horizontal
                                            ? "AcHorizontalConstraint"
                                            : "AcVerticalConstraint")
                                        && noGeometry && noValue && noDimension
                                        && node.m_hasDatumLineIndex
                                        && !node.m_hasPoint
                                        && !node.m_hasDistance
                                        && !node.m_hasReserved
                                        && !node.m_hasRigidSetReservedFlag
                                        && !node.m_hasRigidSetTransform;
                                    break;
                                case DataKind::RadiusDiameter:
                                    classAndFlagsValid = classAndFlagsValid
                                        && classIs(node,
                                            "AcRadiusDiameterConstraint")
                                        && noGeometry
                                        && node.m_hasValueDependencyHandle
                                        && node.m_hasDimensionDependencyHandle
                                        && !node.m_hasDatumLineIndex
                                        && !node.m_hasPoint
                                        && !node.m_hasDistance
                                        && !node.m_hasReserved
                                        && !node.m_hasRigidSetReservedFlag
                                        && !node.m_hasRigidSetTransform;
                                    break;
                                case DataKind::Line:
                                    classAndFlagsValid = classAndFlagsValid
                                        && classIs(node,
                                            "AcConstrainedDatumLine")
                                        && node.m_hasGeometryDependency
                                        && noValue && noDimension
                                        && !node.m_hasDatumLineIndex
                                        && node.m_hasPoint
                                        && !node.m_hasDistance
                                        && !node.m_hasReserved
                                        && !node.m_hasRigidSetReservedFlag
                                        && !node.m_hasRigidSetTransform;
                                    break;
                                case DataKind::ImplicitPoint:
                                    classAndFlagsValid = classAndFlagsValid
                                        && classIs(node,
                                            "AcConstrainedImplicitPoint")
                                        && node.m_hasGeometryDependency
                                        && noValue && noDimension
                                        && !node.m_hasDatumLineIndex
                                        && !node.m_hasDistance
                                        && !node.m_hasReserved
                                        && !node.m_hasRigidSetReservedFlag
                                        && !node.m_hasRigidSetTransform;
                                    break;
                                case DataKind::BoundedLine:
                                    classAndFlagsValid = classAndFlagsValid
                                        && classIs(node,
                                            "AcConstrainedBoundedLine")
                                        && node.m_hasGeometryDependency
                                        && noValue && noDimension
                                        && !node.m_hasDatumLineIndex
                                        && node.m_hasPoint
                                        && !node.m_hasDistance
                                        && !node.m_hasReserved
                                        && !node.m_hasRigidSetReservedFlag
                                        && !node.m_hasRigidSetTransform;
                                    break;
                                case DataKind::Circle:
                                case DataKind::Arc:
                                    classAndFlagsValid = classAndFlagsValid
                                        && classIs(node,
                                            node.m_dataKind == DataKind::Circle
                                                ? "AcConstrainedCircle"
                                                : "AcConstrainedArc")
                                        && node.m_hasGeometryDependency
                                        && noValue && noDimension
                                        && !node.m_hasDatumLineIndex
                                        && !node.m_hasPoint
                                        && !node.m_hasDistance
                                        && !node.m_hasReserved
                                        && !node.m_hasRigidSetReservedFlag
                                        && !node.m_hasRigidSetTransform;
                                    break;
                                case DataKind::Distance:
                                    classAndFlagsValid = classAndFlagsValid
                                        && classIs(node,
                                            "AcDistanceConstraint")
                                        && noGeometry
                                        && node.m_hasValueDependencyHandle
                                        && node.m_hasDimensionDependencyHandle
                                        && !node.m_hasDatumLineIndex
                                        && !node.m_hasPoint
                                        && !node.m_hasReserved
                                        && !node.m_hasRigidSetReservedFlag
                                        && !node.m_hasRigidSetTransform;
                                    break;
                                case DataKind::RigidSet:
                                    classAndFlagsValid = classAndFlagsValid
                                        && classIs(node,
                                            "AcConstrainedRigidSet")
                                        && node.m_hasGeometryDependency
                                        && noValue && noDimension
                                        && !node.m_hasDatumLineIndex
                                        && !node.m_hasPoint
                                        && !node.m_hasDistance
                                        && !node.m_hasReserved
                                        && node.m_hasRigidSetReservedFlag
                                        && node.m_hasRigidSetTransform;
                                    break;
                                case DataKind::Unsupported:
                                    classAndFlagsValid = false;
                                    break;
                                }
                                if (!classAndFlagsValid)
                                    return reject(
                                        ExtensionGraphFailure::InvalidGraph,
                                        "ACDBASSOC2DCONSTRAINTGROUP node is outside the witnessed AC1024 class/DataKind profile");
                                const bool nullGeometryAllowed =
                                    node.m_dataKind == DataKind::Line
                                    || node.m_dataKind == DataKind::RigidSet
                                    || (node.m_dataKind
                                            == DataKind::ImplicitPoint
                                        && !node.m_hasPoint);
                                if (!addNodeActionReference(
                                        node.m_hasGeometryDependency,
                                        node.m_geometryDependencyHandle,
                                        "ACDBASSOCGEOMDEPENDENCY",
                                        nullGeometryAllowed)
                                    || (node.m_hasGeometryDependency
                                        && node.m_geometryDependencyCode
                                            != DRW::DwgSoftPointer)
                                    ) {
                                    return reject(
                                        ExtensionGraphFailure::InvalidGraph,
                                        "ACDBASSOC2DCONSTRAINTGROUP geometry reference is outside its listed AC1024 geometry-dependency role (node "
                                            + std::to_string(node.m_nodeId)
                                            + ", handle "
                                            + std::to_string(
                                                node.m_geometryDependencyHandle)
                                            + ")");
                                }
                                if (!addNodeActionReference(
                                        node.m_hasValueDependencyHandle,
                                        node.m_valueDependencyHandle,
                                        "ACDBASSOCVALUEDEPENDENCY", false)
                                    || (node.m_hasValueDependencyHandle
                                        && node.m_valueDependencyCode
                                            != DRW::DwgHardPointer))
                                    return reject(
                                        ExtensionGraphFailure::InvalidGraph,
                                        "ACDBASSOC2DCONSTRAINTGROUP value reference is outside its listed AC1024 value-dependency role (node "
                                            + std::to_string(node.m_nodeId)
                                            + ", handle "
                                            + std::to_string(
                                                node.m_valueDependencyHandle)
                                            + ")");
                                if (!addNodeActionReference(
                                        node.m_hasDimensionDependencyHandle,
                                        node.m_dimensionDependencyHandle,
                                        "ACDBASSOCDEPENDENCY", false)
                                    || (node.m_hasDimensionDependencyHandle
                                        && node.m_dimensionDependencyCode
                                            != DRW::DwgHardPointer))
                                    return reject(
                                        ExtensionGraphFailure::InvalidGraph,
                                        "ACDBASSOC2DCONSTRAINTGROUP dimension reference is outside its listed AC1024 dependency role (node "
                                            + std::to_string(node.m_nodeId)
                                            + ", handle "
                                            + std::to_string(
                                                node.m_dimensionDependencyHandle)
                                            + ")");
                            }
                            for (const std::uint32_t actionHandle :
                                 actionHandles) {
                                if (inlineActionReferences[actionHandle] != 1u)
                                    return reject(
                                        ExtensionGraphFailure::InvalidGraph,
                                        "ACDBASSOC2DCONSTRAINTGROUP action list and inline node references do not close exactly once");
                            }
                        } else if (layoutSymbolKey(object.m_recordName)
                                   == "ACDBASSOCDEPENDENCY") {
                            const auto owner = associativeRecords.find(
                                static_cast<std::uint32_t>(object.parentHandle));
                            const DRW_AssociativeObject* ownerGroup =
                                owner == associativeRecords.end()
                                    ? nullptr : owner->second;
                            const auto targetEntity =
                                associativeEntityTargets.find(
                                    object.m_dependencyHandle);
                            const auto body = associativeRecords.find(
                                object.m_dependencyBodyHandle);
                            const std::size_t actionMembership =
                                ownerGroup == nullptr ? 0u
                                : static_cast<std::size_t>(std::count(
                                    ownerGroup->m_constraintActions.begin(),
                                    ownerGroup->m_constraintActions.end(),
                                    object.handle));
                            const std::size_t bodyOwners =
                                static_cast<std::size_t>(std::count_if(
                                    associativeRecords.begin(),
                                    associativeRecords.end(),
                                    [&object](const auto& candidate) {
                                        return candidate.second
                                                ->m_dependencyBodyHandle
                                            == object.m_dependencyBodyHandle;
                                    }));
                            const DRW_Entity* target =
                                targetEntity == associativeEntityTargets.end()
                                    ? nullptr : targetEntity->second;
                            const bool dimensionTarget =
                                target != nullptr
                                && ((target->eType == DRW::DIMLINEAR
                                     && dynamic_cast<const DRW_DimLinear*>(
                                            target) != nullptr)
                                    || (target->eType == DRW::DIMDIAMETRIC
                                        && dynamic_cast<const DRW_DimDiametric*>(
                                               target) != nullptr));
                            const bool targetBacklink = target != nullptr
                                && std::count(target->reactorHandles.begin(),
                                              target->reactorHandles.end(),
                                              object.handle) == 1;
                            const DRW_AssociativeObject* bodyObject =
                                body == associativeRecords.end()
                                    ? nullptr : body->second;
                            const auto dynamicTarget =
                                dynamicBlockObjectsByHandle.find(
                                    object.m_dependencyHandle);
                            const auto dynamicBody =
                                dynamicBlockObjectsByHandle.find(
                                    object.m_dependencyBodyHandle);
                            const DRW_DynamicBlockObject* targetParameter =
                                dynamicTarget
                                    == dynamicBlockObjectsByHandle.end()
                                    ? nullptr : dynamicTarget->second;
                            const DRW_DynamicBlockObject* dependencyBody =
                                dynamicBody
                                    == dynamicBlockObjectsByHandle.end()
                                    ? nullptr : dynamicBody->second;
                            const bool parameterTargetProfile =
                                targetParameter != nullptr
                                && targetParameter->m_bodyFullyDecoded
                                && targetParameter->m_evalExprParsed
                                && targetParameter->m_elementParsed
                                && (targetParameter->m_kind
                                        == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                                    || targetParameter->m_kind
                                        == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter);
                            const bool dependencyBodyProfile =
                                dependencyBody != nullptr
                                && dependencyBody->m_kind
                                    == DRW_DynamicBlockObject::Kind::ParameterDependencyBody
                                && dependencyBody->m_recordName
                                    == "BLOCKPARAMDEPENDENCYBODY"
                                && dependencyBody->m_bodyFullyDecoded
                                && dependencyBody->parentHandle
                                    == object.handle
                                && dependencyBody->m_adbVersion == 1
                                && dependencyBody->m_dimensionBaseVersion == 1
                                && dependencyBody->m_classVersion == 0
                                && !dependencyBody->m_dependencyName.empty()
                                && dependencyBody->xDictHandle == 0u
                                && dependencyBody->appData.empty()
                                && dependencyBody->extData.empty()
                                && dependencyBody->reactorHandles.empty();
                            const std::array<std::uint32_t, 3> dynamicLinks{{
                                object.m_readDependencyHandle,
                                object.m_writeDependencyHandle,
                                object.m_dependencyNodeHandle}};
                            const bool dynamicDependencyOwnerProfile =
                                ownerGroup != nullptr
                                && layoutSymbolKey(ownerGroup->m_recordName)
                                    == "ACDBASSOC2DCONSTRAINTGROUP"
                                && actionMembership == 1u
                                && ownerGroup->m_constraintActionsParsed
                                && std::all_of(
                                    dynamicLinks.begin(),
                                    dynamicLinks.end(),
                                    [&associativeRecords, &object](
                                            std::uint32_t handle) {
                                        if (handle == 0u)
                                            return true;
                                        const auto peer =
                                            associativeRecords.find(handle);
                                        return peer
                                                != associativeRecords.end()
                                            && layoutSymbolKey(
                                                peer->second->m_recordName)
                                                == "ACDBASSOCDEPENDENCY"
                                            && peer->second->m_dependencyHandle
                                                == object.m_dependencyHandle;
                                    });
                            const bool dynamicDependencyProfile =
                                object.m_dependencyFieldsParsed
                                && object.m_dependencyWireComplete
                                && object.m_classVersion == 1u
                                && object.m_status == 0
                                && object.m_dependencyOrder == 0
                                && !object.m_dependencyIsRead
                                && object.m_dependencyIsWrite
                                && !object.m_dependencyIsAttachedToObject
                                && object.m_dependencyIsDelegatingToOwningAction
                                && object.m_dependencyHandle != 0u
                                && object.m_dependencyHandle != DRW::NoHandle
                                && object.m_dependencyBodyHandle != 0u
                                && object.m_dependencyBodyHandle != DRW::NoHandle
                                && !object.m_dependencyNamePresent
                                && object.m_dependencyName.empty()
                                && object.xDictHandle == 0u
                                && object.appData.empty()
                                && object.extData.empty()
                                && object.reactorHandles.empty()
                                && (data->sourceFormat
                                        == dx_source_format::DXF
                                    ? object.m_dependencyFieldsParsed
                                        && object.m_dependencyWireComplete
                                    : object.m_prefixStatuses.size() == 1u
                                        && completePrefix(
                                            DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency,
                                            1u, 4u, 0u, 0))
                                && parameterTargetProfile
                                && dependencyBodyProfile
                                && bodyOwners == 1u
                                && dynamicDependencyOwnerProfile;
                            const bool completeDimensionBodyPrefix =
                                bodyObject != nullptr
                                && (data->sourceFormat
                                        == dx_source_format::DXF
                                    ? bodyObject->m_dimensionDependencyBodyParsed
                                    : std::count_if(
                                        bodyObject->m_prefixStatuses.begin(),
                                        bodyObject->m_prefixStatuses.end(),
                                        [](const DRW_AssociativePrefixStatus& status) {
                                            return status.m_kind
                                                    == DRW_AssociativePrefixStatus::Kind::AcDbAssocDependencyBody
                                                && status.m_status
                                                    == DRW_AssociativePrefixStatus::ParseStatus::Complete
                                                && status.m_classVersion == 1u
                                                && status.m_decodedHandleCount == 0u
                                                && status.m_decodedValueCount == 4u
                                                && status.m_decodedCountValue == 0;
                                        }) == 1);
                            const bool completeDependencyObjectPrefix =
                                data->sourceFormat == dx_source_format::DXF
                                ? object.m_dependencyFieldsParsed
                                    && object.m_dependencyWireComplete
                                : object.m_prefixStatuses.size() == 1u
                                    && completePrefix(
                                        DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency,
                                        1u, 4u, 0u, 0);
                            if (!dynamicDependencyProfile
                                && (!object.m_dependencyFieldsParsed
                                || !object.m_dependencyWireComplete
                                || object.m_classVersion != 1u
                                || object.m_dependencyOrder != 0
                                || !object.m_dependencyIsWrite
                                || !object.m_dependencyIsAttachedToObject
                                || !object.m_dependencyIsDelegatingToOwningAction
                                || object.m_dependencyHandle == 0u
                                || object.m_dependencyHandle == DRW::NoHandle
                                || object.m_dependencyBodyHandle == 0u
                                || object.m_dependencyBodyHandle == DRW::NoHandle
                                || object.m_dependencyNamePresent
                                || !object.m_dependencyName.empty()
                                || object.m_readDependencyHandle != 0u
                                || object.m_dependencyNodeHandle != 0u
                                || object.m_writeDependencyHandle != 0u
                                || object.xDictHandle != 0u
                                || !object.appData.empty()
                                || !object.extData.empty()
                                || object.reactorHandles.size() != 0u
                                || !completeDependencyObjectPrefix
                                || ownerGroup == nullptr
                                || layoutSymbolKey(ownerGroup->m_recordName)
                                    != "ACDBASSOC2DCONSTRAINTGROUP"
                                || actionMembership != 1u
                                || !ownerGroup->m_constraintActionsParsed
                                || !dimensionTarget || !targetBacklink
                                || bodyObject == nullptr
                                || (layoutSymbolKey(bodyObject->m_recordName)
                                        != "ACDBASSOCDIMDEPENDENCYBODY"
                                    && layoutSymbolKey(bodyObject->m_recordName)
                                        != "ASSOCDIMDEPENDENCYBODY")
                                || !bodyObject->m_dimensionDependencyBodyParsed
                                || bodyObject->m_dependencyBodyVersion != 1u
                                || bodyObject->m_dimBaseVersion != 1u
                                || bodyObject->m_classVersion != 1u
                                || bodyObject->parentHandle != object.handle
                                || bodyOwners != 1u
                                || bodyObject->xDictHandle != 0u
                                || !bodyObject->appData.empty()
                                || !bodyObject->extData.empty()
                                || !bodyObject->reactorHandles.empty()
                                || (data->sourceFormat
                                        != dx_source_format::DXF
                                    && bodyObject->m_prefixStatuses.size() != 1u)
                                || !completeDimensionBodyPrefix))
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "ACDBASSOCDEPENDENCY or its dimension body is outside the source-bound AC1024 group-owned dimension profile");
                        } else if (layoutSymbolKey(object.m_recordName)
                                       == "ACDBASSOCDIMDEPENDENCYBODY"
                                   || layoutSymbolKey(object.m_recordName)
                                       == "ASSOCDIMDEPENDENCYBODY") {
                            const auto owner = associativeRecords.find(
                                static_cast<std::uint32_t>(object.parentHandle));
                            if (owner == associativeRecords.end()
                                || layoutSymbolKey(owner->second->m_recordName)
                                    != "ACDBASSOCDEPENDENCY"
                                || owner->second->m_dependencyBodyHandle
                                    != object.handle)
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "ASSOCDIMDEPENDENCYBODY is not the selected body of its source-bound dimension dependency");
                        } else if (layoutSymbolKey(object.m_recordName)
                                   == "ACDBASSOCGEOMDEPENDENCY") {
                            const auto owner = associativeRecords.find(
                                static_cast<std::uint32_t>(object.parentHandle));
                            const DRW_AssociativeObject* ownerGroup =
                                owner == associativeRecords.end()
                                    ? nullptr : owner->second;
                            const auto groupActionCount =
                                ownerGroup == nullptr ? 0u
                                : static_cast<std::size_t>(std::count(
                                    ownerGroup->m_constraintActions.begin(),
                                    ownerGroup->m_constraintActions.end(),
                                    object.handle));
                            const auto groupNodeReferenceCount =
                                ownerGroup == nullptr ? 0u
                                : static_cast<std::size_t>(std::count_if(
                                    ownerGroup->m_constraintNodes.begin(),
                                    ownerGroup->m_constraintNodes.end(),
                                    [&object](
                                        const DRW_AssociativeConstraintNode& node) {
                                        return node.m_hasGeometryDependency
                                            && node.m_geometryDependencyHandle
                                                == object.handle;
                                    }));
                            const auto dependentEntity =
                                associativeEntityTargets.find(
                                    object.m_dependencyHandle);
                            const std::size_t dependentEntityBacklinks =
                                dependentEntity == associativeEntityTargets.end()
                                    ? 0u
                                    : static_cast<std::size_t>(std::count(
                                        dependentEntity->second->reactorHandles.begin(),
                                        dependentEntity->second->reactorHandles.end(),
                                        object.handle));
                            const bool completeGeometryPrefixes =
                                data->sourceFormat == dx_source_format::DXF
                                ? object.m_dependencyFieldsParsed
                                    && object.m_geomDependencyFieldsParsed
                                : object.m_prefixStatuses.size() == 2u
                                    && completePrefix(
                                        DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency,
                                        1u, 4u, 0u, 0)
                                    && completePrefix(
                                        DRW_AssociativePrefixStatus::Kind::AcDbAssocGeomDependency,
                                        0u, 0u, 4u, 0);
                            const auto validGeometrySubentity = [](
                                    const DRW_AssociativeObject& candidate) {
                                return candidate.m_geomPersistentSubentityClassName
                                        == "AcDbAssocSingleEdgePersSubentId"
                                    ? !candidate.m_geomPersistentSubentityFieldsParsed
                                        && candidate.m_geomPersistentSubentityClassVersion
                                            == 0
                                        && candidate.m_geomPersistentSubentityIndex1
                                            == 0
                                        && candidate.m_geomPersistentSubentityIndex2
                                            == 0
                                    : candidate.m_geomPersistentSubentityClassName
                                            == "AcDbAssocEdgePersSubentId"
                                        && candidate.m_geomPersistentSubentityFieldsParsed
                                        && candidate.m_geomPersistentSubentityClassVersion
                                            == 0
                                        && candidate.m_geomPersistentSubentityIndex1
                                            >= 0
                                        && candidate.m_geomPersistentSubentityIndex2
                                            >= 0;
                            };
                            const auto validGeometryPeer =
                                [&](std::uint32_t peerHandle,
                                    bool readPeer) {
                                if (peerHandle == 0u)
                                    return true;
                                const auto peerAt = associativeRecords.find(
                                    peerHandle);
                                if (peerAt == associativeRecords.end()
                                    || peerHandle == object.handle)
                                    return false;
                                const DRW_AssociativeObject& peer =
                                    *peerAt->second;
                                const auto peerGroupAt =
                                    associativeRecords.find(
                                        static_cast<std::uint32_t>(
                                            peer.parentHandle));
                                const DRW_AssociativeObject* peerGroup =
                                    peerGroupAt == associativeRecords.end()
                                        ? nullptr : peerGroupAt->second;
                                const std::size_t peerActionCount =
                                    peerGroup == nullptr ? 0u
                                    : static_cast<std::size_t>(std::count(
                                        peerGroup->m_constraintActions.begin(),
                                        peerGroup->m_constraintActions.end(),
                                        peer.handle));
                                const bool reciprocal = readPeer
                                    ? peer.m_writeDependencyHandle
                                            == object.handle
                                        && (peer.m_dependencyNodeHandle == 0u
                                            || peer.m_dependencyNodeHandle
                                                == peer.m_writeDependencyHandle)
                                    : peer.m_readDependencyHandle
                                        == object.handle;
                                return layoutSymbolKey(peer.m_recordName)
                                        == "ACDBASSOCGEOMDEPENDENCY"
                                    && peer.m_dependencyFieldsParsed
                                    && peer.m_dependencyWireComplete
                                    && peer.m_classVersion == 1u
                                    && (peer.m_dependencyOrder == 0
                                        || peer.m_dependencyOrder == -10000)
                                    && peer.m_dependencyHandle
                                        == object.m_dependencyHandle
                                    && peer.m_dependencyBodyHandle == 0u
                                    && !peer.m_dependencyNamePresent
                                    && peer.m_dependencyName.empty()
                                    && peer.m_geomDependencyFieldsParsed
                                    && peer.m_geomClassVersion == 0
                                    && peer.m_geomEnabled
                                    && !peer.m_geomDependentOnCompoundObject
                                    && validGeometrySubentity(peer)
                                    && peer.parentHandle == object.parentHandle
                                    && peerGroup != nullptr
                                    && layoutSymbolKey(peerGroup->m_recordName)
                                        == "ACDBASSOC2DCONSTRAINTGROUP"
                                    && peerGroup->m_constraintActionsParsed
                                    && peerActionCount == 1u
                                    && reciprocal;
                            };
                            const bool completePeerLinks =
                                (object.m_writeDependencyHandle == 0u
                                    || object.m_dependencyNodeHandle == 0u
                                    || object.m_writeDependencyHandle
                                        == object.m_dependencyNodeHandle)
                                && validGeometryPeer(
                                    object.m_readDependencyHandle, true)
                                && validGeometryPeer(
                                    object.m_writeDependencyHandle, false);
                            const bool completeSubentity =
                                validGeometrySubentity(object);
                            if (!object.m_dependencyFieldsParsed
                                || !object.m_dependencyWireComplete
                                || object.m_classVersion != 1u
                                || (object.m_dependencyOrder != 0
                                    && object.m_dependencyOrder != -10000)
                                || object.m_dependencyHandle == 0u
                                || object.m_dependencyHandle == DRW::NoHandle
                                || object.m_dependencyBodyHandle != 0u
                                || object.m_dependencyNamePresent
                                || !object.m_dependencyName.empty()
                                || !object.m_geomDependencyFieldsParsed
                                || object.m_geomClassVersion != 0
                                || !object.m_geomEnabled
                                || !completeSubentity
                                || !completePeerLinks
                                || object.m_geomDependentOnCompoundObject
                                || !completeGeometryPrefixes
                                || ownerGroup == nullptr
                                || layoutSymbolKey(ownerGroup->m_recordName)
                                    != "ACDBASSOC2DCONSTRAINTGROUP"
                                || groupActionCount != 1u
                                || groupNodeReferenceCount != 1u
                                || dependentEntity
                                    == associativeEntityTargets.end()
                                || dependentEntityBacklinks != 1u)
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "ACDBASSOCGEOMDEPENDENCY profile mismatch: handle="
                                    + std::to_string(object.handle)
                                    + " dependencyParsed="
                                    + std::to_string(object.m_dependencyFieldsParsed)
                                    + " dependencyWire="
                                    + std::to_string(object.m_dependencyWireComplete)
                                    + " dependencyClass="
                                    + std::to_string(object.m_classVersion)
                                    + " order="
                                    + std::to_string(object.m_dependencyOrder)
                                    + " dependencyTarget="
                                    + std::to_string(object.m_dependencyHandle)
                                    + " geomParsed="
                                    + std::to_string(object.m_geomDependencyFieldsParsed)
                                    + " geomClass="
                                    + std::to_string(object.m_geomClassVersion)
                                    + " enabled="
                                    + std::to_string(object.m_geomEnabled)
                                    + " subentity="
                                    + object.m_geomPersistentSubentityClassName
                                    + " compound="
                                    + std::to_string(object.m_geomDependentOnCompoundObject)
                                    + " subentityFields="
                                    + std::to_string(
                                        object.m_geomPersistentSubentityFieldsParsed)
                                    + " subentityVersion="
                                    + std::to_string(
                                        object.m_geomPersistentSubentityClassVersion)
                                    + " indices="
                                    + std::to_string(
                                        object.m_geomPersistentSubentityIndex1)
                                    + ","
                                    + std::to_string(
                                        object.m_geomPersistentSubentityIndex2)
                                    + " body="
                                    + std::to_string(
                                        object.m_dependencyBodyHandle)
                                    + " namePresent="
                                    + std::to_string(
                                        object.m_dependencyNamePresent)
                                    + " nameSize="
                                    + std::to_string(
                                        object.m_dependencyName.size())
                                    + " prefixComplete="
                                    + std::to_string(completeGeometryPrefixes)
                                    + " group="
                                    + std::to_string(object.parentHandle)
                                    + " groupActions="
                                    + std::to_string(groupActionCount)
                                    + " nodeRefs="
                                    + std::to_string(groupNodeReferenceCount)
                                    + " entityTarget="
                                    + std::to_string(dependentEntity
                                        != associativeEntityTargets.end())
                                    + " backlinks="
                                    + std::to_string(dependentEntityBacklinks));
                        } else if (layoutSymbolKey(object.m_recordName)
                                   == "ACDBASSOCVARIABLE") {
                            const auto network = associativeRecords.find(
                                object.m_owningNetworkHandle);
                            const std::size_t ownedMemberships =
                                network == associativeRecords.end() ? 0u
                                : static_cast<std::size_t>(std::count_if(
                                    network->second->m_actions.begin(),
                                    network->second->m_actions.end(),
                                    [&object](const DRW_AssociativeHandleRef& ref) {
                                        return ref.m_handle == object.handle
                                            && ref.m_isOwned;
                                    }));
                            const bool validValue =
                                (object.m_variableValueCode == 40
                                    && object.m_variableValueKind
                                        == DRW_AssociativeObject::EvalVariantKind::Real
                                    && std::isfinite(object.m_variableValueReal))
                                || (object.m_variableValueCode == 90
                                    && object.m_variableValueKind
                                        == DRW_AssociativeObject::EvalVariantKind::Int32);
                            const bool completeVariablePrefixes =
                                data->sourceFormat == dx_source_format::DXF
                                ? object.m_actionPrefixParsed
                                    && object.m_associativeVariableFieldsParsed
                                : object.m_prefixStatuses.size() == 2u
                                    && completePrefix(
                                        DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
                                        1u, 2u, 0u, 0)
                                    && completePrefix(
                                        DRW_AssociativePrefixStatus::Kind::AcDbAssocVariable,
                                        2u,
                                        object.m_variableOwnedDependencies.size(),
                                        10u,
                                        static_cast<std::int32_t>(
                                            object.m_variableOwnedDependencies.size()));
                            const bool completeVariableDependencies =
                                data->sourceFormat == dx_source_format::DXF
                                ? object.m_variableOwnedDependencies.empty()
                                : object.m_variableOwnedDependenciesParsed
                                    && validVariableOwnedDependencies(object);
                            if (!object.m_associativeVariableFieldsParsed
                                || (data->sourceFormat
                                        != dx_source_format::DXF
                                    && !object.m_associativeVariableWireComplete)
                                || !object.m_variableValueParsed
                                || object.m_variableClassVersion != 2
                                || object.m_classVersion != 1u
                                || object.m_owningNetworkHandle == 0u
                                || object.parentHandle
                                    != object.m_owningNetworkHandle
                                || network == associativeRecords.end()
                                || layoutSymbolKey(
                                    network->second->m_recordName)
                                    != "ACDBASSOCNETWORK"
                                || ownedMemberships != 1u
                                || object.m_actionBodyHandle != 0u
                                || object.m_maxDependencyIndex < 0
                                || static_cast<std::size_t>(
                                    object.m_maxDependencyIndex)
                                    > m_extensionGraphLimits.maxEdges
                                || !object.m_dependencies.empty()
                                || !object.m_ownedParams.empty()
                                || !object.m_ownedActions.empty()
                                || object.m_valueParamCount != 0u
                                || object.m_valueParamsParsed
                                || object.m_actionParamPrefixParsed
                                || object.m_singleDependencyActionParamParsed
                                || object.m_compoundActionParamParsed
                                || !object.m_actions.empty()
                                || object.m_variableOwnedDependencies.size() > 1u
                                || !completeVariablePrefixes
                                || !completeVariableDependencies
                                || !validValue)
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "ACDBASSOCVARIABLE is outside the fully consumed, owned AC1024 action profile");
                        } else if (layoutSymbolKey(object.m_recordName)
                                   == "ACDBASSOCVALUEDEPENDENCY") {
                            const auto owner = associativeRecords.find(
                                object.parentHandle);
                            const auto target = associativeRecords.find(
                                object.m_dependencyHandle);
                            const auto isVariable = [](
                                    const DRW_AssociativeObject* candidate) {
                                return candidate != nullptr
                                    && layoutSymbolKey(
                                        candidate->m_recordName)
                                        == "ACDBASSOCVARIABLE";
                            };
                            const auto isConstraintGroup = [](
                                    const DRW_AssociativeObject* candidate) {
                                return candidate != nullptr
                                    && layoutSymbolKey(
                                        candidate->m_recordName)
                                        == "ACDBASSOC2DCONSTRAINTGROUP";
                            };
                            const auto countOwnedAction = [](
                                    const DRW_AssociativeObject& network,
                                    std::uint32_t actionHandle) {
                                return std::count_if(
                                    network.m_actions.begin(),
                                    network.m_actions.end(),
                                    [actionHandle](
                                            const DRW_AssociativeHandleRef& ref) {
                                        return ref.m_handle == actionHandle
                                            && ref.m_isOwned;
                                    });
                            };
                            const DRW_AssociativeObject* ownerAction =
                                owner == associativeRecords.end()
                                    ? nullptr : owner->second;
                            const DRW_AssociativeObject* targetVariable =
                                target == associativeRecords.end()
                                    ? nullptr : target->second;
                            const bool ownerIsVariable =
                                isVariable(ownerAction);
                            const bool ownerIsGroup =
                                isConstraintGroup(ownerAction);
                            const std::uint32_t ownerNetworkHandle =
                                ownerIsVariable || ownerIsGroup
                                    ? ownerAction->m_owningNetworkHandle : 0u;
                            const auto network = ownerNetworkHandle != 0u
                                && ownerNetworkHandle != DRW::NoHandle
                                ? associativeRecords.find(
                                    ownerNetworkHandle)
                                : associativeRecords.end();
                            const DRW_AssociativeObject* owningNetwork =
                                network == associativeRecords.end()
                                    ? nullptr : network->second;
                            const std::size_t targetBacklinks =
                                isVariable(targetVariable)
                                    ? static_cast<std::size_t>(std::count(
                                        targetVariable->reactorHandles.begin(),
                                        targetVariable->reactorHandles.end(),
                                        object.handle))
                                    : 0u;
                            const auto validActionOwner = [&] (
                                    const DRW_AssociativeObject* candidate,
                                    std::uint32_t dependencyHandle) {
                                if (candidate == nullptr
                                    || candidate->parentHandle
                                        != ownerNetworkHandle
                                    || ownerNetworkHandle == 0u
                                    || ownerNetworkHandle == DRW::NoHandle)
                                    return false;
                                if (isConstraintGroup(candidate)) {
                                    return candidate->m_owningNetworkHandle
                                            == ownerNetworkHandle
                                        && candidate->m_constraintActionsParsed
                                        && std::count(
                                            candidate->m_constraintActions.begin(),
                                            candidate->m_constraintActions.end(),
                                            dependencyHandle) == 1;
                                }
                                return isVariable(candidate)
                                    && candidate->m_owningNetworkHandle
                                        == ownerNetworkHandle
                                    && (data->sourceFormat
                                            == dx_source_format::DXF
                                        ? candidate->m_actionPrefixParsed
                                            && candidate->m_associativeVariableFieldsParsed
                                        : variableOwnsDependency(
                                            *candidate, dependencyHandle));
                            };
                            const auto validDependencyPeer =
                                [&](std::uint32_t peerHandle,
                                    bool peerNode) {
                                if (peerHandle == 0u)
                                    return true;
                                const auto peerIt = associativeRecords.find(
                                    peerHandle);
                                if (peerIt == associativeRecords.end()
                                    || peerHandle == object.handle)
                                    return false;
                                const DRW_AssociativeObject& peer =
                                    *peerIt->second;
                                if (layoutSymbolKey(peer.m_recordName)
                                        != "ACDBASSOCVALUEDEPENDENCY"
                                    || !peer.m_dependencyFieldsParsed
                                    || (data->sourceFormat
                                            != dx_source_format::DXF
                                        && !peer.m_dependencyWireComplete)
                                    || !completeValueDependency(peer)
                                    || peer.m_classVersion != 1u
                                    || peer.m_dependencyHandle
                                        != object.m_dependencyHandle
                                    || peer.m_dependencyBodyHandle != 0u
                                    || peer.m_dependencyNamePresent
                                    || !peer.m_dependencyName.empty())
                                    return false;
                                const auto peerOwner =
                                    associativeRecords.find(
                                        static_cast<std::uint32_t>(
                                            peer.parentHandle));
                                const DRW_AssociativeObject* peerOwnerAction =
                                    peerOwner == associativeRecords.end()
                                        ? nullptr : peerOwner->second;
                                if (!validActionOwner(peerOwnerAction,
                                                      peer.handle))
                                    return false;
                                const auto peerNetwork =
                                    associativeRecords.find(
                                        peerOwnerAction->m_owningNetworkHandle);
                                if (peerOwnerAction->m_owningNetworkHandle
                                        != ownerNetworkHandle
                                    || peerNetwork == associativeRecords.end()
                                    || layoutSymbolKey(peerNetwork->second
                                            ->m_recordName)
                                        != "ACDBASSOCNETWORK"
                                    || countOwnedAction(*peerNetwork->second,
                                            peerOwnerAction->handle) != 1)
                                    return false;
                                return peerNode
                                    ? peer.m_dependencyNodeHandle
                                        == object.handle
                                    : peer.m_readDependencyHandle
                                        == object.handle;
                            };
                            const bool validPeerLinks =
                                validDependencyPeer(
                                    object.m_readDependencyHandle, true)
                                && validDependencyPeer(
                                    object.m_dependencyNodeHandle, false);
                            const bool completeDependencyPrefix =
                                data->sourceFormat == dx_source_format::DXF
                                ? object.m_dependencyFieldsParsed
                                : completePrefix(
                                    DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency,
                                    1u, 4u, 0u, 0);
                            if (!object.m_dependencyFieldsParsed
                                || (data->sourceFormat
                                        != dx_source_format::DXF
                                    && !object.m_dependencyWireComplete)
                                || object.m_classVersion != 1u
                                || object.m_dependencyOrder != 0
                                || object.m_dependencyHandle == 0u
                                || object.m_dependencyHandle == DRW::NoHandle
                                || object.m_dependencyBodyHandle != 0u
                                || object.m_dependencyNamePresent
                                || !object.m_dependencyName.empty()
                                || !completeValueDependency(object)
                                || !completeDependencyPrefix
                                || (!ownerIsVariable && !ownerIsGroup)
                                || !validActionOwner(ownerAction,
                                                     object.handle)
                                || (ownerIsVariable
                                    && ownerAction->m_maxDependencyIndex <= 0)
                                || !isVariable(targetVariable)
                                || !targetVariable->m_associativeVariableFieldsParsed
                                || (data->sourceFormat
                                        != dx_source_format::DXF
                                    && !targetVariable->m_associativeVariableWireComplete)
                                || owningNetwork == nullptr
                                || layoutSymbolKey(owningNetwork->m_recordName)
                                    != "ACDBASSOCNETWORK"
                                || !owningNetwork->m_networkFieldsParsed
                                || ownerAction->m_owningNetworkHandle
                                    != owningNetwork->handle
                                || targetVariable->m_owningNetworkHandle
                                    != owningNetwork->handle
                                || ownerAction->parentHandle
                                    != owningNetwork->handle
                                || targetVariable->parentHandle
                                    != owningNetwork->handle
                                || countOwnedAction(*owningNetwork,
                                        ownerAction->handle) != 1
                                || countOwnedAction(*owningNetwork,
                                        targetVariable->handle) != 1
                                || targetBacklinks != 1u
                                || !validPeerLinks)
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "ACDBASSOCVALUEDEPENDENCY profile mismatch: handle="
                                    + std::to_string(object.handle)
                                    + " dependencyParsed="
                                    + std::to_string(object.m_dependencyFieldsParsed)
                                    + " dependencyWire="
                                    + std::to_string(object.m_dependencyWireComplete)
                                    + " actionPrefix="
                                    + std::to_string(object.m_actionPrefixParsed)
                                    + " dependencyClass="
                                    + std::to_string(object.m_classVersion)
                                    + " order="
                                    + std::to_string(object.m_dependencyOrder)
                                    + " target="
                                    + std::to_string(object.m_dependencyHandle)
                                    + " valueParsed="
                                    + std::to_string(object.m_valueDependencyFieldsParsed)
                                    + " ownerVariable="
                                    + std::to_string(ownerIsVariable)
                                    + " ownerGroup="
                                    + std::to_string(ownerIsGroup)
                                    + " ownerValid="
                                    + std::to_string(validActionOwner(
                                        ownerAction, object.handle))
                                    + " targetVariable="
                                    + std::to_string(isVariable(targetVariable))
                                    + " targetParsed="
                                    + std::to_string(targetVariable != nullptr
                                        && targetVariable->m_associativeVariableFieldsParsed)
                                    + " network="
                                    + std::to_string(ownerNetworkHandle)
                                    + " networkParsed="
                                    + std::to_string(owningNetwork != nullptr
                                        && owningNetwork->m_networkFieldsParsed)
                                    + " ownerMember="
                                    + std::to_string(owningNetwork != nullptr
                                        && ownerAction != nullptr
                                        ? countOwnedAction(*owningNetwork,
                                            ownerAction->handle) : 0)
                                    + " targetMember="
                                    + std::to_string(owningNetwork != nullptr
                                        && targetVariable != nullptr
                                        ? countOwnedAction(*owningNetwork,
                                            targetVariable->handle) : 0)
                                    + " backlinks="
                                    + std::to_string(targetBacklinks)
                                    + " peers="
                                    + std::to_string(validPeerLinks));
                        } else {
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                "associative record has no admitted AC1024 writer profile");
                        }
                    }
                    if (frame.dictionary || frame.record || frame.material
                        || frame.underlayDefinition) {
                        if (!preflightEdgeCandidateCount(entry.appData.size(), "typed common-group inventory work limit")) return false;
                        unsigned reactorGroups = 0u, dictionaryGroups = 0u;
                        for (const auto& group : entry.appData) {
                            if (!examineEdge()) return false;
                            const auto name = dx_standard_output::appName(group);
                            const bool reactors = name == "ACAD_REACTORS", extension = name == "ACAD_XDICTIONARY";
                            if (!reactors && !extension) continue;
                            if (!preflightEdgeCandidateCount(group.size(), "typed reserved common-group field work limit")) return false;
                            // Charge the bounded field scan before comparing; the
                            // later graph-edge traversal is separate actual work.
                            m_extensionGraphStats.examinedEdges += group.size();
                            if ((reactors ? ++reactorGroups : ++dictionaryGroups) != 1u
                                || !dx_standard_output::reservedGroupExact(group, entry, reactors))
                                return reject(ExtensionGraphFailure::InvalidGraph,
                                    "typed DICTIONARY/XRECORD reserved common group disagrees with its links");
                        }
                    }
                    if (frame.dictionaryWithDefault != nullptr) {
                        const DRW_DictionaryWithDefault& dictionary =
                            *frame.dictionaryWithDefault;
                        const bool typedDwg =
                            data->sourceFormat == dx_source_format::DWG;
                        const auto raw = rawDictionariesWithDefault.find(
                            frame.handle);
                        const bool complete = typedDwg
                            ? dictionary.hasCompleteDwgEntries()
                            : dictionary.hasCompleteDxfPayload();
                        if (!complete || dictionary.m_defaultEntryHandle == 0
                            || dictionary.m_defaultEntryHandle == DRW::NoHandle
                            || (typedDwg
                                ? raw != rawDictionariesWithDefault.end()
                                : raw == rawDictionariesWithDefault.end()
                                    || raw->second->parentHandle
                                        != dictionary.parentHandle))
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                "DICTIONARYWDFLT has incomplete or wrong-origin payload");
                        if (dictionary.m_entries.size()
                            > m_extensionGraphLimits.maxEdges
                                - m_extensionGraphStats.examinedEdges)
                            return reject(ExtensionGraphFailure::EdgeLimit);
                    } else if (frame.dictionary != nullptr) {
                        // Completeness checks inspect every entry before the
                        // DFS consumes its edge. Bound that preliminary scan.
                        if (frame.dictionary->m_entries.size()
                            > m_extensionGraphLimits.maxEdges - m_extensionGraphStats.examinedEdges)
                            return reject(ExtensionGraphFailure::EdgeLimit);
                        if (!frame.dictionary->hasCompleteDwgEntries()
                            && !frame.dictionary->hasCompleteDxfEntries())
                            return reject();
                    } else if (frame.record != nullptr) {
                        if (frame.record->m_rawDataValid
                            || frame.record->hasDwgRawDataSourceRecord())
                            return reject();
                        for (const auto& value : frame.record->m_handleValues) {
                            if (!examineXRecordPayloadSlot()
                                || !examineEdge())
                                return false;
                            if (value.first == 0)
                                return reject();
                        }
                    } else if (frame.dictionaryVar != nullptr) {
                        const auto raw = rawDictionaryVars.find(frame.handle);
                        const bool typedDwgDictionaryVar =
                            data->sourceFormat == dx_source_format::DWG;
                        if (typedDwgDictionaryVar
                            ? raw != rawDictionaryVars.end()
                                || frame.dictionaryVar->parentHandle
                                    != entry.parentHandle
                            : raw == rawDictionaryVars.end()
                                || raw->second->parentHandle
                                    != entry.parentHandle)
                            return reject();
                    } else if (frame.scale != nullptr) {
                        const auto raw = rawScales.find(frame.handle);
                        const bool typedDwgScale =
                            data->sourceFormat == dx_source_format::DWG;
                        if (typedDwgScale
                            ? raw != rawScales.end()
                                || frame.scale->parentHandle != entry.parentHandle
                            : raw == rawScales.end()
                                || raw->second->parentHandle != entry.parentHandle)
                            return reject();
                    } else if (frame.mlineStyle != nullptr) {
                        const auto raw = rawMLineStyles.find(frame.handle);
                        const bool typedDwgMLineStyle =
                            data->sourceFormat == dx_source_format::DWG;
                        if (typedDwgMLineStyle
                            ? raw != rawMLineStyles.end()
                                || frame.mlineStyle->parentHandle
                                    != entry.parentHandle
                            : raw == rawMLineStyles.end()
                                || raw->second->parentHandle
                                    != entry.parentHandle)
                            return reject();
                    } else if (frame.mleaderStyle != nullptr) {
                        const auto raw = rawMLeaderStyles.find(frame.handle);
                        const bool typedDwgMLeaderStyle =
                            data->sourceFormat == dx_source_format::DWG;
                        if (typedDwgMLeaderStyle
                            ? raw != rawMLeaderStyles.end()
                                || frame.mleaderStyle->parentHandle
                                    != entry.parentHandle
                            : raw == rawMLeaderStyles.end()
                                || raw->second->parentHandle
                                    != entry.parentHandle)
                            return reject();
                    } else if (frame.visualStyle != nullptr) {
                        const auto raw = rawVisualStyles.find(frame.handle);
                        const bool typedDwgVisualStyleRoute =
                            data->sourceFormat == dx_source_format::DWG
                            && data->hasCompleteDwgVisualStyleSourceProfile();
                        if (typedDwgVisualStyleRoute
                            ? raw != rawVisualStyles.end()
                                || frame.visualStyle->parentHandle
                                    != entry.parentHandle
                            : raw == rawVisualStyles.end()
                                || raw->second->parentHandle
                                    != entry.parentHandle)
                            return reject();
                    } else if (frame.detailViewStyle != nullptr) {
                        const auto raw = rawDetailViewStyles.find(frame.handle);
                        const bool typedDwgStyle =
                            data->sourceFormat == dx_source_format::DWG;
                        if (typedDwgStyle
                            ? raw != rawDetailViewStyles.end()
                                || frame.detailViewStyle->parentHandle
                                    != entry.parentHandle
                            : raw == rawDetailViewStyles.end()
                                || raw->second->parentHandle
                                    != entry.parentHandle
                                || raw->second->m_version
                                    != data->sourceVersion)
                            return reject();
                    } else if (frame.sectionViewStyle != nullptr) {
                        const auto raw = rawSectionViewStyles.find(frame.handle);
                        const bool typedDwgStyle =
                            data->sourceFormat == dx_source_format::DWG;
                        if (typedDwgStyle
                            ? raw != rawSectionViewStyles.end()
                                || frame.sectionViewStyle->parentHandle
                                    != entry.parentHandle
                            : raw == rawSectionViewStyles.end()
                                || raw->second->parentHandle
                                    != entry.parentHandle
                                || raw->second->m_version
                                    != data->sourceVersion)
                            return reject();
                    } else if (frame.plotSettings != nullptr) {
                        const bool dxfSource =
                            data->sourceFormat == dx_source_format::DXF;
                        // DWG PLOTSETTINGS has a complete typed field reader
                        // and writer, but the graph currently proves only the
                        // no-reference shade modes for that source profile.
                        // Keep VisualStyle/RenderSettings references on the
                        // separately qualified DXF raw-carrier paths.
                        const bool typedDwgSource =
                            data->sourceFormat == dx_source_format::DWG
                            && data->sourceVersion >= DRW::AC1015
                            && data->sourceVersion <= DRW::AC1027
                            && frame.plotSettings->shadePlotMode >= 0
                            && frame.plotSettings->shadePlotMode <= 3
                            && frame.plotSettings->shadePlotHandle.ref == 0;
                        if ((!dxfSource && !typedDwgSource)
                            || frame.plotSettings->parentHandle
                                != entry.parentHandle
                            || frame.plotSettings->shadePlotMode < 0
                            || frame.plotSettings->shadePlotMode > 5
                            || (frame.plotSettings->shadePlotMode == 4
                                ? frame.plotSettings->shadePlotHandle.ref == 0
                                : frame.plotSettings->shadePlotMode == 5
                                    ? frame.plotSettings->shadePlotHandle.ref == 0
                                    : frame.plotSettings->shadePlotHandle.ref != 0))
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                "standalone PLOTSETTINGS source profile or "
                                "shade mode/reference pair is unsupported");
                    } else if (frame.rasterVariables != nullptr) {
                        const DRW_RasterVariables& variables =
                            *frame.rasterVariables;
                        const bool exactDirectNodReactor =
                            data->sourceFormat == dx_source_format::DWG
                            && (data->sourceVersion == DRW::AC1018
                                || data->sourceVersion == DRW::AC1021
                                || data->sourceVersion == DRW::AC1024
                                || data->sourceVersion == DRW::AC1027
                                || data->sourceVersion == DRW::AC1032)
                            && data->hasNamedObjectDictionary
                            && variables.parentHandle
                                == data->namedObjectDictionary.handle
                            && variables.reactorCount() == 1
                            && variables.reactorHandles.size() == 1u
                            && variables.reactorHandles.front()
                                == data->namedObjectDictionary.handle;
                        const bool exactDxfDirectNodReactor =
                            data->sourceFormat == dx_source_format::DXF
                            && data->hasNamedObjectDictionary
                            && variables.parentHandle
                                == data->namedObjectDictionary.handle
                            && (variables.reactorHandles.empty()
                                || variables.reactorHandles
                                    == std::vector<std::uint32_t>{
                                        data->namedObjectDictionary.handle});
                        const auto dxfSource = data->dxfRasterVariables.find(
                            {data->importGeneration, frame.handle});
                        const bool validDxfRasterVariables =
                            exactDxfDirectNodReactor
                            && dxfSource != data->dxfRasterVariables.end()
                            && dxfSource->second.handle == frame.handle
                            && variables.xDictHandle == 0u;
                        if (data->sourceFormat == dx_source_format::DXF) {
                            if (!validDxfRasterVariables)
                                return reject(ExtensionGraphFailure::InvalidGraph,
                                    "DXF RASTERVARIABLES is not the exact typed NOD-owned source record");
                        } else if (data->sourceFormat != dx_source_format::DWG
                            || (data->sourceVersion != DRW::AC1018
                                && data->sourceVersion != DRW::AC1021
                                && data->sourceVersion != DRW::AC1024
                                && data->sourceVersion != DRW::AC1027
                                && data->sourceVersion != DRW::AC1032)
                            || variables.parentHandle != entry.parentHandle
                            || ((!variables.reactorHandles.empty()
                                    || variables.reactorCount() != 0)
                                && !exactDirectNodReactor)
                            || ((data->sourceVersion == DRW::AC1018
                                 || data->sourceVersion == DRW::AC1024
                                 || data->sourceVersion == DRW::AC1032)
                                && (!exactDirectNodReactor
                                    || variables.extensionDictionaryFlag() != 1u
                                    || (variables.m_imageFrame != 0
                                        && ((data->sourceVersion != DRW::AC1018 && data->sourceVersion != DRW::AC1024 && data->sourceVersion != DRW::AC1032)
                                            || variables.m_imageFrame != 1))
                                    || variables.m_imageQuality != 1
                                    || variables.m_units != 3))
                            || variables.xDictHandle != 0u
                            || variables.extensionDictionaryFlag() > 1u
                            || variables.hasDataStorageBinaryData()
                            || !variables.appData.empty()
                            || !variables.extData.empty())
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                "RASTERVARIABLES is outside the bounded DWG owner profile");
                    } else if (frame.wipeoutVariables != nullptr) {
                        const DRW_WipeoutVariables& variables =
                            *frame.wipeoutVariables;
                        const bool directNod = data->hasNamedObjectDictionary
                            && variables.parentHandle == data->namedObjectDictionary.handle
                            && variables.reactorCount() == 1
                            && variables.reactorHandles.size() == 1u
                            && variables.reactorHandles.front() == variables.parentHandle
                            && variables.extensionDictionaryFlag() == 1u
                            && (variables.m_displayFrame == 0u
                                || ((data->sourceVersion == DRW::AC1018
                                     || data->sourceVersion == DRW::AC1024
                                     || data->sourceVersion == DRW::AC1027
                                     || data->sourceVersion == DRW::AC1032)
                                    && variables.m_displayFrame == 1u));
                        const bool nested = variables.reactorCount() == 0
                            && variables.reactorHandles.empty()
                            && variables.extensionDictionaryFlag() == 0u;
                        if (data->sourceFormat != dx_source_format::DWG
                            || (data->sourceVersion != DRW::AC1027
                                && !((data->sourceVersion == DRW::AC1018
                                      || data->sourceVersion == DRW::AC1021
                                      || data->sourceVersion == DRW::AC1024
                                      || data->sourceVersion == DRW::AC1032) && directNod))
                            || variables.parentHandle != entry.parentHandle
                            || variables.m_displayFrame > 1u
                            || (!directNod && !nested)
                            || variables.xDictHandle != 0u
                            || variables.hasDataStorageBinaryData()
                            || !variables.appData.empty()
                            || !variables.extData.empty())
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                "WIPEOUTVARIABLES is outside the bounded AC1018/AC1021/AC1024/AC1027/AC1032 dictionary-owned profile");
                    } else if (frame.sunStudy != nullptr) {
                        if (!data->hasBoundDxfSunStudyGraph())
                            return reject(ExtensionGraphFailure::InvalidGraph, "SUNSTUDY source graph changed");
                    } else if (frame.material != nullptr) {
                        if (data->sourceFormat == dx_source_format::DWG) {
                            if ((data->sourceVersion != DRW::AC1021
                                    && data->sourceVersion != DRW::AC1024
                                    && data->sourceVersion != DRW::AC1027)
                                || frame.material->parentHandle
                                    != entry.parentHandle
                                || !frame.material->hasDwgRawData()
                                || frame.material->dwgRawDataVersion()
                                    != data->sourceVersion
                                || !frame.material
                                       ->hasCompleteDwgSemanticFields()
                                || !dxfMaterial::validBody(*frame.material)
                                || (data->sourceVersion == DRW::AC1027
                                    && ([&]() {
                                        const auto source = data->m_opaqueDwgSourceFrames.find(
                                            {data->importGeneration, frame.handle});
                                        return source == data->m_opaqueDwgSourceFrames.end()
                                            || !exactAc1027ClassSourceMatches(*data, source->second, "MATERIAL", "AcDbMaterial", 3)
                                            || !exactAc1027ClassFrameCensus(data->m_opaqueDwgSourceFrames,
                                                data->importGeneration, source->second, 3u)
                                            || !exactAc1027MaterialSourceMatches(source->second, *frame.material);
                                    })()))
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "DWG MATERIAL is outside its source-qualified typed profile or has a wrong owner");
                        } else if (data->sourceFormat != dx_source_format::DXF
                                   || m_dxfMaterialWriteSources.empty()) {
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                "MATERIAL target lacks a frozen validated replay source");
                        }
                    } else if (frame.dbColor != nullptr) {
                        bool valid = frame.dbColor->parentHandle
                                == entry.parentHandle
                            && (frame.dbColor->reactorHandles.empty()
                                || frame.dbColor->reactorHandles
                                    == std::vector<std::uint32_t>{
                                        static_cast<std::uint32_t>(
                                            entry.parentHandle)})
                            && !frame.dbColor->bookName.empty()
                            && !frame.dbColor->name.empty();
                        if (data->sourceFormat == dx_source_format::DWG) {
                            const auto raw = data->m_opaqueDwgSourceFrames.find(
                                {data->importGeneration, frame.handle});
                            valid = valid
                                && data->sourceVersion == DRW::AC1021
                                && frame.dbColor->reactorCount() == 1u
                                && frame.dbColor->extensionDictionaryFlag() == 1u
                                && frame.dbColor->xDictHandle == 0u
                                && frame.dbColor->extData.size() == 53u
                                && raw != data->m_opaqueDwgSourceFrames.end()
                                && raw->second.m_isCustomClass
                                && !raw->second.m_isEntity
                                && raw->second.m_objectType == 551
                                && layoutSymbolKey(raw->second.m_className)
                                    == "ACDBCOLOR"
                                && layoutSymbolKey(raw->second.m_recordName)
                                    == "DBCOLOR"
                                && raw->second.m_handle == frame.handle
                                && raw->second.m_parentHandle
                                    == entry.parentHandle
                                && raw->second.m_commonHandleDataValidated
                                && drwDwgCommonLinkEvidenceValidated(
                                    raw->second.m_commonLinkEvidence);
                        } else if (data->sourceFormat
                                == dx_source_format::DXF) {
                            const auto source = data->dxfDbColorObjects.find(
                                {data->importGeneration, frame.handle});
                            const auto raw = data->dxfDbColorRawObjects.find(
                                {data->importGeneration, frame.handle});
                            valid = valid
                            && (frame.dbColor->reactorHandles.empty()
                                || frame.dbColor->reactorHandles
                                    == std::vector<std::uint32_t>{
                                        static_cast<std::uint32_t>(
                                            entry.parentHandle)})
                                && source != data->dxfDbColorObjects.end()
                                && source->second.handle == frame.handle
                                && raw != data->dxfDbColorRawObjects.end()
                                && raw->second.handle == frame.handle
                                && raw->second.parentHandle
                                    == entry.parentHandle
                                && asciiIdentifierEquals(raw->second.name,
                                                        "DBCOLOR")
                                && raw->second.m_version
                                    == data->sourceVersion;
                        } else {
                            valid = false;
                        }
                        if (!valid)
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                data->sourceFormat == dx_source_format::DWG
                                    ? "DBCOLOR is outside the independent producer source profile; only the bounded AC1021 color-book source profile is admitted or the owner is wrong"
                                    : "DXF DBCOLOR owner, reactor, or source identity is invalid");
                    } else if (frame.underlayDefinition != nullptr) {
                        const DRW_UnderlayDefinition& definition =
                            *frame.underlayDefinition;
                        if (definition.handle != frame.handle
                            || definition.parentHandle != entry.parentHandle
                            || definition.kind < DRW_UnderlayDefinition::PDF
                            || definition.kind > DRW_UnderlayDefinition::DWF
                            || definition.filename.empty())
                            return reject(
                                ExtensionGraphFailure::InvalidGraph,
                                "UNDERLAY definition has an invalid identity, kind, filename, or dictionary owner");
                    } else if (frame.renderSettings != nullptr) {
                        if (data->sourceFormat == dx_source_format::DWG) {
                            const bool validated = frame.handle == 0x237u
                                ? hasQualifiedAc1024DwgRenderGlobal(*data)
                                : (frame.handle == 0x1CCu || frame.handle == 0x256u)
                                    && hasQualifiedAc1024DwgMentalRay(*data);
                            if (!validated)
                                return reject(ExtensionGraphFailure::InvalidGraph,
                                    "RenderSettings lacks a witnessed AC1024 render source graph");
                        } else {
                            const auto raw = rawRenderSettings.find(frame.handle);
                            if (data->sourceFormat != dx_source_format::DXF)
                                return reject(ExtensionGraphFailure::InvalidGraph,
                                    "RenderSettings replay requires a DXF source");
                            if (raw == rawRenderSettings.end())
                                return reject(ExtensionGraphFailure::InvalidGraph,
                                    "RenderSettings typed record has no raw carrier");
                            if (raw->second->parentHandle != entry.parentHandle)
                                return reject(ExtensionGraphFailure::InvalidGraph,
                                    "RenderSettings raw owner differs from typed owner");
                            if (raw->second->m_version != data->sourceVersion)
                                return reject(ExtensionGraphFailure::InvalidGraph,
                                    "RenderSettings raw version differs from source version");
                        }
                    } else if (frame.associative != nullptr) {
                        // The source-bound associative profile was validated
                        // above. It has no separate raw TABLESTYLE companion.
                    } else if (frame.dimensionAssociation != nullptr) {
                        const DRW_DimensionAssociation& association =
                            *frame.dimensionAssociation;
                        const dx_data::StandardDwgFrameKey sourceKey{
                            data->importGeneration, frame.handle};
                        const auto sourceFrame =
                            data->m_opaqueDwgSourceFrames.find(sourceKey);
                        const bool sourceFrameIdentityValidated =
                            data->m_opaqueDwgSourceFrameIdentities.count(
                                sourceKey) == 1u
                            && sourceFrame
                                != data->m_opaqueDwgSourceFrames.end()
                            && sourceFrame->second.m_handle == frame.handle
                            && sourceFrame->second.m_parentHandle
                                == entry.parentHandle
                            && sourceFrame->second.m_commonHandleDataValidated
                            && drwDwgCommonLinkEvidenceValidated(
                                sourceFrame->second.m_commonLinkEvidence);
                        if (data->sourceFormat != dx_source_format::DWG
                            || !data->dwgReadOutcome.attempted
                            || data->importGeneration == 0u
                            || association.handle != frame.handle
                            || association.parentHandle != entry.parentHandle
                            || association.m_hasUnrepresentableDetail
                            || !sourceFrameIdentityValidated)
                            return reject(
                                ExtensionGraphFailure::InvalidGraph,
                                "DIMASSOC lacks a complete typed body and exact validated DWG frame/owner identity");
                    } else if (frame.tableStyle != nullptr) {
                        const auto raw = rawTableStyles.find(frame.handle);
                        const bool typedDwgTableStyle =
                            data->sourceFormat == dx_source_format::DWG;
                        if (typedDwgTableStyle
                            ? raw != rawTableStyles.end()
                                || frame.tableStyle->parentHandle
                                    != entry.parentHandle
                            : raw == rawTableStyles.end()
                                || raw->second->parentHandle
                                    != entry.parentHandle)
                            return reject();
                    } else {
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "extension graph frame has no validated record profile");
                    }
                    if (m_extensionGraphStats.stagedHandles >= m_extensionGraphLimits.maxStagedHandles)
                        return reject(ExtensionGraphFailure::StagedHandleLimit);
                    ++m_extensionGraphStats.stagedHandles;
                    visiting.insert(frame.handle);
                    if (frame.dictionary != nullptr)
                        m_extensionDictionaryHandles.push_back(frame.handle);
                    else if (frame.dictionaryWithDefault != nullptr)
                        m_extensionDictionaryWithDefaultHandles.push_back(
                            frame.handle);
                    else if (frame.record != nullptr)
                        m_extensionXRecordHandles.push_back(frame.handle);
                    else if (frame.dictionaryVar != nullptr)
                        m_extensionDictionaryVarHandles.push_back(frame.handle);
                    else if (frame.scale != nullptr)
                        m_extensionScaleHandles.push_back(frame.handle);
                    else if (frame.mlineStyle != nullptr)
                        m_extensionMLineStyleHandles.push_back(frame.handle);
                    else if (frame.mleaderStyle != nullptr)
                        m_extensionMLeaderStyleHandles.push_back(frame.handle);
                    else if (frame.visualStyle != nullptr)
                        m_extensionVisualStyleHandles.push_back(frame.handle);
                    else if (frame.detailViewStyle != nullptr)
                        m_extensionDetailViewStyleHandles.push_back(
                            frame.handle);
                    else if (frame.sectionViewStyle != nullptr)
                        m_extensionSectionViewStyleHandles.push_back(
                            frame.handle);
                    else if (frame.plotSettings != nullptr)
                        m_extensionPlotSettingsHandles.push_back(frame.handle);
                    else if (frame.rasterVariables != nullptr)
                        m_extensionRasterVariablesHandles.push_back(
                            frame.handle);
                    else if (frame.wipeoutVariables != nullptr)
                        m_extensionWipeoutVariablesHandles.push_back(
                            frame.handle);
                    else if (frame.sunStudy != nullptr)
                        m_extensionSunStudyHandles.push_back(frame.handle);
                    else if (frame.renderSettings != nullptr)
                        m_extensionRenderSettingsHandles.push_back(frame.handle);
                    else if (frame.associative != nullptr)
                        m_extensionAssociativeHandles.push_back(frame.handle);
                    else if (frame.material != nullptr
                             && data->sourceFormat == dx_source_format::DWG)
                        m_extensionMaterialHandles.push_back(frame.handle);
                    else if (frame.dbColor != nullptr)
                        m_extensionDbColorHandles.push_back(frame.handle);
                    else if (frame.dimensionAssociation != nullptr) {
                        // DWG DIMASSOC records are emitted by the dedicated
                        // OBJECTS writer after entity-reference validation.
                    }
                    else if (frame.underlayDefinition != nullptr) {
                        // UNDERLAY definitions are emitted by the dedicated
                        // rooted dictionary writer after generic graph proof.
                    }
                    else if (!frame.material)
                        m_extensionTableStyleHandles.push_back(frame.handle);
                    frame.phase = Phase::ExtensionDictionary;
                    break;
                }
                case Phase::ExtensionDictionary:
                    frame.phase = Phase::Reactors;
                    if (entry.xDictHandle != 0) {
                        if (!examineEdge()) return false;
                        const auto extension = dictionaries.find(entry.xDictHandle);
                        if (extension == dictionaries.end() || extension->second->parentHandle != entry.handle)
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                "extension dictionary is missing, wrong-kind, or not owned by its referencing object");
                        if (!queueTarget(entry.xDictHandle, true)) return false;
                    }
                    break;
                case Phase::Reactors:
                    if (frame.index < entry.reactorHandles.size()) {
                        const std::uint32_t reactor = entry.reactorHandles[frame.index++];
                        if (!examineEdge())
                            return false;
                        if (reactor == 0)
                            return reject();
                        const bool directRasterVariablesNodReactor =
                            frame.rasterVariables != nullptr
                            && data->sourceFormat == dx_source_format::DWG
                            && (data->sourceVersion == DRW::AC1018
                                || data->sourceVersion == DRW::AC1021
                                || data->sourceVersion == DRW::AC1024
                                || data->sourceVersion == DRW::AC1027
                                || data->sourceVersion == DRW::AC1032)
                            && data->hasNamedObjectDictionary
                            && entry.parentHandle
                                == data->namedObjectDictionary.handle
                            && reactor == entry.parentHandle
                            && frame.rasterVariables->reactorCount() == 1
                            && entry.reactorHandles.size() == 1u;
                        const bool directWipeoutVariablesNodReactor =
                            frame.wipeoutVariables != nullptr
                            && data->sourceFormat == dx_source_format::DWG
                            && (data->sourceVersion == DRW::AC1018
                                || data->sourceVersion == DRW::AC1024
                                || data->sourceVersion == DRW::AC1027
                                || data->sourceVersion == DRW::AC1032)
                            && data->hasNamedObjectDictionary
                            && entry.parentHandle == data->namedObjectDictionary.handle
                            && reactor == entry.parentHandle
                            && frame.wipeoutVariables->reactorCount() == 1
                            && entry.reactorHandles.size() == 1u;
                        // Non-owning back-edges may refer to gray containment
                        // nodes. Both soft/hard dictionary entries remain owning.
                        const bool renderNodReactor =
                            frame.renderSettings != nullptr
                            && (frame.handle == 0x237u || frame.handle == 0x1CCu)
                            && data->sourceFormat == dx_source_format::DWG && reactor == 0xCu;
                        if (!directRasterVariablesNodReactor
                            && !directWipeoutVariablesNodReactor
                            && !renderNodReactor
                            && linetypeHandles.count(reactor) == 0
                            && groupReferenceHandles.count(reactor) == 0
                            && imageDefinitionOwners.count(reactor) == 0
                            && generatedDictionaryOwners.count(reactor) == 0
                            && blockDelimiterHandles.count(reactor) == 0
                            && visiting.count(reactor) == 0
                            // The scale dictionary's NOD reactor resolves to
                            // the generated NOD after its exact root is proven.
                            && !(selectedLayerStateScaleDictionaryHandle != 0u
                                && reactor
                                    == selectedLayerStateScaleNodHandle)
                            && !queueTarget(reactor, false))
                            return false;
                    } else {
                        frame.index = 0;
                        frame.phase = Phase::AssociativeActions;
                    }
                    break;
                case Phase::AssociativeActions:
                    if (frame.associative == nullptr) {
                        frame.index = 0;
                        frame.phase = Phase::DefaultEntry;
                        break;
                    }
                    if (layoutSymbolKey(frame.associative->m_recordName)
                            == "ACDBASSOCNETWORK"
                        && frame.index
                            < frame.associative->m_actions.size()) {
                        const std::uint32_t actionHandle =
                            frame.associative->m_actions[frame.index++]
                                .m_handle;
                        if (m_selectedDwgAssociativeSource == data
                            && frame.associative->handle
                                == m_selectedDwgAssociativeRootHandle
                            && m_selectedDwgAssociativeChildDictionaries
                                .count(actionHandle) == 0u)
                            break;
                        if (!examineEdge())
                            return false;
                        if (visiting.count(actionHandle) == 0u
                            && visitedAssociatives.count(actionHandle) == 0u
                            && !queueTarget(actionHandle, false))
                            return false;
                        break;
                    }
                    if (layoutSymbolKey(frame.associative->m_recordName)
                            == "ACDBASSOC2DCONSTRAINTGROUP"
                        && frame.index
                            < frame.associative
                                   ->m_constraintActions.size()) {
                        const std::uint32_t actionHandle =
                            frame.associative->m_constraintActions[
                                frame.index++];
                        if (!examineEdge())
                            return false;
                        if (visiting.count(actionHandle) == 0u
                            && visitedAssociatives.count(actionHandle) == 0u
                            && !queueTarget(actionHandle, false))
                            return false;
                        break;
                    }
                    if (layoutSymbolKey(frame.associative->m_recordName)
                            == "ACDBASSOCVARIABLE"
                        && frame.index
                            < frame.associative
                                   ->m_variableOwnedDependencies.size()) {
                        const std::uint32_t dependencyHandle =
                            frame.associative->m_variableOwnedDependencies[
                                frame.index++].m_handle;
                        if (!examineEdge())
                            return false;
                        if (visiting.count(dependencyHandle) == 0u
                            && visitedAssociatives.count(dependencyHandle) == 0u
                            && !queueTarget(dependencyHandle, false))
                            return false;
                        break;
                    }
                    if (layoutSymbolKey(frame.associative->m_recordName)
                            == "ACDBASSOCDEPENDENCY"
                        && frame.index == 0u) {
                        const std::uint32_t bodyHandle =
                            frame.associative->m_dependencyBodyHandle;
                        ++frame.index;
                        if (bodyHandle == 0u
                            || bodyHandle == DRW::NoHandle
                            || !examineEdge())
                            return reject(
                                ExtensionGraphFailure::InvalidGraph,
                                "ACDBASSOCDEPENDENCY dimension body is not reachable in the selected graph");
                        const auto dynamicBody =
                            dynamicBlockObjectsByHandle.find(bodyHandle);
                        if (dynamicBody
                            != dynamicBlockObjectsByHandle.end()) {
                            if (dynamicBody->second->m_kind
                                    != DRW_DynamicBlockObject::Kind::ParameterDependencyBody
                                || dynamicBody->second->parentHandle
                                    != frame.associative->handle
                                || !dynamicBody->second->m_bodyFullyDecoded)
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "ACDBASSOCDEPENDENCY dynamic body has the wrong type, owner, or decode state");
                            // Dynamic-block dependency bodies are captured and
                            // emitted by the dynamic-block graph-set route.
                            // They are not associative records and must not be
                            // queued through this associative-only DFS.
                            break;
                        }
                        if (visiting.count(bodyHandle) == 0u
                            && visitedAssociatives.count(bodyHandle) == 0u
                            && !queueTarget(bodyHandle, false))
                            return reject(
                                ExtensionGraphFailure::InvalidGraph,
                                "ACDBASSOCDEPENDENCY dimension body is not reachable in the selected graph");
                        break;
                    }
                    if (layoutSymbolKey(frame.associative->m_recordName)
                            == "ACDBASSOCVALUEDEPENDENCY"
                        && frame.index < 3u) {
                        const DRW_AssociativeObject& dependency =
                            *frame.associative;
                        const std::uint32_t targetHandle =
                            frame.index == 0u
                                ? dependency.m_dependencyHandle
                                : frame.index == 1u
                                    ? dependency.m_readDependencyHandle
                                    : dependency.m_dependencyNodeHandle;
                        ++frame.index;
                        if (targetHandle == 0u)
                            break;
                        if (!examineEdge())
                            return false;
                        if (visiting.count(targetHandle) == 0u
                            && visitedAssociatives.count(targetHandle) == 0u
                            && !queueTarget(targetHandle, false))
                            return false;
                        break;
                    }
                    frame.index = 0;
                    frame.phase = Phase::DefaultEntry;
                    break;
                case Phase::DefaultEntry:
                    if (frame.dictionaryWithDefault != nullptr) {
                        const std::uint32_t defaultHandle =
                            frame.dictionaryWithDefault->m_defaultEntryHandle;
                        const std::vector<std::uint32_t>* reactorTargets = nullptr;
                        RawAcDbPlaceholderReferences rawReferences;
                        if (data->sourceFormat == dx_source_format::DWG) {
                            const auto placeholder =
                                placeholders.find(defaultHandle);
                            if (placeholder == placeholders.end())
                                return reject(ExtensionGraphFailure::InvalidGraph,
                                    "default PLACEHOLDER disappeared during graph traversal");
                            reactorTargets =
                                &placeholder->second->reactorHandles;
                        } else {
                            const auto placeholder =
                                rawPlaceholders.find(defaultHandle);
                            if (placeholder == rawPlaceholders.end()
                                || !parseRawAcDbPlaceholderReferences(
                                    *placeholder->second, rawReferences)
                                || rawReferences.owner != frame.handle)
                                return reject(ExtensionGraphFailure::InvalidGraph,
                                    "raw default PLACEHOLDER references changed during graph traversal");
                            reactorTargets = &rawReferences.reactors;
                        }
                        for (const std::uint32_t reactor : *reactorTargets) {
                            if (!examineEdge())
                                return false;
                            // PLACEHOLDER's documented pointer is to its
                            // owner dictionary, the WDFLT frame already gray
                            // in this rooted traversal. Do not admit unrelated
                            // reactor targets through this narrow route.
                            if (reactor != frame.handle)
                                return reject(ExtensionGraphFailure::InvalidGraph,
                                    "default PLACEHOLDER reactor is outside the admitted owner-dictionary closure");
                        }
                        if (m_extensionGraphStats.stagedHandles
                                >= m_extensionGraphLimits.maxStagedHandles
                            || m_extensionGraphStats.visitedNodes
                                >= m_extensionGraphLimits.maxNodes)
                            return reject(ExtensionGraphFailure::StagedHandleLimit);
                        ++m_extensionGraphStats.stagedHandles;
                        ++m_extensionGraphStats.visitedNodes;
                        m_extensionPlaceholderHandles.push_back(defaultHandle);
                    }
                    frame.phase = Phase::Entries;
                    break;
                case Phase::Entries:
                    if (frame.dictionary != nullptr
                        || frame.dictionaryWithDefault != nullptr) {
                        const std::vector<DRW_Dictionary::Entry>* entries =
                            frame.dictionaryWithDefault != nullptr
                                ? &frame.dictionaryWithDefault->m_entries
                                : &frame.dictionary->m_entries;
                        if (frame.dictionary != nullptr
                            && m_selectedDwgAssociativeSource != data) {
                            const auto sortProjection =
                                m_sortDictionaryOutputs.find(
                                    frame.dictionary->handle);
                            if (sortProjection
                                != m_sortDictionaryOutputs.end()) {
                                std::size_t noOpNamedSortTables = 0u;
                                bool sourceProjectionIsNoOp = true;
                                for (const DRW_Dictionary::Entry& entry :
                                     frame.dictionary->m_entries) {
                                    if (layoutSymbolKey(entry.m_name)
                                        != "ACAD_SORTENTS")
                                        continue;
                                    const DRW_SortEntsTable* table = nullptr;
                                    for (const DRW_SortEntsTable& candidate :
                                         data->sortEntsTables) {
                                        if (candidate.handle
                                            != entry.m_handle)
                                            continue;
                                        if (table != nullptr) {
                                            sourceProjectionIsNoOp = false;
                                            break;
                                        }
                                        table = &candidate;
                                    }
                                    if (!sourceProjectionIsNoOp
                                        || table == nullptr
                                        || table->parentHandle
                                            != frame.dictionary->handle
                                        || !table->m_entityHandles.empty()
                                        || !table->m_sortHandles.empty()
                                        || (!table->reactorHandles.empty()
                                            && table->reactorHandles
                                                != std::vector<std::uint32_t>{
                                                    frame.dictionary->handle})) {
                                        sourceProjectionIsNoOp = false;
                                        break;
                                    }
                                    const auto owner = std::find_if(
                                        data->blockRecords.begin(),
                                        data->blockRecords.end(),
                                        [&table](
                                            const DRW_Block_Record& record) {
                                            return record.handle
                                                == table->m_blockOwnerHandle;
                                        });
                                    if (owner == data->blockRecords.end()
                                        || owner->xDictHandle
                                            != frame.dictionary->handle) {
                                        sourceProjectionIsNoOp = false;
                                        break;
                                    }
                                    const std::string ownerName =
                                        layoutSymbolKey(owner->name);
                                    if (ownerName == "*MODEL_SPACE"
                                        || ownerName == "*PAPER_SPACE") {
                                        sourceProjectionIsNoOp = false;
                                        break;
                                    }
                                    ++noOpNamedSortTables;
                                }
                                if (sourceProjectionIsNoOp
                                    && noOpNamedSortTables == 1u)
                                    entries =
                                        &sortProjection->second.m_entries;
                            }
                        }
                        if (frame.dictionary != nullptr
                            && m_selectedDwgAssociativeSource == data) {
                            const auto projection =
                                m_selectedDwgAssociativeDictionaryOutputs.find(
                                    frame.dictionary->handle);
                            if (projection
                                != m_selectedDwgAssociativeDictionaryOutputs.end())
                                entries = &projection->second.m_entries;
                        }
                        if (frame.index >= entries->size()) {
                            frame.phase = Phase::Leave;
                            break;
                        }
                        if (!examineEdge())
                            return false;
                        const DRW_Dictionary::Entry& dictionaryEntry =
                            (*entries)[frame.index];
                        if (frame.dictionaryWithDefault != nullptr
                            && dictionaryEntry.m_handle
                                == frame.dictionaryWithDefault->m_defaultEntryHandle) {
                            ++frame.index;
                            break;
                        }
                        const std::uint32_t child = dictionaryEntry.m_handle;
                        std::string dictionaryKey = dictionaryEntry.m_name;
                        for (char& character : dictionaryKey) {
                            if (character >= 'a' && character <= 'z')
                                character = static_cast<char>(
                                    character - 'a' + 'A');
                        }
                        ++frame.index;
                        if (dictionaryKey == "ACAD_SORTENTS") {
                            const auto sortEnts =
                                sortEntsOutput.find(child);
                            if (frame.dictionary == nullptr
                                || frame.dictionaryWithDefault != nullptr
                                || sortEnts == sortEntsOutput.end()
                                || sortEnts->second->parentHandle
                                    != frame.handle)
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "ACAD_SORTENTS entry is not the validated SORTENTSTABLE owned by this dictionary: dictionary="
                                        + std::to_string(frame.handle)
                                        + " target="
                                        + std::to_string(child)
                                        + " projected="
                                        + std::to_string(
                                            m_sortDictionaryOutputs.count(
                                                frame.handle))
                                        + " typed="
                                        + std::to_string(
                                            std::count_if(
                                                data->sortEntsTables.begin(),
                                                data->sortEntsTables.end(),
                                                [child](
                                                    const DRW_SortEntsTable& table) {
                                                    return table.handle == child;
                                                })));
                            // SORTENTSTABLE has its own source-membership and
                            // output projection planner. Its validated entry
                            // is a typed edge, not a generic OBJECT target.
                            break;
                        }
                        static constexpr char cellStyleMapKey[] =
                            "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP";
                        const bool isCellStyleMapKey =
                            dictionaryKey == cellStyleMapKey;
                        const auto cellStyleMap = cellStyleMaps.find(child);
                        if (isCellStyleMapKey
                            || cellStyleMap != cellStyleMaps.end()) {
                            if (!isCellStyleMapKey
                                || cellStyleMap == cellStyleMaps.end()
                                || frame.dictionary == nullptr
                                || frame.dictionaryWithDefault != nullptr)
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "CELLSTYLEMAP must be the canonical TABLESTYLE extension-dictionary entry");
                            const DRW_CellStyleMap& map =
                                *cellStyleMap->second;
                            const bool reactorsCloseToOwner =
                                map.reactorHandles.empty()
                                || (map.reactorHandles.size() == 1u
                                    && map.reactorHandles.front()
                                        == frame.handle);
                            const auto owners =
                                tableStyleExtensionOwners.find(frame.handle);
                            if (map.parentHandle != frame.handle
                                || (map.xDictHandle != 0
                                    && map.xDictHandle != DRW::NoHandle)
                                || !reactorsCloseToOwner
                                || owners == tableStyleExtensionOwners.end()
                                || owners->second.size() != 1u
                                || frame.dictionary->parentHandle
                                    != owners->second.front()->handle
                                || ++cellStyleMapsPerTableStyle[
                                    owners->second.front()->handle] != 1u
                                || !visitedCellStyleMaps.insert(child).second)
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "CELLSTYLEMAP owner, identity, or canonical edge is ambiguous");
                            for (const DRW_TableStyleCellStyle& style :
                                 map.m_cellStyles) {
                                if (!style.m_hasData)
                                    continue;
                                const std::uint32_t textStyleHandle =
                                    style.m_contentFormat.m_textStyleHandle;
                                if (textStyleHandle != 0
                                    && textStyleHandle != DRW::NoHandle) {
                                    const std::size_t textStyleMatches =
                                        static_cast<std::size_t>(std::count_if(
                                            data->textStyles.begin(),
                                            data->textStyles.end(),
                                            [textStyleHandle](
                                                const DRW_Textstyle& textStyle) {
                                                return textStyle.handle
                                                    == textStyleHandle;
                                            }));
                                    if (textStyleMatches != 1u)
                                        return reject(
                                            ExtensionGraphFailure::InvalidGraph,
                                            "CELLSTYLEMAP text-style target is missing or ambiguous");
                                }
                                for (const DRW_TableStyleBorder& border :
                                     style.m_borders) {
                                    if (border.m_lineTypeHandle != 0
                                        && border.m_lineTypeHandle
                                            != DRW::NoHandle
                                        && linetypeHandles.count(
                                            border.m_lineTypeHandle) != 1u)
                                        return reject(
                                            ExtensionGraphFailure::InvalidGraph,
                                            "CELLSTYLEMAP border linetype target is missing or ambiguous");
                                }
                            }
                            if (m_extensionGraphStats.visitedNodes
                                    >= m_extensionGraphLimits.maxNodes
                                || m_extensionGraphStats.stagedHandles
                                    >= m_extensionGraphLimits.maxStagedHandles)
                                return reject(
                                    ExtensionGraphFailure::StagedHandleLimit);
                            ++m_extensionGraphStats.visitedNodes;
                            ++m_extensionGraphStats.stagedHandles;
                            m_extensionCellStyleMapHandles.push_back(child);
                            break;
                        }
                        if ((dictionaryKey == "ACAD_ENHANCEDBLOCK"
                             || dictionaryKey
                                 == "ACDBDYNAMICBLOCKROUNDTRIPPURGEPREVENTER")
                            && frame.dictionary != nullptr
                            && hasAc1024DynamicBlockOwnerDictionary(
                                *data, frame.handle)) {
                            // Owner/target relationships are validated here;
                            // complete dynamic-block output eligibility is a
                            // separate preflight gate.
                            break;
                        }
                        if (dictionaryKey == "360"
                            && frame.dictionary != nullptr
                            && frame.dictionaryWithDefault == nullptr
                            && data->sourceFormat
                                == dx_source_format::DWG
                            && data->sourceVersion == DRW::AC1024
                            && frame.dictionary->hardOwner == 0
                            && frame.dictionary->hasCompleteDwgEntries()
                            && frame.dictionary->parentHandle
                                == data->namedObjectDictionary.handle
                            && data->hasNamedObjectDictionary
                            && data->namedObjectDictionary.handle != 0u
                            && data->namedObjectDictionary.hardOwner == 0
                            && std::count_if(
                                data->namedObjectDictionary.m_entries.begin(),
                                data->namedObjectDictionary.m_entries.end(),
                                [&frame](const DRW_Dictionary::Entry& entry) {
                                    return entry.m_name == "ACAD_SUN"
                                        && entry.m_handle == frame.handle;
                                }) == 1u
                            && std::count_if(
                                frame.dictionary->m_entries.begin(),
                                frame.dictionary->m_entries.end(),
                                [&child](const DRW_Dictionary::Entry& entry) {
                                    return entry.m_name == "360"
                                        && entry.m_handle == child;
                                }) == 1u
                            && std::count_if(
                                data->suns.begin(), data->suns.end(),
                                [&frame, child](const DRW_Sun& sun) {
                                    return sun.handle == child
                                        && sun.parentHandle == frame.handle;
                                }) == 1u) {
                            // The dedicated SUN graph validator performs the
                            // full NOD alias, item-role, target-uniqueness,
                            // and reciprocal-parent checks before output.
                            break;
                        }
                        std::size_t targetMatches = 0;
                        const std::uint32_t targetOwner =
                            findDictionaryEntryTargetOwner(child,
                                                           targetMatches);
                        if (targetMatches != 1u)
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                "dictionary entry target is missing or ambiguous: owner="
                                    + std::to_string(frame.handle) + " target=" + std::to_string(child));
                        if (targetOwner != frame.handle)
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                "dictionary entry target does not name its containing dictionary as owner");
                        const auto blockRepresentation =
                            blockRepresentationData.find(child);
                        if (blockRepresentation
                            != blockRepresentationData.end()) {
                            const DRW_BlockRepresentationData& object =
                                *blockRepresentation->second;
                            const dx_data::StandardDwgFrameKey sourceKey{
                                data->importGeneration, child};
                            const auto rawSource =
                                data->m_opaqueDwgSourceFrames.find(sourceKey);
                            std::size_t blockRecordMatches = 0u;
                            const DRW_Block_Record* blockRecord = nullptr;
                            for (const DRW_Block_Record& candidate :
                                 data->blockRecords) {
                                if (candidate.handle == object.m_blockHandle) {
                                    blockRecord = &candidate;
                                    ++blockRecordMatches;
                                }
                            }
                            std::size_t blockDefinitionMatches = 0u;
                            if (blockRecordMatches == 1u
                                && blockRecord != nullptr) {
                                for (const dx_ifaceBlock* candidate :
                                     data->blocks) {
                                    if (candidate != nullptr
                                        && candidate->parentHandle
                                            == blockRecord->handle
                                        && candidate->name
                                            == blockRecord->name)
                                        ++blockDefinitionMatches;
                                }
                            }
                            std::size_t sourceClassMatches = 0u;
                            bool sourceClassPublished = false;
                            if (rawSource
                                != data->m_opaqueDwgSourceFrames.end()) {
                                for (const DRW_DwgClassCoverageEntry& entry :
                                     data->dwgClassCoverage.m_entries) {
                                    if (entry.m_recordName
                                            != "ACDB_BLOCKREPRESENTATION_DATA"
                                        || entry.m_className
                                            != "AcDbBlockRepresentationData")
                                        continue;
                                    ++sourceClassMatches;
                                    sourceClassPublished =
                                        entry.m_state
                                            == DRW_DwgClassCoverageState::Published
                                        && entry.m_classNumber
                                            == rawSource->second.m_objectType
                                        && entry.m_classNumber >= 500u
                                        && entry.m_entityFlagRaw == 0x1F3u;
                                }
                            }
                            const bool dxfBlockRepresentationSource =
                                data->sourceFormat == dx_source_format::DXF
                                && data->sourceVersion == DRW::AC1024
                                && hasCompleteDxfDynamicBlockCarrierPairs(
                                    *data)
                                && hasConsistentDxfCommonAppData(object);
                            const bool dwgBlockRepresentationSource =
                                data->sourceFormat == dx_source_format::DWG
                                && rawSource
                                    != data->m_opaqueDwgSourceFrames.end()
                                && data->dwgClassCoverage.m_complete
                                && data->dwgClassCoverage.m_status
                                    == DRW_DwgClassCoverageStatus::FinalizedComplete
                                && sourceClassMatches == 1u
                                && sourceClassPublished
                                && rawSource->second.m_version
                                    == DRW::AC1024
                                && rawSource->second.m_isCustomClass
                                && rawSource->second.m_recordName
                                    == "ACDB_BLOCKREPRESENTATION_DATA"
                                && rawSource->second.m_className
                                    == "AcDbBlockRepresentationData";
                            if ((!dxfBlockRepresentationSource
                                    && !dwgBlockRepresentationSource)
                                || data->sourceVersion != DRW::AC1024
                                || dictionaryKey != "ACDBREPDATA"
                                || !object.bodyFullyDecoded()
                                || object.parentHandle != frame.handle
                                || object.xDictHandle != 0u
                                || (data->sourceFormat
                                        != dx_source_format::DXF
                                    && !object.appData.empty())
                                || (data->sourceFormat
                                        == dx_source_format::DXF
                                    && !hasConsistentDxfCommonAppData(object))
                                || !object.extData.empty()
                                || object.hasDataStorageBinaryData()
                                || object.reactorHandles
                                    != std::vector<std::uint32_t>{frame.handle}
                                || object.m_blockHandle == 0u
                                || object.m_blockHandle == DRW::NoHandle
                                || blockRecordMatches != 1u
                                || blockRecord == nullptr
                                || blockDefinitionMatches != 1u
                                || (!dxfBlockRepresentationSource
                                    && !dwgBlockRepresentationSource))
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "BLOCKREPRESENTATIONDATA is outside the complete AC1024 AcDbRepData source profile (body="
                                        + std::to_string(
                                            object.bodyFullyDecoded())
                                        + ", owner="
                                        + std::to_string(
                                            object.parentHandle)
                                        + ", dictionary="
                                        + std::to_string(frame.handle)
                                        + ", block="
                                        + std::to_string(
                                            object.m_blockHandle)
                                        + ", block-record-matches="
                                        + std::to_string(
                                            blockRecordMatches)
                                        + ", block-definition-matches="
                                        + std::to_string(
                                            blockDefinitionMatches)
                                        + ", xdict="
                                        + std::to_string(
                                            object.xDictHandle)
                                        + ", appdata-groups="
                                        + std::to_string(
                                            object.appData.size())
                                        + ", extdata="
                                        + std::to_string(
                                            object.extData.size())
                                        + ", data-storage="
                                        + std::to_string(
                                            object.hasDataStorageBinaryData())
                                        + ", reactors="
                                        + std::to_string(
                                            object.reactorHandles.size())
                                        + ", dictionary-key="
                                        + dictionaryKey
                                        + ", source-format="
                                        + std::to_string(
                                            static_cast<int>(
                                                data->sourceFormat))
                                        + ", source-version="
                                        + std::to_string(
                                            static_cast<int>(
                                                data->sourceVersion))
                                        + ", raw-version="
                                        + std::to_string(
                                            rawSource
                                                != data->m_opaqueDwgSourceFrames.end()
                                                    ? static_cast<int>(rawSource->second.m_version)
                                                    : -1)
                                        + ", raw-custom="
                                        + std::to_string(
                                            rawSource
                                                != data->m_opaqueDwgSourceFrames.end()
                                                    && rawSource->second.m_isCustomClass)
                                        + ", raw-name="
                                        + (rawSource
                                                != data->m_opaqueDwgSourceFrames.end()
                                                ? rawSource->second.m_recordName
                                                : std::string())
                                        + ", raw-class="
                                        + (rawSource
                                                != data->m_opaqueDwgSourceFrames.end()
                                                ? rawSource->second.m_className
                                                : std::string())
                                        + ", raw-frame="
                                        + std::to_string(
                                            rawSource
                                                != data->m_opaqueDwgSourceFrames.end())
                                        + ", raw-type="
                                        + std::to_string(
                                            rawSource
                                                != data->m_opaqueDwgSourceFrames.end()
                                                    ? rawSource->second.m_objectType
                                                    : -1)
                                        + ")");
                            if (!selectedBlockRepresentationData.insert(child)
                                    .second)
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "BLOCKREPRESENTATIONDATA target is aliased by multiple dictionary entries");
                            if (!examineEdge()
                                || m_extensionGraphStats.visitedNodes
                                    >= m_extensionGraphLimits.maxNodes
                                || m_extensionGraphStats.stagedHandles
                                    >= m_extensionGraphLimits.maxStagedHandles)
                                return reject(
                                    ExtensionGraphFailure::StagedHandleLimit);
                            ++m_extensionGraphStats.visitedNodes;
                            ++m_extensionGraphStats.stagedHandles;
                            m_extensionBlockRepresentationDataHandles.push_back(
                                child);
                            m_extensionBlockRepresentationDataSources.push_back(
                                object);
                            break;
                        }
                        if (visiting.count(child) != 0u) {
                            const auto associative =
                                associativeRecords.find(child);
                            const auto childDictionary =
                                dictionaries.find(child);
                            const bool reciprocalNetworkOwner =
                                dictionaryKey == "ACAD_ASSOCNETWORK"
                                && associative != associativeRecords.end()
                                && layoutSymbolKey(
                                    associative->second->m_recordName)
                                    == "ACDBASSOCNETWORK"
                                && associative->second->parentHandle
                                    == frame.handle;
                            const bool reciprocalSortDictionaryOwner =
                                dictionaryKey == "ACAD_ASSOCNETWORK"
                                && childDictionary != dictionaries.end()
                                && childDictionary->second->parentHandle
                                    == frame.handle
                                && std::find(m_sortDictionaryHandles.begin(),
                                             m_sortDictionaryHandles.end(),
                                             child)
                                    != m_sortDictionaryHandles.end()
                                && std::find(m_sortDictionaryHandles.begin(),
                                             m_sortDictionaryHandles.end(),
                                             frame.handle)
                                    != m_sortDictionaryHandles.end();
                            bool reciprocalBlockNetworkDictionaryOwner = false;
                            if (dictionaryKey == "ACAD_ASSOCNETWORK"
                                && childDictionary != dictionaries.end()
                                && childDictionary->second->parentHandle
                                    == frame.handle
                                && childDictionary->second->reactorHandles
                                    == std::vector<std::uint32_t>{frame.handle}
                                && !childDictionary->second->countCap
                                && childDictionary->second->m_entries.size()
                                    == 1u
                                && (data->sourceFormat == dx_source_format::DWG
                                    ? childDictionary->second
                                        ->hasCompleteDwgEntries()
                                    : childDictionary->second
                                        ->hasCompleteDxfEntries())) {
                                const bool blockRecordXdict =
                                    frame.dictionary != nullptr
                                    && std::any_of(
                                        data->blockRecords.begin(),
                                        data->blockRecords.end(),
                                        [&frame](
                                            const DRW_Block_Record& record) {
                                            return record.handle
                                                    == frame.dictionary
                                                        ->parentHandle
                                                && record.xDictHandle
                                                    == frame.handle;
                                        });
                                const DRW_Dictionary::Entry& networkEntry =
                                    childDictionary->second->m_entries.front();
                                const auto nestedNetwork =
                                    associativeRecords.find(
                                        networkEntry.m_handle);
                                if (blockRecordXdict
                                    && layoutSymbolKey(networkEntry.m_name)
                                        == "ACAD_ASSOCNETWORK"
                                    && nestedNetwork
                                        != associativeRecords.end()
                                    && layoutSymbolKey(
                                           nestedNetwork->second->m_recordName)
                                        == "ACDBASSOCNETWORK"
                                    && nestedNetwork->second->parentHandle
                                        == childDictionary->first
                                    && nestedNetwork->second->reactorHandles
                                        == std::vector<std::uint32_t>{
                                            childDictionary->first}
                                    && nestedNetwork->second
                                        ->m_owningNetworkHandle != 0u) {
                                    const auto ownerNetwork =
                                        associativeRecords.find(
                                            nestedNetwork->second
                                                ->m_owningNetworkHandle);
                                    reciprocalBlockNetworkDictionaryOwner =
                                        ownerNetwork
                                            != associativeRecords.end()
                                        && layoutSymbolKey(
                                               ownerNetwork->second
                                                   ->m_recordName)
                                            == "ACDBASSOCNETWORK"
                                        && std::count_if(
                                            ownerNetwork->second->m_actions.begin(),
                                            ownerNetwork->second->m_actions.end(),
                                            [&nestedNetwork](
                                                const DRW_AssociativeHandleRef& ref) {
                                                return ref.m_handle
                                                        == nestedNetwork->first
                                                    && !ref.m_isOwned;
                                            }) == 1;
                                }
                            }
                            const bool selectedReciprocalParentDictionary =
                                dictionaryKey == "ACAD_ASSOCNETWORK"
                                && m_selectedDwgAssociativeSource == data
                                && std::any_of(
                                    m_selectedDwgAssociativeChildDictionaries.begin(),
                                    m_selectedDwgAssociativeChildDictionaries.end(),
                                    [&dictionaries, &frame, child](
                                            const auto& selected) {
                                        if (selected.second != child)
                                            return false;
                                        const auto parent = dictionaries.find(child);
                                        return parent != dictionaries.end()
                                            && parent->second->parentHandle
                                                == frame.handle;
                                    });
                            if (!reciprocalNetworkOwner
                                && !reciprocalSortDictionaryOwner
                                && !reciprocalBlockNetworkDictionaryOwner
                                && !selectedReciprocalParentDictionary)
                                return reject(
                                    ExtensionGraphFailure::InvalidGraph,
                                    "dictionary ownership cycle is outside the reciprocal associative or SORTENTSTABLE owner profile: key="
                                        + dictionaryKey + " parent="
                                        + std::to_string(frame.handle)
                                        + " child=" + std::to_string(child));
                            // A nested network's reactor points back to its
                            // containing dictionary. When its action path
                            // reached the network first, the dictionary entry
                            // is the reciprocal owner edge, not a second DFS
                            // descent into the active network.
                            break;
                        }
                        if ((data->sourceFormat == dx_source_format::DXF
                                || (data->sourceFormat == dx_source_format::DWG
                                    && data->sourceVersion == DRW::AC1024))
                            && dictionaryVars.count(child) != 0u) {
                            auto& count = dictionaryVarMemberships[child];
                            if (count < 2u)
                                ++count;
                        }
                        if (!queueTarget(child, false))
                            return false;
                    } else {
                        frame.phase = Phase::Leave;
                    }
                    break;
                case Phase::Leave:
                    visiting.erase(frame.handle);
                    if (frame.dictionaryWithDefault != nullptr)
                        visitedDictionariesWithDefault.insert(frame.handle);
                    else if (frame.dictionary != nullptr)
                        visitedDictionaries.insert(frame.handle);
                    else if (frame.record != nullptr)
                        visitedXRecords.insert(frame.handle);
                    else if (frame.dictionaryVar != nullptr)
                        visitedDictionaryVars.insert(frame.handle);
                    else if (frame.scale != nullptr)
                        visitedScales.insert(frame.handle);
                    else if (frame.mlineStyle != nullptr)
                        visitedMLineStyles.insert(frame.handle);
                    else if (frame.mleaderStyle != nullptr)
                        visitedMLeaderStyles.insert(frame.handle);
                    else if (frame.visualStyle != nullptr)
                        visitedVisualStyles.insert(frame.handle);
                    else if (frame.detailViewStyle != nullptr)
                        visitedDetailViewStyles.insert(frame.handle);
                    else if (frame.sectionViewStyle != nullptr)
                        visitedSectionViewStyles.insert(frame.handle);
                    else if (frame.plotSettings != nullptr)
                        visitedPlotSettings.insert(frame.handle);
                    else if (frame.rasterVariables != nullptr)
                        visitedRasterVariables.insert(frame.handle);
                    else if (frame.wipeoutVariables != nullptr)
                        visitedWipeoutVariables.insert(frame.handle);
                    else if (frame.sunStudy != nullptr)
                        visitedSunStudies.insert(frame.handle);
                    else if (frame.renderSettings != nullptr)
                        visitedRenderSettings.insert(frame.handle);
                    else if (frame.associative != nullptr)
                        visitedAssociatives.insert(frame.handle);
                    else if (frame.dimensionAssociation != nullptr)
                        visitedDimensionAssociations.insert(frame.handle);
                    else if (frame.material != nullptr)
                        visitedMaterials.insert(frame.handle);
                    else if (frame.dbColor != nullptr)
                        visitedDbColors.insert(frame.handle);
                    else if (frame.underlayDefinition != nullptr)
                        visitedUnderlayDefinitions.insert(frame.handle);
                    else
                        visitedTableStyles.insert(frame.handle);
                    frames.pop_back();
                    break;
                }
            }
            return true;
        };

        for (const DRW_Background& background : data->backgrounds) {
            if (background.xDictHandle != 0
                && (!examineEdge()
                    || !visit(background.xDictHandle, true)))
                return false;
        }

        for (const DRW_LType& lineType : data->lineTypes) {
            if (lineType.xDictHandle != 0
                && (!examineEdge() || !visit(lineType.xDictHandle, true)))
                return false;
            for (const std::uint32_t reactor : lineType.reactorHandles) {
                if (!examineEdge())
                    return false;
                if (reactor == 0)
                    return reject();
                if (linetypeHandles.count(reactor) != 0
                    || visiting.count(reactor) != 0)
                    continue;
                if (!visit(reactor, false))
                    return false;
            }
        }

        // GROUP records are emitted separately from this DFS. Their common
        // metadata is nevertheless a root into the same bounded closure, not
        // an ignorable reference merely because ACAD_GROUP itself is generated.
        inventoryFamily = "GROUP extension/reactor roots";
        for (const DRW_Group& group : data->groups) {
            if (group.xDictHandle != 0u) {
                if (!examineEdge()) return false;
                const auto extension = dictionaries.find(group.xDictHandle);
                if (extension == dictionaries.end()
                    || extension->second->parentHandle != group.handle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "GROUP extension dictionary is missing, wrong-kind, or nonreciprocal");
                if (!visit(group.xDictHandle, true)) return false;
            }
            for (const auto reactor : group.reactorHandles) {
                if (!examineEdge()) return false;
                if (reactor == 0u || reactor == DRW::NoHandle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "GROUP has a null reactor target");
                // In the bounded DWG GROUP profile, the same rooted
                // ACAD_GROUP dictionary is both the GROUP parent and its
                // persistent reactor. The dictionary/root/key closure above
                // already proves this target and its output route; do not
                // traverse the protected NOD child as an ordinary extension
                // object (queueTarget intentionally rejects root dictionaries).
                if (data->sourceFormat == dx_source_format::DWG
                    && rootedGroupDictionary != nullptr
                    && group.parentHandle == rootedGroupDictionary->handle
                    && reactor == rootedGroupDictionary->handle
                    && groupReferenceHandles.count(group.handle) != 0u)
                    continue;
                if (groupReferenceHandles.count(reactor) != 0u
                    || linetypeHandles.count(reactor) != 0u
                    || blockDelimiterHandles.count(reactor) != 0u)
                    continue;
                if (!visit(reactor, false)) return false;
            }
        }

        inventoryFamily = "generated NOD/GROUP extension/reactor roots";
        for (const auto& owner : generatedDictionaryOwners) {
            const auto& root = *owner.second;
            if (root.xDictHandle) {
                if (!examineEdge()) return false;
                const auto extension = dictionaries.find(root.xDictHandle);
                if (extension == dictionaries.end() || extension->second->parentHandle != root.handle)
                    return reject(ExtensionGraphFailure::InvalidGraph, "generated dictionary extension is missing, wrong-kind, or nonreciprocal");
                if (!visit(root.xDictHandle, true)) return false;
            }
            for (const auto reactor : root.reactorHandles) {
                if (!examineEdge()) return false;
                if (!reactor || reactor == DRW::NoHandle) return reject();
                if (generatedDictionaryOwners.count(reactor) || imageDefinitionOwners.count(reactor)
                    || groupReferenceHandles.count(reactor) || linetypeHandles.count(reactor)
                    || blockDelimiterHandles.count(reactor)) continue;
                if (!visit(reactor, false)) return false;
            }
        }

        inventoryFamily = "IMAGEDEF extension/reactor roots";
        for (const auto& entry : imageDefinitionOwners) {
            const auto& definition = *entry.second;
            if (definition.xDictHandle != 0u) {
                if (!examineEdge()) return false;
                const auto extension = dictionaries.find(definition.xDictHandle);
                if (extension == dictionaries.end()
                    || extension->second->parentHandle != definition.handle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "IMAGEDEF extension dictionary is missing, wrong-kind, or nonreciprocal");
                if (!visit(definition.xDictHandle, true)) return false;
            }
            for (const auto reactor : definition.reactorHandles) {
                if (!examineEdge()) return false;
                const auto replacement = sourceImageReactors.find({data->importGeneration, reactor});
                if (replacement != sourceImageReactors.end()
                    && replacement->second.second == definition.handle) continue;
                if (reactor == 0u) return reject();
                if (imageDefinitionOwners.count(reactor) != 0u
                    || groupReferenceHandles.count(reactor) != 0u
                    || linetypeHandles.count(reactor) != 0u
                    || blockDelimiterHandles.count(reactor) != 0u) continue;
                const bool rootedImageDictionaryNodReactor =
                    rootedImageDictionary != nullptr
                    && (data->sourceFormat == dx_source_format::DWG
                        || data->sourceFormat == dx_source_format::DXF)
                    && data->sourceVersion == DRW::AC1021
                    && definition.handle == rootedImageDictionary->handle
                    && reactor == data->namedObjectDictionary.handle
                    && data->hasNamedObjectDictionary
                    && data->namedObjectDictionary.handle != 0u
                    && data->namedObjectDictionary.handle != DRW::NoHandle
                    && definition.parentHandle == data->namedObjectDictionary.handle
                    && rootedImageDictionary->hasCompleteDwgEntries();
                if (rootedImageDictionaryNodReactor) continue;
                if (!visit(reactor, false)) return false;
            }
        }

        const auto visitDelimiterReferences = [&](const DRW_Block& delimiter,
                                                  const char* kind) {
            if (delimiter.xDictHandle != 0) {
                if (!examineEdge())
                    return false;
                if (!visit(delimiter.xDictHandle, true))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        std::string(kind)
                        + " extension dictionary is unresolved or wrongly typed");
            }
            for (const std::uint32_t reactor : delimiter.reactorHandles) {
                if (!examineEdge())
                    return false;
                if (reactor == 0 || reactor == DRW::NoHandle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        std::string(kind) + " has a null reactor handle");
                if (linetypeHandles.count(reactor) != 0
                    || blockDelimiterHandles.count(reactor) != 0
                    || visiting.count(reactor) != 0)
                    continue;
                if (!visit(reactor, false))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        std::string(kind)
                        + " reactor target is unresolved or wrongly typed");
            }
            return true;
        };
        for (const dx_ifaceBlock* block : data->blocks) {
            if (block == nullptr)
                continue;
            if (!visitDelimiterReferences(*block, "BLOCK"))
                return false;
            if (block->hasEndBlockData
                && !visitDelimiterReferences(block->endBlockData, "ENDBLK"))
                return false;
        }

        inventoryFamily = "LAYER, LAYOUT, and entity extension roots";
        const auto visitOwnerExtension = [&](
                ExtensionDictionaryOwnerSource::Kind kind,
                const auto& owner) {
            activeGraphHandle = owner.handle;
            activeGraphPhase = "owner extension lookup";
            if (owner.xDictHandle == 0u)
                return true;
            if (!examineSourceRecord() || !examineEdge())
                return false;
            if (owner.handle == 0u || owner.handle == DRW::NoHandle
                || owner.xDictHandle == DRW::NoHandle
                || !extensionOwnerKinds.emplace(owner.handle, kind).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "extension-dictionary owner identity is invalid or duplicated: handle="
                        + std::to_string(owner.handle));
            const bool preindexedEntity = kind
                    == ExtensionDictionaryOwnerSource::Kind::Entity
                && sourceEntityHandles.count(owner.handle) != 0u;
            if (sourceHandles.count(owner.handle) != 0u
                && !preindexedEntity)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "extension-dictionary owner handle collides with another source record: handle="
                        + std::to_string(owner.handle));
            if (kind == ExtensionDictionaryOwnerSource::Kind::Entity) {
                sourceEntityHandles.insert(owner.handle);
                sourceHandles.insert(owner.handle);
            } else if (!sourceHandles.insert(owner.handle).second) {
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "extension-dictionary table owner collides with another source record: handle="
                        + std::to_string(owner.handle));
            }
            const auto dictionary = dictionaries.find(owner.xDictHandle);
            if (dictionary == dictionaries.end()
                || dictionary->second->parentHandle != owner.handle
                || !extensionDictionaryOwners.emplace(
                    owner.xDictHandle, owner.handle).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "extension DICTIONARY is missing, ambiguous, or not reciprocally owned by its source record: handle="
                        + std::to_string(owner.xDictHandle));
            m_extensionDictionaryOwnerSources.push_back({kind, owner.handle,
                owner.parentHandle, owner.xDictHandle});
            return visit(owner.xDictHandle, true);
        };
        std::uint32_t layerControlHandle = 0u;
        std::uint32_t layerControlDictionary = 0u;
        if (!data->getLayerTableControlExtensionDictionary(
                layerControlHandle, layerControlDictionary))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "Layer TABLE control identity or LAYER membership is incomplete");
        if (layerControlDictionary != 0u) {
            struct LayerControlOwner {
                std::uint32_t handle;
                std::uint32_t parentHandle;
                std::uint32_t xDictHandle;
            } owner{layerControlHandle, 0u, layerControlDictionary};
            if (!visitOwnerExtension(
                    ExtensionDictionaryOwnerSource::Kind::LayerTableControl,
                    owner))
                return false;
        }
        for (const DRW_Layer& layer : data->layers) {
            if (!visitOwnerExtension(
                    ExtensionDictionaryOwnerSource::Kind::Layer, layer))
                return false;
        }
        for (const DRW_Layout& layout : data->layouts) {
            if (!visitOwnerExtension(
                    ExtensionDictionaryOwnerSource::Kind::Layout, layout))
                return false;
        }
        const auto visitEntityExtensions = [&](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr)
                    continue;
                if (!visitOwnerExtension(
                        ExtensionDictionaryOwnerSource::Kind::Entity,
                        *entity))
                    return false;
            }
            return true;
        };
        if (!visitEntityExtensions(data->mBlock))
            return false;
        for (const dx_ifaceBlock* block : data->blocks) {
            if (block != data->mBlock && !visitEntityExtensions(block))
                return false;
        }

        const auto hasParent = [this, &dictionaries, &visitedDictionaries,
                                &dictionariesWithDefault,
                                &visitedDictionariesWithDefault,
                                &visitedXRecords, &visitedDictionaryVars,
                                &visitedScales,
                                &visitedMLineStyles,
                                &visitedMLeaderStyles,
                                &visitedVisualStyles,
                                &visitedTableStyles,
                                &visitedDetailViewStyles,
                                &visitedSectionViewStyles,
                                &visitedPlotSettings,
                                &visitedRasterVariables,
                                &visitedWipeoutVariables,
                                &visitedSunStudies,
                                &visitedRenderSettings, &visitedMaterials,
                                &visitedDbColors,
                                &visitedAssociatives,
                                &visitedDimensionAssociations,
                                &linetypeHandles, &backgroundHandles,
                                &blockDelimiterHandles, &blockRecordHandles,
                                &sourceEntityHandles, &generatedDictionaryOwners, data,
                                includeNamedObjectRoot,
                                &selectedLayerStateScaleNodHandle,
                                &selectedLayerStateScaleDictionaryHandle](
                                   std::uint32_t parent) {
            return parent == 0 || parent == 0xCu || parent == 0xDu
                || (includeNamedObjectRoot
                    && data->hasNamedObjectDictionary
                    && data->namedObjectDictionary.handle != 0
                    && data->namedObjectDictionary.handle != DRW::NoHandle
                    && parent == data->namedObjectDictionary.handle)
                // The admitted SCALELIST dictionary is the only selected
                // NOD-owned child traversed without walking unrelated roots.
                || (selectedLayerStateScaleDictionaryHandle != 0u
                    && parent == selectedLayerStateScaleNodHandle)
                || linetypeHandles.count(parent) != 0
                || backgroundHandles.count(parent) != 0
                || blockDelimiterHandles.count(parent) != 0
                || blockRecordHandles.count(parent) != 0
                || (m_selectedDwgAssociativeSource == data
                    && std::any_of(
                        m_selectedDwgAssociativeChildDictionaries.begin(),
                        m_selectedDwgAssociativeChildDictionaries.end(),
                        [parent, &dictionaries](const auto& child) {
                            const auto nested = dictionaries.find(
                                child.second);
                            if (nested == dictionaries.end())
                                return false;
                            const auto owner = dictionaries.find(
                                static_cast<std::uint32_t>(
                                    nested->second->parentHandle));
                            return owner != dictionaries.end()
                                && owner->second->parentHandle == parent;
                        }))
                || sourceEntityHandles.count(parent) != 0
                || std::find(m_sortOwnerHandles.begin(),
                            m_sortOwnerHandles.end(), parent)
                    != m_sortOwnerHandles.end()
                || std::find(m_sortDictionaryHandles.begin(),
                            m_sortDictionaryHandles.end(), parent)
                    != m_sortDictionaryHandles.end()
                || generatedDictionaryOwners.count(parent) != 0
                || (dictionaries.count(parent) != 0
                    && visitedDictionaries.count(parent) != 0)
                || (dictionariesWithDefault.count(parent) != 0
                    && visitedDictionariesWithDefault.count(parent) != 0)
                || visitedXRecords.count(parent) != 0
                || visitedDictionaryVars.count(parent) != 0
                || visitedScales.count(parent) != 0
                || visitedMLineStyles.count(parent) != 0
                || visitedMLeaderStyles.count(parent) != 0
                || visitedVisualStyles.count(parent) != 0
                || visitedTableStyles.count(parent) != 0
                || visitedDetailViewStyles.count(parent) != 0
                || visitedSectionViewStyles.count(parent) != 0
                || visitedPlotSettings.count(parent) != 0
                || visitedRasterVariables.count(parent) != 0
                || visitedWipeoutVariables.count(parent) != 0
                || visitedSunStudies.count(parent) != 0
                || visitedRenderSettings.count(parent) != 0
                || visitedMaterials.count(parent) != 0
                || visitedDbColors.count(parent) != 0
                || visitedAssociatives.count(parent) != 0
                || visitedDimensionAssociations.count(parent) != 0;
        };

        std::size_t variableDictionaryRootCount = 0;
        std::uint32_t variableDictionaryRootHandle = 0;
        if (includeNamedObjectRoot && data->hasNamedObjectDictionary) {
            if (!preflightEdgeCandidateCount(
                    data->namedObjectDictionary.m_entries.size(),
                    "NOD root entry inspection limit"))
                return false;
            for (const DRW_Dictionary::Entry& entry :
                 data->namedObjectDictionary.m_entries) {
                std::string key = entry.m_name;
                for (char& character : key) {
                    if (character >= 'a' && character <= 'z')
                        character = static_cast<char>(
                            character - 'a' + 'A');
                }
                if (key == "ACDBVARIABLEDICTIONARY") {
                    ++variableDictionaryRootCount;
                    const auto variableDictionary =
                        dictionaries.find(entry.m_handle);
                    if (variableDictionaryRootCount != 1u
                        || entry.m_handle == 0
                        || entry.m_handle == DRW::NoHandle
                        || variableDictionary == dictionaries.end()
                        || variableDictionary->second->parentHandle
                            != data->namedObjectDictionary.handle)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "AcDbVariableDictionary NOD entry must uniquely target a NOD-owned DICTIONARY");
                    variableDictionaryRootHandle = entry.m_handle;
                }
                if (key == "ACAD_BACKGROUND"
                    && (!data->backgrounds.empty()
                        || !data->rawBackgroundObjects.empty()))
                    continue;
                if (key == "ACAD_POINTCLOUD_EX_DICT") {
                    const bool extendedPointCloudRoot =
                        m_pointCloudExDictionaryHandle != 0u
                        && entry.m_handle
                            == m_pointCloudExDictionaryHandle;
                    const bool classicPointCloudRoot =
                        m_pointCloudClassicDictionaryHandle != 0u
                        && entry.m_handle
                            == m_pointCloudClassicDictionaryHandle
                        && layoutSymbolKey(m_pointCloudClassicRootKey) == key;
                    if (!extendedPointCloudRoot && !classicPointCloudRoot)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "ACAD_POINTCLOUD_EX_DICT lacks the dedicated closed output graph");
                    // Its dictionary and DefinitionEx/ReactorEx records are
                    // validated and emitted by the point-cloud graph plan.
                    continue;
                }
                if (m_pointCloudClassicDictionaryHandle != 0u
                    && key == layoutSymbolKey(m_pointCloudClassicRootKey)) {
                    if (entry.m_handle
                        != m_pointCloudClassicDictionaryHandle)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "classic point-cloud dictionary root is duplicated or retargeted");
                    // The bounded classic point-cloud graph owns this exact
                    // dictionary and its Definition/Reactor leaves.
                    continue;
                }
                if (key == "ACAD_LAYOUT" || key == "ACAD_GROUP"
                    || (key == "ACAD_IMAGE_DICT" && rootedImageDictionary)
                    || (key == "ACAD_MATERIAL"
                        && !data->dataStorageSections.empty()))
                    continue;
                if (entry.m_handle == 0 || entry.m_handle == DRW::NoHandle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "NOD entry has a null target: key=" + key);
                if (!examineEdge())
                    return false;
                std::size_t matches = 0;
                std::uint32_t targetOwner = DRW::NoHandle;
                const auto dictionary = dictionaries.find(entry.m_handle);
                if (dictionary != dictionaries.end()) {
                    ++matches;
                    targetOwner = dictionary->second->parentHandle;
                }
                const auto dictionaryWithDefault =
                    dictionariesWithDefault.find(entry.m_handle);
                if (dictionaryWithDefault != dictionariesWithDefault.end()) {
                    ++matches;
                    targetOwner = dictionaryWithDefault->second->parentHandle;
                }
                const auto record = xrecords.find(entry.m_handle);
                if (record != xrecords.end()) {
                    ++matches;
                    targetOwner = record->second->parentHandle;
                }
                const auto dictionaryVar = dictionaryVars.find(entry.m_handle);
                if (dictionaryVar != dictionaryVars.end()) {
                    ++matches;
                    targetOwner = dictionaryVar->second->parentHandle;
                }
                const auto dbColor = dbColors.find(entry.m_handle);
                if (dbColor != dbColors.end()) {
                    ++matches;
                    targetOwner = dbColor->second->parentHandle;
                }
                const auto dimensionAssociation =
                    dimensionAssociations.find(entry.m_handle);
                if (dimensionAssociation != dimensionAssociations.end()) {
                    ++matches;
                    targetOwner =
                        dimensionAssociation->second->parentHandle;
                }
                const auto scale = scales.find(entry.m_handle);
                if (scale != scales.end()) {
                    ++matches;
                    targetOwner = scale->second->parentHandle;
                }
                const auto mlineStyle = mlineStyles.find(entry.m_handle);
                if (mlineStyle != mlineStyles.end()) {
                    ++matches;
                    targetOwner = mlineStyle->second->parentHandle;
                }
                const auto mleaderStyle = mleaderStyles.find(entry.m_handle);
                if (mleaderStyle != mleaderStyles.end()) {
                    ++matches;
                    targetOwner = mleaderStyle->second->parentHandle;
                }
                const auto visualStyle = visualStyles.find(entry.m_handle);
                if (visualStyle != visualStyles.end()) {
                    ++matches;
                    targetOwner = visualStyle->second->parentHandle;
                }
                const auto tableStyle = tableStyles.find(entry.m_handle);
                if (tableStyle != tableStyles.end()) {
                    ++matches;
                    targetOwner = tableStyle->second->parentHandle;
                }
                const auto detailViewStyle =
                    detailViewStyles.find(entry.m_handle);
                if (detailViewStyle != detailViewStyles.end()) {
                    ++matches;
                    targetOwner = detailViewStyle->second->parentHandle;
                }
                const auto sectionViewStyle =
                    sectionViewStyles.find(entry.m_handle);
                if (sectionViewStyle != sectionViewStyles.end()) {
                    ++matches;
                    targetOwner = sectionViewStyle->second->parentHandle;
                }
                const auto plotSetting = plotSettings.find(entry.m_handle);
                if (plotSetting != plotSettings.end()) {
                    ++matches;
                    targetOwner = plotSetting->second->parentHandle;
                }
                const auto renderSetting = renderSettings.find(entry.m_handle);
                if (renderSetting != renderSettings.end()) {
                    ++matches;
                    targetOwner = renderSetting->second->parentHandle;
                }
                const auto rasterVariablesTarget =
                    rasterVariables.find(entry.m_handle);
                if (rasterVariablesTarget != rasterVariables.end()) {
                    ++matches;
                    targetOwner =
                        rasterVariablesTarget->second->parentHandle;
                }
                const auto wipeoutVariablesTarget =
                    wipeoutVariables.find(entry.m_handle);
                if (wipeoutVariablesTarget != wipeoutVariables.end()) {
                    ++matches;
                    targetOwner = wipeoutVariablesTarget->second->parentHandle;
                }
                if (matches != 1u)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "NOD dictionary entry target is missing or ambiguous: key="
                            + entry.m_name + " handle="
                            + std::to_string(entry.m_handle)
                            + " matches=" + std::to_string(matches));
                if (targetOwner != data->namedObjectDictionary.handle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "NOD dictionary entry target does not name the NOD as its owner");
                if (!visit(entry.m_handle, false))
                    return false;
            }
            if (variableDictionaryRootCount == 1u) {
                for (const DRW_Dictionary::Entry& entry :
                     data->namedObjectDictionary.m_entries) {
                    std::string key = entry.m_name;
                    for (char& character : key) {
                        if (character >= 'a' && character <= 'z')
                            character = static_cast<char>(
                                character - 'a' + 'A');
                    }
                    if (key != "ACDBVARIABLEDICTIONARY"
                        && entry.m_handle == variableDictionaryRootHandle)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "AcDbVariableDictionary NOD target is aliased by another key");
                }
            }
        }
        if (!associativeRecords.empty()) {
            for (const std::uint32_t handle : m_sortDictionaryHandles) {
                if (!examineEdge() || !visit(handle, true))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "validated SORTENTSTABLE dictionary is not a closed associative output root");
            }
        }
        if (includeNamedObjectRoot
            && data->sourceFormat == dx_source_format::DWG
            && m_selectedDwgAssociativeSource == data) {
            for (const auto& object : associativeRecords) {
                const bool visited =
                    visitedAssociatives.count(object.first) != 0u;
                const bool explicitlyExcluded =
                    m_selectedDwgAssociativeExcludedHandles.count(
                        object.first) != 0u;
                if (visited == explicitlyExcluded)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "selected associative records are missing from or overlap the frozen output/exclusion closure: handle="
                            + std::to_string(object.first));
            }
        } else if (includeNamedObjectRoot
            && data->sourceFormat == dx_source_format::DWG
            && visitedAssociatives.size() != associativeRecords.size()) {
            return reject(ExtensionGraphFailure::InvalidGraph,
                "one or more DWG associative records are outside the rooted, fully admitted output graph");
        }
        if (!dictionaryVars.empty()) {
            if (!includeNamedObjectRoot || !data->hasNamedObjectDictionary)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DICTIONARYVAR records require the NOD AcDbVariableDictionary route");
            std::uint32_t customDwgOwner = 0u;
            std::size_t customDwgRoots = 0u;
            if (data->sourceFormat == dx_source_format::DWG
                && data->sourceVersion == DRW::AC1024) {
                for (const DRW_Dictionary::Entry& entry :
                     data->namedObjectDictionary.m_entries) {
                    if (entry.m_name == "EZDXF_META") {
                        customDwgOwner = entry.m_handle;
                        ++customDwgRoots;
                    }
                }
            }
            for (const auto& variable : dictionaryVars) {
                const auto owner = variable.second->parentHandle;
                const bool systemVariable = variableDictionaryRootCount == 1u
                    && owner == variableDictionaryRootHandle;
                const auto membership = dictionaryVarMemberships.find(variable.first);
                // Preserve imported application data (for example EZDXF_META)
                // as an owned DXF graph. This does not give custom keys setvar/
                // getvar semantics or qualify a new native DWG owner profile.
                const bool customDxfVariable = data->sourceFormat == dx_source_format::DXF
                    && owner != data->namedObjectDictionary.handle
                    && dictionaries.count(owner) != 0u
                    && visitedDictionaries.count(owner) != 0u
                    && visitedDictionaryVars.count(variable.first) != 0u
                    && membership != dictionaryVarMemberships.end()
                    && membership->second == 1u;
                const bool customDwgVariable = data->sourceFormat == dx_source_format::DWG
                    && data->sourceVersion == DRW::AC1024
                    && customDwgRoots == 1u && owner == customDwgOwner
                    && owner != data->namedObjectDictionary.handle
                    && dictionaries.count(owner) != 0u
                    && visitedDictionaries.count(owner) != 0u
                    && visitedDictionaryVars.count(variable.first) != 0u
                    && membership != dictionaryVarMemberships.end()
                    && membership->second == 1u;
                if (!systemVariable && !customDxfVariable && !customDwgVariable)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        (variableDictionaryRootCount == 1u
                            ? "DICTIONARYVAR owner is not the NOD's AcDbVariableDictionary"
                            : "DICTIONARYVAR records require the NOD AcDbVariableDictionary route")
                        + std::string(": handle=") + std::to_string(variable.first)
                        + " owner=" + std::to_string(owner)
                        + " customRoots=" + std::to_string(customDwgRoots)
                        + " customOwner=" + std::to_string(customDwgOwner)
                        + " visitedOwner=" + std::to_string(visitedDictionaries.count(owner))
                        + " visitedVariable=" + std::to_string(visitedDictionaryVars.count(variable.first))
                        + " memberships=" + std::to_string(membership == dictionaryVarMemberships.end()
                            ? 0u : membership->second));
                if (customDxfVariable)
                    m_customDxfDictionaryVarHandles.insert(variable.first);
            }
        }
        for (std::uint32_t handle : m_extensionDictionaryHandles) {
            const auto dictionarySource = dictionaries.find(handle);
            if (dictionarySource == dictionaries.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "extension DICTIONARY output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_Dictionary* dictionary = dictionarySource->second;
            if (!examineEdge())
                return false;
            const auto sourceExtensionOwner =
                extensionDictionaryOwners.find(handle);
            const bool selectedSourceOwner =
                sourceExtensionOwner != extensionDictionaryOwners.end()
                && sourceExtensionOwner->second == dictionary->parentHandle;
            const auto group = groups.find(dictionary->parentHandle);
            const bool groupExtension = group != groups.end()
                && group->second->xDictHandle == handle;
            const auto image = imageDefinitionOwners.find(dictionary->parentHandle);
            const bool imageExtension = image != imageDefinitionOwners.end()
                && image->second->xDictHandle == handle;
            const auto generated = generatedDictionaryOwners.find(dictionary->parentHandle);
            const bool generatedExtension = generated != generatedDictionaryOwners.end() && generated->second->xDictHandle == handle;
            if (!groupExtension && !imageExtension && !generatedExtension
                && !selectedSourceOwner
                && !hasParent(dictionary->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "extension DICTIONARY has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(dictionary->parentHandle));
        }
        for (std::uint32_t handle :
             m_extensionDictionaryWithDefaultHandles) {
            const auto dictionarySource = dictionariesWithDefault.find(handle);
            if (dictionarySource == dictionariesWithDefault.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "extension DICTIONARYWDFLT output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_DictionaryWithDefault* dictionary =
                dictionarySource->second;
            if (!examineEdge())
                return false;
            if (!hasParent(dictionary->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DICTIONARYWDFLT has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(dictionary->parentHandle));
        }
        std::unordered_set<std::uint32_t>
            preservedAseHierarchyIndexDanglingTargets;
        std::size_t aseHierarchyIndexRecordCount = 0u;
        const auto sourceContainsEntityHandle = [data](
                std::uint32_t target) {
            const auto contains = [target](const dx_ifaceBlock* block) {
                if (block == nullptr)
                    return false;
                if (block->handle == target
                    || (block->hasEndBlockData
                        && block->endBlockData.handle == target))
                    return true;
                for (const DRW_Entity* entity : block->ent)
                    if (entity != nullptr && entity->handle == target)
                        return true;
                for (const dx_ifaceRawEntityEvent& raw : block->rawEntities)
                    if (raw.record.handle == target)
                        return true;
                return false;
            };
            if (contains(data->mBlock))
                return true;
            return std::any_of(data->blocks.begin(), data->blocks.end(),
                contains);
        };
        if ((data->sourceFormat == dx_source_format::DWG
                || data->sourceFormat == dx_source_format::DXF)
            && data->sourceVersion == DRW::AC1024
            && data->hasNamedObjectDictionary) {
            for (const std::uint32_t handle : m_extensionXRecordHandles) {
                const auto record = xrecords.find(handle);
                if (record == xrecords.end())
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "selected XRECORD disappeared during ASE cache profile inspection");
                const auto owner = dictionaries.find(
                    record->second->parentHandle);
                if (owner == dictionaries.end())
                    continue;
                const std::size_t matchingEntries =
                    static_cast<std::size_t>(std::count_if(
                        owner->second->m_entries.begin(),
                        owner->second->m_entries.end(),
                        [handle](const DRW_Dictionary::Entry& entry) {
                            return asciiIdentifierEquals(entry.m_name,
                                        "ASEBLOCKHIERARCHYINDEXRECORD")
                                && entry.m_handle == handle;
                        }));
                if (matchingEntries == 0u)
                    continue;
                ++aseHierarchyIndexRecordCount;
                const DRW_XRecord& cache = *record->second;
                if (aseHierarchyIndexRecordCount != 1u
                    || owner->second->parentHandle
                        != data->namedObjectDictionary.handle
                    || owner->second->m_entries.size() != 1u
                    || matchingEntries != 1u
                    || cache.m_cloning != 1
                    || !cache.m_values.empty()
                    || cache.m_dataEntries.size() != 36u
                    || cache.m_handleValues.size() != 36u)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "ASEBlockHierarchyIndexRecord is outside its single AC1024 NOD cache profile");
                std::unordered_set<std::uint32_t> targets;
                targets.reserve(cache.m_handleValues.size());
                for (std::size_t index = 0u;
                     index < cache.m_handleValues.size(); ++index) {
                    const auto& reference = cache.m_handleValues[index];
                    const std::uint32_t target = reference.second;
                    const DRW_Variant& payload = cache.m_dataEntries[index];
                    const bool payloadMatches = payload.code() == 330
                        && ((payload.type() == DRW_Variant::INTEGER
                                && payload.i_val() >= 0
                                && static_cast<std::uint32_t>(
                                    payload.i_val()) == target)
                            || (payload.type() == DRW_Variant::INTEGER64
                                && payload.i64_val() >= 0
                                && static_cast<std::uint64_t>(
                                    payload.i64_val()) == target));
                    const std::pair<std::uint64_t, std::uint32_t> sourceKey{
                        data->importGeneration, target};
                    const bool duplicateTarget =
                        !targets.insert(target).second;
                    const bool targetHasSourceHandle =
                        sourceHandles.count(target) != 0u;
                    const bool targetHasEntityHandle =
                        sourceEntityHandles.count(target) != 0u
                        || groupReferenceHandles.count(target) != 0u
                        || sourceContainsEntityHandle(target);
                    const bool targetHasSourceFrame =
                        data->m_standardDwgObjectFrames.count(sourceKey) != 0u
                        || data->m_opaqueDwgSourceFrames.count(sourceKey) != 0u;
                    if (reference.first != 330 || !payloadMatches
                        || target == 0u || target == DRW::NoHandle
                        || duplicateTarget || targetHasSourceHandle
                        || targetHasEntityHandle || targetHasSourceFrame) {
                        std::string detail =
                            "ASEBlockHierarchyIndexRecord target "
                            + std::to_string(target) + " at slot "
                            + std::to_string(index)
                            + " failed unresolved-reference checks (code="
                            + std::to_string(reference.first)
                            + ", payload="
                            + (payloadMatches ? "match" : "mismatch")
                            + ", duplicate="
                            + (duplicateTarget ? "yes" : "no")
                            + ", source-handle="
                            + (targetHasSourceHandle ? "yes" : "no")
                            + ", entity-handle="
                            + (targetHasEntityHandle ? "yes" : "no")
                            + ", source-frame="
                            + (targetHasSourceFrame ? "yes" : "no") + ")";
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            std::move(detail));
                    }
                }
                preservedAseHierarchyIndexDanglingTargets.insert(
                    targets.begin(), targets.end());
            }
        }
        std::unordered_set<std::uint32_t>
            preservedAseHierarchyIndexEntityTargets;
        std::size_t aseHierarchyIndexEntityRecordCount = 0u;
        if (data->sourceFormat == dx_source_format::DWG
            && data->sourceVersion == DRW::AC1021
            && data->hasNamedObjectDictionary) {
            for (const std::uint32_t handle : m_extensionXRecordHandles) {
                const auto record = xrecords.find(handle);
                if (record == xrecords.end())
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "selected XRECORD disappeared during AC1021 ASE cache profile inspection");
                const auto owner = dictionaries.find(
                    record->second->parentHandle);
                if (owner == dictionaries.end())
                    continue;
                const std::size_t matchingEntries =
                    static_cast<std::size_t>(std::count_if(
                        owner->second->m_entries.begin(),
                        owner->second->m_entries.end(),
                        [handle](const DRW_Dictionary::Entry& entry) {
                            return asciiIdentifierEquals(entry.m_name,
                                        "ASEBLOCKHIERARCHYINDEXRECORD")
                                && entry.m_handle == handle;
                        }));
                if (matchingEntries == 0u)
                    continue;
                ++aseHierarchyIndexEntityRecordCount;
                ++aseHierarchyIndexRecordCount;
                const DRW_XRecord& cache = *record->second;
                const std::size_t matchingNodRoots =
                    static_cast<std::size_t>(std::count_if(
                        data->namedObjectDictionary.m_entries.begin(),
                        data->namedObjectDictionary.m_entries.end(),
                        [&owner](const DRW_Dictionary::Entry& entry) {
                            return asciiIdentifierEquals(entry.m_name,
                                        "ASE_INDEX_DICTIONARY")
                                && entry.m_handle == owner->second->handle;
                        }));
                const std::size_t namedNodRoots =
                    static_cast<std::size_t>(std::count_if(
                        data->namedObjectDictionary.m_entries.begin(),
                        data->namedObjectDictionary.m_entries.end(),
                        [](const DRW_Dictionary::Entry& entry) {
                            return asciiIdentifierEquals(entry.m_name,
                                        "ASE_INDEX_DICTIONARY");
                        }));
                if (aseHierarchyIndexEntityRecordCount != 1u
                    || owner->second->parentHandle
                        != data->namedObjectDictionary.handle
                    || owner->second->m_entries.size() != 1u
                    || matchingEntries != 1u
                    || matchingNodRoots != 1u
                    || namedNodRoots != 1u
                    || cache.m_cloning != 1
                    || !cache.m_values.empty()
                    || cache.m_handleValues.size()
                        > dwgSafety::MaxOwnedObjectCount
                    || cache.m_dataEntries.size()
                        != cache.m_handleValues.size()
                    || data->mBlock == nullptr)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "ASEBlockHierarchyIndexRecord is outside the selected AC1021 model-space INSERT profile");
                std::unordered_map<std::uint32_t, bool> targetMatches;
                targetMatches.reserve(cache.m_handleValues.size());
                for (std::size_t index = 0u;
                     index < cache.m_handleValues.size(); ++index) {
                    const auto& reference = cache.m_handleValues[index];
                    const std::uint32_t target = reference.second;
                    const DRW_Variant& payload = cache.m_dataEntries[index];
                    const bool payloadMatches = payload.code() == 330
                        && ((payload.type() == DRW_Variant::INTEGER
                                && payload.i_val() >= 0
                                && static_cast<std::uint32_t>(
                                    payload.i_val()) == target)
                            || (payload.type() == DRW_Variant::INTEGER64
                                && payload.i64_val() >= 0
                                && static_cast<std::uint64_t>(
                                    payload.i64_val()) == target));
                    const bool validTarget = target != 0u
                        && target != DRW::NoHandle;
                    const bool duplicateTarget = validTarget
                        && targetMatches.find(target) != targetMatches.end();
                    const bool uniqueTarget = validTarget
                        && !duplicateTarget
                        && targetMatches.emplace(target, false).second;
                    if (reference.first != 330 || !payloadMatches
                        || !uniqueTarget) {
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "AC1021 ASEBlockHierarchyIndexRecord target "
                                + std::to_string(target) + " at slot "
                                + std::to_string(index)
                                + " is not one unique non-null reference (code="
                                + std::to_string(reference.first)
                                + ", payload="
                                + (payloadMatches ? "match" : "mismatch")
                                + ", target="
                                + (validTarget ? "valid" : "null-or-sentinel")
                                + ", duplicate="
                                + (duplicateTarget ? "yes" : "no") + ")");
                    }
                }
                for (const DRW_Entity* entity : data->mBlock->ent) {
                    if (entity == nullptr)
                        continue;
                    const auto target = targetMatches.find(entity->handle);
                    if (target == targetMatches.end())
                        continue;
                    if (entity->eType != DRW::INSERT
                        || dynamic_cast<const DRW_Insert*>(entity) == nullptr
                        || target->second)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "AC1021 ASEBlockHierarchyIndexRecord target "
                                + std::to_string(entity->handle)
                                + " is duplicated or is not a model-space INSERT");
                    target->second = true;
                }
                for (const auto& target : targetMatches) {
                    if (!target.second)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "AC1021 ASEBlockHierarchyIndexRecord target "
                                + std::to_string(target.first)
                                + " is not present as a model-space INSERT");
                }
                for (const auto& target : targetMatches)
                    preservedAseHierarchyIndexEntityTargets.insert(
                        target.first);
            }
        }
        if (aseHierarchyIndexRecordCount > 1u)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "multiple ASEBlockHierarchyIndexRecord NOD cache profiles are selected");

        for (std::uint32_t handle : m_extensionXRecordHandles) {
            const auto recordSource = xrecords.find(handle);
            if (recordSource == xrecords.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "extension XRECORD output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_XRecord* record = recordSource->second;
            if (!examineEdge())
                return false;
            if (!hasParent(record->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "XRECORD has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(record->parentHandle));
            const auto isHandleCode = [](int code) {
                return isDxfTranslatedHandleCode(code);
            };
            std::string unresolvedHandleTargetDetail;
            const auto validateHandleTarget =
                [this, &isHandleCode, &layerHandles, &linetypeHandles,
                 &groupReferenceHandles,
                 &imageDefinitionOwners,
                 &generatedDictionaryOwners,
                 &blockDelimiterHandles, &visitedDictionaries,
                 &visitedXRecords, &visitedDictionaryVars,
                 &visitedVisualStyles,
                 &visitedTableStyles, &visitedDetailViewStyles,
                 &visitedSectionViewStyles, &visitedScales,
                 &visitedMLineStyles, &visitedMLeaderStyles,
                 &visitedRenderSettings, &visitedMaterials,
                 &dictionaries, &xrecords, &scales,
                 &visitedDbColors, &visit,
                 &selectedLayerStateScaleNodHandle,
                 &selectedLayerStateScaleDictionaryHandle,
                 &selectedLayerStateScaleFramesChecked,
                 &selectedLayerStateScaleFramesMatched,
                 &preservedAseHierarchyIndexEntityTargets,
                 &sourceContainsEntityHandle,
                 &unresolvedHandleTargetDetail,
                 &preservedAseHierarchyIndexDanglingTargets, data, record](
                    int code, std::uint64_t target) {
                    if (!isHandleCode(code))
                        return true;
                    if (target > std::numeric_limits<std::uint32_t>::max()) {
                        unresolvedHandleTargetDetail =
                            "target exceeds the 32-bit source handle range";
                        return false;
                    }
                    const std::uint32_t targetHandle =
                        static_cast<std::uint32_t>(target);
                    const auto hasMatchedDictionaryFrame =
                        [data](const DRW_Dictionary& dictionary) {
                            const dx_data::StandardDwgFrameKey key{
                                data->importGeneration, dictionary.handle};
                            const auto frame =
                                data->m_standardDwgObjectFrames.find(key);
                            if (data->m_opaqueDwgSourceFrameIdentities.count(key)
                                    != 1u
                                || frame
                                    == data->m_standardDwgObjectFrames.end()
                                || frame->second.raw.m_objectType
                                    != dwgObjType::DICTIONARY
                                || frame->second.raw.m_handle
                                    != dictionary.handle
                                || frame->second.raw.m_version
                                    != data->sourceVersion
                                || frame->second.raw.m_isEntity
                                || frame->second.raw.m_hasDataStorage
                                || !frame->second.payloadMatched
                                || !frame->second.typedBaseline
                                || frame->second.opaquePayload)
                                return false;
                            return standardDwgModelsEqual(
                                dictionary, *frame->second.typedBaseline,
                                data->sourceVersion,
                                dwgObjType::DICTIONARY);
                        };
                    const auto hasMatchedXRecordFrame =
                        [data](const DRW_XRecord& xrecord) {
                            const dx_data::StandardDwgFrameKey key{
                                data->importGeneration, xrecord.handle};
                            const auto frame =
                                data->m_standardDwgObjectFrames.find(key);
                            if (data->m_opaqueDwgSourceFrameIdentities.count(key)
                                    != 1u
                                || frame
                                    == data->m_standardDwgObjectFrames.end()
                                || frame->second.raw.m_objectType
                                    != dwgObjType::XRECORD
                                || frame->second.raw.m_handle != xrecord.handle
                                || frame->second.raw.m_version
                                    != data->sourceVersion
                                || frame->second.raw.m_isEntity
                                || frame->second.raw.m_hasDataStorage
                                || !frame->second.payloadMatched
                                || !frame->second.typedBaseline
                                || frame->second.opaquePayload)
                                return false;
                            return standardDwgModelsEqual(
                                xrecord, *frame->second.typedBaseline,
                                data->sourceVersion, dwgObjType::XRECORD);
                        };
                    const auto isSelectedLayerStateXRecord = [&]() {
                        if (data->sourceFormat != dx_source_format::DWG
                            || (data->sourceVersion != DRW::AC1024
                                && data->sourceVersion != DRW::AC1021)
                            || cData != data
                            || !m_dwgLayerStateOutputPrepared
                            || !m_dwgLayerStateOutputSource
                                    .hasLayerStateRecord
                            || visitedXRecords.count(record->handle) == 0u)
                            return false;
                        const std::uint32_t rootHandle =
                            m_dwgLayerStateOutputSource
                                .layerStateRecord.handle;
                        std::uint32_t currentHandle = record->handle;
                        for (std::size_t depth = 0u;
                             depth <= dictionaries.size(); ++depth) {
                            if (currentHandle == rootHandle)
                                return hasMatchedXRecordFrame(
                                    m_dwgLayerStateOutputSource
                                        .layerStateRecord);
                            const auto current = xrecords.find(currentHandle);
                            if (current == xrecords.end()
                                || !hasMatchedXRecordFrame(*current->second))
                                return false;
                            const auto owner = dictionaries.find(
                                current->second->parentHandle);
                            if (owner == dictionaries.end()
                                || !hasMatchedDictionaryFrame(*owner->second)
                                || std::count_if(
                                    owner->second->m_entries.begin(),
                                    owner->second->m_entries.end(),
                                    [currentHandle](
                                            const DRW_Dictionary::Entry& entry) {
                                        return entry.m_handle == currentHandle;
                                    }) != 1u)
                                return false;
                            const auto parentRecord = xrecords.find(
                                owner->second->parentHandle);
                            if (parentRecord == xrecords.end()
                                || parentRecord->second->xDictHandle
                                    != owner->second->handle)
                                return false;
                            currentHandle = parentRecord->first;
                        }
                        return false;
                    };
                    const auto hasMatchedScaleFrame =
                        [data](const DRW_Scale& scale) {
                            const dx_data::StandardDwgFrameKey key{
                                data->importGeneration, scale.handle};
                            const auto frame =
                                data->m_opaqueDwgSourceFrames.find(key);
                            return data->m_opaqueDwgSourceFrameIdentities.count(
                                       key) == 1u
                                && frame
                                    != data->m_opaqueDwgSourceFrames.end()
                                && frame->second.m_handle == scale.handle
                                && frame->second.m_version
                                    == data->sourceVersion
                                && frame->second.m_recordName == "SCALE"
                                && frame->second.m_className == "AcDbScale"
                                && !frame->second.m_isEntity
                                && frame->second.m_rawBytes.size()
                                    == frame->second.m_objectSize
                                && frame->second.m_bodyBitSize
                                    <= static_cast<std::uint64_t>(
                                        frame->second.m_objectSize) * 8u;
                        };
                    const auto admitSelectedLayerStateScaleReference = [&]() {
                        if (code != 330
                            || data->sourceFormat != dx_source_format::DWG
                            || data->sourceVersion != DRW::AC1024
                            || !m_dwgLayerStateOutputPrepared
                            || !isSelectedLayerStateXRecord())
                            return false;
                        const auto scale = scales.find(targetHandle);
                        if (scale == scales.end()
                            || !hasMatchedScaleFrame(*scale->second)
                            || !validateNamedObjectRootForExport(
                                *data, "ACAD_SCALELIST", true))
                            return false;
                        const std::uint32_t nodHandle =
                            data->namedObjectDictionary.handle;
                        const DRW_Dictionary::Entry* rootEntry = nullptr;
                        for (const DRW_Dictionary::Entry& entry :
                             data->namedObjectDictionary.m_entries) {
                            if (!asciiIdentifierEquals(
                                    entry.m_name, "ACAD_SCALELIST"))
                                continue;
                            if (rootEntry != nullptr)
                                return false;
                            rootEntry = &entry;
                        }
                        const auto root = rootEntry == nullptr
                            ? dictionaries.end()
                            : dictionaries.find(rootEntry->m_handle);
                        if (rootEntry == nullptr
                            || rootEntry->m_handle
                                != scale->second->parentHandle
                            || root == dictionaries.end()
                            || root->second->parentHandle != nodHandle
                            || !root->second->hasCompleteDwgEntries())
                            return false;
                        if (!selectedLayerStateScaleFramesChecked) {
                            selectedLayerStateScaleFramesChecked = true;
                            selectedLayerStateScaleFramesMatched =
                                std::all_of(data->scales.begin(),
                                    data->scales.end(),
                                    [&hasMatchedScaleFrame](
                                            const DRW_Scale& candidate) {
                                        return hasMatchedScaleFrame(candidate);
                                    });
                        }
                        if (!selectedLayerStateScaleFramesMatched)
                            return false;
                        selectedLayerStateScaleNodHandle = nodHandle;
                        selectedLayerStateScaleDictionaryHandle =
                            root->second->handle;
                        if (!visit(root->second->handle, true))
                            return false;
                        return visitedScales.count(targetHandle) != 0u;
                    };
                    const bool sourceBoundLayerStateLayerReference =
                        code == 330
                        && layerHandles.count(targetHandle) != 0u
                        && data->sourceFormat == dx_source_format::DWG
                        && (data->sourceVersion == DRW::AC1024
                            || data->sourceVersion == DRW::AC1021)
                        && cData == data
                        && m_dwgLayerStateOutputPrepared
                        && m_dwgLayerStateOutputSource.hasLayerStateRecord
                        && record->handle
                            == m_dwgLayerStateOutputSource.layerStateRecord.handle
                        && std::count(record->m_handleValues.begin(),
                            record->m_handleValues.end(),
                            std::make_pair(code, targetHandle)) == 1
                        && std::count(
                            m_dwgLayerStateOutputSource.layerStateRecord
                                .m_handleValues.begin(),
                            m_dwgLayerStateOutputSource.layerStateRecord
                                .m_handleValues.end(),
                            std::make_pair(code, targetHandle)) == 1;
                    const bool sourceBoundLayerStateScaleReference =
                        code == 330 && scales.count(targetHandle) != 0u
                        && std::count(record->m_handleValues.begin(),
                            record->m_handleValues.end(),
                            std::make_pair(code, targetHandle)) == 1
                        && admitSelectedLayerStateScaleReference();
                    const bool resolved = targetHandle == 0
                        || sourceBoundLayerStateLayerReference
                        || sourceBoundLayerStateScaleReference
                        // DXF XRECORD payloads preserve the original group
                        // code for object references. A group-330 soft pointer
                        // to an emitted LAYER and a group-331 soft pointer to
                        // an emitted LTYPE are valid after re-import without
                        // the DWG-only LayerStates receipt.
                        || (code == 330
                            && layerHandles.count(targetHandle) != 0u)
                        || (code == 331
                            && linetypeHandles.count(targetHandle) != 0u)
                        || linetypeHandles.count(targetHandle) != 0
                        || groupReferenceHandles.count(targetHandle) != 0
                        || imageDefinitionOwners.count(targetHandle) != 0
                        || generatedDictionaryOwners.count(targetHandle) != 0
                        || blockDelimiterHandles.count(targetHandle) != 0
                        || visitedDictionaries.count(targetHandle) != 0
                        || visitedXRecords.count(targetHandle) != 0
                        || visitedDictionaryVars.count(targetHandle) != 0
                        || visitedScales.count(targetHandle) != 0
                        || visitedMLineStyles.count(targetHandle) != 0
                        || visitedMLeaderStyles.count(targetHandle) != 0
                        || visitedVisualStyles.count(targetHandle) != 0
                        || visitedTableStyles.count(targetHandle) != 0
                        || visitedDetailViewStyles.count(targetHandle) != 0
                        || visitedSectionViewStyles.count(targetHandle) != 0
                        || visitedRenderSettings.count(targetHandle) != 0
                        || visitedMaterials.count(targetHandle) != 0
                        || visitedDbColors.count(targetHandle) != 0
                        || (data->sourceFormat == dx_source_format::DXF
                            && sourceContainsEntityHandle(targetHandle));
                    if (resolved
                        || preservedAseHierarchyIndexEntityTargets.count(
                            targetHandle) != 0u
                        || preservedAseHierarchyIndexDanglingTargets.count(
                            targetHandle) != 0u)
                        return true;
                    unresolvedHandleTargetDetail = "target="
                        + std::to_string(targetHandle);
                    const auto opaque = data->m_opaqueDwgSourceFrames.find(
                        {data->importGeneration, targetHandle});
                    if (opaque != data->m_opaqueDwgSourceFrames.end())
                        unresolvedHandleTargetDetail += " opaque-record="
                            + opaque->second.m_recordName + " class="
                            + opaque->second.m_className + " entity="
                            + (opaque->second.m_isEntity ? "true" : "false");
                    return false;
                };
            const auto validateHandleValue =
                [&isHandleCode, &validateHandleTarget, &examineEdge,
                 &examineXRecordPayloadSlot](
                    const DRW_Variant& value) {
                    if (!examineXRecordPayloadSlot())
                        return false;
                    const int code = value.code();
                    if (!isHandleCode(code))
                        return true;
                    if (!examineEdge())
                        return false;
                    std::uint64_t target = 0;
                    if (value.type() == DRW_Variant::INTEGER) {
                        if (value.i_val() < 0)
                            return false;
                        target = static_cast<std::uint32_t>(value.i_val());
                    } else if (value.type() == DRW_Variant::INTEGER64) {
                        if (value.i64_val() < 0)
                            return false;
                        target = static_cast<std::uint64_t>(value.i64_val());
                    } else if (value.type() == DRW_Variant::STRING) {
                        const char* text = value.c_str();
                        if (text == nullptr || *text == '\0')
                            return false;
                        const char* end = text
                            + std::char_traits<char>::length(text);
                        const auto parsed = std::from_chars(text, end, target, 16);
                        if (parsed.ec != std::errc{} || parsed.ptr != end)
                            return false;
                    } else {
                        return false;
                    }
                    return validateHandleTarget(code, target);
                };
            const auto describeHandleValue = [](const DRW_Variant& value) {
                if (value.type() == DRW_Variant::INTEGER)
                    return std::to_string(value.i_val());
                if (value.type() == DRW_Variant::INTEGER64)
                    return std::to_string(value.i64_val());
                if (value.type() == DRW_Variant::STRING) {
                    const char* text = value.c_str();
                    return text == nullptr ? std::string("<null>")
                                           : std::string(text);
                }
                return std::string("<non-handle-value>");
            };
            if (!record->m_dataEntries.empty()) {
                for (const DRW_Variant& value : record->m_dataEntries) {
                    if (!validateHandleValue(value))
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "XRECORD has an unresolved handle payload: handle="
                                + std::to_string(handle) + " code="
                                + std::to_string(value.code()) + " target="
                                + describeHandleValue(value) + " source="
                                + unresolvedHandleTargetDetail);
                }
            } else {
                for (const DRW_Variant& value : record->m_values) {
                    if (!validateHandleValue(value))
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "XRECORD has an unresolved handle payload: handle="
                                + std::to_string(handle) + " code="
                                + std::to_string(value.code()) + " target="
                                + describeHandleValue(value) + " source="
                                + unresolvedHandleTargetDetail);
                }
                for (const auto& value : record->m_handleValues) {
                    // The compatibility handle view is a separate payload
                    // representation and is independently inspected here.
                    if (!examineXRecordPayloadSlot())
                        return false;
                    if (!validateHandleTarget(value.first, value.second))
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "XRECORD has an unresolved handle payload: handle="
                                + std::to_string(handle) + " code="
                                + std::to_string(value.first) + " target="
                                + std::to_string(value.second));
                }
            }
        }
        for (std::uint32_t handle : m_extensionDictionaryVarHandles) {
            const auto source = dictionaryVars.find(handle);
            if (source == dictionaryVars.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DICTIONARYVAR output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_DictionaryVar* value = source->second;
            if (!examineEdge())
                return false;
            if (!hasParent(value->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DICTIONARYVAR has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(value->parentHandle));
        }
        for (std::uint32_t handle : m_extensionScaleHandles) {
            const auto source = scales.find(handle);
            if (source == scales.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "SCALE output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_Scale* value = source->second;
            if (!examineEdge())
                return false;
            if (!hasParent(value->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "SCALE has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(value->parentHandle));
        }
        for (std::uint32_t handle : m_extensionMLineStyleHandles) {
            const auto source = mlineStyles.find(handle);
            if (source == mlineStyles.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "MLINESTYLE output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_MLineStyle* style = source->second;
            if (!examineEdge())
                return false;
            if (!hasParent(style->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "MLINESTYLE has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(style->parentHandle));
        }
        for (std::uint32_t handle : m_extensionMLeaderStyleHandles) {
            const auto source = mleaderStyles.find(handle);
            if (source == mleaderStyles.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "MLEADERSTYLE output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_MLeaderStyle* style = source->second;
            if (!examineEdge())
                return false;
            if (!hasParent(style->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "MLEADERSTYLE has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(style->parentHandle));
        }
        for (std::uint32_t handle : m_extensionVisualStyleHandles) {
            const auto source = visualStyles.find(handle);
            if (source == visualStyles.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "VISUALSTYLE output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_VisualStyle* style = source->second;
            if (!examineEdge())
                return false;
            if (!hasParent(style->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "VISUALSTYLE has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(style->parentHandle));
        }
        for (std::uint32_t handle : m_extensionTableStyleHandles) {
            const auto source = tableStyles.find(handle);
            if (source == tableStyles.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "TABLESTYLE output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_TableStyle* style = source->second;
            if (!examineEdge())
                return false;
            if (!hasParent(style->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "TABLESTYLE has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(style->parentHandle));
        }
        for (std::uint32_t handle : m_extensionDetailViewStyleHandles) {
            const auto source = detailViewStyles.find(handle);
            if (source == detailViewStyles.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DETAILVIEWSTYLE output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_DetailViewStyle* style = source->second;
            if (!examineEdge())
                return false;
            if (!hasParent(style->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DETAILVIEWSTYLE has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(style->parentHandle));
        }
        for (std::uint32_t handle : m_extensionSectionViewStyleHandles) {
            const auto source = sectionViewStyles.find(handle);
            if (source == sectionViewStyles.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "SECTIONVIEWSTYLE output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_SectionViewStyle* style = source->second;
            if (!examineEdge())
                return false;
            if (!hasParent(style->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "SECTIONVIEWSTYLE has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(style->parentHandle));
        }
        for (std::uint32_t handle : m_extensionPlotSettingsHandles) {
            const auto source = plotSettings.find(handle);
            if (source == plotSettings.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "PLOTSETTINGS output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_PlotSettings* settings = source->second;
            if (!examineEdge())
                return false;
            if (!hasParent(settings->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "PLOTSETTINGS has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(settings->parentHandle));
        }
        for (std::uint32_t handle : m_extensionRenderSettingsHandles) {
            const auto source = renderSettings.find(handle);
            if (source == renderSettings.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "RENDERSETTINGS output identity disappeared: handle="
                        + std::to_string(handle));
            const DRW_RenderSettings* settings = source->second;
            if (!examineEdge())
                return false;
            if (!hasParent(settings->parentHandle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "RENDERSETTINGS has an unresolved owner: handle="
                        + std::to_string(handle) + " parent="
                        + std::to_string(settings->parentHandle));
        }
        if (data->dataStorageSections.empty()) {
            inventoryFamily = "EvaluationGraph owner references";
            const auto isSelectedDynamicBlockGraphOwner =
                [data](std::uint32_t dictionaryHandle) {
                    if (hasAc1024TitleBlockVisibilityOwnerGraph(
                            *data, dictionaryHandle))
                        return true;
                    if (hasAc1024DynamicBlockOwnerDictionary(
                            *data, dictionaryHandle))
                        return true;
                    // Preserve the previously qualified isolated
                    // GripLocation profile while adding the physical mixed
                    // dictionary profile above.
                    if (data->sourceFormat != dx_source_format::DWG)
                        return false;
                    const auto dictionary = std::find_if(
                        data->dictionaries.begin(), data->dictionaries.end(),
                        [dictionaryHandle](
                                const DRW_Dictionary& candidate) {
                            return candidate.handle == dictionaryHandle;
                        });
                    if (dictionary == data->dictionaries.end())
                        return false;
                    const std::uint32_t graphHandle =
                        dictionary->m_entries.size() == 1u
                        ? dictionary->m_entries.front().m_handle : 0u;
                    const auto graph = std::find_if(
                        data->evaluationGraphs.begin(),
                        data->evaluationGraphs.end(),
                        [dictionaryHandle, graphHandle](
                                const DRW_EvaluationGraph& candidate) {
                            return candidate.handle == graphHandle
                                && candidate.parentHandle == dictionaryHandle;
                        });
                    if (graph == data->evaluationGraphs.end()
                        || dictionary->parentHandle == 0
                        || dictionary->parentHandle == DRW::NoHandle
                        || dictionary->xDictHandle != 0
                        || dictionary->hardOwner != 1
                        || !dictionary->hasCompleteDwgEntries()
                        || !dictionary->hasCompleteDxfEntries()
                        || dictionary->m_entries.size() != 1u
                        || dictionary->m_entries.front().m_name
                            != "ACAD_ENHANCEDBLOCK"
                        || dictionary->m_entries.front().m_handle
                            != graphHandle)
                        return false;
                    const auto block = std::find_if(
                        data->blockRecords.begin(), data->blockRecords.end(),
                        [&dictionary](const DRW_Block_Record& candidate) {
                            return candidate.handle
                                == dictionary->parentHandle;
                        });
                    if (block == data->blockRecords.end()
                        || block->xDictHandle != dictionary->handle)
                        return false;
                    return std::any_of(
                        data->dynamicBlockObjects.begin(),
                        data->dynamicBlockObjects.end(),
                        [graphHandle](
                                const DRW_DynamicBlockObject& object) {
                            return object.m_kind
                                    == DRW_DynamicBlockObject::Kind::GripLocationComponent
                                && object.parentHandle == graphHandle;
                        });
                };
            const auto isSelectedAc1021InlineSabHistoryOwner =
                [data](std::uint32_t historyHandle) {
                    if (data->sourceFormat != dx_source_format::DWG
                        || data->sourceVersion != DRW::AC1021
                        || data->acshHistoryObjects.size() != 2u
                        || data->evaluationGraphs.size() != 1u)
                        return false;
                    const DRW_AcShHistoryObject* history = nullptr;
                    const DRW_AcShHistoryObject* torus = nullptr;
                    for (const DRW_AcShHistoryObject& object :
                         data->acshHistoryObjects) {
                        if (object.handle == historyHandle
                            && object.m_recordName == "ACSH_HISTORY_CLASS")
                            history = &object;
                        if (object.m_recordName == "ACSH_TORUS_CLASS")
                            torus = &object;
                    }
                    if (history == nullptr || torus == nullptr
                        || history->m_ownerHandle == 0u
                        || history->parentHandle == 0u
                        || torus->parentHandle != history->m_ownerHandle)
                        return false;
                    const DRW_EvaluationGraph& graph =
                        data->evaluationGraphs.front();
                    if (graph.handle != history->m_ownerHandle
                        || graph.parentHandle != history->handle
                        || graph.m_nodes.size() != 1u || !graph.m_edges.empty()
                        || graph.m_nodes.front().m_expressionHandle
                            != torus->handle)
                        return false;
                    std::size_t modelerMatches = 0u;
                    const auto matchesModeler = [&](const dx_ifaceBlock* block) {
                        if (block == nullptr)
                            return true;
                        for (const DRW_Entity* entity : block->ent) {
                            if (entity == nullptr
                                || entity->eType != DRW::E3DSOLID)
                                continue;
                            const auto* modeler =
                                static_cast<const DRW_ModelerGeometry*>(entity);
                            if (modeler->handle != history->parentHandle)
                                continue;
                            ++modelerMatches;
                            if (modeler->m_historyHandle != history->handle
                                || modeler->m_dwgSourceVersion != DRW::AC1021
                                || modeler->m_modelerVersion != 2u
                                || modeler->m_isEmpty
                                || !modeler->m_hasModelerData
                                || modeler->m_dwgAcisPayload.empty()
                                || modeler->m_payloadRanges.size() != 1u
                                || modeler->hasDataStorageRecord
                                || modeler->hasDataStorageBinaryData()
                                || !modeler->dataStorageData.empty())
                                return false;
                            const DRW_ModelerPayloadRange& range =
                                modeler->m_payloadRanges.front();
                            if (range.m_kind
                                    != DRW_ModelerPayloadRange::Kind::Sab
                                || range.m_section
                                    != DRW_ModelerPayloadRange::Section::Body
                                || range.m_consistency
                                    != DRW_ModelerPayloadRange::Consistency::Exact
                                || range.m_confidence
                                    != DRW_ModelerPayloadRange::Confidence::Marker
                                || range.m_length
                                    != modeler->m_dwgAcisPayload.size()
                                || range.m_bitOffset >= 8u)
                                return false;
                            DRW_SabData sab;
                            return drw_parseSab(
                                    modeler->m_dwgAcisPayload.data(),
                                    modeler->m_dwgAcisPayload.size(), sab)
                                && sab.header.signature == "ACIS BinaryFile"
                                && sab.header.version == 21200;
                        }
                        return true;
                    };
                    if (!matchesModeler(data->mBlock))
                        return false;
                    for (const dx_ifaceBlock* block : data->blocks) {
                        if (block != data->mBlock && !matchesModeler(block))
                            return false;
                    }
                    if (modelerMatches != 1u)
                        return false;
                    return true;
                };
            const auto hasEvaluationGraphOwner = [&hasParent, data,
                &isSelectedDynamicBlockGraphOwner,
                &isSelectedAc1021InlineSabHistoryOwner](
                    std::uint32_t parent) {
                return hasParent(parent)
                    || isSelectedDynamicBlockGraphOwner(parent)
                    || isSelectedAc1021InlineSabHistoryOwner(parent)
                    || (data->hasNamedObjectDictionary
                        && data->namedObjectDictionary.handle != 0
                        && data->namedObjectDictionary.handle != DRW::NoHandle
                        && parent == data->namedObjectDictionary.handle);
            };
            for (const DRW_EvaluationGraph& graph : data->evaluationGraphs) {
                const bool selectedHistory = selectedAcdsHistoryOwners.count(graph.parentHandle) != 0u;
                const bool edgeBudgetAccepted = examineEdge();
                const bool graphOwnerAccepted = hasEvaluationGraphOwner(
                    graph.parentHandle);
                if (!edgeBudgetAccepted
                    || (!selectedHistory && !graphOwnerAccepted)) {
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "EvaluationGraph owner is unresolved or not representable");
                }
                for (const DRW_EvaluationGraphNode& node : graph.m_nodes) {
                    const bool selectedInlineSabExpression =
                        isSelectedAc1021InlineSabHistoryOwner(
                            graph.parentHandle)
                        && !graph.m_nodes.empty()
                        && node.m_expressionHandle
                            == graph.m_nodes.front().m_expressionHandle;
                    if (!examineEdge() || node.m_expressionHandle == 0
                        || node.m_expressionHandle == DRW::NoHandle
                        || (sourceHandles.count(node.m_expressionHandle) == 0
                            && !selectedInlineSabExpression))
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "EvaluationGraph expression target is unresolved or not representable");
                }
            }
        }
        if (visitedCellStyleMaps.size() != cellStyleMaps.size())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "one or more CELLSTYLEMAP records are outside the rooted TABLESTYLE extension-dictionary graph");

        if (includeNamedObjectRoot && visitedMaterials.size() != materials.size())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "MATERIAL records are outside the rooted dictionary graph");
        if (data->sourceFormat == dx_source_format::DWG
            && includeNamedObjectRoot && !materials.empty()) {
            inventoryFamily = "ACAD_MATERIAL dictionary closure";
            const DRW_Dictionary::Entry* rootEntry = nullptr;
            std::size_t rootMatches = 0u;
            for (const DRW_Dictionary::Entry& entry :
                 data->namedObjectDictionary.m_entries) {
                if (layoutSymbolKey(entry.m_name) != "ACAD_MATERIAL")
                    continue;
                rootEntry = &entry;
                ++rootMatches;
            }
            if (rootMatches != 1u || rootEntry == nullptr
                || !validateNamedObjectRootForExport(
                    *data, "ACAD_MATERIAL", true))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DWG MATERIAL requires one unique NOD-owned ACAD_MATERIAL dictionary");
            const auto dictionary = dictionaries.find(rootEntry->m_handle);
            if (dictionary == dictionaries.end()
                || dictionary->second->parentHandle
                    != data->namedObjectDictionary.handle
                || !dictionary->second->hasCompleteDwgEntries()
                || dictionary->second->m_entries.size() != materials.size()
                || std::find(m_extensionDictionaryHandles.begin(),
                             m_extensionDictionaryHandles.end(),
                             rootEntry->m_handle)
                    == m_extensionDictionaryHandles.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "ACAD_MATERIAL dictionary is incomplete, unowned, or does not cover every typed MATERIAL");
            if (data->sourceVersion == DRW::AC1027) {
                const auto source = data->m_standardDwgObjectFrames.find(
                    {data->importGeneration, dictionary->second->handle});
                const char* dictionaryFailure = nullptr;
                if (source == data->m_standardDwgObjectFrames.end())
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "AC1027 default MATERIAL dictionary source frame is missing");
                if (!source->second.payloadMatched
                    || !source->second.sourceProfileBound)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "AC1027 default MATERIAL dictionary source frame is not bound");
                if (!dx_ac1027_material_wire::dictionary(source->second.raw,
                        *dictionary->second, data->namedObjectDictionary.handle,
                        &dictionaryFailure))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        std::string("AC1027 default MATERIAL dictionary profile mismatch: ")
                            + (dictionaryFailure == nullptr
                                ? "unknown reason" : dictionaryFailure));
            }
            std::unordered_set<std::uint32_t> materialTargets;
            std::unordered_set<std::string> materialNames;
            materialTargets.reserve(materials.size());
            materialNames.reserve(materials.size());
            for (const DRW_Dictionary::Entry& entry :
                 dictionary->second->m_entries) {
                const auto material = materials.find(entry.m_handle);
                const std::string key = normalizedObjectName(entry.m_name);
                if (!examineEdge() || key.empty()
                    || material == materials.end()
                    || material->second->parentHandle
                        != dictionary->second->handle
                    || normalizedObjectName(material->second->m_name) != key
                    || !materialTargets.insert(entry.m_handle).second
                    || !materialNames.insert(key).second
                    || std::find(m_extensionMaterialHandles.begin(),
                                 m_extensionMaterialHandles.end(),
                                 entry.m_handle)
                        == m_extensionMaterialHandles.end())
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "ACAD_MATERIAL entry does not uniquely bind a closed typed MATERIAL name and owner");
            }
            if ((data->sourceVersion == DRW::AC1027
                    && (materials.size() != 3u
                        || materialNames != std::unordered_set<std::string>{"BYBLOCK", "BYLAYER", "GLOBAL"}))
                || materialTargets.size() != materials.size()
                || m_extensionMaterialHandles.size() != materials.size())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "ACAD_MATERIAL dictionary does not cover each typed MATERIAL exactly once");
        }
        if ((data->sourceFormat == dx_source_format::DWG
                && !dbColors.empty())
            || (data->sourceFormat == dx_source_format::DXF
                && !dbColors.empty())) {
            inventoryFamily = "ACAD_COLOR dictionary closure";
            if ((data->sourceFormat == dx_source_format::DWG
                    && data->sourceVersion != DRW::AC1021)
                || dbColors.size() != 1u
                || !includeNamedObjectRoot
                || visitedDbColors.size() != dbColors.size()
                || (data->sourceFormat == dx_source_format::DWG
                    && m_extensionDbColorHandles.size() != dbColors.size())
                || (data->sourceFormat == dx_source_format::DXF
                    && m_extensionDbColorHandles.size() != dbColors.size()))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    data->sourceFormat == dx_source_format::DWG
                        ? "DBCOLOR remains outside the independent producer source profile; only the bounded one-record AC1021 profile is admitted"
                        : "DXF ACAD_COLOR graph is not a complete one-record rooted profile");
            const DRW_Dictionary::Entry* rootEntry = nullptr;
            std::size_t rootMatches = 0u;
            for (const DRW_Dictionary::Entry& entry :
                 data->namedObjectDictionary.m_entries) {
                if (layoutSymbolKey(entry.m_name) != "ACAD_COLOR")
                    continue;
                rootEntry = &entry;
                ++rootMatches;
            }
            if (rootMatches != 1u || rootEntry == nullptr
                || !validateNamedObjectRootForExport(
                    *data, "ACAD_COLOR", true))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DBCOLOR requires one unique NOD-owned ACAD_COLOR dictionary");
            const auto dictionary = dictionaries.find(rootEntry->m_handle);
            if (dictionary == dictionaries.end()
                || dictionary->second->parentHandle
                    != data->namedObjectDictionary.handle
                || !dictionary->second->hasCompleteDwgEntries()
                || dictionary->second->m_entries.size() != dbColors.size()
                || std::find(m_extensionDictionaryHandles.begin(),
                    m_extensionDictionaryHandles.end(), rootEntry->m_handle)
                    == m_extensionDictionaryHandles.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "ACAD_COLOR dictionary is incomplete or does not cover the selected DBCOLOR");
            std::unordered_set<std::uint32_t> colorTargets;
            for (const DRW_Dictionary::Entry& entry :
                 dictionary->second->m_entries) {
                const auto color = dbColors.find(entry.m_handle);
                if (!examineEdge() || color == dbColors.end()
                    || entry.m_name != color->second->bookName + "$"
                        + color->second->name
                    || color->second->parentHandle != dictionary->second->handle
                    || (data->sourceFormat == dx_source_format::DWG
                        ? color->second->reactorCount() != 1u
                        : !color->second->reactorHandles.empty()
                            && color->second->reactorHandles
                                != std::vector<std::uint32_t>{
                                    dictionary->second->handle})
                    || (data->sourceFormat == dx_source_format::DWG
                        && color->second->reactorHandles
                            != std::vector<std::uint32_t>{
                                dictionary->second->handle})
                    || !colorTargets.insert(entry.m_handle).second
                    || visitedDbColors.count(entry.m_handle) != 1u
                    || (data->sourceFormat == dx_source_format::DWG
                        && std::find(m_extensionDbColorHandles.begin(),
                            m_extensionDbColorHandles.end(), entry.m_handle)
                            == m_extensionDbColorHandles.end())
                    || (data->sourceFormat == dx_source_format::DXF
                        && std::find(m_extensionDbColorHandles.begin(),
                            m_extensionDbColorHandles.end(), entry.m_handle)
                            == m_extensionDbColorHandles.end()))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "ACAD_COLOR entry does not uniquely bind the book/name key to its owned DBCOLOR");
            }
            if (colorTargets.size() != dbColors.size())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "ACAD_COLOR dictionary does not cover every selected DBCOLOR");
        }
        inventoryFamily = "TABLECONTENT base-style ID references";
        std::unordered_map<std::uint32_t,
                           std::unordered_map<std::int32_t, std::size_t>>
            cellStyleIdCountsByTableStyle;
        for (const auto& item : cellStyleMaps) {
            if (!examineEdge())
                return false;
            const DRW_CellStyleMap& map = *item.second;
            if (visitedCellStyleMaps.count(map.handle) != 1u)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "TABLECONTENT style census encountered an unrooted CELLSTYLEMAP");
            const auto owners = tableStyleExtensionOwners.find(
                map.parentHandle);
            if (owners == tableStyleExtensionOwners.end()
                || owners->second.size() != 1u)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "CELLSTYLEMAP does not identify one TABLESTYLE owner for TABLECONTENT resolution");
            const std::uint32_t tableStyleHandle =
                owners->second.front()->handle;
            auto& styleIdCounts =
                cellStyleIdCountsByTableStyle[tableStyleHandle];
            for (const DRW_TableStyleCellStyle& style : map.m_cellStyles) {
                if (!examineEdge())
                    return false;
                if (!tableContentStyleIdValid(data->sourceVersion,
                                              style.m_id))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "CELLSTYLEMAP contains a base-style ID outside the source version domain");
                ++styleIdCounts[style.m_id];
            }
        }

        const auto resolveTableContentStyleId = [data,
                &visitedTableStyles, &tableStyles,
                &cellStyleIdCountsByTableStyle, &examineEdge, &reject](
                std::uint32_t tableStyleHandle, std::int32_t styleId,
                bool standaloneTableContent) {
            if (!examineEdge())
                return false;
            if (!tableContentStyleIdValid(data->sourceVersion, styleId))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "TABLECONTENT base-style ID is outside the source version domain");
            if (styleId == 0)
                return true;
            const auto tableStyle = tableStyles.find(tableStyleHandle);
            if (tableStyleHandle == 0u || tableStyleHandle == DRW::NoHandle
                || tableStyle == tableStyles.end()
                || visitedTableStyles.count(tableStyleHandle) != 1u)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "TABLECONTENT base-style reference has no uniquely rooted TABLESTYLE");
            if (styleId < 101
                && !(standaloneTableContent && styleId == 4))
                return true;
            const auto tableStyleIds =
                cellStyleIdCountsByTableStyle.find(tableStyleHandle);
            if (tableStyleIds == cellStyleIdCountsByTableStyle.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "custom TABLECONTENT base-style ID has no CELLSTYLEMAP under its TABLESTYLE");
            const auto matches = tableStyleIds->second.find(styleId);
            if (matches == tableStyleIds->second.end()
                || matches->second != 1u)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "custom TABLECONTENT base-style ID is missing or ambiguous in its TABLESTYLE CELLSTYLEMAP");
            return true;
        };
        for (const DRW_Table& table : data->tables) {
            if (!table.m_hasSemanticContent
                || !table.m_semanticContentComplete)
                continue;
            if (!examineSourceRecord())
                return false;
            const bool hasStyleReference =
                table.m_tableStyleHandle != 0u
                || table.m_content.m_tableStyleHandle != 0u;
            if (table.m_tableStyleHandle != table.m_content.m_tableStyleHandle
                || (hasStyleReference
                    && (table.m_tableStyleHandle == 0u
                        || table.m_tableStyleHandle == DRW::NoHandle)))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "TABLECONTENT and ACAD_TABLE disagree on the TABLESTYLE handle");
            for (const DRW_TableColumn& column : table.m_content.m_columns) {
                if (!resolveTableContentStyleId(
                        table.m_tableStyleHandle, column.m_styleId, false))
                    return false;
            }
            for (const DRW_TableRow& row : table.m_content.m_rows) {
                if (!resolveTableContentStyleId(
                        table.m_tableStyleHandle, row.m_styleId, false))
                    return false;
                for (const DRW_TableCell& cell : row.m_cells) {
                    if (!resolveTableContentStyleId(
                            table.m_tableStyleHandle, cell.m_styleId, false))
                        return false;
                }
            }
        }
        for (const DRW_TableContentObject& content : data->tableContents) {
            const std::uint32_t tableStyleHandle =
                content.m_content.m_tableStyleHandle;
            for (const DRW_TableColumn& column :
                 content.m_content.m_columns) {
                if (!resolveTableContentStyleId(
                        tableStyleHandle, column.m_styleId, true))
                    return false;
            }
            for (const DRW_TableRow& row : content.m_content.m_rows) {
                if (!resolveTableContentStyleId(
                        tableStyleHandle, row.m_styleId, true))
                    return false;
                for (const DRW_TableCell& cell : row.m_cells) {
                    if (!resolveTableContentStyleId(
                            tableStyleHandle, cell.m_styleId, true))
                        return false;
                }
            }
        }
        m_extensionTableStyleBaseIds.clear();
        for (const auto& tableStyleItem : cellStyleIdCountsByTableStyle) {
            for (const auto& styleIdItem : tableStyleItem.second) {
                if (styleIdItem.second == 1u)
                    m_extensionTableStyleBaseIds.emplace_back(
                        tableStyleItem.first, styleIdItem.first);
            }
        }
        if (!m_extensionMaterialHandles.empty()) {
            if (data->sourceFormat != dx_source_format::DWG
                || m_extensionMaterialHandles.size() > data->materials.size())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "selected DWG MATERIAL set is outside the source inventory");
            m_extensionMaterialSources.reserve(
                m_extensionMaterialHandles.size());
            for (const std::uint32_t handle : m_extensionMaterialHandles) {
                const auto material = materials.find(handle);
                std::size_t retainedBytes = 0u;
                if (material == materials.end()
                    || !estimateMaterialTypedBytes(*material->second,
                                                   retainedBytes)
                    || m_extensionMaterialSourceBytes
                        > DRW::kMaxDxfBinaryPayloadBytes
                    || retainedBytes > DRW::kMaxDxfBinaryPayloadBytes
                        - m_extensionMaterialSourceBytes)
                    return reject(ExtensionGraphFailure::SourceRecordLimit,
                        "DWG MATERIAL source snapshot exceeds its bounded retention budget");
                m_extensionMaterialSourceBytes += retainedBytes;
                m_extensionMaterialSources.push_back(*material->second);
            }
            if (m_extensionMaterialSources.size()
                != m_extensionMaterialHandles.size())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DWG MATERIAL source snapshot is incomplete");
            std::unordered_set<std::uint32_t> materialDictionaryHandles;
            materialDictionaryHandles.reserve(
                2u * m_extensionMaterialSources.size());
            for (const DRW_Material& material :
                 m_extensionMaterialSources) {
                if (material.parentHandle
                    > (std::numeric_limits<std::uint32_t>::max)())
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "DWG MATERIAL dictionary owner exceeds the handle domain");
                for (const std::uint32_t dictionaryHandle : {
                         static_cast<std::uint32_t>(material.parentHandle),
                         material.xDictHandle}) {
                    if (dictionaryHandle == 0u
                        || dictionaryHandle == DRW::NoHandle
                        || !materialDictionaryHandles.insert(
                            dictionaryHandle).second)
                        continue;
                    const auto dictionary = dictionaries.find(
                        dictionaryHandle);
                    std::size_t retainedBytes = 0u;
                    std::size_t itemCount = 0u;
                    if (dictionary == dictionaries.end()
                        || !dictionary->second->hasCompleteDwgEntries()
                        || !estimateDictionaryTypedBytes(
                            *dictionary->second, retainedBytes, itemCount)
                        || m_extensionMaterialSourceBytes
                            > DRW::kMaxDxfBinaryPayloadBytes
                        || retainedBytes
                            > DRW::kMaxDxfBinaryPayloadBytes
                                - m_extensionMaterialSourceBytes)
                        return reject(ExtensionGraphFailure::SourceRecordLimit,
                            "DWG MATERIAL owner dictionary snapshot is missing or exceeds its bounded retention budget");
                    m_extensionMaterialSourceBytes += retainedBytes;
                    m_extensionMaterialDictionaryHandles.push_back(
                        dictionaryHandle);
                    m_extensionMaterialDictionaries.push_back(
                        *dictionary->second);
                }
            }
            m_extensionMaterialSourceOwner = data;
            m_extensionMaterialSourceVersion = data->sourceVersion;
            m_extensionMaterialSourceGeneration = data->importGeneration;
        }
        // Keep immutable source/output bindings only for independently
        // witnessed physical TABLESTYLE profiles. AC1018 and AC1021 are
        // limited to exact legacy Standard row profiles; AC1024 retains its
        // separately witnessed R24 gate.
        if (data->sourceFormat == dx_source_format::DWG
            && (data->sourceVersion == DRW::AC1018
                || data->sourceVersion == DRW::AC1021
                || data->sourceVersion == DRW::AC1024)
            && data->dwgReadOutcome.attempted
            && !m_extensionTableStyleHandles.empty()) {
            if (requiresAc1024AerialDwgTableStyleProof(*data)
                && !hasQualifiedAc1024AerialDwgTableStyle(*data))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "AC1024 TABLESTYLE requires the original source frames, class and STYLE target");
            try {
                const DRW_Dictionary::Entry* rootEntry = nullptr;
                std::size_t rootMatches = 0u;
                for (const DRW_Dictionary::Entry& entry :
                     data->namedObjectDictionary.m_entries) {
                    if (layoutSymbolKey(entry.m_name)
                        != "ACAD_TABLESTYLE")
                        continue;
                    rootEntry = &entry;
                    ++rootMatches;
                }
                const auto dictionary = rootEntry != nullptr
                    ? dictionaries.find(rootEntry->m_handle)
                    : dictionaries.end();
                if (rootMatches == 1u && rootEntry != nullptr
                    && dictionary != dictionaries.end()
                    && dictionary->second->parentHandle
                        == data->namedObjectDictionary.handle
                    && dictionary->second->hasCompleteDwgEntries()) {
                    for (const std::uint32_t handle :
                         m_extensionTableStyleHandles) {
                        const auto frame =
                            data->m_opaqueDwgSourceFrames.find(
                                {data->importGeneration, handle});
                        const auto style = tableStyles.find(handle);
                        bool exactLegacyRows =
                            data->sourceVersion != DRW::AC1018;
                        if (data->sourceVersion == DRW::AC1018
                            && style != tableStyles.end()) {
                            const DRW_TableStyle& candidate =
                                *style->second;
                            const std::uint32_t legacyTextStyleHandle =
                                candidate.m_rowStyles.empty() ? 0u
                                    : candidate.m_rowStyles.front()
                                        .m_textStyleHandle;
                            exactLegacyRows = candidate.m_name == "Standard"
                                && candidate.m_flowDirection == 0
                                && candidate.m_flags == 0
                                && candidate.m_horizontalCellMargin == 0.06
                                && candidate.m_verticalCellMargin == 0.06
                                && !candidate.m_titleSuppressed
                                && !candidate.m_headerSuppressed
                                && !candidate.m_r24PrefixPresent
                                && candidate.m_rowStyles.size() == 3u
                                && candidate.m_cellStyles.empty()
                                && !candidate.m_tableCellStyle.m_hasData
                                && candidate.m_tableCellStyle.m_id == 0
                                && candidate.m_tableCellStyle.m_styleClass == 0
                                && candidate.m_tableCellStyle.m_name.empty()
                                && candidate.m_tableCellStyle.m_borders.empty()
                                && legacyTextStyleHandle != 0u
                                && legacyTextStyleHandle != DRW::NoHandle
                                && std::count_if(
                                    data->textStyles.begin(),
                                    data->textStyles.end(),
                                    [legacyTextStyleHandle](
                                            const DRW_Textstyle& textStyle) {
                                        return textStyle.handle
                                            == legacyTextStyleHandle;
                                    }) == 1;
                            constexpr double rowHeights[]{
                                0.18, 0.25, 0.18};
                            constexpr int rowAlignments[]{2, 5, 5};
                            for (std::size_t rowIndex = 0u;
                                 exactLegacyRows && rowIndex < 3u;
                                 ++rowIndex) {
                                const DRW_TableStyleRowStyle& row =
                                    candidate.m_rowStyles[rowIndex];
                                exactLegacyRows =
                                    row.m_textStyleHandle
                                        == legacyTextStyleHandle
                                    && row.m_textHeight
                                        == rowHeights[rowIndex]
                                    && row.m_textAlignment
                                        == rowAlignments[rowIndex]
                                    && row.m_textColor == 0
                                    && row.m_textColorCmc.m_method == 0xC1u
                                    && row.m_fillColor == 7
                                    && row.m_fillColorCmc.m_method == 0xC3u
                                    && !row.m_hasBackgroundColor
                                    && row.m_valueDataType == 0
                                    && row.m_valueUnitType == 0
                                    && row.m_valueFormatString.empty()
                                    && row.m_borders.size() == 6u;
                                for (std::size_t borderIndex = 0u;
                                     exactLegacyRows
                                        && borderIndex < row.m_borders.size();
                                     ++borderIndex) {
                                    const DRW_TableStyleBorder& border =
                                        row.m_borders[borderIndex];
                                    exactLegacyRows =
                                        border.m_edgeFlags
                                            == static_cast<int>(
                                                1u << borderIndex)
                                        && border.m_lineWeight == -2
                                        && border.m_visible == 1
                                        && border.m_color == 0
                                        && border.m_colorCmc.m_method == 0xC1u
                                        && border.m_propertyOverrideFlags == 0
                                        && border.m_borderType == 0
                                        && border.m_lineTypeHandle == 0u
                                        && border.m_doubleLineSpacing == 0.0;
                                }
                            }
                        }
                        if (data->sourceVersion == DRW::AC1021
                            && style != tableStyles.end()) {
                            const DRW_TableStyle& candidate =
                                *style->second;
                            const auto extension =
                                dictionaries.find(candidate.xDictHandle);
                            const DRW_CellStyleMap* witnessedMap = nullptr;
                            const auto mapIt = cellStyleMaps.find(0x3C3F7u);
                            const auto mapFrame =
                                data->m_opaqueDwgSourceFrames.find(
                                    {data->importGeneration, 0x3C3F7u});
                            const dx_data::StandardDwgFrameKey mapFrameKey{
                                data->importGeneration, 0x3C3F7u};
                            const bool exactChildrenRoomGraph =
                                handle == 0x7Fu
                                && dictionary->second->handle == 0x7Eu
                                && candidate.xDictHandle == 0x162u
                                && extension != dictionaries.end()
                                && extension->second->parentHandle == handle
                                && extension->second->hasCompleteDwgEntries()
                                && extension->second->m_entries.size() == 1u
                                && mapIt != cellStyleMaps.end()
                                && mapIt->second->handle == 0x3C3F7u
                                && mapIt->second->parentHandle
                                    == extension->second->handle
                                && mapIt->second->reactorHandles.size() == 1u
                                && mapIt->second->reactorHandles.front()
                                    == extension->second->handle
                                && mapFrame
                                    != data->m_opaqueDwgSourceFrames.end()
                                && mapFrame->second.m_handle == 0x3C3F7u
                                && mapFrame->second.m_version == DRW::AC1021
                                && mapFrame->second.m_isCustomClass
                                && mapFrame->second.m_typedPayloadValidated
                                && mapFrame->second.m_className
                                    == "AcDbCellStyleMap"
                                && asciiIdentifierEquals(
                                    mapFrame->second.m_recordName,
                                    "CELLSTYLEMAP")
                                && data->m_opaqueDwgSourceFrameIdentities
                                    .count(mapFrameKey) == 1u
                                && std::count_if(
                                    data->textStyles.begin(),
                                    data->textStyles.end(),
                                    [](const DRW_Textstyle& textStyle) {
                                        return textStyle.handle == 0x11u;
                                    }) == 1
                                && linetypeHandles.count(0x14u) == 1u
                                && std::count_if(
                                    extension->second->m_entries.begin(),
                                    extension->second->m_entries.end(),
                                    [&mapIt](const DRW_Dictionary::Entry& entry) {
                                        return entry.m_name
                                                == "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP"
                                            && entry.m_handle
                                                == mapIt->second->handle;
                                    }) == 1u
                                && mapIt->second->m_cellStyles.size() == 3u;
                            if (exactChildrenRoomGraph)
                                witnessedMap = mapIt->second;
                            bool exactChildrenRoomCells =
                                exactChildrenRoomGraph;
                            constexpr char cellNames[][8]{
                                "_TITLE", "_HEADER", "_DATA"};
                            constexpr int cellClasses[]{1, 1, 2};
                            constexpr int cellAlignments[]{5, 5, 2};
                            constexpr double cellHeights[]{6.0, 4.5, 4.5};
                            for (std::size_t cellIndex = 0u;
                                 exactChildrenRoomCells
                                     && cellIndex < 3u; ++cellIndex) {
                                const DRW_TableStyleCellStyle& cell =
                                    witnessedMap->m_cellStyles[cellIndex];
                                const DRW_TableStyleContentFormat& format =
                                    cell.m_contentFormat;
                                exactChildrenRoomCells =
                                    cell.m_id
                                        == static_cast<int>(cellIndex + 1u)
                                    && cell.m_styleClass
                                        == cellClasses[cellIndex]
                                    && cell.m_name == cellNames[cellIndex]
                                    && cell.m_type == 5
                                    && cell.m_hasData
                                    && cell.m_propertyOverrideFlags == 0u
                                    && cell.m_mergeFlags
                                        == (cellIndex == 0u ? 0x8000u : 0u)
                                    && cell.m_backgroundColor == 256
                                    && cell.m_backgroundColorCmc.m_method
                                        == 0xC8u
                                    && cell.m_contentLayout == 1
                                    && cell.m_marginOverrideFlags == 1u
                                    && cell.m_verticalMargin == 1.5
                                    && cell.m_horizontalMargin == 1.5
                                    && cell.m_bottomMargin == 1.5
                                    && cell.m_rightMargin == 1.5
                                    && format.m_textStyleHandle == 0x11u
                                    && format.m_textHeight
                                        == cellHeights[cellIndex]
                                    && format.m_cellAlignment
                                        == cellAlignments[cellIndex]
                                    && cell.m_borders.size() == 6u;
                                for (std::size_t borderIndex = 0u;
                                     exactChildrenRoomCells
                                         && borderIndex < 6u; ++borderIndex) {
                                    const DRW_TableStyleBorder& border =
                                        cell.m_borders[borderIndex];
                                    exactChildrenRoomCells =
                                        border.m_edgeFlags
                                            == static_cast<int>(
                                                1u << borderIndex)
                                        && border.m_propertyOverrideFlags == 0u
                                        && border.m_borderType == 1
                                        && border.m_lineWeight == -2
                                        && border.m_visible == 0
                                        && border.m_lineTypeHandle == 0x14u
                                        && border.m_doubleLineSpacing == 1.125;
                                }
                            }
                            const std::uint32_t legacyTextStyleHandle =
                                candidate.m_rowStyles.empty() ? 0u
                                    : candidate.m_rowStyles.front()
                                        .m_textStyleHandle;
                            const auto defaultCmc = [](
                                    const DRW_TableStyleCmcColor& cmc,
                                    std::uint8_t method) {
                                return cmc.m_rgb == -1 && cmc.m_name.empty()
                                    && cmc.m_bookName.empty()
                                    && cmc.m_method == method
                                    && cmc.m_flags == 0u
                                    && cmc.m_reservedIndex == 0u;
                            };
                            const bool childRoomTableMargins =
                                exactChildrenRoomGraph
                                && candidate.m_horizontalCellMargin == 1.5
                                && candidate.m_verticalCellMargin == 1.5;
                            exactLegacyRows = candidate.m_name == "Standard"
                                && candidate.m_flowDirection == 0
                                && candidate.m_flags == 0
                                && (childRoomTableMargins
                                    || (candidate.m_horizontalCellMargin == 0.06
                                        && candidate.m_verticalCellMargin == 0.06))
                                && !candidate.m_titleSuppressed
                                && !candidate.m_headerSuppressed
                                && !candidate.m_r24PrefixPresent
                                && candidate.m_rowStyles.size() == 3u
                                && candidate.m_cellStyles.empty()
                                && !candidate.m_tableCellStyle.m_hasData
                                && candidate.m_tableCellStyle.m_id == 0
                                && candidate.m_tableCellStyle.m_styleClass == 0
                                && candidate.m_tableCellStyle.m_name.empty()
                                && candidate.m_tableCellStyle.m_borders.empty()
                                && legacyTextStyleHandle != 0u
                                && legacyTextStyleHandle != DRW::NoHandle
                                && std::count_if(
                                    data->textStyles.begin(),
                                    data->textStyles.end(),
                                    [legacyTextStyleHandle](
                                            const DRW_Textstyle& textStyle) {
                                        return textStyle.handle
                                            == legacyTextStyleHandle;
                                    }) == 1;
                            constexpr double defaultRowHeights[]{
                                0.18, 0.25, 0.18};
                            constexpr double childRoomRowHeights[]{
                                4.5, 6.0, 4.5};
                            constexpr int rowAlignments[]{2, 5, 5};
                            for (std::size_t rowIndex = 0u;
                                 exactLegacyRows && rowIndex < 3u;
                                 ++rowIndex) {
                                const DRW_TableStyleRowStyle& row =
                                    candidate.m_rowStyles[rowIndex];
                                const double expectedHeight =
                                    exactChildrenRoomGraph
                                        ? childRoomRowHeights[rowIndex]
                                        : defaultRowHeights[rowIndex];
                                exactLegacyRows =
                                    row.m_textStyleHandle
                                        == legacyTextStyleHandle
                                    && row.m_textHeight
                                        == expectedHeight
                                    && row.m_textAlignment
                                        == rowAlignments[rowIndex]
                                    && row.m_textColor == 0
                                    && defaultCmc(row.m_textColorCmc, 0xC1u)
                                    && row.m_fillColor == 7
                                    && defaultCmc(row.m_fillColorCmc, 0xC3u)
                                    && !row.m_hasBackgroundColor
                                    && row.m_valueDataType == 512
                                    && row.m_valueUnitType == 0
                                    && row.m_valueFormatString.empty()
                                    && row.m_borders.size() == 6u;
                                for (std::size_t borderIndex = 0u;
                                     exactLegacyRows
                                        && borderIndex < row.m_borders.size();
                                     ++borderIndex) {
                                    const DRW_TableStyleBorder& border =
                                        row.m_borders[borderIndex];
                                    exactLegacyRows =
                                        border.m_edgeFlags
                                            == static_cast<int>(
                                                1u << borderIndex)
                                        && border.m_lineWeight == -2
                                        && border.m_visible == 1
                                        && border.m_color == 0
                                        && defaultCmc(
                                            border.m_colorCmc, 0xC1u)
                                        && border.m_propertyOverrideFlags == 0
                                        && border.m_borderType == 0
                                        && border.m_lineTypeHandle == 0u
                                        && border.m_doubleLineSpacing == 0.0;
                                }
                            }
                            exactLegacyRows = exactLegacyRows
                                && (!exactChildrenRoomGraph
                                    || exactChildrenRoomCells);
                        }
                        if (frame == data->m_opaqueDwgSourceFrames.end()
                            || frame->second.m_handle != handle
                            || frame->second.m_version
                                != data->sourceVersion
                            || !frame->second.m_isCustomClass
                            || !frame->second.m_typedPayloadValidated
                            || frame->second.m_className != "AcDbTableStyle"
                            || !asciiIdentifierEquals(
                                frame->second.m_recordName, "TABLESTYLE")
                            || style == tableStyles.end()
                            || style->second->m_name != "Standard"
                            || style->second->parentHandle
                                != dictionary->second->handle
                            || (data->sourceVersion == DRW::AC1024
                                && !style->second->m_r24PrefixPresent)
                            || !exactLegacyRows)
                            continue;
                        const std::size_t keyMatches =
                            static_cast<std::size_t>(std::count_if(
                                dictionary->second->m_entries.begin(),
                                dictionary->second->m_entries.end(),
                                [handle](
                                    const DRW_Dictionary::Entry& entry) {
                                    return entry.m_handle == handle
                                        && entry.m_name == "Standard";
                                }));
                        if (keyMatches != 1u
                            || !m_dwgTableStyleOutputSources.emplace(
                                handle, *style->second).second) {
                            m_dwgTableStyleOutputSources.clear();
                            m_dwgTableStyleCellMapDictionarySources.clear();
                            m_dwgTableStyleCellMapSources.clear();
                            break;
                        }
                        if (data->sourceVersion == DRW::AC1021
                            && handle == 0x7Fu
                            && style->second->xDictHandle == 0x162u
                            && cellStyleMaps.count(0x3C3F7u) == 1u) {
                            const auto extension = dictionaries.find(
                                style->second->xDictHandle);
                            const auto map = cellStyleMaps.find(0x3C3F7u);
                            if (extension == dictionaries.end()
                                || map == cellStyleMaps.end()
                                || !m_dwgTableStyleCellMapDictionarySources
                                    .emplace(extension->first,
                                        *extension->second).second
                                || !m_dwgTableStyleCellMapSources.emplace(
                                    map->first, *map->second).second) {
                                m_dwgTableStyleOutputSources.clear();
                                m_dwgTableStyleCellMapDictionarySources.clear();
                                m_dwgTableStyleCellMapSources.clear();
                                break;
                            }
                        }
                    }
                    if (!m_dwgTableStyleOutputSources.empty()) {
                        m_dwgTableStyleDictionarySources.emplace(
                            dictionary->first, *dictionary->second);
                        m_dwgTableStyleNamedObjectDictionarySource =
                            data->namedObjectDictionary;
                        m_dwgTableStyleRootSourceCaptured = true;
                        m_dwgTableStyleOutputSourceOwner = data;
                        m_dwgTableStyleOutputSourceVersion =
                            data->sourceVersion;
                        m_dwgTableStyleOutputSourceGeneration =
                            data->importGeneration;
                    }
                }
            } catch (...) {
                m_dwgTableStyleOutputSources.clear();
                m_dwgTableStyleDictionarySources.clear();
                m_dwgTableStyleCellMapDictionarySources.clear();
                m_dwgTableStyleCellMapSources.clear();
                m_dwgTableStyleNamedObjectDictionarySource =
                    DRW_Dictionary{};
                m_dwgTableStyleRootSourceCaptured = false;
                m_dwgTableStyleOutputSourceOwner = nullptr;
                m_dwgTableStyleOutputSourceVersion = DRW::UNKNOWNV;
                m_dwgTableStyleOutputSourceGeneration = 0u;
            }
            if (requiresAc1024AerialDwgTableStyleProof(*data)
                && m_dwgTableStyleOutputSources.count(0x87u) != 1u)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "AC1024 TABLESTYLE source snapshot is incomplete");
        }
        // Freeze the exact AC1021 ModelDocViewStyle source profile whose
        // NOD, nested dictionaries, extension dictionaries, and XRECORD
        // children are proven by the physical selected-output receipt.
        if (data->sourceFormat == dx_source_format::DWG
            && data->sourceVersion == DRW::AC1021
            && data->hasNamedObjectDictionary
            && data->namedObjectDictionary.handle == 0xCu
            && data->detailViewStyles.size() == 2u
            && data->sectionViewStyles.size() == 2u
            && data->hasSingleSuccessfulModelDocViewStyleImport()
            && data->hasClosedModelDocViewStyleResourceReferences()) {
            const auto findDictionary = [&dictionaries](std::uint32_t handle)
                    -> const DRW_Dictionary* {
                const auto found = dictionaries.find(handle);
                return found == dictionaries.end() ? nullptr : found->second;
            };
            const auto findXrecord = [&xrecords](std::uint32_t handle)
                    -> const DRW_XRecord* {
                const auto found = xrecords.find(handle);
                return found == xrecords.end() ? nullptr : found->second;
            };
            const auto rootEdge = [data](const char* name,
                                          std::uint32_t target) {
                return std::count_if(
                    data->namedObjectDictionary.m_entries.begin(),
                    data->namedObjectDictionary.m_entries.end(),
                    [name, target](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == name
                            && entry.m_handle == target;
                    }) == 1;
            };
            const auto dictionaryProfile = [data](
                    const DRW_Dictionary* dictionary, std::uint32_t handle,
                    std::uint32_t first, std::uint32_t second) {
                return dictionary != nullptr
                    && dictionary->handle == handle
                    && dictionary->parentHandle
                        == data->namedObjectDictionary.handle
                    && dictionary->reactorHandles
                        == std::vector<std::uint32_t>{
                            data->namedObjectDictionary.handle}
                    && dictionary->m_entries.size() == 2u
                    && dictionary->m_entries[0].m_name == "Imperial24"
                    && dictionary->m_entries[0].m_handle == first
                    && dictionary->m_entries[1].m_name == "Metric50"
                    && dictionary->m_entries[1].m_handle == second
                    && dictionary->hasCompleteDwgEntries();
            };
            const auto styleFrame = [data](std::uint32_t handle, int type,
                    const char* className, std::uint32_t owner) {
                const auto frame = data->m_opaqueDwgSourceFrames.find(
                    {data->importGeneration, handle});
                return frame != data->m_opaqueDwgSourceFrames.end()
                    && frame->second.m_handle == handle
                    && frame->second.m_version == DRW::AC1021
                    && frame->second.m_objectType == type
                    && frame->second.m_className == className
                    && frame->second.m_recordName
                        == (type == 516 ? "ACDBDETAILVIEWSTYLE"
                                        : "ACDBSECTIONVIEWSTYLE")
                    && frame->second.m_parentHandle == owner
                    && frame->second.m_isCustomClass
                    && frame->second.m_commonHandleDataValidated
                    && drwDwgCommonLinkEvidenceValidated(
                        frame->second.m_commonLinkEvidence);
            };
            const auto addStyleExtension = [&](std::uint32_t styleHandle,
                    std::uint32_t extensionHandle,
                    std::map<std::uint32_t, DRW_Dictionary>& dictionariesOut,
                    std::map<std::uint32_t, DRW_XRecord>& xrecordsOut) {
                const DRW_Dictionary* dictionary =
                    findDictionary(extensionHandle);
                if (dictionary == nullptr
                    || dictionary->handle != extensionHandle
                    || dictionary->parentHandle != styleHandle
                    || dictionary->m_entries.size() != 1u
                    || dictionary->m_entries.front().m_name
                        != "ACAD_XREC_ROUNDTRIP"
                    || !dictionary->hasCompleteDwgEntries())
                    return false;
                const std::uint32_t xrecordHandle =
                    dictionary->m_entries.front().m_handle;
                const DRW_XRecord* xrecord = findXrecord(xrecordHandle);
                if (xrecord == nullptr || xrecord->handle != xrecordHandle
                    || xrecord->parentHandle != extensionHandle
                    || xrecord->reactorHandles
                        != std::vector<std::uint32_t>{extensionHandle})
                    return false;
                return dictionariesOut.emplace(
                            extensionHandle, *dictionary).second
                    && xrecordsOut.emplace(xrecordHandle, *xrecord).second;
            };
            bool profile = rootEdge("ACAD_DETAILVIEWSTYLE", 0x21Bu)
                && rootEdge("ACAD_SECTIONVIEWSTYLE", 0x219u)
                && dictionaryProfile(findDictionary(0x21Bu), 0x21Bu,
                                     0x18082u, 0x21Cu)
                && dictionaryProfile(findDictionary(0x219u), 0x219u,
                                     0x18081u, 0x21Au);
            std::map<std::uint32_t, DRW_Dictionary> extDictionaries;
            std::map<std::uint32_t, DRW_XRecord> extXrecords;
            for (const std::uint32_t handle : {0x18082u, 0x21Cu}) {
                const auto style = detailViewStyles.find(handle);
                const std::uint32_t expectedExtension =
                    handle == 0x18082u ? 246841u : 246835u;
                const bool foundStyle = style != detailViewStyles.end();
                const bool validFrame = foundStyle
                    && styleFrame(handle, 516, "AcDbDetailViewStyle", 0x21Bu);
                const bool validExtension = foundStyle
                    && addStyleExtension(handle, style->second->xDictHandle,
                                         extDictionaries, extXrecords);
                profile = profile && style != detailViewStyles.end()
                    && style->second->parentHandle == 0x21Bu
                    && style->second->xDictHandle == expectedExtension
                    && style->second->m_arrowSymbolHandle == 0u
                    && validFrame && validExtension;
                if (profile)
                    m_dwgDetailViewStyleOutputSources.emplace(
                        handle, *style->second);
            }
            for (const std::uint32_t handle : {0x18081u, 0x21Au}) {
                const auto style = sectionViewStyles.find(handle);
                const std::uint32_t expectedExtension =
                    handle == 0x18081u ? 246839u : 246833u;
                const bool foundStyle = style != sectionViewStyles.end();
                const bool validFrame = foundStyle
                    && styleFrame(handle, 515, "AcDbSectionViewStyle", 0x219u);
                const bool validExtension = foundStyle
                    && addStyleExtension(handle, style->second->xDictHandle,
                                         extDictionaries, extXrecords);
                profile = profile && style != sectionViewStyles.end()
                    && style->second->parentHandle == 0x219u
                    && style->second->xDictHandle == expectedExtension
                    && style->second->m_arrowStartSymbolHandle == 0u
                    && style->second->m_arrowEndSymbolHandle == 0u
                    && validFrame && validExtension;
                if (profile)
                    m_dwgSectionViewStyleOutputSources.emplace(
                        handle, *style->second);
            }
            if (profile && m_dwgDetailViewStyleOutputSources.size() == 2u
                && m_dwgSectionViewStyleOutputSources.size() == 2u
                && extDictionaries.size() == 4u && extXrecords.size() == 4u) {
                m_dwgModelDocViewStyleDictionarySources.emplace(
                    0x21Bu, *findDictionary(0x21Bu));
                m_dwgModelDocViewStyleDictionarySources.emplace(
                    0x219u, *findDictionary(0x219u));
                m_dwgModelDocViewStyleDictionarySources.insert(
                    extDictionaries.begin(), extDictionaries.end());
                m_dwgModelDocViewStyleXRecordSources = std::move(extXrecords);
                m_dwgModelDocViewStyleNamedObjectDictionarySource =
                    data->namedObjectDictionary;
                m_dwgModelDocViewStyleOutputOwner = data;
                m_dwgModelDocViewStyleOutputGeneration =
                    data->importGeneration;
                m_dwgModelDocViewStyleRootCaptured = true;
            } else {
                m_dwgDetailViewStyleOutputSources.clear();
                m_dwgSectionViewStyleOutputSources.clear();
            }
        }
        // Bind the physical AC1015/AC1018/AC1021/AC1024 ACDBDICTIONARYWDFLT callback
        // to its typed dictionary/default pair and NOD root. This remains
        // limited to the independently read-back Normal/PLACEHOLDER profile.
        if (data->sourceFormat == dx_source_format::DWG
            && (data->sourceVersion == DRW::AC1015
                || data->sourceVersion == DRW::AC1018
                || data->sourceVersion == DRW::AC1021
                || data->sourceVersion == DRW::AC1024
                || data->sourceVersion == DRW::AC1027)
            && data->dwgReadOutcome.attempted
            && data->hasSingleSuccessfulDictionaryDefaultImport()
            && data->hasNamedObjectDictionary
            && m_extensionDictionaryWithDefaultHandles.size() == 1u
            && m_extensionPlaceholderHandles.size() == 1u) {
            const std::uint32_t dictionaryHandle =
                m_extensionDictionaryWithDefaultHandles.front();
            const std::uint32_t placeholderHandle =
                m_extensionPlaceholderHandles.front();
            const auto dictionary = dictionariesWithDefault.find(
                dictionaryHandle);
            const auto placeholder = placeholders.find(placeholderHandle);
            const auto frame = data->m_opaqueDwgSourceFrames.find(
                {data->importGeneration, dictionaryHandle});
            const auto placeholderFrame =
                data->m_opaqueDwgSourceFrames.find(
                    {data->importGeneration, placeholderHandle});
            const bool ac1024NoReactors = data->sourceVersion == DRW::AC1024
                && dictionary != dictionariesWithDefault.end()
                && placeholder != placeholders.end()
                && dictionary->second->reactorHandles.empty()
                && placeholder->second->reactorHandles.empty();
            // AC1024 one-reactor pairs require a checked relative or
            // absolute source layout before they can be staged.
            const bool ac1024OneReactor = !ac1024NoReactors
                && frame != data->m_opaqueDwgSourceFrames.end()
                && placeholderFrame != data->m_opaqueDwgSourceFrames.end()
                && ((usesAc1024ReactorPlotStyleProfile(*data, dictionaryHandle,
                                                      placeholderHandle)
                     && dx_ac1024_plotstyle_wire::hasOneReactorSizedPair(
                         frame->second, placeholderFrame->second))
                    || (dx_ac1024_plotstyle_wire::matchesAbsoluteOneReactor(
                            frame->second, true, data->namedObjectDictionary.handle,
                            placeholderHandle)
                        && dx_ac1024_plotstyle_wire::matchesAbsoluteOneReactor(
                            placeholderFrame->second, false, dictionaryHandle,
                            placeholderHandle)));
            const DRW_Dictionary::Entry* rootEntry = nullptr;
            std::size_t rootMatches = 0u;
            for (const DRW_Dictionary::Entry& entry :
                 data->namedObjectDictionary.m_entries) {
                if (layoutSymbolKey(entry.m_name)
                    != "ACAD_PLOTSTYLENAME")
                    continue;
                rootEntry = &entry;
                ++rootMatches;
            }
            if (dictionary != dictionariesWithDefault.end()
                && placeholder != placeholders.end()
                && frame != data->m_opaqueDwgSourceFrames.end()
                && (data->sourceVersion != DRW::AC1024
                    || ac1024NoReactors || ac1024OneReactor)
                && (frame->second.m_objectType == 500
                    || (data->sourceVersion == DRW::AC1027
                        && frame->second.m_objectType >= 500)
                    || (ac1024NoReactors && frame->second.m_objectType >= 500)
                    || (ac1024OneReactor && frame->second.m_objectType >= 500)
                    || exactAc1021GeneratedDictionaryDefaultClass(
                        *data, frame->second.m_objectType,
                        "ACDBDICTIONARYWDFLT",
                        "AcDbDictionaryWithDefault"))
                && frame->second.m_handle == dictionaryHandle
                && frame->second.m_version == data->sourceVersion
                && frame->second.m_isCustomClass
                && !frame->second.m_isEntity
                && frame->second.m_className
                    == "AcDbDictionaryWithDefault"
                && asciiIdentifierEquals(frame->second.m_recordName,
                                         "ACDBDICTIONARYWDFLT")
                && placeholderFrame
                    != data->m_opaqueDwgSourceFrames.end()
                && placeholderFrame->second.m_objectType == 80
                && placeholderFrame->second.m_handle == placeholderHandle
                && placeholderFrame->second.m_version == data->sourceVersion
                && !placeholderFrame->second.m_isCustomClass
                && !placeholderFrame->second.m_isEntity
                && placeholderFrame->second.m_recordName.empty()
                && placeholderFrame->second.m_className.empty()
                && rootMatches == 1u && rootEntry != nullptr
                && rootEntry->m_handle == dictionaryHandle
                && data->namedObjectDictionary.parentHandle == 0u
                && data->namedObjectDictionary.hasCompleteDwgEntries()
                && dictionary->second->parentHandle
                    == data->namedObjectDictionary.handle
                && dictionary->second->hasCompleteDwgEntries()
                && dictionary->second->m_entries.size() == 1u
                && dictionary->second->m_entries.front().m_name == "Normal"
                && dictionary->second->m_entries.front().m_handle
                    == placeholderHandle
                && dictionary->second->m_defaultEntryHandle
                    == placeholderHandle
                && ((data->sourceVersion == DRW::AC1027 || ac1024NoReactors)
                    ? dictionary->second->reactorHandles.empty()
                    : dictionary->second->reactorHandles == std::vector<std::uint32_t>{data->namedObjectDictionary.handle})
                && dictionary->second->xDictHandle == 0u
                && dictionary->second->appData.empty()
                && dictionary->second->extData.empty()
                && placeholder->second->parentHandle == dictionaryHandle
                && ((data->sourceVersion == DRW::AC1027 || ac1024NoReactors)
                    ? placeholder->second->reactorHandles.empty()
                    : placeholder->second->reactorHandles == std::vector<std::uint32_t>{dictionaryHandle})
                && placeholder->second->xDictHandle == 0u
                && placeholder->second->appData.empty()
                && placeholder->second->extData.empty()
                && (!ac1024NoReactors
                    || (dictionary->second->reactorCount() == 0
                        && placeholder->second->reactorCount() == 0
                        && dictionary->second->extensionDictionaryFlag() == 1u
                        && placeholder->second->extensionDictionaryFlag() == 1u
                        && !dictionary->second->hasDataStorageBinaryData()
                        && !placeholder->second->hasDataStorageBinaryData()
                        && dictionary->second->pendingAppIdResolutions.empty()
                        && dictionary->second->pendingLayerRefResolutions.empty()
                        && placeholder->second->pendingAppIdResolutions.empty()
                        && placeholder->second->pendingLayerRefResolutions.empty()
                        && dictionary->second->cloning == 1
                        && dictionary->second->hardOwner == 0
                        && exactModernClassSourceMatches(*data, frame->second,
                            "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault", 1, DRW::AC1024)
                        && exactAc1027ClassFrameCensus(data->m_opaqueDwgSourceFrames,
                            data->importGeneration, frame->second, 1u)
                        && dx_ac1024_plotstyle_wire::matches(frame->second, true,
                            data->namedObjectDictionary.handle, placeholderHandle)
                        && dx_ac1024_plotstyle_wire::matches(placeholderFrame->second,
                            false, dictionaryHandle, placeholderHandle)))
                && (!ac1024OneReactor
                    || hasAc1024ReactorPlotStyleSource(*data, *dictionary->second,
                                                      *placeholder->second))
                && (data->sourceVersion != DRW::AC1027
                    || (dictionary->second->cloning == 1
                        && dictionary->second->hardOwner == 0
                        && exactAc1027ClassSourceMatches(*data, frame->second,
                            "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault", 1)
                        && exactAc1027ClassFrameCensus(data->m_opaqueDwgSourceFrames,
                            data->importGeneration, frame->second, 1u)
                        && dx_ac1027_plotstyle_wire::matches(frame->second, true,
                            data->namedObjectDictionary.handle, placeholderHandle)
                        && dx_ac1027_plotstyle_wire::matches(placeholderFrame->second,
                            false, dictionaryHandle, placeholderHandle)))) {
                DwgDictionaryDefaultOutputSource source;
                source.dictionary = *dictionary->second;
                source.placeholder = *placeholder->second;
                source.namedObjectDictionary =
                    data->namedObjectDictionary;
                source.objectType = frame->second.m_objectType;
                source.recordName = frame->second.m_recordName;
                source.className = frame->second.m_className;
                source.placeholderObjectType =
                    placeholderFrame->second.m_objectType;
                source.placeholderRecordName =
                    placeholderFrame->second.m_recordName;
                source.placeholderClassName =
                    placeholderFrame->second.m_className;
                source.ac1024OneReactorWireProof = ac1024OneReactor;
                if (m_dwgDictionaryDefaultOutputSources.emplace(
                        dictionaryHandle, std::move(source)).second) {
                    m_dwgDictionaryDefaultOutputSourceOwner = data;
                    m_dwgDictionaryDefaultOutputSourceVersion =
                        data->sourceVersion;
                    m_dwgDictionaryDefaultOutputGeneration =
                        data->importGeneration;
                }
            }
            if ((ac1024NoReactors || ac1024OneReactor)
                && m_dwgDictionaryDefaultOutputSources.count(dictionaryHandle) != 1u)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    ac1024OneReactor
                        ? "AC1024 one-reactor plot-style source proof is incomplete"
                        : "AC1024 no-reactor plot-style source proof is incomplete");
        }
        m_extensionDictionaryOwnerSourceOwner = data;
        m_extensionDictionaryOwnerSourceGeneration = data->importGeneration;
        if (!hasUnchangedExtensionDictionaryOwnerSources())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "extension-dictionary owner inventory changed during graph preparation");
        return true;
    } catch (const std::exception& error) {
        return reject(ExtensionGraphFailure::InvalidGraph,
            "exception during " + inventoryFamily + ": " + error.what());
    } catch (...) {
        return reject(ExtensionGraphFailure::InvalidGraph,
            "unknown exception during " + inventoryFamily);
    }
}
