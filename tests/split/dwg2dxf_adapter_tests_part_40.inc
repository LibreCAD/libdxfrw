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
bool rootScaleWriterClosure(const std::filesystem::path& directory,
                            bool binary) {
    const std::string encoding = binary ? "bin" : "ascii";
    const auto source = directory / ("root-scale-source-" + encoding + ".dxf");
    if (!generateRootScaleControl(source, binary))
        return false;

    dx_data imported;
    dx_iface reader;
    if (!reader.fileImport(source.string(), &imported, false)
        || !imported.hasNamedObjectDictionary
        || imported.namedObjectDictionary.handle != 0xCu
        || imported.scales.size() != 2u
        || imported.scales.front().handle != 0x1Cu
        || imported.scales.front().parentHandle != 0xAu
        || imported.scales.front().name != "1:10"
        || imported.scales.back().handle != 0x2Cu
        || imported.scales.back().parentHandle != 0xAu
        || imported.scales.back().name != "1:20"
        || imported.rawNamedResourceObjects.size() != 2u
        || imported.rawNamedResourceObjects.front().handle != 0x1Cu
        || imported.rawNamedResourceObjects.front().parentHandle != 0xAu
        || imported.rawNamedResourceObjects.back().handle != 0x2Cu
        || imported.rawNamedResourceObjects.back().parentHandle != 0xAu)
        return fail("NOD-rooted SCALE source identity did not import");
    if (!namedObjectRootCardinalityAndRetry(directory, source,
            "ACAD_SCALELIST", "scalelist", DRW::AC1027, binary))
        return false;

    const auto rawOutput = directory / ("root-scale-raw-" + encoding + ".dxf");
    dx_iface rawWriter;
    if (!rawWriter.fileExport(rawOutput.string(), DRW::AC1027, binary,
                              &imported, true, true))
        return fail("strict DXF-source root SCALE export failed: "
            + rawWriter.extensionGraphFailureDetail());

    dx_data rawReadback;
    dx_iface rawReader;
    if (!rawReader.fileImport(rawOutput.string(), &rawReadback, false))
        return fail("could not read back raw root SCALE output");
    const auto findRootScaleDictionary = [](const dx_data& data) {
        const auto entry = std::find_if(
            data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& value) {
                std::string key = value.m_name;
                for (char& character : key) {
                    if (character >= 'a' && character <= 'z')
                        character = static_cast<char>(character - 'a' + 'A');
                }
                return key == "ACAD_SCALELIST";
            });
        if (entry == data.namedObjectDictionary.m_entries.end())
            return data.dictionaries.end();
        return std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
            [&entry](const DRW_Dictionary& value) {
                return value.handle == entry->m_handle;
            });
    };
    const auto rawScaleDictionary = findRootScaleDictionary(rawReadback);
    const std::size_t rawScaleRootMatches = static_cast<std::size_t>(
        std::count_if(
            rawReadback.namedObjectDictionary.m_entries.begin(),
            rawReadback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& value) {
                std::string key = value.m_name;
                for (char& character : key) {
                    if (character >= 'a' && character <= 'z')
                        character = static_cast<char>(character - 'a' + 'A');
                }
                return key == "ACAD_SCALELIST";
            }));
    if (!rawReadback.hasNamedObjectDictionary
        || rawReadback.namedObjectDictionary.parentHandle != 0u
        || rawScaleRootMatches != 1u
        || rawScaleDictionary == rawReadback.dictionaries.end()
        || rawScaleDictionary->parentHandle != 0xCu
        || rawScaleDictionary->m_entries.size() != 2u
        || rawScaleDictionary->m_entries.front().m_name != "1:10"
        || rawScaleDictionary->m_entries.back().m_name != "1:20"
        || rawReadback.scales.size() != 2u
        || rawReadback.scales.front().handle == 0x1Cu
        || rawReadback.scales.front().handle
            != rawScaleDictionary->m_entries.front().m_handle
        || rawReadback.scales.front().parentHandle
            != rawScaleDictionary->handle
        || rawReadback.scales.front().name != "1:10"
        || rawReadback.scales.front().flag != 0
        || rawReadback.scales.front().paperUnits != 1.0
        || rawReadback.scales.front().drawingUnits != 10.0
        || rawReadback.scales.front().isUnitScale
        || rawReadback.scales.back().name != "1:20"
        || rawReadback.scales.back().drawingUnits != 20.0
        || rawReadback.scales.back().parentHandle
            != rawScaleDictionary->handle
        || rawReadback.scales.back().handle
            != rawScaleDictionary->m_entries.back().m_handle
        || rawReadback.rawNamedResourceObjects.size() != 2u
        || rawReadback.rawNamedResourceObjects.front().handle
            != rawReadback.scales.front().handle
        || rawReadback.rawNamedResourceObjects.back().handle
            != rawReadback.scales.back().handle
        || dxfClassInstanceCount(rawReadback, "SCALE", "AcDbScale") != 2
        || std::none_of(rawReadback.rawNamedResourceObjects.front().groups.begin(),
                        rawReadback.rawNamedResourceObjects.front().groups.end(),
                        [](const DRW_Variant& group) {
                            return group.code() == 302
                                && group.type() == DRW_Variant::STRING
                                && std::string(group.c_str())
                                    == "preserve-scale-opaque-tag";
                        }))
        return fail("raw root SCALE output lost graph edges or opaque tag");

    std::vector<std::pair<std::string, std::string>> objectRecordOrder;
    if (!readDxfObjectsRecordOrder(rawOutput, binary, objectRecordOrder)
        || objectRecordOrder.empty()
        || objectRecordOrder.front().first != "DICTIONARY"
        || objectRecordOrder.front().second
            != std::to_string(rawReadback.namedObjectDictionary.handle)
        || rawReadback.namedObjectDictionary.parentHandle != 0u)
        return fail("SCALE output did not emit the actual NOD first");
    std::set<std::string> emittedScaleObjectHandles;
    for (const auto& record : objectRecordOrder) {
        if (record.second.empty()
            || !emittedScaleObjectHandles.insert(record.second).second)
            return fail("SCALE output has a missing or duplicate OBJECTS handle");
    }
    const auto recordIndex = [&objectRecordOrder](
            const char* recordName, std::uint32_t handle) {
        const std::string handleText = std::to_string(handle);
        const auto found = std::find_if(objectRecordOrder.begin(),
            objectRecordOrder.end(), [&recordName, &handleText](
                const auto& record) {
                return record.first == recordName
                    && record.second == handleText;
            });
        return found == objectRecordOrder.end()
            ? objectRecordOrder.size()
            : static_cast<std::size_t>(found - objectRecordOrder.begin());
    };
    const std::size_t scaleDictionaryIndex = recordIndex(
        "DICTIONARY", rawScaleDictionary->handle);
    if (scaleDictionaryIndex == objectRecordOrder.size())
        return fail("SCALE root dictionary is absent from OBJECTS order");
    for (const DRW_Scale& scale : rawReadback.scales) {
        const std::size_t scaleIndex = recordIndex("SCALE", scale.handle);
        if (scaleIndex == objectRecordOrder.size()
            || scaleDictionaryIndex >= scaleIndex)
            return fail("SCALE was emitted before its owning root dictionary");
    }

    dx_data wrongOwner;
    if (!reader.fileImport(source.string(), &wrongOwner, false))
        return fail("could not reload SCALE wrong-owner control");
    wrongOwner.scales.front().parentHandle = 0xBu;
    const auto rejectedOutput = directory
        / ("root-scale-rejected-" + encoding + ".dxf");
    const std::string sentinel = "existing output must survive\n";
    { std::ofstream previous(rejectedOutput); previous << sentinel; }
    dx_iface rejectingWriter;
    if (rejectingWriter.fileExport(rejectedOutput.string(), DRW::AC1027,
                                   binary, &wrongOwner, false, true))
        return fail("wrong-owner SCALE/raw carrier pair was accepted");
    std::ifstream preservedInput(rejectedOutput, std::ios::binary);
    const std::string preserved((std::istreambuf_iterator<char>(preservedInput)),
                                std::istreambuf_iterator<char>());
    if (preserved != sentinel)
        return fail("wrong-owner SCALE rejection replaced the destination");
    wrongOwner.scales.front().parentHandle =
        wrongOwner.rawNamedResourceObjects.front().parentHandle;
    const auto correctedOutput = directory
        / ("root-scale-retry-" + encoding + ".dxf");
    if (!rejectingWriter.fileExport(correctedOutput.string(), DRW::AC1027,
                                    binary, &wrongOwner, false, true))
        return fail("corrected SCALE graph did not retry on the same adapter");
    dx_data retryReadback;
    dx_iface retryReader;
    if (!retryReader.fileImport(correctedOutput.string(), &retryReadback, false)
        || retryReadback.scales.size() != 2u
        || retryReadback.scales.front().parentHandle == 0xAu
        || dxfClassInstanceCount(retryReadback, "SCALE", "AcDbScale") != 2)
        return fail("SCALE retry output did not preserve its owner/class graph");

    dx_data typedSource;
    if (!reader.fileImport(source.string(), &typedSource, false))
        return fail("could not reload root SCALE typed-output control");
    typedSource.rawNamedResourceObjects.clear();
    typedSource.sourceFormat = dx_source_format::DWG;
    // A generated typed-output route is not evidence of a DWG read.
    typedSource.scales.front().drawingUnits = 48.0;
    const auto typedOutput = directory
        / ("root-scale-typed-" + encoding + ".dxf");
    dx_iface typedWriter;
    const std::string forgedSentinel =
        "forged DWG provenance must preserve destination\n";
    { std::ofstream previous(typedOutput); previous << forgedSentinel; }
    if (typedWriter.fileExport(typedOutput.string(), DRW::AC1027, binary,
                               &typedSource, false, true))
        return fail("forged SCALE DWG provenance was accepted");
    std::ifstream forgedInput(typedOutput, std::ios::binary);
    const std::string forgedPreserved(
        (std::istreambuf_iterator<char>(forgedInput)),
        std::istreambuf_iterator<char>());
    if (forgedPreserved != forgedSentinel)
        return fail("forged SCALE provenance rejection replaced destination");
    dx_data validTypedSource;
    if (!reader.fileImport(source.string(), &validTypedSource, false))
        return fail("could not reload SCALE synthetic DWG control");
    validTypedSource.rawNamedResourceObjects.clear();
    validTypedSource.scales.front().drawingUnits = 48.0;
    setSyntheticNamedResourceDwgReceipt(validTypedSource, DRW::AC1027);
    if (!validTypedSource.hasSingleSuccessfulNamedResourceImport())
        return fail("synthetic SCALE DWG import receipt is internally invalid");
    if (typedWriter.fileExport(typedOutput.string(), DRW::AC1027, binary,
                               &validTypedSource, false, true))
        return fail("synthetic SCALE DWG read receipt authorized strict output");
    std::ifstream incompleteReadInput(typedOutput, std::ios::binary);
    const std::string incompleteReadPreserved(
        (std::istreambuf_iterator<char>(incompleteReadInput)),
        std::istreambuf_iterator<char>());
    if (incompleteReadPreserved != forgedSentinel)
        return fail("incomplete SCALE DWG read refusal replaced destination");
    return true;
}

std::array<DRW_MLineVertex, 2> expectedMLineVectorVertices() {
    return {{
        {{1.25, 2.5, 3.75}, {4.25, 5.5, 6.75},
         {7.25, 8.5, 9.75}, {{10.25, 11.5}, {12.25}},
         {{13.25}, {14.25, 15.5}}},
        {{13.25, 14.5, 15.75}, {16.25, 17.5, 18.75},
         {19.25, 20.5, 21.75}, {{22.25, 23.5}, {24.25}},
         {{25.25}, {26.25, 27.5}}}
    }};
}

