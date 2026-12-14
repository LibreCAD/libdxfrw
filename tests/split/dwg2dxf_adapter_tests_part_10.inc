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
bool dynamicBlockVisibilityComposedGraphOutputProfile() {
    constexpr std::uint32_t blockHandle = 0x127u;
    constexpr std::uint32_t dictionaryHandle = 0x1116u;
    constexpr std::uint32_t graphHandle = 0x1117u;
    constexpr std::uint32_t purgeHandle = 0x1122u;
    constexpr std::uint32_t rootDictionaryHandle = 0x1200u;
    constexpr std::uint32_t rootNetworkHandle = 0x1201u;
    constexpr std::uint32_t nestedDictionaryHandle = 0x1202u;
    constexpr std::uint32_t nestedNetworkHandle = 0x1203u;
    constexpr std::array<std::uint32_t, 4> expressionHandles{{
        0x1118u, 0x1119u, 0x111Au, 0x111Bu}};
    constexpr std::array<std::string_view, 4> stateNames{{
        "ARCH D", "ARCH C", "ARCH B", "ARCH A"}};
    constexpr std::array<std::array<std::int32_t, 4>, 4> nodeData{{
        {{0, 0, 1, 2}}, {{-1, -1, 0, 0}},
        {{1, 1, -1, -1}}, {{2, 2, -1, -1}}}};
    constexpr std::array<std::array<std::int32_t, 10>, 3> edgeData{{
        {{0, 0, 1, 1, 0, -1, -1, -1, -1, -1}},
        {{1, 0, 1, 0, 2, -1, -1, -1, 2, -1}},
        {{2, 0, 1, 0, 3, -1, -1, 1, -1, -1}}}};
    const auto makeSourceStateHandles = [] {
        const auto appendRange = [](std::vector<std::uint32_t>& values,
                                    std::uint32_t first,
                                    std::uint32_t last) {
            for (std::uint32_t value = first; value <= last; ++value)
                values.push_back(value);
        };
        std::vector<std::vector<std::uint32_t>> states(4u);
        appendRange(states[0], 0x10A1u, 0x10BDu);
        states[1] = {0x10BEu, 0x10C1u};
        appendRange(states[1], 0x10C4u, 0x10DCu);
        states[1].insert(states[1].end(), {0x110Fu, 0x1110u});
        states[2] = {0x10BFu, 0x10C2u};
        appendRange(states[2], 0x10DDu, 0x10F5u);
        states[2].insert(states[2].end(), {0x1112u, 0x1115u});
        states[3] = {0x10C0u, 0x10C3u};
        appendRange(states[3], 0x10F6u, 0x110Eu);
        states[3].insert(states[3].end(), {0x1113u, 0x1114u});
        return states;
    };
    const auto sourceStateHandles = makeSourceStateHandles();
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();

    const auto populate = [=](dx_data& data, dx_iface& iface,
                             std::vector<std::uint32_t>& entityHandles) {
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        iface.cData = &data;

        data.hasNamedObjectDictionary = true;
        data.namedObjectDictionary.handle = DRW::DwgNamedObjectsDictionaryHandle;
        data.namedObjectDictionary.name = "NOD";
        data.namedObjectDictionary.m_entries = {
            {"ACAD_ASSOCNETWORK", rootDictionaryHandle}};

        DRW_Dictionary rootDictionary;
        rootDictionary.handle = rootDictionaryHandle;
        rootDictionary.parentHandle = data.namedObjectDictionary.handle;
        rootDictionary.reactorHandles = {data.namedObjectDictionary.handle};
        rootDictionary.m_entries = {
            {"ACAD_ASSOCNETWORK", rootNetworkHandle}};
        data.dictionaries.push_back(rootDictionary);

        DRW_Block_Record block;
        block.handle = blockHandle;
        block.name = "Title_Block-ARCH";
        block.xDictHandle = dictionaryHandle;
        data.blockRecords.push_back(block);

        auto* definition = new dx_ifaceBlock();
        definition->name = block.name;
        definition->parentHandle = block.handle;
        data.blocks.push_back(definition);
        entityHandles.reserve(117u);
        for (std::uint32_t index = 0u; index < 117u; ++index) {
            const std::uint32_t handle = 0x10A1u + index;
            auto* line = new DRW_Line();
            line->handle = handle;
            line->parentHandle = block.handle;
            line->layer = "0";
            line->basePoint = DRW_Coord(static_cast<double>(index), 0.0, 0.0);
            line->secPoint = DRW_Coord(static_cast<double>(index), 1.0, 0.0);
            definition->ent.push_back(line);
            entityHandles.push_back(handle);
        }

        DRW_Dictionary owner;
        owner.handle = dictionaryHandle;
        owner.parentHandle = block.handle;
        owner.hardOwner = 1;
        owner.cloning = 1;
        owner.m_entries = {
            {"ACAD_ENHANCEDBLOCK", graphHandle},
            {"AcDbDynamicBlockRoundTripPurgePreventer", purgeHandle},
            {"ACAD_ASSOCNETWORK", nestedDictionaryHandle}};
        data.dictionaries.push_back(owner);

        DRW_Dictionary nestedDictionary;
        nestedDictionary.handle = nestedDictionaryHandle;
        nestedDictionary.parentHandle = dictionaryHandle;
        nestedDictionary.reactorHandles = {dictionaryHandle};
        nestedDictionary.m_entries = {
            {"ACAD_ASSOCNETWORK", nestedNetworkHandle}};
        data.dictionaries.push_back(nestedDictionary);

        DRW_AssociativeObject rootNetwork("ACDBASSOCNETWORK");
        rootNetwork.handle = rootNetworkHandle;
        rootNetwork.parentHandle = rootDictionaryHandle;
        rootNetwork.reactorHandles = {rootDictionaryHandle};
        rootNetwork.m_classVersion = 1u;
        rootNetwork.m_networkFieldsParsed = true;
        rootNetwork.m_actions = {{false, nestedNetworkHandle}};
        rootNetwork.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            2u, 0u, 0, "generated dynamic-block root action"});
        rootNetwork.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            1u, 0u, 1, "generated one-branch root network"});
        DRW_AssociativeObject nestedNetwork("ACDBASSOCNETWORK");
        nestedNetwork.handle = nestedNetworkHandle;
        nestedNetwork.parentHandle = nestedDictionaryHandle;
        nestedNetwork.reactorHandles = {nestedDictionaryHandle};
        nestedNetwork.m_classVersion = 1u;
        nestedNetwork.m_owningNetworkHandle = rootNetworkHandle;
        nestedNetwork.m_networkFieldsParsed = true;
        nestedNetwork.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            2u, 0u, 0, "generated dynamic-block nested action"});
        nestedNetwork.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            0u, 0u, 0, "generated empty nested network"});
        data.dwgAssociativeObjects = {rootNetwork, nestedNetwork};
        data.associativeDwgImport.generation = data.importGeneration;
        data.associativeDwgImport.sourceVersion = data.sourceVersion;
        data.associativeDwgImport.typedRange = {0u,
            data.dwgAssociativeObjects.size()};
        data.associativeDwgImport.typedCallbacks =
            data.dwgAssociativeObjects.size();
        data.associativeDwgImport.successful = true;
        data.associativeDwgImport.captureComplete = true;

        DRW_EvaluationGraph graph;
        graph.handle = graphHandle;
        graph.parentHandle = dictionaryHandle;
        graph.reactorHandles = {dictionaryHandle};
        graph.m_value96 = 19;
        graph.m_value97 = 19;
        for (std::size_t index = 0u; index < expressionHandles.size();
             ++index) {
            DRW_EvaluationGraphNode node;
            node.m_index = static_cast<std::int32_t>(index);
            node.m_flags = 32;
            node.m_nextNodeIndex = 16 + static_cast<std::int32_t>(index);
            node.m_expressionHandle = expressionHandles[index];
            node.m_data1 = nodeData[index][0];
            node.m_data2 = nodeData[index][1];
            node.m_data3 = nodeData[index][2];
            node.m_data4 = nodeData[index][3];
            graph.m_nodes.push_back(node);
        }
        for (const auto& values : edgeData) {
            DRW_EvaluationGraphEdge edge;
            edge.m_value92 = values[0];
            edge.m_value93 = values[1];
            edge.m_value94 = values[2];
            edge.m_value91a = values[3];
            edge.m_value91b = values[4];
            edge.m_value92a = values[5];
            edge.m_value92b = values[6];
            edge.m_value92c = values[7];
            edge.m_value92d = values[8];
            edge.m_value92e = values[9];
            graph.m_edges.push_back(edge);
        }
        iface.addEvaluationGraph(graph);

        DRW_DynamicBlockObject visibility("BLOCKVISIBILITYPARAMETER");
        visibility.handle = expressionHandles[0];
        visibility.parentHandle = graphHandle;
        visibility.m_evalExprParsed = true;
        visibility.m_parentId = std::numeric_limits<std::uint32_t>::max();
        visibility.m_major = 29u;
        visibility.m_minor = 2u;
        visibility.m_nodeId = 16u;
        visibility.m_valueCode = -9999;
        visibility.m_elementParsed = true;
        visibility.m_elementName = "Visibility State";
        visibility.m_elementMajor = 29u;
        visibility.m_elementMinor = 2u;
        visibility.m_eed1071 = 0;
        visibility.m_showProperties = true;
        visibility.m_propertyInfoCount = 17;
        visibility.m_isInitialized = true;
        visibility.m_visibilityName = "ARCH Title Block";
        visibility.m_blockCount = 117;
        visibility.m_stateCount = 4;
        visibility.m_blockHandles = entityHandles;
        for (std::size_t state = 0u; state < stateNames.size(); ++state) {
            visibility.m_stateNames.emplace_back(stateNames[state]);
            visibility.m_stateBlockHandles.push_back(
                sourceStateHandles[state]);
            visibility.m_stateParameterHandles.emplace_back();
        }
        visibility.m_bodyFullyDecoded = true;
        iface.addDynamicBlockObject(visibility);

        DRW_DynamicBlockObject grip("BLOCKVISIBILITYGRIP");
        grip.handle = expressionHandles[1];
        grip.parentHandle = graphHandle;
        grip.m_evalExprParsed = true;
        grip.m_parentId = std::numeric_limits<std::uint32_t>::max();
        grip.m_major = 29u;
        grip.m_minor = 2u;
        grip.m_nodeId = 17u;
        grip.m_valueCode = -9999;
        grip.m_elementParsed = true;
        grip.m_elementName = "Grip";
        grip.m_elementMajor = 29u;
        grip.m_elementMinor = 2u;
        grip.m_gripValue91 = 18;
        grip.m_gripValue92 = 19;
        grip.m_gripValue93 = -1;
        grip.m_bodyFullyDecoded = true;
        iface.addDynamicBlockObject(grip);

        for (std::size_t index = 2u; index < expressionHandles.size();
             ++index) {
            DRW_DynamicBlockObject location(
                "BLOCKGRIPLOCATIONCOMPONENT");
            location.handle = expressionHandles[index];
            location.parentHandle = graphHandle;
            location.m_evalExprParsed = true;
            location.m_parentId = std::numeric_limits<std::uint32_t>::max();
            location.m_major = 29u;
            location.m_minor = 2u;
            location.m_nodeId = 16u + static_cast<std::uint32_t>(index);
            location.m_valueCode = 40;
            location.m_hasValueDouble = true;
            location.m_valueDouble = 0.0;
            location.m_gripType = 16;
            location.m_gripExpr = index == 2u ? "UpdatedX" : "UpdatedY";
            location.m_bodyFullyDecoded = true;
            iface.addDynamicBlockObject(location);
        }

        DRW_DynamicBlockObject purge(
            "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION");
        purge.handle = purgeHandle;
        purge.parentHandle = dictionaryHandle;
        purge.reactorHandles = {dictionaryHandle};
        purge.m_purgeFlag = 1u;
        purge.m_purgeBlockHandle = block.handle;
        purge.m_bodyFullyDecoded = true;
        iface.addDynamicBlockObject(purge);

        return !data.evaluationGraphCaptureFailed
            && !data.dynamicBlockCaptureFailed
            && data.evaluationGraphs.size() == 1u
            && data.dynamicBlockObjects.size() == 5u
            && data.sortEntsTables.empty()
            && data.dwgSortEntsMemberships.empty();
    };

    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-visibility-composed-" + encoding + "-"
               + std::to_string(nonce) + ".dxf");
        const std::string sentinel =
            "incomplete composed dynamic-block graph must preserve this\n";
        dx_data data;
        dx_iface iface;
        std::vector<std::uint32_t> sourceEntityHandles;
        if (!populate(data, iface, sourceEntityHandles))
            return fail("could not build the composed visibility graph model");
        const std::vector<DRW_DynamicBlockObject> completeObjects =
            data.dynamicBlockObjects;
        data.dynamicBlockObjects.pop_back();
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create composed graph sentinel");
        }
        if (iface.fileExport(output.string(), DRW::AC1024, binary,
                             &data, false))
            return fail("incomplete composed dynamic-block graph was emitted");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel)
                return fail("incomplete graph replaced the destination");
        }

        data.dynamicBlockObjects = completeObjects;
        std::ostringstream retryDiagnostics;
        std::streambuf* previousError =
            std::cerr.rdbuf(retryDiagnostics.rdbuf());
        const bool retried = iface.fileExport(
            output.string(), DRW::AC1024, binary, &data, false);
        std::cerr.rdbuf(previousError);
        if (!retried) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("complete composed dynamic-block graph did not retry: "
                        + iface.extensionGraphFailureDetail() + " "
                        + retryDiagnostics.str());
        }

        dx_data readback;
        dx_iface rereader;
        if (!rereader.fileImport(output.string(), &readback, false)) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("composed dynamic-block output failed fresh readback: "
                        + encoding);
        }
        const auto block = std::find_if(
            readback.blockRecords.begin(), readback.blockRecords.end(),
            [](const DRW_Block_Record& record) {
                return record.name == "Title_Block-ARCH";
            });
        const auto owner = block == readback.blockRecords.end()
            ? readback.dictionaries.end()
            : std::find_if(readback.dictionaries.begin(),
                readback.dictionaries.end(), [&block](
                    const DRW_Dictionary& candidate) {
                    return candidate.handle == block->xDictHandle;
                });
        const auto definition = std::find_if(
            readback.blocks.begin(), readback.blocks.end(),
            [](const dx_ifaceBlock* candidate) {
                return candidate != nullptr
                    && candidate->name == "Title_Block-ARCH";
            });
        const auto findEntry = [](const DRW_Dictionary& dictionary,
                                  const char* key)
                -> const DRW_Dictionary::Entry* {
            const auto entry = std::find_if(dictionary.m_entries.begin(),
                dictionary.m_entries.end(), [key](
                    const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == key;
                });
            return entry == dictionary.m_entries.end() ? nullptr : &*entry;
        };
        const DRW_Dictionary::Entry* graphEntry = nullptr;
        const DRW_Dictionary::Entry* purgeEntry = nullptr;
        const DRW_Dictionary::Entry* nestedEntry = nullptr;
        if (owner != readback.dictionaries.end()) {
            graphEntry = findEntry(*owner, "ACAD_ENHANCEDBLOCK");
            purgeEntry = findEntry(*owner,
                "AcDbDynamicBlockRoundTripPurgePreventer");
            nestedEntry = findEntry(*owner, "ACAD_ASSOCNETWORK");
        }
        auto graph = readback.evaluationGraphs.end();
        if (graphEntry != nullptr)
            graph = std::find_if(
                readback.evaluationGraphs.begin(),
                readback.evaluationGraphs.end(), [graphEntry](
                    const DRW_EvaluationGraph& candidate) {
                    return candidate.handle == graphEntry->m_handle;
                });
        const auto nestedDictionary = nestedEntry == nullptr
            ? readback.dictionaries.end()
            : std::find_if(readback.dictionaries.begin(),
                readback.dictionaries.end(), [nestedEntry](
                    const DRW_Dictionary& candidate) {
                    return candidate.handle == nestedEntry->m_handle;
                });
        const auto rootDictionary = std::find_if(
            readback.dictionaries.begin(), readback.dictionaries.end(), [](
                const DRW_Dictionary& candidate) {
                    return candidate.handle == rootDictionaryHandle;
                });
        const auto rootEntry = std::find_if(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(), [](
                const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_ASSOCNETWORK"
                        && entry.m_handle == rootDictionaryHandle;
                });
        const auto rootNetwork = std::find_if(
            readback.associativeObjects.begin(),
            readback.associativeObjects.end(), [](
                const DRW_AssociativeObject& candidate) {
                    return candidate.m_recordName == "ACDBASSOCNETWORK"
                        && candidate.parentHandle == rootDictionaryHandle;
                });
        const auto nestedNetwork = nestedDictionary
                == readback.dictionaries.end()
            ? readback.associativeObjects.end()
            : std::find_if(readback.associativeObjects.begin(),
                readback.associativeObjects.end(), [&nestedDictionary](
                    const DRW_AssociativeObject& candidate) {
                    return candidate.m_recordName == "ACDBASSOCNETWORK"
                        && candidate.parentHandle == nestedDictionary->handle;
                });
        bool completeReadback = block != readback.blockRecords.end()
            && owner != readback.dictionaries.end()
            && owner->m_entries.size() == 3u
            && owner->parentHandle == block->handle
            && graphEntry != nullptr
            && purgeEntry != nullptr
            && nestedEntry != nullptr
            && purgeEntry->m_handle != nestedEntry->m_handle
            && graph != readback.evaluationGraphs.end()
            && graphEntry->m_handle == graph->handle
            && definition != readback.blocks.end()
            && (*definition)->parentHandle == block->handle
            && graph->parentHandle == owner->handle
            && graph->reactorHandles
                == std::vector<std::uint32_t>{owner->handle}
            && graph->m_value96 == 19 && graph->m_value97 == 19
            && graph->m_nodes.size() == 4u && graph->m_edges.size() == 3u
            && readback.dynamicBlockObjects.size() == 5u
            && readback.hasNamedObjectDictionary
            && rootEntry != readback.namedObjectDictionary.m_entries.end()
            && rootDictionary != readback.dictionaries.end()
            && rootDictionary->parentHandle
                == readback.namedObjectDictionary.handle
            && rootDictionary->reactorHandles
                == std::vector<std::uint32_t>{
                    readback.namedObjectDictionary.handle}
            && nestedDictionary != readback.dictionaries.end()
            && nestedDictionary->parentHandle == owner->handle
            && nestedDictionary->reactorHandles
                == std::vector<std::uint32_t>{owner->handle}
            && nestedDictionary->m_entries.size() == 1u
            && nestedDictionary->m_entries.front().m_name
                == "ACAD_ASSOCNETWORK"
            && rootNetwork != readback.associativeObjects.end()
            && nestedNetwork != readback.associativeObjects.end()
            && rootNetwork->handle == rootNetworkHandle
            && rootNetwork->parentHandle == rootDictionary->handle
            && rootNetwork->reactorHandles
                == std::vector<std::uint32_t>{rootDictionary->handle}
            && rootNetwork->m_actions.size() == 1u
            && !rootNetwork->m_actions.front().m_isOwned
            && rootNetwork->m_actions.front().m_handle
                == nestedNetwork->handle
            && nestedNetwork->handle == nestedNetworkHandle
            && nestedNetwork->parentHandle == nestedDictionary->handle
            && nestedNetwork->reactorHandles
                == std::vector<std::uint32_t>{nestedDictionary->handle}
            && nestedNetwork->m_owningNetworkHandle == rootNetwork->handle
            && readback.sortEntsTables.empty()
            && (*definition)->ent.size() == 117u;
        std::string failedAt = "root owners and dynamic graph cardinalities";
        if (completeReadback) {
            std::unordered_map<std::uint32_t,
                const DRW_DynamicBlockObject*> objects;
            for (const DRW_DynamicBlockObject& object :
                 readback.dynamicBlockObjects)
                completeReadback = completeReadback
                    && objects.emplace(object.handle, &object).second;
            failedAt = "unique object identities and EvaluationGraph nodes";
            for (std::size_t index = 0u; index < graph->m_nodes.size();
                 ++index) {
                const DRW_EvaluationGraphNode& node = graph->m_nodes[index];
                const auto object = objects.find(node.m_expressionHandle);
                completeReadback = completeReadback
                    && node.m_index == static_cast<std::int32_t>(index)
                    && node.m_flags == 32
                    && node.m_nextNodeIndex
                        == 16 + static_cast<std::int32_t>(index)
                    && node.m_data1 == nodeData[index][0]
                    && node.m_data2 == nodeData[index][1]
                    && node.m_data3 == nodeData[index][2]
                    && node.m_data4 == nodeData[index][3]
                    && object != objects.end()
                    && object->second->parentHandle == graph->handle
                    && object->second->m_nodeId
                        == static_cast<std::uint32_t>(node.m_nextNodeIndex)
                    && object->second->m_bodyFullyDecoded
                    && object->second->m_evalExprParsed;
            }
            if (completeReadback)
                failedAt = "EvaluationGraph edge field sequence";
            for (std::size_t index = 0u; index < graph->m_edges.size();
                 ++index) {
                const DRW_EvaluationGraphEdge& edge = graph->m_edges[index];
                const auto& expected = edgeData[index];
                completeReadback = completeReadback
                    && edge.m_value92 == expected[0]
                    && edge.m_value93 == expected[1]
                    && edge.m_value94 == expected[2]
                    && edge.m_value91a == expected[3]
                    && edge.m_value91b == expected[4]
                    && edge.m_value92a == expected[5]
                    && edge.m_value92b == expected[6]
                    && edge.m_value92c == expected[7]
                    && edge.m_value92d == expected[8]
                    && edge.m_value92e == expected[9];
            }
            std::vector<std::pair<int, std::string>> expectedGraphWire{
                {96, std::to_string(graph->m_value96)},
                {97, std::to_string(graph->m_value97)}};
            for (const DRW_EvaluationGraphNode& node : graph->m_nodes) {
                expectedGraphWire.emplace_back(
                    91, std::to_string(node.m_index));
                expectedGraphWire.emplace_back(
                    93, std::to_string(node.m_flags));
                expectedGraphWire.emplace_back(
                    95, std::to_string(node.m_nextNodeIndex));
                expectedGraphWire.emplace_back(
                    360, std::to_string(node.m_expressionHandle));
                expectedGraphWire.emplace_back(
                    92, std::to_string(node.m_data1));
                expectedGraphWire.emplace_back(
                    92, std::to_string(node.m_data2));
                expectedGraphWire.emplace_back(
                    92, std::to_string(node.m_data3));
                expectedGraphWire.emplace_back(
                    92, std::to_string(node.m_data4));
            }
            for (const DRW_EvaluationGraphEdge& edge : graph->m_edges) {
                expectedGraphWire.emplace_back(
                    92, std::to_string(edge.m_value92));
                expectedGraphWire.emplace_back(
                    93, std::to_string(edge.m_value93));
                expectedGraphWire.emplace_back(
                    94, std::to_string(edge.m_value94));
                expectedGraphWire.emplace_back(
                    91, std::to_string(edge.m_value91a));
                expectedGraphWire.emplace_back(
                    91, std::to_string(edge.m_value91b));
                expectedGraphWire.emplace_back(
                    92, std::to_string(edge.m_value92a));
                expectedGraphWire.emplace_back(
                    92, std::to_string(edge.m_value92b));
                expectedGraphWire.emplace_back(
                    92, std::to_string(edge.m_value92c));
                expectedGraphWire.emplace_back(
                    92, std::to_string(edge.m_value92d));
                expectedGraphWire.emplace_back(
                    92, std::to_string(edge.m_value92e));
            }
            std::vector<std::pair<int, std::string>> graphWire;
            if (!readDxfEvaluationGraphWireGroups(
                    output, binary, graphWire)
                || graphWire != expectedGraphWire) {
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
                return fail("composed EvaluationGraph wire groups differ from "
                            "the exact staged graph: " + encoding);
            }
            if (completeReadback)
                failedAt = "visibility parameter cardinalities and state order";
            std::unordered_map<std::uint32_t, std::uint32_t>
                emittedEntityBySourceHandle;
            std::array<std::uint32_t, 117> emittedEntityByGeometryIndex{};
            std::array<bool, 117> geometryIndexSeen{};
            for (const DRW_Entity* entity : (*definition)->ent) {
                const auto* line = dynamic_cast<const DRW_Line*>(entity);
                if (line == nullptr || !std::isfinite(line->basePoint.x)
                    || line->basePoint.x < 0.0
                    || line->basePoint.x >= 117.0
                    || std::floor(line->basePoint.x) != line->basePoint.x) {
                    completeReadback = false;
                    continue;
                }
                const auto index = static_cast<std::size_t>(line->basePoint.x);
                if (geometryIndexSeen[index]) {
                    completeReadback = false;
                    continue;
                }
                geometryIndexSeen[index] = true;
                emittedEntityByGeometryIndex[index] = entity->handle;
            }
            std::vector<std::uint32_t> expectedFlatHandles;
            expectedFlatHandles.reserve(sourceEntityHandles.size());
            for (std::size_t index = 0u;
                 index < sourceEntityHandles.size(); ++index) {
                completeReadback = completeReadback && geometryIndexSeen[index]
                    && emittedEntityBySourceHandle.emplace(
                        sourceEntityHandles[index],
                        emittedEntityByGeometryIndex[index]).second;
                expectedFlatHandles.push_back(
                    emittedEntityByGeometryIndex[index]);
            }
            const auto visibility = std::find_if(
                readback.dynamicBlockObjects.begin(),
                readback.dynamicBlockObjects.end(),
                [](const DRW_DynamicBlockObject& object) {
                    return object.m_kind
                        == DRW_DynamicBlockObject::Kind::VisibilityParameter;
                });
            std::unordered_set<std::uint32_t> flatHandles;
            if (visibility == readback.dynamicBlockObjects.end()) {
                completeReadback = false;
            } else if (visibility->m_blockHandles.size() != 117u
                       || visibility->m_stateNames.size() != 4u
                       || visibility->m_stateBlockHandles.size() != 4u) {
                completeReadback = false;
            } else {
                for (std::uint32_t handle : visibility->m_blockHandles)
                    completeReadback = completeReadback
                        && flatHandles.insert(handle).second;
                std::size_t stateReferences = 0u;
                for (const auto& state : visibility->m_stateBlockHandles) {
                    stateReferences += state.size();
                    for (const std::uint32_t handle : state)
                        completeReadback = completeReadback
                            && flatHandles.count(handle) == 1u;
                }
                for (std::size_t state = 0u;
                     state < visibility->m_stateBlockHandles.size(); ++state) {
                    std::vector<std::uint32_t> expected;
                    expected.reserve(sourceStateHandles[state].size());
                    for (const std::uint32_t sourceHandle :
                         sourceStateHandles[state]) {
                        const auto emitted = emittedEntityBySourceHandle.find(
                            sourceHandle);
                        if (emitted == emittedEntityBySourceHandle.end()) {
                            completeReadback = false;
                            break;
                        }
                        expected.push_back(emitted->second);
                    }
                    completeReadback = completeReadback
                        && visibility->m_stateBlockHandles[state].size() == 29u
                        && visibility->m_stateBlockHandles[state] == expected;
                }
                completeReadback = completeReadback
                    && visibility->m_blockCount == 117
                    && visibility->m_blockHandles.size() == 117u
                    && visibility->m_stateNames.size() == 4u
                    && visibility->m_stateBlockHandles.size() == 4u
                    && stateReferences == 116u
                    && visibility->m_stateNames[0] == stateNames[0]
                    && visibility->m_stateNames[1] == stateNames[1]
                    && visibility->m_stateNames[2] == stateNames[2]
                    && visibility->m_stateNames[3] == stateNames[3]
                    && visibility->m_stateParameterHandles.size() == 4u
                    && std::all_of(
                        visibility->m_stateParameterHandles.begin(),
                        visibility->m_stateParameterHandles.end(),
                        [](const std::vector<std::uint32_t>& refs) {
                            return refs.empty();
                        });
            }
            if (completeReadback)
                failedAt = "visibility handle membership and geometry mapping";
            std::unordered_set<std::uint32_t> blockHandles;
            for (const DRW_Entity* entity : (*definition)->ent)
                completeReadback = completeReadback && entity != nullptr
                    && blockHandles.insert(entity->handle).second;
            if (visibility != readback.dynamicBlockObjects.end()) {
                completeReadback = completeReadback
                    && blockHandles.size() == 117u
                    && flatHandles == blockHandles
                    && visibility->m_blockHandles == expectedFlatHandles;
            }
            if (completeReadback)
                failedAt = "purge preventer owner/wire closure";
            const auto purge = std::find_if(
                readback.dynamicBlockObjects.begin(),
                readback.dynamicBlockObjects.end(),
                [](const DRW_DynamicBlockObject& object) {
                    return object.m_kind
                        == DRW_DynamicBlockObject::Kind::PurgePreventer;
                });
            std::vector<std::pair<int, std::string>> purgeWire;
            const std::vector<std::pair<int, std::string>> expectedPurgeWire{
                {5, std::to_string(purge == readback.dynamicBlockObjects.end()
                    ? 0u : purge->handle)},
                {102, "{ACAD_REACTORS"},
                {330, std::to_string(owner->handle)},
                {102, "}"},
                {330, std::to_string(owner->handle)},
                {100, "AcDbDynamicBlockPurgePreventer"},
                {70, "1"}};
            const bool purgeWireComplete =
                readDxfDynamicBlockPurgeWireGroups(output, binary, purgeWire)
                && purgeWire == expectedPurgeWire;
            completeReadback = completeReadback
                && purge != readback.dynamicBlockObjects.end()
                && purgeEntry != nullptr
                && purgeEntry->m_handle == purge->handle
                && purge->parentHandle == owner->handle
                && purge->m_purgeFlag == 1u
                && purgeWireComplete;
        }
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        if (!completeReadback) {
            std::ostringstream observed;
            observed << " block="
                << (block == readback.blockRecords.end()
                    ? 0u : block->handle)
                << " owner="
                << (owner == readback.dictionaries.end()
                    ? 0u : owner->handle)
                << " ownerEntries="
                << (owner == readback.dictionaries.end()
                    ? 0u : owner->m_entries.size())
                << " graphCount=" << readback.evaluationGraphs.size()
                << " graph="
                << (graph == readback.evaluationGraphs.end()
                    ? 0u : graph->handle)
                << " nodes="
                << (graph == readback.evaluationGraphs.end()
                    ? 0u : graph->m_nodes.size())
                << " edges="
                << (graph == readback.evaluationGraphs.end()
                    ? 0u : graph->m_edges.size())
                << " dynamic=" << readback.dynamicBlockObjects.size()
                << " blockDefinition="
                << (definition == readback.blocks.end()
                    ? 0u : (*definition)->ent.size());
            if (graph != readback.evaluationGraphs.end())
                observed << " graph96=" << graph->m_value96
                    << " graph97=" << graph->m_value97
                    << " graphParent=" << graph->parentHandle
                    << " graphReactors=" << graph->reactorHandles.size();
            for (const DRW_DynamicBlockObject& object :
                 readback.dynamicBlockObjects) {
                observed << " [" << object.m_recordName << ':' << object.handle
                    << ",parent=" << object.parentHandle
                    << ",reactors=" << object.reactorHandles.size()
                    << ",decoded=" << object.m_bodyFullyDecoded
                    << ",node=" << object.m_nodeId << ']';
            }
            const auto visibility = std::find_if(
                readback.dynamicBlockObjects.begin(),
                readback.dynamicBlockObjects.end(),
                [](const DRW_DynamicBlockObject& object) {
                    return object.m_kind
                        == DRW_DynamicBlockObject::Kind::VisibilityParameter;
                });
            if (visibility != readback.dynamicBlockObjects.end()) {
                std::size_t stateReferences = 0u;
                for (const auto& state : visibility->m_stateBlockHandles)
                    stateReferences += state.size();
                bool orderedStates =
                    visibility->m_stateBlockHandles.size() == 4u
                    && visibility->m_blockHandles.size() == 117u;
                if (orderedStates) {
                    for (std::size_t state = 0u; state < 4u; ++state) {
                        const auto first = visibility->m_blockHandles.begin()
                            + static_cast<std::ptrdiff_t>(state * 29u);
                        orderedStates = orderedStates
                            && visibility->m_stateBlockHandles[state]
                                == std::vector<std::uint32_t>(first, first + 29);
                    }
                }
                observed << " visibilityHandles="
                    << visibility->m_blockHandles.size()
                    << " blockCount=" << visibility->m_blockCount
                    << " stateCount=" << visibility->m_stateCount
                    << " stateNames=" << visibility->m_stateNames.size()
                    << " stateLists=" << visibility->m_stateBlockHandles.size()
                    << " stateRefs=" << stateReferences
                    << " orderedStates=" << orderedStates
                    << " show=" << visibility->m_showProperties
                    << " chain=" << visibility->m_chainActions
                    << " propCount=" << visibility->m_propertyInfoCount
                    << " initialized=" << visibility->m_isInitialized
                    << " name=" << visibility->m_visibilityName
                    << " eval=" << visibility->m_evalExprParsed
                    << " evalParent=" << visibility->m_parentId
                    << " evalVersion=" << visibility->m_major << '/'
                        << visibility->m_minor
                    << " valueCode=" << visibility->m_valueCode
                    << " flatBlockMatch="
                    << (definition != readback.blocks.end()
                        && std::all_of((*definition)->ent.begin(),
                            (*definition)->ent.end(),
                            [&visibility](const DRW_Entity* entity) {
                                return entity != nullptr
                                    && std::find(
                                        visibility->m_blockHandles.begin(),
                                        visibility->m_blockHandles.end(),
                                        entity->handle)
                                        != visibility->m_blockHandles.end();
                            }));
                for (const auto& name : visibility->m_stateNames)
                    observed << " stateName=" << name;
                for (const auto& state : visibility->m_stateBlockHandles)
                    observed << " stateSize=" << state.size();
            }
            if (graph != readback.evaluationGraphs.end()) {
                for (const auto& edge : graph->m_edges)
                    observed << " edge=" << edge.m_value92 << ','
                        << edge.m_value93 << ',' << edge.m_value94 << ','
                        << edge.m_value91a << ',' << edge.m_value91b << ','
                        << edge.m_value92a << ',' << edge.m_value92b << ','
                        << edge.m_value92c << ',' << edge.m_value92d << ','
                        << edge.m_value92e;
            }
            observed << " failedAt=" << failedAt;
            return fail("composed graph readback lost a node, owner, edge, "
                        "state reference, geometry member or remapped role at "
                        + failedAt + ": " + encoding + observed.str());
        }
    }

    return true;
}

