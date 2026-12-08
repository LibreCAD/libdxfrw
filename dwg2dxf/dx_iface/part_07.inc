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
namespace {
bool estimateMLineStyleTypedBytes(
        const DRW_MLineStyle& style, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_MLineStyle);
    if (style.elements.size() > std::numeric_limits<std::uint8_t>::max())
        return false;
    // The DXF parser also retains one validation mask per element. Charge
    // that private vector conservatively; DWG-authored styles have no masks.
    itemCount = style.elements.size() * 2u;
    if (itemCount > kMaxAdapterMLineStyleItems
        || !addTableEntryRetainedBytes(style, estimate)
        || !addStringPayloadBytes(style.description, estimate)
        || !addStringPayloadBytes(style.fillColorName, estimate)
        || !addStringPayloadBytes(style.fillColorBookName, estimate)
        || !addVectorPayloadBytes(style.elements, estimate)
        || !addAssociativeRetainedBytes(style.elements.size(), estimate))
        return false;
    for (const DRW_MLineElement& element : style.elements) {
        if (!addStringPayloadBytes(element.colorName, estimate)
            || !addStringPayloadBytes(element.colorBookName, estimate)
            || !addStringPayloadBytes(element.linetype, estimate))
            return false;
    }
    return addAssociativeRetainedBytes(2u * sizeof(void*), estimate)
        && estimate <= kMaxAdapterMLineStyleRetainedBytes;
}

bool estimateNamedResourceTypedBytes(
        const DRW_Scale& scale, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_Scale);
    return addTableEntryRetainedBytes(scale, estimate);
}

bool estimateNamedResourceTypedBytes(
        const DRW_DictionaryVar& dictionaryVar,
        std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_DictionaryVar);
    return addTableEntryRetainedBytes(dictionaryVar, estimate)
        && addStringPayloadBytes(dictionaryVar.m_value, estimate);
}

bool estimateNamedResourceTypedBytes(
        const DRW_MLeaderStyle& style, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_MLeaderStyle);
    return addTableEntryRetainedBytes(style, estimate)
        && addStringPayloadBytes(style.description, estimate)
        && addStringPayloadBytes(style.textDefault, estimate);
}

void failNamedResourceTypedCapture(
        dx_data& data, bool resourceLimit) noexcept {
    if (resourceLimit)
        data.namedResourceTypedResourceLimitExceeded = true;
    else
        data.namedResourceTypedCaptureFailed = true;
    dx_namedResourceImportReceipt& receipt = data.namedResourceImport;
    if (receipt.generation == data.importGeneration) {
        if (resourceLimit)
            receipt.typedResourceLimitExceeded = true;
        else
            receipt.typedCaptureFailed = true;
    }
}

bool admitNamedResourceTypedCopy(
        dx_data& data, std::size_t retainedBytes) noexcept {
    if (data.namedResourceTypedCaptureFailed
        || data.namedResourceTypedResourceLimitExceeded)
        return false;
    if (data.sourceFormat == dx_source_format::DXF
        && data.importGeneration != 0u
        && data.namedResourceImport.generation != data.importGeneration) {
        failNamedResourceTypedCapture(data, false);
        return false;
    }
    if (data.namedResourceTypedRetainedRecords
            >= kMaxAdapterNamedResourceTypedRecords
        || data.namedResourceTypedRetainedBytes
            > kMaxAdapterNamedResourceTypedRetainedBytes
        || retainedBytes
            > kMaxAdapterNamedResourceTypedRetainedBytes
                - data.namedResourceTypedRetainedBytes) {
        failNamedResourceTypedCapture(data, true);
        return false;
    }
    return true;
}

template <typename Record, typename Estimate>
void retainNamedResourceTyped(
        dx_data* data, std::list<Record>& destination,
        const Record& record, Estimate estimate) {
    constexpr std::size_t listNodeLinkBytes = 2u * sizeof(void*);
    if (data == nullptr || data->namedResourceTypedCaptureFailed
        || data->namedResourceTypedResourceLimitExceeded)
        return;
    std::size_t retainedBytes = 0u;
    if (!estimate(record, retainedBytes)
        || retainedBytes > kMaxAdapterNamedResourceTypedRetainedBytes
            - listNodeLinkBytes) {
        failNamedResourceTypedCapture(*data, true);
        return;
    }
    retainedBytes += listNodeLinkBytes;
    if (!admitNamedResourceTypedCopy(*data, retainedBytes))
        return;
    try {
        destination.push_back(record);
    } catch (...) {
        failNamedResourceTypedCapture(*data, false);
        return;
    }
    ++data->namedResourceTypedRetainedRecords;
    data->namedResourceTypedRetainedBytes += retainedBytes;
}

bool estimateSpatialFilterTypedBytes(
        const DRW_SpatialFilter& filter, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_SpatialFilter);
    if (!addAssociativeRetainedBytes(filter.name.size() + 1u, estimate)
        || !addAssociativeSlotBytes(filter.reactorHandles.size(),
                                    sizeof(std::uint32_t), estimate)
        || !addAssociativeSlotBytes(filter.pendingAppIdResolutions.size(),
                sizeof(DRW_TableEntry::PendingHandleRef), estimate)
        || !addAssociativeSlotBytes(filter.pendingLayerRefResolutions.size(),
                sizeof(DRW_TableEntry::PendingHandleRef), estimate)
        || !addAssociativeSlotBytes(filter.extData.size(),
                                    sizeof(DRW_Variant*), estimate)
        || !addAssociativeSlotBytes(filter.appData.size(),
                sizeof(std::list<DRW_Variant>), estimate)
        || !addAssociativeSlotBytes(filter.m_boundaryPoints.size(),
                                    sizeof(DRW_Coord), estimate)
        || !addAssociativeSlotBytes(filter.m_inverseInsertTransform.size(),
                                    sizeof(double), estimate)
        || !addAssociativeSlotBytes(filter.m_insertTransform.size(),
                                    sizeof(double), estimate))
        return false;
    for (const DRW_Variant* value : filter.extData) {
        if (!estimateAssociativeVariantBytes(value, estimate))
            return false;
    }
    for (const auto& appGroup : filter.appData) {
        for (const DRW_Variant& value : appGroup) {
            if (!estimateAssociativeVariantBytes(&value, estimate))
                return false;
        }
    }
    return estimate <= kMaxAdapterSpatialFilterRetainedBytes;
}

bool estimateAssociativeTypedBytes(
        const DRW_AssociativeObject& object,
        std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_AssociativeObject);
    if (!addAssociativeRetainedBytes(object.name.size() + 1u, estimate)
        || !addAssociativeSlotBytes(object.reactorHandles.size(),
                                    sizeof(std::uint32_t), estimate)
        || !addAssociativeSlotBytes(object.pendingAppIdResolutions.size(),
                sizeof(DRW_TableEntry::PendingHandleRef), estimate)
        || !addAssociativeSlotBytes(object.pendingLayerRefResolutions.size(),
                sizeof(DRW_TableEntry::PendingHandleRef), estimate)
        || !addAssociativeSlotBytes(object.extData.size(),
                                    sizeof(DRW_Variant*), estimate)
        || !addAssociativeSlotBytes(object.appData.size(),
                sizeof(std::list<DRW_Variant>), estimate)
        || !addAssociativeRetainedBytes(object.m_recordName.size() + 1u,
                                        estimate)
        || !addAssociativeRetainedBytes(object.m_dependencyName.size() + 1u,
                                        estimate)
        || !addAssociativeSlotBytes(object.m_dependencies.size(),
                sizeof(DRW_AssociativeHandleRef), estimate)
        || !addAssociativeSlotBytes(object.m_actions.size(),
                sizeof(DRW_AssociativeHandleRef), estimate)
        || !addAssociativeSlotBytes(object.m_ownedParams.size(),
                sizeof(std::uint32_t), estimate)
        || !addAssociativeSlotBytes(object.m_ownedActions.size(),
                sizeof(std::uint32_t), estimate)
        || !addAssociativeSlotBytes(object.m_persistentSubentityHandles.size(),
                sizeof(std::uint32_t), estimate)
        || !addAssociativeSlotBytes(object.m_persistentSteps.size(),
                sizeof(std::uint32_t), estimate)
        || !addAssociativeSlotBytes(object.m_persistentSubentityIds.size(),
                sizeof(std::uint32_t), estimate)
        || !addAssociativeSlotBytes(object.m_prefixStatuses.size(),
                sizeof(DRW_AssociativePrefixStatus), estimate))
        return false;
    for (const DRW_Variant* value : object.extData) {
        if (!estimateAssociativeVariantBytes(value, estimate))
            return false;
    }
    for (const auto& appGroup : object.appData) {
        for (const DRW_Variant& value : appGroup) {
            if (!estimateAssociativeVariantBytes(&value, estimate))
                return false;
        }
    }
    for (const DRW_AssociativePrefixStatus& status : object.m_prefixStatuses) {
        if (!addAssociativeRetainedBytes(
                status.m_sourceAssumption.size() + 1u, estimate))
            return false;
    }
    return estimate <= kMaxAssociativeDxfRetainedBytes;
}

bool associativeGeometryUnusedPayloadEmpty(
        const DRW_AssociativeObject& object) noexcept {
    return object.m_dependencies.empty() && object.m_actions.empty()
        && object.m_ownedParams.empty() && object.m_ownedActions.empty()
        && object.m_constraintNodes.empty()
        && object.m_variableOwnedDependencies.empty()
        && object.m_persistentSubentityHandles.empty()
        && object.m_persistentSteps.empty()
        && object.m_persistentSubentityIds.empty()
        && object.m_variableName.empty()
        && object.m_variableExpression.empty()
        && object.m_variableEvaluator.empty()
        && object.m_variableDescription.empty()
        && object.m_valueDependencyName.empty();
}

bool retainedAssociativePrefixStatusesEqual(
        const std::vector<DRW_AssociativePrefixStatus>& lhs,
        const std::vector<DRW_AssociativePrefixStatus>& rhs) noexcept {
    if (lhs.size() != rhs.size())
        return false;
    for (std::size_t index = 0u; index < lhs.size(); ++index) {
        const auto& left = lhs[index];
        const auto& right = rhs[index];
        if (left.m_kind != right.m_kind
            || left.m_status != right.m_status
            || left.m_classVersion != right.m_classVersion
            || left.m_decodedHandleCount != right.m_decodedHandleCount
            || left.m_decodedValueCount != right.m_decodedValueCount
            || left.m_decodedCountValue != right.m_decodedCountValue
            || left.m_sourceAssumption != right.m_sourceAssumption)
            return false;
    }
    return true;
}

