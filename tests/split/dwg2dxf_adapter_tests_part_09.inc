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
bool dynamicBlockLookupActionDxfWriter(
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
    const auto makeObject = []() {
        DRW_DynamicBlockObject object("BLOCKLOOKUPACTION");
        object.handle = 0xE351u;
        object.parentHandle = 0xE352u;
        object.m_evalExprParsed = true;
        object.m_parentId = std::numeric_limits<std::uint32_t>::max();
        object.m_major = 29u;
        object.m_minor = 2u;
        object.m_valueCode = -9999;
        object.m_nodeId = 0xE353u;
        object.m_elementParsed = true;
        object.m_elementName = "LookupTable";
        object.m_elementMajor = 29u;
        object.m_elementMinor = 2u;
        object.m_eed1071 = 7;
        object.m_actionCount = 2;
        object.m_actionIndexes = {4, 9};
        object.m_dependencyCount = 2;
        object.m_dependencyHandles = {0xE360u, 0xE361u};
        object.m_displayLocation = DRW_Coord(8.5, -3.25, 0.0);
        object.m_lookupRowCount = 2;
        object.m_lookupColumnCount = 2;
        object.m_lookupExpressions = {"A=1", "B=2", "A=3", "B=4"};
        object.m_lookupConnectionCodes = {{1, 2, 3}, {4, 5, 6}};
        object.m_lookupConnectionNames = {
            {"UnmatchedA", "ConnectionA"},
            {"UnmatchedB", "ConnectionB"}};
        object.m_lookupEntryFlags282 = {true, false};
        object.m_lookupEntryFlags281 = {false, true};
        object.m_lookupFlag280 = true;
        object.m_bodyFullyDecoded = true;
        return object;
    };
    const auto expectedCodes = [](const DRW_DynamicBlockObject& object) {
        std::vector<int> codes{
            5, 330, 100, 90, 98, 99, 100, 300, 98, 99, 1071, 100, 70};
        codes.insert(codes.end(), object.m_actionIndexes.size(), 91);
        codes.push_back(71);
        codes.insert(codes.end(), object.m_dependencyHandles.size(), 330);
        codes.insert(codes.end(), {1010, 1020, 1030, 100, 92, 93, 301});
        codes.insert(codes.end(), object.m_lookupExpressions.size(), 302);
        for (std::size_t column = 0u;
             column < object.m_lookupConnectionCodes.size(); ++column)
            codes.insert(codes.end(), {303, 94, 95, 96, 282, 305, 281, 304});
        codes.push_back(280);
        return codes;
    };
    const auto sameCoord = [](const DRW_Coord& lhs, const DRW_Coord& rhs) {
        return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
    };
    const auto matches = [&](const DRW_DynamicBlockObject& source,
                             const DRW_DynamicBlockObject& output) {
        return output.m_recordName == source.m_recordName
            && output.m_kind == DRW_DynamicBlockObject::Kind::LookupAction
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
            && !output.m_hasValueDouble
            && output.m_elementName == source.m_elementName
            && output.m_eed1071 == source.m_eed1071
            && output.m_actionCount == source.m_actionCount
            && output.m_actionIndexes == source.m_actionIndexes
            && output.m_dependencyCount == source.m_dependencyCount
            && output.m_dependencyHandles == source.m_dependencyHandles
            && sameCoord(output.m_displayLocation, source.m_displayLocation)
            && output.m_lookupRowCount == source.m_lookupRowCount
            && output.m_lookupColumnCount == source.m_lookupColumnCount
            && output.m_lookupExpressions == source.m_lookupExpressions
            && output.m_lookupConnectionCodes
                == source.m_lookupConnectionCodes
            && output.m_lookupConnectionNames
                == source.m_lookupConnectionNames
            && output.m_lookupEntryFlags282 == source.m_lookupEntryFlags282
            && output.m_lookupEntryFlags281 == source.m_lookupEntryFlags281
            && output.m_lookupFlag280 == source.m_lookupFlag280;
    };
    const auto writeAndRead = [&](const DRW_DynamicBlockObject& object,
                                  bool binary) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-lookup-action-" + std::to_string(nonce)
               + (binary ? "-bin.dxf" : "-asc.dxf"));
        const RemoveTemporaryFile outputCleanup{output};
        DynamicBlockActionWriterProbe iface;
        iface.object = object;
        dx_data writeData;
        writeData.sourceFormat = dx_source_format::DWG;
        writeData.sourceVersion = DRW::AC1024;
        iface.cData = &writeData;
        dxfRW writer(output.string().c_str());
        iface.dxfW = &writer;

        const std::string sentinel =
            "invalid lookup action must preserve this\n";
        {
            std::ofstream existing(output,
                std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create lookup-action sentinel");
        }
        iface.object.m_lookupConnectionCodes.front().pop_back();
        if (writer.write(&iface, DRW::AC1024, binary) || iface.objectWritten)
            return fail("mismatched lookup-column metadata was emitted");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (existing.bad() || preserved != sentinel)
                return fail("failed lookup-action write replaced destination");
        }
        iface.object = object;
        if (!writer.write(&iface, DRW::AC1024, binary)
            || !iface.objectWritten) {
            std::cerr << "lookup-action writer admission: handle="
                      << object.handle << " owner=" << object.parentHandle
                      << " body=" << object.m_bodyFullyDecoded
                      << " eval=" << object.m_evalExprParsed
                      << " element=" << object.m_elementParsed
                      << " parentId=" << object.m_parentId
                      << " evalVersion=" << object.m_major << '/'
                      << object.m_minor << " elementVersion="
                      << object.m_elementMajor << '/'
                      << object.m_elementMinor << " value="
                      << object.m_valueCode << '/' << object.m_hasValueDouble
                      << '/' << object.m_valueDouble << " node="
                      << object.m_nodeId << " actions=" << object.m_actionCount
                      << '/' << object.m_actionIndexes.size()
                      << " deps=" << object.m_dependencyCount << '/'
                      << object.m_dependencyHandles.size()
                      << " reactors=" << object.reactorHandles.size()
                      << " appData=" << object.appData.size()
                      << " extData=" << object.extData.size()
                      << " xdict=" << object.xDictHandle
                      << " grid=" << object.m_lookupRowCount << 'x'
                      << object.m_lookupColumnCount << '/'
                      << object.m_lookupExpressions.size()
                      << " columns=" << object.m_lookupConnectionCodes.size()
                      << '/' << object.m_lookupConnectionNames.size()
                      << '/' << object.m_lookupEntryFlags282.size()
                      << '/' << object.m_lookupEntryFlags281.size() << '\n';
            return fail("corrected lookup-action write failed same-writer retry");
        }

        dx_data readback;
        readback.sourceFormat = dx_source_format::DXF;
        readback.sourceVersion = DRW::AC1024;
        dx_iface readIface;
        readIface.cData = &readback;
        dxfRW reader(output.string().c_str());
        if (!reader.read(&readIface, false)
            || readback.dynamicBlockObjects.size() != 1u
            || readback.rawDynamicBlockObjects.size() != 1u
            || !matches(object, readback.dynamicBlockObjects.front()))
            return fail("lookup-action typed readback changed fields");
        const std::vector<int> expected = expectedCodes(object);
        const DRW_RawDxfObject& raw = readback.rawDynamicBlockObjects.front();
        if (raw.groups.size() != expected.size())
            return fail("lookup-action output group count changed");
        for (std::size_t index = 0u; index < expected.size(); ++index) {
            if (raw.groups[index].code() != expected[index])
                return fail("lookup-action exact DXF field order changed");
        }
        if (!binary) {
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
                    inTarget = lines[index + 1u] == "BLOCKLOOKUPACTION";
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
                return fail("could not add lookup-action tail control");
            const std::filesystem::path tailedOutput =
                output.string() + ".tail.dxf";
            const RemoveTemporaryFile tailedCleanup{tailedOutput};
            {
                std::ofstream tailed(tailedOutput,
                    std::ios::binary | std::ios::trunc);
                for (const std::string& value : lines)
                    tailed << value << '\n';
                if (!tailed)
                    return fail("could not write lookup-action tail control");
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
                return fail("unknown lookup-action tail did not remain raw-only");
        }
        return true;
    };

    const DRW_DynamicBlockObject generated = makeObject();
    for (const bool binary : {false, true}) {
        if (!writeAndRead(generated, binary))
            return false;
    }

    if (!physicalSource.empty()) {
        dx_data source;
        dx_iface sourceReader;
        if (!sourceReader.fileImport(physicalSource.string(), &source, false)
            || source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1024
            || source.dwgReadOutcome.observations.objectParseFailures != 0u)
            return fail("lookup-action witness is not a complete AC1024 read");
        std::size_t count = 0u;
        for (const DRW_DynamicBlockObject& object : source.dynamicBlockObjects) {
            if (object.m_recordName != "BLOCKLOOKUPACTION")
                continue;
            if (object.m_kind != DRW_DynamicBlockObject::Kind::LookupAction
                || object.handle != 0x22Fu || object.parentHandle != 0x201u
                || !object.m_bodyFullyDecoded || !object.m_evalExprParsed
                || !object.m_elementParsed
                || object.m_major != 29u || object.m_minor != 37u
                || object.m_elementMajor != 29u
                || object.m_elementMinor != 37u
                || object.m_lookupRowCount != 41
                || object.m_lookupColumnCount != 7
                || object.m_lookupExpressions.size()
                    != static_cast<std::size_t>(object.m_lookupRowCount)
                        * static_cast<std::size_t>(object.m_lookupColumnCount))
                return fail("physical lookup action escaped the decoded profile");
            ++count;
            for (const bool binary : {false, true}) {
                if (!writeAndRead(object, binary))
                    return false;
            }
        }
        if (count != 1u)
            return fail("AC1024 lookup-action witness record count changed");
        std::cerr << "Physical AC1024 BLOCKLOOKUPACTION passed record output, "
                     "ASCII/Binary field-order proof, and fresh typed readback.\n";
    }
    std::cerr << "AC1024 BLOCKLOOKUPACTION writer passed ASCII/Binary "
                 "rollback, same-writer retry, exact fields, and readback.\n";
    return true;
}