bool dynamicBlockOwnerDictionaryOptionalSortEntsProfiles() {
    const auto makeSource = [](bool includeSortEnts, bool includeNetwork,
                               dx_data& data, dx_iface& iface) {
        constexpr std::uint32_t blockHandle = 0x200u;
        constexpr std::uint32_t ownerHandle = 0x201u;
        constexpr std::uint32_t graphHandle = 0x202u;
        constexpr std::uint32_t sortHandle = 0x203u;
        constexpr std::uint32_t purgeHandle = 0x204u;
        constexpr std::uint32_t nestedHandle = 0x205u;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        iface.cData = &data;

        DRW_Block_Record block;
        block.handle = blockHandle;
        block.name = "*U900";
        block.xDictHandle = ownerHandle;
        data.blockRecords.push_back(block);

        DRW_Dictionary owner;
        owner.handle = ownerHandle;
        owner.parentHandle = blockHandle;
        owner.hardOwner = 1;
        owner.cloning = 1;
        owner.m_entries.push_back({"ACAD_ENHANCEDBLOCK", graphHandle});
        if (includeSortEnts)
            owner.m_entries.push_back({"ACAD_SORTENTS", sortHandle});
        owner.m_entries.push_back({
            "AcDbDynamicBlockRoundTripPurgePreventer", purgeHandle});
        if (includeNetwork)
            owner.m_entries.push_back({"ACAD_ASSOCNETWORK", nestedHandle});
        iface.addDictionary(owner);

        DRW_EvaluationGraph graph;
        graph.handle = graphHandle;
        graph.parentHandle = ownerHandle;
        graph.reactorHandles = {ownerHandle};
        iface.addEvaluationGraph(graph);

        DRW_DynamicBlockObject purge(
            "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION");
        purge.handle = purgeHandle;
        purge.parentHandle = ownerHandle;
        purge.reactorHandles = {ownerHandle};
        purge.m_purgeBlockHandle = blockHandle;
        purge.m_bodyFullyDecoded = true;
        iface.addDynamicBlockObject(purge);

        if (includeSortEnts) {
            DRW_SortEntsTable sort;
            sort.handle = sortHandle;
            sort.parentHandle = ownerHandle;
            sort.m_blockOwnerHandle = blockHandle;
            sort.reactorHandles = {ownerHandle};
            iface.addSortEntsTable(sort);
        }
        if (includeNetwork) {
            DRW_Dictionary nested;
            nested.handle = nestedHandle;
            nested.parentHandle = ownerHandle;
            nested.reactorHandles = {ownerHandle};
            nested.m_entries.push_back({"ACAD_ASSOCNETWORK", 0x206u});
            iface.addDictionary(nested);
        }
        return !data.dynamicBlockCaptureFailed
            && !data.evaluationGraphCaptureFailed
            && !data.sortEntsCaptureFailed;
    };

    for (const auto& shape : std::array<std::pair<bool, bool>, 3>{{
             {true, false}, {true, true}, {false, true}}}) {
        dx_data data;
        dx_iface iface;
        if (!makeSource(shape.first, shape.second, data, iface)
            || !DxIfaceStandardDwgCaptureTestAccess::
                dynamicBlockOwnerDictionaryProfile(data, 0x201u))
            return fail("valid AC1024 dynamic owner dictionary shape was rejected");
    }

    dx_data missingEntries;
    dx_iface missingEntriesIface;
    if (!makeSource(false, false, missingEntries, missingEntriesIface)
        || DxIfaceStandardDwgCaptureTestAccess::
            dynamicBlockOwnerDictionaryProfile(missingEntries, 0x201u))
        return fail("owner dictionary without SORTENTS or network was admitted");

    dx_data unknownEntry;
    dx_iface unknownEntryIface;
    if (!makeSource(true, false, unknownEntry, unknownEntryIface))
        return fail("could not construct unknown-entry negative control");
    unknownEntry.dictionaries.front().m_entries.push_back(
        {"ACAD_UNQUALIFIED", 0x207u});
    if (DxIfaceStandardDwgCaptureTestAccess::
            dynamicBlockOwnerDictionaryProfile(unknownEntry, 0x201u))
        return fail("unknown owner dictionary key was admitted");

    dx_data staleSortTable;
    dx_iface staleSortTableIface;
    if (!makeSource(false, true, staleSortTable, staleSortTableIface))
        return fail("could not construct stale-SORTENTS negative control");
    DRW_SortEntsTable stale;
    stale.handle = 0x208u;
    stale.parentHandle = 0x201u;
    stale.m_blockOwnerHandle = 0x200u;
    staleSortTableIface.addSortEntsTable(stale);
    if (DxIfaceStandardDwgCaptureTestAccess::
            dynamicBlockOwnerDictionaryProfile(staleSortTable, 0x201u))
        return fail("unreferenced SORTENTSTABLE under optional-SORTENTS owner was admitted");
    return true;
}

bool dynamicBlockGraphFailureReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024
        || source.evaluationGraphs.size() != 2u
        || source.dynamicBlockObjects.size() != 65u)
        return fail("dynamic graph control source is not the two-root AC1024 profile");

    std::unordered_map<std::uint32_t, const DRW_DynamicBlockObject*>
        dynamicByHandle;
    dynamicByHandle.reserve(source.dynamicBlockObjects.size());
    for (const DRW_DynamicBlockObject& object : source.dynamicBlockObjects)
        if (object.handle == 0u || object.handle == DRW::NoHandle
            || !dynamicByHandle.emplace(object.handle, &object).second)
            return fail("dynamic graph control source has duplicate object handles");

    std::unordered_map<std::uint32_t, const DRW_AssociativeObject*>
        associativeByHandle;
    associativeByHandle.reserve(source.dwgAssociativeObjects.size());
    for (const DRW_AssociativeObject& object : source.dwgAssociativeObjects)
        if (object.handle == 0u || object.handle == DRW::NoHandle
            || !associativeByHandle.emplace(object.handle, &object).second)
            return fail("dynamic graph control source has duplicate associative handles");

    std::vector<std::uint32_t> dependencyHandles;
    std::set<std::uint32_t> constraintGroupHandles;
    for (const DRW_AssociativeObject& dependency :
         source.dwgAssociativeObjects) {
        if (dependency.m_recordName != "ACDBASSOCDEPENDENCY")
            continue;
        const auto body = dynamicByHandle.find(
            dependency.m_dependencyBodyHandle);
        if (body == dynamicByHandle.end()
            || body->second->m_kind
                != DRW_DynamicBlockObject::Kind::ParameterDependencyBody)
            continue;
        const auto group = associativeByHandle.find(
            static_cast<std::uint32_t>(dependency.parentHandle));
        const auto parameter = dynamicByHandle.find(
            dependency.m_dependencyHandle);
        if (group == associativeByHandle.end()
            || group->second->m_recordName
                != "ACDBASSOC2DCONSTRAINTGROUP"
            || !group->second->m_constraintGroupBodyParsed
            || !group->second->m_constraintActionsParsed
            || std::count(group->second->m_constraintActions.begin(),
                group->second->m_constraintActions.end(), dependency.handle)
                != 1
            || parameter == dynamicByHandle.end()
            || (parameter->second->m_kind
                    != DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                && parameter->second->m_kind
                    != DRW_DynamicBlockObject::Kind::VerticalConstraintParameter)
            || !dependency.m_dependencyFieldsParsed
            || !dependency.m_dependencyWireComplete)
            return fail("dynamic parameter dependency lost its exact group/body/parameter role");
        dependencyHandles.push_back(dependency.handle);
        constraintGroupHandles.insert(group->first);
    }
    if (dependencyHandles.size() != 6u
        || constraintGroupHandles.size() != 3u
        || source.dwgReadOutcome.opaqueViewCallbacks != 490u)
        return fail("source graph control census changed from three groups, six dependencies, and 490 callbacks");
    std::set<std::uint32_t> sourceGraphHandles;
    for (const DRW_EvaluationGraph& graph : source.evaluationGraphs)
        if (graph.handle == 0u || graph.handle == DRW::NoHandle
            || !sourceGraphHandles.insert(graph.handle).second)
            return fail("source dynamic graph has an invalid or duplicate root identity");

    class LateDynamicDependencyMutation final : public dx_iface {
    public:
        bool mutateAfterObjects{false};
        std::uint32_t target{0u};
        bool applied{false};

        void writeObjects() override {
            dx_iface::writeObjects();
            if (!mutateAfterObjects || cData == nullptr)
                return;
            for (DRW_AssociativeObject& object :
                 cData->dwgAssociativeObjects) {
                if (object.handle != target
                    || object.m_recordName != "ACDBASSOCDEPENDENCY")
                    continue;
                ++object.m_dependencyBodyId;
                applied = true;
                return;
            }
        }
    } exporter;
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-graph-failures-" + encoding + "-"
               + std::to_string(nonce) + ".dxf");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel =
            "preserve complete dynamic graph destination\n";
        const auto seedDestination = [&]() {
            std::ofstream output(outputPath,
                std::ios::binary | std::ios::trunc);
            return output && static_cast<bool>(output << sentinel);
        };
        const auto destinationPreserved = [&]() {
            std::ifstream input(outputPath, std::ios::binary);
            return input && std::string{
                std::istreambuf_iterator<char>(input), {}} == sentinel;
        };
        const auto exportComplete = [&]() {
            return exporter.fileExport(
                outputPath.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete);
        };
        exporter.cData = &source;

        const auto refuseThenRetry = [&](const std::string& label,
                const std::function<void()>& corrupt,
                const std::function<void()>& restore,
                bool lateMutation, std::uint32_t targetHandle) {
            if (!seedDestination())
                return fail(std::string("could not seed dynamic graph ")
                            + label + " sentinel");
            const std::size_t qualifiedBefore =
                DxIfaceStandardDwgCaptureTestAccess::
                    opaqueOutputQualificationCount(source);
            exporter.mutateAfterObjects = lateMutation;
            exporter.target = targetHandle;
            exporter.applied = false;
            corrupt();
            const bool refused = !exportComplete();
            const bool mutationApplied = !lateMutation || exporter.applied;
            restore();
            exporter.mutateAfterObjects = false;
            if (!refused || !mutationApplied || !destinationPreserved()
                || DxIfaceStandardDwgCaptureTestAccess::
                    opaqueOutputQualificationCount(source) != qualifiedBefore)
                return fail(std::string("dynamic graph ") + label
                    + " failure was published or changed committed qualification state: "
                    + encoding);
            if (!exportComplete())
                return fail(std::string("corrected dynamic graph ") + label
                    + " retry failed: " + exporter.extensionGraphFailureDetail());
            if (DxIfaceStandardDwgCaptureTestAccess::
                    opaqueOutputQualificationCount(source)
                != source.dwgReadOutcome.opaqueViewCallbacks)
                return fail(std::string("corrected dynamic graph ") + label
                    + " retry did not qualify all source callbacks: " + encoding);
            return true;
        };

        for (const std::uint32_t dependencyHandle : dependencyHandles) {
            const auto dependency = std::find_if(
                source.dwgAssociativeObjects.begin(),
                source.dwgAssociativeObjects.end(),
                [dependencyHandle](const DRW_AssociativeObject& object) {
                    return object.handle == dependencyHandle;
                });
            if (dependency == source.dwgAssociativeObjects.end())
                return fail("dynamic dependency disappeared before failure controls");
            const std::uint32_t sourceGroupHandle =
                static_cast<std::uint32_t>(dependency->parentHandle);
            auto group = std::find_if(
                source.dwgAssociativeObjects.begin(),
                source.dwgAssociativeObjects.end(),
                [sourceGroupHandle](const DRW_AssociativeObject& object) {
                    return object.handle == sourceGroupHandle;
                });
            if (group == source.dwgAssociativeObjects.end())
                return fail("dynamic dependency has no constraint group");
            const auto originalActions = group->m_constraintActions;
            const auto edge = std::find(group->m_constraintActions.begin(),
                                        group->m_constraintActions.end(),
                                        dependencyHandle);
            if (edge == group->m_constraintActions.end())
                return fail("dynamic dependency edge is absent from its group");
            const std::string handleLabel =
                "dependency " + std::to_string(dependencyHandle);
            if (!refuseThenRetry(
                    "missing group edge for " + handleLabel,
                    [&]() { group->m_constraintActions.erase(edge); },
                    [&]() { group->m_constraintActions = originalActions; },
                    false, dependencyHandle))
                return false;

            const std::uint32_t originalOwner =
                static_cast<std::uint32_t>(dependency->parentHandle);
            const auto wrongOwner = std::find_if(
                constraintGroupHandles.begin(), constraintGroupHandles.end(),
                [originalOwner](std::uint32_t handle) {
                    return handle != originalOwner;
                });
            if (wrongOwner == constraintGroupHandles.end())
                return fail("dynamic dependency has no alternate wrong-role owner");
            if (!refuseThenRetry(
                    "wrong owner/role for " + handleLabel,
                    [&]() { dependency->parentHandle = *wrongOwner; },
                    [&]() { dependency->parentHandle = originalOwner; },
                    false, dependencyHandle))
                return false;
        }

        const std::uint32_t lateMutationHandle = dependencyHandles.front();
        const auto lateMutationDependency = std::find_if(
            source.dwgAssociativeObjects.begin(),
            source.dwgAssociativeObjects.end(),
            [lateMutationHandle](const DRW_AssociativeObject& object) {
                return object.handle == lateMutationHandle;
            });
        if (lateMutationDependency == source.dwgAssociativeObjects.end())
            return fail("selected dynamic dependency disappeared before late-mutation control");
        const std::int32_t originalBodyId =
            lateMutationDependency->m_dependencyBodyId;
        if (!refuseThenRetry("late source mutation",
                []() {},
                [&]() {
                    lateMutationDependency->m_dependencyBodyId = originalBodyId;
                }, true, lateMutationHandle))
            return false;

        dx_iface readbackReader;
        dx_data readback;
        if (!readbackReader.fileImport(outputPath.string(), &readback, false)
            || readback.sourceFormat != dx_source_format::DXF
            || readback.sourceVersion != DRW::AC1024
            || readback.evaluationGraphs.size() != 2u
            || readback.dynamicBlockObjects.size()
                != source.dynamicBlockObjects.size())
            return fail("strict dynamic graph output did not freshly read back as a complete two-root document: "
                        + encoding);

        std::unordered_map<std::uint32_t,
            const DRW_AssociativeObject*> readbackAssociative;
        for (const DRW_AssociativeObject& object : readback.associativeObjects)
            if (!readbackAssociative.emplace(object.handle, &object).second)
                return fail("dynamic graph readback contains aliased associative identities");
        std::unordered_map<std::uint32_t,
            const DRW_DynamicBlockObject*> readbackDynamic;
        for (const DRW_DynamicBlockObject& object : readback.dynamicBlockObjects)
            if (!readbackDynamic.emplace(object.handle, &object).second)
                return fail("dynamic graph readback contains aliased dynamic identities");
        if (readbackDynamic.size() != dynamicByHandle.size())
            return fail("dynamic graph readback changed the exact source identity set: "
                        + encoding);
        for (const auto& entry : dynamicByHandle) {
            const auto actual = readbackDynamic.find(entry.first);
            if (actual == readbackDynamic.end())
                return fail("dynamic graph readback omitted source identity "
                            + std::to_string(entry.first) + ": " + encoding);
            if (actual->second->m_recordName != entry.second->m_recordName
                || actual->second->m_kind != entry.second->m_kind)
                return fail("dynamic graph record identity, owner, or body role changed on fresh readback: "
                            + std::to_string(entry.first) + ": " + encoding);
            if (actual->second->parentHandle != entry.second->parentHandle)
                return fail("dynamic graph record owner changed on fresh readback: "
                            + std::to_string(entry.first) + ": " + encoding);
            // parentId is not part of the currently admitted DXF projection;
            // native semantics must establish whether the sentinel/default
            // normalization is acceptable before any support claim.
            if (actual->second->m_evalExprParsed
                    != entry.second->m_evalExprParsed
                || actual->second->m_nodeId != entry.second->m_nodeId)
                return fail("dynamic graph EvalExpr node identity changed on fresh readback: "
                            + std::to_string(entry.first) + " ("
                            + actual->second->m_recordName + ", parsed "
                            + std::to_string(entry.second->m_evalExprParsed)
                            + "/"
                            + std::to_string(actual->second->m_evalExprParsed)
                            + ", node "
                            + std::to_string(entry.second->m_nodeId) + "/"
                            + std::to_string(actual->second->m_nodeId) + "): "
                            + encoding);
        }

        std::unordered_map<std::uint32_t, const DRW_EvaluationGraph*>
            readbackGraphs;
        for (const DRW_EvaluationGraph& graph : readback.evaluationGraphs)
            if (!readbackGraphs.emplace(graph.handle, &graph).second)
                return fail("dynamic graph readback contains aliased EvaluationGraph identities");
        if (readbackGraphs.size() != source.evaluationGraphs.size())
            return fail("dynamic graph readback changed the exact root identity set: "
                        + encoding);

        for (const std::uint32_t handle : constraintGroupHandles) {
            const auto original = associativeByHandle.find(handle);
            const auto actual = readbackAssociative.find(handle);
            if (original == associativeByHandle.end()
                || actual == readbackAssociative.end()
                || actual->second->m_recordName
                    != "ACDBASSOC2DCONSTRAINTGROUP"
                || actual->second->parentHandle
                    != original->second->parentHandle
                || actual->second->m_constraintActions
                    != original->second->m_constraintActions
                || !actual->second->m_constraintGroupBodyParsed
                || !actual->second->m_constraintActionsParsed
                || actual->second->m_constraintActionCount
                    != original->second->m_constraintActionCount
                || actual->second->m_constraintNodeCount
                    != original->second->m_constraintNodeCount)
                return fail("constraint-group owner, action edges or parsed body changed on fresh readback: "
                            + encoding);
        }
        for (const std::uint32_t handle : dependencyHandles) {
            const auto original = associativeByHandle.find(handle);
            const auto actual = readbackAssociative.find(handle);
            if (original == associativeByHandle.end()
                || actual == readbackAssociative.end()
                || actual->second->m_recordName != "ACDBASSOCDEPENDENCY"
                || actual->second->parentHandle
                    != original->second->parentHandle
                || actual->second->m_dependencyHandle
                    != original->second->m_dependencyHandle
                || actual->second->m_dependencyBodyHandle
                    != original->second->m_dependencyBodyHandle
                || actual->second->m_dependencyBodyId
                    != original->second->m_dependencyBodyId
                || !actual->second->m_dependencyFieldsParsed
                || !actual->second->m_dependencyWireComplete
                || actual->second->m_dependencyIsRead
                    != original->second->m_dependencyIsRead
                || actual->second->m_dependencyIsWrite
                    != original->second->m_dependencyIsWrite
                || actual->second->m_dependencyIsAttachedToObject
                    != original->second->m_dependencyIsAttachedToObject
                || actual->second->m_dependencyIsDelegatingToOwningAction
                    != original->second->m_dependencyIsDelegatingToOwningAction)
                return fail("dynamic dependency fields or group role changed on fresh readback: "
                            + encoding);
            const auto sourceBody = dynamicByHandle.find(
                original->second->m_dependencyBodyHandle);
            const auto outputBody = readbackDynamic.find(
                original->second->m_dependencyBodyHandle);
            const auto sourceParameter = dynamicByHandle.find(
                original->second->m_dependencyHandle);
            const auto outputParameter = readbackDynamic.find(
                original->second->m_dependencyHandle);
            if (sourceBody == dynamicByHandle.end()
                || outputBody == readbackDynamic.end()
                || outputBody->second->m_recordName
                    != "BLOCKPARAMDEPENDENCYBODY"
                || outputBody->second->parentHandle != handle
                || outputBody->second->m_dependencyName
                    != sourceBody->second->m_dependencyName
                || sourceParameter == dynamicByHandle.end()
                || outputParameter == readbackDynamic.end()
                || outputParameter->second->m_recordName
                    != sourceParameter->second->m_recordName
                || outputParameter->second->parentHandle
                    != sourceParameter->second->parentHandle)
                return fail("dynamic dependency body/parameter reference role changed on fresh readback: "
                            + encoding);
        }
        for (const DRW_EvaluationGraph& graph : source.evaluationGraphs) {
            const auto actual = readbackGraphs.find(graph.handle);
            if (actual == readbackGraphs.end()
                || actual->second->parentHandle != graph.parentHandle
                || actual->second->m_value96 != graph.m_value96
                || actual->second->m_value97 != graph.m_value97
                || actual->second->m_nodes.size() != graph.m_nodes.size()
                || actual->second->m_edges.size() != graph.m_edges.size())
                return fail("one dynamic root or EvaluationGraph node/edge set changed on fresh readback: "
                            + encoding);
            for (std::size_t index = 0u; index < graph.m_nodes.size(); ++index) {
                const auto& before = graph.m_nodes[index];
                const auto& after = actual->second->m_nodes[index];
                if (before.m_index != after.m_index
                    || before.m_flags != after.m_flags
                    || before.m_nextNodeIndex != after.m_nextNodeIndex
                    || before.m_data1 != after.m_data1
                    || before.m_data2 != after.m_data2
                    || before.m_data3 != after.m_data3
                    || before.m_data4 != after.m_data4
                    || before.m_expressionHandle
                        != after.m_expressionHandle)
                    return fail("EvaluationGraph node fields or expression links changed on fresh readback: "
                                + encoding);
            }
            for (std::size_t index = 0u; index < graph.m_edges.size(); ++index) {
                const auto& before = graph.m_edges[index];
                const auto& after = actual->second->m_edges[index];
                if (std::tie(before.m_value92, before.m_value93,
                        before.m_value94, before.m_value91a,
                        before.m_value91b, before.m_value92a,
                        before.m_value92b, before.m_value92c,
                        before.m_value92d, before.m_value92e)
                    != std::tie(after.m_value92, after.m_value93,
                        after.m_value94, after.m_value91a,
                        after.m_value91b, after.m_value92a,
                        after.m_value92b, after.m_value92c,
                        after.m_value92d, after.m_value92e))
                    return fail("EvaluationGraph edge fields changed on fresh readback: "
                                + encoding);
            }
        }

        class LateDxfDynamicMutation final : public dx_iface {
        public:
            bool mutateAfterObjects{false};
            bool applied{false};

            void writeObjects() override {
                dx_iface::writeObjects();
                if (!mutateAfterObjects || cData == nullptr
                    || cData->dynamicBlockObjects.empty())
                    return;
                ++cData->dynamicBlockObjects.front().m_nodeId;
                applied = true;
            }
        } dxfOriginExporter;
        const std::filesystem::path replayPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-graph-dxf-origin-" + encoding + "-"
               + std::to_string(nonce) + ".dxf");
        struct ReplayCleanup {
            std::filesystem::path path;
            ~ReplayCleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } replayCleanup{replayPath};
        const std::string replaySentinel =
            "preserve DXF-origin dynamic replay destination\n";
        const auto seedReplayDestination = [&]() {
            std::ofstream output(replayPath,
                std::ios::binary | std::ios::trunc);
            return output && static_cast<bool>(output << replaySentinel);
        };
        const auto replayDestinationPreserved = [&]() {
            std::ifstream input(replayPath, std::ios::binary);
            return input && std::string{
                std::istreambuf_iterator<char>(input), {}} == replaySentinel;
        };
        const auto exportDxfOrigin = [&]() {
            return dxfOriginExporter.fileExport(
                replayPath.string(), DRW::AC1024, binary, &readback,
                false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete);
        };
        dxfOriginExporter.cData = &readback;
        const std::uint32_t originalNodeId =
            readback.dynamicBlockObjects.front().m_nodeId;
        if (!seedReplayDestination())
            return fail("could not seed DXF-origin replay failure sentinel");
        dxfOriginExporter.mutateAfterObjects = true;
        dxfOriginExporter.applied = false;
        const bool dxfOriginRefused = !exportDxfOrigin();
        dxfOriginExporter.mutateAfterObjects = false;
        readback.dynamicBlockObjects.front().m_nodeId = originalNodeId;
        if (!dxfOriginRefused || !dxfOriginExporter.applied
            || !replayDestinationPreserved()
            || readback.associativeDxfImport.qualifiedRecords != 0u) {
            std::cerr << "  DXF-origin late-mutation gate: refused="
                      << (dxfOriginRefused ? 1 : 0)
                      << " applied=" << (dxfOriginExporter.applied ? 1 : 0)
                      << " destination-preserved="
                      << (replayDestinationPreserved() ? 1 : 0)
                      << " qualified-records="
                      << readback.associativeDxfImport.qualifiedRecords
                      << '\n';
            return fail("late DXF-origin dynamic mutation published or advanced qualification: "
                        + encoding);
        }

        auto compatibilityRecord = readback.xRecords.end();
        std::size_t compatibilityRecordCount = 0u;
        for (auto record = readback.xRecords.begin();
             record != readback.xRecords.end(); ++record) {
            const auto& values = record->m_dataEntries.empty()
                ? record->m_values : record->m_dataEntries;
            if (std::any_of(values.cbegin(), values.cend(),
                    [](const DRW_Variant& value) {
                        return value.code() == 1071;
                    })) {
                compatibilityRecord = record;
                ++compatibilityRecordCount;
            }
        }
        if (compatibilityRecordCount == 0u
            || compatibilityRecord == readback.xRecords.end())
            return fail("DXF-origin source did not contain a 1071 compatibility XRECORD");
        auto& compatibilityValues = compatibilityRecord->m_dataEntries.empty()
            ? compatibilityRecord->m_values
            : compatibilityRecord->m_dataEntries;
        const auto compatibilityValue = std::find_if(
            compatibilityValues.begin(), compatibilityValues.end(),
            [](const DRW_Variant& value) { return value.code() == 1071; });
        if (compatibilityValue == compatibilityValues.end()
            || compatibilityValue->type() != DRW_Variant::INTEGER)
            return fail("DXF-origin compatibility XRECORD lacks its typed 1071 value");
        const int originalCompatibilityValue = compatibilityValue->i_val();
        compatibilityValue->addInt(1071, originalCompatibilityValue + 1);
        if (!seedReplayDestination()) {
            compatibilityValue->addInt(1071, originalCompatibilityValue);
            return fail("could not seed DXF-origin XRECORD mutation sentinel");
        }
        const bool compatibilityMutationRefused = !exportDxfOrigin();
        auto& restoredCompatibilityValues =
            compatibilityRecord->m_dataEntries.empty()
                ? compatibilityRecord->m_values
                : compatibilityRecord->m_dataEntries;
        const auto restoredCompatibilityValue = std::find_if(
            restoredCompatibilityValues.begin(),
            restoredCompatibilityValues.end(),
            [](const DRW_Variant& value) { return value.code() == 1071; });
        if (restoredCompatibilityValue == restoredCompatibilityValues.end())
            return fail("DXF-origin compatibility XRECORD disappeared during refused export");
        restoredCompatibilityValue->addInt(
            1071, originalCompatibilityValue);
        if (!compatibilityMutationRefused || !replayDestinationPreserved()
            || restoredCompatibilityValue->i_val()
                != originalCompatibilityValue
            || readback.associativeDxfImport.qualifiedRecords != 0u)
            return fail("mutated DXF-origin compatibility XRECORD was emitted or advanced qualification: "
                        + encoding);

        const bool correctedReplaySucceeded = exportDxfOrigin();
        if (!correctedReplaySucceeded
            || readback.associativeDxfImport.qualifiedRecords
                != readback.associativeObjects.size()) {
            std::cerr << "  corrected replay after XRECORD restore: handle="
                      << compatibilityRecord->handle << " value="
                      << restoredCompatibilityValue->i_val() << " expected="
                      << originalCompatibilityValue << '\n';
            return fail("corrected DXF-origin dynamic/associative replay failed: "
                        + encoding);
        }

        dx_iface replayReader;
        dx_data replayReadback;
        if (!replayReader.fileImport(replayPath.string(), &replayReadback,
                                     false)
            || replayReadback.sourceFormat != dx_source_format::DXF
            || replayReadback.sourceVersion != DRW::AC1024
            || replayReadback.dynamicBlockObjects.size()
                != readback.dynamicBlockObjects.size()
            || replayReadback.rawDynamicBlockObjects.size()
                != readback.rawDynamicBlockObjects.size()
            || replayReadback.associativeObjects.size()
                != readback.associativeObjects.size()
            || replayReadback.rawAssociativeObjects.size()
                != readback.rawAssociativeObjects.size())
            return fail("DXF-origin replay did not freshly read back all typed/raw graph carriers: "
                        + encoding);
        std::unordered_map<std::uint32_t,
            const DRW_DynamicBlockObject*> replayDynamic;
        for (const DRW_DynamicBlockObject& object :
             replayReadback.dynamicBlockObjects)
            if (!replayDynamic.emplace(object.handle, &object).second)
                return fail("DXF-origin replay aliased a dynamic-block identity");
        for (const DRW_DynamicBlockObject& object :
             readback.dynamicBlockObjects) {
            const auto actual = replayDynamic.find(object.handle);
            if (actual == replayDynamic.end()
                || actual->second->m_recordName != object.m_recordName
                || actual->second->parentHandle != object.parentHandle
                || actual->second->m_kind != object.m_kind
                || actual->second->m_nodeId != object.m_nodeId
                || actual->second->m_bodyFullyDecoded
                    != object.m_bodyFullyDecoded)
                return fail("DXF-origin replay changed dynamic identity, owner, or parsed body state: "
                            + encoding);
        }
        std::unordered_map<std::uint32_t,
            const DRW_AssociativeObject*> replayAssociative;
        for (const DRW_AssociativeObject& object :
             replayReadback.associativeObjects)
            if (!replayAssociative.emplace(object.handle, &object).second)
                return fail("DXF-origin replay aliased an associative identity");
        for (const DRW_AssociativeObject& object : readback.associativeObjects) {
            const auto actual = replayAssociative.find(object.handle);
            if (actual == replayAssociative.end()
                || actual->second->m_recordName != object.m_recordName
                || actual->second->parentHandle != object.parentHandle)
                return fail("DXF-origin replay changed associative identity/class/owner: "
                            + encoding);
        }
        std::cerr << "Two-root dynamic graph " << encoding
                  << " failure/retry/readback passed: 3 constraint groups, "
                     "6 parameter dependencies, 65 dynamic objects, and "
                     "all 490 strict callback qualifications; DXF-origin "
                     "typed/raw replay passed.\n";
    }
    return true;
}