bool retainedAssociativeGeometrySourceEqual(
        const DRW_AssociativeObject& lhs,
        const DRW_AssociativeObject& rhs) noexcept {
    if (lhs.tType != rhs.tType || lhs.handle != rhs.handle
        || lhs.parentHandle != rhs.parentHandle || lhs.name != rhs.name
        || lhs.flags != rhs.flags || lhs.reactorHandles != rhs.reactorHandles
        || lhs.xDictHandle != rhs.xDictHandle
        || lhs.extensionDictionaryFlag() != rhs.extensionDictionaryFlag()
        || lhs.reactorCount() != rhs.reactorCount()
        || lhs.hasDwgCommonLinkTail() != rhs.hasDwgCommonLinkTail()
        || lhs.hasDataStorageBinaryData() != rhs.hasDataStorageBinaryData()
        || !retainedPendingHandleRefsEqual(lhs.pendingAppIdResolutions,
                                           rhs.pendingAppIdResolutions)
        || !retainedPendingHandleRefsEqual(lhs.pendingLayerRefResolutions,
                                           rhs.pendingLayerRefResolutions)
        || !retainedVariantListsEqual(lhs.appData, rhs.appData)
        || lhs.extData.size() != rhs.extData.size())
        return false;
    for (std::size_t index = 0u; index < lhs.extData.size(); ++index) {
        const DRW_Variant* left = lhs.extData[index];
        const DRW_Variant* right = rhs.extData[index];
        if ((left == nullptr) != (right == nullptr)
            || (left != nullptr && !retainedVariantEqual(*left, *right)))
            return false;
    }
    return lhs.m_recordName == rhs.m_recordName
        && lhs.m_classVersion == rhs.m_classVersion
        && lhs.m_status == rhs.m_status
        && lhs.m_dependencyFieldsParsed == rhs.m_dependencyFieldsParsed
        && lhs.m_dependencyWireComplete == rhs.m_dependencyWireComplete
        && lhs.m_dependencyIsRead == rhs.m_dependencyIsRead
        && lhs.m_dependencyIsWrite == rhs.m_dependencyIsWrite
        && lhs.m_dependencyIsAttachedToObject
            == rhs.m_dependencyIsAttachedToObject
        && lhs.m_dependencyIsDelegatingToOwningAction
            == rhs.m_dependencyIsDelegatingToOwningAction
        && lhs.m_dependencyOrder == rhs.m_dependencyOrder
        && lhs.m_dependencyNamePresent == rhs.m_dependencyNamePresent
        && lhs.m_dependencyName == rhs.m_dependencyName
        && lhs.m_dependencyHandle == rhs.m_dependencyHandle
        && lhs.m_readDependencyHandle == rhs.m_readDependencyHandle
        && lhs.m_dependencyNodeHandle == rhs.m_dependencyNodeHandle
        && lhs.m_writeDependencyHandle == rhs.m_writeDependencyHandle
        && lhs.m_dependencyBodyHandle == rhs.m_dependencyBodyHandle
        && lhs.m_dependencyBodyId == rhs.m_dependencyBodyId
        && lhs.m_geomDependencyFieldsParsed
            == rhs.m_geomDependencyFieldsParsed
        && lhs.m_geomClassVersion == rhs.m_geomClassVersion
        && lhs.m_geomEnabled == rhs.m_geomEnabled
        && lhs.m_geomPersistentSubentityClassName
            == rhs.m_geomPersistentSubentityClassName
        && lhs.m_geomPersistentSubentityFieldsParsed
            == rhs.m_geomPersistentSubentityFieldsParsed
        && lhs.m_geomPersistentSubentityClassVersion
            == rhs.m_geomPersistentSubentityClassVersion
        && lhs.m_geomPersistentSubentityIndex1
            == rhs.m_geomPersistentSubentityIndex1
        && lhs.m_geomPersistentSubentityIndex2
            == rhs.m_geomPersistentSubentityIndex2
        && lhs.m_geomDependentOnCompoundObject
            == rhs.m_geomDependentOnCompoundObject
        && retainedAssociativePrefixStatusesEqual(
            lhs.m_prefixStatuses, rhs.m_prefixStatuses)
        && associativeGeometryUnusedPayloadEmpty(lhs)
        && associativeGeometryUnusedPayloadEmpty(rhs);
}

bool retainedAssociativeValueSourceEqual(
        const DRW_AssociativeObject& lhs,
        const DRW_AssociativeObject& rhs) noexcept {
    return retainedAssociativeGeometrySourceEqual(lhs, rhs)
        && lhs.m_valueDependencyFieldsParsed
            == rhs.m_valueDependencyFieldsParsed
        && lhs.m_valueDependencyClassVersion
            == rhs.m_valueDependencyClassVersion
        && lhs.m_valueDependencyName == rhs.m_valueDependencyName
        && lhs.m_valueDependencyValueCode
            == rhs.m_valueDependencyValueCode
        && lhs.m_valueDependencyValueKind
            == rhs.m_valueDependencyValueKind
        && lhs.m_valueDependencyValueReal
            == rhs.m_valueDependencyValueReal
        && std::signbit(lhs.m_valueDependencyValueReal)
            == std::signbit(rhs.m_valueDependencyValueReal)
        && lhs.m_valueDependencyValueInt32
            == rhs.m_valueDependencyValueInt32;
}

bool associativeGeometryTargetOutputShape(
        const dx_data& data, std::uint32_t sourceHandle,
        std::string& recordName, std::string& sectionName) {
    const DRW_Entity* target = nullptr;
    std::string_view targetSection;
    std::size_t matches = 0u;
    const auto inspect = [&](const std::list<DRW_Entity*>& entities,
                             std::string_view section) {
        for (const DRW_Entity* entity : entities) {
            if (entity == nullptr || entity->handle != sourceHandle)
                continue;
            ++matches;
            target = entity;
            targetSection = section;
        }
    };
    if (data.mBlock != nullptr)
        inspect(data.mBlock->ent, "ENTITIES");
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block != nullptr)
            inspect(block->ent, "BLOCKS");
    }
    if (matches != 1u || target == nullptr)
        return false;

    switch (target->eType) {
    case DRW::LINE:
        if (dynamic_cast<const DRW_Line*>(target) == nullptr)
            return false;
        recordName = "LINE";
        break;
    case DRW::CIRCLE:
        if (dynamic_cast<const DRW_Circle*>(target) == nullptr)
            return false;
        recordName = "CIRCLE";
        break;
    case DRW::ARC:
        if (dynamic_cast<const DRW_Arc*>(target) == nullptr)
            return false;
        recordName = "ARC";
        break;
    case DRW::LWPOLYLINE:
        if (dynamic_cast<const DRW_LWPolyline*>(target) == nullptr)
            return false;
        recordName = "LWPOLYLINE";
        break;
    default:
        return false;
    }
    sectionName.assign(targetSection.data(), targetSection.size());
    return true;
}

bool estimateAcShHistoryTypedBytes(
        const DRW_AcShHistoryObject& object,
        std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_AcShHistoryObject);
    if (!addAssociativeRetainedBytes(object.name.size() + 1u, estimate)
        || !addAssociativeSlotBytes(object.reactorHandles.size(),
                                    sizeof(std::uint32_t), estimate)
        || !addAssociativeSlotBytes(object.pendingAppIdResolutions.size(),
                sizeof(DRW_TableEntry::PendingHandleRef), estimate)
        || !addAssociativeSlotBytes(object.pendingLayerRefResolutions.size(),
                sizeof(DRW_TableEntry::PendingHandleRef), estimate)
        || !addAssociativeSlotBytes(object.extData.size(),
                                    sizeof(DRW_Variant*), estimate)
        || !addAssociativeSlotBytes(object.appData.size(),
                sizeof(std::list<DRW_Variant>), estimate)
        || !addAssociativeRetainedBytes(object.m_recordName.size() + 1u,
                                        estimate)
        || !addAssociativeRetainedBytes(
                object.m_evalExprPrefix.m_textValue.size() + 1u, estimate)
        || !addAssociativeRetainedBytes(
                object.m_historyNodePrefix.m_colorName.size() + 1u, estimate)
        || !addAssociativeRetainedBytes(
                object.m_historyNodePrefix.m_colorBookName.size() + 1u,
                estimate)
        || !addAssociativeSlotBytes(object.m_binaryBlob1.size(),
                                    sizeof(std::uint8_t), estimate)
        || !addAssociativeSlotBytes(object.m_binaryBlob2.size(),
                                    sizeof(std::uint8_t), estimate)
        || !addAssociativeSlotBytes(object.m_shapeParams.size(),
                                    sizeof(double), estimate)
        || !addAssociativeSlotBytes(object.m_edges.size(),
                                    sizeof(std::uint32_t), estimate)
        || !addAssociativeSlotBytes(object.m_radiuses.size(),
                                    sizeof(double), estimate)
        || !addAssociativeSlotBytes(object.m_startSetbacks.size(),
                                    sizeof(double), estimate)
        || !addAssociativeSlotBytes(object.m_endSetbacks.size(),
                                    sizeof(double), estimate)
        || !addAssociativeSlotBytes(object.m_prefixStatuses.size(),
                sizeof(DRW_AssociativePrefixStatus), estimate))
        return false;

    for (const DRW_Variant* value : object.extData) {
        if (!estimateTableEntryVariantBytes(value, estimate))
            return false;
    }
    for (const auto& appGroup : object.appData) {
        for (const DRW_Variant& value : appGroup) {
            if (!estimateTableEntryVariantBytes(&value, estimate))
                return false;
        }
    }
    for (const DRW_AssociativePrefixStatus& status : object.m_prefixStatuses) {
        if (!addAssociativeRetainedBytes(
                status.m_sourceAssumption.size() + 1u, estimate))
            return false;
    }
    return estimate <= kMaxAdapterAcShHistoryRetainedBytes;
}

bool estimateEvaluationGraphTypedBytes(
        const DRW_EvaluationGraph& graph,
        std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_EvaluationGraph);
    if (!addAssociativeRetainedBytes(graph.name.size() + 1u, estimate)
        || !addAssociativeSlotBytes(graph.reactorHandles.size(),
                                    sizeof(std::uint32_t), estimate)
        || !addAssociativeSlotBytes(graph.pendingAppIdResolutions.size(),
                sizeof(DRW_TableEntry::PendingHandleRef), estimate)
        || !addAssociativeSlotBytes(graph.pendingLayerRefResolutions.size(),
                sizeof(DRW_TableEntry::PendingHandleRef), estimate)
        || !addAssociativeSlotBytes(graph.extData.size(),
                                    sizeof(DRW_Variant*), estimate)
        || !addAssociativeSlotBytes(graph.appData.size(),
                sizeof(std::list<DRW_Variant>), estimate)
        || !addAssociativeSlotBytes(graph.m_nodes.size(),
                sizeof(DRW_EvaluationGraphNode), estimate)
        || !addAssociativeSlotBytes(graph.m_edges.size(),
                sizeof(DRW_EvaluationGraphEdge), estimate))
        return false;
    for (const DRW_Variant* value : graph.extData) {
        if (!estimateTableEntryVariantBytes(value, estimate))
            return false;
    }
    for (const auto& appGroup : graph.appData) {
        for (const DRW_Variant& value : appGroup) {
            if (!estimateTableEntryVariantBytes(&value, estimate))
                return false;
        }
    }
    return estimate <= kMaxAdapterEvaluationGraphRetainedBytes;
}

bool estimateDynamicBlockTypedBytes(
        const DRW_DynamicBlockObject& object,
        std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_DynamicBlockObject);
    if (!addTableEntryRetainedBytes(object, estimate))
        return false;

    const UTF8STRING* strings[] = {
        &object.m_recordName,
        &object.m_elementName,
        &object.m_gripExpr,
        &object.m_flipCaption,
        &object.m_flipDescription,
        &object.m_flipBaseStateName,
        &object.m_flipFlippedStateName,
        &object.m_flipTooltip,
        &object.m_rotationAngleName,
        &object.m_rotationAngleDescription,
        &object.m_linearDistanceName,
        &object.m_linearDistanceDescription,
        &object.m_parameterValueDescription,
        &object.m_polarAngleName,
        &object.m_polarAngleDescription,
        &object.m_polarDistanceName,
        &object.m_polarDistanceDescription,
        &object.m_xyXLabel,
        &object.m_xyXDescription,
        &object.m_xyYLabel,
        &object.m_xyYDescription,
        &object.m_constraintExpressionName,
        &object.m_constraintExpressionDescription,
        &object.m_positionName,
        &object.m_positionDescription,
        &object.m_lookupName,
        &object.m_lookupDescription,
        &object.m_lookupUnknownText,
        &object.m_visibilityName,
        &object.m_visibilityDescription,
        &object.m_rotateConnectionName,
        &object.m_dependencyName};
    for (const UTF8STRING* value : strings) {
        if (!addStringPayloadBytes(*value, estimate))
            return false;
    }

    if (!addVectorPayloadBytes(object.m_propertyInfo1Codes, estimate)
        || !addStringVectorPayloadBytes(object.m_propertyInfo1Names, estimate)
        || !addVectorPayloadBytes(object.m_propertyInfo2Codes, estimate)
        || !addStringVectorPayloadBytes(object.m_propertyInfo2Names, estimate)
        || !addVectorPayloadBytes(object.m_rotationValues, estimate)
        || !addVectorPayloadBytes(object.m_linearValues, estimate)
        || !addVectorPayloadBytes(object.m_polarAngleValues, estimate)
        || !addVectorPayloadBytes(object.m_polarDistanceValues, estimate)
        || !addVectorPayloadBytes(object.m_xyXValues, estimate)
        || !addVectorPayloadBytes(object.m_xyYValues, estimate)
        || !addVectorPayloadBytes(object.m_constraintValues, estimate)
        || !addStringVectorPayloadBytes(object.m_stateNames, estimate)
        || !addVectorPayloadBytes(object.m_blockHandles, estimate)
        || !addNestedVectorPayloadBytes(object.m_stateBlockHandles, estimate)
        || !addNestedVectorPayloadBytes(
                object.m_stateParameterHandles, estimate)
        || !addVectorPayloadBytes(object.m_dependencyHandles, estimate)
        || !addVectorPayloadBytes(object.m_actionIndexes, estimate)
        || !addStringVectorPayloadBytes(object.m_connectionNames, estimate)
        || !addVectorPayloadBytes(object.m_connectionCodes, estimate)
        || !addStringVectorPayloadBytes(
                object.m_rotateBaseConnectionNames, estimate)
        || !addVectorPayloadBytes(
                object.m_rotateBaseConnectionCodes, estimate)
        || !addStringVectorPayloadBytes(object.m_lookupExpressions, estimate)
        || !addNestedVectorPayloadBytes(
                object.m_lookupConnectionCodes, estimate)
        || !addNestedStringVectorPayloadBytes(
                object.m_lookupConnectionNames, estimate)
        || !addVectorPayloadBytes(object.m_lookupEntryFlags282, estimate)
        || !addVectorPayloadBytes(object.m_lookupEntryFlags281, estimate)
        || !addVectorPayloadBytes(object.m_polarStretchPoints, estimate)
        || !addVectorPayloadBytes(object.m_polarStretchHandles, estimate)
        || !addVectorPayloadBytes(
                object.m_polarStretchHandleShorts, estimate)
        || !addVectorPayloadBytes(object.m_polarStretchCodes, estimate)
        || !addStringVectorPayloadBytes(object.m_baseConnectionNames, estimate)
        || !addVectorPayloadBytes(object.m_baseConnectionCodes, estimate)
        || !addStringVectorPayloadBytes(
                object.m_scaleConnectionNames, estimate)
        || !addVectorPayloadBytes(object.m_scaleConnectionCodes, estimate)
        || !addVectorPayloadBytes(object.m_stretchPoints, estimate)
        || !addVectorPayloadBytes(
                object.m_handleReferenceHandles, estimate)
        || !addVectorPayloadBytes(
                object.m_handleReferenceIndexCounts, estimate)
        || !addNestedVectorPayloadBytes(
                object.m_handleReferenceIndexes, estimate)
        || !addVectorPayloadBytes(object.m_codeReferenceCodes, estimate)
        || !addVectorPayloadBytes(
                object.m_codeReferenceIndexCounts, estimate)
        || !addNestedVectorPayloadBytes(
                object.m_codeReferenceIndexes, estimate))
        return false;

    for (std::size_t index = 0;
         index < object.m_twoPointPropertyCodes.size(); ++index) {
        if (!addVectorPayloadBytes(
                object.m_twoPointPropertyCodes[index], estimate)
            || !addStringVectorPayloadBytes(
                object.m_twoPointPropertyNames[index], estimate))
            return false;
    }
    return estimate <= kMaxAdapterDynamicBlockRetainedBytes;
}

