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
bool verify3DLine(const std::string& path) {
    dx_data data;
    dx_iface iface;
    if (!iface.fileImport(path, &data, false))
        return fail("could not read 3DLINE control");
    if (data.mBlock->ent.size() != 1)
        return fail("read-back 3DLINE entity count is not one");
    auto* line = dynamic_cast<DRW_3DLine*>(data.mBlock->ent.front());
    if (line == nullptr || line->eType != DRW::THREEDLINE)
        return fail("read-back entity did not retain its 3DLINE subtype");
    if (line->basePoint.x != 1.25 || line->basePoint.y != -2.5
        || line->basePoint.z != 3.75 || line->secPoint.x != -4.5
        || line->secPoint.y != 5.25 || line->secPoint.z != -6.75
        || line->thickness != 2.5 || line->extPoint.x != 0.0
        || line->extPoint.y != 1.0 || line->extPoint.z != 0.0)
        return fail("read-back 3DLINE fields changed");
    return true;
}

bool generateMaintenanceHeader(const std::string& path, bool binary) {
    // From-scratch wire control: bypass the HEADER parser/writer so a paired
    // bug cannot turn the large source value into a self-consistent zero.
    std::ofstream output(path, std::ios::binary);
    if (!output)
        return fail("could not create maintenance-header control");
    std::unique_ptr<dxfWriter> writer;
    if (binary) {
        output.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
        writer = std::make_unique<dxfWriterBinary>(&output);
    } else {
        writer = std::make_unique<dxfWriterAscii>(&output);
    }
    writer->setVersion("AC1032", true);
    writer->writeString(0, "SECTION");
    writer->writeString(2, "HEADER");
    writer->writeString(9, "$ACADVER");
    writer->writeString(1, "AC1032");
    writer->writeString(9, "$ACADMAINTVER");
    writer->writeInt32(90, 70001);
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "ENTITIES");
    writer->writeString(0, "LINE");
    writer->writeString(5, "A0");
    writer->writeString(100, "AcDbEntity");
    writer->writeString(8, "0");
    writer->writeString(100, "AcDbLine");
    writer->writeDouble(10, 1.25);
    writer->writeDouble(20, -2.5);
    writer->writeDouble(30, 3.75);
    writer->writeDouble(11, -4.5);
    writer->writeDouble(21, 5.25);
    writer->writeDouble(31, -6.75);
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return !writer->hasWriteError() && output.good();
}

bool verifyMaintenanceHeader(const std::string& path) {
    dx_data data;
    dx_iface iface;
    if (!iface.fileImport(path, &data, false))
        return fail("could not read maintenance-header control");
    const auto found = data.headerC.vars.find("$ACADMAINTVER");
    if (found == data.headerC.vars.end() || found->second == nullptr
        || found->second->type() != DRW_Variant::INTEGER
        || found->second->code() != 90 || found->second->i_val() != 70001
        || data.sourceVersion != DRW::AC1032)
        return fail("AC1032 maintenance integer or declared version changed");
    if (data.mBlock->ent.size() != 1)
        return fail("maintenance-header LINE count changed");
    const auto* line = dynamic_cast<const DRW_Line*>(data.mBlock->ent.front());
    if (line == nullptr || line->basePoint.x != 1.25
        || line->basePoint.y != -2.5 || line->basePoint.z != 3.75
        || line->secPoint.x != -4.5 || line->secPoint.y != 5.25
        || line->secPoint.z != -6.75)
        return fail("maintenance-header LINE coordinates changed");
    return true;
}

bool rejectMaintenanceDowngrade(const std::string& path) {
    dx_data data;
    dx_iface iface;
    data.headerC.addInt("$ACADMAINTVER", 70001, 90);
    if (iface.fileExport(path, DRW::AC1027, false, &data, false)
        || std::filesystem::exists(path))
        return fail("unrepresentable maintenance downgrade published output");
    return true;
}

bool reject3DLineBeforeAC1015(const std::string& path) {
    dx_data data;
    dx_iface iface;
    iface.cData = &data;
    iface.currentBlock = data.mBlock;

    DRW_3DLine line;
    line.basePoint = DRW_Coord(1.0, 2.0, 3.0);
    line.secPoint = DRW_Coord(4.0, 5.0, 6.0);
    iface.add3DLine(line);

    if (iface.fileExport(path, DRW::AC1014, false, &data, false))
        return fail("3DLINE export unexpectedly accepted target AC1014");
    std::ifstream output(path, std::ios::binary);
    if (output.good())
        return fail("unsupported AC1014 3DLINE export published a file");
    return true;
}

bool dynamicBlockPurgePreventerOutputProfile() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto populate = [](dx_data& data, dx_iface& iface,
                             std::uint16_t flag,
                             std::uint32_t blockHandle) {
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        iface.cData = &data;
        DRW_Block_Record block;
        block.handle = blockHandle;
        block.name = "PURGE_PROFILE_BLOCK";
        block.xDictHandle = blockHandle + 1u;
        data.blockRecords.push_back(block);
        dx_ifaceBlock* definition = new dx_ifaceBlock();
        definition->name = block.name;
        definition->parentHandle = blockHandle;
        data.blocks.push_back(definition);

        DRW_Dictionary dictionary;
        dictionary.handle = blockHandle + 1u;
        dictionary.parentHandle = blockHandle;
        dictionary.hardOwner = 1;
        dictionary.cloning = 1;
        const std::uint32_t objectHandle = blockHandle + 2u;
        dictionary.m_entries.push_back(
            {"AcDbDynamicBlockRoundTripPurgePreventer", objectHandle});
        data.dictionaries.push_back(dictionary);

        DRW_DynamicBlockObject object(
            "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION");
        object.handle = objectHandle;
        object.parentHandle = dictionary.handle;
        object.reactorHandles.push_back(dictionary.handle);
        object.m_purgeFlag = flag;
        object.m_purgeBlockHandle = blockHandle;
        object.m_bodyFullyDecoded = true;
        iface.addDynamicBlockObject(object);
        return !data.dynamicBlockCaptureFailed
            && data.dynamicBlockObjects.size() == 1u;
    };

    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-purge-preventer-" + encoding + "-"
               + std::to_string(nonce) + ".dxf");
        dx_data data;
        dx_iface iface;
        if (!populate(data, iface, 1u, 0xE700u))
            return fail("PurgePreventer input was not retained by the adapter");
        if (!iface.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("closed PurgePreventer profile did not export: "
                + iface.extensionGraphFailureDetail());
        }

        std::vector<std::pair<int, std::string>> wireGroups;
        const bool exactWire = readDxfDynamicBlockPurgeWireGroups(
            output, binary, wireGroups)
            && wireGroups == std::vector<std::pair<int, std::string>>{
                {5, "59138"}, {102, "{ACAD_REACTORS"}, {330, "59137"},
                {102, "}"}, {330, "59137"},
                {100, "AcDbDynamicBlockPurgePreventer"}, {70, "1"}};

        dx_data readback;
        dx_iface rereader;
        const bool imported = rereader.fileImport(
            output.string(), &readback, false);
        const auto importedDictionary = std::find_if(
            readback.dictionaries.begin(), readback.dictionaries.end(),
            [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == 0xE701u;
            });
        const auto importedBlock = std::find_if(
            readback.blockRecords.begin(), readback.blockRecords.end(),
            [](const DRW_Block_Record& block) {
                return block.name == "PURGE_PROFILE_BLOCK";
            });
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        if (!exactWire)
            return fail("PurgePreventer exact output field sequence changed on "
                        + encoding + " encoding");
        if (!imported || readback.dynamicBlockObjects.size() != 1u
            || readback.dynamicBlockObjects.front().handle != 0xE702u
            || readback.dynamicBlockObjects.front().parentHandle != 0xE701u
            || readback.dynamicBlockObjects.front().m_purgeFlag != 1u
            || !readback.dynamicBlockObjects.front().m_bodyFullyDecoded
            || importedDictionary == readback.dictionaries.end()
            || importedBlock == readback.blockRecords.end()
            || importedDictionary->parentHandle != importedBlock->handle
            || importedDictionary->m_entries.size() != 1u
            || importedDictionary->m_entries.front().m_name
                != "AcDbDynamicBlockRoundTripPurgePreventer"
            || importedDictionary->m_entries.front().m_handle != 0xE702u
            || importedBlock->xDictHandle != 0xE701u
            || std::count_if(readback.dxfClasses.begin(),
                readback.dxfClasses.end(), [](const DRW_Class& cls) {
                    return cls.recName
                        == "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION"
                        && cls.instanceCount == 1;
                }) != 1) {
            return fail("PurgePreventer fields, identity, owner/reactor, "
                        "dictionary edge or CLASS changed on " + encoding
                        + " output/readback (imported="
                        + (imported ? "true" : "false") + ", dynamic="
                        + std::to_string(readback.dynamicBlockObjects.size())
                        + ", dictionaries="
                        + std::to_string(readback.dictionaries.size())
                        + ", blocks="
                        + std::to_string(readback.blockRecords.size()) + ")");
        }
    }

    dx_data incompleteGraph;
    dx_iface incompleteGraphIface;
    if (!populate(incompleteGraph, incompleteGraphIface, 1u, 0xE708u))
        return fail("could not construct incomplete mixed-key profile");
    incompleteGraph.dictionaries.front().m_entries.push_back(
        {"ACAD_ENHANCEDBLOCK", 0xE711u});
    const std::filesystem::path incompleteGraphPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-purge-preventer-incomplete-"
           + std::to_string(nonce) + ".dxf");
    const bool incompleteGraphRefused = !incompleteGraphIface.fileExport(
        incompleteGraphPath.string(), DRW::AC1024, false,
        &incompleteGraph, false)
        && !std::filesystem::exists(incompleteGraphPath);
    std::error_code ignored;
    std::filesystem::remove(incompleteGraphPath, ignored);
    if (!incompleteGraphRefused)
        return fail("mixed-key owner dictionary was emitted without its child graph");

    dx_data oldVersion;
    dx_iface oldVersionIface;
    if (!populate(oldVersion, oldVersionIface, 1u, 0xE718u))
        return fail("could not construct old-version profile control");
    const std::filesystem::path oldVersionPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-purge-preventer-old-version-"
           + std::to_string(nonce) + ".dxf");
    const bool oldVersionRefused = !oldVersionIface.fileExport(
        oldVersionPath.string(), DRW::AC1021, false, &oldVersion, false)
        && !std::filesystem::exists(oldVersionPath);
    std::filesystem::remove(oldVersionPath, ignored);
    if (!oldVersionRefused)
        return fail("PurgePreventer profile was emitted before AC1024 evidence");

    dx_data invalid;
    dx_iface invalidIface;
    if (!populate(invalid, invalidIface, 32768u, 0xE710u))
        return fail("invalid PurgePreventer control was not retained");
    const std::filesystem::path sentinelPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-purge-preventer-sentinel-"
           + std::to_string(nonce) + ".dxf");
    const std::string sentinel = "existing destination survives\n";
    { std::ofstream existing(sentinelPath, std::ios::binary); existing << sentinel; }
    if (invalidIface.fileExport(sentinelPath.string(), DRW::AC1024, false,
                                &invalid, false)) {
        std::error_code ignored;
        std::filesystem::remove(sentinelPath, ignored);
        return fail("out-of-range PurgePreventer flag was accepted");
    }
    std::ifstream sentinelInput(sentinelPath, std::ios::binary);
    const std::string preserved{
        std::istreambuf_iterator<char>(sentinelInput),
        std::istreambuf_iterator<char>()};
    std::filesystem::remove(sentinelPath, ignored);
    if (preserved != sentinel)
        return fail("invalid PurgePreventer replaced the destination");

    invalid.dynamicBlockObjects.front().m_purgeFlag = 2u;
    const std::filesystem::path retryPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-purge-preventer-retry-"
           + std::to_string(nonce) + ".dxf");
    dx_data retryReadback;
    dx_iface retryReader;
    if (!invalidIface.fileExport(retryPath.string(), DRW::AC1024, false,
                                 &invalid, false)
        || !retryReader.fileImport(retryPath.string(), &retryReadback, false)
        || retryReadback.dynamicBlockObjects.size() != 1u
        || retryReadback.dynamicBlockObjects.front().m_purgeFlag != 2u) {
        std::filesystem::remove(retryPath, ignored);
        return fail("corrected PurgePreventer failed same-adapter retry");
    }
    std::filesystem::remove(retryPath, ignored);

    dx_data unsupported;
    dx_iface unsupportedIface;
    unsupportedIface.cData = &unsupported;
    DRW_DynamicBlockObject other("BLOCKVISIBILITYPARAMETER");
    other.handle = 0xE720u;
    unsupportedIface.addDynamicBlockObject(other);
    const std::filesystem::path unsupportedPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-block-unsupported-"
           + std::to_string(nonce) + ".dxf");
    const bool unsupportedRejected = !unsupportedIface.fileExport(
        unsupportedPath.string(), DRW::AC1024, false, &unsupported, false)
        && !std::filesystem::exists(unsupportedPath);
    std::filesystem::remove(unsupportedPath, ignored);
    if (!unsupportedRejected)
        return fail("unqualified dynamic-block subclass bypassed refusal");
    return true;
}