class DynamicBlockTwoPointParameterWriterProbe final : public dx_iface {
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

bool dynamicBlockTwoPointParameterDxfWriter(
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
    const auto makeObject = [](DRW_DynamicBlockObject::Kind kind,
                               bool dxfSource) {
        const char* recordName = kind
                == DRW_DynamicBlockObject::Kind::FlipParameter
            ? "BLOCKFLIPPARAMETER"
            : kind == DRW_DynamicBlockObject::Kind::LinearParameter
                ? "BLOCKLINEARPARAMETER"
                : kind == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                    ? "BLOCKHORIZONTALCONSTRAINTPARAMETER"
                    : "BLOCKVERTICALCONSTRAINTPARAMETER";
        DRW_DynamicBlockObject object(recordName);
        object.handle = 0x1135u;
        object.parentHandle = 0x110Fu;
        object.m_evalExprParsed = true;
        object.m_parentId = std::numeric_limits<std::uint32_t>::max();
        object.m_major = dxfSource ? 33u : 29u;
        object.m_minor = dxfSource ? 29u : 2u;
        object.m_valueCode = -9999;
        object.m_nodeId = 54u;
        object.m_elementParsed = true;
        object.m_elementName = "Door Size";
        object.m_elementMajor = dxfSource ? 33u : 29u;
        object.m_elementMinor = dxfSource ? 29u : 2u;
        object.m_showProperties = true;
        object.m_chainActions = false;
        object.m_firstPoint = DRW_Coord(1.25, -2.5, 3.75);
        object.m_secondPoint = DRW_Coord(15.0, 4.5, -6.75);
        object.m_propertyStates = {{55, 0, 7, -1}};
        object.m_twoPointPropertyCodes[0] = {55, -4};
        object.m_twoPointPropertyNames[0] = {"Distance", "Width"};
        object.m_twoPointPropertyCodes[1] = {92};
        object.m_twoPointPropertyNames[1] = {"Angle"};
        object.m_twoPointPropertyCodes[3] = {301, 0};
        object.m_twoPointPropertyNames[3] = {"Position", "Enabled"};
        object.m_parameterBaseLocation = 2;
        object.m_bodyFullyDecoded = true;
        if (kind == DRW_DynamicBlockObject::Kind::FlipParameter) {
            object.m_flipCaption = "Flip";
            object.m_flipDescription = "Flip the door";
            object.m_flipBaseStateName = "Base";
            object.m_flipFlippedStateName = "Flipped";
            object.m_flipCaptionLocation = DRW_Coord(2.0, 3.0, 4.0);
            object.m_flipValue96 = 1;
            object.m_flipTooltip = "Toggle door handing";
        } else if (kind
                   == DRW_DynamicBlockObject::Kind::LinearParameter) {
            object.m_linearDistanceName = "Door Width";
            object.m_linearDistanceDescription = "Opening width";
            object.m_linearDistance = 36.0;
            object.m_parameterValueDescription = "Distance value";
            object.m_linearValue96 = 8;
            object.m_linearValue141 = 24.0;
            object.m_linearValue142 = 48.0;
            object.m_linearValue143 = 2.0;
            object.m_linearValues = {24.0, 36.0, 48.0};
            object.m_linearDeclaredValueCount = 3;
        } else {
            object.m_constraintDependencyHandle = 0x114Bu;
            object.m_constraintExpressionName = kind
                    == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                ? "W" : "H";
            object.m_constraintExpressionDescription = "constraint value";
            object.m_constraintValue = -15.25;
            object.m_parameterValueDescription = "constraint description";
            object.m_constraintValueSetFlags = 8;
            object.m_constraintMinimum = 4.0;
            object.m_constraintMaximum = 6.0;
            object.m_constraintIncrement = 1.0;
            object.m_constraintValues = {4.0, 5.0, 6.0};
            object.m_constraintDeclaredValueCount = 3;
        }
        return object;
    };
    const auto expectedCodes = [](const DRW_DynamicBlockObject& object) {
        std::vector<int> codes{5};
        for (const auto& application : object.appData)
            for (const DRW_Variant& value : application)
                codes.push_back(value.code());
        const bool reactorAppData = std::any_of(
            object.appData.begin(), object.appData.end(),
            [](const auto& application) {
                return !application.empty()
                    && application.front().code() == 102
                    && application.front().c_str() != nullptr
                    && std::string_view(application.front().c_str())
                        == "{ACAD_REACTORS";
            });
        if (!object.reactorHandles.empty() && !reactorAppData) {
            codes.push_back(102);
            codes.insert(codes.end(), object.reactorHandles.size(), 330);
            codes.push_back(102);
        }
        codes.push_back(330);
        const std::vector<int> body{
            100, 90, 98, 99, 100, 300, 98, 99, 1071, 100,
            280, 281, 100, 1010, 1020, 1030, 1011, 1021, 1031, 170,
            91, 91, 91, 91};
        codes.insert(codes.end(), body.begin(), body.end());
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
        codes.push_back(177);
        if (object.m_kind == DRW_DynamicBlockObject::Kind::FlipParameter) {
            codes.insert(codes.end(), {100, 305, 306, 307, 308, 1012,
                                       1022, 1032, 96, 309});
        } else if (object.m_kind
                   == DRW_DynamicBlockObject::Kind::LinearParameter) {
            codes.insert(codes.end(), {100, 305, 306, 140, 307, 96, 141,
                                       142, 143, 175});
            codes.insert(codes.end(), object.m_linearValues.size(), 144);
        } else {
            codes.insert(codes.end(), {100, 330, 100, 305, 306, 140, 307,
                                       96, 128, 129, 130, 175});
            codes.insert(codes.end(), object.m_constraintValues.size(), 131);
            codes.push_back(100);
        }
        for (const DRW_Variant* value : object.extData) {
            if (value == nullptr)
                continue;
            const int code = value->code();
            if (code >= 1010 && code <= 1013
                && value->type() == DRW_Variant::COORD) {
                codes.insert(codes.end(), {code, code + 10, code + 20});
            } else {
                codes.push_back(code);
            }
        }
        return codes;
    };
    const auto sameCoord = [](const DRW_Coord& lhs, const DRW_Coord& rhs) {
        return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
    };
    const auto matches = [&](const DRW_DynamicBlockObject& source,
                             const DRW_DynamicBlockObject& output) {
        if (source.m_kind != output.m_kind
            || source.m_recordName != output.m_recordName
            || source.handle != output.handle
            || source.parentHandle != output.parentHandle
            || !output.m_bodyFullyDecoded || !output.m_evalExprParsed
            || !output.m_elementParsed || output.m_major != 33u
            || output.m_minor != 29u || output.m_elementMajor != 33u
            || output.m_elementMinor != 29u
            || output.m_nodeId != source.m_nodeId
            || output.m_valueCode != -9999
            || output.m_elementName != source.m_elementName
            || output.m_showProperties != source.m_showProperties
            || output.m_chainActions != source.m_chainActions
            || !sameCoord(output.m_firstPoint, source.m_firstPoint)
            || !sameCoord(output.m_secondPoint, source.m_secondPoint)
            || output.m_propertyStates != source.m_propertyStates
            || output.m_twoPointPropertyCodes
                != source.m_twoPointPropertyCodes
            || output.m_twoPointPropertyNames
                != source.m_twoPointPropertyNames
            || output.m_parameterBaseLocation
                != source.m_parameterBaseLocation)
            return false;
        if (source.m_kind == DRW_DynamicBlockObject::Kind::FlipParameter)
            return output.m_flipCaption == source.m_flipCaption
                && output.m_flipDescription == source.m_flipDescription
                && output.m_flipBaseStateName == source.m_flipBaseStateName
                && output.m_flipFlippedStateName
                    == source.m_flipFlippedStateName
                && sameCoord(output.m_flipCaptionLocation,
                             source.m_flipCaptionLocation)
                && output.m_flipValue96 == source.m_flipValue96
                && output.m_flipTooltip == source.m_flipTooltip;
        if (source.m_kind == DRW_DynamicBlockObject::Kind::LinearParameter)
            return output.m_linearDistanceName
                    == source.m_linearDistanceName
                && output.m_linearDistanceDescription
                    == source.m_linearDistanceDescription
                && output.m_linearDistance == source.m_linearDistance
                && output.m_parameterValueDescription
                    == source.m_parameterValueDescription
                && output.m_linearValue96 == source.m_linearValue96
                && output.m_linearValue141 == source.m_linearValue141
                && output.m_linearValue142 == source.m_linearValue142
                && output.m_linearValue143 == source.m_linearValue143
                && output.m_linearDeclaredValueCount
                    == source.m_linearDeclaredValueCount
                && output.m_linearValues == source.m_linearValues;
        return output.m_constraintDependencyHandle
                == source.m_constraintDependencyHandle
            && output.m_constraintExpressionName
                == source.m_constraintExpressionName
            && output.m_constraintExpressionDescription
                == source.m_constraintExpressionDescription
            && output.m_constraintValue == source.m_constraintValue
            && output.m_parameterValueDescription
                == source.m_parameterValueDescription
            && output.m_constraintValueSetFlags
                == source.m_constraintValueSetFlags
            && output.m_constraintMinimum == source.m_constraintMinimum
            && output.m_constraintMaximum == source.m_constraintMaximum
            && output.m_constraintIncrement == source.m_constraintIncrement
            && output.m_constraintDeclaredValueCount
                == source.m_constraintDeclaredValueCount
            && output.m_constraintValues == source.m_constraintValues;
    };
    const auto sameXdata = [](const DRW_Variant& lhs,
                              const DRW_Variant& rhs) {
        if (lhs.code() != rhs.code() || lhs.type() != rhs.type())
            return false;
        switch (lhs.type()) {
        case DRW_Variant::STRING:
            return lhs.c_str() != nullptr && rhs.c_str() != nullptr
                && std::string_view(lhs.c_str()) == rhs.c_str();
        case DRW_Variant::INTEGER:
            return lhs.i_val() == rhs.i_val();
        case DRW_Variant::INTEGER64:
            return lhs.i64_val() == rhs.i64_val();
        case DRW_Variant::DOUBLE:
            return lhs.d_val() == rhs.d_val();
        case DRW_Variant::COORD: {
            const DRW_Coord* left = lhs.coord();
            const DRW_Coord* right = rhs.coord();
            return left != nullptr && right != nullptr
                && left->x == right->x && left->y == right->y
                && left->z == right->z;
        }
        case DRW_Variant::BINARY:
            return lhs.binary() != nullptr && rhs.binary() != nullptr
                && *lhs.binary() == *rhs.binary();
        case DRW_Variant::INVALID:
            return false;
        }
        return false;
    };
    const auto writeAndRead = [&](DRW_DynamicBlockObject object,
                                  bool dxfSource, bool binary,
                                  const dx_data* sourceData,
                                  bool testUnknownTail) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-two-point-parameter-"
               + std::to_string(nonce) + "-"
               + std::to_string(static_cast<unsigned>(object.m_kind))
               + (dxfSource ? "-dxf" : "-dwg")
               + (binary ? "-bin.dxf" : "-asc.dxf"));
        const RemoveTemporaryFile outputCleanup{output};
        dx_data writeData;
        writeData.sourceFormat = dxfSource ? dx_source_format::DXF
                                           : dx_source_format::DWG;
        writeData.sourceVersion = DRW::AC1024;
        if (sourceData != nullptr)
            writeData.appIds = sourceData->appIds;
        DynamicBlockTwoPointParameterWriterProbe iface;
        iface.cData = &writeData;
        iface.object = std::move(object);
        dxfRW writer(output.string().c_str());
        iface.dxfW = &writer;
        const std::string sentinel =
            "invalid two-point parameter must preserve this\n";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create two-point parameter sentinel");
        }
        auto& names = iface.object.m_twoPointPropertyNames[0];
        const auto originalNames = names;
        const double originalPointX = iface.object.m_firstPoint.x;
        if (names.empty())
            iface.object.m_firstPoint.x =
                std::numeric_limits<double>::infinity();
        else
            names.pop_back();
        if (writer.write(&iface, DRW::AC1024, binary)
            || iface.objectWritten)
            return fail("mismatched two-point connection arrays were emitted");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (existing.bad() || preserved != sentinel)
                return fail("failed two-point write replaced destination");
        }
        names = originalNames;
        iface.object.m_firstPoint.x = originalPointX;
        if (!writer.write(&iface, DRW::AC1024, binary)
            || !iface.objectWritten)
            return fail("corrected two-point parameter failed same-writer retry");

        dx_data readback;
        readback.sourceFormat = dx_source_format::DXF;
        readback.sourceVersion = DRW::AC1024;
        dx_iface readIface;
        readIface.cData = &readback;
        dxfRW reader(output.string().c_str());
        if (!reader.read(&readIface, false)
            || readback.dynamicBlockObjects.size() != 1u
            || readback.rawDynamicBlockObjects.size() != 1u)
            return fail(std::string("two-point parameter failed fresh typed ")
                + "readback for " + iface.object.m_recordName + " (typed="
                + std::to_string(readback.dynamicBlockObjects.size())
                + ", raw="
                + std::to_string(readback.rawDynamicBlockObjects.size())
                + ")");
        if (!matches(iface.object, readback.dynamicBlockObjects.front())) {
            const auto& actual = readback.dynamicBlockObjects.front();
            std::cerr << "two-point mismatch details: node "
                      << iface.object.m_nodeId << '/' << actual.m_nodeId
                      << " element " << iface.object.m_elementName << '/'
                      << actual.m_elementName << " version " << actual.m_major
                      << '/' << actual.m_minor << " states="
                      << actual.m_propertyStates[0] << ','
                      << actual.m_propertyStates[1] << ','
                      << actual.m_propertyStates[2] << ','
                      << actual.m_propertyStates[3] << " groups="
                      << actual.m_twoPointPropertyCodes[0].size() << ','
                      << actual.m_twoPointPropertyCodes[1].size() << ','
                      << actual.m_twoPointPropertyCodes[2].size() << ','
                      << actual.m_twoPointPropertyCodes[3].size() << " base="
                      << actual.m_parameterBaseLocation << " flip="
                      << actual.m_flipCaption << '/' << actual.m_flipDescription
                      << '/' << actual.m_flipBaseStateName << '/'
                      << actual.m_flipFlippedStateName << '/'
                      << actual.m_flipTooltip << "\n";
            for (const DRW_RawDxfObject& rawObject :
                 readback.rawDynamicBlockObjects) {
                std::cerr << "raw two-point codes:";
                for (const DRW_Variant& value : rawObject.groups)
                    std::cerr << ' ' << value.code();
                std::cerr << " app=" << actual.appData.size()
                          << " reactors=" << actual.reactorHandles.size()
                          << " ext=" << actual.extData.size() << "\n";
            }
            return fail(std::string("two-point parameter typed fields changed ")
                + "on readback for " + iface.object.m_recordName);
        }
        const DRW_DynamicBlockObject& typed =
            readback.dynamicBlockObjects.front();
        if (iface.object.extData.size() != typed.extData.size())
            return fail("two-point parameter XDATA item count changed on readback");
        for (std::size_t index = 0u;
             index < iface.object.extData.size(); ++index) {
            if (iface.object.extData[index] == nullptr
                || typed.extData[index] == nullptr
                || !sameXdata(*iface.object.extData[index],
                              *typed.extData[index]))
                return fail("two-point parameter XDATA value changed on readback");
        }
        const auto codes = expectedCodes(iface.object);
        const DRW_RawDxfObject& raw = readback.rawDynamicBlockObjects.front();
        if (raw.groups.size() != codes.size())
            return fail(std::string("two-point parameter group count changed ")
                + "on output for " + iface.object.m_recordName + " (expected="
                + std::to_string(codes.size()) + ", actual="
                + std::to_string(raw.groups.size()) + ")");
        for (std::size_t index = 0u; index < codes.size(); ++index) {
            if (raw.groups[index].code() != codes[index])
            {
                std::cerr << "expected codes:";
                for (const int code : codes)
                    std::cerr << ' ' << code;
                std::cerr << "\nactual codes:";
                for (const DRW_Variant& value : raw.groups)
                    std::cerr << ' ' << value.code();
                std::cerr << '\n';
                return fail(std::string("two-point parameter DXF group order ")
                    + "changed for " + iface.object.m_recordName + " at "
                    + std::to_string(index) + " (expected="
                    + std::to_string(codes[index]) + ", actual="
                    + std::to_string(raw.groups[index].code()) + ")");
            }
        }
        std::vector<std::uint32_t> emittedReactors;
        bool inReactors = false;
        for (const DRW_Variant& value : raw.groups) {
            if (value.code() == 102 && value.type() == DRW_Variant::STRING
                && value.c_str() != nullptr) {
                const std::string_view marker(value.c_str());
                if (marker == "{ACAD_REACTORS") {
                    inReactors = true;
                    continue;
                }
                if (inReactors && marker == "}") {
                    inReactors = false;
                    continue;
                }
            }
            if (!inReactors || value.code() != 330)
                continue;
            if (value.type() != DRW_Variant::STRING || value.c_str() == nullptr)
                return fail("two-point parameter reactor is not a handle string");
            std::uint64_t parsed = 0u;
            const char* begin = value.c_str();
            const char* end = begin + std::strlen(begin);
            const auto converted = std::from_chars(begin, end, parsed, 16);
            if (converted.ec != std::errc{} || converted.ptr != end
                || parsed > std::numeric_limits<std::uint32_t>::max())
                return fail("two-point parameter reactor handle is malformed");
            emittedReactors.push_back(static_cast<std::uint32_t>(parsed));
        }
        if (emittedReactors != iface.object.reactorHandles)
            return fail("two-point parameter reactor targets changed on output");
        if (testUnknownTail) {
            std::ifstream input(output, std::ios::binary);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(input, line))
                lines.push_back(line);
            std::size_t recordStart = lines.size();
            std::size_t recordEnd = lines.size();
            for (std::size_t index = 0u; index + 1u < lines.size();
                 index += 2u) {
                int code = -1;
                try {
                    code = std::stoi(lines[index]);
                } catch (...) {
                    break;
                }
                if (code != 0)
                    continue;
                if (lines[index + 1u] == iface.object.m_recordName) {
                    recordStart = index;
                    continue;
                }
                if (recordStart != lines.size()) {
                    recordEnd = index;
                    break;
                }
            }
            if (input.bad() || recordStart == lines.size()
                || recordEnd == lines.size())
                return fail("could not locate two-point parser tail control");
            lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(recordEnd),
                         {"70", "1"});
            const std::filesystem::path tailedOutput =
                output.string() + ".tail.dxf";
            const RemoveTemporaryFile tailedCleanup{tailedOutput};
            {
                std::ofstream tailed(tailedOutput,
                    std::ios::binary | std::ios::trunc);
                for (const std::string& value : lines)
                    tailed << value << '\n';
                if (!tailed)
                    return fail("could not write two-point parser tail control");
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
                    != codes.size() + 1u)
                return fail("unknown two-point tail did not remain raw-only");
        }
        return true;
    };

    const std::array<DRW_DynamicBlockObject::Kind, 4> kinds{{
        DRW_DynamicBlockObject::Kind::FlipParameter,
        DRW_DynamicBlockObject::Kind::LinearParameter,
        DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter,
        DRW_DynamicBlockObject::Kind::VerticalConstraintParameter}};
    for (const DRW_DynamicBlockObject::Kind kind : kinds) {
        for (const auto& profile : std::array<std::pair<bool, bool>, 4>{{
                 {false, false}, {false, true}, {true, false}, {true, true}}}) {
            if (!writeAndRead(makeObject(kind, profile.first),
                              profile.first, profile.second, nullptr,
                              kind == DRW_DynamicBlockObject::Kind::FlipParameter
                                  && profile.first && !profile.second))
                return false;
        }
    }

    if (!physicalSource.empty()) {
        dx_iface sourceReader;
        dx_data source;
        if (!sourceReader.fileImport(physicalSource.string(), &source, false)
            || source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1024)
            return fail("two-point parameter witness is not an AC1024 DWG");
        std::array<std::size_t, 4> counts{};
        std::vector<DRW_DynamicBlockObject> physicalObjects;
        for (const DRW_DynamicBlockObject& object : source.dynamicBlockObjects) {
            const auto found = std::find_if(kinds.begin(), kinds.end(),
                [&object](DRW_DynamicBlockObject::Kind kind) {
                    return object.m_kind == kind;
                });
            if (found == kinds.end())
                continue;
            if (!object.m_bodyFullyDecoded || !object.m_evalExprParsed
                || !object.m_elementParsed || object.m_nodeId == 0u)
                return fail("physical two-point parameter is not fully typed");
            const std::size_t index = static_cast<std::size_t>(
                std::distance(kinds.begin(), found));
            ++counts[index];
            physicalObjects.push_back(object);
        }
        if (counts != std::array<std::size_t, 4>{{3u, 2u, 1u, 1u}})
            return fail("physical source two-point record census changed");
        for (const DRW_DynamicBlockObject& object : physicalObjects) {
            for (const bool binary : {false, true}) {
                if (!writeAndRead(object, false, binary, &source, false))
                    return false;
            }
        }
        std::cerr << "Physical AC1024 two-point parameters passed source "
                     "capture and ASCII/Binary output/readback: flip=3, "
                     "linear=2, horizontal=1, vertical=1.\n";
    }
    std::cerr << "AC1024 two-point parameter codecs passed across four "
                 "record classes, DWG/DXF schema tags, ASCII/Binary, "
                 "destination rollback, same-writer retry, and exact typed/raw "
                 "readback.\n";
    return true;
}