bool estimateProxyObjectTypedBytes(
        const DRW_ProxyObject& object,
        std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_ProxyObject);
    return addTableEntryRetainedBytes(object, estimate)
        && addAssociativeSlotBytes(2u, sizeof(void*), estimate)
        && addStringPayloadBytes(object.m_proxySubclass, estimate)
        && addVectorPayloadBytes(object.m_binaryData, estimate)
        && addVectorPayloadBytes(object.m_objectData, estimate)
        && addVectorPayloadBytes(object.m_unknownData, estimate)
        && addVectorPayloadBytes(object.m_objectIdRefs, estimate)
        && estimate <= kMaxAdapterProxyObjectRetainedBytes;
}

bool estimateAcDsHistoryDwgFrameBytes(
        const DRW_UnsupportedObject& frame,
        std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_UnsupportedObject);
    return addAssociativeSlotBytes(frame.m_reactorHandles.size(),
                                   sizeof(std::uint32_t), estimate)
        && addStringPayloadBytes(frame.m_recordName, estimate)
        && addStringPayloadBytes(frame.m_className, estimate)
        && addStringPayloadBytes(frame.m_classAppName, estimate)
        && addVectorPayloadBytes(frame.m_rawBytes, estimate)
        && estimate <= kMaxAdapterAcDsHistoryDwgFrameRetainedBytes;
}

bool isStandardDwgObjectType(int type) noexcept {
    return type == dwgObjType::DICTIONARY || type == dwgObjType::GROUP
        || type == dwgObjType::XRECORD;
}

bool isRasterDwgSource(int type, const UTF8STRING& record, const UTF8STRING& cls) noexcept {
    return type == dwgObjType::IMAGEDEF || record == "IMAGEDEF" || cls == "AcDbRasterImageDef"
        || record == "IMAGEDEF_REACTOR" || cls == "AcDbRasterImageDefReactor";
}
bool isRasterDwgDefinition(const DRW_UnsupportedObject& raw) noexcept {
    return raw.m_objectType == dwgObjType::IMAGEDEF
        || (raw.m_recordName == "IMAGEDEF" && raw.m_className == "AcDbRasterImageDef");
}

bool rasterDwgModelEqual(const DRW_TableEntry& left, const DRW_TableEntry& right,
                        DRW::Version version, bool definition) noexcept;

unsigned rasterWireRevision(DRW::Version version) noexcept {
    switch (version) {
    case DRW::AC1012: return 13u;
    case DRW::AC1014: return 14u;
    case DRW::AC1015: return 2000u;
    case DRW::AC1018: return 2004u;
    case DRW::AC1021: return 2007u;
    case DRW::AC1024: return 2010u;
    case DRW::AC1027: return 2013u;
    case DRW::AC1032: return 2018u;
    default: return 0u;
    }
}

bool rasterWireMatches(const dx_raster_wire::Proof& proof, const DRW_TableEntry& typed,
                       int objectType, bool definition) noexcept {
    if (proof.status != dx_raster_wire::Status::Proven
        && proof.status
            != dx_raster_wire::Status::KnownSoftPointerOwnerBackReference)
        return proof.status == dx_raster_wire::Status::Unsupported;
    if (proof.objectType != static_cast<unsigned>(objectType) || proof.self != typed.handle
        || proof.owner != typed.parentHandle || proof.reactorCount != typed.reactorHandles.size()
        || proof.dictionary != typed.xDictHandle
        || proof.dictionaryMissing != static_cast<bool>(typed.extensionDictionaryFlag())
        || proof.dataStorage != typed.hasDataStorageBinaryData()) return false;
    if (!definition) {
        const auto* record = dynamic_cast<const DRW_ImageDefinitionReactor*>(&typed);
        return record && proof.classVersion == static_cast<unsigned>(record->m_classVersion);
    }
    const auto* record = dynamic_cast<const DRW_ImageDef*>(&typed);
    if (!record || proof.classVersion != static_cast<unsigned>(record->imgVersion)
        || proof.loaded != static_cast<bool>(record->loaded)
        || proof.resolution != record->resolution) return false;
    const std::array<double, 4> values{{record->u, record->v, record->up, record->vp}};
    for (std::size_t n = 0; n < values.size(); ++n) {
        std::uint64_t bits = 0u;
        static_assert(sizeof(double) == sizeof(bits), "DWG raw doubles need64-bit IEEE storage");
        std::memcpy(&bits, &values[n], sizeof(bits));
        if (bits != proof.doubles[n]) return false;
    }
    return true;
}

bool standardDwgCaptureFits(std::size_t retained, std::size_t addition) noexcept {
    return retained <= dx_iface::StandardDwgObjectCaptureMaxRetainedBytes
        && addition <= dx_iface::StandardDwgObjectCaptureMaxRetainedBytes - retained;
}

bool sameStandardDwgSource(const DRW_DwgFramePublication& publication,
                          DRW::Version version, std::uint32_t handle,
                          std::uint32_t offset, std::uint64_t ordinal,
                          DRW_DwgFrameOffsetSpace space,
                          bool hasLocation) noexcept {
    return hasLocation && publication.m_hasSourceLocation
        && version == publication.m_version && handle == publication.m_handle
        && offset == publication.m_sourceOffset
        && ordinal == publication.m_sourceMapOrdinal
        && space == publication.m_sourceOffsetSpace;
}

// Reuse the bounded production grammars. This is a correlation check between
// two owned views of the same source, not an independent format oracle.
template <class Record> class StandardDwgPayloadProbe final : public Record {
public:
    using Record::parseDwg;
};

using StandardDwgNameIndex = std::map<std::uint32_t, const UTF8STRING*>;

template <class Record, class Visitor>
bool standardDwgSuffix(const std::list<Record>& records, std::size_t begin,
                       Visitor&& visit) {
    if (begin > records.size())
        return false;
    auto first = records.begin();
    std::advance(first, static_cast<std::ptrdiff_t>(begin));
    for (; first != records.end(); ++first) {
        if (!visit(*first))
            return false;
    }
    return true;
}

template <class Record>
bool standardDwgNames(const std::list<Record>& records, std::size_t begin,
                      StandardDwgNameIndex& index) {
    if (begin > records.size()
        || records.size() - begin > kMaxAdapterBasicTableRecords)
        return false;
    return standardDwgSuffix<Record>(records, begin, [&index](const Record& row) {
        if (row.handle != 0u) {
            const auto inserted = index.emplace(row.handle, &row.name);
            if (!inserted.second)
                inserted.first->second = nullptr; // never guess an alias
        }
        return true;
    });
}

template <class ObserveAppId, class ObserveLayer>
bool resolveStandardDwgExtendedData(DRW_TableEntry& record,
                                  const StandardDwgNameIndex& appIds,
                                  const StandardDwgNameIndex& layers,
                                  ObserveAppId&& observeAppId,
                                  ObserveLayer&& observeLayer,
                                  DRW::DwgEedLayerByteOrder order) {
    for (const auto& pending : record.pendingAppIdResolutions) {
        if (pending.indexInExtData >= record.extData.size()
            || record.extData[pending.indexInExtData] == nullptr)
            return false;
        const auto found = appIds.find(pending.handleRef);
        if (found != appIds.end() && found->second == nullptr)
            return false;
        char fallback[24];
        std::snprintf(fallback, sizeof(fallback), "ACAD_%X", pending.handleRef);
        record.extData[pending.indexInExtData]->addString(1001,
            found == appIds.end() ? UTF8STRING(fallback) : *found->second);
        if (!observeAppId(pending.handleRef,
                          *record.extData[pending.indexInExtData]->content.s))
            return false;
    }
    record.pendingAppIdResolutions.clear();
    if (order == DRW::DwgEedLayerByteOrder::BigEndian) {
        for (auto* value : record.extData) {
            if (!value || value->code() != 1003 || !value->isLayerRef()
                || value->rawDwgLayerReference() == 0u) continue;
            const auto handle = dwgEed::layerHandle(value->rawDwgLayerReference(), order);
            if (handle != 0u && handle <= (std::numeric_limits<std::uint32_t>::max)()) {
                const auto found = layers.find(static_cast<std::uint32_t>(handle));
                if (found != layers.end()) {
                    if (found->second == nullptr) return false;
                    if (!found->second->empty()) value->setLayerRefName(*found->second);
                }
            }
            if (!value->content.s || !observeLayer(handle, *value->content.s)) return false;
        }
    } else {
        for (const auto& pending : record.pendingLayerRefResolutions) {
            if (pending.indexInExtData >= record.extData.size()
                || record.extData[pending.indexInExtData] == nullptr)
                return false;
            const auto found = layers.find(pending.handleRef);
            if (found != layers.end()) {
                if (found->second == nullptr)
                    return false;
                if (!found->second->empty())
                    record.extData[pending.indexInExtData]->setLayerRefName(*found->second);
            }
            if (!observeLayer(pending.handleRef,
                    *record.extData[pending.indexInExtData]->content.s))
                return false;
        }
    }
    record.pendingLayerRefResolutions.clear();
    // Wide EED layer references are intentionally not queued into the 32-bit
    // layer map. Preserve that raw value and its unqualified dependency; never
    // match a truncated low-word alias or infer a layer from the hex spelling.
    for (const auto* value : record.extData) {
        if (order == DRW::DwgEedLayerByteOrder::LegacyLittleEndian
            && value && value->code() == 1003
            && value->rawDwgLayerReference() > (std::numeric_limits<std::uint32_t>::max)()
            && (!value->content.s || !observeLayer(value->rawDwgLayerReference(), *value->content.s)))
            return false;
    }
    return true;
}

bool standardDwgVariantEqual(const DRW_Variant& left, const DRW_Variant& right,
                             DRW::Version version) noexcept {
    return retainedVariantEqual(left, right)
        && left.canReplayDwgRawLayerReference(version)
            == right.canReplayDwgRawLayerReference(version)
        && left.rawDwgLayerReference() == right.rawDwgLayerReference();
}