bool sameMLineVectorPayload(const DRW_MLine& actual) {
    const auto expected = expectedMLineVectorVertices();
    if (actual.styleName != "STANDARD" || actual.styleHandle != 0x1Cu
        || actual.scale != 1.0 || actual.justification != 1
        || actual.openClosed != 1 || actual.numLines != 2u
        || actual.numVerts != 2u || actual.basePoint.x != 0.0
        || actual.basePoint.y != 0.0 || actual.basePoint.z != 0.0
        || actual.extPoint.x != 0.0 || actual.extPoint.y != 0.0
        || actual.extPoint.z != 1.0 || actual.vertlist.size() != expected.size())
        return false;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const DRW_MLineVertex& lhs = actual.vertlist[index];
        const DRW_MLineVertex& rhs = expected[index];
        if (lhs.position.x != rhs.position.x
            || lhs.position.y != rhs.position.y
            || lhs.position.z != rhs.position.z
            || lhs.vertexDir.x != rhs.vertexDir.x
            || lhs.vertexDir.y != rhs.vertexDir.y
            || lhs.vertexDir.z != rhs.vertexDir.z
            || lhs.miterDir.x != rhs.miterDir.x
            || lhs.miterDir.y != rhs.miterDir.y
            || lhs.miterDir.z != rhs.miterDir.z
            || lhs.segParms != rhs.segParms
            || lhs.areaFillParms != rhs.areaFillParms)
            return false;
    }
    return true;
}

bool generateRootMLineStyleControl(const std::filesystem::path& path,
                                   bool binary, int reorderedFamily = 0,
                                   int duplicateComponentCode = 0,
                                   bool lateLineCount = false,
                                   int duplicateStyleCode = 0) {
    const bool includeVectorPayload = reorderedFamily != 0
        || duplicateComponentCode != 0;
    std::ofstream output(path, std::ios::binary);
    if (!output)
        return fail("could not create root MLINESTYLE control");
    std::unique_ptr<dxfWriter> writer;
    if (binary) {
        output.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
        writer = std::make_unique<dxfWriterBinary>(&output);
    } else {
        writer = std::make_unique<dxfWriterAscii>(&output);
    }
    writer->setVersion("AC1027", true);
    writer->writeString(0, "SECTION");
    writer->writeString(2, "HEADER");
    writer->writeString(9, "$ACADVER");
    writer->writeString(1, "AC1027");
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "TABLES");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "BLOCK_RECORD");
    writer->writeString(5, "20");
    writer->writeString(330, "0");
    writer->writeString(100, "AcDbSymbolTable");
    writer->writeInt16(70, 2);
    for (const auto& blockRecord : std::array<std::pair<const char*, const char*>, 2>{{
             {"1F", "*Model_Space"}, {"1E", "*Paper_Space"}}}) {
        writer->writeString(0, "BLOCK_RECORD");
        writer->writeString(5, blockRecord.first);
        writer->writeString(330, "20");
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbBlockTableRecord");
        writer->writeString(2, blockRecord.second);
        writer->writeInt16(70, 0);
    }
    writer->writeString(0, "ENDTAB");
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "ENTITIES");
    writer->writeString(0, "MLINE");
    writer->writeString(5, "40");
    writer->writeString(330, "1F");
    writer->writeString(100, "AcDbEntity");
    writer->writeString(8, "0");
    writer->writeString(100, "AcDbMline");
    writer->writeString(2, "STANDARD");
    writer->writeString(340, "1C");
    writer->writeDouble(40, 1.0);
    writer->writeInt16(70, 1);
    writer->writeInt16(71, 1);
    writer->writeInt16(72, includeVectorPayload ? 2 : 0);
    if (!includeVectorPayload || !lateLineCount)
        writer->writeInt16(73, includeVectorPayload ? 2 : 1);
    writer->writeDouble(10, 0.0);
    writer->writeDouble(20, 0.0);
    writer->writeDouble(30, 0.0);
    if (includeVectorPayload) {
        const auto vertices = expectedMLineVectorVertices();
        const auto coordinate = [](const DRW_MLineVertex& vertex, int family) {
            if (family == 0) return vertex.position;
            if (family == 1) return vertex.vertexDir;
            return vertex.miterDir;
        };
        const auto writeComponent = [&](int code, int family, int axis) {
            for (std::size_t index = 0; index < vertices.size(); ++index) {
                const DRW_Coord value = coordinate(vertices[index], family);
                const double component = axis == 0 ? value.x
                    : axis == 1 ? value.y : value.z;
                writer->writeDouble(code, component);
                if (duplicateComponentCode == code && index == 0u)
                    writer->writeDouble(code, component);
            }
        };
        const auto writeFamily = [&](int family,
                                     const std::array<int, 3>& codes) {
            if (reorderedFamily == family + 1) {
                writeComponent(codes[1], family, 1);
                writeComponent(codes[2], family, 2);
                writeComponent(codes[0], family, 0);
                return;
            }
            for (const DRW_MLineVertex& vertex : vertices) {
                const DRW_Coord value = coordinate(vertex, family);
                writer->writeDouble(codes[0], value.x);
                writer->writeDouble(codes[1], value.y);
                writer->writeDouble(codes[2], value.z);
            }
        };
        writeFamily(0, {{11, 21, 31}});
        writeFamily(1, {{12, 22, 32}});
        writeFamily(2, {{13, 23, 33}});
        for (const DRW_MLineVertex& vertex : vertices) {
            for (std::size_t element = 0; element < 2u; ++element) {
                const auto& segment = vertex.segParms[element];
                const auto& fill = vertex.areaFillParms[element];
                writer->writeInt16(74, static_cast<int>(segment.size()));
                for (double value : segment)
                    writer->writeDouble(41, value);
                writer->writeInt16(75, static_cast<int>(fill.size()));
                for (double value : fill)
                    writer->writeDouble(42, value);
            }
        }
        if (lateLineCount)
            writer->writeInt16(73, 2);
        writer->writeString(0, "LINE");
        writer->writeString(5, "41");
        writer->writeString(330, "1F");
        writer->writeString(100, "AcDbEntity");
        writer->writeString(8, "0");
        writer->writeString(100, "AcDbLine");
        writer->writeDouble(10, 31.0);
        writer->writeDouble(20, 32.0);
        writer->writeDouble(30, 33.0);
        writer->writeDouble(11, 34.0);
        writer->writeDouble(21, 35.0);
        writer->writeDouble(31, 36.0);
    }
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "OBJECTS");
    writer->writeString(0, "DICTIONARY");
    writer->writeString(5, "C");
    writer->writeString(330, "0");
    writer->writeString(100, "AcDbDictionary");
    writer->writeInt16(280, 1);
    writer->writeInt16(281, 1);
    writer->writeString(3, "ACAD_MLINESTYLE");
    writer->writeString(350, "A");
    writer->writeString(0, "DICTIONARY");
    writer->writeString(5, "A");
    writer->writeString(330, "C");
    writer->writeString(100, "AcDbDictionary");
    writer->writeInt16(280, 1);
    writer->writeInt16(281, 1);
    writer->writeString(3, "STANDARD");
    writer->writeString(350, "1C");
    writer->writeString(0, "MLINESTYLE");
    writer->writeString(5, "1C");
    writer->writeString(330, "A");
    writer->writeString(100, "AcDbMlineStyle");
    writer->writeString(2, "STANDARD");
    writer->writeInt16(70, 0);
    if (duplicateStyleCode == 70)
        writer->writeInt16(70, 0);
    writer->writeString(3, "generated rooted mline style");
    if (duplicateStyleCode == 3)
        writer->writeString(3, "generated rooted mline style");
    writer->writeInt16(62, 256);
    if (duplicateStyleCode == 62)
        writer->writeInt16(62, 256);
    writer->writeDouble(51, 0.0);
    if (duplicateStyleCode == 51)
        writer->writeDouble(51, 0.0);
    writer->writeDouble(52, 0.0);
    if (duplicateStyleCode == 52)
        writer->writeDouble(52, 0.0);
    writer->writeInt16(71, includeVectorPayload ? 2 : 1);
    if (duplicateStyleCode == 71)
        writer->writeInt16(71, includeVectorPayload ? 2 : 1);
    writer->writeDouble(49, 0.5);
    writer->writeInt16(62, 0);
    writer->writeString(6, "CONTINUOUS");
    if (includeVectorPayload) {
        writer->writeDouble(49, -0.5);
        writer->writeInt16(62, 0);
        writer->writeString(6, "CONTINUOUS");
    }
    writer->writeString(300, "preserve-mline-opaque-tag");
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return !writer->hasWriteError() && output.good();
}

bool mLineStyleDuplicateSingletonFields() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto scratch = std::filesystem::temp_directory_path()
        / ("libdxfrw-mlinestyle-duplicate-fields-"
           + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error) || error)
        return fail("could not reserve MLINESTYLE duplicate-field scratch");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{scratch};

    const std::array<int, 6> singletonCodes{{70, 3, 62, 51, 52, 71}};
    dx_iface reader;
    for (const int code : singletonCodes) {
        for (const bool binary : {false, true}) {
            const auto input = scratch
                / ("duplicate-" + std::to_string(code)
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!generateRootMLineStyleControl(input, binary, 0, 0, false,
                                               code))
                return fail("could not create duplicate MLINESTYLE field "
                            + std::to_string(code));
            dx_data rejected;
            if (reader.fileImport(input.string(), &rejected, false)
                || !rejected.mLineStyles.empty())
                return fail("MLINESTYLE accepted duplicate singleton group "
                            + std::to_string(code));
        }
    }

    const auto valid = scratch / "valid.dxf";
    if (!generateRootMLineStyleControl(valid, false))
        return false;
    dx_data corrected;
    if (!reader.fileImport(valid.string(), &corrected, false)
        || corrected.mLineStyles.size() != 1u
        || corrected.mLineStyles.front().elements.size() != 1u)
        return fail("valid MLINESTYLE did not retry through the same adapter");
    return true;
}

bool generateUnusedCurrentMLineStyleControl(
        const std::filesystem::path& path, bool binary) {
    std::ofstream output(path, std::ios::binary);
    if (!output)
        return fail("could not create unused current MLINESTYLE control");
    std::unique_ptr<dxfWriter> writer;
    if (binary) {
        output.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
        writer = std::make_unique<dxfWriterBinary>(&output);
    } else {
        writer = std::make_unique<dxfWriterAscii>(&output);
    }
    writer->setVersion("AC1014", true);
    writer->writeString(0, "SECTION");
    writer->writeString(2, "HEADER");
    writer->writeString(9, "$ACADVER");
    writer->writeString(1, "AC1014");
    writer->writeString(9, "$CMLSTYLE");
    writer->writeString(2, "STANDARD");
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "ENTITIES");
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "OBJECTS");
    writer->writeString(0, "DICTIONARY");
    writer->writeString(5, "C");
    writer->writeString(330, "0");
    writer->writeString(100, "AcDbDictionary");
    writer->writeInt16(280, 1);
    writer->writeInt16(281, 1);
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return !writer->hasWriteError() && output.good();
}