class DynamicBlockParameterDependencyBodyWriterProbe final : public dx_iface {
public:
    std::vector<DRW_DynamicBlockObject> objects;
    bool allObjectsWritten{false};

    void writeHeader(DRW_Header& header) override {
        header.vars.clear();
    }

    void writeObjects() override {
        allObjectsWritten = dxfW != nullptr && !objects.empty();
        for (DRW_DynamicBlockObject& object : objects) {
            if (!allObjectsWritten
                || !dxfW->writeDynamicBlockObject(&object)) {
                allObjectsWritten = false;
                if (dxfW != nullptr)
                    dxfW->writeRawDxfObject(nullptr);
                return;
            }
        }
    }
};

bool dynamicBlockParameterDependencyBodyDxfWriter(
        const std::filesystem::path& sourcePath = {}) {
    DRW_Class parameterDependencyBodyClass;
    if (!dxfRW::dxfClassForRecordName(
            "BLOCKPARAMDEPENDENCYBODY",
            parameterDependencyBodyClass)
        || parameterDependencyBodyClass.recName
            != "BLOCKPARAMDEPENDENCYBODY"
        || parameterDependencyBodyClass.className
            != "AcDbBlockParameterDependencyBody")
        return fail("BLOCKPARAMDEPENDENCYBODY has no canonical DXF CLASS metadata");
    std::vector<DRW_DynamicBlockObject> sourceBodies;
    if (!sourcePath.empty()) {
        dx_data source;
        dx_iface sourceReader;
        if (!sourceReader.fileImport(sourcePath.string(), &source, false)
            || source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1024)
            return fail("parameter-dependency witness is not an AC1024 DWG");
        for (const DRW_DynamicBlockObject& object : source.dynamicBlockObjects) {
            if (object.m_recordName != "BLOCKPARAMDEPENDENCYBODY")
                continue;
            if (object.m_kind
                    != DRW_DynamicBlockObject::Kind::ParameterDependencyBody
                || !object.m_bodyFullyDecoded || object.m_evalExprParsed
                || object.m_elementParsed || object.m_adbVersion != 1
                || object.m_dimensionBaseVersion != 1
                || object.m_classVersion != 0
                || object.m_dependencyName.empty() || object.handle == 0u
                || object.handle == DRW::NoHandle || object.parentHandle == 0
                || object.parentHandle == DRW::NoHandle
                || object.xDictHandle != 0u || !object.appData.empty()
                || !object.extData.empty())
                return fail("source parameter-dependency body escaped the exact AC1024 profile");
            sourceBodies.push_back(object);
        }
        if (sourceBodies.size() != 6u)
            return fail("AC1024 witness no longer contains six dependency bodies");
    } else {
        static constexpr std::array<std::string_view, 6> names{{
            "H=4.0000", "W=36.0000", "H=6\"", "W=5'-0\"",
            "H=6\"", "W=3'-6\""}};
        static constexpr std::array<std::uint32_t, 6> handles{{
            0x114Cu, 0x1152u, 0x2029u, 0x202Fu, 0x2082u, 0x2088u}};
        static constexpr std::array<std::uint32_t, 6> owners{{
            0x114Bu, 0x1151u, 0x2028u, 0x202Eu, 0x2081u, 0x2087u}};
        for (std::size_t index = 0u; index < names.size(); ++index) {
            DRW_DynamicBlockObject object("BLOCKPARAMDEPENDENCYBODY");
            object.handle = handles[index];
            object.parentHandle = owners[index];
            object.m_kind =
                DRW_DynamicBlockObject::Kind::ParameterDependencyBody;
            object.m_adbVersion = 1;
            object.m_dimensionBaseVersion = 1;
            object.m_dependencyName = names[index];
            object.m_classVersion = 0;
            object.m_bodyFullyDecoded = true;
            sourceBodies.push_back(std::move(object));
        }
    }
    std::vector<std::string> sourceNames;
    sourceNames.reserve(sourceBodies.size());
    std::unordered_set<std::uint32_t> sourceHandles;
    sourceHandles.reserve(sourceBodies.size());
    for (const DRW_DynamicBlockObject& object : sourceBodies) {
        sourceNames.push_back(object.m_dependencyName);
        if (!sourceHandles.insert(object.handle).second)
            return fail("source parameter-dependency body handles are aliased");
    }
    std::sort(sourceNames.begin(), sourceNames.end());
    const std::vector<std::string> expectedNames{
        "H=4.0000", "H=6\"", "H=6\"", "W=3'-6\"", "W=36.0000",
        "W=5'-0\""};
    if (sourceNames != expectedNames)
        return fail("AC1024 dependency-body names differ from the source-bound profile");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dynamic-parameter-dependency-body-"
               + encoding + "-" + std::to_string(nonce) + ".dxf");
        const std::string sentinel =
            "partial dependency-body output must preserve this\n";
        {
            std::ofstream existing(output,
                std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create dependency-body destination sentinel");
        }

        dx_data writeData;
        writeData.sourceFormat = dx_source_format::DWG;
        writeData.sourceVersion = DRW::AC1024;
        DynamicBlockParameterDependencyBodyWriterProbe iface;
        iface.cData = &writeData;
        iface.objects = sourceBodies;
        iface.objects.back().m_classVersion = 1;
        dxfRW writer(output.string().c_str());
        iface.dxfW = &writer;
        if (writer.write(&iface, DRW::AC1024, binary)
            || iface.allObjectsWritten) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("unsupported dependency-body class version was emitted");
        }
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (existing.bad() || preserved != sentinel) {
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
                return fail("partial dependency-body write replaced destination");
            }
        }

        iface.objects.back().m_classVersion = 0;
        if (!writer.write(&iface, DRW::AC1024, binary)
            || !iface.allObjectsWritten) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("corrected dependency-body profile failed same-writer retry");
        }

        dx_data readback;
        readback.sourceFormat = dx_source_format::DXF;
        readback.sourceVersion = DRW::AC1024;
        dx_iface readIface;
        readIface.cData = &readback;
        dxfRW reader(output.string().c_str());
        const bool read = reader.read(&readIface, false);
        if (!read || readback.dynamicBlockObjects.size() != sourceBodies.size()
            || readback.rawDynamicBlockObjects.size() != sourceBodies.size()) {
            std::ostringstream detail;
            detail << "dependency-body output failed fresh readback/cardinality"
                   << " read=" << read
                   << " typed=" << readback.dynamicBlockObjects.size()
                   << " raw=" << readback.rawDynamicBlockObjects.size()
                   << " expected=" << sourceBodies.size()
                   << " output=" << output.string();
            return fail(detail.str());
        }

        static constexpr std::array<int, 9> expectedCodes{{
            5, 330, 100, 90, 100, 90, 1, 100, 90}};
        std::unordered_map<std::uint32_t, const DRW_DynamicBlockObject*>
            outputByHandle;
        outputByHandle.reserve(readback.dynamicBlockObjects.size());
        for (const DRW_DynamicBlockObject& object :
             readback.dynamicBlockObjects) {
            if (object.m_recordName != "BLOCKPARAMDEPENDENCYBODY"
                || object.m_kind
                    != DRW_DynamicBlockObject::Kind::ParameterDependencyBody
                || !object.m_bodyFullyDecoded || object.m_evalExprParsed
                || object.m_adbVersion != 1
                || object.m_dimensionBaseVersion != 1
                || object.m_classVersion != 0
                || object.handle == 0u || object.handle == DRW::NoHandle
                || !outputByHandle.emplace(object.handle, &object).second)
                return fail("dependency-body typed fields or output identities changed");
        }
        for (const DRW_DynamicBlockObject& before : sourceBodies) {
            const auto outputObject = outputByHandle.find(before.handle);
            const auto rawObject = std::find_if(
                readback.rawDynamicBlockObjects.begin(),
                readback.rawDynamicBlockObjects.end(),
                [&before](const DRW_RawDxfObject& raw) {
                    return raw.handle == before.handle;
                });
            if (outputObject == outputByHandle.end()
                || outputObject->second->parentHandle != before.parentHandle
                || outputObject->second->reactorHandles != before.reactorHandles
                || outputObject->second->m_dependencyName
                    != before.m_dependencyName
                || rawObject == readback.rawDynamicBlockObjects.end()
                || rawObject->groups.size() != expectedCodes.size())
                return fail("dependency-body identity, owner, or typed fields changed on readback");
            for (std::size_t index = 0u; index < expectedCodes.size(); ++index)
                if (rawObject->groups[index].code() != expectedCodes[index])
                    return fail("dependency-body emitted group-code order changed");
            const auto stringAt = [rawObject](std::size_t index) {
                const char* value = rawObject->groups[index].c_str();
                return value == nullptr ? std::string() : std::string(value);
            };
            if (stringAt(2u) != "AcDbAssocDependencyBody"
                || rawObject->groups[3].i_val() != before.m_adbVersion
                || stringAt(4u) != "AcDbImpAssocDimDependencyBodyBase"
                || rawObject->groups[5].i_val()
                    != before.m_dimensionBaseVersion
                || stringAt(6u) != before.m_dependencyName
                || stringAt(7u) != "AcDbBlockParameterDependencyBody"
                || rawObject->groups[8].i_val() != before.m_classVersion)
                return fail("dependency-body exact DXF field sequence changed");
        }

        if (!binary) {
            std::ifstream asciiInput(output, std::ios::binary);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(asciiInput, line))
                lines.push_back(line);
            bool inTarget = false;
            bool afterTerminalSubclass = false;
            bool altered = false;
            std::uint32_t alteredHandle = 0u;
            for (std::size_t index = 0u; index + 1u < lines.size();
                 index += 2u) {
                int code = -1;
                try {
                    code = std::stoi(lines[index]);
                } catch (...) {
                    break;
                }
                if (code == 0) {
                    inTarget = !altered
                        && lines[index + 1u]
                            == "BLOCKPARAMDEPENDENCYBODY";
                    afterTerminalSubclass = false;
                    continue;
                }
                if (!inTarget)
                    continue;
                if (code == 5) {
                    try {
                        alteredHandle = static_cast<std::uint32_t>(
                            std::stoul(lines[index + 1u], nullptr, 16));
                    } catch (...) {
                        alteredHandle = 0u;
                    }
                } else if (code == 100
                           && lines[index + 1u]
                               == "AcDbBlockParameterDependencyBody") {
                    afterTerminalSubclass = true;
                } else if (afterTerminalSubclass && code == 90) {
                    lines.insert(lines.begin()
                            + static_cast<std::ptrdiff_t>(index + 2u),
                        {"70", "1"});
                    altered = true;
                    break;
                }
            }
            if (asciiInput.bad() || !altered || alteredHandle == 0u) {
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
                return fail("could not construct unknown dependency-body tail control");
            }
            {
                std::ofstream alteredOutput(output,
                    std::ios::binary | std::ios::trunc);
                for (const std::string& value : lines)
                    alteredOutput << value << '\n';
                if (!alteredOutput) {
                    std::error_code ignored;
                    std::filesystem::remove(output, ignored);
                    return fail("could not write unknown dependency-body tail control");
                }
            }
            dx_data alteredReadback;
            alteredReadback.sourceFormat = dx_source_format::DXF;
            alteredReadback.sourceVersion = DRW::AC1024;
            dx_iface alteredReader;
            alteredReader.cData = &alteredReadback;
            dxfRW alteredDxfReader(output.string().c_str());
            const bool alteredImported = alteredDxfReader.read(
                &alteredReader, false);
            const auto alteredObject = std::find_if(
                alteredReadback.dynamicBlockObjects.begin(),
                alteredReadback.dynamicBlockObjects.end(),
                [alteredHandle](const DRW_DynamicBlockObject& object) {
                    return object.handle == alteredHandle;
                });
            const auto alteredRaw = std::find_if(
                alteredReadback.rawDynamicBlockObjects.begin(),
                alteredReadback.rawDynamicBlockObjects.end(),
                [alteredHandle](const DRW_RawDxfObject& object) {
                    return object.handle == alteredHandle;
                });
            const bool otherBodiesRemainTyped = std::all_of(
                alteredReadback.dynamicBlockObjects.begin(),
                alteredReadback.dynamicBlockObjects.end(),
                [alteredHandle](const DRW_DynamicBlockObject& object) {
                    return object.handle == alteredHandle
                        || object.m_bodyFullyDecoded;
                });
            if (!alteredImported
                || alteredReadback.dynamicBlockObjects.size()
                    != sourceBodies.size()
                || alteredObject
                    == alteredReadback.dynamicBlockObjects.end()
                || alteredObject->m_bodyFullyDecoded
                || alteredRaw == alteredReadback.rawDynamicBlockObjects.end()
                || alteredRaw->groups.size() != expectedCodes.size() + 1u
                || alteredRaw->groups.back().code() != 70
                || !otherBodiesRemainTyped) {
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
                return fail("unknown dependency-body tail was not retained raw-only");
            }
        }
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
    }
    std::cerr << "AC1024 dynamic parameter-dependency body writer passed: six "
              << "source records, ASCII/Binary output, late-record rollback, "
              << "corrected retry and exact typed/raw readback.\n";
    return true;
}