bool standardDwgCommonEqual(const DRW_TableEntry& left,
                            const DRW_TableEntry& right,
                            DRW::Version version, bool compareName = true) noexcept {
    if (left.tType != right.tType || left.handle != right.handle
        || left.parentHandle != right.parentHandle
        || (compareName && left.name != right.name)
        || left.flags != right.flags || left.xDictHandle != right.xDictHandle
        || left.reactorHandles != right.reactorHandles
        || left.reactorCount() != right.reactorCount()
        || left.extensionDictionaryFlag() != right.extensionDictionaryFlag()
        || left.hasDataStorageBinaryData() != right.hasDataStorageBinaryData()
        || left.hasDwgCommonLinkTail() != right.hasDwgCommonLinkTail()
        || !left.pendingAppIdResolutions.empty() || !right.pendingAppIdResolutions.empty()
        || !left.pendingLayerRefResolutions.empty() || !right.pendingLayerRefResolutions.empty()
        || left.appData.size() != right.appData.size()
        || left.extData.size() != right.extData.size())
        return false;
    auto leftGroup = left.appData.begin();
    auto rightGroup = right.appData.begin();
    for (; leftGroup != left.appData.end(); ++leftGroup, ++rightGroup) {
        if (leftGroup->size() != rightGroup->size())
            return false;
        auto a = leftGroup->begin();
        auto b = rightGroup->begin();
        for (; a != leftGroup->end(); ++a, ++b) {
            if (!standardDwgVariantEqual(*a, *b, version))
                return false;
        }
    }
    for (std::size_t index = 0; index < left.extData.size(); ++index) {
        const auto* a = left.extData[index];
        const auto* b = right.extData[index];
        if ((a == nullptr) != (b == nullptr)
            || (a != nullptr && !standardDwgVariantEqual(*a, *b, version)))
            return false;
    }
    return true;
}

bool associativeHandleRefsEqual(
        const std::vector<DRW_AssociativeHandleRef>& left,
        const std::vector<DRW_AssociativeHandleRef>& right) noexcept {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0u; index < left.size(); ++index) {
        if (left[index].m_isOwned != right[index].m_isOwned
            || left[index].m_handle != right[index].m_handle)
            return false;
    }
    return true;
}

bool associativeVariableSourceModelEqual(
        const DRW_AssociativeObject& left,
        const DRW_AssociativeObject& right) noexcept {
    return standardDwgCommonEqual(left, right, DRW::AC1024)
        && left.m_recordName == right.m_recordName
        && left.m_classVersion == right.m_classVersion
        && left.m_status == right.m_status
        && left.m_geometryStatus == right.m_geometryStatus
        && left.m_owningNetworkHandle == right.m_owningNetworkHandle
        && left.m_actionBodyHandle == right.m_actionBodyHandle
        && left.m_actionIndex == right.m_actionIndex
        && left.m_maxDependencyIndex == right.m_maxDependencyIndex
        && associativeHandleRefsEqual(left.m_dependencies,
                                      right.m_dependencies)
        && associativeHandleRefsEqual(left.m_actions, right.m_actions)
        && left.m_ownedParams == right.m_ownedParams
        && left.m_ownedActions == right.m_ownedActions
        && left.m_variableOwnedDependenciesParsed
            == right.m_variableOwnedDependenciesParsed
        && associativeHandleRefsEqual(left.m_variableOwnedDependencies,
                                      right.m_variableOwnedDependencies)
        && left.m_variableSuffixMarkerPresent
            == right.m_variableSuffixMarkerPresent
        && left.m_variableSuffixMarker == right.m_variableSuffixMarker
        && left.m_associativeVariableFieldsParsed
            == right.m_associativeVariableFieldsParsed
        && left.m_associativeVariableWireComplete
            == right.m_associativeVariableWireComplete
        && left.m_variableClassVersion == right.m_variableClassVersion
        && left.m_variableName == right.m_variableName
        && left.m_variableExpression == right.m_variableExpression
        && left.m_variableEvaluator == right.m_variableEvaluator
        && left.m_variableDescription == right.m_variableDescription
        && left.m_variableValueParsed == right.m_variableValueParsed
        && left.m_variableValueCode == right.m_variableValueCode
        && left.m_variableValueKind == right.m_variableValueKind
        && retainedDoubleEqual(left.m_variableValueReal,
                               right.m_variableValueReal)
        && left.m_variableValueInt32 == right.m_variableValueInt32
        && left.m_variableHasT78 == right.m_variableHasT78
        && left.m_variableT78 == right.m_variableT78
        && left.m_variableB290 == right.m_variableB290
        && retainedAssociativePrefixStatusesEqual(
            left.m_prefixStatuses, right.m_prefixStatuses);
}

bool associativeNetworkSourceModelEqual(
        const DRW_AssociativeObject& left,
        const DRW_AssociativeObject& right) noexcept {
    return standardDwgCommonEqual(left, right, DRW::AC1024)
        && left.m_recordName == right.m_recordName
        && left.m_classVersion == right.m_classVersion
        && left.m_status == right.m_status
        && left.m_geometryStatus == right.m_geometryStatus
        && left.m_owningNetworkHandle == right.m_owningNetworkHandle
        && left.m_actionBodyHandle == right.m_actionBodyHandle
        && left.m_actionIndex == right.m_actionIndex
        && left.m_maxDependencyIndex == right.m_maxDependencyIndex
        && associativeHandleRefsEqual(left.m_dependencies,
                                      right.m_dependencies)
        && associativeHandleRefsEqual(left.m_actions, right.m_actions)
        && left.m_ownedParams == right.m_ownedParams
        && left.m_ownedActions == right.m_ownedActions
        && left.m_networkVersion == right.m_networkVersion
        && left.m_networkActionIndex == right.m_networkActionIndex
        && left.m_networkFieldsParsed == right.m_networkFieldsParsed
        && retainedAssociativePrefixStatusesEqual(
            left.m_prefixStatuses, right.m_prefixStatuses);
}

bool associativeConstraintCoordEqual(
        const DRW_Coord& left, const DRW_Coord& right) noexcept {
    return retainedDoubleEqual(left.x, right.x)
        && retainedDoubleEqual(left.y, right.y)
        && retainedDoubleEqual(left.z, right.z);
}

template <class Mapper>
bool associativeConstraintNodeModelEqual(
        const DRW_AssociativeConstraintNode& source,
        const DRW_AssociativeConstraintNode& actual,
        Mapper& mapHandle, int* failure = nullptr) noexcept {
    const auto mappedReference = [&mapHandle](bool present,
                                               std::uint64_t sourceHandle,
                                               std::uint64_t actualHandle) {
        if (!present)
            return sourceHandle == actualHandle;
        if (sourceHandle > (std::numeric_limits<std::uint32_t>::max)()
            || actualHandle > (std::numeric_limits<std::uint32_t>::max)())
            return false;
        std::uint32_t mapped = 0u;
        return mapHandle(static_cast<std::uint32_t>(sourceHandle), mapped)
            && mapped == actualHandle;
    };
    const bool scalarFields = source.m_className == actual.m_className
        && source.m_nodeId == actual.m_nodeId
        && source.m_connections == actual.m_connections
        && source.m_dataKind == actual.m_dataKind
        && source.m_ownerId == actual.m_ownerId
        && source.m_isImplied == actual.m_isImplied
        && source.m_hasActiveFlag == actual.m_hasActiveFlag
        && source.m_isActive == actual.m_isActive
        && source.m_hasDatumLineIndex == actual.m_hasDatumLineIndex
        && source.m_datumLineIndex == actual.m_datumLineIndex
        && source.m_geometryNodeId == actual.m_geometryNodeId
        && source.m_hasPoint == actual.m_hasPoint
        && source.m_isRay == actual.m_isRay
        && source.m_directionType == actual.m_directionType
        && source.m_radiusDiameterMode == actual.m_radiusDiameterMode
        && source.m_hasDistance == actual.m_hasDistance
        && source.m_hasReserved == actual.m_hasReserved
        && source.m_pointType == actual.m_pointType
        && source.m_pointIndex == actual.m_pointIndex
        && source.m_curveNodeId == actual.m_curveNodeId
        && source.m_classDataParsed == actual.m_classDataParsed
        && source.m_hasRigidSetReservedFlag
            == actual.m_hasRigidSetReservedFlag
        && source.m_rigidSetReservedFlag == actual.m_rigidSetReservedFlag
        && source.m_hasRigidSetTransform == actual.m_hasRigidSetTransform
        && source.m_rigidSetGeometryIds == actual.m_rigidSetGeometryIds;
    const bool referenceFields =
        source.m_hasGeometryDependency == actual.m_hasGeometryDependency
        && source.m_geometryDependencyCode
            == actual.m_geometryDependencyCode
        && mappedReference(source.m_hasGeometryDependency,
                           source.m_geometryDependencyHandle,
                           actual.m_geometryDependencyHandle)
        && source.m_hasValueDependencyHandle
            == actual.m_hasValueDependencyHandle
        && source.m_valueDependencyCode == actual.m_valueDependencyCode
        && mappedReference(source.m_hasValueDependencyHandle,
                           source.m_valueDependencyHandle,
                           actual.m_valueDependencyHandle)
        && source.m_hasDimensionDependencyHandle
            == actual.m_hasDimensionDependencyHandle
        && source.m_dimensionDependencyCode
            == actual.m_dimensionDependencyCode
        && mappedReference(source.m_hasDimensionDependencyHandle,
                           source.m_dimensionDependencyHandle,
                           actual.m_dimensionDependencyHandle);
    const bool payloadFields =
        associativeConstraintCoordEqual(source.m_point, actual.m_point)
        && associativeConstraintCoordEqual(source.m_center, actual.m_center)
        && associativeConstraintCoordEqual(source.m_normal, actual.m_normal)
        && associativeConstraintCoordEqual(source.m_direction,
                                             actual.m_direction)
        && retainedDoubleEqual(source.m_radius, actual.m_radius)
        && retainedDoubleEqual(source.m_startParameter,
                               actual.m_startParameter)
        && retainedDoubleEqual(source.m_endParameter,
                               actual.m_endParameter)
        && associativeConstraintCoordEqual(source.m_distance,
                                             actual.m_distance)
        && retainedDoubleEqual(source.m_reserved, actual.m_reserved)
        && associativeConstraintCoordEqual(source.m_startPoint,
                                             actual.m_startPoint)
        && associativeConstraintCoordEqual(source.m_endPoint,
                                             actual.m_endPoint);
    bool transformFields = true;
    for (std::size_t index = 0u;
         index < source.m_rigidSetTransform.size(); ++index)
        transformFields = transformFields
            && retainedDoubleEqual(source.m_rigidSetTransform[index],
                                   actual.m_rigidSetTransform[index]);
    if (!scalarFields || !referenceFields || !payloadFields
        || !transformFields) {
        if (failure != nullptr)
            *failure = !scalarFields ? 1 : !referenceFields ? 2
                : !payloadFields ? 3 : 4;
        return false;
    }
    return true;
}

