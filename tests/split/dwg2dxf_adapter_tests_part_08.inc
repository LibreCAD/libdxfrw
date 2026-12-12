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
bool dynamicBlockVisibilityParameterDoorProfile() {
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

    static constexpr std::array<std::uint32_t, 11> blockHandles{{
        0x1139u, 0x113Au, 0x113Bu, 0x113Cu, 0x113Du, 0x113Eu,
        0x113Fu, 0x1140u, 0x1141u, 0x1142u, 0x1143u}};
    static constexpr std::array<std::uint32_t, 21> stateParameters{{
        0x1110u, 0x1111u, 0x1114u, 0x1115u, 0x1118u, 0x1119u,
        0x111Du, 0x1122u, 0x1126u, 0x1127u, 0x112Au, 0x112Bu,
        0x112Cu, 0x112Du, 0x112Eu, 0x112Fu, 0x1130u, 0x1131u,
        0x1132u, 0x1133u, 0x1134u}};
    static constexpr std::array<std::string_view, 5> stateNames{{
        "Open 30º", "Open 45º", "Open 60º", "Open 90º", "Closed"}};
    const auto makeStateBlocks = [] {
        return std::vector<std::vector<std::uint32_t>>{
            {0x113Au, 0x1141u, 0x1142u, 0x1143u},
            {0x113Bu, 0x1140u, 0x1142u, 0x1143u},
            {0x113Cu, 0x113Fu, 0x1142u, 0x1143u},
            {0x113Du, 0x1142u, 0x1143u, 0x113Eu},
            {0x1139u, 0x1142u, 0x1143u}};
    };
    const auto makeStateParameters = [] {
        return std::vector<std::vector<std::uint32_t>>(
            stateNames.size(),
            std::vector<std::uint32_t>(stateParameters.begin(),
                                       stateParameters.end()));
    };
    const auto populate = [&](RecordAuthor& author, dx_data& data) {
        author.cData = &data;
        author.object.handle = 0xE828u;
        author.object.parentHandle = 0x110Fu;
        author.object.m_kind =
            DRW_DynamicBlockObject::Kind::VisibilityParameter;
        author.object.m_bodyFullyDecoded = true;
        author.object.m_evalExprParsed = true;
        author.object.m_parentId = std::numeric_limits<std::uint32_t>::max();
        author.object.m_major = 29u;
        author.object.m_minor = 2u;
        author.object.m_valueCode = -9999;
        author.object.m_nodeId = 46u;
        author.object.m_elementParsed = true;
        author.object.m_elementName = "Visibility State";
        author.object.m_elementMajor = 29u;
        author.object.m_elementMinor = 2u;
        author.object.m_showProperties = true;
        author.object.m_defPoint = DRW_Coord(-5.0, 15.0, 0.0);
        author.object.m_propertyInfoCount = 47;
        author.object.m_isInitialized = true;
        author.object.m_visibilityName = "Opening Angle";
        author.object.m_visibilityDescription =
            "Sets the angle of the door opening";
        author.object.m_blockCount =
            static_cast<std::int32_t>(blockHandles.size());
        author.object.m_blockHandles.assign(
            blockHandles.begin(), blockHandles.end());
        author.object.m_stateCount =
            static_cast<std::int32_t>(stateNames.size());
        for (const std::string_view name : stateNames)
            author.object.m_stateNames.emplace_back(name);
        author.object.m_stateBlockHandles = makeStateBlocks();
        author.object.m_stateParameterHandles = makeStateParameters();
    };
    const auto makeHandleRemap = [](const DRW_DynamicBlockObject& object) {
        std::map<std::uint32_t, std::uint32_t> remap;
        for (const std::uint32_t handle : object.m_blockHandles)
            remap.emplace(handle, handle + 0x5000u);
        for (const auto& state : object.m_stateParameterHandles)
            for (const std::uint32_t handle : state)
                remap.emplace(handle, handle + 0x5000u);
        return remap;
    };
    const auto makeExpectedWire = [&] (
            const DRW_DynamicBlockObject& object,
            const std::map<std::uint32_t, std::uint32_t>& remap) {
        std::vector<std::pair<int, std::string>> expected;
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
        integer(90, 46); integer(98, 33); integer(99, 29);
        add(100, "AcDbBlockElement");
        add(300, "Visibility State");
        integer(98, 33); integer(99, 29); integer(1071, 0);
        add(100, "AcDbBlockParameter");
        integer(280, 1); integer(281, 0);
        add(100, "AcDbBlock1PtParameter");
        add(1010, "-5.000000"); add(1020, "15.000000");
        add(1030, "0.000000");
        integer(93, 47); integer(170, 0); integer(171, 0);
        add(100, "AcDbBlockVisibilityParameter");
        integer(281, 1); add(301, "Opening Angle");
        add(302, "Sets the angle of the door opening");
        integer(91, 0); integer(93, 11);
        for (const std::uint32_t source : object.m_blockHandles)
            if (!handle(331, source))
                return std::vector<std::pair<int, std::string>>{};
        integer(92, 5);
        for (std::size_t state = 0u;
             state < object.m_stateNames.size(); ++state) {
            add(303, object.m_stateNames[state]);
            integer(94, static_cast<std::int32_t>(
                object.m_stateBlockHandles[state].size()));
            for (const std::uint32_t source :
                 object.m_stateBlockHandles[state])
                if (!handle(332, source))
                    return std::vector<std::pair<int, std::string>>{};
            integer(95, static_cast<std::int32_t>(
                object.m_stateParameterHandles[state].size()));
            for (const std::uint32_t source :
                 object.m_stateParameterHandles[state])
                if (!handle(333, source))
                    return std::vector<std::pair<int, std::string>>{};
        }
        return expected;
    };

    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-visibility-parameter-door-" + encoding
               + "-" + std::to_string(nonce) + ".dxf");
        dx_data data;
        RecordAuthor author;
        populate(author, data);
        const auto remap = makeHandleRemap(author.object);
        dxfRW writer(output.string().c_str());
        writer.setHandleRemap(remap);
        author.dxfW = &writer;
        const bool wrote = writer.write(&author, DRW::AC1024, binary)
            && author.wrote;
        const auto expected = makeExpectedWire(author.object, remap);
        std::vector<std::pair<int, std::string>> actual;
        dx_data readback;
        dx_iface rereader;
        const bool exactWire = wrote
            && readDxfDynamicBlockVisibilityParameterWireGroups(
                output, binary, actual)
            && actual == expected && expected.size() == 176u;
        const bool imported = rereader.fileImport(
            output.string(), &readback, false);
        bool malformedBodyRefused = true;
        if (!binary) {
            const std::filesystem::path alteredPath =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-dynamic-visibility-parameter-door-altered-"
                   + std::to_string(nonce) + ".dxf");
            std::ifstream input(output, std::ios::binary);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(input, line))
                lines.push_back(line);
            bool inObject = false;
            bool changedRole = false;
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
                } else if (inObject && code == 333) {
                    lines[index + 1u] = "6139";
                    changedRole = true;
                    break;
                }
            }
            bool wroteAltered = false;
            if (changedRole) {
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
            return fail("physical BLOCKVISIBILITYPARAMETER " + encoding
                        + " wire/readback profile changed");
        }
        const DRW_DynamicBlockObject& result =
            readback.dynamicBlockObjects.front();
        std::vector<std::uint32_t> expectedFlat;
        for (const std::uint32_t source : blockHandles)
            expectedFlat.push_back(remap.at(source));
        auto expectedBlocks = author.object.m_stateBlockHandles;
        auto expectedParameters = author.object.m_stateParameterHandles;
        for (auto& state : expectedBlocks)
            for (std::uint32_t& handle : state)
                handle = remap.at(handle);
        for (auto& state : expectedParameters)
            for (std::uint32_t& handle : state)
                handle = remap.at(handle);
        if (!result.m_bodyFullyDecoded || result.handle != 0xE828u
            || result.parentHandle != 0x110Fu || result.m_nodeId != 46u
            || result.m_major != 33u || result.m_minor != 29u
            || result.m_parentId
                != std::numeric_limits<std::uint32_t>::max()
            || result.m_elementName != "Visibility State"
            || result.m_defPoint.x != -5.0 || result.m_defPoint.y != 15.0
            || result.m_defPoint.z != 0.0
            || result.m_propertyInfoCount != 47
            || result.m_visibilityName != "Opening Angle"
            || result.m_visibilityDescription
                != "Sets the angle of the door opening"
            || result.m_blockCount != 11
            || result.m_blockHandles != expectedFlat
            || result.m_stateCount != 5
            || result.m_stateBlockHandles != expectedBlocks
            || result.m_stateParameterHandles != expectedParameters
            || result.m_stateNames.size() != stateNames.size())
            return fail("physical BLOCKVISIBILITYPARAMETER typed readback lost fields or references");
        for (std::size_t state = 0u; state < stateNames.size(); ++state)
            if (result.m_stateNames[state] != stateNames[state])
                return fail("physical visibility-state name changed on readback");
    }

    const std::filesystem::path sentinelPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-visibility-parameter-door-retry-"
           + std::to_string(nonce) + ".dxf");
    const std::string sentinel = "existing destination survives\n";
    { std::ofstream existing(sentinelPath, std::ios::binary); existing << sentinel; }
    dx_data data;
    RecordAuthor author;
    populate(author, data);
    const auto remap = makeHandleRemap(author.object);
    dxfRW writer(sentinelPath.string().c_str());
    writer.setHandleRemap(remap);
    author.dxfW = &writer;
    const std::uint32_t firstParameter =
        author.object.m_stateParameterHandles.front().front();
    author.object.m_stateParameterHandles.front().front() = 0u;
    if (writer.write(&author, DRW::AC1024, false) || author.wrote) {
        std::error_code ignored;
        std::filesystem::remove(sentinelPath, ignored);
        return fail("zero visibility-state parameter handle was emitted");
    }
    {
        std::ifstream existing(sentinelPath, std::ios::binary);
        const std::string preserved{
            std::istreambuf_iterator<char>(existing),
            std::istreambuf_iterator<char>()};
        if (preserved != sentinel) {
            std::error_code ignored;
            std::filesystem::remove(sentinelPath, ignored);
            return fail("invalid visibility-state parameter replaced destination");
        }
    }
    author.object.m_stateParameterHandles.front().front() = firstParameter;
    if (!writer.write(&author, DRW::AC1024, false) || !author.wrote) {
        std::error_code ignored;
        std::filesystem::remove(sentinelPath, ignored);
        return fail("corrected visibility parameter failed same-writer retry");
    }
    std::error_code ignored;
    std::filesystem::remove(sentinelPath, ignored);

    RecordAuthor wrongRole;
    dx_data wrongRoleData;
    populate(wrongRole, wrongRoleData);
    wrongRole.object.m_stateParameterHandles.front().front() = blockHandles[0];
    const std::filesystem::path wrongRolePath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-visibility-parameter-door-wrong-role-"
           + std::to_string(nonce) + ".dxf");
    dxfRW wrongRoleWriter(wrongRolePath.string().c_str());
    wrongRoleWriter.setHandleRemap(makeHandleRemap(wrongRole.object));
    wrongRole.dxfW = &wrongRoleWriter;
    const bool wrongRoleRefused =
        !wrongRoleWriter.write(&wrongRole, DRW::AC1024, false)
        && !wrongRole.wrote;
    std::filesystem::remove(wrongRolePath, ignored);
    if (!wrongRoleRefused)
        return fail("visibility-state parameter accepted a block-entity handle role");
    return true;
}