template <typename Quote, typename Hex, typename EmitInts, typename EmitPoint,
          typename EmitReference, typename EmitReferenceArray>
bool emitDynamicCensusObjects(
        dx_data& data, const std::unordered_map<std::uint32_t, const DRW_DynamicBlockObject*>& dynamicObjectsByHandle,
        const Quote& quote, const Hex& hex, const EmitInts& emitInts, const EmitPoint& emitPoint,
        const EmitReference& emitReference, const EmitReferenceArray& emitReferenceArray) {
    std::cout << "],\"objects\":[";
    for (std::size_t objectIndex = 0u;
         objectIndex < data.dynamicBlockObjects.size(); ++objectIndex) {
        const DRW_DynamicBlockObject& object =
            data.dynamicBlockObjects[objectIndex];
        if (objectIndex != 0u)
            std::cout << ',';
        std::cout << "{\"handle\":\"" << hex(object.handle)
                  << "\",\"record\":" << quote(object.m_recordName)
                  << ",\"kind\":"
                  << static_cast<unsigned>(object.m_kind)
                  << ",\"owner\":";
        emitReference(object.parentHandle);
        std::cout << ",\"reactors\":";
        emitReferenceArray(object.reactorHandles);
        std::cout << ",\"evalExpr\":"
                  << (object.m_evalExprParsed ? "true" : "false")
                  << ",\"bodyDecoded\":"
                  << (object.m_bodyFullyDecoded ? "true" : "false")
                  << ",\"major\":" << object.m_major
                  << ",\"minor\":" << object.m_minor
                  << ",\"nodeId\":" << object.m_nodeId
                  << ",\"parentId\":" << object.m_parentId
                  << ",\"valueCode\":" << object.m_valueCode
                  << ",\"hasValueDouble\":"
                  << (object.m_hasValueDouble ? "true" : "false")
                  << ",\"valueDouble\":"
                  << std::setprecision(17) << object.m_valueDouble
                  << ",\"valueHandle\":" << object.m_valueHandle
                  << ",\"gripType\":" << object.m_gripType
                  << ",\"gripExpr\":" << quote(object.m_gripExpr)
                  << ",\"gripBody\":{\"value91\":"
                  << object.m_gripValue91
                  << ",\"value92\":" << object.m_gripValue92
                  << ",\"location\":";
        emitPoint(object.m_gripLocation);
        std::cout << ",\"cycling\":"
                  << (object.m_gripValue280 ? "true" : "false")
                  << ",\"weight\":" << object.m_gripValue93
                  << ",\"combinedState\":" << object.m_gripCombinedState
                  << ",\"hasOrientation\":"
                  << (object.m_gripHasOrientation ? "true" : "false")
                  << ",\"orientation\":";
        emitPoint(object.m_gripOrientation);
        std::cout << '}'
                  << ",\"element\":" << quote(object.m_elementName)
                  << ",\"elementMajor\":" << object.m_elementMajor
                  << ",\"elementMinor\":" << object.m_elementMinor
                  << ",\"eed1071\":" << object.m_eed1071
                  << ",\"actionIndexes\":";
        emitInts(object.m_actionIndexes);
        std::cout << ",\"actionIndexTargets\":[";
        const auto graph = std::find_if(
            data.evaluationGraphs.begin(), data.evaluationGraphs.end(),
            [&object](const DRW_EvaluationGraph& candidate) {
                return candidate.handle == object.parentHandle;
            });
        for (std::size_t action = 0u;
             action < object.m_actionIndexes.size(); ++action) {
            if (action != 0u)
                std::cout << ',';
            const std::int32_t actionIndex = object.m_actionIndexes[action];
            std::cout << "{\"actionIndex\":" << actionIndex
                      << ",\"nodeIds\":[";
            bool firstMatch = true;
            if (graph != data.evaluationGraphs.end()) {
                for (const DRW_EvaluationGraphNode& node : graph->m_nodes) {
                    const auto target =
                        dynamicObjectsByHandle.find(node.m_expressionHandle);
                    if (target == dynamicObjectsByHandle.end()
                        || target->second->parentHandle != graph->handle
                        || target->second->m_nodeId
                            != static_cast<std::uint32_t>(actionIndex))
                        continue;
                    if (!firstMatch)
                        std::cout << ',';
                    firstMatch = false;
                    std::cout << "{\"index\":" << node.m_index
                              << ",\"nextNodeIndex\":"
                              << node.m_nextNodeIndex
                              << ",\"targetNodeId\":"
                              << target->second->m_nodeId
                              << ",\"record\":"
                              << quote(target->second->m_recordName)
                              << ",\"expression\":";
                    emitReference(node.m_expressionHandle);
                    std::cout << '}';
                }
            }
            std::cout << "]}";
        }
        std::cout << ']';
        std::cout << ",\"dependencies\":";
        emitReferenceArray(object.m_dependencyHandles);
        std::cout << ",\"constraintDependency\":";
        if (object.m_constraintDependencyHandle == 0u)
            std::cout << "null";
        else
            emitReference(object.m_constraintDependencyHandle);
        std::cout << ",\"handleReferences\":";
        emitReferenceArray(object.m_handleReferenceHandles);
        std::cout << ",\"visibilityBlocks\":";
        emitReferenceArray(object.m_blockHandles);
        std::cout << ",\"visibilityStates\":[";
        for (std::size_t state = 0u;
             state < object.m_stateNames.size(); ++state) {
            if (state != 0u)
                std::cout << ',';
            std::cout << "{\"name\":" << quote(object.m_stateNames[state])
                      << ",\"blocks\":";
            if (state < object.m_stateBlockHandles.size())
                emitReferenceArray(object.m_stateBlockHandles[state]);
            else
                std::cout << "null";
            std::cout << ",\"parameters\":";
            if (state < object.m_stateParameterHandles.size())
                emitReferenceArray(object.m_stateParameterHandles[state]);
            else
                std::cout << "null";
            std::cout << '}';
        }
        std::cout << "],\"stretchPoints\":[";
        for (std::size_t point = 0u;
             point < object.m_stretchPoints.size(); ++point) {
            if (point != 0u)
                std::cout << ',';
            emitPoint(object.m_stretchPoints[point]);
        }
        std::cout << "],\"displayLocation\":";
        emitPoint(object.m_displayLocation);
        std::cout << ",\"parameterPoints\":{\"definition\":";
        emitPoint(object.m_defPoint);
        std::cout << ",\"first\":";
        emitPoint(object.m_firstPoint);
        std::cout << ",\"second\":";
        emitPoint(object.m_secondPoint);
        std::cout << ",\"point\":";
        emitPoint(object.m_point);
        std::cout << ",\"basePoint\":";
        emitPoint(object.m_basePoint);
        std::cout << ",\"scaleOffset\":";
        emitPoint(object.m_scaleOffset);
        std::cout << ",\"scaleBasePoint\":";
        emitPoint(object.m_scaleBasePoint);
        std::cout << "},\"sourceFrame\":";
        const DRW_UnsupportedObject* frame =
            DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
                data, data.importGeneration, object.handle);
        if (frame == nullptr) {
            std::cout << "null";
        } else {
            std::cout << "{\"type\":" << frame->m_objectType
                      << ",\"record\":"
                      << quote(frame->m_recordName)
                      << ",\"parent\":\""
                      << hex(frame->m_parentHandle) << "\"}";
        }
        std::cout << ",\"parameterDependencyBody\":";
        if (object.m_kind
                == DRW_DynamicBlockObject::Kind::ParameterDependencyBody) {
            std::cout << "{\"adbVersion\":" << object.m_adbVersion
                      << ",\"dimensionBaseVersion\":"
                      << object.m_dimensionBaseVersion
                      << ",\"name\":" << quote(object.m_dependencyName)
                      << ",\"classVersion\":" << object.m_classVersion
                      << '}';
        } else {
            std::cout << "null";
        }
        std::cout << ",\"xdata\":[";
        bool firstXdata = true;
        for (const DRW_Variant* value : object.extData) {
            if (value == nullptr)
                continue;
            if (!firstXdata)
                std::cout << ',';
            firstXdata = false;
            std::cout << "{\"code\":" << value->code()
                      << ",\"type\":"
                      << static_cast<unsigned>(value->type());
            if (value->type() == DRW_Variant::STRING
                && value->c_str() != nullptr)
                std::cout << ",\"string\":" << quote(value->c_str());
            else if (value->type() == DRW_Variant::INTEGER)
                std::cout << ",\"integer\":" << value->i_val();
            else if (value->type() == DRW_Variant::INTEGER64)
                std::cout << ",\"integer64\":" << value->i64_val();
            else if (value->type() == DRW_Variant::COORD
                     && value->coord() != nullptr) {
                std::cout << ",\"point\":";
                emitPoint(*value->coord());
            }
            else if (value->type() == DRW_Variant::DOUBLE)
                std::cout << ",\"real\":" << std::setprecision(17)
                          << value->d_val();
            if ((value->code() == 1001 || value->code() == 1003)
                && value->type() == DRW_Variant::STRING
                && value->c_str() != nullptr) {
                const std::string_view name(value->c_str());
                std::cout << ",\"symbolTargets\":[";
                bool firstSymbol = true;
                if (value->code() == 1001) {
                    for (const DRW_AppId& app : data.appIds) {
                        if (app.name != name)
                            continue;
                        if (!firstSymbol)
                            std::cout << ',';
                        firstSymbol = false;
                        std::cout << "{\"table\":\"APPID\",\"name\":"
                                  << quote(app.name) << ",\"handle\":\""
                                  << hex(app.handle) << "\"}";
                    }
                } else {
                    for (const DRW_Layer& layer : data.layers) {
                        if (layer.name != name)
                            continue;
                        if (!firstSymbol)
                            std::cout << ',';
                        firstSymbol = false;
                        std::cout << "{\"table\":\"LAYER\",\"name\":"
                                  << quote(layer.name) << ",\"handle\":\""
                                  << hex(layer.handle) << "\"}";
                    }
                }
                std::cout << ']';
            }
            std::cout << '}';
        }
        std::cout << "]}";
    }
    std::cout << "]}\n";
    if (!std::cout)
        return fail("could not write dynamic-block source graph census");
    return true;
}