template <class Mapper>
bool associativeConstraintGroupTypedEqual(
        const DRW_AssociativeObject& source,
        const DRW_AssociativeObject& actual, Mapper& mapHandle,
        bool comparePrefixStatuses) noexcept {
    const auto mappedHandle = [&mapHandle](std::uint32_t sourceHandle,
                                            std::uint32_t actualHandle) {
        if (sourceHandle == DRW::NoHandle
            || actualHandle == DRW::NoHandle)
            return sourceHandle == actualHandle;
        std::uint32_t mapped = 0u;
        return mapHandle(sourceHandle, mapped) && mapped == actualHandle;
    };
    const auto mappedRefList = [&mapHandle](
            const std::vector<DRW_AssociativeHandleRef>& sourceRefs,
            const std::vector<DRW_AssociativeHandleRef>& actualRefs) {
        if (sourceRefs.size() != actualRefs.size())
            return false;
        for (std::size_t index = 0u; index < sourceRefs.size(); ++index) {
            std::uint32_t mapped = 0u;
            if (sourceRefs[index].m_isOwned
                    != actualRefs[index].m_isOwned
                || !mapHandle(sourceRefs[index].m_handle, mapped)
                || mapped != actualRefs[index].m_handle)
                return false;
        }
        return true;
    };
    const auto mappedHandleList = [&mapHandle](
            const std::vector<std::uint32_t>& sourceHandles,
            const std::vector<std::uint32_t>& actualHandles) {
        if (sourceHandles.size() != actualHandles.size())
            return false;
        for (std::size_t index = 0u; index < sourceHandles.size(); ++index) {
            std::uint32_t mapped = 0u;
            if (!mapHandle(sourceHandles[index], mapped)
                || mapped != actualHandles[index])
                return false;
        }
        return true;
    };
    if (source.m_recordName != actual.m_recordName
        || source.m_classVersion != actual.m_classVersion
        || source.m_constraintGroupBodyParsed
            != actual.m_constraintGroupBodyParsed
        || source.m_constraintGroupVersion != actual.m_constraintGroupVersion
        || source.m_constraintGroupFlag != actual.m_constraintGroupFlag
        || !mappedHandle(source.m_constraintGroupReference,
                         actual.m_constraintGroupReference)
        || source.m_constraintActionCount != actual.m_constraintActionCount
        || source.m_constraintActionsParsed
            != actual.m_constraintActionsParsed
        || !mappedHandleList(source.m_constraintActions,
                             actual.m_constraintActions)
        || source.m_constraintNextNodeIdRead
            != actual.m_constraintNextNodeIdRead
        || source.m_constraintNextNodeId != actual.m_constraintNextNodeId
        || source.m_constraintNodeCount != actual.m_constraintNodeCount
        || source.m_constraintNodesParsed != actual.m_constraintNodesParsed
        || source.m_constraintNodes.size() != actual.m_constraintNodes.size()
        || source.m_status != actual.m_status
        || source.m_geometryStatus != actual.m_geometryStatus
        || !mappedHandle(source.m_owningNetworkHandle,
                         actual.m_owningNetworkHandle)
        || !mappedHandle(source.m_actionBodyHandle, actual.m_actionBodyHandle)
        || source.m_actionIndex != actual.m_actionIndex
        || source.m_maxDependencyIndex != actual.m_maxDependencyIndex
        || !mappedRefList(source.m_dependencies, actual.m_dependencies)
        || !mappedRefList(source.m_actions, actual.m_actions)
        || !mappedHandleList(source.m_ownedParams, actual.m_ownedParams)
        || !mappedHandleList(source.m_ownedActions, actual.m_ownedActions))
        return false;
    for (std::size_t index = 0u; index < source.m_constraintWorkplane.size();
         ++index)
        if (!associativeConstraintCoordEqual(
                source.m_constraintWorkplane[index],
                actual.m_constraintWorkplane[index]))
            return false;
    for (std::size_t index = 0u; index < source.m_constraintNodes.size();
         ++index)
        if (!associativeConstraintNodeModelEqual(
                source.m_constraintNodes[index], actual.m_constraintNodes[index],
                mapHandle))
            return false;
    return !comparePrefixStatuses
        || retainedAssociativePrefixStatusesEqual(
            source.m_prefixStatuses, actual.m_prefixStatuses);
}

bool associativeConstraintGroupSourceModelEqual(
        const DRW_AssociativeObject& left,
        const DRW_AssociativeObject& right) noexcept {
    const auto identity = [](std::uint32_t source,
                             std::uint32_t& actual) {
        actual = source;
        return true;
    };
    return standardDwgCommonEqual(left, right, DRW::AC1024)
        && associativeConstraintGroupTypedEqual(left, right, identity, true);
}

bool associativeDimensionDependencySourceModelEqual(
        const DRW_AssociativeObject& left,
        const DRW_AssociativeObject& right) noexcept {
    return standardDwgCommonEqual(left, right, DRW::AC1024)
        && left.m_recordName == right.m_recordName
        && left.m_classVersion == right.m_classVersion
        && left.m_status == right.m_status
        && left.m_dependencyFieldsParsed == right.m_dependencyFieldsParsed
        && left.m_dependencyWireComplete == right.m_dependencyWireComplete
        && left.m_dependencyIsRead == right.m_dependencyIsRead
        && left.m_dependencyIsWrite == right.m_dependencyIsWrite
        && left.m_dependencyIsAttachedToObject
            == right.m_dependencyIsAttachedToObject
        && left.m_dependencyIsDelegatingToOwningAction
            == right.m_dependencyIsDelegatingToOwningAction
        && left.m_dependencyOrder == right.m_dependencyOrder
        && left.m_dependencyNamePresent == right.m_dependencyNamePresent
        && left.m_dependencyName == right.m_dependencyName
        && left.m_dependencyHandle == right.m_dependencyHandle
        && left.m_readDependencyHandle == right.m_readDependencyHandle
        && left.m_dependencyNodeHandle == right.m_dependencyNodeHandle
        && left.m_writeDependencyHandle == right.m_writeDependencyHandle
        && left.m_dependencyBodyHandle == right.m_dependencyBodyHandle
        && left.m_dependencyBodyId == right.m_dependencyBodyId
        && retainedAssociativePrefixStatusesEqual(
            left.m_prefixStatuses, right.m_prefixStatuses);
}

bool associativeDimensionDependencyBodySourceModelEqual(
        const DRW_AssociativeObject& left,
        const DRW_AssociativeObject& right) noexcept {
    return standardDwgCommonEqual(left, right, DRW::AC1024)
        && left.m_recordName == right.m_recordName
        && left.m_dimensionDependencyBodyParsed
            == right.m_dimensionDependencyBodyParsed
        && left.m_dependencyBodyVersion == right.m_dependencyBodyVersion
        && left.m_dimBaseVersion == right.m_dimBaseVersion
        && left.m_classVersion == right.m_classVersion
        && retainedAssociativePrefixStatusesEqual(
            left.m_prefixStatuses, right.m_prefixStatuses);
}

bool associativeDxfReplayModelEqual(
        const DRW_AssociativeObject& left,
        const DRW_AssociativeObject& right) noexcept {
    if (left.m_recordName != right.m_recordName)
        return false;
    if (left.m_recordName == "ACDBASSOCNETWORK")
        return associativeNetworkSourceModelEqual(left, right);
    if (left.m_recordName == "ACDBASSOC2DCONSTRAINTGROUP")
        return associativeConstraintGroupSourceModelEqual(left, right);
    if (left.m_recordName == "ACDBASSOCVARIABLE")
        return associativeVariableSourceModelEqual(left, right);
    if (left.m_recordName == "ACDBASSOCGEOMDEPENDENCY")
        return retainedAssociativeGeometrySourceEqual(left, right);
    if (left.m_recordName == "ACDBASSOCVALUEDEPENDENCY")
        return retainedAssociativeValueSourceEqual(left, right);
    if (left.m_recordName == "ACDBASSOCDEPENDENCY")
        return associativeDimensionDependencySourceModelEqual(left, right);
    if (left.m_recordName == "ASSOCDIMDEPENDENCYBODY"
        || left.m_recordName == "ACDBASSOCDIMDEPENDENCYBODY")
        return associativeDimensionDependencyBodySourceModelEqual(
            left, right);
    return false;
}

bool visualStyleModelEqual(const DRW_VisualStyle& lhs,
                           const DRW_VisualStyle& rhs,
                           DRW::Version version) noexcept {
    if (!standardDwgCommonEqual(lhs, rhs, version, true)
        || lhs.desc != rhs.desc || lhs.type != rhs.type
        || lhs.m_bodyDecoded != rhs.m_bodyDecoded)
        return false;
    const DRW_VisualStyleBody& a = lhs.m_body;
    const DRW_VisualStyleBody& b = rhs.m_body;
    const std::array<int, 35> aIntegers{{
        a.faceLightingModel, a.faceLightingQuality, a.faceColorMode,
        a.faceModifier, a.faceMonoColor, a.edgeModel, a.edgeStyle,
        a.edgeIntersectionColor, a.edgeObscuredColor, a.edgeObscuredLtype,
        a.edgeIntersectionLtype, a.edgeModifier, a.edgeColor, a.edgeWidth,
        a.edgeOverhang, a.edgeJitter, a.edgeSilhouetteColor,
        a.edgeSilhouetteWidth, a.edgeHaloGap, a.edgeIsolines,
        a.edgeStyleApply, a.displaySettings, a.displayShadowType,
        a.extLightingModel, a.blProp25, a.blProp28, a.blProp2a,
        a.blProp2b, a.blProp30, a.blProp32, a.cProp29, a.cProp2c,
        a.cProp33, a.edgeWiggle, a.m_encoding.sourceIsolines}};
    const std::array<int, 35> bIntegers{{
        b.faceLightingModel, b.faceLightingQuality, b.faceColorMode,
        b.faceModifier, b.faceMonoColor, b.edgeModel, b.edgeStyle,
        b.edgeIntersectionColor, b.edgeObscuredColor, b.edgeObscuredLtype,
        b.edgeIntersectionLtype, b.edgeModifier, b.edgeColor, b.edgeWidth,
        b.edgeOverhang, b.edgeJitter, b.edgeSilhouetteColor,
        b.edgeSilhouetteWidth, b.edgeHaloGap, b.edgeIsolines,
        b.edgeStyleApply, b.displaySettings, b.displayShadowType,
        b.extLightingModel, b.blProp25, b.blProp28, b.blProp2a,
        b.blProp2b, b.blProp30, b.blProp32, b.cProp29, b.cProp2c,
        b.cProp33, b.edgeWiggle, b.m_encoding.sourceIsolines}};
    const std::array<bool, 15> aBooleans{{
        a.edgeDoHidePrecision, a.internalOnly, a.hasR2013bExpansion,
        a.bProp1c, a.bProp1d, a.bProp1e, a.bProp1f, a.bProp20,
        a.bProp21, a.bProp22, a.bProp23, a.bProp24, a.bProp2d,
        a.bProp31, a.bProp37}};
    const std::array<bool, 15> bBooleans{{
        b.edgeDoHidePrecision, b.internalOnly, b.hasR2013bExpansion,
        b.bProp1c, b.bProp1d, b.bProp1e, b.bProp1f, b.bProp20,
        b.bProp21, b.bProp22, b.bProp23, b.bProp24, b.bProp2d,
        b.bProp31, b.bProp37}};
    const std::array<double, 11> aDoubles{{
        a.faceOpacity, a.faceSpecular, a.edgeCreaseAngle, a.edgeOpacity,
        a.displayBrightness, a.legacyReserved, a.bdProp26, a.bdProp27, a.bdProp34,
        a.bdProp38, a.bdProp39}};
    const std::array<double, 11> bDoubles{{
        b.faceOpacity, b.faceSpecular, b.edgeCreaseAngle, b.edgeOpacity,
        b.displayBrightness, b.legacyReserved, b.bdProp26, b.bdProp27, b.bdProp34,
        b.bdProp38, b.bdProp39}};
    if (aIntegers != bIntegers || aBooleans != bBooleans
        || a.hasLegacyReserved != b.hasLegacyReserved
        || a.strokes != b.strokes
        || a.m_encoding.companions != b.m_encoding.companions
        || a.m_encoding.companionCount != b.m_encoding.companionCount
        || a.m_encoding.colorCount != b.m_encoding.colorCount
        || a.m_encoding.hasSourceIsolines
            != b.m_encoding.hasSourceIsolines)
        return false;
    for (std::size_t index = 0u; index < aDoubles.size(); ++index)
        if (!retainedDoubleEqual(aDoubles[index], bDoubles[index]))
            return false;
    for (std::size_t index = 0u; index < a.m_encoding.colors.size(); ++index) {
        const DRW_VisualStyleColor& left = a.m_encoding.colors[index];
        const DRW_VisualStyleColor& right = b.m_encoding.colors[index];
        if (left.present != right.present || left.modern != right.modern
            || left.rawIndex != right.rawIndex || left.rawRgb != right.rawRgb
            || left.cmcIndex != right.cmcIndex
            || left.flags != right.flags
            || left.normalizedIndex != right.normalizedIndex
            || left.name != right.name || left.bookName != right.bookName)
            return false;
    }
    return true;
}

} // namespace

namespace {
constexpr std::uint32_t kAerialVisualStyleDictionary = 0x99u;
constexpr std::size_t kAerialVisualStyleCount = 27u;
}

void dx_iface::retainAerialDwgVisualStylePublication(const DRW_DwgFramePublication& event) noexcept {
    if (event.m_version != DRW::AC1024 || event.m_parentHandle != kAerialVisualStyleDictionary
        || (event.m_recordName != "VISUALSTYLE" && event.m_className != "AcDbVisualStyle")
        || typeid(*this) != typeid(dx_iface) || cData == nullptr
        || m_classEvidenceReadData != cData || m_classEvidenceReadAttempt == 0u
        || cData->m_classEvidenceOwner != this
        || cData->m_classEvidenceAttempt != m_classEvidenceReadAttempt
        || cData->m_classEvidenceGeneration != cData->importGeneration
        || m_dwgAerialVisualStyleCaptureFailed)
        return;
    try {
        if (m_dwgAerialVisualStyleSources.size() < kAerialVisualStyleCount
            && event.m_handle != 0u && event.m_handle != DRW::NoHandle
            && event.m_recordName == "VISUALSTYLE" && event.m_className == "AcDbVisualStyle"
            && event.m_controlHandles.empty()) {
            AerialDwgVisualStyleSource source;
            source.frame = {event, cData->importGeneration, m_classEvidenceReadAttempt};
            if (m_dwgAerialVisualStyleSources.emplace(event.m_handle, std::move(source)).second)
                return;
        }
    } catch (...) {}
    m_dwgAerialVisualStyleCaptureFailed = true;
    m_dwgAerialVisualStyleSources.clear();
}