bool dynamicBlockGripLocationOutputProfile() {
    struct GripValueProfile {
        std::int16_t valueCode;
        bool hasValueDouble;
        double valueDouble;
        std::int32_t gripType;
        const char* expression;
    };
    const std::array<GripValueProfile, 3> profiles{{
        {40, true, 0.0, 16, "UpdatedX"},
        {-9999, false, 0.0, 1, "UpdatedEndX"},
        {40, true, -2.0, 227, "UpdatedEndY"}}};
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto populate = [](dx_data& data, dx_iface& iface,
                             const GripValueProfile& profile) {
        iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        constexpr std::uint32_t blockHandle = 0xE600u;
        constexpr std::uint32_t dictionaryHandle = 0xE601u;
        constexpr std::uint32_t graphHandle = 0xE602u;
        constexpr std::uint32_t gripHandle = 0xE603u;

        DRW_Block_Record block;
        block.handle = blockHandle;
        block.name = "GRIP_PROFILE_BLOCK";
        block.xDictHandle = dictionaryHandle;
        data.blockRecords.push_back(block);
        dx_ifaceBlock* definition = new dx_ifaceBlock();
        definition->name = block.name;
        definition->parentHandle = blockHandle;
        data.blocks.push_back(definition);

        DRW_Dictionary dictionary;
        dictionary.handle = dictionaryHandle;
        dictionary.parentHandle = blockHandle;
        dictionary.hardOwner = 1;
        dictionary.cloning = 1;
        dictionary.m_entries.push_back(
            {"ACAD_ENHANCEDBLOCK", graphHandle});
        data.dictionaries.push_back(dictionary);

        DRW_EvaluationGraph graph;
        graph.handle = graphHandle;
        graph.parentHandle = dictionaryHandle;
        DRW_EvaluationGraphNode node;
        node.m_index = 0;
        node.m_flags = 32;
        node.m_nextNodeIndex = 18;
        node.m_expressionHandle = gripHandle;
        graph.m_nodes.push_back(node);
        iface.addEvaluationGraph(graph);

        DRW_DynamicBlockObject grip("BLOCKGRIPLOCATIONCOMPONENT");
        grip.handle = gripHandle;
        grip.parentHandle = graphHandle;
        grip.m_parentId = std::numeric_limits<std::uint32_t>::max();
        grip.m_nodeId = 18u;
        grip.m_major = 29u;
        grip.m_minor = 2u;
        grip.m_valueCode = profile.valueCode;
        grip.m_valueDouble = profile.valueDouble;
        grip.m_hasValueDouble = profile.hasValueDouble;
        grip.m_evalExprParsed = true;
        grip.m_gripType = profile.gripType;
        grip.m_gripExpr = profile.expression;
        grip.m_bodyFullyDecoded = true;
        iface.addDynamicBlockObject(grip);
        return !data.dynamicBlockCaptureFailed
            && !data.evaluationGraphCaptureFailed
            && data.dynamicBlockObjects.size() == 1u
            && data.evaluationGraphs.size() == 1u;
    };

    for (const GripValueProfile& profile : profiles) {
      for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-grip-location-" + encoding + "-"
               + std::to_string(nonce) + ".dxf");
        dx_data data;
        dx_iface iface;
        if (!populate(data, iface, profile))
            return fail("GripLocation input graph was not retained");
        if (!iface.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("closed GripLocation profile did not export: "
                + iface.extensionGraphFailureDetail());
        }

        std::vector<std::pair<int, std::string>> wireGroups;
        std::vector<std::pair<int, std::string>> expectedWire{
            {100, "AcDbEvalExpr"}, {90, "18"}, {98, "33"}, {99, "29"}};
        if (profile.hasValueDouble) {
            expectedWire.emplace_back(1, "");
            expectedWire.emplace_back(70,
                                      std::to_string(profile.valueCode));
            std::ostringstream value;
            value << std::fixed << std::setprecision(6)
                  << profile.valueDouble;
            expectedWire.emplace_back(40, value.str());
        }
        expectedWire.emplace_back(100, "AcDbBlockGripExpr");
        expectedWire.emplace_back(91, std::to_string(profile.gripType));
        expectedWire.emplace_back(300, profile.expression);
        const bool exactWire = readDxfDynamicBlockGripWireGroups(
            output, binary, wireGroups) && wireGroups == expectedWire;
        dx_data readback;
        dx_iface rereader;
        const bool imported = rereader.fileImport(
            output.string(), &readback, false);
        const auto importedDictionary = std::find_if(
            readback.dictionaries.begin(), readback.dictionaries.end(),
            [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == 0xE601u;
            });
        const auto importedBlock = std::find_if(
            readback.blockRecords.begin(), readback.blockRecords.end(),
            [](const DRW_Block_Record& block) {
                return block.name == "GRIP_PROFILE_BLOCK";
            });
        if (!exactWire) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("GripLocation exact output field sequence changed on "
                        + encoding + " encoding");
        }
        if (!imported || readback.dynamicBlockObjects.size() != 1u
            || readback.evaluationGraphs.size() != 1u
            || readback.dynamicBlockObjects.front().handle != 0xE603u
            || readback.dynamicBlockObjects.front().parentHandle != 0xE602u
            || !readback.dynamicBlockObjects.front().m_bodyFullyDecoded
            || !readback.dynamicBlockObjects.front().m_evalExprParsed
            || readback.dynamicBlockObjects.front().m_nodeId != 18u
            || readback.dynamicBlockObjects.front().m_major != 33u
            || readback.dynamicBlockObjects.front().m_minor != 29u
            || readback.dynamicBlockObjects.front().m_parentId
                != std::numeric_limits<std::uint32_t>::max()
            || readback.dynamicBlockObjects.front().m_valueCode
                != profile.valueCode
            || readback.dynamicBlockObjects.front().m_hasValueDouble
                != profile.hasValueDouble
            || readback.dynamicBlockObjects.front().m_valueDouble
                != profile.valueDouble
            || readback.dynamicBlockObjects.front().m_gripType
                != profile.gripType
            || readback.dynamicBlockObjects.front().m_gripExpr
                != profile.expression
            || readback.evaluationGraphs.front().handle != 0xE602u
            || readback.evaluationGraphs.front().parentHandle != 0xE601u
            || readback.evaluationGraphs.front().m_nodes.size() != 1u
            || readback.evaluationGraphs.front().m_nodes.front()
                    .m_expressionHandle != 0xE603u
            || readback.evaluationGraphs.front().m_nodes.front()
                    .m_nextNodeIndex != 18
            || importedDictionary == readback.dictionaries.end()
            || importedDictionary->m_entries.size() != 1u
            || importedDictionary->m_entries.front().m_name
                != "ACAD_ENHANCEDBLOCK"
            || importedDictionary->m_entries.front().m_handle != 0xE602u
            || importedBlock == readback.blockRecords.end()
            || importedBlock->xDictHandle != 0xE601u
            || std::count_if(readback.dxfClasses.begin(),
                readback.dxfClasses.end(), [](const DRW_Class& cls) {
                    return cls.recName == "BLOCKGRIPLOCATIONCOMPONENT"
                        && cls.instanceCount == 1;
                }) != 1) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("GripLocation fields, graph, owner, or CLASS changed "
                        "on " + encoding + " output/readback");
        }
        if (!binary) {
            const std::filesystem::path alteredPath =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-dynamic-grip-location-version-"
                   + std::to_string(nonce) + ".dxf");
            std::ifstream input(output, std::ios::binary);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(input, line))
                lines.push_back(line);
            bool inGripObject = false;
            bool changedVersion = false;
            for (std::size_t index = 0; index + 1u < lines.size();
                 index += 2u) {
                int code = -1;
                try {
                    code = std::stoi(lines[index]);
                } catch (...) {
                    break;
                }
                if (code == 0) {
                    inGripObject = lines[index + 1u]
                        == "BLOCKGRIPLOCATIONCOMPONENT";
                } else if (inGripObject && code == 98) {
                    lines[index + 1u] = "34";
                    changedVersion = true;
                    break;
                }
            }
            bool wroteAltered = false;
            if (changedVersion) {
                std::ofstream altered(alteredPath, std::ios::binary);
                if (altered) {
                    for (const std::string& value : lines)
                        altered << value << '\n';
                    wroteAltered = static_cast<bool>(altered);
                }
            }
            dx_data alteredReadback;
            dx_iface alteredReader;
            const bool alteredImported = wroteAltered
                && alteredReader.fileImport(alteredPath.string(),
                                            &alteredReadback, false);
            std::error_code ignored;
            std::filesystem::remove(alteredPath, ignored);
            if (!alteredImported
                || alteredReadback.dynamicBlockObjects.size() != 1u
                || alteredReadback.dynamicBlockObjects.front()
                       .m_bodyFullyDecoded) {
                std::filesystem::remove(output, ignored);
                return fail("unsupported EvalExpr DXF version pair was "
                            "admitted as a complete GripLocation body");
            }
        }
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
      }
    }

    dx_data retry;
    dx_iface retryIface;
    if (!populate(retry, retryIface, profiles.front()))
        return fail("could not construct GripLocation retry input");
    retry.dynamicBlockObjects.front().m_nodeId = 19u;
    const std::filesystem::path sentinelPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-grip-location-sentinel-"
           + std::to_string(nonce) + ".dxf");
    const std::string sentinel = "existing destination survives\n";
    { std::ofstream existing(sentinelPath, std::ios::binary); existing << sentinel; }
    retry.dynamicBlockObjects.front().m_major = 33u;
    retry.dynamicBlockObjects.front().m_minor = 29u;
    if (retryIface.fileExport(sentinelPath.string(), DRW::AC1024, false,
                              &retry, false)) {
        std::error_code ignored;
        std::filesystem::remove(sentinelPath, ignored);
        return fail("unsupported source EvalExpr version pair was emitted");
    }
    {
        std::ifstream sentinelInput(sentinelPath, std::ios::binary);
        const std::string preserved{
            std::istreambuf_iterator<char>(sentinelInput),
            std::istreambuf_iterator<char>()};
        if (preserved != sentinel) {
            std::error_code ignored;
            std::filesystem::remove(sentinelPath, ignored);
            return fail("unsupported EvalExpr version pair replaced the destination");
        }
    }
    retry.dynamicBlockObjects.front().m_major = 29u;
    retry.dynamicBlockObjects.front().m_minor = 2u;
    if (retryIface.fileExport(sentinelPath.string(), DRW::AC1024, false,
                              &retry, false)) {
        std::error_code ignored;
        std::filesystem::remove(sentinelPath, ignored);
        return fail("node ID mismatch bypassed GripLocation graph validation");
    }
    std::ifstream sentinelInput(sentinelPath, std::ios::binary);
    const std::string preserved{
        std::istreambuf_iterator<char>(sentinelInput),
        std::istreambuf_iterator<char>()};
    if (preserved != sentinel) {
        std::error_code ignored;
        std::filesystem::remove(sentinelPath, ignored);
        return fail("invalid GripLocation replaced the destination");
    }
    retry.dynamicBlockObjects.front().m_nodeId = 18u;
    dx_data retryReadback;
    dx_iface retryReader;
    if (!retryIface.fileExport(sentinelPath.string(), DRW::AC1024, false,
                               &retry, false)
        || !retryReader.fileImport(sentinelPath.string(), &retryReadback, false)
        || retryReadback.dynamicBlockObjects.size() != 1u
        || retryReadback.dynamicBlockObjects.front().m_nodeId != 18u) {
        std::error_code ignored;
        std::filesystem::remove(sentinelPath, ignored);
        return fail("corrected GripLocation failed same-adapter retry");
    }
    std::error_code ignored;
    std::filesystem::remove(sentinelPath, ignored);

    dx_data valueRetry;
    dx_iface valueRetryIface;
    if (!populate(valueRetry, valueRetryIface, profiles.front()))
        return fail("could not construct GripLocation value retry input");
    DRW_DynamicBlockObject& valueObject =
        valueRetry.dynamicBlockObjects.front();
    valueObject.m_hasValueDouble = false;
    const std::filesystem::path valueSentinelPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-grip-location-value-sentinel-"
           + std::to_string(nonce) + ".dxf");
    {
        std::ofstream existing(valueSentinelPath, std::ios::binary);
        existing << sentinel;
    }
    if (valueRetryIface.fileExport(valueSentinelPath.string(), DRW::AC1024,
                                   false, &valueRetry, false)) {
        std::filesystem::remove(valueSentinelPath, ignored);
        return fail("code-40 GripLocation without a double was accepted");
    }
    {
        std::ifstream preservedInput(valueSentinelPath, std::ios::binary);
        const std::string preserved{
            std::istreambuf_iterator<char>(preservedInput),
            std::istreambuf_iterator<char>()};
        if (preserved != sentinel) {
            std::filesystem::remove(valueSentinelPath, ignored);
            return fail("invalid GripLocation value replaced the destination");
        }
    }
    valueObject.m_valueCode = profiles[1].valueCode;
    valueObject.m_hasValueDouble = profiles[1].hasValueDouble;
    valueObject.m_valueDouble = profiles[1].valueDouble;
    valueObject.m_gripType = profiles[1].gripType;
    valueObject.m_gripExpr = profiles[1].expression;
    dx_data valueRetryReadback;
    dx_iface valueRetryReader;
    if (!valueRetryIface.fileExport(valueSentinelPath.string(), DRW::AC1024,
                                    false, &valueRetry, false)
        || !valueRetryReader.fileImport(valueSentinelPath.string(),
                                        &valueRetryReadback, false)
        || valueRetryReadback.dynamicBlockObjects.size() != 1u
        || valueRetryReadback.dynamicBlockObjects.front().m_valueCode
            != profiles[1].valueCode
        || valueRetryReadback.dynamicBlockObjects.front().m_hasValueDouble
        || valueRetryReadback.dynamicBlockObjects.front().m_gripType
            != profiles[1].gripType
        || valueRetryReadback.dynamicBlockObjects.front().m_gripExpr
            != profiles[1].expression) {
        std::filesystem::remove(valueSentinelPath, ignored);
        return fail("corrected no-value GripLocation failed same-adapter retry");
    }
    std::filesystem::remove(valueSentinelPath, ignored);
    return true;
}