bool rootMLineStyleWriterClosure(const std::filesystem::path& directory,
                                 bool binary) {
    const std::string encoding = binary ? "bin" : "ascii";
    const auto source = directory / ("root-mlinestyle-source-" + encoding + ".dxf");
    if (!generateRootMLineStyleControl(source, binary))
        return false;

    dx_data imported;
    dx_iface reader;
    if (!reader.fileImport(source.string(), &imported, false)
        || !imported.hasSingleSuccessfulNamedResourceImport()
        || !imported.hasNamedObjectDictionary
        || imported.namedObjectDictionary.handle != 0xCu
        || imported.mLineStyles.size() != 1u
        || imported.mLineStyles.front().handle != 0x1Cu
        || imported.mLineStyles.front().parentHandle != 0xAu
        || imported.mLineStyles.front().name != "STANDARD"
        || imported.mLineStyles.front().elements.size() != 1u
        || imported.rawNamedResourceObjects.size() != 1u
        || imported.rawNamedResourceObjects.front().name != "MLINESTYLE"
        || imported.rawNamedResourceObjects.front().handle != 0x1Cu
        || imported.rawNamedResourceObjects.front().parentHandle != 0xAu)
        return fail("NOD-rooted MLINESTYLE source identity did not import");

    const std::string reservedIndexSentinel =
        "existing MLINESTYLE output must survive\n";
    for (const bool mutateFill : {true, false}) {
        dx_data anomalous;
        dx_iface anomalousReader;
        if (!anomalousReader.fileImport(source.string(), &anomalous, false)
            || anomalous.mLineStyles.size() != 1u)
            return fail("could not reload MLINESTYLE CMC-index refusal control");
        // DXF-origin exports replay the complete validated raw carrier and
        // intentionally ignore edits to its typed projection. Convert this
        // generated control to the typed-only DWG-origin receipt so the test
        // exercises the typed MLINESTYLE serializer admission path.
        setSyntheticNamedResourceDwgReceipt(anomalous, DRW::AC1027);
        if (!anomalous.hasSingleSuccessfulNamedResourceImport())
            return fail("synthetic typed-only MLINESTYLE receipt did not validate");
        const std::string fieldName = mutateFill ? "fill" : "element";
        if (mutateFill) {
            anomalous.mLineStyles.front().fillColorDwgIndex = 256u;
        } else {
            if (anomalous.mLineStyles.front().elements.empty())
                return fail("MLINESTYLE CMC-index control has no element");
            anomalous.mLineStyles.front().elements.front().colorDwgIndex = 256u;
        }
        const auto rejectedOutput = directory
            / ("root-mlinestyle-reserved-index-" + fieldName + "-"
               + encoding + ".dxf");
        {
            std::ofstream previous(rejectedOutput);
            if (!previous)
                return fail("could not seed MLINESTYLE CMC-index destination");
            previous << reservedIndexSentinel;
        }
        dx_iface rejectingWriter;
        if (rejectingWriter.fileExport(rejectedOutput.string(), DRW::AC1027,
                                       binary, &anomalous, false, true))
            return fail("DXF writer normalized nonzero MLINESTYLE CMC index: "
                        + fieldName);
        std::ifstream preservedInput(rejectedOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        if (preserved != reservedIndexSentinel)
            return fail("MLINESTYLE CMC-index refusal replaced destination: "
                        + fieldName);
    }

    if (!namedObjectRootCardinalityAndRetry(directory, source,
            "ACAD_MLINESTYLE", "mlinestyle", DRW::AC1027, binary))
        return false;
    const auto findMLine = [](const dx_data& data) -> const DRW_MLine* {
        const auto findIn = [](const std::list<DRW_Entity*>& entities)
                -> const DRW_MLine* {
            for (const DRW_Entity* entity : entities) {
                if (const auto* mline = dynamic_cast<const DRW_MLine*>(entity))
                    return mline;
            }
            return nullptr;
        };
        if (data.mBlock != nullptr) {
            if (const DRW_MLine* mline = findIn(data.mBlock->ent))
                return mline;
        }
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block != nullptr) {
                if (const DRW_MLine* mline = findIn(block->ent))
                    return mline;
            }
        }
        return nullptr;
    };
    const auto findMLineMutable = [](dx_data& data) -> DRW_MLine* {
        const auto findIn = [](std::list<DRW_Entity*>& entities)
                -> DRW_MLine* {
            for (DRW_Entity* entity : entities) {
                if (auto* mline = dynamic_cast<DRW_MLine*>(entity))
                    return mline;
            }
            return nullptr;
        };
        if (data.mBlock != nullptr) {
            if (DRW_MLine* mline = findIn(data.mBlock->ent))
                return mline;
        }
        for (dx_ifaceBlock* block : data.blocks) {
            if (block != nullptr) {
                if (DRW_MLine* mline = findIn(block->ent))
                    return mline;
            }
        }
        return nullptr;
    };
    const auto unusedSource = directory
        / ("root-mlinestyle-unused-current-source-" + encoding + ".dxf");
    if (!generateUnusedCurrentMLineStyleControl(unusedSource, binary))
        return false;
    dx_data unusedImported;
    dx_iface unusedReader;
    if (!unusedReader.fileImport(unusedSource.string(), &unusedImported, false))
        return fail("unused $CMLSTYLE source did not parse");
    const auto unusedHeader = unusedImported.headerC.vars.find("$CMLSTYLE");
    if (unusedHeader == unusedImported.headerC.vars.end()
        || unusedHeader->second == nullptr
        || unusedHeader->second->type() != DRW_Variant::STRING
        || std::string(unusedHeader->second->c_str()) != "STANDARD"
        || !unusedImported.mLineStyles.empty()
        || !unusedImported.rawNamedResourceObjects.empty()
        || findMLine(unusedImported) != nullptr)
        return fail("unused $CMLSTYLE was not retained separately from style objects");

    const auto unusedOutput = directory
        / ("root-mlinestyle-unused-current-output-" + encoding + ".dxf");
    dx_iface unusedWriter;
    if (!unusedWriter.fileExport(unusedOutput.string(), DRW::AC1014, binary,
                                 &unusedImported, false, true))
        return fail("unused $CMLSTYLE strict export was not explicitly preservable: "
            + unusedWriter.extensionGraphFailureDetail());
    dx_data unusedReadback;
    dx_iface unusedOutputReader;
    if (!unusedOutputReader.fileImport(unusedOutput.string(), &unusedReadback,
                                      false))
        return fail("unused $CMLSTYLE output did not read back");
    const auto unusedReadbackHeader = unusedReadback.headerC.vars.find(
        "$CMLSTYLE");
    const std::size_t mlineStyleRootCount = static_cast<std::size_t>(
        std::count_if(unusedReadback.namedObjectDictionary.m_entries.begin(),
                      unusedReadback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLINESTYLE";
            }));
    std::vector<std::pair<std::string, std::string>> unusedObjectOrder;
    if (unusedReadbackHeader == unusedReadback.headerC.vars.end()
        || unusedReadbackHeader->second == nullptr
        || unusedReadbackHeader->second->type() != DRW_Variant::STRING
        || std::string(unusedReadbackHeader->second->c_str()) != "STANDARD"
        || !unusedReadback.mLineStyles.empty()
        || !unusedReadback.rawNamedResourceObjects.empty()
        || findMLine(unusedReadback) != nullptr
        || mlineStyleRootCount != 0u
        || !readDxfObjectsRecordOrder(unusedOutput, binary,
                                      unusedObjectOrder)
        || unusedObjectOrder.empty()
        || unusedObjectOrder.front().first != "DICTIONARY"
        || unusedObjectOrder.front().second
            != std::to_string(unusedReadback.namedObjectDictionary.handle))
        return fail("unused $CMLSTYLE output synthesized or lost a style graph");

    const DRW_MLine* importedMLine = findMLine(imported);
    if (importedMLine == nullptr || importedMLine->styleHandle != 0x1Cu
        || importedMLine->styleName != "STANDARD")
        return fail(std::string("MLINE callback did not retain its rooted style identity: ")
            + (importedMLine == nullptr ? "missing"
                : "handle=" + std::to_string(importedMLine->styleHandle)
                    + " name=" + importedMLine->styleName));

    const auto rawOutput = directory / ("root-mlinestyle-raw-" + encoding + ".dxf");
    dx_iface rawWriter;
    if (!rawWriter.fileExport(rawOutput.string(), DRW::AC1027, binary,
                              &imported, false, true))
        return fail("strict DXF-source root MLINESTYLE export failed: "
            + rawWriter.extensionGraphFailureDetail());

    dx_data rawReadback;
    dx_iface rawReader;
    if (!rawReader.fileImport(rawOutput.string(), &rawReadback, false))
        return fail("could not read back raw root MLINESTYLE output");
    const auto rootStyleDictionary = std::find_if(
        rawReadback.dictionaries.begin(), rawReadback.dictionaries.end(),
        [&rawReadback](const DRW_Dictionary& dictionary) {
            return dictionary.parentHandle == rawReadback.namedObjectDictionary.handle
                && dictionary.m_entries.size() == 1u
                && dictionary.m_entries.front().m_name == "STANDARD";
        });
    const auto rootMLineStyleEntry = std::find_if(
        rawReadback.namedObjectDictionary.m_entries.begin(),
        rawReadback.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_MLINESTYLE";
        });
    const std::size_t rootMLineStyleEntryCount =
        static_cast<std::size_t>(std::count_if(
            rawReadback.namedObjectDictionary.m_entries.begin(),
            rawReadback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLINESTYLE";
            }));
    if (!rawReadback.hasNamedObjectDictionary
        || rawReadback.namedObjectDictionary.parentHandle != 0u
        || rootMLineStyleEntryCount != 1u
        || rootStyleDictionary == rawReadback.dictionaries.end()
        || rootMLineStyleEntry == rawReadback.namedObjectDictionary.m_entries.end()
        || rootMLineStyleEntry->m_handle
            != rootStyleDictionary->handle
        || rawReadback.mLineStyles.size() != 1u
        || rawReadback.mLineStyles.front().handle == 0x1Cu
        || rawReadback.mLineStyles.front().handle
            != rootStyleDictionary->m_entries.front().m_handle
        || rawReadback.mLineStyles.front().parentHandle
            != rootStyleDictionary->handle
        || rawReadback.mLineStyles.front().name != "STANDARD"
        || rawReadback.mLineStyles.front().elements.size() != 1u
        || rawReadback.mLineStyles.front().elements.front().offset != 0.5
        || rawReadback.rawNamedResourceObjects.size() != 1u
        || rawReadback.rawNamedResourceObjects.front().handle
            != rawReadback.mLineStyles.front().handle
        || std::none_of(rawReadback.rawNamedResourceObjects.front().groups.begin(),
                        rawReadback.rawNamedResourceObjects.front().groups.end(),
                        [](const DRW_Variant& group) {
                            return group.code() == 300
                                && group.type() == DRW_Variant::STRING
                                && std::string(group.c_str())
                                    == "preserve-mline-opaque-tag";
                        }))
        return fail("raw root MLINESTYLE output lost graph identity or opaque tag");
    std::vector<std::pair<std::string, std::string>> objectRecordOrder;
    if (!readDxfObjectsRecordOrder(rawOutput, binary, objectRecordOrder)
        || objectRecordOrder.empty()
        || objectRecordOrder.front().first != "DICTIONARY"
        || objectRecordOrder.front().second
            != std::to_string(rawReadback.namedObjectDictionary.handle)
        || rawReadback.namedObjectDictionary.parentHandle != 0u)
        return fail("MLINESTYLE output did not emit the actual NOD first");
    std::set<std::string> emittedMLineStyleObjectHandles;
    for (const auto& record : objectRecordOrder) {
        if (record.second.empty()
            || !emittedMLineStyleObjectHandles.insert(record.second).second)
            return fail("MLINESTYLE output has a missing or duplicate OBJECTS handle");
    }
    const auto recordIndex = [&objectRecordOrder](
            const char* recordName, std::uint32_t handle) {
        const std::string handleText = std::to_string(handle);
        const auto found = std::find_if(objectRecordOrder.begin(),
            objectRecordOrder.end(), [&recordName, &handleText](
                const auto& record) {
                return record.first == recordName
                    && record.second == handleText;
            });
        return found == objectRecordOrder.end()
            ? objectRecordOrder.size()
            : static_cast<std::size_t>(found - objectRecordOrder.begin());
    };
    const std::size_t mlineDictionaryIndex = recordIndex(
        "DICTIONARY", rootStyleDictionary->handle);
    const std::size_t mlineStyleIndex = recordIndex(
        "MLINESTYLE", rawReadback.mLineStyles.front().handle);
    if (mlineDictionaryIndex == objectRecordOrder.size()
        || mlineStyleIndex == objectRecordOrder.size()
        || mlineDictionaryIndex >= mlineStyleIndex)
        return fail("MLINESTYLE was emitted before its owning root dictionary");
    std::string currentMLineStyle;
    const auto currentMLineStyleHeader = rawReadback.headerC.vars.find("$CMLSTYLE");
    if (currentMLineStyleHeader == rawReadback.headerC.vars.end()
        || currentMLineStyleHeader->second == nullptr
        || currentMLineStyleHeader->second->type() != DRW_Variant::STRING)
        return fail("$CMLSTYLE header variable was not retained as a string");
    currentMLineStyle = currentMLineStyleHeader->second->c_str();
    if (currentMLineStyle.size() != rawReadback.mLineStyles.front().name.size()
        || !std::equal(currentMLineStyle.begin(), currentMLineStyle.end(),
                       rawReadback.mLineStyles.front().name.begin(),
                       [](char lhs, char rhs) {
                           return std::toupper(static_cast<unsigned char>(lhs))
                               == std::toupper(static_cast<unsigned char>(rhs));
                       }))
        return fail("$CMLSTYLE did not identify the rooted MLINESTYLE record");
    const DRW_MLine* readbackMLine = findMLine(rawReadback);
    if (readbackMLine == nullptr
        || readbackMLine->styleName != rawReadback.mLineStyles.front().name
        || readbackMLine->styleHandle
            != rawReadback.mLineStyles.front().handle
        || readbackMLine->styleHandle == 0x1Cu)
        return fail("MLINE group-2/340 links did not follow the emitted style");

    dx_data missingNameSource;
    if (!reader.fileImport(source.string(), &missingNameSource, false))
        return fail("could not reload MLINE with omitted redundant style name");
    DRW_MLine* missingNameMLine = findMLineMutable(missingNameSource);
    if (missingNameMLine == nullptr)
        return fail("could not locate MLINE with omitted redundant style name");
    missingNameMLine->styleName.clear();
    const auto resolvedNameOutput = directory
        / ("root-mlinestyle-resolved-name-" + encoding + ".dxf");
    dx_iface resolvedNameWriter;
    const std::string resolvedNameSentinel =
        "edited redundant MLINE name must preserve destination\n";
    { std::ofstream previous(resolvedNameOutput); previous << resolvedNameSentinel; }
    // MLINE group 2 is redundant display text; the code-340 target does not
    // authorize rewriting it when the imported live model changes it.
    if (resolvedNameWriter.fileExport(resolvedNameOutput.string(),
            DRW::AC1027, binary, &missingNameSource, false, true))
        return fail("edited redundant MLINE style name was accepted");
    std::ifstream resolvedNamePreservedInput(resolvedNameOutput,
                                              std::ios::binary);
    const std::string resolvedNamePreserved(
        (std::istreambuf_iterator<char>(resolvedNamePreservedInput)),
        std::istreambuf_iterator<char>());
    if (resolvedNamePreserved != resolvedNameSentinel)
        return fail("redundant MLINE style-name refusal replaced destination");

    const std::string sentinel = "existing output must survive\n";
    const auto expectRejectedPreservingDestination =
        [&directory, binary, &sentinel, &findMLine](
                const std::string& caseName, dx_data& invalid,
                const std::function<void(dx_data&)>& repair) {
            const auto rejectedOutput = directory
                / ("root-mlinestyle-rejected-" + caseName + ".dxf");
            { std::ofstream previous(rejectedOutput); previous << sentinel; }
            dx_iface rejectingWriter;
            if (rejectingWriter.fileExport(rejectedOutput.string(),
                    DRW::AC1027, binary, &invalid, false, true))
                return fail("invalid MLINE style reference was accepted: "
                    + caseName);
            std::ifstream preservedInput(rejectedOutput, std::ios::binary);
            const std::string preserved(
                (std::istreambuf_iterator<char>(preservedInput)),
                std::istreambuf_iterator<char>());
            if (preserved != sentinel)
                return fail("MLINE style-reference refusal replaced destination: "
                    + caseName);

            // Reuse the same facade after the failed transaction. A successful
            // correction proves the refused graph did not leave stale staging
            // or poison the adapter's next export.
            repair(invalid);
            if (!rejectingWriter.fileExport(rejectedOutput.string(),
                    DRW::AC1027, binary, &invalid, false, true))
                return fail("corrected MLINE style-reference retry failed: "
                    + caseName + ": "
                    + rejectingWriter.extensionGraphFailureDetail());
            dx_data retried;
            dx_iface retryReader;
            if (!retryReader.fileImport(rejectedOutput.string(), &retried, false)
                || !retried.hasNamedObjectDictionary
                || retried.mLineStyles.size() != 1u)
                return fail("corrected MLINE retry did not emit one rooted style: "
                    + caseName);
            const DRW_MLine* retriedMLine = findMLine(retried);
            if (retriedMLine == nullptr
                || retriedMLine->styleName != retried.mLineStyles.front().name
                || retriedMLine->styleHandle != retried.mLineStyles.front().handle
                || retriedMLine->styleHandle == 0x1Cu)
                return fail("corrected MLINE retry lost style identity closure: "
                    + caseName);
            return true;
        };
    dx_data wrongOwner;
    if (!reader.fileImport(source.string(), &wrongOwner, false))
        return fail("could not reload MLINESTYLE wrong-owner control");
    wrongOwner.mLineStyles.front().parentHandle = 0xBu;
    if (!expectRejectedPreservingDestination("wrong-owner", wrongOwner,
            [](dx_data& repaired) {
                repaired.mLineStyles.front().parentHandle = 0xAu;
            }))
        return false;
    dx_data wrongTarget;
    if (!reader.fileImport(source.string(), &wrongTarget, false))
        return fail("could not reload MLINESTYLE wrong-target control");
    DRW_MLine* wrongTargetMLine = findMLineMutable(wrongTarget);
    if (wrongTargetMLine == nullptr)
        return fail("could not locate MLINE wrong-target control");
    wrongTargetMLine->styleHandle = 0x1Du;
    if (!expectRejectedPreservingDestination("wrong-target", wrongTarget,
            [&findMLineMutable](dx_data& repaired) {
                DRW_MLine* mline = findMLineMutable(repaired);
                if (mline != nullptr)
                    mline->styleHandle = 0x1Cu;
            }))
        return false;
    dx_data wrongName;
    if (!reader.fileImport(source.string(), &wrongName, false))
        return fail("could not reload MLINESTYLE wrong-name control");
    DRW_MLine* wrongNameMLine = findMLineMutable(wrongName);
    if (wrongNameMLine == nullptr)
        return fail("could not locate MLINE wrong-name control");
    wrongNameMLine->styleName = "OTHER_STYLE";
    if (!expectRejectedPreservingDestination("wrong-name", wrongName,
            [&findMLineMutable](dx_data& repaired) {
                DRW_MLine* mline = findMLineMutable(repaired);
                if (mline != nullptr)
                    mline->styleName = "STANDARD";
            }))
        return false;

    const std::array<std::pair<int, const char*>, 3> vectorFamilies{{
        {1, "position"}, {2, "segment-direction"},
        {3, "miter-direction"}
    }};
    for (const auto& family : vectorFamilies) {
        const auto vectorPath = directory
            / ("root-mlinestyle-vector-order-" + encoding + "-"
               + family.second + ".dxf");
        if (!generateRootMLineStyleControl(
                vectorPath, binary, family.first, 0,
                family.first == 3))
            return false;
        dx_data vectorData;
        dx_iface vectorReader;
        if (!vectorReader.fileImport(vectorPath.string(), &vectorData, false))
            return fail("rooted MLINE vector-order control did not import: "
                        + std::string(family.second));
        const DRW_MLine* vectorMLine = findMLine(vectorData);
        const DRW_Line* followingLine = nullptr;
        if (vectorData.mBlock != nullptr) {
            for (const DRW_Entity* entity : vectorData.mBlock->ent) {
                if (const auto* line = dynamic_cast<const DRW_Line*>(entity))
                    followingLine = line;
            }
        }
        if (vectorMLine == nullptr || !sameMLineVectorPayload(*vectorMLine)
            || followingLine == nullptr
            || followingLine->basePoint.x != 31.0
            || followingLine->basePoint.y != 32.0
            || followingLine->basePoint.z != 33.0
            || followingLine->secPoint.x != 34.0
            || followingLine->secPoint.y != 35.0
            || followingLine->secPoint.z != 36.0)
            return fail("MLINE " + std::string(family.second)
                        + " component arrays or following LINE changed");
        std::error_code ignored;
        std::filesystem::remove(vectorPath, ignored);
    }

    class MLineCallbackProbe final : public dx_iface {
    public:
        void addMLine(const DRW_MLine*) override { ++callbacks; }
        std::size_t callbacks {0u};
    };
    const std::array<std::pair<int, int>, 3> excessVectorComponents{{
        {1, 21}, {2, 22}, {3, 23}
    }};
    for (const auto& component : excessVectorComponents) {
        const auto malformedPath = directory
            / ("root-mlinestyle-excess-vector-" + encoding + "-"
               + std::to_string(component.second) + ".dxf");
        if (!generateRootMLineStyleControl(
                malformedPath, binary, component.first, component.second))
            return false;
        dx_data malformedData;
        MLineCallbackProbe malformedReader;
        const bool imported = malformedReader.fileImport(
            malformedPath.string(), &malformedData, false);
        std::error_code ignored;
        std::filesystem::remove(malformedPath, ignored);
        if (imported || malformedReader.callbacks != 0u)
            return fail("MLINE excess component was published before refusal: "
                        + std::to_string(component.second));
    }

    return true;
}