bool dx_iface::requiresAc1024AerialDwgVisualStyleProof(const dx_data& data) const noexcept {
    if (data.sourceFormat != dx_source_format::DWG || data.sourceVersion != DRW::AC1024)
        return false;
    if (m_dwgAerialVisualStyleReadOwner == &data)
        return true;
    const auto& nod = data.namedObjectDictionary;
    if (!data.hasNamedObjectDictionary || nod.handle != 0xCu
        || data.visualStyles.size() != kAerialVisualStyleCount
        || std::none_of(nod.m_entries.begin(), nod.m_entries.end(), [](const auto& entry) {
            return entry.m_name == "ACAD_VISUALSTYLE" && entry.m_handle == kAerialVisualStyleDictionary;
        }))
        return false;
    const auto* dictionary = uniqueDwgSourceRecord(data.dictionaries, kAerialVisualStyleDictionary);
    return dictionary && std::any_of(dictionary->m_entries.begin(), dictionary->m_entries.end(),
        [](const auto& entry) { return entry.m_name == "*A1" && entry.m_handle == 0x19Au; });
}

void dx_iface::finishAerialDwgVisualStyleSource() noexcept {
    if (cData == nullptr || typeid(*this) != typeid(dx_iface)
        || !requiresAc1024AerialDwgVisualStyleProof(*cData)) {
        m_dwgAerialVisualStyleSources.clear();
        return;
    }
    // A recognized graph with missing source evidence cannot use the older
    // typed-only write proof. Keep the importer binding even in that case.
    m_dwgAerialVisualStyleReadOwner = cData;
    try {
        const auto* dictionary = uniqueDwgSourceRecord(cData->dictionaries, kAerialVisualStyleDictionary);
        if (!dictionary || m_dwgAerialVisualStyleCaptureFailed
            || m_dwgAerialVisualStyleSources.size() != kAerialVisualStyleCount)
            return;
        const auto* rawDictionary = boundAc1024DwgStandardObject(*cData, *dictionary, dwgObjType::DICTIONARY);
        if (!rawDictionary || !dx_ac1024_visualstyle_wire::observeDictionary(*rawDictionary, *dictionary))
            return;
        m_dwgAerialVisualStyleDictionaryBody = rawDictionary->m_rawBytes;
        for (const auto& style : cData->visualStyles) {
            auto source = m_dwgAerialVisualStyleSources.find(style.handle);
            if (source == m_dwgAerialVisualStyleSources.end() || source->second.model)
                return;
            const auto* raw = boundAc1024DwgClassObject(*cData, style.handle, source->second.frame, nullptr);
            if (!raw || !dx_ac1024_visualstyle_wire::observeStyle(*raw, style))
                return;
            source->second.model = style;
            source->second.body = raw->m_rawBytes;
        }
    } catch (...) { m_dwgAerialVisualStyleCaptureFailed = true; }
}

bool dx_iface::hasQualifiedAc1024AerialDwgVisualStyles(const dx_data& data,
                                                       DRW_Class* outputClass) const noexcept {
    if (m_dwgAerialVisualStyleReadOwner != &data || m_dwgAerialVisualStyleCaptureFailed
        || data.visualStyles.size() != kAerialVisualStyleCount
        || m_dwgAerialVisualStyleSources.size() != kAerialVisualStyleCount)
        return false;
    try {
        const auto* dictionary = uniqueDwgSourceRecord(data.dictionaries, kAerialVisualStyleDictionary);
        if (!dictionary || dictionary->parentHandle != 0xCu || dictionary->hardOwner != 0
            || dictionary->m_entries.size() != kAerialVisualStyleCount
            || !hasAc1024DwgRootMember(data, "ACAD_VISUALSTYLE", kAerialVisualStyleDictionary)
            || !data.hasCompleteDwgDictionaryEntry(kAerialVisualStyleDictionary, "*A1", 0x19Au))
            return false;
        const auto* rawDictionary = boundAc1024DwgStandardObject(data, *dictionary, dwgObjType::DICTIONARY);
        if (!rawDictionary || m_dwgAerialVisualStyleDictionaryBody.empty()
            || rawDictionary->m_rawBytes != m_dwgAerialVisualStyleDictionaryBody)
            return false;
        const auto& dictionaryEvent = data.m_standardDwgObjectFrames.at(
            {data.importGeneration, kAerialVisualStyleDictionary}).publication;
        const auto classOrdinal = m_dwgAerialVisualStyleSources.begin()->second.frame.publication.m_classStreamOrdinal;
        std::set<std::uint64_t> ordinals{dictionaryEvent.m_sourceMapOrdinal};
        std::set<std::pair<DRW_DwgFrameOffsetSpace, std::uint64_t>> locations{
            {dictionaryEvent.m_sourceOffsetSpace, dictionaryEvent.m_sourceOffset}};
        std::set<std::string_view> names;
        std::set<std::uint32_t> members;
        DRW_Class row;
        for (const auto& entry : dictionary->m_entries) {
            const auto* style = uniqueDwgSourceRecord(data.visualStyles, entry.m_handle);
            const auto source = m_dwgAerialVisualStyleSources.find(entry.m_handle);
            if (!style || source == m_dwgAerialVisualStyleSources.end() || !source->second.model
                || entry.m_name.empty() || !names.insert(entry.m_name).second
                || !members.insert(entry.m_handle).second
                || style->parentHandle != kAerialVisualStyleDictionary || style->xDictHandle != 0u
                || (entry.m_handle == 0x19Au && (entry.m_name != "*A1" || style->desc != "*"))
                || !visualStyleModelEqual(*source->second.model, *style, DRW::AC1024))
                return false;
            const auto& receipt = source->second.frame;
            const auto& event = receipt.publication;
            const auto* raw = boundAc1024DwgClassObject(data, entry.m_handle, receipt, &row);
            if (!raw || raw->m_objectType != 506u || raw->m_recordName != "VISUALSTYLE"
                || raw->m_className != "AcDbVisualStyle" || raw->m_classAppName != "ObjectDBX Classes"
                || source->second.body.empty() || raw->m_rawBytes != source->second.body
                || !classOrdinal || classOrdinal != event.m_classStreamOrdinal
                || !ordinals.insert(event.m_sourceMapOrdinal).second
                || !locations.emplace(event.m_sourceOffsetSpace, event.m_sourceOffset).second)
                return false;
        }
        if (outputClass) {
            row.instanceCount = static_cast<int>(kAerialVisualStyleCount);
            *outputClass = std::move(row);
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::prepareDxfVisualStyles(DRW::Version version,
                                     bool binary) noexcept {
    m_dxfVisualStyles.clear();
    m_dxfVisualStyleOwner = nullptr;
    m_dxfVisualStyleGeneration = 0u;
    m_dxfVisualStyleOutputVersion = DRW::UNKNOWNV;
    m_dxfVisualStyleOutputBinary = false;
    m_dxfVisualStylesInspected = false;
    m_dxfVisualStyleOutputBytes = 0u;
    if (cData == nullptr || m_extensionVisualStyleHandles.empty()
        || cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024))
        return true;
    if (version != cData->sourceVersion
        || !cData->hasCompleteDwgVisualStyleSourceProfile()
        || (requiresAc1024AerialDwgVisualStyleProof(*cData)
            && !hasQualifiedAc1024AerialDwgVisualStyles(*cData))
        || m_extensionVisualStyleHandles.size() != cData->visualStyles.size()
        || m_extensionVisualStyleHandles.size()
            > dx_data::kMaxVisualStyleTypedRetainedRecords)
        return false;

    try {
        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionVisualStyleHandles.size());
        for (std::uint32_t handle : m_extensionVisualStyleHandles)
            if (handle == 0u || handle == DRW::NoHandle
                || !selected.insert(handle).second)
                return false;

        std::size_t retainedBytes = 0u;
        for (const DRW_VisualStyle& style : cData->visualStyles) {
            if (selected.erase(style.handle) != 1u)
                return false;
            DxfVisualStyleWriteSource source;
            source.model = style;
            if (!buildDwgVisualStyleRaw(cData->sourceVersion, style,
                                        source.output))
                return false;
            std::size_t modelBytes = 0u;
            std::size_t outputBytes = 0u;
            if (!estimateVisualStyleTypedBytes(source.model, modelBytes)
                || !estimateRawDxfObjectBytes(source.output, outputBytes)
                || modelBytes > dx_data::kMaxVisualStyleTypedRetainedBytes
                                   - retainedBytes)
                return false;
            retainedBytes += modelBytes;
            if (outputBytes
                    > dx_data::kMaxVisualStyleTypedRetainedBytes
                        - retainedBytes)
                return false;
            retainedBytes += outputBytes;
            if (!m_dxfVisualStyles.emplace(style.handle,
                                           std::move(source)).second)
                return false;
        }
        if (!selected.empty()
            || m_dxfVisualStyles.size() != m_extensionVisualStyleHandles.size())
            return false;
        m_dxfVisualStyleOwner = cData;
        m_dxfVisualStyleGeneration = cData->importGeneration;
        m_dxfVisualStyleOutputVersion = version;
        m_dxfVisualStyleOutputBinary = binary;
        m_dxfVisualStyleOutputBytes = retainedBytes;
        return hasUnchangedDxfVisualStyles();
    } catch (...) {
        m_dxfVisualStyles.clear();
        m_dxfVisualStyleOwner = nullptr;
        m_dxfVisualStyleOutputBytes = 0u;
        return false;
    }
}

bool dx_iface::hasUnchangedDxfVisualStyles() const noexcept {
    if (m_dxfVisualStyles.empty())
        return m_dxfVisualStyleOwner == nullptr
            && m_dxfVisualStyleOutputBytes == 0u;
    if (cData == nullptr || m_dxfVisualStyleOwner != cData
        || m_dxfVisualStyleGeneration != cData->importGeneration
        || m_dxfVisualStyleOutputVersion != cData->sourceVersion
        || (dxfW != nullptr
            && dxfW->getVersion() != cData->sourceVersion)
        || cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024)
        || !cData->hasCompleteDwgVisualStyleSourceProfile()
        || (requiresAc1024AerialDwgVisualStyleProof(*cData)
            && !hasQualifiedAc1024AerialDwgVisualStyles(*cData))
        || cData->visualStyles.size() != m_dxfVisualStyles.size()
        || m_extensionVisualStyleHandles.size() != m_dxfVisualStyles.size()
        || m_dxfVisualStyleOutputBytes
            > dx_data::kMaxVisualStyleTypedRetainedBytes)
        return false;
    try {
        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionVisualStyleHandles.size());
        for (std::uint32_t handle : m_extensionVisualStyleHandles)
            if (!selected.insert(handle).second
                || m_dxfVisualStyles.count(handle) != 1u)
                return false;
        for (const DRW_VisualStyle& style : cData->visualStyles) {
            const auto found = m_dxfVisualStyles.find(style.handle);
            if (found == m_dxfVisualStyles.end()
                || selected.erase(style.handle) != 1u
                || !visualStyleModelEqual(style, found->second.model,
                                           cData->sourceVersion))
                return false;
            DRW_RawDxfObject liveOutput;
            if (!buildDwgVisualStyleRaw(cData->sourceVersion, style,
                                        liveOutput)
                || !retainedRawDxfObjectsEqual(liveOutput,
                                               found->second.output))
                return false;
        }
        return selected.empty();
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDxfVisualStyles(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "VISUALSTYLE output proof rejected: " << reason
                      << '\n';
        return false;
    };
    if (m_dxfVisualStyles.empty())
        return true;
    if (m_dxfVisualStylesInspected || dxfW == nullptr
        || view.version != m_dxfVisualStyleOutputVersion
        || view.binary != m_dxfVisualStyleOutputBinary
        || !hasUnchangedDxfVisualStyles()
        || !validateVisualStyleReferences(*cData, view.version, nullptr))
        return reject("source snapshot, output format, or rooted graph changed");
    try {
        std::map<std::uint32_t, const DxfVisualStyleWriteSource*> expected;
        const auto map = [this](std::uint32_t source,
                                std::uint32_t& output) {
            const auto* context = dxfW->getWritingContext();
            if (context == nullptr
                || context->ambiguousSourceHandles.count(source) != 0u)
                return false;
            output = dxfW->remapHandle(source);
            return source == 0u
                || (output != 0u && output != DRW::NoHandle);
        };
        for (const auto& item : m_dxfVisualStyles) {
            std::uint32_t emitted = 0u;
            if (item.first != item.second.model.handle
                || !map(item.first, emitted)
                || !expected.emplace(emitted, &item.second).second)
                return reject("source-to-output handle map is ambiguous");
            std::uint32_t owner = 0u;
            if (!map(item.second.model.parentHandle, owner)
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "VISUALSTYLE", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner)
                || !dxfW->dxfWriteRecordHasIdentity(
                    owner, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(
                    owner, dxfW->remapHandle(
                        cData->namedObjectDictionary.handle)))
                return reject("record identity or dictionary owner role did not emit");
            for (std::uint32_t reactor : item.second.model.reactorHandles) {
                std::uint32_t emittedReactor = 0u;
                if (!map(reactor, emittedReactor)
                    || emittedReactor != owner
                    || dxfW->dxfWriteRecordHandleCount(emittedReactor)
                        != 1u)
                    return reject("reactor role did not resolve to its owner dictionary");
            }
        }
        if (expected.size() != m_dxfVisualStyles.size())
            return false;

        const DRW_Dictionary* aerialDictionary = nullptr;
        std::uint32_t emittedDictionary = 0u, emittedNod = 0u;
        if (requiresAc1024AerialDwgVisualStyleProof(*cData)) {
            DRW_Class row;
            aerialDictionary = uniqueDwgSourceRecord(cData->dictionaries, kAerialVisualStyleDictionary);
            if (!aerialDictionary || !hasQualifiedAc1024AerialDwgVisualStyles(*cData, &row)
                || !dxfW->dxfWriteClassMatches(row)
                || !map(aerialDictionary->handle, emittedDictionary)
                || !map(cData->namedObjectDictionary.handle, emittedNod)
                || emittedDictionary == emittedNod
                || expected.count(emittedDictionary) != 0u || expected.count(emittedNod) != 0u
                || !dxfW->dxfWriteRecordHasIdentity(emittedNod, "DICTIONARY", "OBJECTS"))
                return reject("source CLASS or emitted dictionary identity changed");
        }
        bool dictionarySeen = false, nodSeen = false;
        std::unordered_set<std::uint32_t> seen;
        bool namesMatch = true;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&](std::string_view name, std::uint32_t handle) {
                if (aerialDictionary && (handle == emittedDictionary || handle == emittedNod)) {
                    namesMatch = namesMatch && name == "DICTIONARY";
                    return true;
                }
                const bool selected = expected.count(handle) != 0u;
                if (selected && name != "VISUALSTYLE")
                    namesMatch = false;
                return selected;
            },
            [&](const auto& shape, std::string_view body) {
                if (aerialDictionary && (shape.handle == emittedDictionary || shape.handle == emittedNod)) {
                    if (shape.kind != dx_standard_output::Family::Dictionary)
                        return false;
                    dx_standard_output::Decoder decoder(view);
                    return decoder.decodeRecord<DRW_Dictionary>(body, [&](const DRW_Dictionary& actual) {
                        using Role = DRW_Dictionary::Entry::DxfHandleCode;
                        if (!actual.hasCompleteDxfEntries() || actual.handle != shape.handle || actual.hardOwner != 0)
                            return false;
                        if (shape.handle == emittedNod) {
                            if (nodSeen || actual.parentHandle != 0u)
                                return false;
                            nodSeen = true;
                            std::size_t matches = 0u;
                            for (const auto& entry : actual.m_entries) {
                                if (entry.m_handle != emittedDictionary
                                    && !asciiIdentifierEquals(entry.m_name, "ACAD_VISUALSTYLE"))
                                    continue;
                                if (entry.m_name != "ACAD_VISUALSTYLE" || entry.m_handle != emittedDictionary
                                    || entry.m_dxfHandleCode != Role::SoftOwner)
                                    return false;
                                ++matches;
                            }
                            return matches == 1u;
                        }
                        if (dictionarySeen || actual.parentHandle != emittedNod
                            || actual.cloning != aerialDictionary->cloning || actual.xDictHandle != 0u
                            || actual.reactorHandles.size() != 1u || actual.reactorHandles.front() != emittedNod
                            || actual.m_entries.size() != aerialDictionary->m_entries.size())
                            return false;
                        dictionarySeen = true;
                        for (std::size_t index = 0u; index < actual.m_entries.size(); ++index) {
                            const auto& source = aerialDictionary->m_entries[index];
                            const auto& entry = actual.m_entries[index];
                            std::uint32_t emitted = 0u;
                            if (!map(source.m_handle, emitted) || entry.m_handle != emitted
                                || entry.m_name != source.m_name || entry.m_dxfHandleCode != Role::SoftOwner)
                                return false;
                        }
                        return true;
                    });
                }
                const auto found = expected.find(shape.handle);
                if (found == expected.end()
                    || !seen.insert(shape.handle).second
                    || shape.kind != dx_standard_output::Family::Other)
                    return reject("staged VISUALSTYLE identity is missing or duplicated");
                const DxfVisualStyleWriteSource& source = *found->second;
                const auto handleMap = map;
                if (!dx_standard_output::rawScalarTransportEqual(
                        source.output.groups, body, view, handleMap, false,
                        DRW::kMaxDxfBinaryPayloadBytes, false,
                        dx_standard_output::RawHandleTransport::ObjectScopes,
                        true)) {
                    if (debug)
                        std::cerr << "VISUALSTYLE source/output fields differ at handle "
                                  << proxyHandleString(source.model.handle)
                                  << '\n';
                    return false;
                }
                dx_standard_output::Decoder decoder(
                    view, false, DRW::DxfTextEncoding::Declared,
                    DRW::DxfCodePagePolicy::Compatible, true);
                std::uint32_t emittedOwner = 0u;
                if (!map(source.model.parentHandle, emittedOwner))
                    return reject("source owner has no output handle");
                const bool decoded = decoder.decodeRecord<DRW_VisualStyle>(
                    body, [&](const DRW_VisualStyle& actual) {
                        const bool matches = actual.handle == shape.handle
                            && actual.parentHandle == emittedOwner
                            && actual.reactorHandles.size() == 1u
                            && actual.reactorHandles.front() == emittedOwner
                            && actual.desc == source.model.desc
                            && actual.type == source.model.type;
                        if (!matches && debug) {
                            std::cerr << "VISUALSTYLE decoded tuple differs: actual="
                                      << proxyHandleString(actual.handle) << '/'
                                      << proxyHandleString(actual.parentHandle)
                                      << "/reactors="
                                      << actual.reactorHandles.size() << '/'
                                      << (actual.reactorHandles.empty() ? 0u
                                          : actual.reactorHandles.front())
                                      << "/desc=" << actual.desc
                                      << "/type=" << actual.type
                                      << " expected="
                                      << proxyHandleString(shape.handle) << '/'
                                      << proxyHandleString(emittedOwner)
                                      << "/desc=" << source.model.desc
                                      << "/type=" << source.model.type << '\n';
                        }
                        return matches;
                    });
                if (!decoded && debug)
                    std::cerr << "VISUALSTYLE staged readback differs at handle "
                              << proxyHandleString(source.model.handle) << '\n';
                return decoded;
            });
        m_dxfVisualStylesInspected = inspected && namesMatch
            && seen.size() == expected.size()
            && (!aerialDictionary || (dictionarySeen && nodSeen));
        if (!m_dxfVisualStylesInspected)
            return reject("staged style set is incomplete or record names differ");
        if (debug) {
            std::cerr << "VISUALSTYLE output proof: source-records="
                      << m_dxfVisualStyles.size()
                      << " staged-readback-records=" << seen.size()
                      << " format=" << (view.binary ? "binary" : "ascii")
                      << " version=" << static_cast<int>(view.version) << '\n';
            for (const auto& item : expected) {
                const DxfVisualStyleWriteSource& source = *item.second;
                std::uint32_t owner = 0u;
                if (!map(source.model.parentHandle, owner))
                    return reject("post-proof owner mapping changed");
                const std::size_t companions = static_cast<std::size_t>(
                    std::count_if(source.output.groups.begin(),
                        source.output.groups.end(), [](const DRW_Variant& value) {
                            return value.code() == 176;
                        }));
                const std::size_t cmc = static_cast<std::size_t>(
                    std::count_if(source.output.groups.begin(),
                        source.output.groups.end(), [](const DRW_Variant& value) {
                            return value.code() >= 421 && value.code() <= 425;
                        }));
                std::cerr << "VISUALSTYLE source-to-output: source="
                          << proxyHandleString(source.model.handle)
                          << " emitted=" << proxyHandleString(item.first)
                          << " owner/reactor=" << proxyHandleString(owner)
                          << " companions=" << companions
                          << " packed-cmc=" << cmc << '\n';
            }
        }
        return true;
    } catch (...) {
        return reject("allocation or decoder exception");
    }
}

