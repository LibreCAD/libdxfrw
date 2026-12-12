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
namespace {
bool physicalTitleBlockDynamicGraphReadback(
        const dx_data& source, const dx_data& output,
        const std::filesystem::path& outputPath, bool binary) {
    const auto uniqueBlock = [](const dx_data& data, const char* name) {
        const DRW_Block_Record* result = nullptr;
        for (const DRW_Block_Record& block : data.blockRecords) {
            if (block.name != name)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_Block_Record*>(nullptr);
            result = &block;
        }
        return result;
    };
    const auto uniqueBlockDefinition = [](const dx_data& data,
                                         const char* name) {
        const dx_ifaceBlock* result = nullptr;
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block == nullptr || block->name != name)
                continue;
            if (result != nullptr)
                return static_cast<const dx_ifaceBlock*>(nullptr);
            result = block;
        }
        return result;
    };
    const auto uniqueDictionary = [](const dx_data& data,
                                     std::uint32_t handle) {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_Dictionary*>(nullptr);
            result = &dictionary;
        }
        return result;
    };
    const auto uniqueGraph = [](const dx_data& data, std::uint32_t handle) {
        const DRW_EvaluationGraph* result = nullptr;
        for (const DRW_EvaluationGraph& graph : data.evaluationGraphs) {
            if (graph.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_EvaluationGraph*>(nullptr);
            result = &graph;
        }
        return result;
    };
    const auto uniqueSortTable = [](const dx_data& data,
                                    std::uint32_t handle) {
        const DRW_SortEntsTable* result = nullptr;
        for (const DRW_SortEntsTable& table : data.sortEntsTables) {
            if (table.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_SortEntsTable*>(nullptr);
            result = &table;
        }
        return result;
    };
    const auto uniqueDynamicObject = [](const dx_data& data,
                                        std::uint32_t handle) {
        const DRW_DynamicBlockObject* result = nullptr;
        for (const DRW_DynamicBlockObject& object : data.dynamicBlockObjects) {
            if (object.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_DynamicBlockObject*>(nullptr);
            result = &object;
        }
        return result;
    };
    const auto sameDouble = [](double lhs, double rhs) {
        return std::memcmp(&lhs, &rhs, sizeof(double)) == 0;
    };
    const auto sameCoord = [&sameDouble](const DRW_Coord& lhs,
                                         const DRW_Coord& rhs) {
        return sameDouble(lhs.x, rhs.x) && sameDouble(lhs.y, rhs.y)
            && sameDouble(lhs.z, rhs.z);
    };
    const DRW_Block_Record* sourceBlock =
        uniqueBlock(source, "Title_Block-ARCH");
    const DRW_Block_Record* outputBlock =
        uniqueBlock(output, "Title_Block-ARCH");
    const dx_ifaceBlock* sourceDefinition =
        uniqueBlockDefinition(source, "Title_Block-ARCH");
    const dx_ifaceBlock* outputDefinition =
        uniqueBlockDefinition(output, "Title_Block-ARCH");
    const DRW_Dictionary* sourceOwner = sourceBlock == nullptr
        ? nullptr : uniqueDictionary(source, sourceBlock->xDictHandle);
    const DRW_Dictionary* outputOwner = outputBlock == nullptr
        ? nullptr : uniqueDictionary(output, outputBlock->xDictHandle);
    const DRW_SortEntsTable* sourceSortTable =
        sourceOwner == nullptr || sourceOwner->m_entries.size() < 2u
            ? nullptr : uniqueSortTable(source,
                sourceOwner->m_entries[1].m_handle);
    const DRW_SortEntsTable* outputSortTable =
        outputOwner == nullptr || outputOwner->m_entries.size() < 2u
            ? nullptr : uniqueSortTable(output,
                outputOwner->m_entries[1].m_handle);
    if (sourceBlock == nullptr || outputBlock == nullptr
        || sourceDefinition == nullptr || outputDefinition == nullptr
        || sourceDefinition->parentHandle != sourceBlock->handle
        || outputDefinition->parentHandle != outputBlock->handle
        || sourceOwner == nullptr || outputOwner == nullptr
        || sourceOwner->parentHandle != sourceBlock->handle
        || outputOwner->parentHandle != outputBlock->handle
        || sourceBlock->xDictHandle != sourceOwner->handle
        || outputBlock->xDictHandle != outputOwner->handle
        || sourceOwner->m_entries.size() != 3u
        || outputOwner->m_entries.size() != sourceOwner->m_entries.size()
        || sourceOwner->m_entries[0].m_name != "ACAD_ENHANCEDBLOCK"
        || sourceOwner->m_entries[1].m_name != "ACAD_SORTENTS"
        || sourceOwner->m_entries[2].m_name
            != "AcDbDynamicBlockRoundTripPurgePreventer"
        || outputOwner->hardOwner != sourceOwner->hardOwner
        || outputOwner->cloning != sourceOwner->cloning)
        return fail("physical Title_Block-ARCH dynamic owner graph did not freshly reimport");
    if (sourceSortTable == nullptr || outputSortTable == nullptr
        || sourceSortTable->parentHandle != sourceOwner->handle
        || outputSortTable->parentHandle != outputOwner->handle
        || sourceSortTable->m_blockOwnerHandle != sourceBlock->handle
        || outputSortTable->m_blockOwnerHandle != outputBlock->handle
        || sourceSortTable->reactorHandles
            != std::vector<std::uint32_t>{sourceOwner->handle}
        || outputSortTable->reactorHandles
            != std::vector<std::uint32_t>{outputOwner->handle}
        || sourceSortTable->m_sortHandles.size()
            != sourceSortTable->m_entityHandles.size()
        || outputSortTable->m_sortHandles.size()
            != outputSortTable->m_entityHandles.size()) {
        std::ostringstream detail;
        detail << "physical dynamic SORTENTSTABLE owner or target counts changed on readback"
               << " source=" << (sourceSortTable != nullptr)
               << " output=" << (outputSortTable != nullptr);
        if (sourceSortTable != nullptr)
            detail << " sourceParent=" << sourceSortTable->parentHandle
                   << " sourceBlock=" << sourceSortTable->m_blockOwnerHandle
                   << " sourceEntries=" << sourceSortTable->m_entityHandles.size()
                   << " sourceSorts=" << sourceSortTable->m_sortHandles.size()
                   << " sourceReactors=" << sourceSortTable->reactorHandles.size();
        if (outputSortTable != nullptr)
            detail << " outputParent=" << outputSortTable->parentHandle
                   << " outputBlock=" << outputSortTable->m_blockOwnerHandle
                   << " outputEntries=" << outputSortTable->m_entityHandles.size()
                   << " outputSorts=" << outputSortTable->m_sortHandles.size()
                   << " outputReactors=" << outputSortTable->reactorHandles.size();
        return fail(detail.str());
    }
    for (std::size_t index = 0u; index < sourceOwner->m_entries.size();
         ++index)
        if (outputOwner->m_entries[index].m_name
            != sourceOwner->m_entries[index].m_name)
            return fail("physical dynamic owner dictionary key order changed on readback");

    const DRW_EvaluationGraph* sourceGraph = uniqueGraph(
        source, sourceOwner->m_entries[0].m_handle);
    const DRW_EvaluationGraph* outputGraph = uniqueGraph(
        output, outputOwner->m_entries[0].m_handle);
    if (sourceGraph == nullptr || outputGraph == nullptr
        || sourceGraph->parentHandle != sourceOwner->handle
        || outputGraph->parentHandle != outputOwner->handle
        || sourceGraph->reactorHandles
            != std::vector<std::uint32_t>{sourceOwner->handle}
        || outputGraph->reactorHandles
            != std::vector<std::uint32_t>{outputOwner->handle}
        || sourceGraph->m_value96 != outputGraph->m_value96
        || sourceGraph->m_value97 != outputGraph->m_value97
        || sourceGraph->m_nodes.size() != 4u
        || outputGraph->m_nodes.size() != sourceGraph->m_nodes.size()
        || outputGraph->m_edges.size() != sourceGraph->m_edges.size())
        return fail("physical EvaluationGraph identity, owner/reactor, or cardinality changed on readback");
    for (std::size_t index = 0u; index < sourceGraph->m_nodes.size(); ++index) {
        const DRW_EvaluationGraphNode& before = sourceGraph->m_nodes[index];
        const DRW_EvaluationGraphNode& after = outputGraph->m_nodes[index];
        if (before.m_index != after.m_index
            || before.m_flags != after.m_flags
            || before.m_nextNodeIndex != after.m_nextNodeIndex
            || before.m_data1 != after.m_data1
            || before.m_data2 != after.m_data2
            || before.m_data3 != after.m_data3
            || before.m_data4 != after.m_data4
            || before.m_expressionHandle == 0u
            || before.m_expressionHandle == DRW::NoHandle
            || after.m_expressionHandle == 0u
            || after.m_expressionHandle == DRW::NoHandle)
            return fail("physical EvaluationGraph node fields or expression identity changed on readback");
    }
    for (std::size_t index = 0u; index < sourceGraph->m_edges.size(); ++index) {
        const DRW_EvaluationGraphEdge& before = sourceGraph->m_edges[index];
        const DRW_EvaluationGraphEdge& after = outputGraph->m_edges[index];
        if (before.m_value92 != after.m_value92
            || before.m_value93 != after.m_value93
            || before.m_value94 != after.m_value94
            || before.m_value91a != after.m_value91a
            || before.m_value91b != after.m_value91b
            || before.m_value92a != after.m_value92a
            || before.m_value92b != after.m_value92b
            || before.m_value92c != after.m_value92c
            || before.m_value92d != after.m_value92d
            || before.m_value92e != after.m_value92e)
            return fail("physical EvaluationGraph edge fields changed on readback");
    }

    std::unordered_set<std::uint32_t> outputEntityHandles;
    outputEntityHandles.reserve(outputDefinition->ent.size());
    for (const DRW_Entity* entity : outputDefinition->ent)
        if (entity == nullptr || entity->handle == 0u
            || entity->handle == DRW::NoHandle
            || entity->parentHandle != outputBlock->handle
            || !outputEntityHandles.insert(entity->handle).second)
            return fail("physical dynamic block entity identity/owner is ambiguous on readback");

    std::unordered_set<std::uint32_t> sourceEntityHandles;
    sourceEntityHandles.reserve(sourceDefinition->ent.size());
    for (const DRW_Entity* entity : sourceDefinition->ent)
        if (entity == nullptr || entity->handle == 0u
            || entity->handle == DRW::NoHandle
            || entity->parentHandle != sourceBlock->handle
            || !sourceEntityHandles.insert(entity->handle).second)
            return fail("physical dynamic source entity identity/owner is ambiguous");
    const std::unordered_set<std::uint32_t> sourceSortTargets(
        sourceSortTable->m_entityHandles.begin(),
        sourceSortTable->m_entityHandles.end());
    const std::unordered_set<std::uint32_t> outputSortTargets(
        outputSortTable->m_entityHandles.begin(),
        outputSortTable->m_entityHandles.end());
    if (sourceSortTargets.size() != sourceSortTable->m_entityHandles.size()
        || outputSortTargets.size() != outputSortTable->m_entityHandles.size()
        || !std::all_of(sourceSortTargets.begin(), sourceSortTargets.end(),
            [&sourceEntityHandles](std::uint32_t handle) {
                return sourceEntityHandles.count(handle) == 1u;
            })
        || !std::all_of(outputSortTargets.begin(), outputSortTargets.end(),
            [&outputEntityHandles](std::uint32_t handle) {
                return outputEntityHandles.count(handle) == 1u;
            }))
        return fail("physical dynamic SORTENTSTABLE target escapes its owning block definition");
    const auto handlesBelongToBlock = [](
            const std::vector<std::uint32_t>& handles,
            const std::unordered_set<std::uint32_t>& entities) {
        return std::all_of(handles.begin(), handles.end(),
            [&entities](std::uint32_t handle) {
                return handle != 0u && handle != DRW::NoHandle
                    && entities.count(handle) == 1u;
            });
    };
    if (!handlesBelongToBlock(sourceSortTable->m_entityHandles,
                              sourceEntityHandles)
        || !handlesBelongToBlock(outputSortTable->m_entityHandles,
                                 outputEntityHandles))
        return fail("physical dynamic SORTENTSTABLE targets escape their owning block definition");

    if (source.dynamicBlockObjects.size() != 5u
        || output.dynamicBlockObjects.size() != source.dynamicBlockObjects.size())
        return fail("physical dynamic-block object count changed on readback");
    const auto sameObjectBody = [&](const DRW_DynamicBlockObject& before,
                                    const DRW_DynamicBlockObject& after) {
        if (before.m_recordName != after.m_recordName
            || before.m_kind != after.m_kind
            || !before.m_bodyFullyDecoded || !after.m_bodyFullyDecoded
            || before.xDictHandle != 0u || after.xDictHandle != 0u
            || !before.extData.empty() || !after.extData.empty())
            return false;
        if (before.m_kind == DRW_DynamicBlockObject::Kind::PurgePreventer)
            return before.m_purgeFlag == after.m_purgeFlag;
        if (!before.m_evalExprParsed || !after.m_evalExprParsed
            || before.m_major != 29u || before.m_minor != 2u
            || before.m_nodeId != after.m_nodeId
            || before.m_valueCode != after.m_valueCode
            || before.m_hasValueDouble != after.m_hasValueDouble
            || !sameDouble(before.m_valueDouble, after.m_valueDouble)
            || before.m_valueHandle != after.m_valueHandle
            || after.m_major != 33u || after.m_minor != 29u
            || before.m_eed1071 != after.m_eed1071)
            return false;
        if (before.m_kind
                == DRW_DynamicBlockObject::Kind::GripLocationComponent)
            return before.m_gripType == after.m_gripType
                && before.m_gripExpr == after.m_gripExpr;
        if (before.m_elementParsed != after.m_elementParsed
            || !before.m_elementParsed
            || before.m_elementName != after.m_elementName
            || before.m_elementMajor != 29u
            || before.m_elementMinor != 2u
            || after.m_elementMajor != 33u
            || after.m_elementMinor != 29u)
            return false;
        if (before.m_kind
                == DRW_DynamicBlockObject::Kind::VisibilityParameter) {
            if (before.m_showProperties != after.m_showProperties
                || before.m_chainActions != after.m_chainActions
                || !sameCoord(before.m_defPoint, after.m_defPoint)
                || before.m_propertyInfoCount != after.m_propertyInfoCount
                || before.m_propertyInfo1Count != after.m_propertyInfo1Count
                || before.m_propertyInfo1Codes != after.m_propertyInfo1Codes
                || before.m_propertyInfo1Names != after.m_propertyInfo1Names
                || before.m_propertyInfo2Count != after.m_propertyInfo2Count
                || before.m_propertyInfo2Codes != after.m_propertyInfo2Codes
                || before.m_propertyInfo2Names != after.m_propertyInfo2Names
                || before.m_isInitialized != after.m_isInitialized
                || before.m_visibilityName != after.m_visibilityName
                || before.m_visibilityDescription
                    != after.m_visibilityDescription
                || before.m_unknownBool != after.m_unknownBool
                || before.m_blockCount != after.m_blockCount
                || before.m_stateCount != after.m_stateCount
                || before.m_stateNames != after.m_stateNames
                || before.m_stateBlockHandles.size()
                    != after.m_stateBlockHandles.size()
                || before.m_stateParameterHandles
                    != after.m_stateParameterHandles
                || before.m_blockHandles.size() != 117u
                || after.m_blockHandles.size()
                    != before.m_blockHandles.size()
                || before.m_stateNames.size() != 4u
                || after.m_stateNames.size() != before.m_stateNames.size())
                return false;
            std::unordered_set<std::uint32_t> flat;
            flat.reserve(after.m_blockHandles.size());
            if (!handlesBelongToBlock(before.m_blockHandles,
                                      sourceEntityHandles))
                return false;
            for (const std::uint32_t handle : after.m_blockHandles)
                if (!outputEntityHandles.count(handle)
                    || !flat.insert(handle).second)
                    return false;
            std::unordered_set<std::uint32_t> states;
            states.reserve(116u);
            for (std::size_t index = 0u;
                 index < before.m_stateBlockHandles.size(); ++index) {
                const auto& beforeHandles = before.m_stateBlockHandles[index];
                const auto& afterHandles = after.m_stateBlockHandles[index];
                if (beforeHandles.size() != 29u
                    || afterHandles.size() != beforeHandles.size())
                    return false;
                for (const std::uint32_t handle : afterHandles)
                    if (!flat.count(handle) || !states.insert(handle).second)
                        return false;
            }
            return states.size() == 116u;
        }
        if (before.m_kind == DRW_DynamicBlockObject::Kind::Grip)
            return before.m_gripValue91 == after.m_gripValue91
                && before.m_gripValue92 == after.m_gripValue92
                && sameCoord(before.m_gripLocation, after.m_gripLocation)
                && before.m_gripValue280 == after.m_gripValue280
                && before.m_gripValue93 == after.m_gripValue93;
        return false;
    };
    std::unordered_set<std::uint32_t> outputObjectHandles;
    outputObjectHandles.reserve(output.dynamicBlockObjects.size());
    for (const DRW_DynamicBlockObject& object : output.dynamicBlockObjects)
        if (object.handle == 0u || object.handle == DRW::NoHandle
            || !outputObjectHandles.insert(object.handle).second)
            return fail("physical dynamic-block output object handles are missing or aliased");
    for (std::size_t index = 0u; index < sourceGraph->m_nodes.size(); ++index) {
        const DRW_EvaluationGraphNode& before = sourceGraph->m_nodes[index];
        const DRW_EvaluationGraphNode& after = outputGraph->m_nodes[index];
        const DRW_DynamicBlockObject* sourceObject = uniqueDynamicObject(
            source, before.m_expressionHandle);
        const DRW_DynamicBlockObject* outputObject = uniqueDynamicObject(
            output, after.m_expressionHandle);
        if (sourceObject == nullptr || outputObject == nullptr
            || sourceObject->parentHandle != sourceGraph->handle
            || outputObject->parentHandle != outputGraph->handle
            || sourceObject->reactorHandles != std::vector<std::uint32_t>{}
            || outputObject->reactorHandles != std::vector<std::uint32_t>{}
            || sourceObject->m_nodeId
                != static_cast<std::uint32_t>(before.m_nextNodeIndex)
            || outputObject->m_nodeId
                != static_cast<std::uint32_t>(after.m_nextNodeIndex)
            || !sameObjectBody(*sourceObject, *outputObject)) {
            std::ostringstream detail;
            detail << "physical dynamic-block graph node/object binding or typed readback changed"
                   << " node=" << index
                   << " sourceHandle=" << before.m_expressionHandle
                   << " outputHandle=" << after.m_expressionHandle;
            if (sourceObject != nullptr && outputObject != nullptr)
                detail << " sourceRecord=" << sourceObject->m_recordName
                       << " outputRecord=" << outputObject->m_recordName
                       << " sourceParent=" << sourceObject->parentHandle
                       << " outputParent=" << outputObject->parentHandle
                       << " sourceNode=" << sourceObject->m_nodeId
                       << " outputNode=" << outputObject->m_nodeId
                       << " sourceVersion=" << sourceObject->m_major << '/'
                       << sourceObject->m_minor
                       << " outputVersion=" << outputObject->m_major << '/'
                       << outputObject->m_minor
                       << " sourceElementVersion="
                       << sourceObject->m_elementMajor << '/'
                       << sourceObject->m_elementMinor
                       << " outputElementVersion="
                       << outputObject->m_elementMajor << '/'
                       << outputObject->m_elementMinor
                       << " sourceDecoded=" << sourceObject->m_bodyFullyDecoded
                       << " outputDecoded=" << outputObject->m_bodyFullyDecoded;
            return fail(detail.str());
        }
    }
    const auto findVisibility = [](const dx_data& data) {
        return std::find_if(data.dynamicBlockObjects.begin(),
                            data.dynamicBlockObjects.end(),
            [](const DRW_DynamicBlockObject& object) {
                return object.m_kind
                    == DRW_DynamicBlockObject::Kind::VisibilityParameter;
            });
    };
    const auto sourceVisibility = findVisibility(source);
    const auto outputVisibility = findVisibility(output);
    if (sourceVisibility == source.dynamicBlockObjects.end()
        || outputVisibility == output.dynamicBlockObjects.end()
        || sourceVisibility->m_blockHandles.size()
            != outputVisibility->m_blockHandles.size()
        || sourceVisibility->m_stateBlockHandles.size()
            != outputVisibility->m_stateBlockHandles.size())
        return fail("physical dynamic visibility memberships do not compose on readback");
    std::unordered_map<std::uint32_t, std::uint32_t> entityRemap;
    entityRemap.reserve(sourceVisibility->m_blockHandles.size());
    const std::unordered_set<std::uint32_t> sourceVisibilityTargets(
        sourceVisibility->m_blockHandles.begin(),
        sourceVisibility->m_blockHandles.end());
    const std::unordered_set<std::uint32_t> outputVisibilityTargets(
        outputVisibility->m_blockHandles.begin(),
        outputVisibility->m_blockHandles.end());
    if (sourceVisibilityTargets.size()
            != sourceVisibility->m_blockHandles.size()
        || outputVisibilityTargets.size()
            != outputVisibility->m_blockHandles.size()
        || sourceVisibilityTargets != sourceEntityHandles
        || outputVisibilityTargets != outputEntityHandles)
        return fail("physical dynamic visibility handles do not exactly cover the block entities");
    for (std::size_t index = 0u;
         index < sourceVisibility->m_blockHandles.size(); ++index)
        if (!entityRemap.emplace(sourceVisibility->m_blockHandles[index],
                                 outputVisibility->m_blockHandles[index]).second)
            return fail("physical dynamic entity sequence contains a duplicate source handle");
    for (const std::uint32_t sourceTarget :
         sourceSortTable->m_entityHandles) {
        const auto mapped = entityRemap.find(sourceTarget);
        if (mapped == entityRemap.end()
            || outputSortTargets.count(mapped->second) != 1u)
            return fail("physical dynamic SORTENTSTABLE lost a source-backed target during visibility remapping");
    }
    for (std::size_t state = 0u;
         state < sourceVisibility->m_stateBlockHandles.size(); ++state) {
        const auto& sourceState =
            sourceVisibility->m_stateBlockHandles[state];
        const auto& outputState =
            outputVisibility->m_stateBlockHandles[state];
        if (sourceState.size() != outputState.size())
            return fail("physical dynamic visibility-state membership count changed on readback");
        for (std::size_t index = 0u; index < sourceState.size(); ++index) {
            const auto mapped = entityRemap.find(sourceState[index]);
            if (mapped == entityRemap.end()
                || mapped->second != outputState[index])
                return fail("physical dynamic visibility-state target roles changed on readback");
        }
    }
    const DRW_DynamicBlockObject* sourcePurge = uniqueDynamicObject(
        source, sourceOwner->m_entries[2].m_handle);
    const DRW_DynamicBlockObject* outputPurge = uniqueDynamicObject(
        output, outputOwner->m_entries[2].m_handle);
    if (sourcePurge == nullptr || outputPurge == nullptr
        || sourcePurge->parentHandle != sourceOwner->handle
        || outputPurge->parentHandle != outputOwner->handle
        || sourcePurge->reactorHandles
            != std::vector<std::uint32_t>{sourceOwner->handle}
        || !sameObjectBody(*sourcePurge, *outputPurge)) {
        std::ostringstream detail;
        detail << "physical dynamic purge-preventer owner/body changed on readback"
               << " source=" << (sourcePurge != nullptr)
               << " output=" << (outputPurge != nullptr);
        if (sourcePurge != nullptr)
            detail << " sourceHandle=" << sourcePurge->handle
                   << " sourceParent=" << sourcePurge->parentHandle
                   << " sourceReactors=" << sourcePurge->reactorHandles.size()
                   << " sourceFlag=" << sourcePurge->m_purgeFlag
                   << " sourceDecoded=" << sourcePurge->m_bodyFullyDecoded;
        if (outputPurge != nullptr)
            detail << " outputHandle=" << outputPurge->handle
                   << " outputParent=" << outputPurge->parentHandle
                   << " outputReactors=" << outputPurge->reactorHandles.size()
                   << " outputFlag=" << outputPurge->m_purgeFlag
                   << " outputDecoded=" << outputPurge->m_bodyFullyDecoded;
        return fail(detail.str());
    }
    const std::vector<std::pair<int, std::string>> expectedPurgeWire{
        {5, std::to_string(outputPurge->handle)},
        {102, "{ACAD_REACTORS"},
        {330, std::to_string(outputOwner->handle)},
        {102, "}"},
        {330, std::to_string(outputOwner->handle)},
        {100, "AcDbDynamicBlockPurgePreventer"},
        {70, std::to_string(outputPurge->m_purgeFlag)}};
    std::vector<std::pair<int, std::string>> actualPurgeWire;
    if (!readDxfDynamicBlockPurgeWireGroups(
            outputPath, binary, actualPurgeWire)
        || actualPurgeWire != expectedPurgeWire) {
        std::ostringstream detail;
        detail << "physical dynamic purge-preventer output wire fields or owner/reactor handles changed"
               << " expected=";
        for (const auto& group : expectedPurgeWire)
            detail << '(' << group.first << ',' << group.second << ')';
        detail << " actual=";
        for (const auto& group : actualPurgeWire)
            detail << '(' << group.first << ',' << group.second << ')';
        return fail(detail.str());
    }

    std::vector<std::pair<int, std::string>> expectedGraphWire{
        {96, std::to_string(outputGraph->m_value96)},
        {97, std::to_string(outputGraph->m_value97)}};
    for (const DRW_EvaluationGraphNode& node : outputGraph->m_nodes) {
        expectedGraphWire.emplace_back(91, std::to_string(node.m_index));
        expectedGraphWire.emplace_back(93, std::to_string(node.m_flags));
        expectedGraphWire.emplace_back(95,
                                      std::to_string(node.m_nextNodeIndex));
        expectedGraphWire.emplace_back(
            360, std::to_string(node.m_expressionHandle));
        expectedGraphWire.emplace_back(92, std::to_string(node.m_data1));
        expectedGraphWire.emplace_back(92, std::to_string(node.m_data2));
        expectedGraphWire.emplace_back(92, std::to_string(node.m_data3));
        expectedGraphWire.emplace_back(92, std::to_string(node.m_data4));
    }
    for (const DRW_EvaluationGraphEdge& edge : outputGraph->m_edges) {
        expectedGraphWire.emplace_back(92, std::to_string(edge.m_value92));
        expectedGraphWire.emplace_back(93, std::to_string(edge.m_value93));
        expectedGraphWire.emplace_back(94, std::to_string(edge.m_value94));
        expectedGraphWire.emplace_back(91, std::to_string(edge.m_value91a));
        expectedGraphWire.emplace_back(91, std::to_string(edge.m_value91b));
        expectedGraphWire.emplace_back(92, std::to_string(edge.m_value92a));
        expectedGraphWire.emplace_back(92, std::to_string(edge.m_value92b));
        expectedGraphWire.emplace_back(92, std::to_string(edge.m_value92c));
        expectedGraphWire.emplace_back(92, std::to_string(edge.m_value92d));
        expectedGraphWire.emplace_back(92, std::to_string(edge.m_value92e));
    }
    std::vector<std::pair<int, std::string>> actualGraphWire;
    if (!readDxfEvaluationGraphWireGroups(
            outputPath, binary, actualGraphWire)
        || actualGraphWire != expectedGraphWire)
        return fail("physical EvaluationGraph raw output disagrees with its typed readback");
    return true;
}

bool physicalLayoutOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    const auto imported = sourceReader.fileImport(
        sourcePath.string(), &source, false);
    const bool ac1015Source = source.sourceVersion == DRW::AC1015;
    const bool ac1021Source = source.sourceVersion == DRW::AC1021;
    const auto hasIdentity = [&source](std::uint32_t handle,
                                       const char* name) {
        return std::count_if(source.layouts.begin(), source.layouts.end(),
            [handle, name](const DRW_Layout& layout) {
                return layout.handle == handle && layout.name == name;
            }) == 1;
    };
    const bool ac1021LineweightsSource = ac1021Source
        && source.layouts.size() == 3u
        && hasIdentity(0x22u, "Model")
        && hasIdentity(0x102u, "ISO A4 Size")
        && hasIdentity(0x108u, "Letter Size");
    const bool ac1021ColorwhSource = ac1021Source
        && source.layouts.size() == 3u
        && hasIdentity(0x22u, "Model")
        && hasIdentity(0x6E6u, "AutoCAD Color Index")
        && hasIdentity(0x1DBDu, "True Color");
    if (!imported
        || source.sourceFormat != dx_source_format::DWG
        || (!ac1015Source && !ac1021Source
            && source.sourceVersion != DRW::AC1024)
        || source.layouts.size()
            != ((ac1021LineweightsSource || ac1021ColorwhSource) ? 3u : 2u)
        || !source.hasNamedObjectDictionary)
        return fail("physical LAYOUT source is not an admitted AC1015/AC1021/AC1024 graph");

    std::vector<std::pair<std::uint32_t, const char*>> expected;
    if (ac1015Source && hasIdentity(0x27u, "Model")
        && hasIdentity(0x29u, "Layout1")) {
        expected = {{0x27u, "Model"}, {0x29u, "Layout1"}};
    } else if (ac1021Source && hasIdentity(0x22u, "Model")
               && hasIdentity(0xD7u, "dwgmodels.com")) {
        expected = {{0x22u, "Model"}, {0xD7u, "dwgmodels.com"}};
    } else if (ac1021LineweightsSource) {
        expected = {{0x22u, "Model"}, {0x102u, "ISO A4 Size"},
                    {0x108u, "Letter Size"}};
    } else if (ac1021ColorwhSource) {
        expected = {{0x22u, "Model"},
                    {0x6E6u, "AutoCAD Color Index"},
                    {0x1DBDu, "True Color"}};
    } else if (!ac1015Source && hasIdentity(0x22u, "Model")
        && hasIdentity(0x59u, "Layout1")) {
        expected = {{0x22u, "Model"}, {0x59u, "Layout1"}};
    } else if (!ac1015Source && hasIdentity(0xAu, "Model")
               && hasIdentity(0xFu, "Architectural Title Block")) {
        expected = {{0xAu, "Model"}, {0xFu, "Architectural Title Block"}};
    } else {
        return fail("physical LAYOUT source is outside the admitted AC1015/AC1021/AC1024 identity profiles");
    }
    const DRW::Version layoutTargetVersion = ac1021Source
        ? DRW::AC1021 : DRW::AC1024;
    const auto hasArchBlockRecord = std::count_if(
        source.blockRecords.begin(), source.blockRecords.end(),
        [](const DRW_Block_Record& record) {
            return record.handle == 0x127u
                && record.name == "Title_Block-ARCH";
        }) == 1;
    const auto hasArchEvaluationGraph = std::count_if(
        source.evaluationGraphs.begin(), source.evaluationGraphs.end(),
        [](const DRW_EvaluationGraph& graph) {
            return graph.handle == 0x1117u;
        }) == 1;
    const auto hasArchDynamicObject = [&source](std::uint32_t handle) {
        return std::count_if(source.dynamicBlockObjects.begin(),
            source.dynamicBlockObjects.end(),
            [handle](const DRW_DynamicBlockObject& object) {
                return object.handle == handle;
            }) == 1;
    };
    const bool titleBlockSource = expected[1].first == 0xFu
        && hasArchBlockRecord && hasArchEvaluationGraph
        && hasArchDynamicObject(0x1118u)
        && hasArchDynamicObject(0x1119u)
        && hasArchDynamicObject(0x111Au)
        && hasArchDynamicObject(0x111Bu)
        && hasArchDynamicObject(0x1122u);
    std::vector<const DRW_Layout*> sourceLayouts(expected.size(), nullptr);
    for (const auto& layout : source.layouts) {
        const auto found = std::find_if(expected.begin(), expected.end(),
            [&layout](const auto& item) {
                return item.first == layout.handle && item.second == layout.name;
            });
        if (found == expected.end())
            return fail("physical LAYOUT identity is outside the exact source census");
        const std::size_t index =
            static_cast<std::size_t>(found - expected.begin());
        if (sourceLayouts[index] != nullptr)
            return fail("physical LAYOUT source handle or name is duplicated");
        sourceLayouts[index] = &layout;
    }
    if (std::any_of(sourceLayouts.begin(), sourceLayouts.end(),
            [](const DRW_Layout* layout) { return layout == nullptr; }))
        return fail("one or more physical LAYOUT census identities are absent");

    const auto uniqueDictionary = [](const dx_data& data,
                                     std::uint32_t handle) {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_Dictionary*>(nullptr);
            result = &dictionary;
        }
        return result;
    };
    const auto uniqueXRecord = [](const dx_data& data, std::uint32_t handle) {
        const DRW_XRecord* result = nullptr;
        for (const DRW_XRecord& record : data.xRecords) {
            if (record.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_XRecord*>(nullptr);
            result = &record;
        }
        return result;
    };
    const auto uniqueBlockRecord = [](const dx_data& data,
                                      std::uint32_t handle) {
        const DRW_Block_Record* result = nullptr;
        for (const DRW_Block_Record& record : data.blockRecords) {
            if (record.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_Block_Record*>(nullptr);
            result = &record;
        }
        return result;
    };
    const auto uniqueVport = [](const dx_data& data, std::uint32_t handle) {
        const DRW_Vport* result = nullptr;
        for (const DRW_Vport& vport : data.VPorts) {
            if (vport.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_Vport*>(nullptr);
            result = &vport;
        }
        return result;
    };
    const auto uniqueViewport = [](const dx_data& data, std::uint32_t handle) {
        const DRW_Viewport* result = nullptr;
        const auto inspect = [&result, handle](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr || entity->handle != handle)
                    continue;
                const auto* viewport =
                    dynamic_cast<const DRW_Viewport*>(entity);
                if (viewport == nullptr || result != nullptr)
                    return false;
                result = viewport;
            }
            return true;
        };
        if (!inspect(data.mBlock))
            return static_cast<const DRW_Viewport*>(nullptr);
        for (const dx_ifaceBlock* block : data.blocks)
            if (!inspect(block))
                return static_cast<const DRW_Viewport*>(nullptr);
        return result;
    };
    const auto sameCoord = [](const DRW_Coord& lhs, const DRW_Coord& rhs) {
        return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
    };
    const auto sameVariant = [&sameCoord](const DRW_Variant& lhs,
                                          const DRW_Variant& rhs) {
        if (lhs.code() != rhs.code() || lhs.type() != rhs.type())
            return false;
        switch (lhs.type()) {
        case DRW_Variant::STRING:
            return lhs.content.s != nullptr && rhs.content.s != nullptr
                && *lhs.content.s == *rhs.content.s;
        case DRW_Variant::INTEGER:
            return lhs.i_val() == rhs.i_val();
        case DRW_Variant::INTEGER64:
            return lhs.i64_val() == rhs.i64_val();
        case DRW_Variant::DOUBLE:
            return lhs.d_val() == rhs.d_val();
        case DRW_Variant::COORD:
            return lhs.coord() != nullptr && rhs.coord() != nullptr
                && sameCoord(*lhs.coord(), *rhs.coord());
        case DRW_Variant::BINARY:
            return lhs.binary() != nullptr && rhs.binary() != nullptr
                && *lhs.binary() == *rhs.binary();
        case DRW_Variant::INVALID:
            return true;
        }
        return false;
    };
    const auto sameVariants = [&sameVariant](
            const std::vector<DRW_Variant>& lhs,
            const std::vector<DRW_Variant>& rhs) {
        return lhs.size() == rhs.size()
            && std::equal(lhs.begin(), lhs.end(), rhs.begin(), sameVariant);
    };
    const auto sameAsciiSymbol = [](const std::string& lhs,
                                    const std::string& rhs) {
        return lhs.size() == rhs.size()
            && std::equal(lhs.begin(), lhs.end(), rhs.begin(),
                [](unsigned char left, unsigned char right) {
                    return std::toupper(left) == std::toupper(right);
                });
    };
    const auto sameDxfFields = [&sameCoord](
            const DRW_Layout& lhs, const DRW_Layout& rhs) {
        return lhs.name == rhs.name
            && lhs.pageSetupName == rhs.pageSetupName
            && lhs.printerConfig == rhs.printerConfig
            && lhs.plotLayoutFlags == rhs.plotLayoutFlags
            && lhs.marginLeft == rhs.marginLeft
            && lhs.marginBottom == rhs.marginBottom
            && lhs.marginRight == rhs.marginRight
            && lhs.marginTop == rhs.marginTop
            && lhs.paperWidth == rhs.paperWidth
            && lhs.paperHeight == rhs.paperHeight
            && lhs.paperSize == rhs.paperSize
            && lhs.plotOriginX == rhs.plotOriginX
            && lhs.plotOriginY == rhs.plotOriginY
            && lhs.paperUnits == rhs.paperUnits
            && lhs.plotRotation == rhs.plotRotation
            && lhs.plotType == rhs.plotType
            && lhs.windowMinX == rhs.windowMinX
            && lhs.windowMinY == rhs.windowMinY
            && lhs.windowMaxX == rhs.windowMaxX
            && lhs.windowMaxY == rhs.windowMaxY
            && lhs.plotViewName == rhs.plotViewName
            && lhs.realWorldUnits == rhs.realWorldUnits
            && lhs.drawingUnits == rhs.drawingUnits
            && lhs.currentStyleSheet == rhs.currentStyleSheet
            && lhs.scaleType == rhs.scaleType
            && lhs.scaleFactor == rhs.scaleFactor
            && lhs.paperImageOriginX == rhs.paperImageOriginX
            && lhs.paperImageOriginY == rhs.paperImageOriginY
            && lhs.shadePlotMode == rhs.shadePlotMode
            && lhs.shadePlotResLevel == rhs.shadePlotResLevel
            && lhs.shadePlotCustomDPI == rhs.shadePlotCustomDPI
            && lhs.layoutFlags == rhs.layoutFlags
            && lhs.tabOrder == rhs.tabOrder
            && sameCoord(lhs.ucsOrigin, rhs.ucsOrigin)
            && lhs.limMinX == rhs.limMinX
            && lhs.limMinY == rhs.limMinY
            && lhs.limMaxX == rhs.limMaxX
            && lhs.limMaxY == rhs.limMaxY
            && sameCoord(lhs.insPoint, rhs.insPoint)
            && sameCoord(lhs.ucsXAxis, rhs.ucsXAxis)
            && sameCoord(lhs.ucsYAxis, rhs.ucsYAxis)
            && lhs.elevation == rhs.elevation
            && lhs.orthoViewType == rhs.orthoViewType
            && sameCoord(lhs.extMin, rhs.extMin)
            && sameCoord(lhs.extMax, rhs.extMax)
            && lhs.plotViewHandle.ref == rhs.plotViewHandle.ref
            && lhs.shadePlotHandle.ref == rhs.shadePlotHandle.ref
            && lhs.baseUcsHandle.ref == rhs.baseUcsHandle.ref
            && lhs.namedUcsHandle.ref == rhs.namedUcsHandle.ref
            // DXF carries extension-dictionary presence in the reserved
            // ACAD_XDICTIONARY group, not in the DWG-only common-object flag.
            && rhs.extensionDictionaryFlag() == 0u;
    };
    const auto sameViewportProjection = [&sameCoord](
            const DRW_Viewport& lhs, const DRW_Viewport& rhs) {
        return lhs.space == rhs.space && lhs.layer == rhs.layer
            && sameCoord(lhs.basePoint, rhs.basePoint)
            && lhs.pswidth == rhs.pswidth && lhs.psheight == rhs.psheight
            && lhs.centerPX == rhs.centerPX && lhs.centerPY == rhs.centerPY
            && sameCoord(lhs.viewTarget, rhs.viewTarget)
            && sameCoord(lhs.viewDir, rhs.viewDir)
            && lhs.viewHeight == rhs.viewHeight;
    };
    const auto collectViewports = [](const dx_data& data) {
        std::vector<const DRW_Viewport*> result;
        std::set<std::uint32_t> handles;
        const auto visit = [&result, &handles](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                const auto* viewport =
                    dynamic_cast<const DRW_Viewport*>(entity);
                if (viewport == nullptr)
                    continue;
                if (viewport->handle == 0u
                    || viewport->handle == DRW::NoHandle
                    || !handles.insert(viewport->handle).second)
                    return false;
                result.push_back(viewport);
            }
            return true;
        };
        if (!visit(data.mBlock))
            return std::pair<bool, std::vector<const DRW_Viewport*>>{
                false, {}};
        for (const dx_ifaceBlock* block : data.blocks)
            if (!visit(block))
                return std::pair<bool, std::vector<const DRW_Viewport*>>{
                    false, {}};
        return std::pair<bool, std::vector<const DRW_Viewport*>>{
            true, std::move(result)};
    };

    const auto layoutDictionary = [&uniqueDictionary](const dx_data& data) {
        if (!data.hasNamedObjectDictionary)
            return static_cast<const DRW_Dictionary*>(nullptr);
        const auto entry = std::find_if(
            data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& item) {
                return item.m_name == "ACAD_LAYOUT";
            });
        if (entry == data.namedObjectDictionary.m_entries.end()
            || std::count_if(data.namedObjectDictionary.m_entries.begin(),
                             data.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& item) {
                    return item.m_name == "ACAD_LAYOUT";
                }) != 1)
            return static_cast<const DRW_Dictionary*>(nullptr);
        return uniqueDictionary(data, entry->m_handle);
    };
    const DRW_Dictionary* sourceLayoutDictionary = layoutDictionary(source);
    if (sourceLayoutDictionary == nullptr
        || sourceLayoutDictionary->parentHandle
            != source.namedObjectDictionary.handle
        || sourceLayoutDictionary->m_entries.size() != source.layouts.size())
        return fail("physical ACAD_LAYOUT dictionary root or cardinality is not uniquely closed");
    std::vector<std::uint32_t> layoutExtensionFrameHandles;
    if (ac1021LineweightsSource || ac1021ColorwhSource) {
        for (const DRW_Layout* layout : sourceLayouts) {
            if (layout->xDictHandle == 0u)
                continue;
            const DRW_Dictionary* extension =
                uniqueDictionary(source, layout->xDictHandle);
            if (extension == nullptr)
                return fail("physical lineweights LAYOUT extension dictionary is not unique");
            layoutExtensionFrameHandles.push_back(extension->handle);
            for (const DRW_Dictionary::Entry& entry : extension->m_entries)
                layoutExtensionFrameHandles.push_back(entry.m_handle);
        }
        std::sort(layoutExtensionFrameHandles.begin(),
                  layoutExtensionFrameHandles.end());
        if (std::adjacent_find(layoutExtensionFrameHandles.begin(),
                               layoutExtensionFrameHandles.end())
            != layoutExtensionFrameHandles.end())
            return fail("physical lineweights LAYOUT extension frame identity is aliased");
    }
    const auto uniqueDictionaryWithDefault = [](
            const dx_data& data, std::uint32_t handle) {
        const DRW_DictionaryWithDefault* result = nullptr;
        for (const DRW_DictionaryWithDefault& dictionary :
             data.dictionaryWithDefaults) {
            if (dictionary.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_DictionaryWithDefault*>(nullptr);
            result = &dictionary;
        }
        return result;
    };
    const auto uniqueDictionaryEntry = [](
            const DRW_Dictionary& dictionary, const std::string& name) {
        const DRW_Dictionary::Entry* result = nullptr;
        for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
            if (entry.m_name != name)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_Dictionary::Entry*>(nullptr);
            result = &entry;
        }
        return result;
    };
    if (ac1015Source) {
        const std::array<std::pair<const char*, std::uint32_t>, 5> roots{{
            {"ACAD_GROUP", 0x0Du},
            {"ACAD_PLOTSTYLENAME", 0x0Eu},
            {"ACAD_MLINESTYLE", 0x17u},
            {"ACAD_PLOTSETTINGS", 0x19u},
            {"ACAD_LAYOUT", 0x1Au}}};
        const DRW_Dictionary& nod = source.namedObjectDictionary;
        if (nod.handle != 0x0Cu || nod.parentHandle != 0u
            || nod.hardOwner != 0 || nod.cloning != 1 || nod.countCap
            || !nod.hasCompleteDwgEntries() || nod.m_entries.size() != 5u
            || !nod.appData.empty() || !nod.extData.empty()
            || nod.hasDataStorageBinaryData() || nod.hasDwgCommonLinkTail()
            || !nod.reactorHandles.empty())
            return fail("physical AC1015 NOD is outside the exact five-key source profile");
        for (const auto& identity : roots) {
            const DRW_Dictionary::Entry* edge =
                uniqueDictionaryEntry(nod, identity.first);
            if (edge == nullptr || edge->m_handle != identity.second)
                return fail("physical AC1015 NOD name/handle inventory differs from independent source evidence");
        }
        for (const auto& identity : {roots[0], roots[3]}) {
            const DRW_Dictionary* dictionary =
                uniqueDictionary(source, identity.second);
            if (dictionary == nullptr || dictionary->parentHandle != nod.handle
                || dictionary->hardOwner != 0 || dictionary->cloning != 1
                || dictionary->countCap || !dictionary->hasCompleteDwgEntries()
                || !dictionary->m_entries.empty()
                || !dictionary->appData.empty() || !dictionary->extData.empty()
                || dictionary->hasDataStorageBinaryData()
                || dictionary->hasDwgCommonLinkTail()
                || dictionary->reactorHandles
                    != std::vector<std::uint32_t>{nod.handle})
                return fail("physical AC1015 empty NOD child dictionary owner/reactor shape changed");
        }
        const DRW_Dictionary* mlineDictionary =
            uniqueDictionary(source, roots[2].second);
        const DRW_DictionaryWithDefault* plotStyleDictionary =
            uniqueDictionaryWithDefault(source, roots[1].second);
        const DRW_Dictionary::Entry* mlineStyleEntry = mlineDictionary == nullptr
            ? nullptr : uniqueDictionaryEntry(*mlineDictionary, "Standard");
        const DRW_Dictionary::Entry* defaultStyleEntry =
            plotStyleDictionary == nullptr ? nullptr
                : uniqueDictionaryEntry(*plotStyleDictionary, "Normal");
        const bool typedMlineStyle = std::count_if(
            source.mLineStyles.begin(), source.mLineStyles.end(),
            [mlineStyleEntry](const DRW_MLineStyle& style) {
                return mlineStyleEntry != nullptr
                    && style.handle == mlineStyleEntry->m_handle
                    && style.name == "Standard"
                    && style.parentHandle == 0x17u
                    && style.reactorHandles
                        == std::vector<std::uint32_t>{0x17u};
            }) == 1;
        if (mlineDictionary == nullptr
            || mlineDictionary->parentHandle != nod.handle
            || mlineDictionary->hardOwner != 0
            || mlineDictionary->cloning != 1 || mlineDictionary->countCap
            || !mlineDictionary->hasCompleteDwgEntries()
            || mlineDictionary->m_entries.size() != 1u
            || mlineDictionary->reactorHandles
                != std::vector<std::uint32_t>{nod.handle}
            || mlineStyleEntry == nullptr || !typedMlineStyle
            || plotStyleDictionary == nullptr
            || plotStyleDictionary->parentHandle != nod.handle
            || plotStyleDictionary->hardOwner != 0
            || plotStyleDictionary->cloning != 1
            || plotStyleDictionary->countCap
            || !plotStyleDictionary->hasCompleteDwgEntries()
            || plotStyleDictionary->m_entries.size() != 1u
            || plotStyleDictionary->reactorHandles
                != std::vector<std::uint32_t>{nod.handle}
            || defaultStyleEntry == nullptr
            || defaultStyleEntry->m_handle
                != plotStyleDictionary->m_defaultEntryHandle
            || plotStyleDictionary->m_defaultEntryHandle != 0x0Fu)
            return fail("physical AC1015 MLINESTYLE/DICTIONARYWDFLT NOD target closure changed");
    }
    for (const DRW_Layout* layout : sourceLayouts) {
        const std::uint32_t layoutHandle = layout->handle;
        const auto rootEntry = std::find_if(
            sourceLayoutDictionary->m_entries.begin(),
            sourceLayoutDictionary->m_entries.end(),
            [layout](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == layout->name
                    && entry.m_handle == layout->handle;
            });
        const DRW_Block_Record* blockRecord = uniqueBlockRecord(
            source, layout->paperSpaceBlockRecordHandle.ref);
        const DRW_Dictionary* extension =
            uniqueDictionary(source, layout->xDictHandle);
        if (layout->parentHandle != sourceLayoutDictionary->handle
            || layout->plotViewHandle.ref != 0
            || layout->shadePlotHandle.ref != 0
            || layout->baseUcsHandle.ref != 0
            || layout->namedUcsHandle.ref != 0
            || rootEntry == sourceLayoutDictionary->m_entries.end()
            || std::count_if(sourceLayoutDictionary->m_entries.begin(),
                             sourceLayoutDictionary->m_entries.end(),
                [layout](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == layout->name
                        && entry.m_handle == layout->handle;
                }) != 1
            || blockRecord == nullptr
            || blockRecord->layoutHandle != layoutHandle
            || ((layout->xDictHandle == 0u) != (extension == nullptr))
            || (extension != nullptr
                && (extension->parentHandle != layoutHandle
                    || extension->hardOwner != 1
                    || extension->cloning != 1
                    || !extension->hasCompleteDwgEntries()
                    || extension->m_entries.empty()
                    || extension->m_entries.size() > 2u))
            || layout->viewportCount < 0
            || layout->viewportCount
                != static_cast<std::int32_t>(layout->viewportHandles.size()))
            return fail("physical LAYOUT root, BLOCK_RECORD backlink, extension owner, or viewport count/list is inconsistent");
        for (const std::uint32_t viewportHandle : layout->viewportHandles) {
            const DRW_Viewport* viewport =
                uniqueViewport(source, viewportHandle);
            if (viewport == nullptr || viewport->space != DRW::PaperSpace)
                return fail("physical LAYOUT viewport list contains a missing or non-paperspace target");
        }
        if (extension != nullptr) {
            std::set<std::string> names;
            std::set<std::uint32_t> handles;
            for (const DRW_Dictionary::Entry& entry : extension->m_entries) {
                if ((entry.m_name != "ADSK_XREC_LAYOUTTHUMBNAIL"
                        && entry.m_name != "ImpressionDefaultExportArea")
                    || !names.insert(entry.m_name).second
                    || !handles.insert(entry.m_handle).second)
                    return fail("physical LAYOUT extension dictionary is outside the admitted key profile");
                const DRW_XRecord* record = uniqueXRecord(source, entry.m_handle);
                if (record == nullptr || record->parentHandle != extension->handle
                    || record->m_rawDataValid
                    || !record->m_handleValues.empty())
                    return fail("physical LAYOUT extension XRECORD target is missing, ambiguous, or contains unqualified references");
            }
        }
        if (ac1015Source) {
            if (layout->lastActiveViewportHandle.ref != 0u
                || !layout->viewportHandles.empty())
                return fail("physical AC1015 LAYOUT viewports are outside the exact local source profile");
        } else if (layout->name == "Model") {
            if (ac1021LineweightsSource || ac1021ColorwhSource) {
                if (layout->lastActiveViewportHandle.ref != 0u)
                    return fail("physical lineweights Model LAYOUT has an unexpected active viewport handle");
            } else {
                const DRW_Vport* active =
                    uniqueVport(source, layout->lastActiveViewportHandle.ref);
                if (active == nullptr)
                    return fail("physical Model LAYOUT last-active handle does not resolve to a VPORT record");
            }
        } else if (layout->lastActiveViewportHandle.ref != 0) {
            if (std::find(layout->viewportHandles.begin(),
                          layout->viewportHandles.end(),
                          layout->lastActiveViewportHandle.ref)
                == layout->viewportHandles.end()
                || uniqueViewport(source,
                    layout->lastActiveViewportHandle.ref) == nullptr)
                return fail("physical paper LAYOUT last-active handle is not a member VIEWPORT");
        }
    }

    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-layout-physical-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "preserve physical LAYOUT destination\n";
        {
            std::ofstream existing(outputPath, std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed physical LAYOUT destination sentinel");
        }
        // The AC1024 LAYER_CONTROL frame is bound to the import adapter
        // session, matching dwg2dxf's import-and-export flow.
        dx_iface& writer = sourceReader;
        const auto exportPartial = [&]() {
            return writer.fileExport(
                outputPath.string(), layoutTargetVersion, binary, &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        DRW_Layout* mutableLayout = nullptr;
        for (DRW_Layout& layout : source.layouts)
            if (layout.handle == expected[1].first)
                mutableLayout = &layout;
        if (mutableLayout == nullptr)
            return fail("physical Layout1 could not be selected for atomic refusal");
        const dwgHandle originalBlockRecord =
            mutableLayout->paperSpaceBlockRecordHandle;
        std::vector<std::uint32_t> qualificationHandles;
        qualificationHandles.reserve(expected.size() + 8u);
        for (const auto& identity : expected)
            qualificationHandles.push_back(identity.first);
        if (ac1015Source) {
            qualificationHandles.insert(qualificationHandles.end(),
                {0x0Cu, 0x0Du, 0x0Eu, 0x0Fu, 0x17u, 0x18u, 0x19u, 0x1Au});
            std::sort(qualificationHandles.begin(), qualificationHandles.end());
            if (std::adjacent_find(qualificationHandles.begin(),
                                   qualificationHandles.end())
                != qualificationHandles.end()
                || qualificationHandles.size() != 10u
                || source.dwgReadOutcome.opaqueViewCallbacks != 10u)
                return fail("physical AC1015 callback inventory is not the exact ten-frame profile");
        }
        std::vector<bool> qualifiedBeforeFailure;
        qualifiedBeforeFailure.reserve(qualificationHandles.size());
        for (const std::uint32_t handle : qualificationHandles)
            qualifiedBeforeFailure.push_back(
                DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, handle));
        mutableLayout->paperSpaceBlockRecordHandle.ref = DRW::NoHandle;
        const bool invalidOwnerRejected = !exportPartial();
        std::ifstream refusedOutput(outputPath, std::ios::binary);
        const std::string refusedContents{
            std::istreambuf_iterator<char>{refusedOutput}, {}};
        mutableLayout->paperSpaceBlockRecordHandle = originalBlockRecord;
        bool qualificationsUnchanged = true;
        for (std::size_t index = 0; index < qualificationHandles.size(); ++index)
            qualificationsUnchanged = qualificationsUnchanged
                && DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, qualificationHandles[index])
                    == qualifiedBeforeFailure[index];
        if (titleBlockSource) {
            auto visibility = std::find_if(
                source.dynamicBlockObjects.begin(),
                source.dynamicBlockObjects.end(),
                [](const DRW_DynamicBlockObject& object) {
                    return object.m_kind
                        == DRW_DynamicBlockObject::Kind::VisibilityParameter;
                });
            if (visibility == source.dynamicBlockObjects.end()
                || visibility->m_blockHandles.empty())
                return fail("physical title-block visibility parameter could not be selected for refusal");
            const std::size_t qualifiedBeforeVisibilityFailure =
                DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                    source);
            const std::uint32_t lastVisibilityHandle =
                visibility->m_blockHandles.back();
            visibility->m_blockHandles.pop_back();
            const bool incompleteVisibilityRejected = !exportPartial();
            std::ifstream visibilityRefusedOutput(
                outputPath, std::ios::binary);
            const std::string visibilityRefusedContents{
                std::istreambuf_iterator<char>{visibilityRefusedOutput}, {}};
            visibility->m_blockHandles.push_back(lastVisibilityHandle);
            if (!incompleteVisibilityRejected
                || visibilityRefusedContents != sentinel
                || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                    source) != qualifiedBeforeVisibilityFailure)
                return fail("incomplete physical visibility target set was not refused atomically");
        }
        if (!invalidOwnerRejected || refusedContents != sentinel
            || !qualificationsUnchanged)
            return fail("invalid physical LAYOUT block-record target was not refused atomically");
        if (!exportPartial())
            return fail("corrected physical LAYOUT graph could not retry on the same adapter");
        if (ac1021Source && !ac1021LineweightsSource
            && !ac1021ColorwhSource) {
            for (const std::uint32_t handle :
                    {0x205u, 0x288u, 0x3BFu, 0x3C0u}) {
                if (!DxIfaceStandardDwgCaptureTestAccess::standardDwgOutputQualified(
                        writer, source.importGeneration, handle))
                    return fail("physical AC1021 LAYOUT extension DICTIONARY/XRECORD frame "
                        + std::to_string(handle)
                        + " lacks finalized standard output proof");
            }
            DxIfaceStandardDwgCaptureTestAccess::
                printStandardDwgOutputProofHandles(
                    writer, source.importGeneration);
        }
        if (ac1021LineweightsSource || ac1021ColorwhSource) {
            for (const std::uint32_t handle : layoutExtensionFrameHandles)
                if (!DxIfaceStandardDwgCaptureTestAccess::
                        standardDwgOutputQualified(
                            writer, source.importGeneration, handle))
                    return fail("physical lineweights LAYOUT extension frame "
                        + std::to_string(handle)
                        + " lacks finalized standard output proof");
            DxIfaceStandardDwgCaptureTestAccess::
                printStandardDwgOutputProofHandles(
                    writer, source.importGeneration);
        }
        if (!ac1021Source && source.dwgReadOutcome.opaqueViewCallbacks != 0u
            && DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source) != source.dwgReadOutcome.opaqueViewCallbacks)
            return fail("physical LAYOUT output callback count is "
                + std::to_string(
                    DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                        source))
                + "/" + std::to_string(
                    source.dwgReadOutcome.opaqueViewCallbacks));
        for (const std::uint32_t handle : qualificationHandles)
            if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, handle))
                return fail("physical LAYOUT output did not qualify the complete selected callback graph");
        if (titleBlockSource) {
            constexpr std::array<std::uint32_t, 9> qualifiedTitleGraph{{
                0xAu, 0xFu, 0x1117u, 0x1118u, 0x1119u, 0x111Au, 0x111Bu,
                0x111Cu, 0x1122u}};
            for (const std::uint32_t handle : qualifiedTitleGraph)
                if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                        source, source.importGeneration, handle))
                    return fail("physical Title_Block-ARCH retry did not qualify a required LAYOUT/dynamic graph callback identity");
            if (source.dwgReadOutcome.opaqueViewCallbacks != 109u
                || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                    source) != 109u
                || !DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, 0x52u))
                return fail("physical Title_Block-ARCH retry did not qualify all 109 source callbacks, including the exact VIEWPORT 0x52 profile");
        }
        for (const auto& identity : expected)
            if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, identity.first))
                return fail("physical LAYOUT source identity was not committed with the successful export");

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != layoutTargetVersion
            || output.layouts.size() != expected.size())
            return fail("physical LAYOUT output did not freshly reimport at its selected target version");
        const DRW_Dictionary* outputLayoutDictionary = layoutDictionary(output);
        if (outputLayoutDictionary == nullptr
            || outputLayoutDictionary->parentHandle
                != output.namedObjectDictionary.handle
            || outputLayoutDictionary->m_entries.size() != output.layouts.size())
            return fail("physical ACAD_LAYOUT output dictionary was not freshly readable");
        if (ac1015Source) {
            const DRW_Dictionary& outputNod = output.namedObjectDictionary;
            if (outputNod.parentHandle != 0u || outputNod.hardOwner != 0
                || outputNod.cloning != source.namedObjectDictionary.cloning
                || outputNod.m_entries.size() != 5u)
                return fail("physical AC1015 NOD output fields or five-key cardinality changed");
            for (const auto& sourceRoot : source.namedObjectDictionary.m_entries) {
                const DRW_Dictionary::Entry* outputRoot =
                    uniqueDictionaryEntry(outputNod, sourceRoot.m_name);
                const auto expectedRootRole =
                    sourceRoot.m_dxfHandleCode
                        == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                    ? (source.namedObjectDictionary.hardOwner
                        ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                        : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)
                    : sourceRoot.m_dxfHandleCode;
                if (outputRoot == nullptr
                    || outputRoot->m_dxfHandleCode
                        != expectedRootRole)
                    return fail("physical AC1015 NOD output key or handle role did not read back");
                if (sourceRoot.m_name == "ACAD_LAYOUT") {
                    if (outputRoot->m_handle != outputLayoutDictionary->handle
                        || outputLayoutDictionary->parentHandle != outputNod.handle
                        || outputLayoutDictionary->m_entries.size() != 2u)
                        return fail("physical AC1015 ACAD_LAYOUT NOD edge or output owner changed");
                    for (const char* layoutName : {"Model", "Layout1"}) {
                        const auto outputLayout = std::find_if(
                            output.layouts.begin(), output.layouts.end(),
                            [layoutName](const DRW_Layout& layout) {
                                return layout.name == layoutName;
                            });
                        const DRW_Dictionary::Entry* child =
                            uniqueDictionaryEntry(*outputLayoutDictionary,
                                                  layoutName);
                        if (outputLayout == output.layouts.end()
                            || child == nullptr
                            || child->m_handle != outputLayout->handle
                            || outputLayout->parentHandle
                                != outputLayoutDictionary->handle)
                            return fail("physical AC1015 ACAD_LAYOUT child name/handle/owner edge changed");
                    }
                } else if (sourceRoot.m_name == "ACAD_GROUP"
                           || sourceRoot.m_name == "ACAD_PLOTSETTINGS") {
                    const DRW_Dictionary* child =
                        uniqueDictionary(output, outputRoot->m_handle);
                    if (child == nullptr || child->parentHandle != outputNod.handle
                        || !child->m_entries.empty()
                        || child->reactorHandles
                            != std::vector<std::uint32_t>{outputNod.handle})
                        return fail("physical AC1015 empty NOD dictionary owner/reactor changed");
                } else if (sourceRoot.m_name == "ACAD_MLINESTYLE") {
                    const DRW_Dictionary* child =
                        uniqueDictionary(output, outputRoot->m_handle);
                    const DRW_Dictionary::Entry* styleEntry = child == nullptr
                        ? nullptr : uniqueDictionaryEntry(*child, "Standard");
                    const auto outputStyle = styleEntry == nullptr
                        ? output.mLineStyles.end()
                        : std::find_if(output.mLineStyles.begin(),
                            output.mLineStyles.end(),
                            [styleEntry](const DRW_MLineStyle& style) {
                                return style.handle == styleEntry->m_handle
                                    && style.name == "Standard";
                            });
                    if (child == nullptr
                        || child->parentHandle != outputNod.handle
                        || child->reactorHandles
                            != std::vector<std::uint32_t>{outputNod.handle}
                        || child->m_entries.size() != 1u
                        || styleEntry == nullptr
                        || outputStyle == output.mLineStyles.end()
                        || outputStyle->parentHandle != child->handle
                        || outputStyle->reactorHandles
                            != std::vector<std::uint32_t>{child->handle})
                        return fail("physical AC1015 MLINESTYLE NOD child/owner/reactor graph changed");
                } else if (sourceRoot.m_name == "ACAD_PLOTSTYLENAME") {
                    const DRW_DictionaryWithDefault* child =
                        uniqueDictionaryWithDefault(output, outputRoot->m_handle);
                    const DRW_Dictionary::Entry* normal = child == nullptr
                        ? nullptr : uniqueDictionaryEntry(*child, "Normal");
                    if (child == nullptr
                        || child->parentHandle != outputNod.handle
                        || child->reactorHandles
                            != std::vector<std::uint32_t>{outputNod.handle}
                        || child->m_entries.size() != 1u || normal == nullptr
                        || normal->m_handle != child->m_defaultEntryHandle)
                        return fail("physical AC1015 plot-style default NOD child/owner/reactor graph changed");
                } else {
                    return fail("physical AC1015 output contains an unexpected NOD key");
                }
            }
        }

        for (std::size_t index = 0; index < sourceLayouts.size(); ++index) {
            const DRW_Layout& sourceLayout = *sourceLayouts[index];
            const auto outputMatch = std::find_if(
                output.layouts.begin(), output.layouts.end(),
                [&sourceLayout](const DRW_Layout& candidate) {
                    return candidate.name == sourceLayout.name;
                });
            if (outputMatch == output.layouts.end()
                || std::count_if(output.layouts.begin(), output.layouts.end(),
                    [&sourceLayout](const DRW_Layout& candidate) {
                        return candidate.name == sourceLayout.name;
                    }) != 1
                || !sameDxfFields(sourceLayout, *outputMatch))
                return fail("physical LAYOUT plot-settings or layout fields changed on DXF readback");
            const auto outputRootEntry = std::find_if(
                outputLayoutDictionary->m_entries.begin(),
                outputLayoutDictionary->m_entries.end(),
                [&sourceLayout, &outputMatch](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == sourceLayout.name
                        && entry.m_handle == outputMatch->handle;
                });
            const DRW_Block_Record* sourceBlockRecord = uniqueBlockRecord(
                source, sourceLayout.paperSpaceBlockRecordHandle.ref);
            const DRW_Block_Record* outputBlockRecord = uniqueBlockRecord(
                output, outputMatch->paperSpaceBlockRecordHandle.ref);
            const DRW_Dictionary* sourceExtension =
                uniqueDictionary(source, sourceLayout.xDictHandle);
            const DRW_Dictionary* outputExtension =
                uniqueDictionary(output, outputMatch->xDictHandle);
            if (outputRootEntry == outputLayoutDictionary->m_entries.end()
                || std::count_if(outputLayoutDictionary->m_entries.begin(),
                                 outputLayoutDictionary->m_entries.end(),
                    [&sourceLayout, &outputMatch](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == sourceLayout.name
                            && entry.m_handle == outputMatch->handle;
                    }) != 1
                || outputMatch->parentHandle != outputLayoutDictionary->handle
                || sourceBlockRecord == nullptr || outputBlockRecord == nullptr
                || !sameAsciiSymbol(sourceBlockRecord->name,
                                    outputBlockRecord->name)
                || sourceBlockRecord->layoutHandle != sourceLayout.handle
                || outputBlockRecord->layoutHandle != outputMatch->handle
                || ((sourceExtension == nullptr)
                    != (outputExtension == nullptr))
                || (sourceExtension != nullptr
                    && (sourceExtension->parentHandle != sourceLayout.handle
                        || outputExtension->parentHandle != outputMatch->handle
                        || sourceExtension->cloning != outputExtension->cloning
                        || sourceExtension->hardOwner != outputExtension->hardOwner
                        || sourceExtension->m_entries.size()
                            != outputExtension->m_entries.size())))
                return fail("physical LAYOUT ACAD_LAYOUT membership, BLOCK_RECORD backlink, or extension owner changed on output/readback");
            for (std::size_t entry = 0;
                 sourceExtension != nullptr
                     && entry < sourceExtension->m_entries.size(); ++entry) {
                const DRW_Dictionary::Entry& sourceEntry =
                    sourceExtension->m_entries[entry];
                const DRW_Dictionary::Entry& outputEntry =
                    outputExtension->m_entries[entry];
                const DRW_XRecord* sourceChild =
                    uniqueXRecord(source, sourceEntry.m_handle);
                const DRW_XRecord* outputChild =
                    uniqueXRecord(output, outputEntry.m_handle);
                if (sourceEntry.m_name != outputEntry.m_name
                    || sourceChild == nullptr || outputChild == nullptr
                    || sourceChild->parentHandle != sourceExtension->handle
                    || outputChild->parentHandle != outputExtension->handle
                    || sourceChild->m_cloning != outputChild->m_cloning
                    || sourceChild->m_handleValues.size()
                        != outputChild->m_handleValues.size()
                    || !sameVariants(sourceChild->m_values,
                                     outputChild->m_values)
                    || !sameVariants(sourceChild->m_dataEntries,
                                     outputChild->m_dataEntries)
                    || sourceChild->reactorHandles
                        != std::vector<std::uint32_t>{sourceExtension->handle}
                    || outputChild->reactorHandles
                        != std::vector<std::uint32_t>{outputExtension->handle})
                    return fail("physical LAYOUT extension key, XRECORD payload, reactor or owner edge changed on output/readback");
            }

            if (!sourceLayout.viewportHandles.empty()) {
                const auto sourceViewportSet = collectViewports(source);
                const auto outputViewportSet = collectViewports(output);
                std::size_t expectedViewportCount = 0u;
                for (const DRW_Layout* candidate : sourceLayouts)
                    expectedViewportCount +=
                        candidate->viewportHandles.size();
                if (!sourceViewportSet.first || !outputViewportSet.first
                    || sourceViewportSet.second.size()
                        != expectedViewportCount
                    || outputViewportSet.second.size()
                        != expectedViewportCount)
                    return fail("physical LAYOUT viewport-list source/output cardinality is not closed");
                std::set<std::uint32_t> matchedHandles;
                for (const std::uint32_t sourceHandle :
                     sourceLayout.viewportHandles) {
                    const DRW_Viewport* sourceViewport =
                        uniqueViewport(source, sourceHandle);
                    if (sourceViewport == nullptr)
                        return fail("physical LAYOUT viewport-list member disappeared from its source container");
                    const DRW_Viewport* outputViewport = nullptr;
                    for (const DRW_Viewport* candidate :
                         outputViewportSet.second) {
                        if (!sameViewportProjection(*sourceViewport,
                                                    *candidate))
                            continue;
                        if (outputViewport != nullptr)
                            return fail("physical LAYOUT viewport-list member has an ambiguous output field match");
                        outputViewport = candidate;
                    }
                    if (outputViewport == nullptr
                        || !matchedHandles.insert(outputViewport->handle).second)
                        return fail("physical LAYOUT viewport-list source identity did not map uniquely to output");
                }
            }

            if (ac1015Source) {
                if (sourceLayout.lastActiveViewportHandle.ref != 0u
                    || outputMatch->lastActiveViewportHandle.ref != 0u)
                    return fail("physical AC1015 LAYOUT active-viewport field changed");
            } else if (sourceLayout.name == "Model") {
                if (ac1021LineweightsSource || ac1021ColorwhSource) {
                    if (sourceLayout.lastActiveViewportHandle.ref != 0u
                        || outputMatch->lastActiveViewportHandle.ref != 0u)
                        return fail("physical lineweights Model LAYOUT active viewport field changed on output/readback");
                } else {
                    const DRW_Vport* sourceActive = uniqueVport(
                        source, sourceLayout.lastActiveViewportHandle.ref);
                    const DRW_Vport* outputActive = uniqueVport(
                        output, outputMatch->lastActiveViewportHandle.ref);
                    if (sourceActive == nullptr || outputActive == nullptr
                        || !sameAsciiSymbol(sourceActive->name, outputActive->name))
                        return fail("physical Model LAYOUT last-active VPORT identity changed on output/readback");
                }
            } else {
                const DRW_Viewport* sourceActive = uniqueViewport(
                    source, sourceLayout.lastActiveViewportHandle.ref);
                const DRW_Viewport* outputActive = uniqueViewport(
                    output, outputMatch->lastActiveViewportHandle.ref);
                if (sourceActive == nullptr || outputActive == nullptr
                    || std::find(sourceLayout.viewportHandles.begin(),
                                 sourceLayout.viewportHandles.end(),
                                 sourceActive->handle)
                        == sourceLayout.viewportHandles.end()
                    || !sameViewportProjection(*sourceActive, *outputActive))
                    return fail("physical paper LAYOUT last-active VIEWPORT role or field identity changed on output/readback");
            }
        }
        if (titleBlockSource
            && !physicalTitleBlockDynamicGraphReadback(
                source, output, outputPath, binary))
            return false;
        std::cerr << "Physical LAYOUT " << (binary ? "binary" : "ASCII")
                  << " readback passed for ";
        for (std::size_t index = 0u; index < expected.size(); ++index)
            std::cerr << (index == 0u ? "" : "/") << expected[index].second;
        std::cerr << " plot and layout fields, "
                     "ACAD_LAYOUT and BLOCK_RECORD links, extension dictionary/"
                     "XRECORD ownership, last-active target roles, atomic refusal "
                     "and same-adapter retry"
                  << (titleBlockSource
                        ? "; Title_Block-ARCH dynamic graph readback"
                        : "")
                  << ".\n";
    }
    return true;
}