bool objectContextDataLossRefusesExport() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-object-context-data-guard-"
           + std::to_string(nonce));
    std::filesystem::create_directories(directory);
    const std::string sentinel =
        "existing OBJECTCONTEXTDATA destination must survive\n";

    for (const bool typedCallback : {false, true}) {
        dx_data data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.operationSucceeded = true;
        data.dwgReadOutcome.sourceVersion = DRW::AC1024;
        data.dwgReadOutcome.observations.frames.status =
            DRW_DwgFrameCoverageStatus::FinalizedComplete;
        dx_iface iface;
        iface.cData = &data;

        if (typedCallback) {
            DRW_ObjectContextData context(
                "MLEADEROBJECTCONTEXTDATA",
                DRW_ObjectContextData::Kind::MLeader);
            context.handle = 0xD701u;
            context.parentHandle = 0xD700u;
            context.m_scaleHandle = 0xD702u;
            iface.addObjectContextData(context);
        } else {
            DRW_UnsupportedObject frame;
            frame.m_handle = 0xD711u;
            frame.m_recordName = "opaque-object";
            frame.m_className = "AcDbMLeaderObjectContextData";
            frame.m_rawBytes = {0x10u, 0x20u, 0x30u};
            iface.addUnsupportedObject(frame);
            if (data.dwgReadOutcome.opaqueViewCallbacks != 1u
                || data.dwgReadOutcome.opaqueFramesRetainedByAdapter != 0u)
                return fail("standalone context raw frame was mislabeled as retained");
        }
        if (!data.standaloneObjectContextDataPresent)
            return fail("standalone context callback did not mark conversion incomplete");

        const std::filesystem::path output = directory
            / (typedCallback ? "typed.dxf" : "raw.dxf");
        {
            std::ofstream previous(output, std::ios::binary);
            if (!previous)
                return fail("could not create OBJECTCONTEXTDATA refusal sentinel");
            previous << sentinel;
        }

        std::ostringstream diagnostic;
        std::streambuf* previousError = std::cerr.rdbuf(diagnostic.rdbuf());
        const bool exported = iface.fileExport(
            output.string(), DRW::AC1027, false, &data, false, true);
        std::cerr.rdbuf(previousError);

        std::ifstream preservedInput(output, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        if (exported)
            return fail("standalone OBJECTCONTEXTDATA export was not refused");
        if (diagnostic.str().find("OBJECTCONTEXTDATA") == std::string::npos)
            return fail("standalone context refusal did not provide an explicit diagnostic");
        if (preserved != sentinel)
            return fail("standalone context refusal replaced the existing destination");
    }

    std::error_code ignored;
    std::filesystem::remove_all(directory, ignored);
    return true;
}

bool dynamicBlockCaptureLimitsFailClosed() {
    dx_data data;
    dx_iface iface;
    iface.cData = &data;

    DRW_DynamicBlockObject object("BLOCKVISIBILITYPARAMETER");
    object.handle = 0xD711u;
    object.m_elementName = "Visibility";
    object.m_visibilityName = "States";
    object.m_stateNames = {"Shown", "Hidden"};
    object.m_blockHandles = {0xD712u, 0xD713u};
    object.m_stateBlockHandles = {{0xD712u}, {0xD713u}};
    object.m_propertyInfo1Codes = {40, 41};
    object.m_propertyInfo1Names = {"Length", "Width"};
    object.m_twoPointPropertyCodes[0] = {40, 41};
    object.m_twoPointPropertyNames[0] = {"X", "Y"};
    object.m_lookupConnectionNames = {{"Lookup"}};
    object.m_lookupConnectionCodes = {{1, 2}};
    object.m_lookupEntryFlags282 = {true, false};
    object.m_stretchPoints = {DRW_Coord(1.0, 2.0, 3.0)};
    object.m_handleReferenceIndexes = {{0, 1}};
    auto layerReference = std::make_unique<DRW_Variant>(
        1003, UTF8STRING("layer"));
    layerReference->setDwgRawLayerReference(0xD714u, DRW::AC1027);
    if (!object.addExtData(std::move(layerReference)))
        return fail("failed to construct dynamic-block XDATA control");
    iface.addDynamicBlockObject(object);
    if (data.dynamicBlockCaptureFailed
        || data.dynamicBlockObjects.size() != 1u
        || data.dynamicBlockObjects.front().handle != object.handle
        || data.dynamicBlockObjects.front().m_stateNames != object.m_stateNames
        || data.dynamicBlockObjects.front().m_stateBlockHandles
               != object.m_stateBlockHandles
        || data.dynamicBlockObjects.front().m_lookupConnectionNames
               != object.m_lookupConnectionNames
        || data.dynamicBlockRetainedBytes
               < sizeof(DRW_DynamicBlockObject)) {
        return fail("dynamic-block callback was not fully bounded and retained");
    }

    dx_data rejectedData;
    dx_iface rejectedIface;
    rejectedIface.cData = &rejectedData;
    rejectedData.dynamicBlockRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes;
    DRW_DynamicBlockObject rejected("BLOCKVISIBILITYPARAMETER");
    rejected.handle = 0xD715u;
    rejectedIface.addDynamicBlockObject(rejected);
    if (!rejectedData.dynamicBlockCaptureFailed
        || !rejectedData.dynamicBlockObjects.empty()) {
        return fail("over-budget dynamic-block callback was not rejected");
    }

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dynamic-block-limit-" + std::to_string(nonce) + ".dxf");
    if (std::filesystem::exists(output))
        return fail("dynamic-block capture guard output path unexpectedly exists");
    if (rejectedIface.fileExport(output.string(), DRW::AC1027, false,
                                 &rejectedData, true))
        return fail("export passed after a rejected empty dynamic-block capture");
    if (std::filesystem::exists(output)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected dynamic-block capture published a DXF");
    }
    return true;
}

bool dynamicBlockProxyNodeBodyClosure(const char* sourcePath) {
    dx_iface reader;
    dx_data source;
    if (sourcePath == nullptr
        || !reader.fileImport(sourcePath, &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024)
        return fail("dynamic proxy-node witness is not a readable AC1024 DWG");

    const DRW_DynamicBlockObject* proxy = nullptr;
    std::size_t matches = 0u;
    for (const DRW_DynamicBlockObject& object : source.dynamicBlockObjects) {
        if (object.handle != 0x1164u)
            continue;
        proxy = &object;
        ++matches;
    }
    const DRW_UnsupportedObject* frame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            source, source.importGeneration, 0x1164u);
    if (matches != 1u || proxy == nullptr
        || proxy->m_recordName != "ACDB_DYNAMICBLOCKPROXYNODE"
        || proxy->m_kind != DRW_DynamicBlockObject::Kind::EvalExprOnly
        || proxy->parentHandle != 0x1155u
        || !proxy->m_evalExprParsed || !proxy->m_bodyFullyDecoded
        || proxy->m_parentId != std::numeric_limits<std::uint32_t>::max()
        || proxy->m_major != 29u || proxy->m_minor != 2u
        || proxy->m_valueCode != -9999 || proxy->m_hasValueDouble
        || proxy->m_valueHandle != 0u || proxy->m_nodeId != 226u
        || !proxy->reactorHandles.empty() || proxy->xDictHandle != 0u
        || !proxy->appData.empty() || !proxy->extData.empty()
        || frame == nullptr || frame->m_objectType != 547
        || frame->m_recordName != "ACDB_DYNAMICBLOCKPROXYNODE"
        || frame->m_className != "AcDbDynamicBlockProxyNode"
        || frame->m_parentHandle != 0x1155u
        || !frame->m_isCustomClass || frame->m_isEntity
        || frame->m_rawBytes.size() != frame->m_objectSize
        || frame->m_bodyBitSize
            > static_cast<std::uint64_t>(frame->m_objectSize) * 8u)
        return fail("dynamic proxy-node source body or handle stream did not close exactly");

    std::cerr << "AC1024 dynamic proxy-node body closure passed: source handle "
              << "0x1164 consumes its declared data, string, and handle spans.\n";
    return true;
}