namespace {

bool standardDwgValuesEqual(const std::vector<DRW_Variant>& left,
                            const std::vector<DRW_Variant>& right,
                            DRW::Version version) noexcept {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        if (!standardDwgVariantEqual(left[index], right[index], version))
            return false;
    }
    return true;
}

bool rasterDwgModelEqual(const DRW_TableEntry &left, const DRW_TableEntry &right,
                         DRW::Version version, bool definition) noexcept {
    if (!standardDwgCommonEqual(left, right, version))
        return false;
    if (!definition) {
        const auto *a = dynamic_cast<const DRW_ImageDefinitionReactor *>(&left);
        const auto *b = dynamic_cast<const DRW_ImageDefinitionReactor *>(&right);
        return a && b && a->m_classVersion == b->m_classVersion;
    }
    const auto *a = dynamic_cast<const DRW_ImageDef *>(&left);
    const auto *b = dynamic_cast<const DRW_ImageDef *>(&right);
    // DRW_ImageDef's filename shadows the base table-entry name.
    return a && b && a->name == b->name && a->imgVersion == b->imgVersion && a->loaded == b->loaded
           && a->resolution == b->resolution && a->reactors == b->reactors
           && retainedDoubleEqual(a->u, b->u) && retainedDoubleEqual(a->v, b->v)
           && retainedDoubleEqual(a->up, b->up) && retainedDoubleEqual(a->vp, b->vp);
}

bool standardDwgModelsEqual(const DRW_TableEntry& left,
                            const DRW_TableEntry& right,
                            DRW::Version version, int objectType) noexcept {
    if (!standardDwgCommonEqual(left, right, version))
        return false;
    switch (objectType) {
    case dwgObjType::DICTIONARY: {
        const auto* a = dynamic_cast<const DRW_Dictionary*>(&left);
        const auto* b = dynamic_cast<const DRW_Dictionary*>(&right);
        if (a == nullptr || b == nullptr || a->countCap || b->countCap
            || !a->hasCompleteDwgEntries() || !b->hasCompleteDwgEntries()
            || a->cloning != b->cloning || a->hardOwner != b->hardOwner
            || a->m_entries.size() != b->m_entries.size())
            return false;
        for (std::size_t index = 0; index < a->m_entries.size(); ++index) {
            const auto& x = a->m_entries[index];
            const auto& y = b->m_entries[index];
            if (x.m_name != y.m_name || x.m_handle != y.m_handle
                || x.m_dxfHandleCode != y.m_dxfHandleCode)
                return false;
        }
        return true;
    }
    case dwgObjType::GROUP: {
        const auto* a = dynamic_cast<const DRW_Group*>(&left);
        const auto* b = dynamic_cast<const DRW_Group*>(&right);
        return a != nullptr && b != nullptr
            && a->hasCompleteDwgEntityHandles() && b->hasCompleteDwgEntityHandles()
            && a->m_description == b->m_description
            && a->m_isUnnamed == b->m_isUnnamed && a->m_selectable == b->m_selectable
            && a->m_entityHandles == b->m_entityHandles;
    }
    case dwgObjType::XRECORD: {
        const auto* a = dynamic_cast<const DRW_XRecord*>(&left);
        const auto* b = dynamic_cast<const DRW_XRecord*>(&right);
        return a != nullptr && b != nullptr && a->m_cloning == b->m_cloning
            && a->m_handleValues == b->m_handleValues
            && standardDwgValuesEqual(a->m_values, b->m_values, version)
            && standardDwgValuesEqual(a->m_dataEntries, b->m_dataEntries, version)
            && a->m_rawData == b->m_rawData && a->m_rawDataValid == b->m_rawDataValid
            && a->hasDwgRawDataSourceRecord() == b->hasDwgRawDataSourceRecord()
            && a->dwgRawDataVersion() == b->dwgRawDataVersion()
            && a->canReplayDwgRawData(version) == b->canReplayDwgRawData(version)
            && a->hasExactDxfCoordinateTuples() == b->hasExactDxfCoordinateTuples();
    }
    default:
        return false;
    }
}