void writeRootMLeaderStyleHeader(dxfWriter* writer) {
    writer->setVersion("AC1027", true);
    writer->writeString(0, "SECTION");
    writer->writeString(2, "HEADER");
    writer->writeString(9, "$ACADVER");
    writer->writeString(1, "AC1027");
    writer->writeString(0, "ENDSEC");
}

bool generateRootMLeaderStyleControl(const std::filesystem::path& path,
                                     bool binary, bool includeTargets,
                                     int wrongReferenceKind,
                                     bool includeMLeader,
                                     bool includeSecondStyle,
                                     double standardTextHeight,
                                     double standardLandingGap,
                                     bool includeDoubleScalars,
                                     int standardLeaderLineWeight,
                                     bool includeLeaderColorExtension,
                                     bool includeTextColorField,
                                     bool includeTextColorExtension,
                                     bool includeBlockColorField,
                                     bool includeBlockColorExtension,
                                     bool includeAlternateLineType,
                                     bool includeAlternateTextStyle,
                                     bool includeAlternateBlockRecord,
                                     std::int32_t rawLeaderColor,
                                     std::int32_t rawTextColor,
                                     std::int32_t rawBlockColor,
                                     bool includeMLeaderBlockContext) {
    includeAlternateBlockRecord = includeAlternateBlockRecord
        || (includeMLeader && includeMLeaderBlockContext);
    std::ofstream output(path, std::ios::binary);
    if (!output)
        return fail("could not create root MLEADERSTYLE control");
    std::unique_ptr<dxfWriter> writer;
    if (binary) {
        output.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
        writer = std::make_unique<dxfWriterBinary>(&output);
    } else {
        writer = std::make_unique<dxfWriterAscii>(&output);
    }
    writeRootMLeaderStyleHeader(writer.get());
    if (includeTargets) {
        writer->writeString(0, "SECTION");
        writer->writeString(2, "TABLES");
        writer->writeString(0, "TABLE");
        writer->writeString(2, "BLOCK_RECORD");
        writer->writeString(5, "20");
        writer->writeString(330, "0");
        writer->writeString(100, "AcDbSymbolTable");
        writer->writeInt16(70, includeAlternateBlockRecord ? 3 : 2);
        for (const auto& blockRecord :
             std::array<std::pair<const char*, const char*>, 2>{{
                 {"1F", "*Model_Space"}, {"1E", "*Paper_Space"}}}) {
            writer->writeString(0, "BLOCK_RECORD");
            writer->writeString(5, blockRecord.first);
            writer->writeString(330, "20");
            writer->writeString(100, "AcDbSymbolTableRecord");
            writer->writeString(100, "AcDbBlockTableRecord");
            writer->writeString(2, blockRecord.second);
            writer->writeInt16(70, 0);
        }
        if (includeAlternateBlockRecord) {
            writer->writeString(0, "BLOCK_RECORD");
            writer->writeString(5, "21");
            writer->writeString(330, "20");
            writer->writeString(100, "AcDbSymbolTableRecord");
            writer->writeString(100, "AcDbBlockTableRecord");
            writer->writeString(2, "MLEADER_ALT_ARROW");
            writer->writeInt16(70, 0);
        }
        writer->writeString(0, "ENDTAB");
        writer->writeString(0, "TABLE");
        writer->writeString(2, "LTYPE");
        writer->writeString(5, "5");
        writer->writeString(330, "0");
        writer->writeString(100, "AcDbSymbolTable");
        writer->writeInt16(70, includeAlternateLineType ? 2 : 1);
        writer->writeString(0, "LTYPE");
        writer->writeString(5, "30");
        writer->writeString(330, "5");
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbLinetypeTableRecord");
        writer->writeString(2, "MLEADER_LINE");
        writer->writeInt16(70, 0);
        writer->writeString(3, "generated mleader line type");
        writer->writeInt16(72, 65);
        writer->writeInt16(73, 0);
        writer->writeDouble(40, 0.0);
        if (includeAlternateLineType) {
            writer->writeString(0, "LTYPE");
            writer->writeString(5, "32");
            writer->writeString(330, "5");
            writer->writeString(100, "AcDbSymbolTableRecord");
            writer->writeString(100, "AcDbLinetypeTableRecord");
            writer->writeString(2, "MLEADER_ALT_LINE");
            writer->writeInt16(70, 0);
            writer->writeString(3, "generated alternate mleader line type");
            writer->writeInt16(72, 65);
            writer->writeInt16(73, 0);
            writer->writeDouble(40, 0.0);
        }
        writer->writeString(0, "ENDTAB");
        writer->writeString(0, "TABLE");
        writer->writeString(2, "LAYER");
        writer->writeString(5, "2");
        writer->writeString(330, "0");
        writer->writeString(100, "AcDbSymbolTable");
        writer->writeInt16(70, 1);
        writer->writeString(0, "LAYER");
        writer->writeString(5, "10");
        writer->writeString(330, "2");
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbLayerTableRecord");
        writer->writeString(2, "0");
        writer->writeInt16(70, 0);
        writer->writeInt16(62, 7);
        writer->writeString(6, "MLEADER_LINE");
        writer->writeString(0, "ENDTAB");
        writer->writeString(0, "TABLE");
        writer->writeString(2, "STYLE");
        writer->writeString(5, "3");
        writer->writeString(330, "0");
        writer->writeString(100, "AcDbSymbolTable");
        writer->writeInt16(70, includeAlternateTextStyle ? 2 : 1);
        writer->writeString(0, "STYLE");
        writer->writeString(5, "31");
        writer->writeString(330, "3");
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbTextStyleTableRecord");
        writer->writeString(2, "MLEADER_TEXT");
        writer->writeInt16(70, 0);
        writer->writeDouble(40, 0.0);
        writer->writeDouble(41, 1.0);
        writer->writeDouble(50, 0.0);
        writer->writeInt16(71, 0);
        writer->writeDouble(42, 0.0);
        writer->writeString(3, "txt");
        writer->writeString(4, "");
        if (includeAlternateTextStyle) {
            writer->writeString(0, "STYLE");
            writer->writeString(5, "33");
            writer->writeString(330, "3");
            writer->writeString(100, "AcDbSymbolTableRecord");
            writer->writeString(100, "AcDbTextStyleTableRecord");
            writer->writeString(2, "MLEADER_ALT_TEXT");
            writer->writeInt16(70, 0);
            writer->writeDouble(40, 0.0);
            writer->writeDouble(41, 1.0);
            writer->writeDouble(50, 0.0);
            writer->writeInt16(71, 0);
            writer->writeDouble(42, 0.0);
            writer->writeString(3, "txt");
            writer->writeString(4, "");
        }
        writer->writeString(0, "ENDTAB");
        writer->writeString(0, "ENDSEC");
    }
    if (includeAlternateBlockRecord) {
        writer->writeString(0, "SECTION");
        writer->writeString(2, "BLOCKS");
        writer->writeString(0, "BLOCK");
        writer->writeString(5, "22");
        writer->writeString(330, "21");
        writer->writeString(100, "AcDbEntity");
        writer->writeString(8, "0");
        writer->writeString(100, "AcDbBlockBegin");
        writer->writeString(2, "MLEADER_ALT_ARROW");
        writer->writeInt16(70, 0);
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 0.0);
        writer->writeDouble(30, 0.0);
        writer->writeString(3, "MLEADER_ALT_ARROW");
        writer->writeString(1, "");
        writer->writeString(0, "LINE");
        writer->writeString(5, "24");
        writer->writeString(330, "21");
        writer->writeString(100, "AcDbEntity");
        writer->writeString(8, "0");
        writer->writeString(100, "AcDbLine");
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 0.0);
        writer->writeDouble(30, 0.0);
        writer->writeDouble(11, 1.0);
        writer->writeDouble(21, 0.0);
        writer->writeDouble(31, 0.0);
        writer->writeString(0, "ENDBLK");
        writer->writeString(5, "23");
        writer->writeString(330, "21");
        writer->writeString(100, "AcDbEntity");
        writer->writeString(8, "0");
        writer->writeString(100, "AcDbBlockEnd");
        writer->writeString(0, "ENDSEC");
    }
    writer->writeString(0, "SECTION");
    writer->writeString(2, "OBJECTS");
    writer->writeString(0, "DICTIONARY");
    writer->writeString(5, "C");
    writer->writeString(330, "0");
    writer->writeString(100, "AcDbDictionary");
    writer->writeInt16(280, 1);
    writer->writeInt16(281, 1);
    writer->writeString(3, "ACAD_MLEADERSTYLE");
    writer->writeString(350, "A");
    writer->writeString(0, "DICTIONARY");
    writer->writeString(5, "A");
    writer->writeString(330, "C");
    writer->writeString(100, "AcDbDictionary");
    writer->writeInt16(280, 1);
    writer->writeInt16(281, 1);
    writer->writeString(3, "STANDARD");
    writer->writeString(350, "1C");
    if (includeSecondStyle) {
        writer->writeString(3, "SECONDARY");
        writer->writeString(350, "2C");
    }
    writer->writeString(0, "MLEADERSTYLE");
    writer->writeString(5, "1C");
    writer->writeString(330, "A");
    writer->writeString(100, "AcDbMLeaderStyle");
    writer->writeString(2, "STANDARD");
    writer->writeInt16(70, 0);
    writer->writeInt16(179, 2);
    writer->writeInt16(170, 0);
    writer->writeInt16(171, 0);
    writer->writeInt16(172, 0);
    writer->writeInt16(173, 1);
    writer->writeInt32(90, 0);
    writer->writeInt16(174, 0);
    writer->writeInt16(175, 0);
    writer->writeInt16(176, 0);
    writer->writeInt16(177, 0);
    writer->writeInt16(178, 0);
    writer->writeInt16(271, 0);
    writer->writeInt16(272, 9);
    writer->writeInt16(273, 9);
    writer->writeBool(290, false);
    writer->writeBool(291, true);
    writer->writeBool(292, false);
    writer->writeBool(293, true);
    writer->writeBool(294, false);
    writer->writeBool(295, true);
    writer->writeBool(296, false);
    writer->writeBool(297, true);
    writer->writeBool(298, false);
    writer->writeString(3, "source-style-description");
    writer->writeString(300, "source-default-text");
    if (standardLeaderLineWeight != 0) {
        writer->writeInt32(91, rawLeaderColor);
        if (includeLeaderColorExtension)
            writer->writeInt32(420, 0x123456);
        writer->writeInt32(92, standardLeaderLineWeight);
    }
    if (includeTextColorField) {
        writer->writeInt32(93, rawTextColor);
        if (includeTextColorExtension)
            writer->writeInt32(420, 0x654321);
    }
    if (includeBlockColorField) {
        writer->writeInt32(94, rawBlockColor);
        if (includeBlockColorExtension)
            writer->writeInt32(420, 0x234567);
    }
    if (includeTargets) {
        writer->writeString(340, wrongReferenceKind == 1 ? "1F" : "30");
        writer->writeString(341, wrongReferenceKind == 2 ? "30" : "1F");
        writer->writeString(342, wrongReferenceKind == 3 ? "1F" : "31");
        writer->writeString(343, wrongReferenceKind == 4 ? "31" : "1E");
    }
    if (includeDoubleScalars) {
        const std::array<std::pair<int, double>, 13> doubleScalars{{
            {40, 0.25}, {41, 0.5}, {42, 0.75}, {43, 1.0},
            {44, 1.25}, {45, 1.5}, {46, 1.75}, {47, 1.0},
            {49, 1.0}, {140, 1.0}, {141, 0.125}, {142, 1.0},
            {143, 0.375}
        }};
        for (const auto& scalar : doubleScalars)
            writer->writeDouble(scalar.first, scalar.second);
    } else {
        if (standardLandingGap != 0.0)
            writer->writeDouble(42, standardLandingGap);
        if (standardTextHeight != 0.0)
            writer->writeDouble(45, standardTextHeight);
    }
    writer->writeString(302, "preserve-mleader-opaque-tag");
    if (includeSecondStyle) {
        writer->writeString(0, "MLEADERSTYLE");
        writer->writeString(5, "2C");
        writer->writeString(330, "A");
        writer->writeString(100, "AcDbMLeaderStyle");
        writer->writeString(2, "SECONDARY");
        writer->writeInt16(70, 0);
        writer->writeInt16(179, 2);
        writer->writeInt16(170, 0);
        writer->writeInt32(90, 0);
        if (includeTargets) {
            writer->writeString(340, "30");
            writer->writeString(341, "1F");
            writer->writeString(342, "31");
            writer->writeString(343, "1E");
        }
        writer->writeString(302, "preserve-second-mleader-opaque-tag");
    }
    writer->writeString(0, "ENDSEC");
    if (includeMLeader) {
        writer->writeString(0, "SECTION");
        writer->writeString(2, "ENTITIES");
        writer->writeString(0, "MULTILEADER");
        writer->writeString(5, "40");
        writer->writeString(330, "1F");
        writer->writeString(100, "AcDbEntity");
        writer->writeString(8, "0");
        writer->writeString(100, "AcDbMLeader");
        writer->writeString(300, "CONTEXT_DATA{");
        writer->writeDouble(40, 1.0);
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 0.0);
        writer->writeDouble(30, 0.0);
        writer->writeBool(290, !includeMLeaderBlockContext);
        if (includeMLeaderBlockContext) {
            writer->writeBool(296, true);
            writer->writeDouble(14, 0.0);
            writer->writeDouble(24, 0.0);
            writer->writeDouble(34, -1.0);
            writer->writeDouble(15, 8.25);
            writer->writeDouble(25, -9.5);
            writer->writeDouble(35, 10.75);
            writer->writeDouble(16, 1.5);
            writer->writeDouble(26, 2.5);
            writer->writeDouble(36, 3.5);
            writer->writeDouble(46, 0.75);
            writer->writeInt32(93, 0);
            writer->writeString(341, "21");
            for (int index = 0; index < 16; ++index)
                writer->writeDouble(47, static_cast<double>(index + 1));
        } else {
            writer->writeString(304, "generated MLEADER text");
            writer->writeDouble(11, 0.0);
            writer->writeDouble(21, 0.0);
            writer->writeDouble(31, 1.0);
            writer->writeString(340, "31");
            writer->writeDouble(12, 1.0);
            writer->writeDouble(22, 2.0);
            writer->writeDouble(32, 0.0);
            writer->writeDouble(13, 1.0);
            writer->writeDouble(23, 0.0);
            writer->writeDouble(33, 0.0);
            writer->writeBool(296, false);
        }
        writer->writeString(302, "LEADER{");
        writer->writeBool(290, true);
        writer->writeBool(291, true);
        writer->writeDouble(10, 3.0);
        writer->writeDouble(20, 4.0);
        writer->writeDouble(30, 0.0);
        writer->writeDouble(11, 0.0);
        writer->writeDouble(21, 1.0);
        writer->writeDouble(31, 0.0);
        writer->writeInt32(90, 0);
        writer->writeDouble(40, 1.0);
        writer->writeString(304, "LEADER_LINE{");
        writer->writeDouble(10, 2.0);
        writer->writeDouble(20, 3.0);
        writer->writeDouble(30, 0.0);
        writer->writeInt32(90, 0);
        writer->writeInt32(91, 0);
        writer->writeInt32(93, 0);
        writer->writeInt16(170, 1);
        writer->writeInt32(92, 0);
        writer->writeInt16(171, 0);
        writer->writeDouble(40, 0.0);
        writer->writeString(340, "30");
        writer->writeString(341, "1F");
        writer->writeString(305, "}");
        writer->writeInt16(271, 0);
        writer->writeString(303, "}");
        writer->writeDouble(110, 0.0);
        writer->writeDouble(120, 0.0);
        writer->writeDouble(130, 0.0);
        writer->writeDouble(111, 1.0);
        writer->writeDouble(121, 0.0);
        writer->writeDouble(131, 0.0);
        writer->writeDouble(112, 0.0);
        writer->writeDouble(122, 0.0);
        writer->writeDouble(132, 1.0);
        writer->writeBool(297, false);
        writer->writeString(301, "}");
        writer->writeInt32(90, 0);
        writer->writeInt16(170, 1);
        writer->writeInt32(91, 0);
        writer->writeInt16(171, 0);
        writer->writeBool(290, true);
        writer->writeBool(291, true);
        writer->writeDouble(41, 0.0);
        writer->writeDouble(42, 0.0);
        writer->writeInt16(172, 2);
        writer->writeString(340, "1C");
        writer->writeString(341, "30");
        writer->writeString(342, "1F");
        writer->writeString(343, "31");
        writer->writeString(344, "1E");
        writer->writeInt16(173, 0);
        writer->writeInt32(95, 0);
        writer->writeInt16(174, 0);
        writer->writeInt16(175, 0);
        writer->writeInt32(92, 0);
        writer->writeBool(292, false);
        writer->writeInt32(93, 0);
        writer->writeDouble(43, 0.0);
        writer->writeInt16(176, 0);
        writer->writeBool(293, false);
        writer->writeBool(294, false);
        writer->writeInt16(178, 0);
        writer->writeInt16(179, 0);
        writer->writeDouble(45, 1.0);
        writer->writeInt16(271, 0);
        writer->writeInt16(273, 0);
        writer->writeInt16(272, 0);
        writer->writeBool(295, false);
        writer->writeInt16(270, 2);
        writer->writeString(0, "ENDSEC");
    }
    writer->writeString(0, "EOF");
    return !writer->hasWriteError() && output.good();
}