bool dynamicBlockProxyNodeDxfReadback() {
    const auto parse = [](bool extraBodyGroup, dx_data& data) {
        // The public adapter establishes source context before handing the
        // parsed records to dx_iface; this direct parser probe supplies that
        // same context explicitly.
        data.sourceFormat = dx_source_format::DXF;
        data.sourceVersion = DRW::AC1024;
        dx_iface iface;
        iface.cData = &data;
        dxfRW reader("generated-ac1024-dynamic-proxy-node");
        std::string drawing =
            "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1024\n"
            "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
            "0\nACDB_DYNAMICBLOCKPROXYNODE\n5\n10\n330\n20\n"
            "100\nAcDbEvalExpr\n90\n226\n98\n33\n99\n29\n";
        if (extraBodyGroup)
            drawing += "70\n1\n";
        drawing += "0\nENDSEC\n0\nEOF\n";
        return reader.readAscii(&iface, true, drawing);
    };

    dx_data complete;
    if (!parse(false, complete))
        return fail("could not parse the locally authored AC1024 proxy-node DXF");
    if (complete.sourceVersion != DRW::AC1024
        || complete.dynamicBlockObjects.size() != 1u
        || complete.rawDynamicBlockObjects.size() != 1u
        || complete.rawDynamicBlockCaptureFailed
        || complete.rawDynamicBlockRetainedRecords != 1u
        || complete.rawDynamicBlockRawGroups != 6u) {
        std::cerr << "proxy-node import observations: version="
                  << static_cast<int>(complete.sourceVersion)
                  << " typed=" << complete.dynamicBlockObjects.size()
                  << " raw=" << complete.rawDynamicBlockObjects.size()
                  << " rawFailed=" << complete.rawDynamicBlockCaptureFailed
                  << " records=" << complete.rawDynamicBlockRetainedRecords
                  << " groups=" << complete.rawDynamicBlockRawGroups << '\n';
        return fail("AC1024 proxy-node raw companion capture was incomplete");
    }
    const DRW_RawDxfObject& raw = complete.rawDynamicBlockObjects.front();
    if (raw.name != "ACDB_DYNAMICBLOCKPROXYNODE" || raw.handle != 0x10u
        || raw.parentHandle != 0x20u || raw.m_version != DRW::AC1024
        || raw.groups.size() != 6u || !raw.hasRawValues
        || raw.rawValues.size() != raw.groups.size()
        || raw.groups[0].code() != 5 || raw.groups[0].c_str() == nullptr
        || std::string(raw.groups[0].c_str()) != "10"
        || raw.groups[1].code() != 330 || raw.groups[1].c_str() == nullptr
        || std::string(raw.groups[1].c_str()) != "20"
        || raw.groups[2].code() != 100 || raw.groups[2].c_str() == nullptr
        || std::string(raw.groups[2].c_str()) != "AcDbEvalExpr"
        || raw.groups[3].code() != 90
        || raw.groups[3].type() != DRW_Variant::INTEGER
        || raw.groups[3].i_val() != 226
        || raw.groups[4].code() != 98
        || raw.groups[4].type() != DRW_Variant::INTEGER
        || raw.groups[4].i_val() != 33
        || raw.groups[5].code() != 99
        || raw.groups[5].type() != DRW_Variant::INTEGER
        || raw.groups[5].i_val() != 29)
        return fail("dynamic proxy-node DXF raw carrier did not preserve exact fields");
    const DRW_DynamicBlockObject& proxy =
        complete.dynamicBlockObjects.front();
    if (proxy.m_kind != DRW_DynamicBlockObject::Kind::EvalExprOnly
        || proxy.m_recordName != "ACDB_DYNAMICBLOCKPROXYNODE"
        || proxy.handle != 0x10u || proxy.parentHandle != 0x20u
        || !proxy.m_evalExprParsed || !proxy.m_bodyFullyDecoded
        || proxy.m_nodeId != 226u || proxy.m_major != 33u
        || proxy.m_minor != 29u || proxy.m_valueCode != -9999)
        return fail("AC1024 proxy-node DXF fields were not typed completely");

    dx_data incomplete;
    if (!parse(true, incomplete)
        || incomplete.dynamicBlockObjects.size() != 1u
        || incomplete.rawDynamicBlockObjects.size() != 1u
        || incomplete.rawDynamicBlockObjects.front().groups.size() != 7u
        || incomplete.rawDynamicBlockRawGroups != 7u
        || incomplete.rawDynamicBlockObjects.front().groups.back().code() != 70
        || incomplete.rawDynamicBlockObjects.front().groups.back().i_val() != 1
        || incomplete.dynamicBlockObjects.front().m_bodyFullyDecoded)
        return fail("proxy-node DXF parser did not retain an unknown trailing body group as raw-only");

    dx_data overLimit;
    overLimit.sourceFormat = dx_source_format::DXF;
    overLimit.rawDynamicBlockRawGroups = 4000000u;
    dx_iface limitedIface;
    limitedIface.cData = &overLimit;
    DRW_RawDxfObject nextDynamicRecord;
    nextDynamicRecord.name = "ACDB_DYNAMICBLOCKPROXYNODE";
    nextDynamicRecord.groups.emplace_back(100, std::string("AcDbEvalExpr"));
    limitedIface.addRawDxfObject(nextDynamicRecord);
    if (!overLimit.rawDynamicBlockCaptureFailed
        || !overLimit.dynamicBlockCaptureFailed
        || !overLimit.rawDynamicBlockObjects.empty())
        return fail("dynamic-block raw group budget did not fail closed");

    std::cerr << "AC1024 dynamic proxy-node DXF readback passed: exact body "
              << "typed, trailing unknown group retained raw-only, and the "
              << "aggregate raw group limit fails closed.\n";
    return true;
}

class DynamicBlockProxyNodeWriterProbe final : public dx_iface {
public:
    DRW_DynamicBlockObject object;
    bool objectWritten{false};

    void writeObjects() override {
        objectWritten = dxfW != nullptr
            && dxfW->writeDynamicBlockObject(&object);
        if (!objectWritten && dxfW != nullptr)
            dxfW->writeRawDxfObject(nullptr);
    }
};

bool dynamicBlockProxyNodeDxfWriter() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::array<std::pair<bool, bool>, 4> sourceAndEncoding{{
        {false, false}, {false, true}, {true, false}, {true, true}}};
    for (const auto& profile : sourceAndEncoding) {
        const bool dxfSource = profile.first;
        const bool binary = profile.second;
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-proxy-node-writer-"
               + std::to_string(nonce)
               + (dxfSource ? "-dxf" : "-dwg")
               + (binary ? "-bin.dxf" : "-asc.dxf"));
        const std::string sentinel =
            "incomplete dynamic proxy node must preserve this\n";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create proxy-node writer sentinel");
        }

        dx_data writeData;
        writeData.sourceFormat = dxfSource ? dx_source_format::DXF
                                           : dx_source_format::DWG;
        writeData.sourceVersion = DRW::AC1024;
        DynamicBlockProxyNodeWriterProbe iface;
        iface.cData = &writeData;
        iface.object = DRW_DynamicBlockObject(
            "ACDB_DYNAMICBLOCKPROXYNODE");
        iface.object.handle = 0x1164u;
        iface.object.parentHandle = 0x1155u;
        iface.object.m_evalExprParsed = true;
        iface.object.m_parentId = std::numeric_limits<std::uint32_t>::max();
        iface.object.m_major = dxfSource ? 33u : 29u;
        iface.object.m_minor = dxfSource ? 29u : 2u;
        iface.object.m_valueCode = -9999;
        iface.object.m_nodeId = 226u;
        iface.object.m_bodyFullyDecoded = false;

        dxfRW writer(output.string().c_str());
        iface.dxfW = &writer;
        if (writer.write(&iface, DRW::AC1024, binary)) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("incomplete proxy-node typed body was emitted");
        }
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel) {
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
                return fail("failed proxy-node write replaced the destination");
            }
        }

        iface.object.m_bodyFullyDecoded = true;
        const bool retryWrite = writer.write(&iface, DRW::AC1024, binary);
        if (!retryWrite || !iface.objectWritten) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("corrected proxy-node body did not retry successfully");
        }

        dx_data readData;
        readData.sourceFormat = dx_source_format::DXF;
        readData.sourceVersion = DRW::AC1024;
        dx_iface readIface;
        readIface.cData = &readData;
        dxfRW reader(output.string().c_str());
        const bool read = reader.read(&readIface, false);
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        if (!read || readData.dynamicBlockObjects.size() != 1u
            || readData.rawDynamicBlockObjects.size() != 1u)
            return fail("proxy-node output failed fresh DXF readback");
        const DRW_DynamicBlockObject& typed =
            readData.dynamicBlockObjects.front();
        const DRW_RawDxfObject& raw =
            readData.rawDynamicBlockObjects.front();
        if (typed.m_recordName != "ACDB_DYNAMICBLOCKPROXYNODE"
            || typed.handle != 0x1164u || typed.parentHandle != 0x1155u
            || !typed.m_bodyFullyDecoded || !typed.m_evalExprParsed
            || typed.m_nodeId != 226u || typed.m_major != 33u
            || typed.m_minor != 29u || typed.m_valueCode != -9999
            || raw.groups.size() != 6u || raw.groups[0].code() != 5
            || raw.groups[1].code() != 330 || raw.groups[2].code() != 100
            || raw.groups[3].code() != 90 || raw.groups[3].i_val() != 226
            || raw.groups[4].code() != 98 || raw.groups[4].i_val() != 33
            || raw.groups[5].code() != 99 || raw.groups[5].i_val() != 29)
            return fail("proxy-node emitted bytes changed its exact fields");
    }
    std::cerr << "AC1024 dynamic proxy-node writer passed for DWG/DXF "
              << "source fields in ASCII/Binary: "
              << "incomplete write rollback, corrected retry, and typed/raw "
              << "readback.\n";
    return true;
}

class DynamicBlockBasePointParameterWriterProbe final : public dx_iface {
public:
    DRW_DynamicBlockObject object;
    bool objectWritten{false};

    void writeObjects() override {
        objectWritten = dxfW != nullptr
            && dxfW->writeDynamicBlockObject(&object);
        if (!objectWritten && dxfW != nullptr)
            dxfW->writeRawDxfObject(nullptr);
    }
};