bool proxyObjectCaptureLimitsFailClosed() {
    dx_data data;
    dx_iface iface;
    iface.cData = &data;

    DRW_ProxyObject object;
    object.handle = 0xA701u;
    object.m_proxySubclass = "AcDbProxyObject";
    object.m_binaryData = {1u, 2u, 3u};
    object.m_objectData = {4u, 5u};
    object.m_unknownData = {6u};
    DRW_ProxyObjectIdRef idRef;
    idRef.m_dxfCode = 330;
    idRef.m_handleCode = 4;
    idRef.m_handle = 0xA702u;
    idRef.m_rawHandle = 0xA702u;
    object.m_objectIdRefs.push_back(idRef);
    iface.addProxyObject(object);
    if (data.proxyObjectCaptureFailed || data.proxyObjects.size() != 1u
        || data.proxyObjects.front().handle != object.handle
        || data.proxyObjects.front().m_objectData != object.m_objectData
        || data.proxyObjects.front().m_objectIdRefs.size() != 1u
        || data.proxyObjectRetainedBytes <= sizeof(DRW_ProxyObject)) {
        return fail("typed proxy-object callback was not bounded and retained");
    }

    DRW_RawDxfObject raw;
    raw.name = "ACAD_PROXY_OBJECT";
    raw.handle = 0xA703u;
    raw.groups.emplace_back(90, static_cast<std::int32_t>(2));
    raw.groups.emplace_back(310, std::vector<std::uint8_t>{0xAAu, 0x55u});
    iface.addRawDxfObject(raw);
    if (data.proxyObjectCaptureFailed || data.rawProxyObjects.size() != 1u
        || data.rawProxyObjects.front().groups.size() != 2u
        || data.proxyObjectRetainedBytes <= sizeof(DRW_ProxyObject)) {
        return fail("raw proxy-object callback was not charged to the shared budget");
    }

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto exportFailsWithoutOutput = [&nonce](
            dx_iface& targetIface, dx_data& targetData,
            const std::string& label) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-proxy-capture-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("proxy capture guard output path unexpectedly exists");
        if (targetIface.fileExport(output.string(), DRW::AC1027, false,
                                   &targetData, true))
            return fail("export passed after rejected proxy capture");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected proxy capture published a DXF");
    };

    dx_data typedRejectedData;
    dx_iface typedRejectedIface;
    typedRejectedIface.cData = &typedRejectedData;
    typedRejectedData.proxyObjectRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes;
    typedRejectedIface.addProxyObject(object);
    if (!typedRejectedData.proxyObjectCaptureFailed
        || !typedRejectedData.proxyObjects.empty()
        || !exportFailsWithoutOutput(
               typedRejectedIface, typedRejectedData, "typed")) {
        return fail("over-budget typed proxy capture did not fail closed");
    }

    dx_data rawRejectedData;
    dx_iface rawRejectedIface;
    rawRejectedIface.cData = &rawRejectedData;
    rawRejectedData.proxyObjectRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes;
    rawRejectedIface.addRawDxfObject(raw);
    if (!rawRejectedData.proxyObjectCaptureFailed
        || !rawRejectedData.rawProxyObjects.empty()
        || !exportFailsWithoutOutput(
               rawRejectedIface, rawRejectedData, "raw")) {
        return fail("over-budget raw proxy capture did not fail closed");
    }
    return true;
}