template <typename Quote, typename Hex, typename EmitReference,
          typename EmitOptionalReference, typename EmitReferenceArray, typename Next>
bool emitDynamicCensusTargets(
        dx_data& data, const std::unordered_set<std::uint32_t>& referencedAssociativeHandles,
        const Quote& quote, const Hex& hex, const EmitReference& emitReference,
        const EmitOptionalReference& emitOptionalReference,
        const EmitReferenceArray& emitReferenceArray, const Next& next) {
    std::cout << "],\"associativeTargets\":[";
    bool firstAssociative = true;
    for (const DRW_AssociativeObject& object : data.dwgAssociativeObjects) {
        if (referencedAssociativeHandles.count(object.handle) == 0u)
            continue;
        if (!firstAssociative)
            std::cout << ',';
        firstAssociative = false;
        std::cout << "{\"handle\":\"" << hex(object.handle)
                  << "\",\"record\":" << quote(object.m_recordName)
                  << ",\"owner\":";
        emitReference(object.parentHandle);
        std::cout << ",\"reactors\":";
        emitReferenceArray(object.reactorHandles);
        std::cout << ",\"owningNetwork\":";
        emitOptionalReference(object.m_owningNetworkHandle);
        std::cout << ",\"actionBody\":";
        emitOptionalReference(object.m_actionBodyHandle);
        std::cout << ",\"dependencyBody\":";
        emitReference(object.m_dependencyBodyHandle);
        std::cout << ",\"dependencyNode\":";
        emitOptionalReference(object.m_dependencyNodeHandle);
        std::cout << ",\"dependencyProfile\":{\"fieldsParsed\":"
                  << (object.m_dependencyFieldsParsed ? "true" : "false")
                  << ",\"wireComplete\":"
                  << (object.m_dependencyWireComplete ? "true" : "false")
                  << ",\"classVersion\":" << object.m_classVersion
                  << ",\"status\":" << object.m_status
                  << ",\"read\":"
                  << (object.m_dependencyIsRead ? "true" : "false")
                  << ",\"write\":"
                  << (object.m_dependencyIsWrite ? "true" : "false")
                  << ",\"attached\":"
                  << (object.m_dependencyIsAttachedToObject
                          ? "true" : "false")
                  << ",\"delegating\":"
                  << (object.m_dependencyIsDelegatingToOwningAction
                          ? "true" : "false")
                  << ",\"order\":" << object.m_dependencyOrder
                  << ",\"namePresent\":"
                  << (object.m_dependencyNamePresent ? "true" : "false")
                  << ",\"name\":" << quote(object.m_dependencyName)
                  << ",\"target\":";
        emitOptionalReference(object.m_dependencyHandle);
        std::cout << ",\"readDependency\":";
        emitOptionalReference(object.m_readDependencyHandle);
        std::cout << ",\"writeDependency\":";
        emitOptionalReference(object.m_writeDependencyHandle);
        std::cout << ",\"dependencyBodyId\":"
                  << object.m_dependencyBodyId
                  << ",\"prefixStatuses\":[";
        for (std::size_t index = 0u;
             index < object.m_prefixStatuses.size(); ++index) {
            const DRW_AssociativePrefixStatus& status =
                object.m_prefixStatuses[index];
            if (index != 0u)
                std::cout << ',';
            std::cout << "{\"kind\":"
                      << static_cast<unsigned>(status.m_kind)
                      << ",\"status\":"
                      << static_cast<unsigned>(status.m_status)
                      << ",\"classVersion\":" << status.m_classVersion
                      << ",\"decodedHandles\":"
                      << status.m_decodedHandleCount
                      << ",\"decodedValues\":"
                      << status.m_decodedValueCount
                      << ",\"countValue\":"
                      << status.m_decodedCountValue
                      << ",\"startBit\":" << status.m_startBit
                      << ",\"bitSize\":" << status.m_bitSize << '}';
        }
        std::cout << "]}";
        std::cout << ",\"readWrite\":["
                  << (object.m_dependencyIsRead ? "true" : "false") << ','
                  << (object.m_dependencyIsWrite ? "true" : "false")
                  << "],\"dependencies\":[";
        for (std::size_t index = 0u; index < object.m_dependencies.size();
             ++index) {
            if (index != 0u)
                std::cout << ',';
            std::cout << "{\"target\":";
            emitReference(object.m_dependencies[index].m_handle);
            std::cout << ",\"owned\":"
                      << (object.m_dependencies[index].m_isOwned
                              ? "true" : "false") << '}';
        }
        std::cout << "],\"actions\":[";
        for (std::size_t index = 0u; index < object.m_actions.size(); ++index) {
            if (index != 0u)
                std::cout << ',';
            std::cout << "{\"target\":";
            emitReference(object.m_actions[index].m_handle);
            std::cout << ",\"owned\":"
                      << (object.m_actions[index].m_isOwned
                              ? "true" : "false") << '}';
        }
        std::cout << "]}";
    }
    std::cout << "],\"xrecordHandleRefs\":[";
    bool firstXrecordHandleRef = true;
    std::unordered_set<std::uint32_t> xrecordHandleTargets;
    for (const DRW_XRecord& record : data.xRecords) {
        const auto emitHandleRef = [&](int code, std::uint64_t target) {
            if (code != 330u)
                return;
            if (target > (std::numeric_limits<std::uint32_t>::max)())
                return;
            xrecordHandleTargets.insert(static_cast<std::uint32_t>(target));
            if (!firstXrecordHandleRef)
                std::cout << ',';
            firstXrecordHandleRef = false;
            std::cout << "{\"record\":\"" << hex(record.handle)
                      << "\",\"owner\":\"" << hex(record.parentHandle)
                      << "\",\"code\":" << code << ",\"target\":\""
                      << hex(static_cast<std::uint32_t>(target)) << "\"}";
        };
        const std::vector<DRW_Variant>& values =
            record.m_dataEntries.empty() ? record.m_values
                                         : record.m_dataEntries;
        for (const DRW_Variant& value : values) {
            if (value.type() == DRW_Variant::INTEGER)
                emitHandleRef(value.code(), static_cast<std::uint32_t>(
                    value.i_val()));
            else if (value.type() == DRW_Variant::INTEGER64)
                emitHandleRef(value.code(), static_cast<std::uint64_t>(
                    value.i64_val()));
            else if (value.type() == DRW_Variant::STRING) {
                const char* text = value.c_str();
                if (text != nullptr && *text != '\0') {
                    std::uint64_t target = 0u;
                    const char* end = text
                        + std::char_traits<char>::length(text);
                    const auto parsed = std::from_chars(text, end, target, 16);
                    if (parsed.ec == std::errc{} && parsed.ptr == end)
                        emitHandleRef(value.code(), target);
                }
            }
        }
        for (const auto& value : record.m_handleValues)
            emitHandleRef(value.first, value.second);
    }
    std::cout << "],\"xrecordEntityTargets\":[";
    bool firstXrecordEntityTarget = true;
    const auto emitXrecordEntityTargets = [&] (
            const dx_ifaceBlock* block) {
        if (block == nullptr)
            return;
        const auto blockRecord = std::find_if(
            data.blockRecords.begin(), data.blockRecords.end(),
            [block](const DRW_Block_Record& candidate) {
                return candidate.name == block->name;
            });
        for (const DRW_Entity* entity : block->ent) {
            if (entity == nullptr
                || xrecordHandleTargets.count(entity->handle) == 0u)
                continue;
            if (!firstXrecordEntityTarget)
                std::cout << ',';
            firstXrecordEntityTarget = false;
            std::cout << "{\"handle\":\"" << hex(entity->handle)
                      << "\",\"type\":"
                      << static_cast<unsigned>(entity->eType)
                      << ",\"block\":" << quote(block->name)
                      << ",\"blockRecord\":\""
                      << hex(blockRecord == data.blockRecords.end()
                                 ? 0u : blockRecord->handle)
                      << "\",\"layer\":" << quote(entity->layer) << '}';
        }
        for (const dx_ifaceRawEntityEvent& event : block->rawEntities) {
            if (xrecordHandleTargets.count(event.record.handle) == 0u)
                continue;
            if (!firstXrecordEntityTarget)
                std::cout << ',';
            firstXrecordEntityTarget = false;
            std::cout << "{\"handle\":\"" << hex(event.record.handle)
                      << "\",\"type\":" << quote(event.record.name)
                      << ",\"block\":" << quote(block->name)
                      << ",\"blockRecord\":\""
                      << hex(blockRecord == data.blockRecords.end()
                                 ? 0u : blockRecord->handle)
                      << "\",\"layer\":\"raw\"}";
        }
    };
    emitXrecordEntityTargets(data.mBlock);
    for (const dx_ifaceBlock* block : data.blocks)
        if (block != data.mBlock)
            emitXrecordEntityTargets(block);
    std::cout << "],\"xrecordBlockTargetHandles\":[";
    bool firstXrecordBlockTarget = true;
    const auto emitBlockTarget = [&](std::uint32_t handle,
                                     std::string_view role,
                                     std::string_view name) {
        if (xrecordHandleTargets.count(handle) == 0u)
            return;
        if (!firstXrecordBlockTarget)
            std::cout << ',';
        firstXrecordBlockTarget = false;
        std::cout << "{\"handle\":\"" << hex(handle)
                  << "\",\"role\":" << quote(role)
                  << ",\"name\":" << quote(name) << '}';
    };
    for (const DRW_Block_Record& record : data.blockRecords)
        emitBlockTarget(record.handle, "BLOCK_RECORD", record.name);
    emitBlockTarget(data.mBlock->handle, "BLOCK_BEGIN", data.mBlock->name);
    if (data.mBlock->hasEndBlockData)
        emitBlockTarget(data.mBlock->endBlockData.handle, "ENDBLK",
                        data.mBlock->name);
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block == nullptr)
            continue;
        emitBlockTarget(block->handle, "BLOCK_BEGIN", block->name);
        if (block->hasEndBlockData)
            emitBlockTarget(block->endBlockData.handle, "ENDBLK", block->name);
    }
    std::cout << "],\"xrecordTypedTargetKinds\":[";
    bool firstXrecordTypedTarget = true;
    const auto emitTypedTarget = [&](std::uint32_t handle,
                                     std::string_view kind) {
        if (xrecordHandleTargets.count(handle) == 0u)
            return;
        if (!firstXrecordTypedTarget)
            std::cout << ',';
        firstXrecordTypedTarget = false;
        std::cout << "{\"handle\":\"" << hex(handle)
                  << "\",\"kind\":" << quote(kind) << '}';
    };
    for (const DRW_LType& entry : data.lineTypes)
        emitTypedTarget(entry.handle, "LTYPE");
    for (const DRW_Layer& entry : data.layers)
        emitTypedTarget(entry.handle, "LAYER");
    for (const DRW_Dimstyle& entry : data.dimStyles)
        emitTypedTarget(entry.handle, "DIMSTYLE");
    for (const DRW_Vport& entry : data.VPorts)
        emitTypedTarget(entry.handle, "VPORT");
    for (const DRW_View& entry : data.views)
        emitTypedTarget(entry.handle, "VIEW");
    for (const DRW_UCS& entry : data.ucsList)
        emitTypedTarget(entry.handle, "UCS");
    for (const DRW_Textstyle& entry : data.textStyles)
        emitTypedTarget(entry.handle, "STYLE");
    for (const DRW_AppId& entry : data.appIds)
        emitTypedTarget(entry.handle, "APPID");
    for (const DRW_Dictionary& entry : data.dictionaries)
        emitTypedTarget(entry.handle, "DICTIONARY");
    for (const DRW_Group& entry : data.groups)
        emitTypedTarget(entry.handle, "GROUP");
    for (const DRW_Table& entry : data.tables)
        emitTypedTarget(entry.handle, "ACAD_TABLE");
    for (const DRW_TableContentObject& entry : data.tableContents)
        emitTypedTarget(entry.handle, "TABLECONTENT");
    for (const DRW_DataLink& entry : data.dataLinks)
        emitTypedTarget(entry.handle, "DATALINK");
    for (const DRW_Field& entry : data.fields)
        emitTypedTarget(entry.handle, "FIELD");
    for (const DRW_FieldList& entry : data.fieldLists)
        emitTypedTarget(entry.handle, "FIELDLIST");
    for (const DRW_DictionaryWithDefault& entry : data.dictionaryWithDefaults)
        emitTypedTarget(entry.handle, "DICTIONARYWDFLT");
    for (const DRW_AcDbPlaceholder& entry : data.placeholders)
        emitTypedTarget(entry.handle, "PLACEHOLDER");
    for (const DRW_MLineStyle& entry : data.mLineStyles)
        emitTypedTarget(entry.handle, "MLINESTYLE");
    for (const DRW_MLeaderStyle& entry : data.mLeaderStyles)
        emitTypedTarget(entry.handle, "MLEADERSTYLE");
    for (const DRW_TableStyle& entry : data.tableStyles)
        emitTypedTarget(entry.handle, "TABLESTYLE");
    for (const DRW_CellStyleMap& entry : data.cellStyleMaps)
        emitTypedTarget(entry.handle, "CELLSTYLEMAP");
    for (const DRW_DetailViewStyle& entry : data.detailViewStyles)
        emitTypedTarget(entry.handle, "DETAILVIEWSTYLE");
    for (const DRW_SectionViewStyle& entry : data.sectionViewStyles)
        emitTypedTarget(entry.handle, "SECTIONVIEWSTYLE");
    for (const DRW_Scale& entry : data.scales)
        emitTypedTarget(entry.handle, "SCALE");
    for (const DRW_DictionaryVar& entry : data.dictionaryVars)
        emitTypedTarget(entry.handle, "DICTIONARYVAR");
    for (const DRW_XRecord& entry : data.xRecords)
        emitTypedTarget(entry.handle, "XRECORD");
    for (const DRW_Material& entry : data.materials)
        emitTypedTarget(entry.handle, "MATERIAL");
    for (const DRW_VisualStyle& entry : data.visualStyles)
        emitTypedTarget(entry.handle, "VISUALSTYLE");
    for (const DRW_AssociativeObject& entry : data.dwgAssociativeObjects)
        emitTypedTarget(entry.handle, "ASSOCIATIVE");
    for (const DRW_DynamicBlockObject& entry : data.dynamicBlockObjects)
        emitTypedTarget(entry.handle, "DYNAMICBLOCK");
    for (const std::uint32_t target : xrecordHandleTargets) {
        const DRW_UnsupportedObject* sourceFrame =
            DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
                data, data.importGeneration, target);
        std::string_view frameKind = "OPAQUE";
        if (sourceFrame == nullptr) {
            sourceFrame =
                DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                    data, data.importGeneration, target);
            frameKind = "STANDARD";
        }
        if (sourceFrame == nullptr)
            continue;
        if (!firstXrecordTypedTarget)
            std::cout << ',';
        firstXrecordTypedTarget = false;
        std::cout << "{\"handle\":\"" << hex(target)
                  << "\",\"kind\":" << quote(frameKind)
                  << ",\"record\":" << quote(sourceFrame->m_recordName)
                  << ",\"class\":" << quote(sourceFrame->m_className)
                  << ",\"entity\":"
                  << (sourceFrame->m_isEntity ? "true" : "false")
                  << ",\"owner\":\""
                  << hex(sourceFrame->m_parentHandle) << "\"}";
    }
    return next();
}