bool mleaderStyleLeaderLineTypeHandleTransaction(
        const std::filesystem::path& directory) {
    const auto failHandle = [](const std::string& message) {
        std::cerr << "MLEADERSTYLE group-340 transaction: " << message << '\n';
        return false;
    };
    const auto findStyle = [](dx_data& data) -> DRW_MLeaderStyle* {
        const auto found = std::find_if(data.mLeaderStyles.begin(),
            data.mLeaderStyles.end(), [](const DRW_MLeaderStyle& style) {
                return style.name == "STANDARD";
            });
        return found == data.mLeaderStyles.end() ? nullptr : &*found;
    };
    const auto verifyOutput = [&findStyle, &failHandle](
            const std::filesystem::path& path) {
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false))
            return failHandle("fresh output readback failed");
        DRW_MLeaderStyle* style = findStyle(readback);
        const auto target = std::find_if(readback.lineTypes.begin(),
            readback.lineTypes.end(), [](const DRW_LType& lineType) {
                return lineType.name == "MLEADER_ALT_LINE";
            });
        if (style == nullptr || target == readback.lineTypes.end()
            || target->handle == 0u || style->leaderLineTypeHandle.ref
                != target->handle)
            return failHandle("typed group-340 handle did not resolve to the emitted alternate LTYPE");
        const auto raw = std::find_if(readback.rawNamedResourceObjects.begin(),
            readback.rawNamedResourceObjects.end(),
            [style](const DRW_RawDxfObject& object) {
                return object.name == "MLEADERSTYLE"
                    && object.handle == style->handle;
            });
        if (raw == readback.rawNamedResourceObjects.end())
            return failHandle("raw MLEADERSTYLE output is missing");
        std::size_t handleFields = 0u;
        for (const DRW_Variant& field : raw->groups) {
            if (field.code() != 340)
                continue;
            ++handleFields;
            if (field.type() != DRW_Variant::STRING
                || field.content.s == nullptr
                || std::stoul(*field.content.s, nullptr, 16) != target->handle)
                return failHandle("literal group-340 output does not name the emitted LTYPE");
        }
        if (handleFields != 1u)
            return failHandle("output did not preserve exactly one group-340 handle field");
        return true;
    };

    for (bool sourceBinary : {false, true}) {
        for (bool outputBinary : {false, true}) {
            const std::string encoding = sourceBinary ? "bin" : "ascii";
            const auto source = directory
                / ("mleaderstyle-handle-source-" + encoding + ".dxf");
            if (!generateRootMLeaderStyleControl(source, sourceBinary, true,
                    0, false, false, 0.0, 0.0, false, 0, false, false,
                    false, false, false, true))
                return failHandle("could not generate source with two unique LTYPE targets");
            dx_data data;
            dx_iface reader;
            if (!reader.fileImport(source.string(), &data, false)
                || data.mLeaderStyles.size() != 1u)
                return failHandle("source style did not import");
            DRW_MLeaderStyle* style = findStyle(data);
            const auto alternate = std::find_if(data.lineTypes.begin(),
                data.lineTypes.end(), [](const DRW_LType& lineType) {
                    return lineType.name == "MLEADER_ALT_LINE";
                });
            if (style == nullptr || style->leaderLineTypeHandle.ref != 0x30u
                || alternate == data.lineTypes.end() || alternate->handle != 0x32u)
                return failHandle("source/alternate LTYPE identity is not source-bound");
            const std::uint32_t originalArrow = style->arrowHeadBlockHandle.ref;
            const std::uint32_t originalText = style->textStyleHandle.ref;
            const std::uint32_t originalBlock = style->blockHandle.ref;
            const std::string originalDescription = style->description;
            const std::string originalTextDefault = style->textDefault;
            style->leaderLineTypeHandle.ref = alternate->handle;
            const auto output = directory / ("mleaderstyle-handle-output-"
                + encoding + (outputBinary ? "-bin.dxf" : "-ascii.dxf"));
            dx_iface writer;
            if (!writer.fileExport(output.string(), DRW::AC1027, outputBinary,
                    &data, false, true))
                return failHandle("valid unique LTYPE retarget was refused: "
                    + writer.extensionGraphFailureDetail());
            if (style->leaderLineTypeHandle.ref != alternate->handle
                || style->arrowHeadBlockHandle.ref != originalArrow
                || style->textStyleHandle.ref != originalText
                || style->blockHandle.ref != originalBlock
                || style->description != originalDescription
                || style->textDefault != originalTextDefault
                || !verifyOutput(output))
                return failHandle("successful retarget changed caller state or failed exact output/readback");
        }
    }

    const std::string sentinel = "existing MLEADERSTYLE output must survive\n";
    for (const std::uint32_t invalidTarget : {0x55u, 0x1Fu}) {
        for (bool outputBinary : {false, true}) {
            const auto source = directory / (invalidTarget == 0x55u
                ? "mleaderstyle-handle-invalid-source.dxf"
                : "mleaderstyle-handle-wrong-kind-source.dxf");
            if (!generateRootMLeaderStyleControl(source, false, true, 0,
                    false, false, 0.0, 0.0, false, 0, false, false,
                    false, false, false, true))
                return failHandle("could not regenerate refusal source");
            dx_data data;
            dx_iface reader;
            if (!reader.fileImport(source.string(), &data, false))
                return failHandle("could not import refusal source");
            DRW_MLeaderStyle* style = findStyle(data);
            if (style == nullptr)
                return failHandle("refusal source has no STANDARD style");
            style->leaderLineTypeHandle.ref = invalidTarget;
            const auto output = directory / (invalidTarget == 0x55u
                ? "mleaderstyle-handle-invalid-output.dxf"
                : "mleaderstyle-handle-wrong-kind-output.dxf");
            { std::ofstream previous(output); previous << sentinel; }
            dx_iface retryWriter;
            if (retryWriter.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true))
                return failHandle("dangling or wrong-kind group-340 target was accepted");
            std::ifstream preservedInput(output, std::ios::binary);
            const std::string preserved(
                (std::istreambuf_iterator<char>(preservedInput)),
                std::istreambuf_iterator<char>());
            if (preserved != sentinel
                || style->leaderLineTypeHandle.ref != invalidTarget)
                return failHandle("refusal changed the destination or caller reference");
            style->leaderLineTypeHandle.ref = 0x32u;
            if (!retryWriter.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true)
                || !verifyOutput(output))
                return failHandle("corrected same-adapter reference retry failed");
        }
    }
    return true;
}