bool readDxfDynamicBlockVisibilityGripWireGroups(
        const std::filesystem::path& path, bool binary,
        std::vector<std::pair<int, std::string>>& groups) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    bool inObject = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (inObject)
                return !groups.empty() && !stream.bad();
            inObject = reader->getString() == "BLOCKVISIBILITYGRIP";
            continue;
        }
        if (!inObject || code == 5 || code == 330)
            continue;
        switch (code) {
        case 100:
        case 300:
            groups.emplace_back(code, reader->getString());
            break;
        case 90:
        case 98:
        case 99:
        case 1071:
        case 91:
        case 92:
        case 280:
        case 93:
            groups.emplace_back(code, std::to_string(reader->getInt32()));
            break;
        case 1010:
        case 1020:
        case 1030:
            groups.emplace_back(code, std::to_string(reader->getDouble()));
            break;
        default:
            return false;
        }
    }
    return inObject && !groups.empty() && !stream.bad();
}

bool readDxfDynamicBlockOrientedGripWireGroups(
        const std::filesystem::path& path, bool binary,
        const std::string& recordName,
        std::vector<std::pair<int, std::string>>& groups) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    bool inObject = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (inObject)
                return !groups.empty() && !stream.bad();
            inObject = reader->getString() == recordName;
            continue;
        }
        if (!inObject || code == 5 || code == 330)
            continue;
        switch (code) {
        case 100:
        case 300:
            groups.emplace_back(code, reader->getString());
            break;
        case 90:
        case 98:
        case 99:
        case 1071:
        case 91:
        case 92:
        case 280:
        case 93:
            groups.emplace_back(code, std::to_string(reader->getInt32()));
            break;
        case 1010:
        case 1020:
        case 1030:
        case 140:
        case 141:
        case 142:
            groups.emplace_back(code, std::to_string(reader->getDouble()));
            break;
        default:
            return false;
        }
    }
    return inObject && !groups.empty() && !stream.bad();
}