bool dynamicBlockBasePointParameterDxfWriter(
        const std::filesystem::path& physicalSource = {}) {
    struct RemoveTemporaryFile {
        std::filesystem::path path;
        ~RemoveTemporaryFile() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    };
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::array<std::pair<bool, bool>, 4> sourceAndEncoding{{
        {false, false}, {false, true}, {true, false}, {true, true}}};
    static constexpr std::array<int, 28> expectedCodes{{
        5, 330, 100, 90, 98, 99, 100, 300, 98, 99, 1071, 100, 280, 281,
        100, 1010, 1020, 1030, 93, 170, 171, 100, 1011, 1021, 1031, 1012,
        1022, 1032}};
    for (const auto& profile : sourceAndEncoding) {
        const bool dxfSource = profile.first;
        const bool binary = profile.second;
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-basepoint-parameter-"
               + std::to_string(nonce)
               + (dxfSource ? "-dxf" : "-dwg")
               + (binary ? "-bin.dxf" : "-asc.dxf"));
        const RemoveTemporaryFile outputCleanup{output};
        const std::string sentinel =
            "incomplete base-point parameter must preserve this\n";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create base-point writer sentinel");
        }

        dx_data writeData;
        writeData.sourceFormat = dxfSource ? dx_source_format::DXF
                                           : dx_source_format::DWG;
        writeData.sourceVersion = DRW::AC1024;
        DynamicBlockBasePointParameterWriterProbe iface;
        iface.cData = &writeData;
        iface.object = DRW_DynamicBlockObject("BLOCKBASEPOINTPARAMETER");
        iface.object.handle = 0x1135u;
        iface.object.parentHandle = 0x110Fu;
        iface.object.m_evalExprParsed = true;
        iface.object.m_parentId = std::numeric_limits<std::uint32_t>::max();
        iface.object.m_major = dxfSource ? 33u : 29u;
        iface.object.m_minor = dxfSource ? 29u : 2u;
        iface.object.m_valueCode = -9999;
        iface.object.m_nodeId = 79u;
        iface.object.m_elementParsed = true;
        iface.object.m_elementName = "Base Point";
        iface.object.m_elementMajor = dxfSource ? 33u : 29u;
        iface.object.m_elementMinor = dxfSource ? 29u : 2u;
        iface.object.m_eed1071 = 0;
        iface.object.m_showProperties = true;
        iface.object.m_chainActions = false;
        iface.object.m_defPoint = DRW_Coord(11.25, -12.5, 13.75);
        iface.object.m_parameterValue93 = -4;
        iface.object.m_parameterValue170 = 2;
        iface.object.m_parameterValue171 = 3;
        iface.object.m_point = DRW_Coord(21.25, -22.5, 23.75);
        iface.object.m_basePoint = DRW_Coord(-31.25, 32.5, -33.75);
        iface.object.m_bodyFullyDecoded = true;

        dxfRW writer(output.string().c_str());
        iface.dxfW = &writer;
        iface.object.m_basePoint.z = std::numeric_limits<double>::infinity();
        if (writer.write(&iface, DRW::AC1024, binary)
            || iface.objectWritten) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("non-finite base-point parameter was emitted");
        }
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (existing.bad() || preserved != sentinel) {
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
                return fail("failed base-point write replaced destination");
            }
        }

        iface.object.m_basePoint.z = -33.75;
        if (!writer.write(&iface, DRW::AC1024, binary)
            || !iface.objectWritten) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("corrected base-point body failed same-writer retry");
        }

        dx_data readback;
        readback.sourceFormat = dx_source_format::DXF;
        readback.sourceVersion = DRW::AC1024;
        dx_iface readIface;
        readIface.cData = &readback;
        dxfRW reader(output.string().c_str());
        const bool read = reader.read(&readIface, false);
        if (!read || readback.dynamicBlockObjects.size() != 1u
            || readback.rawDynamicBlockObjects.size() != 1u)
            return fail("base-point output failed fresh DXF readback");
        const DRW_DynamicBlockObject& typed =
            readback.dynamicBlockObjects.front();
        const DRW_RawDxfObject& raw =
            readback.rawDynamicBlockObjects.front();
        const bool typedMatches = typed.m_recordName
                == "BLOCKBASEPOINTPARAMETER"
            && typed.m_kind
                == DRW_DynamicBlockObject::Kind::BasePointParameter;
        if (!typedMatches || typed.handle != 0x1135u
            || typed.parentHandle != 0x110Fu || !typed.m_bodyFullyDecoded
            || !typed.m_evalExprParsed || typed.m_nodeId != 79u
            || typed.m_major != 33u || typed.m_minor != 29u
            || typed.m_valueCode != -9999 || !typed.m_elementParsed
            || typed.m_elementName != "Base Point"
            || !typed.m_showProperties || typed.m_chainActions
            || typed.m_defPoint.x != 11.25 || typed.m_defPoint.y != -12.5
            || typed.m_defPoint.z != 13.75 || typed.m_parameterValue93 != -4
            || typed.m_parameterValue170 != 2
            || typed.m_parameterValue171 != 3
            || typed.m_point.x != 21.25 || typed.m_point.y != -22.5
            || typed.m_point.z != 23.75 || typed.m_basePoint.x != -31.25
            || typed.m_basePoint.y != 32.5 || typed.m_basePoint.z != -33.75
            || raw.groups.size() != expectedCodes.size())
            return fail("base-point typed fields changed on fresh readback");
        for (std::size_t index = 0u; index < expectedCodes.size(); ++index) {
            if (raw.groups[index].code() != expectedCodes[index])
                return fail("base-point emitted DXF group order changed");
        }
        if (raw.groups[7].c_str() == nullptr
            || std::string(raw.groups[7].c_str()) != "Base Point"
            || raw.groups[15].d_val() != 11.25
            || raw.groups[18].i_val() != -4
            || raw.groups[22].d_val() != 21.25
            || raw.groups[25].d_val() != -31.25
            || raw.groups[27].d_val() != -33.75)
            return fail("base-point raw wire values changed on readback");
        if (!binary) {
            std::ifstream input(output, std::ios::binary);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(input, line))
                lines.push_back(line);
            bool inBasePoint = false;
            bool inserted = false;
            for (std::size_t index = 0u; index + 1u < lines.size();
                 index += 2u) {
                int code = -1;
                try {
                    code = std::stoi(lines[index]);
                } catch (...) {
                    break;
                }
                if (code == 0) {
                    inBasePoint = lines[index + 1u]
                        == "BLOCKBASEPOINTPARAMETER";
                    continue;
                }
                if (inBasePoint && code == 1032) {
                    lines.insert(lines.begin()
                            + static_cast<std::ptrdiff_t>(index + 2u),
                        {"70", "1"});
                    inserted = true;
                    break;
                }
            }
            if (input.bad() || !inserted)
                return fail("could not inject a base-point parser tail control");
            const std::filesystem::path tailedOutput =
                output.string() + ".tail.dxf";
            const RemoveTemporaryFile tailedOutputCleanup{tailedOutput};
            {
                std::ofstream tailed(tailedOutput,
                    std::ios::binary | std::ios::trunc);
                for (const std::string& value : lines)
                    tailed << value << '\n';
                if (!tailed)
                    return fail("could not write base-point parser tail control");
            }
            dx_data tailedReadback;
            tailedReadback.sourceFormat = dx_source_format::DXF;
            tailedReadback.sourceVersion = DRW::AC1024;
            dx_iface tailedIface;
            tailedIface.cData = &tailedReadback;
            dxfRW tailedReader(tailedOutput.string().c_str());
            const bool tailedRead = tailedReader.read(&tailedIface, false);
            if (!tailedRead || tailedReadback.dynamicBlockObjects.size() != 1u
                || tailedReadback.rawDynamicBlockObjects.size() != 1u
                || tailedReadback.dynamicBlockObjects.front().m_bodyFullyDecoded
                || tailedReadback.dynamicBlockObjects.front().m_evalExprParsed
                || tailedReadback.rawDynamicBlockObjects.front().groups.size()
                    != expectedCodes.size() + 1u)
                return fail("unknown base-point tail did not remain raw-only");
        }
    }
    if (!physicalSource.empty()) {
        dx_data source;
        dx_iface sourceReader;
        if (!sourceReader.fileImport(physicalSource.string(), &source, false)
            || source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1024)
            return fail("base-point physical witness is not AC1024 DWG");
        const DRW_DynamicBlockObject* physicalObject = nullptr;
        std::size_t physicalCount = 0u;
        for (const DRW_DynamicBlockObject& object : source.dynamicBlockObjects) {
            if (object.m_kind
                    != DRW_DynamicBlockObject::Kind::BasePointParameter)
                continue;
            physicalObject = &object;
            ++physicalCount;
        }
        if (physicalCount != 1u || physicalObject == nullptr
            || physicalObject->m_recordName != "BLOCKBASEPOINTPARAMETER"
            || !physicalObject->m_bodyFullyDecoded
            || !physicalObject->m_evalExprParsed
            || !physicalObject->m_elementParsed
            || physicalObject->m_elementName != "Base Point"
            || physicalObject->m_major != 29u
            || physicalObject->m_minor != 2u
            || physicalObject->m_elementMajor != 29u
            || physicalObject->m_elementMinor != 2u)
            return fail("physical base-point fields differ from the admitted profile");

        const auto sameCoord = [](const DRW_Coord& lhs,
                                  const DRW_Coord& rhs) {
            return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
        };
        for (const bool binary : {false, true}) {
            const std::filesystem::path output =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-dynamic-basepoint-physical-"
                   + std::to_string(nonce)
                   + (binary ? "-bin.dxf" : "-asc.dxf"));
            const RemoveTemporaryFile outputCleanup{output};
            dx_data writeData;
            writeData.sourceFormat = dx_source_format::DWG;
            writeData.sourceVersion = DRW::AC1024;
            DynamicBlockBasePointParameterWriterProbe iface;
            iface.cData = &writeData;
            iface.object = *physicalObject;
            dxfRW writer(output.string().c_str());
            iface.dxfW = &writer;
            if (!writer.write(&iface, DRW::AC1024, binary)
                || !iface.objectWritten)
                return fail("physical base-point record failed DXF serialization");

            dx_data readback;
            readback.sourceFormat = dx_source_format::DXF;
            readback.sourceVersion = DRW::AC1024;
            dx_iface readIface;
            readIface.cData = &readback;
            dxfRW reader(output.string().c_str());
            if (!reader.read(&readIface, false)
                || readback.dynamicBlockObjects.size() != 1u
                || readback.rawDynamicBlockObjects.size() != 1u)
                return fail("physical base-point output failed fresh readback");
            const DRW_DynamicBlockObject& result =
                readback.dynamicBlockObjects.front();
            if (result.handle != physicalObject->handle
                || result.parentHandle != physicalObject->parentHandle
                || result.m_nodeId != physicalObject->m_nodeId
                || result.m_major != 33u || result.m_minor != 29u
                || result.m_valueCode != physicalObject->m_valueCode
                || result.m_elementName != physicalObject->m_elementName
                || result.m_eed1071 != physicalObject->m_eed1071
                || result.m_showProperties != physicalObject->m_showProperties
                || result.m_chainActions != physicalObject->m_chainActions
                || result.m_parameterValue93
                    != physicalObject->m_parameterValue93
                || result.m_parameterValue170
                    != physicalObject->m_parameterValue170
                || result.m_parameterValue171
                    != physicalObject->m_parameterValue171
                || !sameCoord(result.m_defPoint, physicalObject->m_defPoint)
                || !sameCoord(result.m_point, physicalObject->m_point)
                || !sameCoord(result.m_basePoint, physicalObject->m_basePoint)
                || !result.m_bodyFullyDecoded)
                return fail("physical base-point fields changed on DXF readback");
        }
    }
    std::cerr << "AC1024 base-point parameter writer passed for DWG/DXF "
              << "source versions in ASCII/Binary: exact field order, "
              << "destination rollback, same-writer retry, and fresh "
              << "typed/raw readback.\n";
    if (!physicalSource.empty())
        std::cerr << "Physical AC1024 base-point source record also passed "
                  << "ASCII/Binary serialization and typed readback.\n";
    return true;
}