bool rawDxfObjectListNodeCaptureAccounting() {
    const auto verify = [](const char* name, bool trackedDxfImport,
                           const auto& retainedBytes,
                           const char* label) {
        dx_data data;
        if (trackedDxfImport) {
            data.sourceFormat = dx_source_format::DXF;
            data.importGeneration = 1u;
            data.visualStyleImport.generation = 1u;
            data.dictionaryDefaultImport.generation = 1u;
            data.materialImport.generation = 1u;
            data.modelDocViewStyleImport.generation = 1u;
            data.fieldCarrierImport.generation = 1u;
            data.namedResourceImport.generation = 1u;
        }
        dx_iface iface;
        iface.cData = &data;
        DRW_RawDxfObject raw;
        raw.name = name;
        iface.addRawDxfObject(raw);

        const std::size_t expected = sizeof(DRW_RawDxfObject)
            + raw.name.size() + 1u + 2u * sizeof(void*);
        // MATERIAL reserves two estimates and map overhead for its raw
        // record and immutable source baseline.
        const std::size_t expectedCharge = raw.name == "MATERIAL"
            ? 2u * expected + 8u * sizeof(void*) : expected;
        if (retainedBytes(data) != expectedCharge) {
            return fail(std::string(label)
                + " raw DXF list callback did not account exactly for its node links");
        }
        return true;
    };

    if (!verify("VISUALSTYLE", true,
                [](const dx_data& data) {
                    return data.rawVisualStyleRetainedBytes;
                }, "VISUALSTYLE"))
        return false;
    if (!verify("DICTIONARYWDFLT", true,
                [](const dx_data& data) {
                    return data.rawDictionaryDefaultRetainedBytes;
                }, "DICTIONARYWDFLT")
        || !verify("ACDBPLACEHOLDER", true,
                [](const dx_data& data) {
                    return data.rawDictionaryDefaultRetainedBytes;
                }, "ACDBPLACEHOLDER"))
        return false;
    if (!verify("MATERIAL", true,
                [](const dx_data& data) {
                    return data.materialImport.retainedBytes;
                }, "MATERIAL"))
        return false;
    if (!verify("DETAILVIEWSTYLE", true,
                [](const dx_data& data) {
                    return data.modelDocViewStyleImport.retainedBytes;
                }, "DETAILVIEWSTYLE")
        || !verify("SECTIONVIEWSTYLE", true,
                [](const dx_data& data) {
                    return data.modelDocViewStyleImport.retainedBytes;
                }, "SECTIONVIEWSTYLE"))
        return false;
    if (!verify("RENDERSETTINGS", false,
                [](const dx_data& data) {
                    return data.rawRenderCompanionRetainedBytes;
                }, "RENDERSETTINGS")
        || !verify("SOLIDBACKGROUND", false,
                [](const dx_data& data) {
                    return data.rawRenderCompanionRetainedBytes;
                }, "SOLIDBACKGROUND")
        || !verify("SUN", false,
                [](const dx_data& data) {
                    return data.rawRenderCompanionRetainedBytes;
                }, "SUN"))
        return false;
    if (!verify("SORTENTSTABLE", false,
                [](const dx_data& data) {
                    return data.rawSortTableStyleRetainedBytes;
                }, "SORTENTSTABLE")
        || !verify("TABLESTYLE", false,
                [](const dx_data& data) {
                    return data.rawSortTableStyleRetainedBytes;
                }, "TABLESTYLE"))
        return false;
    if (!verify("FIELD", true,
                [](const dx_data& data) {
                    return data.rawFieldCarrierRetainedBytes;
                }, "FIELD")
        || !verify("FIELDLIST", true,
                [](const dx_data& data) {
                    return data.rawFieldCarrierRetainedBytes;
                }, "FIELDLIST"))
        return false;
    if (!verify("SCALE", true,
                [](const dx_data& data) {
                    return data.rawNamedResourceRetainedBytes;
                }, "named-resource"))
        return false;
    return verify("ACAD_PROXY_OBJECT", false,
                  [](const dx_data& data) {
                      return data.proxyObjectRetainedBytes;
                  }, "proxy-object");
}