bool dynamicBlockVisibilityGripRecordOutputProfile() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    class RecordAuthor final : public dx_iface {
    public:
        RecordAuthor() : object("BLOCKVISIBILITYGRIP") {}

        void writeHeader(DRW_Header& header) override {
            header.vars.clear();
        }

        void writeObjects() override {
            wrote = dxfW != nullptr
                && dxfW->writeDynamicBlockObject(&object);
        }

        DRW_DynamicBlockObject object;
        bool wrote{false};
    };
    const auto populate = [](RecordAuthor& author, dx_data& data) {
        author.cData = &data;
        author.object.handle = 0xE803u;
        author.object.parentHandle = 0xE802u;
        author.object.m_kind = DRW_DynamicBlockObject::Kind::Grip;
        author.object.m_bodyFullyDecoded = true;
        author.object.m_evalExprParsed = true;
        author.object.m_parentId = DRW::NoHandle;
        author.object.m_major = 29u;
        author.object.m_minor = 2u;
        author.object.m_valueCode = -9999;
        author.object.m_nodeId = 17u;
        author.object.m_elementParsed = true;
        author.object.m_elementName = "Grip";
        author.object.m_elementMajor = 29u;
        author.object.m_elementMinor = 2u;
        author.object.m_eed1071 = 0;
        author.object.m_gripValue91 = 18;
        author.object.m_gripValue92 = 19;
        author.object.m_gripLocation = DRW_Coord(0.0, 0.0, 0.0);
        author.object.m_gripValue280 = false;
        author.object.m_gripValue93 = -1;
    };
    const std::vector<std::pair<int, std::string>> expectedWire{
        {100, "AcDbEvalExpr"}, {90, "17"}, {98, "33"}, {99, "29"},
        {100, "AcDbBlockElement"}, {300, "Grip"}, {98, "33"},
        {99, "29"}, {1071, "0"}, {100, "AcDbBlockGrip"},
        {91, "18"}, {92, "19"}, {1010, "0.000000"},
        {1020, "0.000000"}, {1030, "0.000000"}, {280, "0"},
        {93, "-1"}, {100, "AcDbBlockVisibilityGrip"}};

    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-visibility-grip-" + encoding + "-"
               + std::to_string(nonce) + ".dxf");
        dx_data data;
        RecordAuthor author;
        populate(author, data);
        dxfRW writer(output.string().c_str());
        author.dxfW = &writer;
        if (!writer.write(&author, DRW::AC1024, binary) || !author.wrote) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("isolated BLOCKVISIBILITYGRIP record did not write: "
                        + encoding);
        }
        std::vector<std::pair<int, std::string>> wireGroups;
        dx_data readback;
        dx_iface rereader;
        const bool exactWire =
            readDxfDynamicBlockVisibilityGripWireGroups(
                output, binary, wireGroups)
            && wireGroups == expectedWire;
        const bool imported = rereader.fileImport(
            output.string(), &readback, false);
        bool malformedBodyRefused = true;
        if (!binary) {
            const std::filesystem::path alteredPath =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-dynamic-visibility-grip-altered-"
                   + std::to_string(nonce) + ".dxf");
            std::ifstream input(output, std::ios::binary);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(input, line))
                lines.push_back(line);
            bool inGripObject = false;
            bool changedCycling = false;
            for (std::size_t index = 0; index + 1u < lines.size();
                 index += 2u) {
                int code = -1;
                try {
                    code = std::stoi(lines[index]);
                } catch (...) {
                    break;
                }
                if (code == 0) {
                    inGripObject = lines[index + 1u]
                        == "BLOCKVISIBILITYGRIP";
                } else if (inGripObject && code == 280) {
                    lines[index + 1u] = "2";
                    changedCycling = true;
                    break;
                }
            }
            bool wroteAltered = false;
            if (changedCycling) {
                std::ofstream altered(alteredPath, std::ios::binary);
                if (altered) {
                    for (const std::string& value : lines)
                        altered << value << '\n';
                    wroteAltered = static_cast<bool>(altered);
                }
            }
            dx_data alteredReadback;
            dx_iface alteredReader;
            malformedBodyRefused = wroteAltered
                && alteredReader.fileImport(alteredPath.string(),
                                             &alteredReadback, false)
                && alteredReadback.dynamicBlockObjects.size() == 1u
                && !alteredReadback.dynamicBlockObjects.front()
                        .m_bodyFullyDecoded;
            std::error_code alteredIgnored;
            std::filesystem::remove(alteredPath, alteredIgnored);
        }
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        if (!exactWire || !imported || !malformedBodyRefused
            || readback.dynamicBlockObjects.size() != 1u) {
            return fail("BLOCKVISIBILITYGRIP exact " + encoding
                        + " output/readback body changed");
        }
        const DRW_DynamicBlockObject& result =
            readback.dynamicBlockObjects.front();
        if (result.m_kind != DRW_DynamicBlockObject::Kind::Grip
            || result.m_recordName != "BLOCKVISIBILITYGRIP"
            || result.handle != 0xE803u || result.parentHandle != 0xE802u
            || !result.m_bodyFullyDecoded || !result.m_evalExprParsed
            || result.m_nodeId != 17u || result.m_major != 33u
            || result.m_minor != 29u || result.m_valueCode != -9999
            || result.m_hasValueDouble || !result.m_elementParsed
            || result.m_elementName != "Grip"
            || result.m_elementMajor != 33u || result.m_elementMinor != 29u
            || result.m_eed1071 != 0 || result.m_gripValue91 != 18
            || result.m_gripValue92 != 19
            || result.m_gripLocation.x != 0.0
            || result.m_gripLocation.y != 0.0
            || result.m_gripLocation.z != 0.0
            || result.m_gripValue280 || result.m_gripValue93 != -1) {
            return fail("BLOCKVISIBILITYGRIP typed " + encoding
                        + " readback changed a source-bound field");
        }
    }

    const std::filesystem::path sentinelPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-visibility-grip-retry-"
           + std::to_string(nonce) + ".dxf");
    const std::string sentinel = "existing destination survives\n";
    { std::ofstream existing(sentinelPath, std::ios::binary); existing << sentinel; }
    dx_data data;
    RecordAuthor author;
    populate(author, data);
    dxfRW writer(sentinelPath.string().c_str());
    author.dxfW = &writer;
    author.object.m_gripHasOrientation = true;
    if (writer.write(&author, DRW::AC1024, false) || author.wrote) {
        std::error_code ignored;
        std::filesystem::remove(sentinelPath, ignored);
        return fail("unsupported BLOCKVISIBILITYGRIP orientation was emitted");
    }
    {
        std::ifstream existing(sentinelPath, std::ios::binary);
        const std::string preserved{
            std::istreambuf_iterator<char>(existing),
            std::istreambuf_iterator<char>()};
        if (preserved != sentinel) {
            std::error_code ignored;
            std::filesystem::remove(sentinelPath, ignored);
            return fail("invalid BLOCKVISIBILITYGRIP replaced destination");
        }
    }
    author.object.m_gripHasOrientation = false;
    if (!writer.write(&author, DRW::AC1024, false) || !author.wrote) {
        std::error_code ignored;
        std::filesystem::remove(sentinelPath, ignored);
        return fail("corrected BLOCKVISIBILITYGRIP failed same-writer retry");
    }
    // The signed field is not a fixed link value. Verify a distinct value
    // survives the public writer and reader in both output encodings.
    author.object.m_gripValue92 = 20;
    for (const bool binary : {false, true}) {
        if (!writer.write(&author, DRW::AC1024, binary) || !author.wrote) {
            std::error_code ignored;
            std::filesystem::remove(sentinelPath, ignored);
            return fail("changed BLOCKVISIBILITYGRIP signed field was not emitted");
        }
        dx_data changedReadback;
        dx_iface changedReader;
        if (!changedReader.fileImport(sentinelPath.string(), &changedReadback, false)
            || changedReadback.dynamicBlockObjects.size() != 1u
            || !changedReadback.dynamicBlockObjects.front().m_bodyFullyDecoded
            || changedReadback.dynamicBlockObjects.front().m_gripValue92 != 20) {
            std::error_code ignored;
            std::filesystem::remove(sentinelPath, ignored);
            return fail("changed BLOCKVISIBILITYGRIP signed field did not read back");
        }
    }
    author.object.m_gripValue92 = 19;
    std::error_code ignored;
    std::filesystem::remove(sentinelPath, ignored);

    dx_data incompleteGraph;
    incompleteGraph.sourceFormat = dx_source_format::DWG;
    incompleteGraph.sourceVersion = DRW::AC1024;
    dx_iface graphWriter;
    graphWriter.cData = &incompleteGraph;
    graphWriter.currentBlock = incompleteGraph.mBlock;
    graphWriter.addDynamicBlockObject(author.object);
    const std::filesystem::path incompleteGraphPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-visibility-grip-incomplete-graph-"
           + std::to_string(nonce) + ".dxf");
    const bool incompleteGraphRefused = !graphWriter.fileExport(
        incompleteGraphPath.string(), DRW::AC1024, false,
        &incompleteGraph, false)
        && !std::filesystem::exists(incompleteGraphPath);
    std::filesystem::remove(incompleteGraphPath, ignored);
    if (!incompleteGraphRefused)
        return fail("BLOCKVISIBILITYGRIP record bypassed owner-graph refusal");
    return true;
}

