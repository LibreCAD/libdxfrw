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
void dx_iface::clearExtensionGraphOutputs() {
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
}

namespace {

bool isSelectedDynamicBlockEvaluationGraphOwner(
        const dx_data* data, std::uint32_t dictionaryHandle) {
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
}

bool isSelectedAc1021InlineSabHistoryOwner(
        const dx_data* data, std::uint32_t historyHandle) {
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
}

} // namespace

template<typename GraphState, typename Reject, typename ExamineEdge, typename CompletePrefix>
bool dx_iface::validateAssociativeNetworkProfile(
        dx_data* data,
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject,
        ExamineEdge&& examineEdge,
        CompletePrefix&& completePrefix) {
    auto& dictionaries = std::get<0>(graphState);
    auto& associativeRecords = std::get<9>(graphState);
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
    return true;
}

template<typename GraphState, typename Reject, typename ExamineEdge, typename CompletePrefix>
bool dx_iface::validateAssociativeConstraintGroupProfile(
        dx_data* data,
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject,
        ExamineEdge&& examineEdge,
        CompletePrefix&& completePrefix) {
    auto& associativeRecords = std::get<9>(graphState);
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
    return true;
}

template<typename GraphState, typename Reject, typename CompletePrefix>
bool dx_iface::validateAssociativeDependencyProfile(
        dx_data* data,
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject,
        CompletePrefix&& completePrefix) {
    auto& associativeRecords = std::get<9>(graphState);
    auto& dynamicBlockObjectsByHandle = std::get<11>(graphState);
    auto& associativeEntityTargets = std::get<12>(graphState);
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
    return true;
}

template<typename GraphState, typename Reject>
bool dx_iface::validateAssociativeDimensionDependencyBodyProfile(
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject) {
    auto& associativeRecords = std::get<9>(graphState);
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
    return true;
}

template<typename GraphState, typename Reject, typename CompletePrefix>
bool dx_iface::validateAssociativeGeometryDependencyProfile(
        dx_data* data,
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject,
        CompletePrefix&& completePrefix) {
    auto& associativeRecords = std::get<9>(graphState);
    auto& associativeEntityTargets = std::get<12>(graphState);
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
    return true;
}

template<typename GraphState, typename Reject, typename CompletePrefix, typename ValidVariableOwnedDependencies>
bool dx_iface::validateAssociativeVariableProfile(
        dx_data* data,
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject,
        CompletePrefix&& completePrefix,
        ValidVariableOwnedDependencies&& validVariableOwnedDependencies) {
    auto& associativeRecords = std::get<9>(graphState);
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
    return true;
}

template<typename GraphState, typename Reject, typename CompletePrefix, typename CompleteValueDependency, typename VariableOwnsDependency>
bool dx_iface::validateAssociativeValueDependencyProfile(
        dx_data* data,
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject,
        CompletePrefix&& completePrefix,
        CompleteValueDependency&& completeValueDependency,
        VariableOwnsDependency&& variableOwnsDependency) {
    auto& associativeRecords = std::get<9>(graphState);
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
    return true;
}

template<typename GraphState, typename Reject, typename ExamineEdge>
bool dx_iface::validateAssociativeExtensionGraphTarget(
        dx_data* data, const DRW_AssociativeObject& object,
        GraphState& graphState, Reject&& reject,
        ExamineEdge&& examineEdge) {
    auto& associativeRecords = std::get<9>(graphState);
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
        return validateAssociativeNetworkProfile(data, object, graphState, reject, examineEdge, completePrefix);
    } else if (layoutSymbolKey(object.m_recordName)
               == "ACDBASSOC2DCONSTRAINTGROUP") {
        return validateAssociativeConstraintGroupProfile(data, object, graphState, reject, examineEdge, completePrefix);
    } else if (layoutSymbolKey(object.m_recordName)
               == "ACDBASSOCDEPENDENCY") {
        return validateAssociativeDependencyProfile(data, object, graphState, reject, completePrefix);
    } else if (layoutSymbolKey(object.m_recordName)
                   == "ACDBASSOCDIMDEPENDENCYBODY"
               || layoutSymbolKey(object.m_recordName)
                   == "ASSOCDIMDEPENDENCYBODY") {
        return validateAssociativeDimensionDependencyBodyProfile(object, graphState, reject);
    } else if (layoutSymbolKey(object.m_recordName)
               == "ACDBASSOCGEOMDEPENDENCY") {
        return validateAssociativeGeometryDependencyProfile(data, object, graphState, reject, completePrefix);
    } else if (layoutSymbolKey(object.m_recordName)
               == "ACDBASSOCVARIABLE") {
        return validateAssociativeVariableProfile(data, object, graphState, reject, completePrefix, validVariableOwnedDependencies);
    } else if (layoutSymbolKey(object.m_recordName)
               == "ACDBASSOCVALUEDEPENDENCY") {
        return validateAssociativeValueDependencyProfile(data, object, graphState, reject, completePrefix, completeValueDependency, variableOwnsDependency);
    } else {
        return reject(ExtensionGraphFailure::InvalidGraph,
            "associative record has no admitted AC1024 writer profile");
    }
}