bool mleaderStyleTextStyleHandleTransaction(
        const std::filesystem::path& directory) {
    const auto failHandle = [](const std::string& message) {
        std::cerr << "MLEADERSTYLE group-342 transaction: " << message << '\n';
        return false;
    };
    const auto findStyle = [](dx_data& data) -> DRW_MLeaderStyle* {
        const auto found = std::find_if(data.mLeaderStyles.begin(),
            data.mLeaderStyles.end(), [](const DRW_MLeaderStyle& style) {
                return style.name == "STANDARD";
            });
        return found == data.mLeaderStyles.end() ? nullptr : &*found;
    };
    const auto findAlternateStyle = [](dx_data& data) {
        return std::find_if(data.textStyles.begin(), data.textStyles.end(),
            [](const DRW_Textstyle& style) {
                return style.name == "MLEADER_ALT_TEXT";
            });
    };
    const auto verifyOutput = [&findStyle, &findAlternateStyle, &failHandle](
            const std::filesystem::path& path) {
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false))
            return failHandle("fresh output readback failed");
        DRW_MLeaderStyle* style = findStyle(readback);
        const auto target = findAlternateStyle(readback);
        if (style == nullptr || target == readback.textStyles.end()
            || target->handle == 0u || style->textStyleHandle.ref
                != target->handle)
            return failHandle("typed group-342 handle did not resolve to the emitted alternate STYLE");
        const auto raw = std::find_if(readback.rawNamedResourceObjects.begin(),
            readback.rawNamedResourceObjects.end(),
            [style](const DRW_RawDxfObject& object) {
                return object.name == "MLEADERSTYLE"
                    && object.handle == style->handle;
            });
        if (raw == readback.rawNamedResourceObjects.end())
            return failHandle("raw MLEADERSTYLE output is missing");
        std::size_t handleFields = 0u;
        for (const DRW_Variant& field : raw->groups) {
            if (field.code() != 342)
                continue;
            ++handleFields;
            if (field.type() != DRW_Variant::STRING
                || field.content.s == nullptr
                || std::stoul(*field.content.s, nullptr, 16) != target->handle)
                return failHandle("literal group-342 output does not name the emitted STYLE");
        }
        if (handleFields != 1u)
            return failHandle("output did not preserve exactly one group-342 handle field");
        return true;
    };

    for (bool sourceBinary : {false, true}) {
        for (bool outputBinary : {false, true}) {
            const std::string encoding = sourceBinary ? "bin" : "ascii";
            const auto source = directory
                / ("mleaderstyle-text-handle-source-" + encoding + ".dxf");
            if (!generateRootMLeaderStyleControl(source, sourceBinary, true,
                    0, false, false, 0.0, 0.0, false, 0, false, false,
                    false, false, false, false, true))
                return failHandle("could not generate source with alternate STYLE");
            dx_data data;
            dx_iface reader;
            if (!reader.fileImport(source.string(), &data, false)
                || data.mLeaderStyles.size() != 1u)
                return failHandle("source style did not import");
            DRW_MLeaderStyle* style = findStyle(data);
            const auto alternate = findAlternateStyle(data);
            if (style == nullptr || style->textStyleHandle.ref != 0x31u
                || alternate == data.textStyles.end()
                || alternate->handle != 0x33u)
                return failHandle("source and alternate STYLE identity is not source-bound");
            const std::uint32_t originalLineType =
                style->leaderLineTypeHandle.ref;
            const std::uint32_t originalArrow =
                style->arrowHeadBlockHandle.ref;
            const std::uint32_t originalBlock = style->blockHandle.ref;
            const std::string originalDescription = style->description;
            const std::string originalTextDefault = style->textDefault;
            style->textStyleHandle.ref = alternate->handle;
            const auto output = directory / ("mleaderstyle-text-handle-output-"
                + encoding + (outputBinary ? "-bin.dxf" : "-ascii.dxf"));
            dx_iface writer;
            if (!writer.fileExport(output.string(), DRW::AC1027, outputBinary,
                    &data, false, true))
                return failHandle("valid unique STYLE retarget was refused: "
                    + writer.extensionGraphFailureDetail());
            if (style->textStyleHandle.ref != alternate->handle
                || style->leaderLineTypeHandle.ref != originalLineType
                || style->arrowHeadBlockHandle.ref != originalArrow
                || style->blockHandle.ref != originalBlock
                || style->description != originalDescription
                || style->textDefault != originalTextDefault
                || !verifyOutput(output))
                return failHandle("successful retarget changed caller state or failed exact output/readback");
        }
    }

    const std::string sentinel = "existing MLEADERSTYLE output must survive\n";
    for (const std::uint32_t invalidTarget : {0x55u, 0x30u}) {
        for (bool outputBinary : {false, true}) {
            const auto source = directory / "mleaderstyle-text-handle-refusal-source.dxf";
            if (!generateRootMLeaderStyleControl(source, false, true, 0,
                    false, false, 0.0, 0.0, false, 0, false, false,
                    false, false, false, false, true))
                return failHandle("could not regenerate refusal source");
            dx_data data;
            dx_iface reader;
            if (!reader.fileImport(source.string(), &data, false))
                return failHandle("could not import refusal source");
            DRW_MLeaderStyle* style = findStyle(data);
            const auto alternate = findAlternateStyle(data);
            if (style == nullptr || alternate == data.textStyles.end())
                return failHandle("refusal source has no unique alternate STYLE");
            style->textStyleHandle.ref = invalidTarget;
            const auto output = directory / ("mleaderstyle-text-handle-refusal-"
                + std::to_string(invalidTarget)
                + (outputBinary ? "-bin.dxf" : "-ascii.dxf"));
            { std::ofstream previous(output); previous << sentinel; }
            dx_iface retryWriter;
            if (retryWriter.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true))
                return failHandle("dangling or wrong-kind group-342 target was accepted");
            std::ifstream preservedInput(output, std::ios::binary);
            const std::string preserved(
                (std::istreambuf_iterator<char>(preservedInput)),
                std::istreambuf_iterator<char>());
            if (preserved != sentinel
                || style->textStyleHandle.ref != invalidTarget)
                return failHandle("refusal changed the destination or caller reference");
            style->textStyleHandle.ref = alternate->handle;
            if (!retryWriter.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true)
                || !verifyOutput(output))
                return failHandle("corrected same-adapter reference retry failed");
        }
    }
    return true;
}