bool physicalAc1018LayoutOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1018
        || source.layouts.size() != 3u
        || !source.hasNamedObjectDictionary)
        return fail("physical AC1018 LAYOUT source is outside the three-layout profile");

    const std::array<std::pair<std::uint32_t, const char*>, 3> expected{{
        {0x22u, "Model"}, {0x59u, "Layout1"}, {0x5Eu, "Layout2"}}};
    const std::array<std::pair<const char*, std::uint32_t>, 4>
        expectedEmptyRootDictionaries{{
            {"ACAD_GROUP", 0x0Du},
            {"ACAD_PLOTSETTINGS", 0x19u},
            {"ACAD_MATERIAL", 0x72u},
            {"ACAD_COLOR", 0x73u}}};
    const auto uniqueDictionary = [](const dx_data& data,
                                     std::uint32_t handle) {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_Dictionary*>(nullptr);
            result = &dictionary;
        }
        return result;
    };
    const auto uniqueDictionaryWithDefault = [](const dx_data& data,
                                                 std::uint32_t handle) {
        const DRW_DictionaryWithDefault* result = nullptr;
        for (const DRW_DictionaryWithDefault& dictionary :
             data.dictionaryWithDefaults) {
            if (dictionary.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_DictionaryWithDefault*>(nullptr);
            result = &dictionary;
        }
        return result;
    };
    const auto uniqueBlockRecord = [](const dx_data& data,
                                      std::uint32_t handle) {
        const DRW_Block_Record* result = nullptr;
        for (const DRW_Block_Record& record : data.blockRecords) {
            if (record.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_Block_Record*>(nullptr);
            result = &record;
        }
        return result;
    };
    const auto layoutDictionary = [&uniqueDictionary](const dx_data& data) {
        const auto root = std::find_if(
            data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYOUT";
            });
        if (!data.hasNamedObjectDictionary
            || root == data.namedObjectDictionary.m_entries.end()
            || std::count_if(data.namedObjectDictionary.m_entries.begin(),
                             data.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_LAYOUT";
                }) != 1u)
            return static_cast<const DRW_Dictionary*>(nullptr);
        return uniqueDictionary(data, root->m_handle);
    };

    const DRW_Dictionary* sourceLayoutDictionary = layoutDictionary(source);
    if (source.namedObjectDictionary.handle != 0x0Cu
        || sourceLayoutDictionary == nullptr
        || sourceLayoutDictionary->handle != 0x1Au
        || sourceLayoutDictionary->parentHandle
            != source.namedObjectDictionary.handle
        || sourceLayoutDictionary->hardOwner != 0
        || sourceLayoutDictionary->cloning != 1
        || sourceLayoutDictionary->countCap
        || !sourceLayoutDictionary->hasCompleteDwgEntries()
        || !sourceLayoutDictionary->appData.empty()
        || !sourceLayoutDictionary->extData.empty()
        || sourceLayoutDictionary->hasDataStorageBinaryData()
        || sourceLayoutDictionary->hasDwgCommonLinkTail()
        || sourceLayoutDictionary->reactorCount() != 1
        || sourceLayoutDictionary->reactorHandles
            != std::vector<std::uint32_t>{source.namedObjectDictionary.handle}
        || sourceLayoutDictionary->m_entries.size() != expected.size())
        return fail("physical AC1018 ACAD_LAYOUT root and three-entry dictionary are not closed");

    std::array<const DRW_Dictionary*, 4> sourceEmptyRootDictionaries{{
        nullptr, nullptr, nullptr, nullptr}};
    for (std::size_t index = 0u;
         index < expectedEmptyRootDictionaries.size(); ++index) {
        const auto& identity = expectedEmptyRootDictionaries[index];
        const auto rootEntry = std::find_if(
            source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [&identity](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == identity.first
                    && entry.m_handle == identity.second;
            });
        const DRW_Dictionary* dictionary = uniqueDictionary(
            source, identity.second);
        const DRW_UnsupportedObject* frame =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                source, source.importGeneration, identity.second);
        if (rootEntry == source.namedObjectDictionary.m_entries.end()
            || std::count_if(
                source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [&identity](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == identity.first;
                }) != 1) {
            return fail("physical AC1018 empty root dictionary NOD key is missing or ambiguous");
        }
        if (dictionary == nullptr
            || dictionary->parentHandle
                != source.namedObjectDictionary.handle
            || dictionary->hardOwner != 0 || dictionary->cloning != 1
            || dictionary->countCap
            || !dictionary->hasCompleteDwgEntries()
            || !dictionary->m_entries.empty()
            || !dictionary->appData.empty() || !dictionary->extData.empty()
            || dictionary->hasDataStorageBinaryData()
            || dictionary->hasDwgCommonLinkTail()
            || !dictionary->pendingAppIdResolutions.empty()
            || !dictionary->pendingLayerRefResolutions.empty()
            || dictionary->reactorHandles
                != std::vector<std::uint32_t>{
                    source.namedObjectDictionary.handle}) {
            std::cerr << "Empty root dictionary source detail: key="
                      << identity.first << " handle=" << identity.second
                      << " model=" << (dictionary != nullptr)
                      << " owner=" << (dictionary == nullptr ? 0u
                          : dictionary->parentHandle)
                      << " hard/cloning/capped="
                      << (dictionary == nullptr ? -1 : dictionary->hardOwner)
                      << '/'
                      << (dictionary == nullptr ? -1 : dictionary->cloning)
                      << '/'
                      << (dictionary != nullptr && dictionary->countCap.has_value())
                      << " entries/app/eed/reactors="
                      << (dictionary == nullptr ? 0u : dictionary->m_entries.size())
                      << '/'
                      << (dictionary == nullptr ? 0u : dictionary->appData.size())
                      << '/'
                      << (dictionary == nullptr ? 0u : dictionary->extData.size())
                      << '/'
                      << (dictionary == nullptr ? 0u : dictionary->reactorCount())
                      << " storage/tail/pending="
                      << (dictionary != nullptr && dictionary->hasDataStorageBinaryData())
                      << '/'
                      << (dictionary != nullptr && dictionary->hasDwgCommonLinkTail())
                      << '/'
                      << (dictionary == nullptr ? 0u
                          : dictionary->pendingAppIdResolutions.size())
                      << ':'
                      << (dictionary == nullptr ? 0u
                          : dictionary->pendingLayerRefResolutions.size())
                      << '\n';
            return fail("physical AC1018 empty root dictionary body is outside the bounded profile");
        }
        if (frame == nullptr || frame->m_objectType != 42
            || frame->m_handle != identity.second
            || frame->m_version != DRW::AC1018 || frame->m_isEntity
            || frame->m_hasDataStorage) {
            std::cerr << "Empty root dictionary frame detail: key="
                      << identity.first << " handle=" << identity.second
                      << " present=" << (frame != nullptr)
                      << " type=" << (frame == nullptr ? -1 : frame->m_objectType)
                      << " frame-handle=" << (frame == nullptr ? 0u : frame->m_handle)
                      << " version=" << (frame == nullptr ? -1 : frame->m_version)
                      << " entity=" << (frame != nullptr && frame->m_isEntity)
                      << " data-storage=" << (frame != nullptr && frame->m_hasDataStorage)
                      << '\n';
            return fail("physical AC1018 empty root dictionary callback frame changed");
        }
        sourceEmptyRootDictionaries[index] = dictionary;
    }

    std::uint32_t sourceLayerControl = 0u;
    std::uint32_t sourceLayerExtension = 0u;
    if (!source.getLayerTableControlExtensionDictionary(
            sourceLayerControl, sourceLayerExtension)
        || sourceLayerControl == 0u || sourceLayerExtension == 0u)
        return fail("physical AC1018 LAYER_CONTROL extension dictionary is missing");
    const DRW_Dictionary* sourceLayerStateExtension = uniqueDictionary(
        source, sourceLayerExtension);
    if (sourceLayerStateExtension == nullptr
        || sourceLayerStateExtension->parentHandle != sourceLayerControl
        || sourceLayerStateExtension->hardOwner != 1
        || sourceLayerStateExtension->cloning != 1
        || sourceLayerStateExtension->countCap
        || !sourceLayerStateExtension->hasCompleteDwgEntries()
        || sourceLayerStateExtension->m_entries.size() != 1u
        || !sourceLayerStateExtension->appData.empty()
        || !sourceLayerStateExtension->extData.empty()
        || !sourceLayerStateExtension->reactorHandles.empty()
        || sourceLayerStateExtension->xDictHandle != 0u
        || sourceLayerStateExtension->hasDataStorageBinaryData()
        || sourceLayerStateExtension->hasDwgCommonLinkTail())
        return fail("physical AC1018 LayerStates extension dictionary is outside its one-entry profile");
    const auto layerStatesRoot = std::find_if(
        sourceLayerStateExtension->m_entries.begin(),
        sourceLayerStateExtension->m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_LAYERSTATES";
        });
    if (layerStatesRoot == sourceLayerStateExtension->m_entries.end()
        || std::count_if(sourceLayerStateExtension->m_entries.begin(),
                         sourceLayerStateExtension->m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYERSTATES";
            }) != 1u)
        return fail("physical AC1018 ACAD_LAYERSTATES root key is missing or ambiguous");
    const DRW_Dictionary* sourceLayerStates = uniqueDictionary(
        source, layerStatesRoot->m_handle);
    if (sourceLayerStates == nullptr
        || sourceLayerStates->parentHandle
            != sourceLayerStateExtension->handle
        || sourceLayerStates->hardOwner != 0
        || sourceLayerStates->cloning != 1 || sourceLayerStates->countCap
        || !sourceLayerStates->hasCompleteDwgEntries()
        || !sourceLayerStates->m_entries.empty()
        || !sourceLayerStates->appData.empty()
        || !sourceLayerStates->extData.empty()
        || sourceLayerStates->xDictHandle != 0u
        || sourceLayerStates->hasDataStorageBinaryData()
        || sourceLayerStates->hasDwgCommonLinkTail()
        || sourceLayerStates->reactorHandles
            != std::vector<std::uint32_t>{sourceLayerStateExtension->handle})
        return fail("physical AC1018 ACAD_LAYERSTATES child is outside its empty dictionary profile");
    const auto* sourceLayerExtensionFrame =
        DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            source, source.importGeneration, sourceLayerStateExtension->handle);
    const auto* sourceLayerStatesFrame =
        DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            source, source.importGeneration, sourceLayerStates->handle);
    if (sourceLayerExtensionFrame == nullptr
        || sourceLayerStatesFrame == nullptr
        || sourceLayerExtensionFrame->m_objectType != 42
        || sourceLayerStatesFrame->m_objectType != 42
        || sourceLayerExtensionFrame->m_version != DRW::AC1018
        || sourceLayerStatesFrame->m_version != DRW::AC1018
        || sourceLayerExtensionFrame->m_isEntity
        || sourceLayerStatesFrame->m_isEntity
        || sourceLayerExtensionFrame->m_hasDataStorage
        || sourceLayerStatesFrame->m_hasDataStorage)
        return fail("physical AC1018 LayerStates callback identities are not source-bound DICTIONARY frames");

    std::array<const DRW_Layout*, 3> sourceLayouts{{nullptr, nullptr, nullptr}};
    for (std::size_t index = 0u; index < expected.size(); ++index) {
        const auto& identity = expected[index];
        const auto layout = std::find_if(
            source.layouts.begin(), source.layouts.end(),
            [&identity](const DRW_Layout& candidate) {
                return candidate.handle == identity.first
                    && candidate.name == identity.second;
            });
        if (layout == source.layouts.end())
            return fail("physical AC1018 LAYOUT identity differs from the source witness");
        sourceLayouts[index] = &*layout;
        const auto rootEntry = std::find_if(
            sourceLayoutDictionary->m_entries.begin(),
            sourceLayoutDictionary->m_entries.end(),
            [&identity](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == identity.second
                    && entry.m_handle == identity.first;
            });
        const DRW_Block_Record* block = uniqueBlockRecord(
            source, layout->paperSpaceBlockRecordHandle.ref);
        if (rootEntry == sourceLayoutDictionary->m_entries.end()
            || layout->parentHandle != sourceLayoutDictionary->handle
            || block == nullptr || block->layoutHandle != layout->handle
            || layout->xDictHandle != 0u
            || layout->plotViewHandle.ref != 0u
            || layout->shadePlotHandle.ref != 0u
            || layout->baseUcsHandle.ref != 0u
            || layout->namedUcsHandle.ref != 0u
            || layout->viewportCount != 0
            || !layout->viewportHandles.empty()
            || layout->lastActiveViewportHandle.ref != 0u
            || layout->hasDataStorageBinaryData()
            || layout->hasDwgCommonLinkTail()
            || !layout->appData.empty() || !layout->extData.empty()
            || layout->reactorCount() != 1
            || layout->reactorHandles
                != std::vector<std::uint32_t>{sourceLayoutDictionary->handle})
            return fail("physical AC1018 LAYOUT owner, common fields, references or reciprocal BLOCK_RECORD link changed");
    }
    if (std::any_of(sourceLayouts.begin(), sourceLayouts.end(),
            [](const DRW_Layout* layout) { return layout == nullptr; }))
        return fail("physical AC1018 source layout set is incomplete");

    auto invalidTextStyle = std::find_if(
        source.textStyles.begin(), source.textStyles.end(),
        [](const DRW_Textstyle& style) { return style.name.empty(); });
    if (invalidTextStyle == source.textStyles.end()
        || invalidTextStyle->handle != 0xDFu
        || invalidTextStyle->font != "ltypeshp.shx"
        || (invalidTextStyle->flags & 0x01) != 0)
        return fail("physical AC1018 layout witness STYLE isolation profile changed");
    // This is a bounded LAYOUT output test. The separately tested invalid
    // STYLE refusal is not relaxed or counted as an output qualification.
    invalidTextStyle->name = "ET_LAYOUT_PROFILE_ISOLATION";

    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-layout-ac1018-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel =
            "preserve physical AC1018 LAYOUT destination\n";
        {
            std::ofstream existing(outputPath, std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed physical AC1018 LAYOUT destination sentinel");
        }
        dx_iface writer;
        const auto exportPartial = [&]() {
            return writer.fileExport(
                outputPath.string(), DRW::AC1024, binary, &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        DRW_Layout* mutablePaperLayout = nullptr;
        for (DRW_Layout& layout : source.layouts)
            if (layout.handle == expected[1].first)
                mutablePaperLayout = &layout;
        if (mutablePaperLayout == nullptr)
            return fail("physical AC1018 Layout1 was not selected for rollback control");
        const dwgHandle originalBlockRecord =
            mutablePaperLayout->paperSpaceBlockRecordHandle;
        std::array<bool, 11> qualificationBeforeFailure{};
        for (std::size_t index = 0u; index < expected.size(); ++index)
            qualificationBeforeFailure[index] =
                DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, expected[index].first);
        qualificationBeforeFailure[3] =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceLayoutDictionary->handle);
        for (std::size_t index = 0u;
             index < sourceEmptyRootDictionaries.size(); ++index)
            qualificationBeforeFailure[index + 4u] =
                DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration,
                    sourceEmptyRootDictionaries[index]->handle);
        qualificationBeforeFailure[8] =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration,
                sourceLayerStateExtension->handle);
        qualificationBeforeFailure[9] =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceLayerStates->handle);
        qualificationBeforeFailure[10] =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration,
                source.namedObjectDictionary.handle);
        mutablePaperLayout->paperSpaceBlockRecordHandle.ref = DRW::NoHandle;
        const bool invalidOwnerRejected = !exportPartial();
        std::ifstream refusedOutput(outputPath, std::ios::binary);
        const std::string refusedContents{
            std::istreambuf_iterator<char>{refusedOutput}, {}};
        mutablePaperLayout->paperSpaceBlockRecordHandle = originalBlockRecord;
        bool qualificationsUnchanged = true;
        for (std::size_t index = 0u; index < expected.size(); ++index)
            qualificationsUnchanged = qualificationsUnchanged
                && DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, expected[index].first)
                    == qualificationBeforeFailure[index];
        qualificationsUnchanged = qualificationsUnchanged
            && DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceLayoutDictionary->handle)
                == qualificationBeforeFailure[3];
        for (std::size_t index = 0u;
             index < sourceEmptyRootDictionaries.size(); ++index)
            qualificationsUnchanged = qualificationsUnchanged
                && DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration,
                    sourceEmptyRootDictionaries[index]->handle)
                    == qualificationBeforeFailure[index + 4u];
        qualificationsUnchanged = qualificationsUnchanged
            && DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration,
                sourceLayerStateExtension->handle)
                == qualificationBeforeFailure[8]
            && DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceLayerStates->handle)
                == qualificationBeforeFailure[9]
            && DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration,
                source.namedObjectDictionary.handle)
                == qualificationBeforeFailure[10];
        if (!invalidOwnerRejected || refusedContents != sentinel
            || !qualificationsUnchanged)
            return fail("invalid physical AC1018 LAYOUT owner was not refused atomically");
        if (!exportPartial())
            return fail("corrected physical AC1018 LAYOUT could not retry on the same adapter: "
                + writer.extensionGraphFailureDetail());
        for (const auto& identity : expected)
            if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, identity.first))
                return fail("physical AC1018 LAYOUT callback was not qualified after staged output proof");
        if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceLayoutDictionary->handle))
            return fail("physical AC1018 ACAD_LAYOUT dictionary was not qualified after its exact output proof");
        for (const DRW_Dictionary* dictionary : sourceEmptyRootDictionaries)
            if (dictionary == nullptr
                || !DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, dictionary->handle))
                return fail("physical AC1018 empty NOD child DICTIONARY was not qualified after full output proof");
        if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration,
                sourceLayerStateExtension->handle)
            || !DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceLayerStates->handle))
            return fail("physical AC1018 LayerStates dictionary callbacks were not qualified after complete output proof");
        if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration,
                source.namedObjectDictionary.handle))
            return fail("physical AC1018 complete NOD callback was not qualified after full root graph proof");
        if (source.dwgReadOutcome.opaqueViewCallbacks != 23u
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source) != 21u)
            return fail("AC1018 LAYOUT output did not qualify the complete NOD, LayerStates, empty NOD child dictionaries, ACAD_LAYOUT dictionary and three layout identities in the 23-callback source census");

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1024
            || output.layouts.size() != expected.size())
            return fail("physical AC1018 LAYOUT output did not freshly reimport as three AC1024 records");
        const DRW_Dictionary* outputLayoutDictionary = layoutDictionary(output);
        if (outputLayoutDictionary == nullptr
            || outputLayoutDictionary->m_entries.size() != expected.size()
            || outputLayoutDictionary->parentHandle
                != output.namedObjectDictionary.handle)
            return fail("physical AC1018 ACAD_LAYOUT output dictionary was not freshly readable");
        if (source.namedObjectDictionary.m_entries.size() != 9u
            || output.namedObjectDictionary.m_entries.size()
                != source.namedObjectDictionary.m_entries.size()
            || output.namedObjectDictionary.hardOwner
                != source.namedObjectDictionary.hardOwner
            || output.namedObjectDictionary.cloning
                != source.namedObjectDictionary.cloning
            || output.namedObjectDictionary.parentHandle != 0u
            || output.namedObjectDictionary.flags
                != source.namedObjectDictionary.flags)
            return fail("physical AC1018 complete NOD fields or entry count changed on fresh readback");
        std::set<std::uint32_t> outputNodTargets;
        for (std::size_t index = 0u;
             index < source.namedObjectDictionary.m_entries.size(); ++index) {
            const DRW_Dictionary::Entry& sourceEntry =
                source.namedObjectDictionary.m_entries[index];
            const DRW_Dictionary::Entry& outputEntry =
                output.namedObjectDictionary.m_entries[index];
            const auto expectedRole =
                sourceEntry.m_dxfHandleCode
                    == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                ? (source.namedObjectDictionary.hardOwner == 1
                    ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                    : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)
                : sourceEntry.m_dxfHandleCode;
            if (outputEntry.m_name != sourceEntry.m_name
                || outputEntry.m_dxfHandleCode != expectedRole
                || !outputNodTargets.insert(outputEntry.m_handle).second
                || std::count_if(
                    output.namedObjectDictionary.m_entries.begin(),
                    output.namedObjectDictionary.m_entries.end(),
                    [&sourceEntry](const DRW_Dictionary::Entry& candidate) {
                        return candidate.m_name == sourceEntry.m_name;
                    }) != 1u)
                return fail("physical AC1018 complete NOD key order, uniqueness or reference role changed on fresh readback");
            const DRW_Dictionary* sourceDictionary =
                uniqueDictionary(source, sourceEntry.m_handle);
            const DRW_Dictionary* outputDictionary =
                uniqueDictionary(output, outputEntry.m_handle);
            const DRW_DictionaryWithDefault* sourceDictionaryWithDefault =
                uniqueDictionaryWithDefault(source, sourceEntry.m_handle);
            const DRW_DictionaryWithDefault* outputDictionaryWithDefault =
                uniqueDictionaryWithDefault(output, outputEntry.m_handle);
            if ((sourceDictionary != nullptr)
                != (outputDictionary != nullptr)
                || (sourceDictionaryWithDefault != nullptr)
                    != (outputDictionaryWithDefault != nullptr)
                || (sourceDictionary != nullptr
                    && (sourceDictionary->parentHandle
                            != source.namedObjectDictionary.handle
                        || outputDictionary == nullptr
                        || outputDictionary->parentHandle
                            != output.namedObjectDictionary.handle))
                || (sourceDictionaryWithDefault != nullptr
                    && (sourceDictionaryWithDefault->parentHandle
                            != source.namedObjectDictionary.handle
                        || outputDictionaryWithDefault == nullptr
                        || outputDictionaryWithDefault->parentHandle
                            != output.namedObjectDictionary.handle))
                || ((sourceDictionary == nullptr)
                    == (sourceDictionaryWithDefault == nullptr)))
                return fail("physical AC1018 complete NOD target type or owner changed on fresh readback");
        }
        for (const auto& identity : expectedEmptyRootDictionaries) {
            const auto rootEntry = std::find_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [&identity](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == identity.first;
                });
            const DRW_Dictionary* dictionary = uniqueDictionary(
                output, rootEntry == output.namedObjectDictionary.m_entries.end()
                    ? 0u : rootEntry->m_handle);
            if (rootEntry == output.namedObjectDictionary.m_entries.end()
                || std::count_if(
                    output.namedObjectDictionary.m_entries.begin(),
                    output.namedObjectDictionary.m_entries.end(),
                    [&identity](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == identity.first;
                    }) != 1
                || dictionary == nullptr
                || dictionary->parentHandle
                    != output.namedObjectDictionary.handle
                || dictionary->hardOwner != 0 || dictionary->cloning != 1
                || dictionary->countCap
                || !dictionary->hasCompleteDwgEntries()
                || !dictionary->m_entries.empty()
                || dictionary->reactorHandles
                    != std::vector<std::uint32_t>{
                        output.namedObjectDictionary.handle})
                return fail("physical AC1018 empty NOD child DICTIONARY edge/body changed on fresh readback");
        }
        std::uint32_t outputLayerControl = 0u;
        std::uint32_t outputLayerExtension = 0u;
        if (!output.getLayerTableControlExtensionDictionary(
                outputLayerControl, outputLayerExtension)
            || outputLayerControl == 0u || outputLayerExtension == 0u)
            return fail("physical AC1018 LayerStates LAYER_CONTROL edge was not readable after output");
        const DRW_Dictionary* outputLayerStateExtension = uniqueDictionary(
            output, outputLayerExtension);
        if (outputLayerStateExtension == nullptr
            || outputLayerStateExtension->parentHandle != outputLayerControl
            || outputLayerStateExtension->hardOwner
                != sourceLayerStateExtension->hardOwner
            || outputLayerStateExtension->cloning
                != sourceLayerStateExtension->cloning
            || outputLayerStateExtension->m_entries.size() != 1u)
            return fail("physical AC1018 LayerStates extension dictionary owner/body changed on fresh readback");
        const auto outputLayerStatesRoot = std::find_if(
            outputLayerStateExtension->m_entries.begin(),
            outputLayerStateExtension->m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYERSTATES";
            });
        if (outputLayerStatesRoot == outputLayerStateExtension->m_entries.end()
            || std::count_if(outputLayerStateExtension->m_entries.begin(),
                             outputLayerStateExtension->m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_LAYERSTATES";
                }) != 1u
            || outputLayerStatesRoot->m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::HardOwner)
            return fail("physical AC1018 ACAD_LAYERSTATES key or hard-owner role changed on fresh readback");
        const DRW_Dictionary* outputLayerStates = uniqueDictionary(
            output, outputLayerStatesRoot->m_handle);
        if (outputLayerStates == nullptr
            || outputLayerStates->parentHandle
                != outputLayerStateExtension->handle
            || outputLayerStates->hardOwner != sourceLayerStates->hardOwner
            || outputLayerStates->cloning
                != sourceLayerStates->cloning
            || outputLayerStates->xDictHandle != 0u
            || !outputLayerStates->m_entries.empty()
            || outputLayerStates->reactorHandles
                != std::vector<std::uint32_t>{
                    outputLayerStateExtension->handle})
            return fail("physical AC1018 ACAD_LAYERSTATES owner/empty-body/reactor changed on fresh readback");
        for (std::size_t index = 0u; index < expected.size(); ++index) {
            const DRW_Layout& original = *sourceLayouts[index];
            const auto outputMatch = std::find_if(
                output.layouts.begin(), output.layouts.end(),
                [&original](const DRW_Layout& candidate) {
                    return candidate.name == original.name;
                });
            if (outputMatch == output.layouts.end()
                || std::count_if(output.layouts.begin(), output.layouts.end(),
                    [&original](const DRW_Layout& candidate) {
                        return candidate.name == original.name;
                    }) != 1u)
                return fail("physical AC1018 LAYOUT name did not map uniquely on readback");
            const auto rootEntry = std::find_if(
                outputLayoutDictionary->m_entries.begin(),
                outputLayoutDictionary->m_entries.end(),
                [&original, &outputMatch](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == original.name
                        && entry.m_handle == outputMatch->handle;
                });
            const DRW_Block_Record* sourceBlock = uniqueBlockRecord(
                source, original.paperSpaceBlockRecordHandle.ref);
            const DRW_Block_Record* outputBlock = uniqueBlockRecord(
                output, outputMatch->paperSpaceBlockRecordHandle.ref);
            DRW_Layout normalized = original;
            normalized.handle = outputMatch->handle;
            normalized.parentHandle = outputMatch->parentHandle;
            normalized.xDictHandle = outputMatch->xDictHandle;
            normalized.reactorHandles = outputMatch->reactorHandles;
            normalized.plotViewHandle = outputMatch->plotViewHandle;
            normalized.shadePlotHandle = outputMatch->shadePlotHandle;
            normalized.paperSpaceBlockRecordHandle =
                outputMatch->paperSpaceBlockRecordHandle;
            normalized.lastActiveViewportHandle =
                outputMatch->lastActiveViewportHandle;
            normalized.baseUcsHandle = outputMatch->baseUcsHandle;
            normalized.namedUcsHandle = outputMatch->namedUcsHandle;
            const bool blockRolesMatch = sourceBlock != nullptr
                && outputBlock != nullptr
                && sourceBlock->name == outputBlock->name
                && sourceBlock->layoutHandle == original.handle
                && outputBlock->layoutHandle == outputMatch->handle;
            const bool layoutFieldsMatch = dxfLayout::Decoder::sameModel(
                normalized, *outputMatch,
                [](const DRW_TableEntry& expectedEntry,
                   const DRW_TableEntry& actualEntry) {
                    return expectedEntry.handle == actualEntry.handle
                        && expectedEntry.parentHandle
                            == actualEntry.parentHandle
                        && expectedEntry.name == actualEntry.name
                        && expectedEntry.flags == actualEntry.flags
                        && expectedEntry.reactorHandles
                            == actualEntry.reactorHandles;
                });
            if (rootEntry == outputLayoutDictionary->m_entries.end()
                || outputMatch->parentHandle != outputLayoutDictionary->handle
                || !blockRolesMatch
                || outputMatch->flags != original.flags
                || !layoutFieldsMatch)
                return fail("physical AC1018 LAYOUT fields, root membership or BLOCK_RECORD backlink changed on readback");
        }
        std::cerr << "Physical AC1018 LAYOUT "
                  << (binary ? "Binary" : "ASCII")
                  << " readback passed: three source identities, complete rooted "
                     "dictionary, full typed fields, reciprocal block links, "
                     "atomic refusal and corrected same-adapter retry.\n";
    }
    return true;
}
}