template <typename Quote, typename Hex, typename EmitHandles, typename EmitReference,
          typename EmitReferenceArray, typename Next>
bool emitDynamicCensusGraphRoles(
        dx_data& data, const std::filesystem::path& sourcePath,
        const Quote& quote, const Hex& hex, const EmitHandles& emitHandles,
        const EmitReference& emitReference, const EmitReferenceArray& emitReferenceArray,
        const Next& next) {
    std::cout << "{\"source\":{\"path\":" << quote(sourcePath.string())
              << ",\"version\":\"AC1024\"},\"graphs\":[";
    for (std::size_t graphIndex = 0u;
         graphIndex < data.evaluationGraphs.size(); ++graphIndex) {
        const DRW_EvaluationGraph& graph = data.evaluationGraphs[graphIndex];
        if (graphIndex != 0u)
            std::cout << ',';
        std::cout << "{\"handle\":\"" << hex(graph.handle)
                  << "\",\"ownerDictionary\":\""
                  << hex(graph.parentHandle) << "\",\"reactors\":";
        emitHandles(graph.reactorHandles);
        std::cout << ",\"sourceFrame\":";
        const DRW_UnsupportedObject* graphFrame = nullptr;
        std::size_t graphFrameMatches = 0u;
        for (const DRW_UnsupportedObject& frame : data.acdsHistoryDwgFrames) {
            if (frame.m_handle != graph.handle)
                continue;
            graphFrame = &frame;
            ++graphFrameMatches;
        }
        if (graphFrameMatches != 1u || graphFrame == nullptr) {
            std::cout << "null";
        } else {
            if (graphFrame->m_objectType == 0
                || graphFrame->m_recordName != "ACAD_EVALUATION_GRAPH"
                || graphFrame->m_className != "AcDbEvalGraph"
                || graphFrame->m_version != DRW::AC1024
                || graphFrame->m_handle != graph.handle
                || graphFrame->m_parentHandle != graph.parentHandle
                || !graphFrame->m_isCustomClass || graphFrame->m_isEntity
                || graphFrame->m_rawBytes.size() != graphFrame->m_objectSize
                || graphFrame->m_bodyBitSize
                    > static_cast<std::uint64_t>(graphFrame->m_objectSize)
                        * 8u)
                return fail("evaluation-graph source frame identity is incomplete");
            std::cout << "{\"type\":" << graphFrame->m_objectType
                      << ",\"record\":" << quote(graphFrame->m_recordName)
                      << ",\"class\":" << quote(graphFrame->m_className)
                      << ",\"parent\":\""
                      << hex(graphFrame->m_parentHandle) << "\"}";
        }
        std::cout << ",\"values\":[" << graph.m_value96 << ','
                  << graph.m_value97 << "],\"nodes\":[";
        for (std::size_t index = 0u; index < graph.m_nodes.size(); ++index) {
            const DRW_EvaluationGraphNode& node = graph.m_nodes[index];
            if (index != 0u)
                std::cout << ',';
            std::cout << "{\"index\":" << node.m_index
                      << ",\"flags\":" << node.m_flags
                      << ",\"nextNodeIndex\":" << node.m_nextNodeIndex
                      << ",\"expression\":";
            emitReference(node.m_expressionHandle);
            std::cout << ",\"data\":[" << node.m_data1 << ','
                      << node.m_data2 << ',' << node.m_data3 << ','
                      << node.m_data4 << "]}";
        }
        std::cout << "],\"edges\":[";
        for (std::size_t index = 0u; index < graph.m_edges.size(); ++index) {
            const DRW_EvaluationGraphEdge& edge = graph.m_edges[index];
            if (index != 0u)
                std::cout << ',';
            std::cout << '[' << edge.m_value92 << ',' << edge.m_value93
                      << ',' << edge.m_value94 << ',' << edge.m_value91a
                      << ',' << edge.m_value91b << ',' << edge.m_value92a
                      << ',' << edge.m_value92b << ',' << edge.m_value92c
                      << ',' << edge.m_value92d << ',' << edge.m_value92e
                      << ']';
        }
        std::cout << "]}";
    }
    std::cout << "],\"owners\":[";
    bool firstOwner = true;
    for (const DRW_Dictionary& dictionary : data.dictionaries) {
        const auto graph = std::find_if(
            data.evaluationGraphs.begin(), data.evaluationGraphs.end(),
            [&dictionary](const DRW_EvaluationGraph& candidate) {
                return candidate.parentHandle == dictionary.handle;
            });
        if (graph == data.evaluationGraphs.end())
            continue;
        if (!firstOwner)
            std::cout << ',';
        firstOwner = false;
        const auto block = std::find_if(
            data.blockRecords.begin(), data.blockRecords.end(),
            [&dictionary](const DRW_Block_Record& candidate) {
                return candidate.handle == dictionary.parentHandle;
            });
        std::cout << "{\"dictionary\":\"" << hex(dictionary.handle)
                  << "\",\"blockRecord\":\"" << hex(dictionary.parentHandle)
                  << "\",\"blockName\":"
                  << (block == data.blockRecords.end()
                          ? "null" : quote(block->name))
                  << ",\"hardOwner\":" << dictionary.hardOwner
                  << ",\"cloning\":" << dictionary.cloning
                  << ",\"reactors\":";
        emitHandles(dictionary.reactorHandles);
        std::cout << ",\"xDictionary\":\"" << hex(dictionary.xDictHandle)
                  << "\",\"entries\":[";
        for (std::size_t index = 0u; index < dictionary.m_entries.size();
             ++index) {
            const DRW_Dictionary::Entry& entry = dictionary.m_entries[index];
            if (index != 0u)
                std::cout << ',';
            std::cout << "{\"key\":" << quote(entry.m_name)
                      << ",\"target\":";
            emitReference(entry.m_handle);
            std::cout << '}';
        }
        std::cout << "]}";
    }
    std::cout << "],\"nestedDictionaries\":[";
    bool firstNested = true;
    for (const DRW_Dictionary& parent : data.dictionaries) {
        const bool isGraphOwner = std::any_of(
            data.evaluationGraphs.begin(), data.evaluationGraphs.end(),
            [&parent](const DRW_EvaluationGraph& candidate) {
                return candidate.parentHandle == parent.handle;
            });
        if (!isGraphOwner)
            continue;
        for (const DRW_Dictionary::Entry& entry : parent.m_entries) {
            const auto nested = std::find_if(
                data.dictionaries.begin(), data.dictionaries.end(),
                [&entry](const DRW_Dictionary& candidate) {
                    return candidate.handle == entry.m_handle;
                });
            if (nested == data.dictionaries.end())
                continue;
            if (!firstNested)
                std::cout << ',';
            firstNested = false;
            std::cout << "{\"parent\":\"" << hex(parent.handle)
                      << "\",\"key\":" << quote(entry.m_name)
                      << ",\"dictionary\":\"" << hex(nested->handle)
                      << "\",\"owner\":\"" << hex(nested->parentHandle)
                      << "\",\"reactors\":";
            emitHandles(nested->reactorHandles);
            std::cout << ",\"entries\":[";
            for (std::size_t index = 0u; index < nested->m_entries.size();
                 ++index) {
                if (index != 0u)
                    std::cout << ',';
                std::cout << "{\"key\":"
                          << quote(nested->m_entries[index].m_name)
                          << ",\"target\":";
                emitReference(nested->m_entries[index].m_handle);
                std::cout << '}';
            }
            std::cout << "]}";
        }
    }
    std::cout << "],\"sortEnts\":[";
    bool firstSortEnts = true;
    for (const DRW_SortEntsTable& table : data.sortEntsTables) {
        const bool selected = std::any_of(
            data.evaluationGraphs.begin(), data.evaluationGraphs.end(),
            [&data, &table](const DRW_EvaluationGraph& graph) {
                if (graph.parentHandle != table.parentHandle)
                    return false;
                const auto owner = std::find_if(
                    data.dictionaries.begin(), data.dictionaries.end(),
                    [&graph](const DRW_Dictionary& candidate) {
                        return candidate.handle == graph.parentHandle;
                    });
                return owner != data.dictionaries.end()
                    && std::any_of(
                        owner->m_entries.begin(), owner->m_entries.end(),
                        [&table](const DRW_Dictionary::Entry& entry) {
                            return entry.m_handle == table.handle;
                        });
            });
        if (!selected)
            continue;
        if (table.m_entityHandles.size() != table.m_sortHandles.size())
            return fail("selected SORTENTSTABLE pair counts differ");
        if (!firstSortEnts)
            std::cout << ',';
        firstSortEnts = false;
        std::cout << "{\"handle\":\"" << hex(table.handle)
                  << "\",\"owner\":";
        emitReference(table.parentHandle);
        std::cout << ",\"blockOwner\":";
        emitReference(table.m_blockOwnerHandle);
        std::cout << ",\"reactors\":";
        emitReferenceArray(table.reactorHandles);
        std::cout << ",\"entries\":[";
        for (std::size_t index = 0u;
             index < table.m_entityHandles.size(); ++index) {
            if (index != 0u)
                std::cout << ',';
            std::cout << "{\"entity\":";
            emitReference(table.m_entityHandles[index]);
            std::cout << ",\"sortHandle\":";
            emitReference(table.m_sortHandles[index]);
            std::cout << '}';
        }
        std::cout << "]}";
    }
    return next();
}