bool acShHistoryCaptureLimitsFailClosed() {
    dx_data data;
    dx_iface iface;
    iface.cData = &data;

    DRW_AcShHistoryObject object("ACSH_BOX_CLASS");
    object.handle = 0xAC5101u;
    object.name = "history";
    object.m_binaryBlob1 = {1u, 2u, 3u};
    object.m_shapeParams = {1.0, 2.0, 3.0};
    object.m_edges = {4u, 5u};
    auto layerReference = std::make_unique<DRW_Variant>(
        1003, UTF8STRING("layer"));
    layerReference->setDwgRawLayerReference(0xAC5200u, DRW::AC1027);
    if (!object.addExtData(std::move(layerReference)))
        return fail("failed to construct the AcSh XDATA accounting control");
    DRW_AssociativePrefixStatus prefix;
    prefix.m_sourceAssumption = "bounded-test-prefix";
    object.m_prefixStatuses.push_back(prefix);
    iface.addAcShHistoryObject(object);
    if (data.acshHistoryCaptureFailed
        || data.acshHistoryObjects.size() != 1u
        || data.acshHistoryObjects.front().handle != object.handle
        || data.acshHistoryObjects.front().m_binaryBlob1
               != object.m_binaryBlob1
        || data.acshHistoryRetainedBytes < sizeof(DRW_AcShHistoryObject)) {
        return fail("AcSh history callback was not bounded and retained");
    }

    data.acshHistoryRetainedBytes = DRW::kMaxDxfBinaryPayloadBytes;
    DRW_AcShHistoryObject rejected("ACSH_BOX_CLASS");
    rejected.handle = 0xAC5102u;
    iface.addAcShHistoryObject(rejected);
    if (!data.acshHistoryCaptureFailed
        || data.acshHistoryObjects.size() != 1u) {
        return fail("over-budget AcSh history callback was not rejected");
    }

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-acsh-history-limit-" + std::to_string(nonce) + ".dxf");
    if (std::filesystem::exists(output))
        return fail("AcSh history guard test output path unexpectedly exists");
    if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
        return fail("export unexpectedly passed after AcSh capture rejection");
    if (std::filesystem::exists(output)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected AcSh history export published a DXF");
    }
    return true;
}