bool dynamicBlockOrientedGripRecordOutputProfiles(
        const std::filesystem::path& sourcePath = {}) {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    class RecordAuthor final : public dx_iface {
    public:
        explicit RecordAuthor(const DRW_DynamicBlockObject& source)
            : object(source) {}

        void writeHeader(DRW_Header& header) override {
            header.vars.clear();
        }

        void writeObjects() override {
            wrote = dxfW != nullptr
                && dxfW->writeDynamicBlockObject(&object);
        }

        DRW_DynamicBlockObject object;
        bool wrote{false};
    };

    const auto makeProfile = [](const std::string& recordName,
                                std::uint32_t handle,
                                std::uint32_t nodeId,
                                const std::string& elementName,
                                std::int32_t grip91,
                                std::int32_t grip92,
                                const DRW_Coord& location,
                                bool cycling,
                                const DRW_Coord& orientation,
                                std::int32_t combinedState) {
        DRW_DynamicBlockObject object(recordName);
        object.handle = handle;
        object.parentHandle = 0xE802u;
        object.m_kind = DRW_DynamicBlockObject::Kind::Grip;
        object.m_bodyFullyDecoded = true;
        object.m_evalExprParsed = true;
        object.m_parentId = std::numeric_limits<std::uint32_t>::max();
        object.m_major = 29u;
        object.m_minor = 2u;
        object.m_valueCode = -9999;
        object.m_nodeId = nodeId;
        object.m_elementParsed = true;
        object.m_elementName = elementName;
        object.m_elementMajor = 29u;
        object.m_elementMinor = 2u;
        object.m_gripValue91 = grip91;
        object.m_gripValue92 = grip92;
        object.m_gripLocation = location;
        object.m_gripValue280 = cycling;
        object.m_gripValue93 = -1;
        object.m_gripHasOrientation = true;
        object.m_gripOrientation = orientation;
        object.m_gripCombinedState = combinedState;
        return object;
    };

    std::vector<DRW_DynamicBlockObject> authoredProfiles;
    authoredProfiles.push_back(makeProfile(
        "BLOCKALIGNMENTGRIP", 0xE803u, 55u, "Grip", 56, 57,
        DRW_Coord(0.0, -1.77635683940025e-15, 0.0), true,
        DRW_Coord(15.0, 0.0, 0.0), 0));
    authoredProfiles.push_back(makeProfile(
        "BLOCKFLIPGRIP", 0xE804u, 27u, "Grip", 29, 30,
        DRW_Coord(15.0, -12.5, 0.0), false,
        DRW_Coord(0.0, 12.5, 0.0), 28));
    authoredProfiles.push_back(makeProfile(
        "BLOCKLINEARGRIP", 0xE805u, 223u, "End Grip", 224, 225,
        DRW_Coord(-1.245213028183116, -5.556481413226152, 0.0), true,
        DRW_Coord(0.0, 1.0, 0.0), 0));

    const auto expectedGroups = [](
            const DRW_DynamicBlockObject& object) {
        const bool alignment =
            object.m_recordName == "BLOCKALIGNMENTGRIP";
        const bool flip = object.m_recordName == "BLOCKFLIPGRIP";
        const std::string subclass = alignment
            ? "AcDbBlockAlignmentGrip"
            : flip ? "AcDbBlockFlipGrip" : "AcDbBlockLinearGrip";
        std::vector<std::pair<int, std::string>> groups{
            {100, "AcDbEvalExpr"},
            {90, std::to_string(object.m_nodeId)},
            {98, "33"}, {99, "29"},
            {100, "AcDbBlockElement"},
            {300, object.m_elementName}, {98, "33"}, {99, "29"},
            {1071, std::to_string(object.m_eed1071)},
            {100, "AcDbBlockGrip"},
            {91, std::to_string(object.m_gripValue91)},
            {92, std::to_string(object.m_gripValue92)},
            {1010, std::to_string(object.m_gripLocation.x)},
            {1020, std::to_string(object.m_gripLocation.y)},
            {1030, std::to_string(object.m_gripLocation.z)},
            {280, object.m_gripValue280 ? "1" : "0"},
            {93, std::to_string(object.m_gripValue93)},
            {100, subclass},
            {140, std::to_string(object.m_gripOrientation.x)},
            {141, std::to_string(object.m_gripOrientation.y)},
            {142, std::to_string(object.m_gripOrientation.z)}};
        if (flip)
            groups.emplace_back(93,
                std::to_string(object.m_gripCombinedState));
        return groups;
    };
    const auto closeDouble = [](double lhs, double rhs) {
        return std::abs(lhs - rhs)
            <= 1e-12 * std::max({1.0, std::abs(lhs), std::abs(rhs)});
    };
    const auto readbackMatches = [&closeDouble](
            const DRW_DynamicBlockObject& source,
            const dx_data& output) {
        if (output.dynamicBlockObjects.size() != 1u)
            return false;
        const DRW_DynamicBlockObject& result =
            output.dynamicBlockObjects.front();
        return result.m_recordName == source.m_recordName
            && result.m_kind == DRW_DynamicBlockObject::Kind::Grip
            && result.handle == source.handle
            && result.parentHandle == source.parentHandle
            && result.m_bodyFullyDecoded && result.m_evalExprParsed
            && result.m_parentId
                == std::numeric_limits<std::uint32_t>::max()
            && result.m_nodeId == source.m_nodeId
            && result.m_major == 33u && result.m_minor == 29u
            && result.m_valueCode == -9999 && !result.m_hasValueDouble
            && result.m_valueHandle == 0u && result.m_elementParsed
            && result.m_elementName == source.m_elementName
            && result.m_elementMajor == 33u
            && result.m_elementMinor == 29u
            && result.m_eed1071 == source.m_eed1071
            && result.m_gripValue91 == source.m_gripValue91
            && result.m_gripValue92 == source.m_gripValue92
            && closeDouble(result.m_gripLocation.x,
                           source.m_gripLocation.x)
            && closeDouble(result.m_gripLocation.y,
                           source.m_gripLocation.y)
            && closeDouble(result.m_gripLocation.z,
                           source.m_gripLocation.z)
            && result.m_gripValue280 == source.m_gripValue280
            && result.m_gripValue93 == source.m_gripValue93
            && result.m_gripHasOrientation
            && closeDouble(result.m_gripOrientation.x,
                           source.m_gripOrientation.x)
            && closeDouble(result.m_gripOrientation.y,
                           source.m_gripOrientation.y)
            && closeDouble(result.m_gripOrientation.z,
                           source.m_gripOrientation.z)
            && result.m_gripCombinedState
                == source.m_gripCombinedState;
    };

    const auto writeAndRead = [&](const DRW_DynamicBlockObject& object,
                                  bool binary, const std::string& suffix,
                                  bool testRetry) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-oriented-grip-" + suffix + "-"
               + encoding + "-" + std::to_string(nonce) + ".dxf");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        dx_data authorData;
        RecordAuthor author(object);
        author.cData = &authorData;
        dxfRW writer(outputPath.string().c_str());
        author.dxfW = &writer;
        const DRW_Coord originalOrientation =
            author.object.m_gripOrientation;
        const std::string sentinel = "preserve grip output on refusal\n";
        if (testRetry) {
            {
                std::ofstream existing(
                    outputPath, std::ios::binary | std::ios::trunc);
                if (!existing || !(existing << sentinel))
                    return fail("could not seed oriented-grip destination");
            }
            author.object.m_gripOrientation.x =
                std::numeric_limits<double>::quiet_NaN();
            if (writer.write(&author, DRW::AC1024, binary) || author.wrote)
                return fail("non-finite oriented-grip location was emitted");
            std::ifstream refused(outputPath, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(refused),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel)
                return fail("invalid oriented grip replaced destination");
            author.object.m_gripOrientation = originalOrientation;
        }
        if (!writer.write(&author, DRW::AC1024, binary) || !author.wrote)
            return fail("oriented-grip output failed: " + suffix + " "
                        + encoding);

        std::vector<std::pair<int, std::string>> wireGroups;
        if (!readDxfDynamicBlockOrientedGripWireGroups(
                outputPath, binary, object.m_recordName, wireGroups)
            || wireGroups != expectedGroups(object))
            return fail("oriented-grip exact wire sequence changed: "
                        + suffix + " " + encoding);
        dx_data readback;
        dx_iface rereader;
        if (!rereader.fileImport(outputPath.string(), &readback, false)
            || !readbackMatches(object, readback))
            return fail("oriented-grip typed readback changed source fields: "
                        + suffix + " " + encoding);
        return true;
    };

    for (std::size_t index = 0u; index < authoredProfiles.size(); ++index) {
        const std::string suffix = authoredProfiles[index].m_recordName;
        for (const bool binary : {false, true})
            if (!writeAndRead(authoredProfiles[index], binary, suffix, true))
                return false;
    }

    if (sourcePath.empty())
        return true;
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024)
        return fail("oriented-grip physical source is not AC1024 DWG");
    std::vector<DRW_DynamicBlockObject> physicalProfiles;
    std::map<std::string, std::size_t> counts;
    for (const DRW_DynamicBlockObject& object : source.dynamicBlockObjects) {
        if (object.m_recordName != "BLOCKALIGNMENTGRIP"
            && object.m_recordName != "BLOCKFLIPGRIP"
            && object.m_recordName != "BLOCKLINEARGRIP")
            continue;
        if (object.m_kind != DRW_DynamicBlockObject::Kind::Grip
            || !object.m_bodyFullyDecoded || !object.m_gripHasOrientation)
            return fail("physical oriented-grip profile is not fully typed");
        ++counts[object.m_recordName];
        physicalProfiles.push_back(object);
    }
    if (counts["BLOCKALIGNMENTGRIP"] != 2u
        || counts["BLOCKFLIPGRIP"] != 3u
        || counts["BLOCKLINEARGRIP"] != 4u
        || physicalProfiles.size() != 9u)
        return fail("physical source oriented-grip class counts changed");
    constexpr std::uint32_t witnessedLinearGripHandle = 0x1111u;
    const auto witnessedLinearGrip = std::find_if(
        physicalProfiles.begin(), physicalProfiles.end(),
        [](const DRW_DynamicBlockObject& object) {
            return object.handle == witnessedLinearGripHandle;
        });
    if (witnessedLinearGrip == physicalProfiles.end()
        || witnessedLinearGrip->m_recordName != "BLOCKLINEARGRIP"
        || !witnessedLinearGrip->m_evalExprParsed
        || witnessedLinearGrip->m_parentId
            != std::numeric_limits<std::uint32_t>::max())
        return fail("source-bound BLOCKLINEARGRIP EvalExpr sentinel changed");
    for (const DRW_DynamicBlockObject& object : physicalProfiles)
        for (const bool binary : {false, true})
            if (!writeAndRead(object, binary, object.m_recordName + "-"
                    + std::to_string(object.handle), false))
                return false;
    std::cerr << "Physical AC1024 oriented grips passed: 2 alignment, 3 flip, "
                 "and 4 linear source objects; exact DXF wire, fresh typed "
                 "readback, ASCII/Binary, plus authored refusal/retry.\n";
    return true;
}