class DynamicBlockAlignmentParameterWriterProbe final : public dx_iface {
public:
    DRW_DynamicBlockObject object;
    bool objectWritten{false};

    void writeObjects() override {
        objectWritten = dxfW != nullptr
            && dxfW->writeDynamicBlockObject(&object);
        if (!objectWritten && dxfW != nullptr)
            dxfW->writeRawDxfObject(nullptr);
    }
};

bool dynamicBlockAlignmentParameterDxfWriter(
        const std::filesystem::path& physicalSource = {}) {
    struct RemoveTemporaryFile {
        std::filesystem::path path;
        ~RemoveTemporaryFile() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    };
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto makeObject = [](bool dxfSource) {
        DRW_DynamicBlockObject object("BLOCKALIGNMENTPARAMETER");
        object.handle = 0x1126u;
        object.parentHandle = 0x110Fu;
        object.m_evalExprParsed = true;
        object.m_parentId = std::numeric_limits<std::uint32_t>::max();
        object.m_major = dxfSource ? 33u : 29u;
        object.m_minor = dxfSource ? 29u : 2u;
        object.m_valueCode = -9999;
        object.m_nodeId = 54u;
        object.m_elementParsed = true;
        object.m_elementName = "Alignment";
        object.m_elementMajor = dxfSource ? 33u : 29u;
        object.m_elementMinor = dxfSource ? 29u : 2u;
        object.m_eed1071 = 0;
        object.m_showProperties = true;
        object.m_chainActions = false;
        object.m_firstPoint = DRW_Coord(1.25, -2.5, 3.75);
        object.m_secondPoint = DRW_Coord(15.0, 4.5, -6.75);
        object.m_twoPointPropertyCodes[0] = {55, -4};
        object.m_twoPointPropertyNames[0] = {"Distance", "Width"};
        object.m_twoPointPropertyCodes[1] = {92};
        object.m_twoPointPropertyNames[1] = {"Angle"};
        object.m_twoPointPropertyCodes[3] = {301, 0};
        object.m_twoPointPropertyNames[3] = {"Position", "Enabled"};
        object.m_propertyStates = {{55, 0, 7, -1}};
        object.m_parameterBaseLocation = 2;
        object.m_alignPerpendicular = true;
        object.m_bodyFullyDecoded = true;
        return object;
    };
    const auto expectedCodes = [](const DRW_DynamicBlockObject& object) {
        std::vector<int> codes{
            5, 330, 100, 90, 98, 99, 100, 300, 98, 99, 1071, 100, 280,
            281, 100, 1010, 1020, 1030, 1011, 1021, 1031, 170, 91, 91,
            91, 91};
        for (std::size_t property = 0u;
             property < object.m_twoPointPropertyCodes.size(); ++property) {
            codes.push_back(171 + static_cast<int>(property));
            for (std::size_t index = 0u;
                 index < object.m_twoPointPropertyCodes[property].size();
                 ++index) {
                codes.push_back(92 + static_cast<int>(property));
                codes.push_back(301 + static_cast<int>(property));
            }
        }
        codes.insert(codes.end(), {177, 100, 280});
        return codes;
    };
    const auto sameCoord = [](const DRW_Coord& lhs, const DRW_Coord& rhs) {
        return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
    };
    const auto matches = [&](const DRW_DynamicBlockObject& source,
                             const DRW_DynamicBlockObject& output) {
        return output.m_recordName == "BLOCKALIGNMENTPARAMETER"
            && output.m_kind
                == DRW_DynamicBlockObject::Kind::AlignmentParameter
            && output.handle == source.handle
            && output.parentHandle == source.parentHandle
            && output.m_bodyFullyDecoded && output.m_evalExprParsed
            && output.m_elementParsed
            && output.m_parentId
                == std::numeric_limits<std::uint32_t>::max()
            && output.m_major == 33u && output.m_minor == 29u
            && output.m_elementMajor == 33u
            && output.m_elementMinor == 29u
            && output.m_nodeId == source.m_nodeId
            && output.m_valueCode == -9999
            && output.m_elementName == source.m_elementName
            && output.m_eed1071 == source.m_eed1071
            && output.m_showProperties == source.m_showProperties
            && output.m_chainActions == source.m_chainActions
            && sameCoord(output.m_firstPoint, source.m_firstPoint)
            && sameCoord(output.m_secondPoint, source.m_secondPoint)
            && output.m_twoPointPropertyCodes
                == source.m_twoPointPropertyCodes
            && output.m_twoPointPropertyNames
                == source.m_twoPointPropertyNames
            && output.m_propertyStates == source.m_propertyStates
            && output.m_parameterBaseLocation
                == source.m_parameterBaseLocation
            && output.m_alignPerpendicular == source.m_alignPerpendicular;
    };
    const auto writeAndRead = [&](DynamicBlockAlignmentParameterWriterProbe& iface,
                                  bool dxfSource, bool binary,
                                  bool testUnknownTail) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-alignment-parameter-"
               + std::to_string(nonce)
               + (dxfSource ? "-dxf" : "-dwg")
               + (binary ? "-bin.dxf" : "-asc.dxf"));
        const RemoveTemporaryFile outputCleanup{output};
        dx_data writeData;
        writeData.sourceFormat = dxfSource ? dx_source_format::DXF
                                           : dx_source_format::DWG;
        writeData.sourceVersion = DRW::AC1024;
        iface.cData = &writeData;
        dxfRW writer(output.string().c_str());
        iface.dxfW = &writer;

        const std::string sentinel =
            "invalid alignment parameter must preserve this\n";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create alignment-parameter sentinel");
        }
        auto& firstPropertyNames = iface.object.m_twoPointPropertyNames[0];
        const std::vector<std::string> originalFirstPropertyNames =
            firstPropertyNames;
        if (firstPropertyNames.empty())
            firstPropertyNames.push_back("unmatched");
        else
            firstPropertyNames.pop_back();
        if (writer.write(&iface, DRW::AC1024, binary)
            || iface.objectWritten)
            return fail("mismatched alignment connection arrays were emitted");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (existing.bad() || preserved != sentinel)
                return fail("failed alignment-parameter write replaced destination");
        }
        firstPropertyNames = originalFirstPropertyNames;
        if (!writer.write(&iface, DRW::AC1024, binary)
            || !iface.objectWritten)
            return fail("corrected alignment-parameter body failed same-writer retry");

        dx_data readback;
        readback.sourceFormat = dx_source_format::DXF;
        readback.sourceVersion = DRW::AC1024;
        dx_iface readIface;
        readIface.cData = &readback;
        dxfRW reader(output.string().c_str());
        if (!reader.read(&readIface, false)
            || readback.dynamicBlockObjects.size() != 1u
            || readback.rawDynamicBlockObjects.size() != 1u
            || !matches(iface.object,
                        readback.dynamicBlockObjects.front()))
            return fail("alignment-parameter failed fresh typed readback");
        const std::vector<int> expected = expectedCodes(iface.object);
        const DRW_RawDxfObject& raw = readback.rawDynamicBlockObjects.front();
        if (raw.groups.size() != expected.size())
            return fail("alignment-parameter group count changed on output");
        for (std::size_t index = 0u; index < expected.size(); ++index) {
            if (raw.groups[index].code() != expected[index])
                return fail("alignment-parameter DXF group order changed");
        }
        if (raw.groups[21].i_val() != 4
            || raw.groups[22].i_val() != iface.object.m_propertyStates[0]
            || raw.groups[25].i_val() != iface.object.m_propertyStates[3])
            return fail("alignment property-state vector changed on output");

        if (testUnknownTail && !binary) {
            std::ifstream input(output, std::ios::binary);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(input, line))
                lines.push_back(line);
            bool inAlignment = false;
            bool inserted = false;
            for (std::size_t index = 0u; index + 1u < lines.size();
                 index += 2u) {
                int code = -1;
                try {
                    code = std::stoi(lines[index]);
                } catch (...) {
                    break;
                }
                if (code == 0) {
                    inAlignment = lines[index + 1u]
                        == "BLOCKALIGNMENTPARAMETER";
                    continue;
                }
                if (inAlignment && code == 100
                    && lines[index + 1u]
                        == "AcDbBlockAlignmentParameter") {
                    lines.insert(lines.begin()
                            + static_cast<std::ptrdiff_t>(index + 4u),
                        {"70", "1"});
                    inserted = true;
                    break;
                }
            }
            if (input.bad() || !inserted)
                return fail("could not add alignment parser tail control");
            const std::filesystem::path tailedOutput =
                output.string() + ".tail.dxf";
            const RemoveTemporaryFile tailedCleanup{tailedOutput};
            {
                std::ofstream tailed(tailedOutput,
                    std::ios::binary | std::ios::trunc);
                for (const std::string& value : lines)
                    tailed << value << '\n';
                if (!tailed)
                    return fail("could not write alignment parser tail control");
            }
            dx_data tailedReadback;
            tailedReadback.sourceFormat = dx_source_format::DXF;
            tailedReadback.sourceVersion = DRW::AC1024;
            dx_iface tailedIface;
            tailedIface.cData = &tailedReadback;
            dxfRW tailedReader(tailedOutput.string().c_str());
            if (!tailedReader.read(&tailedIface, false)
                || tailedReadback.dynamicBlockObjects.size() != 1u
                || tailedReadback.rawDynamicBlockObjects.size() != 1u
                || tailedReadback.dynamicBlockObjects.front().m_bodyFullyDecoded
                || tailedReadback.dynamicBlockObjects.front().m_evalExprParsed
                || tailedReadback.rawDynamicBlockObjects.front().groups.size()
                    != expected.size() + 1u)
                return fail("unknown alignment tail did not remain raw-only");
        }
        return true;
    };

    for (const auto& profile : std::array<std::pair<bool, bool>, 4>{{
             {false, false}, {false, true}, {true, false}, {true, true}}}) {
        DynamicBlockAlignmentParameterWriterProbe iface;
        iface.object = makeObject(profile.first);
        if (!writeAndRead(iface, profile.first, profile.second,
                          profile.first && !profile.second))
            return false;
    }

    if (!physicalSource.empty()) {
        dx_iface sourceReader;
        dx_data source;
        if (!sourceReader.fileImport(physicalSource.string(), &source, false)
            || source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1024)
            return fail("alignment-parameter witness is not an AC1024 DWG");
        std::vector<DRW_DynamicBlockObject> physicalObjects;
        for (const DRW_DynamicBlockObject& object : source.dynamicBlockObjects) {
            if (object.m_recordName != "BLOCKALIGNMENTPARAMETER")
                continue;
            if (object.m_kind
                    != DRW_DynamicBlockObject::Kind::AlignmentParameter
                || !object.m_bodyFullyDecoded || !object.m_evalExprParsed
                || !object.m_elementParsed || object.m_nodeId == 0u)
                return fail("physical alignment parameter is not fully typed");
            physicalObjects.push_back(object);
        }
        if (physicalObjects.size() != 2u)
            return fail("physical source alignment-parameter count changed");
        for (const DRW_DynamicBlockObject& object : physicalObjects) {
            for (const bool binary : {false, true}) {
                DynamicBlockAlignmentParameterWriterProbe iface;
                iface.object = object;
                if (!writeAndRead(iface, false, binary, false))
                    return false;
            }
        }
        std::cerr << "Physical AC1024 alignment parameters passed: 2 source "
                     "objects, exact fields/group order, ASCII/Binary, and "
                     "fresh typed readback.\n";
    }
    std::cerr << "AC1024 alignment-parameter writer passed for DWG/DXF "
                 "source versions in ASCII/Binary: property code/name lists, "
                 "unknown-tail refusal, transactional rollback/retry, and "
                 "fresh typed/raw readback.\n";
    return true;
}