bool acdsRawDxfSourceBaseline() {
    const auto setup = [](dx_data& data, dx_iface& iface) {
        iface.cData = &data;
        data.sourceFormat = dx_source_format::DXF;
        data.dxfReadOutcome.attempted = true;
        data.importGeneration = 1u;
    };
    DRW_RawDxfSection source;
    source.m_name = "ACDSDATA";
    source.m_version = DRW::AC1027;
    source.m_hasRawValues = true;
    // Opaque tokens test capture/immutability, not ACDS or kernel semantics.
    source.m_groups = {DRW_Variant(0, "ACDSRECORD"), DRW_Variant(2, "ASM_Data"),
        DRW_Variant(94, std::int32_t{6}), DRW_Variant(310, "001122"), DRW_Variant(310, "334455")};
    source.m_rawValues = {"ACDSRECORD", "ASM_Data", "6", "001122", "334455"};
    dx_data data;
    dx_iface iface;
    setup(data, iface);
    iface.addRawDxfSection(source);
    const std::size_t captureCost = data.rawDxfSectionRetainedBytes;
    if (data.rawDxfSectionCaptureFailed || data.rawDxfSections.size() != 1u
        || !data.hasUnchangedAcdsRawDxfSections() || captureCost == 0u
        || data.rawDxfSectionRetainedGroups != 2u * source.m_groups.size())
        return fail("managed ACDSDATA source baseline did not charge both bounded owners");
    const auto original = source;
    source.m_groups[3].addString(310, "ABCDEF");
    source.m_rawValues[3] = "ABCDEF";
    if (!data.hasUnchangedAcdsRawDxfSections())
        return fail("ACDS baseline borrowed the caller's mutable callback tokens");
    const std::vector<std::function<void(DRW_RawDxfSection&)>> mutations{
        [](auto& x) { std::swap(x.m_groups[3], x.m_groups[4]); },
        [](auto& x) { x.m_groups.erase(x.m_groups.begin() + 3); },
        [](auto& x) { x.m_groups[3].addString(310, "00112200"); },
        [](auto& x) { x.m_rawValues[3] = "ABCDEF"; },
        [](auto& x) { x.m_name = "OTHER"; },
        [](auto& x) { x.m_version = DRW::AC1032; },
        [](auto& x) { x.m_hasRawValues = false; },
    };
    for (const auto& mutate : mutations) {
        data.rawDxfSections.front() = original;
        mutate(data.rawDxfSections.front());
        if (data.hasUnchangedAcdsRawDxfSections())
            return fail("ACDS source replay accepted changed bytes/order/profile or raw spellings");
    }
    data.rawDxfSections.front() = original;
    data.importGeneration = 2u;
    iface.addRawDxfSection(original);
    if (data.rawDxfSectionCaptureFailed || !data.hasUnchangedAcdsRawDxfSections())
        return fail("distinct import generations did not retain both source baselines");
    data.rawDxfSections.erase(data.rawDxfSections.begin());
    if (data.hasUnchangedAcdsRawDxfSections())
        return fail("removing an original ACDSDATA source escaped baseline coverage");
    data.importGeneration = 3u;
    iface.addRawDxfSection(original);
    if (data.hasUnchangedAcdsRawDxfSections())
        return fail("an appended callback laundered a removed baseline through its old ordinal");
    for (const bool over : {false, true}) {
        dx_data bounded;
        dx_iface sink;
        setup(bounded, sink);
        bounded.rawDxfSectionRetainedBytes = dx_iface::RawDxfSectionCaptureMaxRetainedBytes
            - captureCost + (over ? 1u : 0u);
        sink.addRawDxfSection(original);
        if (bounded.rawDxfSectionCaptureFailed != over
            || bounded.rawDxfSections.size() != (over ? 0u : 1u)
            || (!over && bounded.rawDxfSectionRetainedBytes != dx_iface::RawDxfSectionCaptureMaxRetainedBytes))
            return fail("ACDS baseline exact-byte-cap admission/one-byte-over refusal changed");
        if (over) {
            bounded.rawDxfSectionCaptureFailed = false;
            if (bounded.hasUnchangedAcdsRawDxfSections())
                return fail("clearing the public capture flag laundered a failed ACDS source baseline");
        }
    }
    dx_data groups;
    dx_iface groupSink;
    setup(groups, groupSink);
    groups.rawDxfSectionRetainedGroups = dx_iface::RawDxfSectionCaptureMaxGroups
        - 2u * original.m_groups.size() + 1u;
    groupSink.addRawDxfSection(original);
    if (!groups.rawDxfSectionCaptureFailed || !groups.rawDxfSections.empty())
        return fail("ACDS immutable group copies were not included in the shared group cap");
    dx_data invalid;
    dx_iface invalidSink;
    setup(invalid, invalidSink);
    invalid.importGeneration = 0u;
    invalidSink.addRawDxfSection(original);
    if (!invalid.rawDxfSectionCaptureFailed || !invalid.rawDxfSections.empty())
        return fail("managed ACDS source without an import generation was treated as authored");
    dx_data authored;
    dx_iface author;
    author.cData = &authored;
    author.addRawDxfSection(original);
    authored.rawDxfSections.front().m_groups[3].addString(310, "ABCDEF");
    if (authored.rawDxfSectionCaptureFailed || !authored.hasUnchangedAcdsRawDxfSections())
        return fail("authored no-import raw-section construction gained an invented source baseline");
    return true;
}

bool xrecordGroupReferenceAdmission() {
    for (unsigned fault = 0u; fault < 15u; ++fault) {
        dx_data data;
        dx_iface iface;
        data.hasNamedObjectDictionary = true;
        data.namedObjectDictionary.handle = 0xCu;
        data.namedObjectDictionary.m_entries = {{"ACAD_GROUP", 0xA501u}, {"ROOT_RECORD", 0xA502u}};
        DRW_Dictionary dictionary;
        dictionary.handle = 0xA501u; dictionary.parentHandle = 0xCu;
        dictionary.m_entries = {{"GROUP_NAME", 0xA503u}};
        data.dictionaries.push_back(dictionary);
        DRW_Group group;
        group.handle = 0xA503u; group.parentHandle = dictionary.handle; group.name = "GROUP_NAME";
        data.groups.push_back(group);
        DRW_XRecord record;
        record.handle = 0xA502u; record.parentHandle = 0xCu;
        record.m_dataEntries.emplace_back(330, std::uint64_t(group.handle));
        data.xRecords.push_back(record);
        switch (fault) {
        case 1: data.groups.front().parentHandle = 0x999u; break;
        case 2: data.groups.front().name = "WRONG_KEY"; break;
        case 3: data.namedObjectDictionary.m_entries.front().m_name = "NOT_ACAD_GROUP"; break;
        case 4: data.groups.push_back(group); break;
        case 5: data.xRecords.front().handle = group.handle; break;
        case 6: data.dictionaries.front().m_entries.push_back({"OTHER_KEY", group.handle}); break;
        case 7: data.namedObjectDictionary.m_entries.push_back({"ROOT_ALIAS", dictionary.handle}); break;
        case 8: data.groups.clear(); break;
        case 9: data.groupCaptureFailed = true; break;
        case 10: data.groupNameResolutionFailed = true; break;
        case 11: data.xRecords.front().m_dataEntries.front().addInt64(320, 0x999u); break;
        case 12: data.namedObjectDictionary.m_entries.back().m_name.assign(DRW::kMaxDxfBinaryPayloadBytes, 'x'); break;
        case 13: data.dictionaries.front().m_entries.front().m_name.assign(DRW::kMaxDxfBinaryPayloadBytes, 'x'); break;
        case 14: data.groups.front().name.assign(DRW::kMaxDxfBinaryPayloadBytes, 'x'); break;
        default: break;
        }
        const bool admitted = DxIfaceExtensionGraphTestAccess::prepare(iface, data, true);
        if (admitted != (fault == 0u || fault == 11u))
            return fail("XRECORD GROUP reference skipped rooted owner/key/alias checks or remapped an arbitrary ID: " + std::to_string(fault));
        if (fault >= 12u
            && (iface.extensionGraphFailure() != dx_iface::ExtensionGraphFailure::SourceRecordLimit
                || iface.extensionGraphFailureDetail() != "GROUP reference name byte budget"))
            return fail("GROUP reference byte limit refused without its failure diagnostic");
        if (fault >= 12u) {
            data.namedObjectDictionary.m_entries.back().m_name = "ROOT_RECORD";
            data.dictionaries.front().m_entries.front().m_name = "GROUP_NAME";
            data.groups.front().name = "GROUP_NAME";
            if (!DxIfaceExtensionGraphTestAccess::prepare(iface, data, true)
                || iface.extensionGraphFailure() != dx_iface::ExtensionGraphFailure::None)
                return fail("corrected GROUP-name budget refusal poisoned the next graph attempt");
        }
        if (fault == 0u) {
            const auto stats = iface.extensionGraphStats();
            dx_iface::ExtensionGraphLimits limits;
            // DICTIONARY, XRECORD and GROUP inventory plus the included
            // generated NOD's validated incoming-reference binding.
            if (stats.sourceRecords != 4u || stats.examinedEdges == 0u)
                return fail("GROUP reference indexing did not charge source/edge work");
            limits.maxSourceRecords = stats.sourceRecords - 1u;
            iface.setExtensionGraphLimits(limits);
            if (DxIfaceExtensionGraphTestAccess::prepare(iface, data, true))
                return fail("GROUP reference indexing crossed source-record work limit");
            limits.maxSourceRecords = stats.sourceRecords;
            iface.setExtensionGraphLimits(limits);
            if (!DxIfaceExtensionGraphTestAccess::prepare(iface, data, true)
                || iface.extensionGraphStats().sourceRecords != stats.sourceRecords)
                return fail("GROUP reference exact source-record budget did not retry");
        }
    }
    for (unsigned roleCase = 0u; roleCase < 3u; ++roleCase) {
        dx_data data;
        dx_iface iface;
        data.hasNamedObjectDictionary = true;
        data.namedObjectDictionary.handle = 0xCu;
        data.namedObjectDictionary.m_entries = {{"LAYERSTATE_RECORD", 0xA502u}};
        DRW_XRecord record;
        record.handle = 0xA502u;
        record.parentHandle = 0xCu;
        DRW_Layer layer;
        layer.handle = 0xA503u;
        layer.name = "LayerStateLayer";
        data.layers.push_back(layer);
        DRW_LType lineType;
        lineType.handle = 0xA504u;
        lineType.name = "LayerStateLinetype";
        data.lineTypes.push_back(lineType);
        const int groupCode = roleCase == 1u ? 331 : 330;
        const std::uint64_t target = roleCase == 2u ? 0xA505u
            : (roleCase == 1u ? lineType.handle : layer.handle);
        record.m_dataEntries.emplace_back(groupCode, target);
        data.xRecords.push_back(record);
        const bool admitted = DxIfaceExtensionGraphTestAccess::prepare(
            iface, data, true);
        if (admitted != (roleCase != 2u))
            return fail("XRECORD table pointer did not require a uniquely present LAYER/LTYPE target: "
                + std::to_string(roleCase));
    }
    return true;
}