bool readBlockRepresentationDataWireGroups(
        const std::filesystem::path& path, bool binary,
        std::vector<std::pair<int, std::string>>& groups) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    bool inObject = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (inObject)
                return !groups.empty() && !stream.bad();
            inObject = reader->getString()
                == "ACDB_BLOCKREPRESENTATION_DATA";
            continue;
        }
        if (!inObject || code == 5 || code == 330 || code == 102)
            continue;
        switch (code) {
        case 100:
            groups.emplace_back(code, reader->getString());
            break;
        case 70:
            groups.emplace_back(code, std::to_string(reader->getInt32()));
            break;
        case 340: {
            std::ostringstream value;
            value << std::uppercase << std::hex << reader->getHandleString();
            groups.emplace_back(code, value.str());
            break;
        }
        default:
            return false;
        }
    }
    return inObject && !groups.empty() && !stream.bad();
}

bool blockRepresentationDataOutputProfile() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    class RecordAuthor final : public dx_iface {
    public:
        void writeHeader(DRW_Header& header) override {
            header.vars.clear();
        }

        void writeObjects() override {
            wrote = dxfW != nullptr
                && dxfW->writeBlockRepresentationData(&object);
        }

        DRW_BlockRepresentationData object;
        bool wrote{false};
    };
    const auto populate = [](RecordAuthor& author) {
        author.object.handle = 0xE803u;
        author.object.parentHandle = 0xE802u;
        author.object.m_flag = 1u;
        author.object.m_blockHandle = 0xE804u;
        author.object.m_bodyFullyDecoded = true;
        author.object.reactorHandles = {0xE802u};
    };
    const std::vector<std::pair<int, std::string>> expectedWire{
        {100, "AcDbBlockRepresentationData"}, {70, "1"},
        {340, "E804"}};

    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-block-representation-data-" + encoding + "-"
               + std::to_string(nonce) + ".dxf");
        dx_data data;
        RecordAuthor author;
        author.cData = &data;
        populate(author);
        dxfRW writer(output.string().c_str());
        author.dxfW = &writer;
        const bool wrote = writer.write(&author, DRW::AC1024, binary)
            && author.wrote;
        std::vector<std::pair<int, std::string>> wireGroups;
        const bool exactWire = wrote
            && readBlockRepresentationDataWireGroups(
                output, binary, wireGroups)
            && wireGroups == expectedWire;
        dx_data readback;
        dx_iface rereader;
        const bool imported = exactWire
            && rereader.fileImport(output.string(), &readback, false);
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        if (!wrote)
            return fail("BLOCKREPRESENTATION_DATA " + encoding
                        + " serializer rejected the admitted profile");
        if (!exactWire)
            return fail("BLOCKREPRESENTATION_DATA exact " + encoding
                        + " wire groups changed");
        if (!imported || readback.blockRepresentationData.size() != 1u)
            return fail("BLOCKREPRESENTATION_DATA " + encoding
                        + " typed readback was missing or ambiguous (import="
                        + (imported ? "true" : "false") + ", callbacks="
                        + std::to_string(
                            readback.blockRepresentationData.size()) + ")");
        const DRW_BlockRepresentationData& result =
            readback.blockRepresentationData.front();
        if (result.handle != 0xE803u || result.parentHandle != 0xE802u
            || result.reactorHandles != std::vector<std::uint32_t>{0xE802u}
            || result.m_flag != 1u || result.m_blockHandle != 0xE804u
            || !result.bodyFullyDecoded())
            return fail("BLOCKREPRESENTATION_DATA typed " + encoding
                        + " readback changed an identity, role or body field");
    }

    const std::filesystem::path retryPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-block-representation-data-retry-"
           + std::to_string(nonce) + ".dxf");
    const std::string sentinel = "existing destination survives\n";
    {
        std::ofstream existing(retryPath, std::ios::binary);
        existing << sentinel;
    }
    dx_data data;
    RecordAuthor author;
    author.cData = &data;
    populate(author);
    dxfRW writer(retryPath.string().c_str());
    author.dxfW = &writer;
    author.object.m_bodyFullyDecoded = false;
    if (writer.write(&author, DRW::AC1024, false) || author.wrote) {
        std::error_code ignored;
        std::filesystem::remove(retryPath, ignored);
        return fail("incomplete BLOCKREPRESENTATION_DATA body was emitted");
    }
    {
        std::ifstream existing(retryPath, std::ios::binary);
        const std::string preserved{
            std::istreambuf_iterator<char>(existing),
            std::istreambuf_iterator<char>()};
        if (preserved != sentinel) {
            std::error_code ignored;
            std::filesystem::remove(retryPath, ignored);
            return fail("invalid BLOCKREPRESENTATION_DATA replaced destination");
        }
    }
    author.object.m_bodyFullyDecoded = true;
    if (!writer.write(&author, DRW::AC1024, false) || !author.wrote) {
        std::error_code ignored;
        std::filesystem::remove(retryPath, ignored);
        return fail("corrected BLOCKREPRESENTATION_DATA failed same-writer retry");
    }
    std::error_code ignored;
    std::filesystem::remove(retryPath, ignored);
    return true;
}

bool readDxfInsertBlockName(const std::filesystem::path& path, bool binary,
                            std::string& blockName) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    bool inInsert = false;
    bool foundName = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (inInsert)
                return foundName && !blockName.empty();
            inInsert = reader->getString() == "INSERT";
        } else if (inInsert && code == 2) {
            if (foundName)
                return false;
            blockName = reader->getString();
            foundName = true;
        }
    }
    return inInsert && foundName && !blockName.empty() && !stream.bad();
}

bool insertBlockRecordSourceHandleBinding() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    class RecordAuthor final : public dx_iface {
    public:
        RecordAuthor() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }

        void writeHeader(DRW_Header& header) override {
            header.vars.clear();
        }

        void writeBlockRecords() override {
            wroteBlockRecords = dxfW != nullptr
                && dxfW->writeBlockRecord("*U3")
                && dxfW->writeBlockRecord("*U6");
        }

        void writeBlocks() override {
            if (dxfW == nullptr)
                return;
            const auto writeEmptyBlock = [this](const char* name,
                                                 std::uint32_t sourceHandle) {
                DRW_Block block;
                block.name = name;
                block.handle = sourceHandle + 0x10u;
                block.parentHandle = sourceHandle;
                return dxfW->writeBlock(&block)
                    && dxfW->writeBlockEnd(nullptr);
            };
            wroteBlocks = writeEmptyBlock("*U3", 0xA001u)
                && writeEmptyBlock("*U6", 0xA002u);
        }

        void writeEntities() override {
            wroteInsert = dxfW != nullptr
                && dxfW->writeInsert(&insert);
        }

        bool finalizeDxfWrite() override {
            // This control isolates the libdxfrw writer's source-handle
            // binding contract; dx_iface's separate output profiles are not
            // part of this hand-authored minimal consumer.
            return true;
        }

        dx_data storage;
        DRW_Insert insert;
        bool wroteBlockRecords{false};
        bool wroteBlocks{false};
        bool wroteInsert{false};
    };

    const std::vector<DRW_Block_Record> sourceRecords = [] {
        DRW_Block_Record first;
        first.handle = 0xA001u;
        first.name = "*U3";
        DRW_Block_Record second;
        second.handle = 0xA002u;
        second.name = "*U6";
        return std::vector<DRW_Block_Record>{first, second};
    }();

    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-insert-source-block-record-" + encoding + "-"
               + std::to_string(nonce) + ".dxf");
        const std::string sentinel = "existing destination survives\n";
        {
            std::ofstream existing(output, std::ios::binary);
            existing << sentinel;
        }
        RecordAuthor author;
        author.insert.handle = 0xA020u;
        author.insert.parentHandle = 0u;
        author.insert.name = "*U";
        author.insert.blockRecH.ref = 0xA002u;
        dxfRW writer(output.string().c_str());
        author.dxfW = &writer;
        writer.setSourceBlockRecords(sourceRecords, true);

        author.insert.blockRecH.ref = 0xA003u;
        if (writer.write(&author, DRW::AC1024, binary) || author.wroteInsert) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("INSERT with an unresolved source BLOCK_RECORD handle was emitted");
        }
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel) {
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
                return fail("unresolved INSERT target replaced destination");
            }
        }

        author.insert.blockRecH.ref = 0xA002u;
        author.insert.blockRecH.ref64 = 0x100000000ULL | 0xA002u;
        author.wroteBlockRecords = false;
        author.wroteBlocks = false;
        author.wroteInsert = false;
        if (writer.write(&author, DRW::AC1024, binary)
            || author.wroteInsert) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("INSERT with an unmapped wide source handle was emitted");
        }
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel) {
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
                return fail("wide-handle INSERT failure replaced destination");
            }
        }

        author.insert.blockRecH.ref = 0xA002u;
        author.insert.blockRecH.ref64 = 0u;
        const bool correctedRetry = writer.write(&author, DRW::AC1024, binary);
        if (!correctedRetry || !author.wroteBlockRecords || !author.wroteBlocks
            || !author.wroteInsert) {
            const DRW_OperationDiagnostic diagnostic = writer.getLastDiagnostic();
            std::cerr << "INSERT retry detail: wrote=" << correctedRetry
                      << " blockRecords=" << author.wroteBlockRecords
                      << " blocks=" << author.wroteBlocks
                      << " insert=" << author.wroteInsert
                      << " diagnostic=" << diagnostic.code << ": "
                      << diagnostic.message << '\n';
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("corrected INSERT source target failed same-writer retry");
        }
        std::string outputBlockName;
        const bool exactTarget = readDxfInsertBlockName(
            output, binary, outputBlockName)
            && outputBlockName == "*U6";
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        if (!exactTarget)
            return fail("INSERT output did not bind to the source handle's unique BLOCK_RECORD name");
    }
    return true;
}