class DynamicBlockFlipActionWriterProbe final : public dx_iface {
public:
    DRW_DynamicBlockObject object;
    bool objectWritten{false};

    void writeObjects() override {
        objectWritten = dxfW != nullptr
            && dxfW->writeDynamicBlockObject(&object);
        if (!objectWritten && dxfW != nullptr)
            dxfW->writeRawDxfObject(nullptr);
    }
};

bool dynamicBlockFlipActionDxfWriter(
        const std::filesystem::path& physicalSource = {}) {
    struct RemoveTemporaryFile {
        std::filesystem::path path;
        ~RemoveTemporaryFile() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    };
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto makeObject = [](bool dxfSource) {
        DRW_DynamicBlockObject object("BLOCKFLIPACTION");
        object.handle = 0x1133u;
        object.parentHandle = 0x110Fu;
        object.m_evalExprParsed = true;
        object.m_parentId = std::numeric_limits<std::uint32_t>::max();
        object.m_major = dxfSource ? 33u : 29u;
        object.m_minor = dxfSource ? 29u : 2u;
        object.m_valueCode = -9999;
        object.m_nodeId = 76u;
        object.m_elementParsed = true;
        object.m_elementName = "FlipHinge";
        object.m_elementMajor = dxfSource ? 33u : 29u;
        object.m_elementMinor = dxfSource ? 29u : 2u;
        object.m_eed1071 = 0;
        object.m_actionCount = 11;
        object.m_actionIndexes = {79, 65, 66, 67, 68, 69, 1, 8, 31, 46, 54};
        object.m_dependencyCount = 27;
        for (std::uint32_t index = 0u; index < 27u; ++index)
            object.m_dependencyHandles.push_back(0x1127u + index);
        object.m_displayLocation = DRW_Coord(35.0, -15.0, 0.0);
        object.m_connectionCodes = {26, 26, 26, 26};
        object.m_connectionNames = {
            "Flip", "UpdatedFlip", "UpdatedBase", "UpdatedEnd"};
        object.m_bodyFullyDecoded = true;
        return object;
    };
    const auto expectedCodes = [](const DRW_DynamicBlockObject& object) {
        std::vector<int> codes{
            5, 330, 100, 90, 98, 99, 100, 300, 98, 99, 1071, 100, 70};
        codes.insert(codes.end(), object.m_actionIndexes.size(), 91);
        codes.push_back(71);
        codes.insert(codes.end(), object.m_dependencyHandles.size(), 330);
        codes.insert(codes.end(), {1010, 1020, 1030, 100,
                                   92, 93, 94, 95, 301, 302, 303, 304});
        return codes;
    };
    const auto sameCoord = [](const DRW_Coord& lhs, const DRW_Coord& rhs) {
        return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
    };
    const auto matches = [&](const DRW_DynamicBlockObject& source,
                             const DRW_DynamicBlockObject& output) {
        return output.m_recordName == "BLOCKFLIPACTION"
            && output.m_kind == DRW_DynamicBlockObject::Kind::FlipAction
            && output.handle == source.handle
            && output.parentHandle == source.parentHandle
            && output.m_bodyFullyDecoded && output.m_evalExprParsed
            && output.m_elementParsed
            && output.m_parentId
                == std::numeric_limits<std::uint32_t>::max()
            && output.m_major == 33u && output.m_minor == 29u
            && output.m_elementMajor == 33u
            && output.m_elementMinor == 29u
            && output.m_nodeId == source.m_nodeId
            && output.m_valueCode == -9999
            && output.m_elementName == source.m_elementName
            && output.m_eed1071 == source.m_eed1071
            && output.m_actionCount == source.m_actionCount
            && output.m_actionIndexes == source.m_actionIndexes
            && output.m_dependencyCount == source.m_dependencyCount
            && output.m_dependencyHandles == source.m_dependencyHandles
            && sameCoord(output.m_displayLocation, source.m_displayLocation)
            && output.m_connectionCodes == source.m_connectionCodes
            && output.m_connectionNames == source.m_connectionNames;
    };
    const auto writeAndRead = [&](DynamicBlockFlipActionWriterProbe& iface,
                                  bool dxfSource, bool binary,
                                  bool testUnknownTail) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-flip-action-" + std::to_string(nonce)
               + (dxfSource ? "-dxf" : "-dwg")
               + (binary ? "-bin.dxf" : "-asc.dxf"));
        const RemoveTemporaryFile outputCleanup{output};
        dx_data writeData;
        writeData.sourceFormat = dxfSource ? dx_source_format::DXF
                                           : dx_source_format::DWG;
        writeData.sourceVersion = DRW::AC1024;
        iface.cData = &writeData;
        dxfRW writer(output.string().c_str());
        iface.dxfW = &writer;

        const std::string sentinel =
            "invalid flip action must preserve this\n";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create flip-action sentinel");
        }
        const std::vector<std::uint32_t> originalDependencies =
            iface.object.m_dependencyHandles;
        iface.object.m_dependencyHandles.pop_back();
        if (writer.write(&iface, DRW::AC1024, binary)
            || iface.objectWritten)
            return fail("mismatched flip-action dependency count was emitted");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (existing.bad() || preserved != sentinel)
                return fail("failed flip-action write replaced destination");
        }
        iface.object.m_dependencyHandles = originalDependencies;
        if (!writer.write(&iface, DRW::AC1024, binary)
            || !iface.objectWritten)
            return fail("corrected flip-action failed same-writer retry");

        dx_data readback;
        readback.sourceFormat = dx_source_format::DXF;
        readback.sourceVersion = DRW::AC1024;
        dx_iface readIface;
        readIface.cData = &readback;
        dxfRW reader(output.string().c_str());
        if (!reader.read(&readIface, false)
            || readback.dynamicBlockObjects.size() != 1u
            || readback.rawDynamicBlockObjects.size() != 1u
            || !matches(iface.object,
                        readback.dynamicBlockObjects.front()))
            return fail("flip-action failed fresh typed readback");
        const std::vector<int> expected = expectedCodes(iface.object);
        const DRW_RawDxfObject& raw = readback.rawDynamicBlockObjects.front();
        if (raw.groups.size() != expected.size())
            return fail("flip-action group count changed on output");
        for (std::size_t index = 0u; index < expected.size(); ++index) {
            if (raw.groups[index].code() != expected[index])
                return fail("flip-action DXF group order changed");
        }
        std::size_t field = 12u;
        if (raw.groups[field++].i_val() != iface.object.m_actionCount)
            return fail("flip-action group 70 action count changed");
        for (const std::int32_t actionIndex : iface.object.m_actionIndexes) {
            if (raw.groups[field++].i_val() != actionIndex)
                return fail("flip-action group 91 index changed");
        }
        if (raw.groups[field++].i_val() != iface.object.m_dependencyCount)
            return fail("flip-action group 71 dependency count changed");
        field += iface.object.m_dependencyHandles.size();
        if (raw.groups[field++].d_val() != iface.object.m_displayLocation.x
            || raw.groups[field++].d_val()
                != iface.object.m_displayLocation.y
            || raw.groups[field].d_val() != iface.object.m_displayLocation.z)
            return fail("flip-action display location changed on output");
        if (testUnknownTail && !binary) {
            std::ifstream input(output, std::ios::binary);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(input, line))
                lines.push_back(line);
            bool inFlipAction = false;
            bool inserted = false;
            for (std::size_t index = 0u; index + 1u < lines.size();
                 index += 2u) {
                int code = -1;
                try {
                    code = std::stoi(lines[index]);
                } catch (...) {
                    break;
                }
                if (code == 0) {
                    inFlipAction = lines[index + 1u] == "BLOCKFLIPACTION";
                    continue;
                }
                if (inFlipAction && code == 304) {
                    lines.insert(lines.begin()
                            + static_cast<std::ptrdiff_t>(index + 2u),
                        {"70", "1"});
                    inserted = true;
                    break;
                }
            }
            if (input.bad() || !inserted)
                return fail("could not add flip-action parser tail control");
            const std::filesystem::path tailedOutput =
                output.string() + ".tail.dxf";
            const RemoveTemporaryFile tailedCleanup{tailedOutput};
            {
                std::ofstream tailed(tailedOutput,
                    std::ios::binary | std::ios::trunc);
                for (const std::string& value : lines)
                    tailed << value << '\n';
                if (!tailed)
                    return fail("could not write flip-action parser tail control");
            }
            dx_data tailedReadback;
            tailedReadback.sourceFormat = dx_source_format::DXF;
            tailedReadback.sourceVersion = DRW::AC1024;
            dx_iface tailedIface;
            tailedIface.cData = &tailedReadback;
            dxfRW tailedReader(tailedOutput.string().c_str());
            if (!tailedReader.read(&tailedIface, false)
                || tailedReadback.dynamicBlockObjects.size() != 1u
                || tailedReadback.rawDynamicBlockObjects.size() != 1u
                || tailedReadback.dynamicBlockObjects.front().m_bodyFullyDecoded
                || tailedReadback.dynamicBlockObjects.front().m_evalExprParsed
                || tailedReadback.rawDynamicBlockObjects.front().groups.size()
                    != expected.size() + 1u)
                return fail("unknown flip-action tail did not remain raw-only");
        }
        return true;
    };

    for (const auto& profile : std::array<std::pair<bool, bool>, 4>{{
             {false, false}, {false, true}, {true, false}, {true, true}}}) {
        DynamicBlockFlipActionWriterProbe iface;
        iface.object = makeObject(profile.first);
        if (!writeAndRead(iface, profile.first, profile.second,
                          profile.first && !profile.second))
            return false;
    }

    if (!physicalSource.empty()) {
        dx_iface sourceReader;
        dx_data source;
        if (!sourceReader.fileImport(physicalSource.string(), &source, false)
            || source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1024)
            return fail("flip-action witness is not an AC1024 DWG");
        std::vector<DRW_DynamicBlockObject> physicalObjects;
        for (const DRW_DynamicBlockObject& object : source.dynamicBlockObjects) {
            if (object.m_recordName != "BLOCKFLIPACTION")
                continue;
            if (object.m_kind != DRW_DynamicBlockObject::Kind::FlipAction
                || !object.m_bodyFullyDecoded || !object.m_evalExprParsed
                || !object.m_elementParsed || object.m_actionCount < 0
                || object.m_dependencyCount < 0
                || object.m_actionIndexes.size()
                    != static_cast<std::size_t>(object.m_actionCount)
                || object.m_dependencyHandles.size()
                    != static_cast<std::size_t>(object.m_dependencyCount)
                || object.m_connectionCodes.size() != 4u
                || object.m_connectionNames.size() != 4u)
                return fail("physical flip action is not fully typed");
            if ((object.m_elementName == "FlipHinge"
                    || object.m_elementName == "FlipSwing")
                && (object.m_actionCount != 11
                    || object.m_dependencyCount != 27))
                return fail("physical flip hinge/swing action counts changed");
            if (object.m_elementName == "Flip Window"
                && (object.m_actionCount != 0
                    || object.m_dependencyCount != 2))
                return fail("physical flip window action counts changed");
            physicalObjects.push_back(object);
        }
        if (physicalObjects.size() != 3u)
            return fail("physical source flip-action count changed");
        for (const DRW_DynamicBlockObject& object : physicalObjects) {
            for (const bool binary : {false, true}) {
                DynamicBlockFlipActionWriterProbe iface;
                iface.object = object;
                if (!writeAndRead(iface, false, binary, false))
                    return false;
            }
        }
        std::cerr << "Physical AC1024 flip actions passed: 3 source objects, "
                     "action/dependency references, all four connections, "
                     "ASCII/Binary, and fresh typed readback.\n";
    }
    std::cerr << "AC1024 flip-action writer passed for DWG/DXF source "
                 "versions in ASCII/Binary: exact field order, raw-only "
                 "unknown tails, transactional rollback/retry, and fresh "
                 "typed/raw readback.\n";
    return true;
}