bool materialAc1024TypedGraphOutput() {
    using material_dwg_test::CodecProbe;
    using material_dwg_test::Frame;
    using material_dwg_test::Options;

    struct Cleanup {
        std::filesystem::path path;
        std::filesystem::path directory;
        ~Cleanup() {
            std::error_code ignored;
            if (!path.empty()) std::filesystem::remove(path, ignored);
            if (!directory.empty()) std::filesystem::remove_all(directory, ignored);
        }
    };
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-material-ac1024-" + std::to_string(nonce));
    if (!std::filesystem::create_directories(directory))
        return fail("could not create MATERIAL output scratch directory");
    const auto output = directory / "material.dxf";
    Cleanup cleanup{output, directory};

    const auto makeData = [](dx_data& data, int proceduralMap = -1,
                             unsigned diffuseTransforms = 16u,
                             bool hasExtensionDictionary = true) {
        Frame frame;
        if (!material_dwg_test::makeFrame(
                Options{proceduralMap, diffuseTransforms,
                        hasExtensionDictionary}, frame))
            return false;
        CodecProbe parsed;
        if (!material_dwg_test::parse(frame, parsed))
            return false;

        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        data.importGeneration = 1u;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.operationSucceeded = true;
        data.dwgReadOutcome.sourceVersion = DRW::AC1024;
        data.dwgReadOutcome.observations.frames.status =
            DRW_DwgFrameCoverageStatus::FinalizedComplete;
        data.dwgReadOutcome.sourceCodePageFieldPresent = true;
        data.dwgReadOutcome.sourceCodePageRecognized = true;
        data.hasNamedObjectDictionary = true;
        data.namedObjectDictionary.handle = DRW::DwgNamedObjectsDictionaryHandle;
        data.namedObjectDictionary.m_entries = {{"ACAD_MATERIAL", 0x72u}};

        DRW_Dictionary materialDictionary;
        materialDictionary.handle = 0x72u;
        materialDictionary.parentHandle = data.namedObjectDictionary.handle;
        materialDictionary.cloning = 2;
        materialDictionary.hardOwner = 1;
        materialDictionary.m_entries = {{"ByBlock", 0x97u}};
        data.dictionaries.push_back(materialDictionary);

        if (hasExtensionDictionary) {
            DRW_Dictionary extensionDictionary;
            extensionDictionary.handle = 0x110u;
            extensionDictionary.parentHandle = 0x97u;
            extensionDictionary.cloning = 2;
            extensionDictionary.hardOwner = 1;
            data.dictionaries.push_back(extensionDictionary);
        }
        // The export below explicitly opts into bounded partial-read mode.
        // Supply the required source-matched LTYPE_CONTROL receipt and its
        // three mandatory table rows so the test reaches MATERIAL behavior
        // instead of failing the unrelated completeness gate.
        dx_iface sourceCapture;
        sourceCapture.cData = &data;
        DRW_DwgFramePublication ltypeControl;
        ltypeControl.m_version = DRW::AC1024;
        ltypeControl.m_handle = 0x401u;
        ltypeControl.m_sourceOffset = 0x120u;
        ltypeControl.m_sourceMapOrdinal = 1u;
        ltypeControl.m_sourceOffsetSpace =
            DRW_DwgFrameOffsetSpace::PhysicalFile;
        ltypeControl.m_hasSourceLocation = true;
        ltypeControl.m_encodedType = DRW::DwgLTypeControlObjectType;
        ltypeControl.m_resolvedType = DRW::DwgLTypeControlObjectType;
        ltypeControl.m_recordName = "LTYPE_CONTROL";
        ltypeControl.m_commonLinkEvidence =
            DRW_DwgCommonLinkEvidence::NotApplicable;
        ltypeControl.m_carrier = DRW_DwgFramePublication::Carrier::Control;
        ltypeControl.m_controlHandles = {
            DRW::DwgLtypeContinuousHandle,
            0x402u,
            DRW::DwgLtypeByBlockHandle,
            DRW::DwgLtypeByLayerHandle};
        sourceCapture.addDwgFramePublication(ltypeControl);
        for (const auto& row : {
                 std::pair<std::uint32_t, const char*>{
                     DRW::DwgLtypeContinuousHandle, "Continuous"},
                 {DRW::DwgLtypeByBlockHandle, "ByBlock"},
                 {DRW::DwgLtypeByLayerHandle, "ByLayer"},
                 {0x402u, "MATERIAL_TEST"}}) {
            DRW_LType lineType;
            lineType.handle = row.first;
            lineType.parentHandle = ltypeControl.m_handle;
            lineType.name = row.second;
            sourceCapture.addLType(lineType);
        }
        data.materials.push_back(static_cast<const DRW_Material&>(parsed));
        return true;
    };

    class MutationExporter final : public dx_iface {
    public:
        std::function<void()> afterObjects;
        void writeObjects() override {
            dx_iface::writeObjects();
            if (afterObjects)
                afterObjects();
        }
    };

    dx_data data;
    if (!makeData(data))
        return fail("generated typed MATERIAL and rooted dictionaries did not initialize");
    dx_iface graph;
    graph.cData = &data;
    const bool graphPrepared =
        DxIfaceExtensionGraphTestAccess::prepare(graph, data, true);
    const auto& selectedMaterials =
        DxIfaceExtensionGraphTestAccess::materialHandles(graph);
    const bool materialSnapshotMatches =
        DxIfaceExtensionGraphTestAccess::materialSourcesUnchanged(graph);
    if (!graphPrepared
        || selectedMaterials != std::vector<std::uint32_t>{0x97u}
        || !materialSnapshotMatches)
        return fail(std::string("complete MATERIAL did not bind uniquely through ACAD_MATERIAL and its extension dictionary: ")
            + graph.extensionGraphFailureName() + ": "
            + graph.extensionGraphFailureDetail() + " (nodes="
            + std::to_string(graph.extensionGraphStats().visitedNodes)
            + ", edges="
            + std::to_string(graph.extensionGraphStats().examinedEdges)
            + ", selected="
            + (selectedMaterials.empty()
                   ? std::string("empty")
                   : std::to_string(selectedMaterials.front()))
            + ", snapshot="
            + (materialSnapshotMatches ? "match" : "changed") + ")");

    const double sourceFactor = data.materials.front().m_diffuseColorFactor;
    data.materials.front().m_diffuseColorFactor += 0.125;
    if (DxIfaceExtensionGraphTestAccess::materialSourcesUnchanged(graph))
        return fail("late MATERIAL body mutation escaped the frozen graph source snapshot");
    data.materials.front().m_diffuseColorFactor = sourceFactor;
    data.dictionaries.front().m_entries.front().m_name = "wrong-key";
    if (DxIfaceExtensionGraphTestAccess::materialSourcesUnchanged(graph))
        return fail("late ACAD_MATERIAL key mutation escaped the frozen dictionary snapshot");
    data.dictionaries.front().m_entries.front().m_name = "ByBlock";
    if (!DxIfaceExtensionGraphTestAccess::prepare(graph, data, true)
        || !DxIfaceExtensionGraphTestAccess::materialSourcesUnchanged(graph))
        return fail("corrected MATERIAL/dictionary snapshot did not retry");

    for (int map = 0; map < 6; ++map) {
        dx_data unsupported;
        dx_iface unsupportedGraph;
        if (!makeData(unsupported, map)
            || DxIfaceExtensionGraphTestAccess::prepare(
                   unsupportedGraph, unsupported, true)
            || unsupportedGraph.extensionGraphFailure()
                != dx_iface::ExtensionGraphFailure::InvalidGraph)
            return fail("procedural MATERIAL map became eligible for typed output: "
                + std::to_string(map));
    }
    for (const unsigned transforms : {1u, 8u}) {
        dx_data truncated;
        dx_iface truncatedGraph;
        if (!makeData(truncated, -1, transforms)
            || truncated.materials.front().hasCompleteDwgSemanticFields()
            || DxIfaceExtensionGraphTestAccess::prepare(
                   truncatedGraph, truncated, true))
            return fail("truncated MATERIAL matrix was admitted as a complete typed body");
    }

    MutationExporter exporter;
    const auto exportFile = [&](bool binary, dx_data& source) {
        return exporter.fileExport(
            output.string(), DRW::AC1024, binary, &source, false, true,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible,
            dx_dwgReadCompletenessPolicy::AllowPartial);
    };
    const auto verifyReadback = [&](bool binary,
                                    bool hasExtensionDictionary = true) {
        dx_data actual;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &actual, false)
            || actual.materials.size() != 1u)
            return false;
        const DRW_Material& material = actual.materials.front();
        const auto root = std::find_if(
            actual.namedObjectDictionary.m_entries.begin(),
            actual.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MATERIAL";
            });
        if (root == actual.namedObjectDictionary.m_entries.end())
            return false;
        const auto dictionary = std::find_if(
            actual.dictionaries.begin(), actual.dictionaries.end(),
            [&root, &actual](const DRW_Dictionary& value) {
                return value.handle == root->m_handle
                    && value.parentHandle
                        == actual.namedObjectDictionary.handle;
            });
        if (dictionary == actual.dictionaries.end()
            || dictionary->m_entries.size() != 1u
            || dictionary->m_entries.front().m_name != "ByBlock"
            || dictionary->m_entries.front().m_handle != material.handle
            || material.parentHandle != dictionary->handle
            || material.reactorHandles.size() != 1u
            || material.reactorHandles.front() != dictionary->handle
            || (hasExtensionDictionary && material.xDictHandle == 0u)
            || (!hasExtensionDictionary && material.xDictHandle != 0u)
            || material.m_name != "ByBlock"
            || material.m_description != "generated AC1024 MATERIAL"
            || material.m_ambientColorValue != 0x81234567u
            || material.m_diffuseColorValue != 0x89ABCDEFu
            || material.m_specularColorValue != 0xFEDCBA98u
            || material.m_diffuseMapFileName != "diffuse-map.png"
            || material.m_specularMapFileName != "specular-map.png"
            || material.m_reflectionMapFileName != "reflection-map.png"
            || material.m_opacityMapFileName != "opacity-map.png"
            || material.m_bumpMapFileName != "bump-map.png"
            || material.m_refractionMapFileName != "refraction-map.png"
            || material.m_diffuseMapTransform[15] != 15.25
            || material.m_refractionMapTransform[7] != 167.25
            || material.m_specularGlossFactor != 0.6875
            || material.m_opacityPercent != 0.9375
            || material.m_refractionIndex != 1.375
            || material.m_translucence != 0.1875
            || material.m_reflectivity != 0.3125
            || material.m_illuminationModel != 3
            || material.m_channelFlags != 5)
            return false;
        if (!hasExtensionDictionary)
            return std::none_of(actual.dictionaries.begin(),
                                actual.dictionaries.end(),
                [&material](const DRW_Dictionary& value) {
                    return value.parentHandle == material.handle;
                })
                && binary == (std::ifstream(output, std::ios::binary).peek() == 'A');
        const auto extension = std::find_if(
            actual.dictionaries.begin(), actual.dictionaries.end(),
            [&material](const DRW_Dictionary& value) {
                return value.handle == material.xDictHandle
                    && value.parentHandle == material.handle;
            });
        return extension != actual.dictionaries.end()
            && extension->m_entries.empty()
            && material.dwgRawData().empty()
            && binary == (std::ifstream(output, std::ios::binary).peek() == 'A');
    };

    for (const bool binary : {false, true}) {
        if (!exportFile(binary, data) || !verifyReadback(binary))
            return fail(std::string("typed AC1024 MATERIAL graph output/readback failed: ")
                + (binary ? "Binary" : "ASCII"));

        const std::string sentinel = "MATERIAL_DESTINATION_ROLLBACK";
        {
            std::ofstream previous(output, std::ios::binary);
            previous << sentinel;
        }
        exporter.afterObjects = [&data]() {
            data.materials.front().m_diffuseColorFactor += 0.125;
        };
        const bool lateMutationRejected = !exportFile(binary, data);
        exporter.afterObjects = {};
        data.materials.front().m_diffuseColorFactor = sourceFactor;
        std::ifstream previous(output, std::ios::binary);
        const std::string retained{
            std::istreambuf_iterator<char>(previous),
            std::istreambuf_iterator<char>()};
        previous.close();
        if (!lateMutationRejected || retained != sentinel)
            return fail("late MATERIAL mutation did not roll back the destination");
        if (!exportFile(binary, data) || !verifyReadback(binary))
            return fail("corrected MATERIAL output did not retry after rollback");
    }

    dx_data withoutExtensionDictionary;
    MutationExporter noExtensionDictionaryExporter;
    if (!makeData(withoutExtensionDictionary, -1, 16u, false))
        return fail("generated MATERIAL without an extension dictionary did not initialize");
    const auto exportWithoutExtensionDictionary = [&](bool binary) {
        return noExtensionDictionaryExporter.fileExport(
            output.string(), DRW::AC1024, binary, &withoutExtensionDictionary,
            false, true, dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible,
            dx_dwgReadCompletenessPolicy::AllowPartial);
    };
    for (const bool binary : {false, true}) {
        if (!exportWithoutExtensionDictionary(binary)
            || !verifyReadback(binary, false))
            return fail("DWG xdictionary omission flag was not normalized through DXF link semantics");
    }
    std::cout << "AC1024 MATERIAL graph: parser refusal, exact ASCII/Binary output/readback, rollback/retry PASS\n";
    return true;
}
}