bool mleaderStyleBlockRecordHandleTransaction(
        const std::filesystem::path& directory, int fieldCode) {
    if (fieldCode != 341 && fieldCode != 343)
        return fail("invalid MLEADERSTYLE block-record handle test code");
    const std::string fieldName = "group-" + std::to_string(fieldCode);
    const std::uint32_t originalFieldHandle = fieldCode == 341
        ? 0x1Fu : 0x1Eu;
    const auto failHandle = [&fieldName](const std::string& message) {
        std::cerr << "MLEADERSTYLE " << fieldName
                  << " transaction: " << message << '\n';
        return false;
    };
    const auto handleValue = [fieldCode](const DRW_MLeaderStyle& style) {
        return fieldCode == 341 ? style.arrowHeadBlockHandle.ref
                                : style.blockHandle.ref;
    };
    const auto setHandleValue = [fieldCode](DRW_MLeaderStyle& style,
                                            std::uint32_t handle) {
        if (fieldCode == 341)
            style.arrowHeadBlockHandle.ref = handle;
        else
            style.blockHandle.ref = handle;
    };
    const auto findStyle = [](dx_data& data) -> DRW_MLeaderStyle* {
        const auto found = std::find_if(data.mLeaderStyles.begin(),
            data.mLeaderStyles.end(), [](const DRW_MLeaderStyle& style) {
                return style.name == "STANDARD";
            });
        return found == data.mLeaderStyles.end() ? nullptr : &*found;
    };
    const auto findArrowBlockRecord = [](dx_data& data) {
        return std::find_if(data.blockRecords.begin(), data.blockRecords.end(),
            [](const DRW_Block_Record& record) {
                return record.name == "MLEADER_ALT_ARROW";
            });
    };
    const auto hasCompleteArrowBlock = [&findArrowBlockRecord](dx_data& data) {
        const auto record = findArrowBlockRecord(data);
        if (record == data.blockRecords.end())
            return false;
        const auto block = std::find_if(data.blocks.begin(), data.blocks.end(),
            [](const dx_ifaceBlock* item) {
                return item != nullptr && item->name == "MLEADER_ALT_ARROW";
            });
        return block != data.blocks.end() && *block != nullptr
            && (*block)->parentHandle == record->handle
            && (*block)->ent.size() == 1u;
    };
    const auto verifyOutput = [&findStyle, &findArrowBlockRecord,
                               &hasCompleteArrowBlock, &failHandle,
                               &handleValue, fieldCode, &fieldName](
            const std::filesystem::path& path) {
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false))
            return failHandle("fresh output readback failed");
        DRW_MLeaderStyle* style = findStyle(readback);
        const auto target = findArrowBlockRecord(readback);
        if (style == nullptr || target == readback.blockRecords.end()
            || target->handle == 0u || handleValue(*style) != target->handle
            || !hasCompleteArrowBlock(readback))
            return failHandle("typed " + fieldName
                + " handle did not resolve to the emitted BLOCK_RECORD/body");
        const auto raw = std::find_if(readback.rawNamedResourceObjects.begin(),
            readback.rawNamedResourceObjects.end(),
            [style](const DRW_RawDxfObject& object) {
                return object.name == "MLEADERSTYLE"
                    && object.handle == style->handle;
            });
        if (raw == readback.rawNamedResourceObjects.end())
            return failHandle("raw MLEADERSTYLE output is missing");
        std::size_t handleFields = 0u;
        for (const DRW_Variant& field : raw->groups) {
            if (field.code() != fieldCode)
                continue;
            ++handleFields;
            if (field.type() != DRW_Variant::STRING
                || field.content.s == nullptr)
                return failHandle("literal " + fieldName
                    + " output does not name the emitted BLOCK_RECORD");
            std::uint32_t outputHandle = 0u;
            const std::string& token = *field.content.s;
            const auto parsed = std::from_chars(token.data(),
                token.data() + token.size(), outputHandle, 16);
            if (token.empty() || parsed.ec != std::errc{}
                || parsed.ptr != token.data() + token.size()
                || outputHandle != target->handle)
                return failHandle("literal " + fieldName
                    + " output does not name the emitted BLOCK_RECORD");
        }
        if (handleFields != 1u)
            return failHandle("output did not preserve exactly one "
                + fieldName + " handle field");
        return true;
    };

    for (bool sourceBinary : {false, true}) {
        for (bool outputBinary : {false, true}) {
            const std::string encoding = sourceBinary ? "bin" : "ascii";
            const auto source = directory
                / ("mleaderstyle-block-handle-" + fieldName + "-source-"
                   + encoding + ".dxf");
            if (!generateRootMLeaderStyleControl(source, sourceBinary, true,
                    0, false, false, 0.0, 0.0, false, 0, false, false,
                    false, false, false, false, false, true))
                return failHandle("could not generate source with alternate block body");
            dx_data data;
            dx_iface reader;
            if (!reader.fileImport(source.string(), &data, false)
                || data.mLeaderStyles.size() != 1u)
                return failHandle("source style did not import");
            DRW_MLeaderStyle* style = findStyle(data);
            const auto alternate = findArrowBlockRecord(data);
            if (style == nullptr || handleValue(*style) != originalFieldHandle
                || alternate == data.blockRecords.end()
                || alternate->handle != 0x21u || !hasCompleteArrowBlock(data))
                return failHandle("source and alternate block identities/endpoints are not bound");
            const std::uint32_t originalLineType =
                style->leaderLineTypeHandle.ref;
            const std::uint32_t originalText = style->textStyleHandle.ref;
            const std::uint32_t originalBlock = style->blockHandle.ref;
            const std::uint32_t originalArrowHead =
                style->arrowHeadBlockHandle.ref;
            const std::string originalDescription = style->description;
            const std::string originalTextDefault = style->textDefault;
            setHandleValue(*style, alternate->handle);
            const auto output = directory / ("mleaderstyle-block-handle-"
                + fieldName + "-output-"
                + encoding + (outputBinary ? "-bin.dxf" : "-ascii.dxf"));
            dx_iface writer;
            if (!writer.fileExport(output.string(), DRW::AC1027, outputBinary,
                    &data, false, true)) {
                return failHandle("valid unique BLOCK_RECORD retarget was refused: "
                    + writer.extensionGraphFailureDetail());
            }
            if (handleValue(*style) != alternate->handle
                || style->leaderLineTypeHandle.ref != originalLineType
                || style->textStyleHandle.ref != originalText
                || (fieldCode != 341
                    && style->arrowHeadBlockHandle.ref != originalArrowHead)
                || (fieldCode != 343
                    && style->blockHandle.ref != originalBlock)
                || style->description != originalDescription
                || style->textDefault != originalTextDefault
                || !verifyOutput(output))
                return failHandle("successful retarget changed caller state or failed exact output/readback");
        }
    }

    const std::string sentinel = "existing MLEADERSTYLE output must survive\n";
    for (const std::uint32_t invalidTarget : {0x55u, 0x30u}) {
        for (bool outputBinary : {false, true}) {
            const auto source = directory / ("mleaderstyle-block-handle-"
                + fieldName + "-refusal-source.dxf");
            if (!generateRootMLeaderStyleControl(source, false, true, 0,
                    false, false, 0.0, 0.0, false, 0, false, false,
                    false, false, false, false, false, true))
                return failHandle("could not regenerate refusal source");
            dx_data data;
            dx_iface reader;
            if (!reader.fileImport(source.string(), &data, false))
                return failHandle("could not import refusal source");
            DRW_MLeaderStyle* style = findStyle(data);
            const auto alternate = findArrowBlockRecord(data);
            if (style == nullptr || alternate == data.blockRecords.end()
                || !hasCompleteArrowBlock(data))
                return failHandle("refusal source has no complete alternate arrow block");
            setHandleValue(*style, invalidTarget);
            const auto output = directory / ("mleaderstyle-block-handle-"
                + fieldName + "-refusal-"
                + std::to_string(invalidTarget)
                + (outputBinary ? "-bin.dxf" : "-ascii.dxf"));
            { std::ofstream previous(output); previous << sentinel; }
            dx_iface retryWriter;
            if (retryWriter.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true))
                return failHandle("dangling or wrong-kind target was accepted");
            std::ifstream preservedInput(output, std::ios::binary);
            const std::string preserved(
                (std::istreambuf_iterator<char>(preservedInput)),
                std::istreambuf_iterator<char>());
            if (preserved != sentinel
                || handleValue(*style) != invalidTarget)
                return failHandle("refusal changed the destination or caller reference");
            setHandleValue(*style, alternate->handle);
            if (!retryWriter.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true)
                || !verifyOutput(output))
                return failHandle("corrected same-adapter reference retry failed");
        }
    }
    return true;
}