bool ownerlessFixedSpaceInsertOutput() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-ownerless-fixed-space-insert-" + encoding + "-"
               + std::to_string(nonce) + ".dxf");
        const std::string sentinel = "existing destination survives\n";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not create ownerless INSERT destination sentinel");
        }

        dx_data source;
        source.sourceFormat = dx_source_format::DWG;
        source.sourceVersion = DRW::AC1024;
        source.importGeneration = 1u;
        constexpr std::uint32_t blockRecordHandle = 0xA001u;
        constexpr std::uint32_t blockHandle = 0xA002u;
        constexpr std::uint32_t insertHandle = 0xA003u;
        constexpr std::uint32_t endBlockHandle = 0xA004u;
        constexpr const char* blockName = "OWNERLESS_INSERT_TARGET";

        DRW_Block_Record record;
        record.handle = blockRecordHandle;
        record.name = blockName;
        record.insertCount = 1u;
        record.insertHandles = {insertHandle};
        source.blockRecords.push_back(record);

        auto* definition = new dx_ifaceBlock();
        definition->name = blockName;
        definition->handle = blockHandle;
        definition->parentHandle = blockRecordHandle;
        definition->hasEndBlockData = true;
        definition->endBlockData.handle = endBlockHandle;
        definition->endBlockData.parentHandle = blockRecordHandle;
        definition->endBlockData.setIsEnd(true);
        source.blocks.push_back(definition);

        auto* insert = new DRW_Insert();
        insert->handle = insertHandle;
        insert->parentHandle = 0xDEADu;
        insert->space = DRW::ModelSpace;
        insert->name = blockName;
        insert->blockRecH.ref = blockRecordHandle;
        source.mBlock->ent.push_back(insert);

        dx_iface exporter;
        const bool refusedBadOwner = !exporter.fileExport(
            output.string(), DRW::AC1024, binary, &source, false, true);
        std::ifstream refusedInput(output, std::ios::binary);
        const std::string preserved{
            std::istreambuf_iterator<char>(refusedInput),
            std::istreambuf_iterator<char>()};
        if (!refusedBadOwner || preserved != sentinel) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("unknown INSERT owner was emitted or replaced the destination");
        }

        insert->parentHandle = DRW::NoHandle;
        if (!exporter.fileExport(output.string(), DRW::AC1024, binary,
                                 &source, false, true)) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("ownerless modelspace INSERT failed same-writer retry");
        }
        dx_iface outputReader;
        dx_data readback;
        const bool imported = outputReader.fileImport(
            output.string(), &readback, false);
        const DRW_Block_Record* outputRecord = nullptr;
        std::size_t outputRecordMatches = 0u;
        for (const DRW_Block_Record& candidate : readback.blockRecords) {
            if (candidate.name == blockName) {
                outputRecord = &candidate;
                ++outputRecordMatches;
            }
        }
        const DRW_Insert* outputInsert = nullptr;
        std::size_t outputInsertMatches = 0u;
        if (readback.mBlock != nullptr) {
            for (const DRW_Entity* entity : readback.mBlock->ent) {
                const auto* candidate = dynamic_cast<const DRW_Insert*>(entity);
                if (candidate != nullptr && candidate->name == blockName) {
                    outputInsert = candidate;
                    ++outputInsertMatches;
                }
            }
        }
        const bool readbackMatches = imported && outputRecordMatches == 1u
            && outputRecord != nullptr
            && outputRecord->insertHandles.size() == 1u
            && outputInsertMatches == 1u && outputInsert != nullptr
            && outputRecord->insertHandles.front() == outputInsert->handle
            && outputInsert->space == DRW::ModelSpace
            && outputInsert->parentHandle
                == DRW::DxfModelSpaceBlockRecordHandle;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        if (!readbackMatches)
            return fail("ownerless modelspace INSERT target changed on typed readback");
    }
    return true;
}

bool readDxfDynamicBlockVisibilityParameterWireGroups(
        const std::filesystem::path& path, bool binary,
        std::vector<std::pair<int, std::string>>& groups) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    const auto hexHandle = [](std::uint32_t handle) {
        std::ostringstream text;
        text << std::uppercase << std::hex << handle;
        return text.str();
    };
    bool inObject = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (inObject)
                return !groups.empty() && !stream.bad();
            inObject = reader->getString() == "BLOCKVISIBILITYPARAMETER";
            continue;
        }
        if (!inObject || code == 5 || code == 330)
            continue;
        switch (code) {
        case 100:
        case 300:
        case 301:
        case 302:
        case 303:
            groups.emplace_back(code, reader->getString());
            break;
        case 331:
        case 332:
        case 333:
            groups.emplace_back(code,
                hexHandle(reader->getHandleString()));
            break;
        case 90:
        case 98:
        case 99:
        case 1071:
        case 280:
        case 281:
        case 93:
        case 170:
        case 171:
        case 91:
        case 92:
        case 94:
        case 95:
            groups.emplace_back(code, std::to_string(reader->getInt32()));
            break;
        case 1010:
        case 1020:
        case 1030:
            groups.emplace_back(code, std::to_string(reader->getDouble()));
            break;
        default:
            return false;
        }
    }
    return inObject && !groups.empty() && !stream.bad();
}