class DynamicBlockActionWriterProbe final : public dx_iface {
public:
    DRW_DynamicBlockObject object;
    bool objectWritten{false};

    void writeObjects() override {
        objectWritten = dxfW != nullptr
            && dxfW->writeDynamicBlockObject(&object);
        if (!objectWritten && dxfW != nullptr)
            dxfW->writeRawDxfObject(nullptr);
    }
};

bool dynamicBlockActionDxfWriter(
        const std::filesystem::path& physicalSource = {}) {
    struct RemoveTemporaryFile {
        std::filesystem::path path;
        ~RemoveTemporaryFile() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    };
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    using Kind = DRW_DynamicBlockObject::Kind;
    const auto recordName = [](Kind kind) {
        switch (kind) {
        case Kind::MoveAction:
            return "BLOCKMOVEACTION";
        case Kind::ScaleAction:
            return "BLOCKSCALEACTION";
        case Kind::StretchAction:
            return "BLOCKSTRETCHACTION";
        default:
            return "";
        }
    };
    const std::array<Kind, 3> actionKinds{{
        Kind::MoveAction, Kind::ScaleAction, Kind::StretchAction}};
    const auto makeObject = [&](Kind kind, bool dxfSource) {
        DRW_DynamicBlockObject object(recordName(kind));
        object.handle = kind == Kind::MoveAction ? 0x1134u
            : kind == Kind::ScaleAction ? 0x1135u : 0x1136u;
        object.parentHandle = 0x110Fu;
        object.m_evalExprParsed = true;
        object.m_parentId = std::numeric_limits<std::uint32_t>::max();
        object.m_major = dxfSource ? 33u : 29u;
        object.m_minor = dxfSource ? 29u : 2u;
        object.m_valueCode = -9999;
        object.m_nodeId = 81u + static_cast<std::uint32_t>(kind);
        object.m_elementParsed = true;
        object.m_elementName = kind == Kind::MoveAction ? "MoveHinge"
            : kind == Kind::ScaleAction ? "ScaleArc" : "Stretch0";
        object.m_elementMajor = dxfSource ? 33u : 29u;
        object.m_elementMinor = dxfSource ? 29u : 2u;
        object.m_actionCount = kind == Kind::ScaleAction ? 0
            : kind == Kind::MoveAction ? 3 : 2;
        for (std::int32_t index = 0; index < object.m_actionCount; ++index)
            object.m_actionIndexes.push_back(17 + index * 7);
        object.m_dependencyCount = kind == Kind::ScaleAction ? 4
            : kind == Kind::MoveAction ? 2 : 1;
        for (std::int32_t index = 0;
             index < object.m_dependencyCount; ++index)
            object.m_dependencyHandles.push_back(
                0x1127u + static_cast<std::uint32_t>(index));
        object.m_displayLocation = DRW_Coord(45.0, -15.0, 0.0);
        object.m_bodyFullyDecoded = true;
        if (kind == Kind::MoveAction) {
            object.m_connectionCodes = {1, 8};
            object.m_connectionNames = {"EndXDelta", "EndYDelta"};
            object.m_actionOffsetX = 0.5;
            object.m_actionOffsetY = 0.0;
        } else if (kind == Kind::ScaleAction) {
            object.m_baseConnectionCodes = {1, 1};
            object.m_baseConnectionNames = {"Scale", "XScale"};
            object.m_scaleOffset = DRW_Coord(0.0, 0.0, 0.0);
            object.m_scaleDependent = true;
            object.m_scaleBasePoint = DRW_Coord(1.0, 2.0, 0.0);
            object.m_scaleConnectionCodes = {1, 1, 1};
            object.m_scaleConnectionNames = {"Scale", "XScale", "YScale"};
        } else {
            object.m_connectionCodes = {1, 8};
            object.m_connectionNames = {"EndXDelta", "EndYDelta"};
            object.m_stretchPointCount = 2;
            object.m_stretchPoints = {
                DRW_Coord(34.5, 4.5, 0.0), DRW_Coord(26.0, -6.5, 0.0)};
            object.m_handleReferenceCount = 2;
            object.m_handleReferenceHandles = {0x1143u, 0x1144u};
            object.m_handleReferenceIndexCounts = {2, 1};
            object.m_handleReferenceIndexes = {{1, 2}, {0}};
            object.m_codeReferenceCount = 1;
            object.m_codeReferenceCodes = {31};
            object.m_codeReferenceIndexCounts = {2};
            object.m_codeReferenceIndexes = {{1, 2}};
            object.m_actionOffsetX = 1.0;
            object.m_actionOffsetY = 0.0;
        }
        return object;
    };
    const auto expectedCodes = [](const DRW_DynamicBlockObject& object) {
        std::vector<int> codes{
            5, 330, 100, 90, 98, 99, 100, 300, 98, 99, 1071, 100, 70};
        codes.insert(codes.end(), object.m_actionIndexes.size(), 91);
        codes.push_back(71);
        codes.insert(codes.end(), object.m_dependencyHandles.size(), 330);
        codes.insert(codes.end(), {1010, 1020, 1030, 100});
        if (object.m_kind == Kind::MoveAction) {
            codes.insert(codes.end(), {92, 301, 93, 302, 140, 141, 280});
        } else if (object.m_kind == Kind::ScaleAction) {
            codes.insert(codes.end(), {
                92, 93, 301, 302, 1011, 1021, 1031, 280,
                1012, 1022, 1032, 100, 94, 95, 96, 303, 304, 305});
        } else {
            codes.insert(codes.end(), {92, 301, 93, 302, 72});
            for (std::size_t index = 0u;
                 index < object.m_stretchPoints.size(); ++index)
                codes.insert(codes.end(), {1011, 1021});
            codes.push_back(73);
            for (std::size_t index = 0u;
                 index < object.m_handleReferenceHandles.size(); ++index) {
                codes.push_back(331);
                codes.push_back(74);
                codes.insert(codes.end(),
                    object.m_handleReferenceIndexes[index].size(), 94);
            }
            codes.push_back(75);
            for (std::size_t index = 0u;
                 index < object.m_codeReferenceCodes.size(); ++index) {
                codes.push_back(95);
                codes.push_back(76);
                codes.insert(codes.end(),
                    object.m_codeReferenceIndexes[index].size(), 94);
            }
            codes.insert(codes.end(), {140, 141, 280});
        }
        return codes;
    };
    const auto sameCoord = [](const DRW_Coord& lhs, const DRW_Coord& rhs) {
        return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
    };
    const auto matches = [&](const DRW_DynamicBlockObject& source,
                             const DRW_DynamicBlockObject& output) {
        if (output.m_recordName != source.m_recordName
            || output.m_kind != source.m_kind
            || output.handle != source.handle
            || output.parentHandle != source.parentHandle
            || !output.m_bodyFullyDecoded || !output.m_evalExprParsed
            || !output.m_elementParsed
            || output.m_parentId
                != std::numeric_limits<std::uint32_t>::max()
            || output.m_major != 33u || output.m_minor != 29u
            || output.m_elementMajor != 33u
            || output.m_elementMinor != 29u
            || output.m_nodeId != source.m_nodeId
            || output.m_valueCode != -9999
            || output.m_elementName != source.m_elementName
            || output.m_eed1071 != source.m_eed1071
            || output.m_actionCount != source.m_actionCount
            || output.m_actionIndexes != source.m_actionIndexes
            || output.m_dependencyCount != source.m_dependencyCount
            || output.m_dependencyHandles != source.m_dependencyHandles
            || !sameCoord(output.m_displayLocation, source.m_displayLocation))
            return false;
        if (source.m_kind == Kind::MoveAction)
            return output.m_connectionCodes == source.m_connectionCodes
                && output.m_connectionNames == source.m_connectionNames
                && output.m_actionOffsetX == source.m_actionOffsetX
                && output.m_actionOffsetY == source.m_actionOffsetY;
        if (source.m_kind == Kind::ScaleAction)
            return output.m_baseConnectionCodes
                    == source.m_baseConnectionCodes
                && output.m_baseConnectionNames
                    == source.m_baseConnectionNames
                && sameCoord(output.m_scaleOffset, source.m_scaleOffset)
                && output.m_scaleDependent == source.m_scaleDependent
                && sameCoord(output.m_scaleBasePoint,
                             source.m_scaleBasePoint)
                && output.m_scaleConnectionCodes
                    == source.m_scaleConnectionCodes
                && output.m_scaleConnectionNames
                    == source.m_scaleConnectionNames;
        return output.m_connectionCodes == source.m_connectionCodes
            && output.m_connectionNames == source.m_connectionNames
            && output.m_stretchPointCount == source.m_stretchPointCount
            && output.m_stretchPoints.size() == source.m_stretchPoints.size()
            && std::equal(output.m_stretchPoints.begin(),
                output.m_stretchPoints.end(), source.m_stretchPoints.begin(),
                sameCoord)
            && output.m_handleReferenceCount
                == source.m_handleReferenceCount
            && output.m_handleReferenceHandles
                == source.m_handleReferenceHandles
            && output.m_handleReferenceIndexCounts
                == source.m_handleReferenceIndexCounts
            && output.m_handleReferenceIndexes
                == source.m_handleReferenceIndexes
            && output.m_codeReferenceCount == source.m_codeReferenceCount
            && output.m_codeReferenceCodes == source.m_codeReferenceCodes
            && output.m_codeReferenceIndexCounts
                == source.m_codeReferenceIndexCounts
            && output.m_codeReferenceIndexes
                == source.m_codeReferenceIndexes
            && output.m_actionOffsetX == source.m_actionOffsetX
            && output.m_actionOffsetY == source.m_actionOffsetY;
    };
    const auto writeAndRead = [&](DynamicBlockActionWriterProbe& iface,
                                  bool dxfSource, bool binary,
                                  bool testUnknownTail) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-action-" + std::to_string(nonce)
               + "-" + iface.object.m_recordName
               + (dxfSource ? "-dxf" : "-dwg")
               + (binary ? "-bin.dxf" : "-asc.dxf"));
        const RemoveTemporaryFile outputCleanup{output};
        dx_data writeData;
        writeData.sourceFormat = dxfSource ? dx_source_format::DXF
                                           : dx_source_format::DWG;
        writeData.sourceVersion = DRW::AC1024;
        iface.cData = &writeData;
        dxfRW writer(output.string().c_str());
        iface.dxfW = &writer;

        const std::string sentinel =
            "invalid dynamic action must preserve this\n";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create dynamic-action sentinel");
        }
        const auto originalDependencies = iface.object.m_dependencyHandles;
        iface.object.m_dependencyHandles.pop_back();
        if (writer.write(&iface, DRW::AC1024, binary) || iface.objectWritten)
            return fail("mismatched action dependency count was emitted");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (existing.bad() || preserved != sentinel)
                return fail("failed dynamic-action write replaced destination");
        }
        iface.object.m_dependencyHandles = originalDependencies;
        iface.object.m_angleOffset = 0.25;
        if (writer.write(&iface, DRW::AC1024, binary) || iface.objectWritten)
            return fail("unrepresentable action angle offset was emitted");
        iface.object.m_angleOffset = 0.0;
        if (iface.object.m_kind == Kind::StretchAction) {
            const std::int32_t indexCount =
                iface.object.m_handleReferenceIndexCounts.front();
            iface.object.m_handleReferenceIndexCounts.front() = indexCount + 1;
            if (writer.write(&iface, DRW::AC1024, binary)
                || iface.objectWritten)
                return fail("mismatched stretch index count was emitted");
            iface.object.m_handleReferenceIndexCounts.front() = indexCount;
        }
        if (!writer.write(&iface, DRW::AC1024, binary) || !iface.objectWritten)
            return fail("corrected dynamic-action write failed same-writer retry");

        dx_data readback;
        readback.sourceFormat = dx_source_format::DXF;
        readback.sourceVersion = DRW::AC1024;
        dx_iface readIface;
        readIface.cData = &readback;
        dxfRW reader(output.string().c_str());
        if (!reader.read(&readIface, false))
            return fail("dynamic-action DXF read failed for "
                + iface.object.m_recordName);
        if (readback.dynamicBlockObjects.size() != 1u
            || readback.rawDynamicBlockObjects.size() != 1u)
            return fail("dynamic action callback count changed for "
                + iface.object.m_recordName);
        if (!matches(iface.object, readback.dynamicBlockObjects.front())) {
            std::cerr << "Action readback mismatch: " << iface.object.m_recordName
                      << " body="
                      << readback.dynamicBlockObjects.front().m_bodyFullyDecoded
                      << " groups="
                      << readback.rawDynamicBlockObjects.front().groups.size()
                      << '\n';
            return fail("dynamic action fields changed on fresh readback for "
                + iface.object.m_recordName);
        }
        const std::vector<int> expected = expectedCodes(iface.object);
        const DRW_RawDxfObject& raw = readback.rawDynamicBlockObjects.front();
        if (raw.groups.size() != expected.size())
            return fail("dynamic-action group count changed on output");
        for (std::size_t index = 0u; index < expected.size(); ++index) {
            if (raw.groups[index].code() != expected[index])
                return fail("dynamic-action DXF group order changed");
        }
        if (testUnknownTail && !binary) {
            std::ifstream input(output, std::ios::binary);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(input, line))
                lines.push_back(line);
            bool inTarget = false;
            bool inserted = false;
            for (std::size_t index = 0u; index + 1u < lines.size();
                 index += 2u) {
                int code = -1;
                try {
                    code = std::stoi(lines[index]);
                } catch (...) {
                    break;
                }
                if (code == 0) {
                    inTarget = lines[index + 1u] == iface.object.m_recordName;
                    continue;
                }
                if (inTarget && code == 280) {
                    lines.insert(lines.begin()
                            + static_cast<std::ptrdiff_t>(index + 2u),
                        {"70", "1"});
                    inserted = true;
                    break;
                }
            }
            if (input.bad() || !inserted)
                return fail("could not add action parser tail control");
            const std::filesystem::path tailedOutput =
                output.string() + ".tail.dxf";
            const RemoveTemporaryFile tailedCleanup{tailedOutput};
            {
                std::ofstream tailed(tailedOutput,
                    std::ios::binary | std::ios::trunc);
                for (const std::string& value : lines)
                    tailed << value << '\n';
                if (!tailed)
                    return fail("could not write action parser tail control");
            }
            dx_data tailedData;
            tailedData.sourceFormat = dx_source_format::DXF;
            tailedData.sourceVersion = DRW::AC1024;
            dx_iface tailedIface;
            tailedIface.cData = &tailedData;
            dxfRW tailedReader(tailedOutput.string().c_str());
            if (!tailedReader.read(&tailedIface, false)
                || tailedData.dynamicBlockObjects.size() != 1u
                || tailedData.rawDynamicBlockObjects.size() != 1u
                || tailedData.dynamicBlockObjects.front().m_bodyFullyDecoded
                || tailedData.dynamicBlockObjects.front().m_evalExprParsed
                || tailedData.rawDynamicBlockObjects.front().groups.size()
                    != expected.size() + 1u)
                return fail("unknown action tail did not remain raw-only");
        }
        return true;
    };

    for (const Kind kind : actionKinds) {
        for (const auto& profile : std::array<std::pair<bool, bool>, 4>{{
                 {false, false}, {false, true}, {true, false}, {true, true}}}) {
            DynamicBlockActionWriterProbe iface;
            iface.object = makeObject(kind, profile.first);
            if (!writeAndRead(iface, profile.first, profile.second,
                              profile.first && !profile.second))
                return false;
        }
    }

    if (!physicalSource.empty()) {
        dx_iface sourceReader;
        dx_data source;
        if (!sourceReader.fileImport(physicalSource.string(), &source, false)
            || source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1024)
            return fail("dynamic-action witness is not an AC1024 DWG");
        std::array<std::vector<DRW_DynamicBlockObject>, 3> physicalObjects;
        for (const DRW_DynamicBlockObject& object : source.dynamicBlockObjects) {
            const auto kind = object.m_kind;
            const auto found = std::find(actionKinds.begin(),
                                         actionKinds.end(), kind);
            if (found == actionKinds.end())
                continue;
            const std::size_t actionIndex = static_cast<std::size_t>(
                std::distance(actionKinds.begin(), found));
            if (object.m_recordName != recordName(kind)
                || !object.m_bodyFullyDecoded || !object.m_evalExprParsed
                || !object.m_elementParsed || object.m_actionCount < 0
                || object.m_dependencyCount <= 0
                || object.m_actionIndexes.size()
                    != static_cast<std::size_t>(object.m_actionCount)
                || object.m_dependencyHandles.size()
                    != static_cast<std::size_t>(object.m_dependencyCount)
                || !std::isfinite(object.m_displayLocation.x)
                || !std::isfinite(object.m_displayLocation.y)
                || !std::isfinite(object.m_displayLocation.z)
                || object.m_angleOffset != 0.0)
                return fail("physical dynamic action is not fully typed");
            physicalObjects[actionIndex].push_back(object);
        }
        const std::array<std::size_t, 3> expectedCounts{{2u, 1u, 6u}};
        for (std::size_t index = 0u; index < expectedCounts.size(); ++index) {
            if (physicalObjects[index].size() != expectedCounts[index])
                return fail("physical action source record count changed");
            for (const DRW_DynamicBlockObject& object : physicalObjects[index]) {
                for (const bool binary : {false, true}) {
                    DynamicBlockActionWriterProbe iface;
                    iface.object = object;
                    if (!writeAndRead(iface, false, binary, false))
                        return false;
                }
            }
        }
        std::cerr << "Physical AC1024 dynamic actions passed: 2 move, 1 scale, "
                     "6 stretch records, nested references, ASCII/Binary, "
                     "and fresh typed readback.\n";
    }
    std::cerr << "AC1024 Move/Scale/Stretch action writers passed in "
                 "ASCII/Binary: exact fields, raw-only unknown tails, "
                 "rollback/retry, and fresh typed readback.\n";
    return true;
}
}