bool mLeaderStyleBooleanSourceDomain() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto scratch = std::filesystem::temp_directory_path()
        / ("libdxfrw-mleaderstyle-bool-domain-"
           + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error) || error)
        return fail("could not reserve MLEADERSTYLE boolean scratch directory");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{scratch};

    const auto generate = [](const std::filesystem::path& path,
                             int invalidCode, int invalidValue,
                             bool binary) {
        const auto ascii = binary
            ? std::filesystem::path(path.string() + ".ascii") : path;
        if (!generateRootMLeaderStyleControl(ascii, false, true, 0, false,
                                             false))
            return false;
        if (binary) {
            std::ifstream input(ascii, std::ios::binary);
            if (!input)
                return false;
            const std::string drawing{
                std::istreambuf_iterator<char>(input),
                std::istreambuf_iterator<char>()};
            if (!writeBinaryDxfControl(path.string(), drawing, "AC1027"))
                return false;
        }
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return false;
        std::string contents{
            std::istreambuf_iterator<char>(input),
            std::istreambuf_iterator<char>()};
        const bool validValue = invalidCode == 291 || invalidCode == 293
            || invalidCode == 295 || invalidCode == 297;
        if (binary) {
            const auto code = static_cast<std::uint16_t>(invalidCode);
            const std::array<char, 3> expected{{
                static_cast<char>(code & 0xFFu),
                static_cast<char>((code >> 8u) & 0xFFu),
                static_cast<char>(validValue ? 1 : 0)
            }};
            const auto field = std::search(contents.begin(), contents.end(),
                expected.begin(), expected.end());
            if (field == contents.end()
                || std::search(std::next(field), contents.end(),
                    expected.begin(), expected.end()) != contents.end())
                return false;
            *(field + 2) = static_cast<char>(invalidValue & 0xFF);
        } else {
            const std::string existing = std::to_string(invalidCode) + "\n"
                + (validValue ? "1\n" : "0\n");
            const auto field = contents.find(existing);
            if (field == std::string::npos)
                return false;
            const std::string replacement = std::to_string(invalidCode)
                + "\n" + std::to_string(invalidValue) + "\n";
            contents.replace(field, existing.size(), replacement);
        }
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        return output && static_cast<bool>(output.write(
            contents.data(), static_cast<std::streamsize>(contents.size())));
    };
    const std::array<int, 9> booleanCodes{{
        290, 291, 292, 293, 294, 295, 296, 297, 298
    }};
    dx_iface reader;
    for (const int code : booleanCodes) {
        for (const bool binary : {false, true}) {
            const auto input = scratch
                / ("invalid-" + std::to_string(code)
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!generate(input, code, 2, binary))
                return fail("could not create invalid MLEADERSTYLE boolean "
                            + std::to_string(code));
            dx_data rejected;
            if (reader.fileImport(input.string(), &rejected, false)
                || !rejected.mLeaderStyles.empty())
                return fail("MLEADERSTYLE accepted non-boolean group code "
                            + std::to_string(code));
        }
    }
    const auto negative = scratch / "invalid-negative-290.dxf";
    if (!generate(negative, 290, -1, false))
        return fail("could not create negative MLEADERSTYLE boolean control");
    dx_data negativeRejected;
    if (reader.fileImport(negative.string(), &negativeRejected, false)
        || !negativeRejected.mLeaderStyles.empty())
        return fail("MLEADERSTYLE accepted negative group 290");

    const auto valid = scratch / "valid.dxf";
    if (!generateRootMLeaderStyleControl(valid, false, true, 0, false,
                                         false))
        return fail("could not create valid MLEADERSTYLE boolean control");
    dx_data corrected;
    if (!reader.fileImport(valid.string(), &corrected, false)
        || corrected.mLeaderStyles.size() != 1u)
        return fail("corrected MLEADERSTYLE booleans did not retry through "
                    "the same adapter");
    const auto& style = corrected.mLeaderStyles.front();
    if (style.landingEnabled || !style.autoIncludeLanding
        || style.textFrameEnabled || !style.blockScaleEnabled
        || style.blockRotationEnabled || !style.propertyChanged
        || style.isAnnotative || !style.alwaysAlignTextLeft
        || style.textExtended)
        return fail("valid MLEADERSTYLE boolean values changed in parsing");
    return true;
}

bool replaceMLeaderStyleAsciiInteger(std::string& drawing, int code,
                                     int value) {
    const std::string marker = "0\nMLEADERSTYLE\n";
    const auto markerPosition = drawing.find(marker);
    if (markerPosition == std::string::npos)
        return false;
    std::string codeLine = std::to_string(code);
    if (codeLine.size() < 3u)
        codeLine.insert(0u, 3u - codeLine.size(), ' ');
    codeLine.push_back('\n');
    const auto codePosition = drawing.find(
        codeLine, markerPosition + marker.size());
    if (codePosition == std::string::npos)
        return false;
    const auto valueBegin = codePosition + codeLine.size();
    const auto valueEnd = drawing.find('\n', valueBegin);
    if (valueEnd == std::string::npos)
        return false;
    const auto duplicate = drawing.find(codeLine, valueEnd + 1u);
    if (duplicate != std::string::npos)
        return false;
    drawing.replace(valueBegin, valueEnd - valueBegin,
                    std::to_string(value));
    return true;
}

bool duplicateMLeaderStyleAsciiInteger(std::string& drawing, int code) {
    const std::string marker = "0\nMLEADERSTYLE\n";
    const auto markerPosition = drawing.find(marker);
    if (markerPosition == std::string::npos)
        return false;
    std::string codeLine = std::to_string(code);
    if (codeLine.size() < 3u)
        codeLine.insert(0u, 3u - codeLine.size(), ' ');
    codeLine.push_back('\n');
    const auto codePosition = drawing.find(
        codeLine, markerPosition + marker.size());
    if (codePosition == std::string::npos)
        return false;
    const auto valueBegin = codePosition + codeLine.size();
    const auto valueEnd = drawing.find('\n', valueBegin);
    if (valueEnd == std::string::npos)
        return false;
    const auto fieldEnd = valueEnd + 1u;
    const auto field = drawing.substr(codePosition, fieldEnd - codePosition);
    drawing.insert(fieldEnd, field);
    return true;
}

bool mLeaderStyleIntegerMatches(const DRW_MLeaderStyle& style, int code,
                                std::int32_t value) {
    switch (code) {
    case 90: return style.maxLeaderPoints == value;
    case 170: return style.contentType == value;
    case 171: return style.drawMLeaderOrder == value;
    case 172: return style.drawLeaderOrder == value;
    case 173: return style.leaderType == value;
    case 92: return style.leaderLineWeight == value;
    case 175: return style.textAngleType == value;
    case 176: return style.textAlignmentType == value;
    case 177: return style.blockConnectionType == value;
    case 271: return style.attachmentDirection == value;
    case 272: return style.bottomAttachment == value;
    case 273: return style.topAttachment == value;
    default: return false;
    }
}

bool mLeaderStyleIntegerSourceDomains() {
    struct Domain {
        int code;
        std::vector<std::int32_t> valid;
        std::vector<std::int32_t> invalid;
    };
    const std::array<Domain, 12> domains{{
        {90, {-1, 0, 2, std::numeric_limits<std::int32_t>::max()},
             {std::numeric_limits<std::int32_t>::min(), -2, 1}},
        {170, {0, 1, 2, 3}, {-1, 4}},
        {171, {0, 1}, {-1, 2}},
        {172, {0, 1}, {-1, 2}},
        {173, {0, 1, 2}, {-1, 3}},
        {92, {-3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40,
              50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211},
             {1, 4, 10, 212, -4, 65535}},
        {175, {0, 1, 2}, {-1, 3}},
        {176, {0, 1, 2}, {-1, 3}},
        {177, {0, 1}, {-1, 2}},
        {271, {0, 1}, {-1, 2}},
        {272, {0, 9, 10}, {8, 11}},
        {273, {0, 9, 10}, {8, 11}},
    }};
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto scratch = std::filesystem::temp_directory_path()
        / ("libdxfrw-mleaderstyle-integer-domain-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error) || error)
        return fail("could not reserve MLEADERSTYLE enum scratch directory");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{scratch};

    const auto generate = [&](const std::filesystem::path& path, int code,
                              std::int32_t value, bool binary) {
        const auto ascii = binary
            ? std::filesystem::path(path.string() + ".ascii") : path;
        const bool hasLineWeight = code == 92;
        if (!generateRootMLeaderStyleControl(ascii, false, true, 0, false,
                false, 0.0, 0.0, false, hasLineWeight ? 25 : 0))
            return false;
        std::ifstream input(ascii, std::ios::binary);
        if (!input)
            return false;
        std::string drawing{
            std::istreambuf_iterator<char>(input),
            std::istreambuf_iterator<char>()};
        if (!replaceMLeaderStyleAsciiInteger(drawing, code, value))
            return false;
        if (binary)
            return writeBinaryDxfControl(path.string(), drawing, "AC1027");
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        return output && static_cast<bool>(output.write(
            drawing.data(), static_cast<std::streamsize>(drawing.size())));
    };

    dx_iface reader;
    for (const auto& domain : domains) {
        for (const std::int32_t invalidValue : domain.invalid) {
            for (const bool binary : {false, true}) {
                const auto path = scratch / ("invalid-"
                    + std::to_string(domain.code) + "-"
                    + std::to_string(invalidValue)
                    + (binary ? "-binary.dxf" : "-ascii.dxf"));
                if (!generate(path, domain.code, invalidValue, binary))
                    return fail("could not create invalid MLEADERSTYLE integer "
                                + std::to_string(domain.code));
                dx_data rejected;
                if (reader.fileImport(path.string(), &rejected, false)
                    || !rejected.mLeaderStyles.empty())
                    return fail("MLEADERSTYLE accepted invalid enum group "
                                + std::to_string(domain.code) + " value "
                                + std::to_string(invalidValue));
            }
        }
        for (const std::int32_t validValue : domain.valid) {
            for (const bool binary : {false, true}) {
                const auto path = scratch / ("valid-"
                    + std::to_string(domain.code) + "-"
                    + std::to_string(validValue)
                    + (binary ? "-binary.dxf" : "-ascii.dxf"));
                if (!generate(path, domain.code, validValue, binary))
                    return fail("could not create valid MLEADERSTYLE enum "
                                + std::to_string(domain.code));
                dx_data accepted;
                if (!reader.fileImport(path.string(), &accepted, false)
                    || accepted.mLeaderStyles.size() != 1u
                    || !mLeaderStyleIntegerMatches(
                        accepted.mLeaderStyles.front(), domain.code,
                        validValue))
                    return fail("valid MLEADERSTYLE integer retry changed group "
                                + std::to_string(domain.code) + " value "
                                + std::to_string(validValue));
            }
        }
    }
    return true;
}
}