bool dynamicBlockSourceGraphCensus(const std::filesystem::path& sourcePath) {
    dx_data data;
    dx_iface reader;
    if (!reader.fileImport(sourcePath.string(), &data, false)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024)
        return fail("dynamic-block graph census requires an AC1024 DWG");
    const auto quote = [](std::string_view value) {
        std::string result("\"");
        for (const unsigned char ch : value) {
            switch (ch) {
            case '\\': result += "\\\\"; break;
            case '"': result += "\\\""; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (ch < 0x20u) {
                    constexpr char digits[] = "0123456789abcdef";
                    result += "\\u00";
                    result += digits[ch >> 4];
                    result += digits[ch & 0x0fu];
                } else {
                    result += static_cast<char>(ch);
                }
            }
        }
        result += '"';
        return result;
    };
    const auto hex = [](std::uint32_t value) {
        std::ostringstream text;
        text << "0x" << std::hex << std::uppercase << value;
        return text.str();
    };
    const auto emitHandles = [&hex](const std::vector<std::uint32_t>& values) {
        std::cout << '[';
        for (std::size_t index = 0u; index < values.size(); ++index) {
            if (index != 0u)
                std::cout << ',';
            std::cout << '"' << hex(values[index]) << '"';
        }
        std::cout << ']';
    };
    const auto emitInts = [](const std::vector<std::int32_t>& values) {
        std::cout << '[';
        for (std::size_t index = 0u; index < values.size(); ++index) {
            if (index != 0u)
                std::cout << ',';
            std::cout << values[index];
        }
        std::cout << ']';
    };
    const auto emitPoint = [](const DRW_Coord& point) {
        std::cout << '[' << std::setprecision(17) << point.x << ','
                  << point.y << ',' << point.z << ']';
    };

    using RoleList = std::vector<std::string>;
    std::unordered_map<std::uint32_t, RoleList> roles;
    std::unordered_map<std::uint32_t, const DRW_DynamicBlockObject*>
        dynamicObjectsByHandle;
    roles.reserve(data.dynamicBlockObjects.size() + data.evaluationGraphs.size()
                  + data.dictionaries.size() + data.blockRecords.size()
                  + data.dwgAssociativeObjects.size()
                  + data.sortEntsTables.size());
    dynamicObjectsByHandle.reserve(data.dynamicBlockObjects.size());
    const auto addRole = [&roles](std::uint32_t handle, std::string role) {
        if (handle != 0u && handle != DRW::NoHandle)
            roles[handle].push_back(std::move(role));
    };
    for (const DRW_DynamicBlockObject& object : data.dynamicBlockObjects) {
        addRole(object.handle, "DYNAMIC:" + object.m_recordName);
        dynamicObjectsByHandle.emplace(object.handle, &object);
    }
    for (const DRW_EvaluationGraph& graph : data.evaluationGraphs)
        addRole(graph.handle, "EVALUATION_GRAPH");
    for (const DRW_Dictionary& dictionary : data.dictionaries)
        addRole(dictionary.handle, "DICTIONARY");
    for (const DRW_Block_Record& block : data.blockRecords)
        addRole(block.handle, "BLOCK_RECORD:" + block.name);
    for (const DRW_SortEntsTable& table : data.sortEntsTables)
        addRole(table.handle, "SORTENTSTABLE");
    for (const DRW_AssociativeObject& object : data.dwgAssociativeObjects)
        addRole(object.handle, "ASSOCIATIVE:" + object.m_recordName);
    const auto addEntities = [&addRole](
            const std::list<DRW_Entity*>& entities,
            std::uint32_t ownerHandle) {
        for (const DRW_Entity* entity : entities) {
            if (entity == nullptr)
                continue;
            addRole(entity->handle,
                "ENTITY:" + std::to_string(static_cast<int>(entity->eType))
                    + ":owner=" + std::to_string(ownerHandle));
        }
    };
    if (data.mBlock != nullptr)
        addEntities(data.mBlock->ent, data.mBlock->parentHandle);
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block != nullptr)
            addEntities(block->ent, block->parentHandle);
    }
    const auto targetRole = [&roles, &hex](std::uint32_t handle) {
        const auto found = roles.find(handle);
        if (found == roles.end())
            return std::string("UNRESOLVED");
        if (found->second.size() != 1u)
            return std::string("AMBIGUOUS:")
                + std::to_string(found->second.size());
        return found->second.front() + "@" + hex(handle);
    };
    std::unordered_set<std::uint32_t> referencedAssociativeHandles;
    for (const DRW_DynamicBlockObject& object : data.dynamicBlockObjects) {
        const auto addAssociativeReference = [&roles,
                &referencedAssociativeHandles](std::uint32_t handle) {
            const auto target = roles.find(handle);
            if (target == roles.end())
                return;
            if (std::any_of(target->second.begin(), target->second.end(),
                    [](const std::string& role) {
                        return role.compare(0u, 12u, "ASSOCIATIVE:") == 0;
                    }))
                referencedAssociativeHandles.insert(handle);
        };
        if (object.m_recordName == "BLOCKPARAMDEPENDENCYBODY")
            addAssociativeReference(object.parentHandle);
        addAssociativeReference(object.m_constraintDependencyHandle);
        for (const std::uint32_t handle : object.reactorHandles)
            addAssociativeReference(handle);
        for (const std::uint32_t handle : object.m_dependencyHandles)
            addAssociativeReference(handle);
    }
    bool associativeClosureChanged = true;
    while (associativeClosureChanged) {
        associativeClosureChanged = false;
        for (const DRW_AssociativeObject& object : data.dwgAssociativeObjects) {
            if (referencedAssociativeHandles.count(object.handle) == 0u)
                continue;
            const auto addAssociativeReference = [&roles,
                    &referencedAssociativeHandles,
                    &associativeClosureChanged](std::uint32_t handle) {
                const auto target = roles.find(handle);
                if (target == roles.end()
                    || !std::any_of(target->second.begin(), target->second.end(),
                        [](const std::string& role) {
                            return role.compare(0u, 12u, "ASSOCIATIVE:") == 0;
                        }))
                    return;
                associativeClosureChanged =
                    referencedAssociativeHandles.insert(handle).second
                    || associativeClosureChanged;
            };
            addAssociativeReference(static_cast<std::uint32_t>(
                object.parentHandle));
            addAssociativeReference(object.m_owningNetworkHandle);
            addAssociativeReference(object.m_actionBodyHandle);
            addAssociativeReference(object.m_dependencyHandle);
            addAssociativeReference(object.m_readDependencyHandle);
            addAssociativeReference(object.m_writeDependencyHandle);
            addAssociativeReference(object.m_dependencyNodeHandle);
            addAssociativeReference(object.m_dependencyBodyHandle);
            for (const std::uint32_t handle : object.reactorHandles)
                addAssociativeReference(handle);
            for (const DRW_AssociativeHandleRef& ref : object.m_dependencies)
                addAssociativeReference(ref.m_handle);
            for (const DRW_AssociativeHandleRef& ref : object.m_actions)
                addAssociativeReference(ref.m_handle);
            for (const std::uint32_t handle : object.m_ownedParams)
                addAssociativeReference(handle);
            for (const std::uint32_t handle : object.m_ownedActions)
                addAssociativeReference(handle);
            for (const std::uint32_t handle : object.m_constraintActions)
                addAssociativeReference(handle);
        }
    }
    const auto emitReference = [&hex, &quote, &targetRole](
                                   std::uint32_t handle) {
        std::cout << "{\"handle\":\"" << hex(handle)
                  << "\",\"target\":" << quote(targetRole(handle)) << '}';
    };
    const auto emitOptionalReference = [&emitReference](
            std::uint32_t handle) {
        if (handle == 0u || handle == DRW::NoHandle)
            std::cout << "null";
        else
            emitReference(handle);
    };
    const auto emitReferenceArray = [&emitReference](
            const std::vector<std::uint32_t>& values) {
        std::cout << '[';
        for (std::size_t index = 0u; index < values.size(); ++index) {
            if (index != 0u)
                std::cout << ',';
            emitReference(values[index]);
        }
        std::cout << ']';
    };

    return emitDynamicCensusGraphRoles(data, sourcePath, quote, hex, emitHandles,
        emitReference, emitReferenceArray, [&]() {
            return emitDynamicCensusTargets(data, referencedAssociativeHandles,
                quote, hex, emitReference, emitOptionalReference, emitReferenceArray, [&]() {
                    return emitDynamicCensusObjects(data, dynamicObjectsByHandle, quote, hex,
                        emitInts, emitPoint, emitReference, emitReferenceArray);
                });
        });
}
}