bool estimateStandardDwgModelBytes(const DRW_TableEntry& record, int objectType,
                                  std::size_t& bytes, std::size_t& items) noexcept {
    switch (objectType) {
    case dwgObjType::DICTIONARY: {
        const auto* typed = dynamic_cast<const DRW_Dictionary*>(&record);
        return typed != nullptr && estimateDictionaryTypedBytes(*typed, bytes, items);
    }
    case dwgObjType::GROUP: {
        const auto* typed = dynamic_cast<const DRW_Group*>(&record);
        return typed != nullptr && estimateGroupTypedBytes(*typed, bytes, items);
    }
    case dwgObjType::XRECORD: {
        const auto* typed = dynamic_cast<const DRW_XRecord*>(&record);
        return typed != nullptr && estimateXRecordTypedBytes(*typed, bytes, items);
    }
    default:
        return false;
    }
}

std::shared_ptr<const DRW_TableEntry> copyStandardDwgModel(
        const DRW_TableEntry& record, int objectType) {
    switch (objectType) {
    case dwgObjType::DICTIONARY:
        return std::make_shared<const DRW_Dictionary>(
            dynamic_cast<const DRW_Dictionary&>(record));
    case dwgObjType::GROUP:
        return std::make_shared<const DRW_Group>(dynamic_cast<const DRW_Group&>(record));
    case dwgObjType::XRECORD:
        return std::make_shared<const DRW_XRecord>(dynamic_cast<const DRW_XRecord&>(record));
    default:
        return nullptr;
    }
}

bool sameAsciiName(const std::string& left,
                   const std::string& right) noexcept {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        unsigned char a = static_cast<unsigned char>(left[index]);
        unsigned char b = static_cast<unsigned char>(right[index]);
        if (a >= 'a' && a <= 'z')
            a = static_cast<unsigned char>(a - 'a' + 'A');
        if (b >= 'a' && b <= 'z')
            b = static_cast<unsigned char>(b - 'a' + 'A');
        if (a != b)
            return false;
    }
    return true;
}

// Count source frames by family name or by the published CLASS number. A
// partially resolved frame must not disappear from a family's census merely
// because one of its names is missing or inconsistent.
template<class Frames, class Match>
std::size_t countDwgClassFamilyFrames(const Frames& frames,
                                      std::uint64_t generation,
                                      const DRW_DwgClassCoverageEntry* sourceClass,
                                      Match matches) {
    std::size_t count = 0u;
    for (const auto& source : frames) {
        if (source.first.first != generation)
            continue;
        const auto& frame = source.second;
        if (matches(frame.m_className, frame.m_recordName)
            || (sourceClass != nullptr && sourceClass->m_classNumber >= 500u
                && frame.m_objectType == sourceClass->m_classNumber))
            ++count;
    }
    return count;
}

bool scanAssociativeOwnerChains(const dx_data& data,
                                std::size_t typedBegin,
                                std::size_t typedCount,
                                const dx_importedRecordRange& dictionaryRange,
                                std::size_t& rootedChains) noexcept {
    rootedChains = 0;
    if (typedCount == 0)
        return true;
    if (!data.associativeDxfImport.namedObjectDictionaryCallbackSeen
        || data.associativeDxfImport.namedObjectDictionaryCallbackAmbiguous
        || !data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle == 0
        || data.namedObjectDictionary.handle == DRW::NoHandle
        || !data.namedObjectDictionary.hasCompleteDxfEntries())
        return false;
    if (dictionaryRange.begin > dictionaryRange.end
        || dictionaryRange.end > data.dictionaries.size()
        || dictionaryRange.begin > kMaxAssociativeOwnerNodes)
        return false;

    struct OwnerNode {
        std::uint32_t owner{0};
        const DRW_Dictionary* dictionary{nullptr};
    };
    try {
        const std::size_t currentDictionaryCount =
            dictionaryRange.end - dictionaryRange.begin;
        const std::size_t dictionaryCount = currentDictionaryCount + 1u;
        if (dictionaryCount > kMaxAssociativeOwnerNodes
            || typedCount > kMaxAssociativeOwnerNodes - dictionaryCount)
            return false;
        std::size_t dictionaryEdgeCount = data.namedObjectDictionary.m_entries.size();
        if (dictionaryEdgeCount > kMaxAssociativeDictionaryEdges)
            return false;
        auto currentDictionaryBegin = data.dictionaries.cbegin();
        for (std::size_t skipped = 0;
             skipped < dictionaryRange.begin; ++skipped)
            ++currentDictionaryBegin;
        auto currentDictionaryEnd = currentDictionaryBegin;
        for (std::size_t current = 0;
             current < currentDictionaryCount; ++current)
            ++currentDictionaryEnd;
        for (auto dictionary = currentDictionaryBegin;
             dictionary != currentDictionaryEnd; ++dictionary) {
            if (!dictionary->hasCompleteDxfEntries()
                || dictionary->m_entries.size()
                    > kMaxAssociativeDictionaryEdges - dictionaryEdgeCount)
                return false;
            dictionaryEdgeCount += dictionary->m_entries.size();
        }
        if (dictionaryEdgeCount > kMaxAssociativeDictionaryEdges)
            return false;

        std::unordered_map<std::uint32_t, OwnerNode> owners;
        std::unordered_set<std::uint32_t> ambiguous;
        std::unordered_set<std::uint64_t> dictionaryEdges;
        const std::size_t nodeCount = dictionaryCount + typedCount;
        owners.reserve(nodeCount);
        ambiguous.reserve(nodeCount);
        dictionaryEdges.reserve(dictionaryEdgeCount);
        const auto addNode = [&owners, &ambiguous](
                std::uint32_t handle, std::uint32_t owner,
                const DRW_Dictionary* dictionary) {
            if (handle == 0 || handle == DRW::NoHandle)
                return;
            if (!owners.emplace(handle, OwnerNode{owner, dictionary}).second)
                ambiguous.insert(handle);
        };
        const auto addDictionaryEdges = [&dictionaryEdges](
                const DRW_Dictionary& dictionary) {
            for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
                const std::uint64_t key =
                    (static_cast<std::uint64_t>(dictionary.handle) << 32)
                    | entry.m_handle;
                dictionaryEdges.insert(key);
            }
        };

        const DRW_Dictionary& root = data.namedObjectDictionary;
        addNode(root.handle, static_cast<std::uint32_t>(root.parentHandle),
                &root);
        addDictionaryEdges(root);
        for (auto dictionary = currentDictionaryBegin;
             dictionary != currentDictionaryEnd; ++dictionary) {
            addNode(dictionary->handle,
                    static_cast<std::uint32_t>(dictionary->parentHandle),
                    &*dictionary);
            addDictionaryEdges(*dictionary);
        }
        for (std::size_t index = 0; index < typedCount; ++index) {
            const DRW_AssociativeObject& object =
                data.associativeObjects[typedBegin + index];
            addNode(object.handle,
                    static_cast<std::uint32_t>(object.parentHandle), nullptr);
        }

        for (std::size_t index = 0; index < typedCount; ++index) {
            const DRW_AssociativeObject& object =
                data.associativeObjects[typedBegin + index];
            std::uint32_t childHandle = object.handle;
            std::uint32_t ownerHandle =
                static_cast<std::uint32_t>(object.parentHandle);
            std::array<std::uint32_t, 64> visited{};
            std::size_t visitedCount = 0;
            for (std::size_t depth = 0; depth < visited.size(); ++depth) {
                if (ownerHandle == 0 || ownerHandle == DRW::NoHandle
                    || std::find(visited.begin(),
                                 visited.begin() + visitedCount,
                                 ownerHandle)
                        != visited.begin() + visitedCount
                    || ambiguous.count(ownerHandle) != 0)
                    break;
                visited[visitedCount++] = ownerHandle;
                const auto owner = owners.find(ownerHandle);
                if (owner == owners.end())
                    break;
                if (owner->second.dictionary != nullptr) {
                    const std::uint64_t edge =
                        (static_cast<std::uint64_t>(ownerHandle) << 32)
                        | childHandle;
                    if (dictionaryEdges.count(edge) == 0)
                        break;
                }
                if (ownerHandle == root.handle) {
                    ++rootedChains;
                    break;
                }
                childHandle = ownerHandle;
                ownerHandle = owner->second.owner;
            }
        }
        return true;
    } catch (...) {
        rootedChains = 0;
        return false;
    }
}

void completeAssociativeDxfImportReceipt(dx_data& data,
                                         bool success) noexcept {
    dx_associativeDxfImportReceipt& receipt = data.associativeDxfImport;
    receipt.dictionaryRange.end = data.dictionaries.size();
    receipt.sourceFormat = data.sourceFormat;
    receipt.sourceVersion = success
        ? data.sourceVersion : data.dxfReadOutcome.sourceVersion;
    receipt.typedRange.end = data.associativeObjects.size();
    receipt.rawRange.end = data.rawAssociativeObjects.size();
    receipt.successful = success;
    receipt.captureComplete = false;
    receipt.handleCodeScanComplete = false;
    receipt.ownerChainScanComplete = false;
    receipt.retainedRecords = 0;
    receipt.unclassifiedHandleCodeGroups = 0;
    receipt.rootedOwnerChains = 0;
    if (!success || receipt.captureFailed || receipt.resourceLimitExceeded
        || receipt.generation != data.importGeneration
        || receipt.sourceFormat != dx_source_format::DXF
        || receipt.sourceVersion == DRW::UNKNOWNV
        || receipt.typedCallbacks != receipt.rawCallbacks
        || receipt.typedRange.end < receipt.typedRange.begin
        || receipt.rawRange.end < receipt.rawRange.begin)
        return;
    const std::size_t typedCount =
        receipt.typedRange.end - receipt.typedRange.begin;
    const std::size_t rawCount = receipt.rawRange.end - receipt.rawRange.begin;
    if (typedCount != receipt.typedCallbacks
        || rawCount != receipt.rawCallbacks || typedCount != rawCount)
        return;
    try {
        std::unordered_set<std::uint32_t> seenHandles;
        seenHandles.reserve(typedCount);
        for (std::size_t index = 0; index < typedCount; ++index) {
            const DRW_AssociativeObject& typed = data.associativeObjects[
                receipt.typedRange.begin + index];
            const DRW_RawDxfObject& raw = data.rawAssociativeObjects[
                receipt.rawRange.begin + index];
            if (typed.handle == 0 || typed.handle == DRW::NoHandle
                || !seenHandles.insert(typed.handle).second
                || !sameAsciiName(typed.m_recordName, raw.name)
                || typed.handle != raw.handle
                || typed.parentHandle != raw.parentHandle
                || raw.m_version != receipt.sourceVersion)
                return;
        }
        std::size_t scannedGroups = 0;
        std::size_t unclassifiedHandleCodeGroups = 0;
        for (std::size_t index = 0; index < rawCount; ++index) {
            const DRW_RawDxfObject& raw = data.rawAssociativeObjects[
                receipt.rawRange.begin + index];
            if (raw.groups.size() > kMaxAssociativeDxfRawGroups - scannedGroups) {
                receipt.captureFailed = true;
                return;
            }
            scannedGroups += raw.groups.size();
            for (const DRW_Variant& group : raw.groups) {
                const DxfHandleRole role = dxfHandleRoleForCode(group.code());
                if (role != DxfHandleRole::None
                    && role != DxfHandleRole::Self
                    && role != DxfHandleRole::Arbitrary)
                    ++unclassifiedHandleCodeGroups;
            }
        }
        if (scannedGroups != receipt.rawGroupCount)
            return;
        receipt.unclassifiedHandleCodeGroups =
            unclassifiedHandleCodeGroups;
        receipt.handleCodeScanComplete = true;
        receipt.ownerChainScanComplete = scanAssociativeOwnerChains(
            data, receipt.typedRange.begin, typedCount,
            receipt.dictionaryRange,
            receipt.rootedOwnerChains);
    } catch (...) {
        receipt.captureFailed = true;
        return;
    }
    receipt.retainedRecords = typedCount;
    receipt.captureComplete = true;
}
}