bool dynamicBlockVisibilityParameterRecordOutputProfile() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    class RecordAuthor final : public dx_iface {
    public:
        RecordAuthor() : object("BLOCKVISIBILITYPARAMETER") {}

        void writeHeader(DRW_Header& header) override {
            header.vars.clear();
        }

        void writeObjects() override {
            wrote = dxfW != nullptr
                && dxfW->writeDynamicBlockObject(&object);
        }

        DRW_DynamicBlockObject object;
        bool wrote{false};
    };
    const auto appendRange = [](std::vector<std::uint32_t>& values,
                                std::uint32_t first,
                                std::uint32_t last) {
        for (std::uint32_t value = first; value <= last; ++value)
            values.push_back(value);
    };
    const auto makeStates = [&]() {
        std::vector<std::vector<std::uint32_t>> states(4u);
        appendRange(states[0], 0x10A1u, 0x10BDu);
        states[1].push_back(0x10BEu);
        states[1].push_back(0x10C1u);
        appendRange(states[1], 0x10C4u, 0x10DCu);
        states[1].push_back(0x110Fu);
        states[1].push_back(0x1110u);
        states[2].push_back(0x10BFu);
        states[2].push_back(0x10C2u);
        appendRange(states[2], 0x10DDu, 0x10F5u);
        states[2].push_back(0x1112u);
        states[2].push_back(0x1115u);
        states[3].push_back(0x10C0u);
        states[3].push_back(0x10C3u);
        appendRange(states[3], 0x10F6u, 0x110Eu);
        states[3].push_back(0x1113u);
        states[3].push_back(0x1114u);
        return states;
    };
    const std::array<std::string_view, 4> stateNames{
        "ARCH D", "ARCH C", "ARCH B", "ARCH A"};
    const auto populate = [&](RecordAuthor& author, dx_data& data) {
        author.cData = &data;
        author.object.handle = 0xE818u;
        author.object.parentHandle = 0xE817u;
        author.object.m_kind =
            DRW_DynamicBlockObject::Kind::VisibilityParameter;
        author.object.m_bodyFullyDecoded = true;
        author.object.m_evalExprParsed = true;
        author.object.m_parentId = std::numeric_limits<std::uint32_t>::max();
        author.object.m_major = 29u;
        author.object.m_minor = 2u;
        author.object.m_valueCode = -9999;
        author.object.m_nodeId = 16u;
        author.object.m_elementParsed = true;
        author.object.m_elementName = "Visibility State";
        author.object.m_elementMajor = 29u;
        author.object.m_elementMinor = 2u;
        author.object.m_eed1071 = 0;
        author.object.m_showProperties = true;
        author.object.m_chainActions = false;
        author.object.m_defPoint = DRW_Coord(0.0, 0.0, 0.0);
        author.object.m_propertyInfo1Count = 0;
        author.object.m_propertyInfo2Count = 0;
        author.object.m_propertyInfoCount = 17;
        author.object.m_isInitialized = true;
        author.object.m_visibilityName = "ARCH Title Block";
        author.object.m_visibilityDescription.clear();
        author.object.m_unknownBool = false;
        author.object.m_blockCount = 117;
        appendRange(author.object.m_blockHandles, 0x10A1u, 0x1115u);
        author.object.m_stateCount = 4;
        for (const std::string_view name : stateNames)
            author.object.m_stateNames.emplace_back(name);
        author.object.m_stateBlockHandles = makeStates();
        author.object.m_stateParameterHandles.resize(4u);
        return author.object.m_blockHandles.size() == 117u
            && std::all_of(author.object.m_stateBlockHandles.begin(),
                author.object.m_stateBlockHandles.end(),
                [](const auto& state) { return state.size() == 29u; });
    };
    const auto makeHandleRemap = [](const DRW_DynamicBlockObject& object) {
        std::map<std::uint32_t, std::uint32_t> remap;
        for (const std::uint32_t handle : object.m_blockHandles)
            remap.emplace(handle, handle + 0x5000u);
        return remap;
    };
    const auto makeExpectedWire = [&] (
            const DRW_DynamicBlockObject& object,
            const std::map<std::uint32_t, std::uint32_t>& remap) {
        std::vector<std::pair<int, std::string>> expected;
        expected.reserve(271u);
        const auto add = [&expected](int code, std::string value) {
            expected.emplace_back(code, std::move(value));
        };
        const auto integer = [&add](int code, std::int32_t value) {
            add(code, std::to_string(value));
        };
        const auto handle = [&add, &remap](int code, std::uint32_t source) {
            const auto found = remap.find(source);
            if (found == remap.end())
                return false;
            std::ostringstream text;
            text << std::uppercase << std::hex << found->second;
            add(code, text.str());
            return true;
        };
        add(100, "AcDbEvalExpr");
        integer(90, 16); integer(98, 33); integer(99, 29);
        add(100, "AcDbBlockElement");
        add(300, "Visibility State");
        integer(98, 33); integer(99, 29); integer(1071, 0);
        add(100, "AcDbBlockParameter");
        integer(280, 1); integer(281, 0);
        add(100, "AcDbBlock1PtParameter");
        add(1010, "0.000000"); add(1020, "0.000000");
        add(1030, "0.000000");
        integer(93, 17); integer(170, 0); integer(171, 0);
        add(100, "AcDbBlockVisibilityParameter");
        integer(281, 1); add(301, "ARCH Title Block"); add(302, "");
        integer(91, 0); integer(93, 117);
        for (const std::uint32_t source : object.m_blockHandles) {
            if (!handle(331, source))
                return std::vector<std::pair<int, std::string>>{};
        }
        integer(92, 4);
        for (std::size_t state = 0u; state < stateNames.size(); ++state) {
            add(303, std::string(stateNames[state]));
            integer(94, 29);
            for (const std::uint32_t source :
                 object.m_stateBlockHandles[state]) {
                if (!handle(332, source))
                    return std::vector<std::pair<int, std::string>>{};
            }
            integer(95, 0);
        }
        return expected;
    };

    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-visibility-parameter-" + encoding + "-"
               + std::to_string(nonce) + ".dxf");
        dx_data data;
        RecordAuthor author;
        if (!populate(author, data))
            return fail("could not prepare source-backed visibility states");
        const std::map<std::uint32_t, std::uint32_t> remap =
            makeHandleRemap(author.object);
        dxfRW writer(output.string().c_str());
        writer.setHandleRemap(remap);
        author.dxfW = &writer;
        if (!writer.write(&author, DRW::AC1024, binary) || !author.wrote) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("isolated BLOCKVISIBILITYPARAMETER record did not write: "
                        + encoding);
        }
        const auto expected = makeExpectedWire(author.object, remap);
        std::vector<std::pair<int, std::string>> wireGroups;
        dx_data readback;
        dx_iface rereader;
        const bool exactWire =
            readDxfDynamicBlockVisibilityParameterWireGroups(
                output, binary, wireGroups)
            && wireGroups == expected && expected.size() == 271u;
        const bool imported = rereader.fileImport(
            output.string(), &readback, false);
        bool malformedBodyRefused = true;
        if (!binary) {
            const std::filesystem::path alteredPath =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-dynamic-visibility-parameter-altered-"
                   + std::to_string(nonce) + ".dxf");
            std::ifstream input(output, std::ios::binary);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(input, line))
                lines.push_back(line);
            bool inObject = false;
            bool changedReference = false;
            for (std::size_t index = 0u; index + 1u < lines.size();
                 index += 2u) {
                int code = -1;
                try {
                    code = std::stoi(lines[index]);
                } catch (...) {
                    break;
                }
                if (code == 0) {
                    inObject = lines[index + 1u]
                        == "BLOCKVISIBILITYPARAMETER";
                } else if (inObject && code == 332) {
                    lines[index + 1u] = "DEAD";
                    changedReference = true;
                    break;
                }
            }
            bool wroteAltered = false;
            if (changedReference) {
                std::ofstream altered(alteredPath, std::ios::binary);
                if (altered) {
                    for (const std::string& value : lines)
                        altered << value << '\n';
                    wroteAltered = static_cast<bool>(altered);
                }
            }
            dx_data alteredReadback;
            dx_iface alteredReader;
            malformedBodyRefused = wroteAltered
                && alteredReader.fileImport(alteredPath.string(),
                                             &alteredReadback, false)
                && alteredReadback.dynamicBlockObjects.size() == 1u
                && !alteredReadback.dynamicBlockObjects.front()
                        .m_bodyFullyDecoded;
            std::error_code alteredIgnored;
            std::filesystem::remove(alteredPath, alteredIgnored);
        }
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        if (!exactWire || !imported || !malformedBodyRefused
            || readback.dynamicBlockObjects.size() != 1u)
            return fail("BLOCKVISIBILITYPARAMETER exact " + encoding
                        + " output/readback body changed");
        const DRW_DynamicBlockObject& result =
            readback.dynamicBlockObjects.front();
        std::vector<std::uint32_t> emittedFlat;
        for (const std::uint32_t source : author.object.m_blockHandles)
            emittedFlat.push_back(remap.at(source));
        std::vector<std::vector<std::uint32_t>> emittedStates =
            author.object.m_stateBlockHandles;
        for (auto& state : emittedStates)
            for (std::uint32_t& handle : state)
                handle = remap.at(handle);
        if (result.m_kind
                != DRW_DynamicBlockObject::Kind::VisibilityParameter
            || result.handle != 0xE818u || result.parentHandle != 0xE817u
            || !result.m_bodyFullyDecoded || !result.m_evalExprParsed
            || result.m_parentId
                != std::numeric_limits<std::uint32_t>::max()
            || result.m_nodeId != 16u || result.m_major != 33u
            || result.m_minor != 29u || result.m_valueCode != -9999
            || !result.m_elementParsed
            || result.m_elementName != "Visibility State"
            || result.m_elementMajor != 33u || result.m_elementMinor != 29u
            || result.m_eed1071 != 0 || !result.m_showProperties
            || result.m_chainActions || result.m_defPoint.x != 0.0
            || result.m_defPoint.y != 0.0 || result.m_defPoint.z != 0.0
            || result.m_propertyInfo1Count != 0
            || result.m_propertyInfo2Count != 0
            || result.m_propertyInfoCount != 17 || !result.m_isInitialized
            || result.m_visibilityName != "ARCH Title Block"
            || !result.m_visibilityDescription.empty()
            || result.m_unknownBool || result.m_blockCount != 117
            || result.m_blockHandles != emittedFlat
            || result.m_stateNames.size() != 4u
            || result.m_stateBlockHandles != emittedStates
            || result.m_stateParameterHandles.size() != 4u
            || std::any_of(result.m_stateParameterHandles.begin(),
                result.m_stateParameterHandles.end(),
                [](const auto& state) { return !state.empty(); }))
        {
            return fail("BLOCKVISIBILITYPARAMETER typed " + encoding
                        + " readback changed fields or remapped references");
        }
    }

    const std::filesystem::path sentinelPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-visibility-parameter-retry-"
           + std::to_string(nonce) + ".dxf");
    const std::string sentinel = "existing destination survives\n";
    { std::ofstream existing(sentinelPath, std::ios::binary); existing << sentinel; }
    dx_data data;
    RecordAuthor author;
    if (!populate(author, data))
        return fail("could not construct visibility parameter retry input");
    const auto remap = makeHandleRemap(author.object);
    dxfRW writer(sentinelPath.string().c_str());
    writer.setHandleRemap(remap);
    author.dxfW = &writer;
    const std::uint32_t firstStateReference =
        author.object.m_stateBlockHandles.front().front();
    author.object.m_stateBlockHandles.front().front() = 0u;
    if (writer.write(&author, DRW::AC1024, false) || author.wrote) {
        std::error_code ignored;
        std::filesystem::remove(sentinelPath, ignored);
        return fail("zero visibility-state block handle was emitted");
    }
    {
        std::ifstream existing(sentinelPath, std::ios::binary);
        const std::string preserved{
            std::istreambuf_iterator<char>(existing),
            std::istreambuf_iterator<char>()};
        if (preserved != sentinel) {
            std::error_code ignored;
            std::filesystem::remove(sentinelPath, ignored);
            return fail("invalid visibility parameter replaced destination");
        }
    }
    author.object.m_stateBlockHandles.front().front() = firstStateReference;
    if (!writer.write(&author, DRW::AC1024, false) || !author.wrote) {
        std::error_code ignored;
        std::filesystem::remove(sentinelPath, ignored);
        return fail("corrected visibility parameter failed same-writer retry");
    }
    std::error_code ignored;
    std::filesystem::remove(sentinelPath, ignored);

    dx_data incompleteGraph;
    incompleteGraph.sourceFormat = dx_source_format::DWG;
    incompleteGraph.sourceVersion = DRW::AC1024;
    dx_iface graphWriter;
    graphWriter.cData = &incompleteGraph;
    graphWriter.currentBlock = incompleteGraph.mBlock;
    graphWriter.addDynamicBlockObject(author.object);
    const std::filesystem::path incompleteGraphPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-visibility-parameter-incomplete-graph-"
           + std::to_string(nonce) + ".dxf");
    const bool incompleteGraphRefused = !graphWriter.fileExport(
        incompleteGraphPath.string(), DRW::AC1024, false,
        &incompleteGraph, false)
        && !std::filesystem::exists(incompleteGraphPath);
    std::filesystem::remove(incompleteGraphPath, ignored);
    if (!incompleteGraphRefused)
        return fail("visibility parameter bypassed owner-graph refusal");
    return true;
}
}
