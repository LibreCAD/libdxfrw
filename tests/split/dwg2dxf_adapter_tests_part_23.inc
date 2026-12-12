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
bool parseFieldDxfCallback() {
    const std::string fieldCodeFirst = "%<FIELD_CODE_OWNERSHIP_HEAD_123456>";
    const std::string fieldCodeSecond = "_TAIL>%";
    const std::string expectedFieldCode = fieldCodeFirst + fieldCodeSecond;
    const std::string valueStringFirst = "WIRE_STRING_OWNERSHIP_HEAD_1234567890_";
    const std::string valueStringSecond = "SENTINEL";
    const std::string expectedValueString =
        valueStringFirst + valueStringSecond;
    const std::string drawing = std::string(
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nFIELD\n5\n50\n330\n20\n"
        "100\nAcDbObject\n100\nAcDbField\n"
        "1\nText\n2\n")
        + fieldCodeFirst + "\n3\n" + fieldCodeSecond + "\n"
        "90\n1\n360\n51\n97\n1\n331\n61\n"
        "91\n1\n92\n2\n94\n3\n95\n2\n96\n0\n300\n\n"
        "93\n2\n6\nACFD_FIELD_DATA\n93\n0\n90\n1\n91\n42\n"
        "94\n2\n300\nchild-format\n302\nchild-value\n304\nACVALUE_END\n"
        "6\nACFD_FIELD_RAW\n93\n0\n90\n8\n92\n4\n"
        "310\nA1B2C3D4\n304\nACVALUE_END\n"
        "7\nACFD_FIELD_VALUE\n93\n0\n90\n4\n1\nCA\n2\nCHE\n"
        "94\n0\n300\nvalue-format\n302\nvalue-cache\n304\nACVALUE_END\n"
        "9\n" + valueStringFirst + "\n301\n" + valueStringSecond
        + "\n98\n" + std::to_string(expectedValueString.size()) + "\n"
        "0\nFIELDLIST\n5\n71\n330\nC\n"
        "100\nAcDbObject\n100\nAcDbIdSet\n90\n1\n330\n50\n"
        "100\nAcDbFieldList\n"
        "0\nDICTIONARYVAR\n5\n70\n330\nC\n"
        "100\nAcDbDictionaryVar\n280\n0\n1\nFOLLOWING_SENTINEL\n"
        "0\nENDSEC\n0\nEOF\n";

    dx_data data;
    dx_iface iface;
    iface.cData = &data;
    dxfRW reader("generated-field-parser-control");
    std::string input = drawing;
    if (!reader.readAscii(&iface, true, input))
        return fail("could not parse generated FIELD callback control");

    if (data.fields.size() != 1u || data.rawFields.size() != 1u
        || data.fieldLists.size() != 1u || data.rawFieldLists.size() != 1u
        || data.rawFieldCarrierRetainedRecords != 2u
        || data.rawFieldCarrierRawGroups
            != data.rawFields.front().groups.size()
                + data.rawFieldLists.front().groups.size()
        || data.rawFieldCarrierRetainedBytes == 0u
        || data.fields.front().handle != 0x50u
        || data.fields.front().parentHandle != 0x20u
        || data.fields.front().m_evaluatorId != "Text"
        || data.fields.front().m_fieldCode != expectedFieldCode
        || data.fields.front().m_childHandles != std::vector<std::uint32_t>{0x51u}
        || data.fields.front().m_objectHandles != std::vector<std::uint32_t>{0x61u}
        || data.fields.front().m_childValues.size() != 2u
        || data.fields.front().m_childValues.front().m_key != "ACFD_FIELD_DATA"
        || data.fields.front().m_childValues.front().m_value.m_value.type()
            != DRW_Variant::INTEGER
        || data.fields.front().m_childValues.front().m_value.m_value.i_val() != 42
        || data.fields.front().m_childValues[1].m_key != "ACFD_FIELD_RAW"
        || data.fields.front().m_childValues[1].m_value.m_dataType != 8
        || data.fields.front().m_childValues[1].m_value.m_dataSize != 4u
        || data.fields.front().m_childValues[1].m_value.m_rawData
            != std::vector<std::uint8_t>{0xA1u, 0xB2u, 0xC3u, 0xD4u}
        || data.fields.front().m_childValues[1].m_value.m_value.type()
            != DRW_Variant::BINARY
        || data.fields.front().m_childValues[1].m_value.m_value.binary() == nullptr
        || *data.fields.front().m_childValues[1].m_value.m_value.binary()
            != std::vector<std::uint8_t>{0xA1u, 0xB2u, 0xC3u, 0xD4u}
        || data.fields.front().m_value.m_value.type() != DRW_Variant::STRING
        || std::string(data.fields.front().m_value.m_value.c_str()) != "CACHE"
        || data.fields.front().m_value.m_formatString != "value-format"
        || data.fields.front().m_value.m_valueString != "value-cache"
        || data.fields.front().m_valueString != expectedValueString
        || data.fields.front().m_valueStringLength
            != static_cast<int>(expectedValueString.size())
        || data.dictionaryVars.size() != 1u
        || data.dictionaryVars.front().m_value != "FOLLOWING_SENTINEL"
        || data.fieldLists.front().handle != 0x71u
        || data.fieldLists.front().parentHandle != 0xCu
        || data.fieldLists.front().m_fieldHandles
            != std::vector<std::uint32_t>{0x50u})
        return fail("FIELD parser lost typed identity, references, values, or following record");

    const auto hasRawTag = [&data](int code, const std::string& value) {
        return std::any_of(data.rawFields.front().groups.begin(),
            data.rawFields.front().groups.end(),
            [code, &value](const DRW_Variant& group) {
                return group.code() == code
                    && group.type() == DRW_Variant::STRING
                    && value == group.c_str();
            });
    };
    if (data.rawFields.front().name != "FIELD"
        || data.rawFields.front().handle != 0x50u
        || data.rawFields.front().parentHandle != 0x20u
        || !hasRawTag(2, fieldCodeFirst)
        || !hasRawTag(3, fieldCodeSecond)
        || !hasRawTag(9, valueStringFirst)
        || !hasRawTag(301, valueStringSecond)
        || std::none_of(data.rawFields.front().groups.begin(),
            data.rawFields.front().groups.end(),
            [&expectedValueString](const DRW_Variant& group) {
                return group.code() == 98
                    && group.type() == DRW_Variant::INTEGER
                    && group.i_val()
                        == static_cast<int>(expectedValueString.size());
            }))
        return fail("FIELD raw carrier did not retain ambiguous wire tags exactly");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path binaryPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-field-parse-" + std::to_string(nonce) + ".dxf");
    if (!writeBinaryDxfControl(binaryPath.string(), drawing))
        return false;
    dx_data binaryData;
    dx_iface binaryIface;
    if (!binaryIface.fileImport(binaryPath.string(), &binaryData, false)) {
        std::error_code ignored;
        std::filesystem::remove(binaryPath, ignored);
        return fail("could not import generated binary FIELD control");
    }
    std::error_code ignored;
    std::filesystem::remove(binaryPath, ignored);
    const auto hasBinaryRawTag = [&binaryData](int code, const std::string& value) {
        return std::any_of(binaryData.rawFields.front().groups.begin(),
            binaryData.rawFields.front().groups.end(),
            [code, &value](const DRW_Variant& group) {
                return group.code() == code
                    && group.type() == DRW_Variant::STRING
                    && value == group.c_str();
            });
    };
    if (binaryData.fields.size() != 1u || binaryData.rawFields.size() != 1u
        || binaryData.fieldLists.size() != 1u
        || binaryData.rawFieldLists.size() != 1u
        || binaryData.rawFieldCarrierRetainedRecords != 2u
        || binaryData.rawFieldCarrierRawGroups
            != binaryData.rawFields.front().groups.size()
                + binaryData.rawFieldLists.front().groups.size()
        || binaryData.rawFieldCarrierRetainedBytes == 0u
        || binaryData.fields.front().handle != 0x50u
        || binaryData.fields.front().parentHandle != 0x20u
        || binaryData.fields.front().m_fieldCode != expectedFieldCode
        || binaryData.fields.front().m_childHandles
            != std::vector<std::uint32_t>{0x51u}
        || binaryData.fields.front().m_objectHandles
            != std::vector<std::uint32_t>{0x61u}
        || binaryData.fields.front().m_childValues.size() != 2u
        || binaryData.fields.front().m_childValues.front().m_value.m_value.type()
            != DRW_Variant::INTEGER
        || binaryData.fields.front().m_childValues.front().m_value.m_value.i_val() != 42
        || binaryData.fields.front().m_childValues[1].m_key != "ACFD_FIELD_RAW"
        || binaryData.fields.front().m_childValues[1].m_value.m_dataType != 8
        || binaryData.fields.front().m_childValues[1].m_value.m_dataSize != 4u
        || binaryData.fields.front().m_childValues[1].m_value.m_rawData
            != std::vector<std::uint8_t>{0xA1u, 0xB2u, 0xC3u, 0xD4u}
        || binaryData.fields.front().m_childValues[1].m_value.m_value.type()
            != DRW_Variant::BINARY
        || binaryData.fields.front().m_childValues[1].m_value.m_value.binary() == nullptr
        || *binaryData.fields.front().m_childValues[1].m_value.m_value.binary()
            != std::vector<std::uint8_t>{0xA1u, 0xB2u, 0xC3u, 0xD4u}
        || binaryData.fields.front().m_value.m_value.type() != DRW_Variant::STRING
        || std::string(binaryData.fields.front().m_value.m_value.c_str()) != "CACHE"
        || binaryData.fields.front().m_value.m_formatString != "value-format"
        || binaryData.fields.front().m_value.m_valueString != "value-cache"
        || binaryData.fields.front().m_valueString != expectedValueString
        || binaryData.fields.front().m_valueStringLength
            != static_cast<int>(expectedValueString.size())
        || binaryData.dictionaryVars.size() != 1u
        || binaryData.dictionaryVars.front().m_value != "FOLLOWING_SENTINEL"
        || binaryData.fieldLists.front().handle != 0x71u
        || binaryData.fieldLists.front().parentHandle != 0xCu
        || binaryData.fieldLists.front().m_fieldHandles
            != std::vector<std::uint32_t>{0x50u}
        || binaryData.rawFields.front().name != "FIELD"
        || binaryData.rawFields.front().handle != 0x50u
        || binaryData.rawFields.front().parentHandle != 0x20u
        || !hasBinaryRawTag(2, fieldCodeFirst)
        || !hasBinaryRawTag(3, fieldCodeSecond)
        || !hasBinaryRawTag(9, valueStringFirst)
        || !hasBinaryRawTag(301, valueStringSecond)
        || std::none_of(binaryData.rawFields.front().groups.begin(),
            binaryData.rawFields.front().groups.end(),
            [&expectedValueString](const DRW_Variant& group) {
                return group.code() == 98
                    && group.type() == DRW_Variant::INTEGER
                    && group.i_val()
                        == static_cast<int>(expectedValueString.size());
            })
        || binaryData.rawFieldLists.front().name != "FIELDLIST"
        || binaryData.rawFieldLists.front().handle != 0x71u
        || binaryData.rawFieldLists.front().parentHandle != 0xCu
        || !binaryData.hasSingleSuccessfulFieldCarrierImport())
        return fail("binary FIELD parse lost typed values, raw tags, or record boundary");

    // FIELD's group-7 and group-304 values are fixed ASCII structural tokens,
    // not semantic text. Verify that a large unknown token is still refused in
    // both DXF encodings without publishing a partially parsed typed FIELD.
    for (const bool binary : {false, true}) {
        for (const std::string& marker : {
                 std::string("ACFD_FIELD_VALUE"),
                 std::string("ACVALUE_END")}) {
            std::string malformedDrawing = drawing;
            const std::size_t markerPosition = malformedDrawing.find(marker);
            if (markerPosition == std::string::npos)
                return fail("could not locate generated FIELD structural marker");
            malformedDrawing.replace(markerPosition, marker.size(),
                                     std::string(32768u, 'X'));

            dx_data malformedData;
            dx_iface malformedIface;
            malformedIface.cData = &malformedData;
            bool imported = false;
            if (binary) {
                const std::filesystem::path malformedPath =
                    std::filesystem::temp_directory_path()
                    / ("libdxfrw-field-marker-" + std::to_string(nonce)
                       + (marker == "ACFD_FIELD_VALUE"
                              ? "-value" : "-end")
                       + "-binary.dxf");
                if (!writeBinaryDxfControl(malformedPath.string(),
                                           malformedDrawing))
                    return false;
                imported = malformedIface.fileImport(
                    malformedPath.string(), &malformedData, false);
                std::filesystem::remove(malformedPath, ignored);
            } else {
                dxfRW malformedReader("generated-field-marker-refusal");
                imported = malformedReader.readAscii(
                    &malformedIface, true, malformedDrawing);
            }
            if (imported || !malformedData.fields.empty())
                return fail(std::string(binary ? "binary" : "ASCII")
                    + " FIELD accepted or published a long unknown " + marker
                    + " structural marker");
        }
    }

    const std::string legacyDrawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nFIELD\n5\n80\n330\n20\n"
        "100\nAcDbObject\n100\nAcDbField\n"
        "1\nAcObjProp\n2\nLEGACY_FIELD_CODE\n4\n%lu2\n"
        "90\n0\n97\n0\n91\n63\n92\n0\n94\n59\n95\n2\n96\n0\n300\n\n"
        "93\n0\n7\nACFD_FIELD_VALUE\n90\n2\n140\n1303.11\n"
        "301\n1303.11\n98\n7\n"
        "0\nDICTIONARYVAR\n5\n81\n330\nC\n"
        "100\nAcDbDictionaryVar\n280\n0\n1\nLEGACY_FOLLOWING_SENTINEL\n"
        "0\nENDSEC\n0\nEOF\n";
    const auto hasLegacyField = [](const dx_data& imported) {
        return imported.fields.size() == 1u
            && imported.rawFields.size() == 1u
            && imported.rawFields.front().name == "FIELD"
            && imported.rawFields.front().handle == 0x80u
            && imported.fields.front().m_formatString == "%lu2"
            && imported.fields.front().m_fieldCode == "LEGACY_FIELD_CODE"
            && imported.fields.front().m_childValues.empty()
            && imported.fields.front().m_valueString == "1303.11"
            && imported.fields.front().m_valueStringLength == 7
            && imported.fields.front().m_value.m_dataType == 2
            && imported.fields.front().m_value.m_value.type()
                == DRW_Variant::DOUBLE
            && imported.fields.front().m_value.m_value.d_val() == 1303.11
            && imported.dictionaryVars.size() == 1u
            && imported.dictionaryVars.front().m_value
                == "LEGACY_FOLLOWING_SENTINEL";
    };
    dx_data legacyAsciiData;
    dx_iface legacyAsciiIface;
    legacyAsciiIface.cData = &legacyAsciiData;
    dxfRW legacyAsciiReader("generated-legacy-field-parser-control");
    std::string legacyInput = legacyDrawing;
    if (!legacyAsciiReader.readAscii(&legacyAsciiIface, true, legacyInput)
        || !hasLegacyField(legacyAsciiData))
        return fail("legacy ASCII FIELD group-4/cache profile did not parse exactly");

    const std::filesystem::path legacyBinaryPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-field-legacy-parse-"
           + std::to_string(nonce) + ".dxf");
    if (!writeBinaryDxfControl(legacyBinaryPath.string(), legacyDrawing,
                               "AC1018"))
        return false;
    dx_data legacyBinaryData;
    dx_iface legacyBinaryIface;
    const bool legacyBinaryImported = legacyBinaryIface.fileImport(
        legacyBinaryPath.string(), &legacyBinaryData, false);
    std::filesystem::remove(legacyBinaryPath, ignored);
    if (!legacyBinaryImported || !hasLegacyField(legacyBinaryData))
        return fail("legacy binary FIELD group-4/cache profile did not parse exactly");

    std::string ac1015Drawing = legacyDrawing;
    const std::size_t versionPosition =
        ac1015Drawing.find("1\nAC1018\n");
    if (versionPosition == std::string::npos)
        return fail("could not locate generated FIELD version marker");
    ac1015Drawing.replace(versionPosition + 2u, 6u, "AC1015");
    dx_data ac1015AsciiData;
    dx_iface ac1015AsciiIface;
    ac1015AsciiIface.cData = &ac1015AsciiData;
    dxfRW ac1015AsciiReader("generated-ac1015-field-zero-child-control");
    std::string ac1015Input = ac1015Drawing;
    if (!ac1015AsciiReader.readAscii(&ac1015AsciiIface, true, ac1015Input)
        || !hasLegacyField(ac1015AsciiData))
        return fail("AC1015 ASCII zero-child FIELD lost its primary value or following-object sentinel");

    if (!writeBinaryDxfControl(legacyBinaryPath.string(), ac1015Drawing,
                               "AC1015"))
        return false;
    dx_data ac1015BinaryData;
    dx_iface ac1015BinaryIface;
    const bool ac1015BinaryImported = ac1015BinaryIface.fileImport(
        legacyBinaryPath.string(), &ac1015BinaryData, false);
    std::filesystem::remove(legacyBinaryPath, ignored);
    if (!ac1015BinaryImported || !hasLegacyField(ac1015BinaryData))
        return fail("AC1015 binary zero-child FIELD lost its primary value or following-object sentinel");

    const std::filesystem::path asciiPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-field-pair-ascii-"
           + std::to_string(nonce) + ".dxf");
    {
        std::ofstream asciiOutput(asciiPath, std::ios::binary);
        if (!asciiOutput) {
            std::error_code ignored;
            std::filesystem::remove(binaryPath, ignored);
            return fail("could not create generated ASCII FIELD pairing control");
        }
        asciiOutput << drawing;
    }
    dx_data asciiImportedData;
    dx_iface asciiImporter;
    const bool asciiImported = asciiImporter.fileImport(
        asciiPath.string(), &asciiImportedData, false);
    std::filesystem::remove(asciiPath, ignored);
    if (!asciiImported || !asciiImportedData.hasSingleSuccessfulFieldCarrierImport())
        return fail("ASCII FIELD/FIELDLIST typed/raw identity-owner join failed");

    const std::uint32_t originalOwner = binaryData.rawFields.front().parentHandle;
    binaryData.rawFields.front().parentHandle = 0x21u;
    const bool acceptedWrongOwner =
        binaryData.hasSingleSuccessfulFieldCarrierImport();
    binaryData.rawFields.front().parentHandle = originalOwner;
    if (acceptedWrongOwner || !binaryData.hasSingleSuccessfulFieldCarrierImport())
        return fail("FIELD typed/raw owner mismatch was not detected and recoverable");
    binaryData.rawFields.push_back(binaryData.rawFields.front());
    const bool acceptedDuplicate =
        binaryData.hasSingleSuccessfulFieldCarrierImport();
    binaryData.rawFields.pop_back();
    if (acceptedDuplicate || !binaryData.hasSingleSuccessfulFieldCarrierImport())
        return fail("duplicate FIELD raw identity was not detected and recoverable");
    return true;
}

bool rejectUnserializableFieldCarriers() {
    constexpr std::array<const char*, 4> carrierNames{{
        "typed-field", "typed-fieldlist", "raw-field", "raw-fieldlist"}};
    for (const bool binary : {false, true}) {
        for (std::size_t index = 0; index < carrierNames.size(); ++index) {
            const auto nonce = std::chrono::steady_clock::now()
                                   .time_since_epoch()
                                   .count();
            const std::filesystem::path output =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-field-export-reject-" + std::to_string(nonce)
                   + "-" + carrierNames[index]
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (std::filesystem::exists(output))
                return fail("FIELD refusal destination unexpectedly exists");
            {
                std::ofstream sentinel(output, std::ios::binary);
                if (!sentinel)
                    return fail("could not create FIELD refusal sentinel destination");
                sentinel << "existing destination";
            }

            dx_data data;
            dx_iface iface;
            iface.cData = &data;
            iface.currentBlock = data.mBlock;
            switch (index) {
            case 0: {
                DRW_Field field;
                field.handle = 0x501u;
                field.parentHandle = 0x20u;
                iface.addField(field);
                break;
            }
            case 1: {
                DRW_FieldList fieldList;
                fieldList.handle = 0x502u;
                fieldList.parentHandle = 0xCu;
                iface.addFieldList(fieldList);
                break;
            }
            case 2: {
                DRW_RawDxfObject field;
                field.name = "FIELD";
                field.handle = 0x503u;
                data.rawFields.push_back(field);
                break;
            }
            case 3: {
                DRW_RawDxfObject fieldList;
                fieldList.name = "FIELDLIST";
                fieldList.handle = 0x504u;
                data.rawFieldLists.push_back(fieldList);
                break;
            }
            default:
                return fail("unknown FIELD refusal test carrier");
            }

            if (iface.fileExport(output.string(), DRW::AC1027, binary,
                                 &data, false)) {
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
                return fail(std::string("DXF writer accepted unqualified ")
                    + carrierNames[index]);
            }
            std::ifstream preserved(output, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>(preserved),
                std::istreambuf_iterator<char>()};
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            if (contents != "existing destination")
                return fail(std::string("writer replaced destination for ")
                    + carrierNames[index]);
        }
    }
    return true;
}

bool physicalAc1021FieldFlag4Type2ProfileCensus(
    const std::string& sourcePath) {
    class FieldCensusIface final : public dx_iface {
    public:
        void addDwgFramePublication(
            const DRW_DwgFramePublication& publication) override {
            publications.push_back(publication);
            dx_iface::addDwgFramePublication(publication);
        }

        void addUnsupportedObject(
            const DRW_UnsupportedObject& object) override {
            if (object.m_recordName == "FIELD"
                || object.m_className == "AcDbField")
                rawFieldFrames.push_back(object.m_handle);
            dx_iface::addUnsupportedObject(object);
        }

        std::vector<std::uint32_t> rawFieldFrames;
        std::vector<DRW_DwgFramePublication> publications;
    };

    dx_data data;
    FieldCensusIface iface;
    if (!iface.fileImport(sourcePath, &data, false))
        return fail("could not import AC1021 FIELD profile source");
    if (data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1021)
        return fail("FIELD source is not AC1021 DWG");

    std::size_t typedRoots = 0u;
    std::size_t acExprRoots = 0u;
    std::size_t acObjPropRoots = 0u;
    std::size_t checksumFieldRecords = 0u;
    std::set<std::uint32_t> typedFieldHandles;
    std::map<std::string, std::map<std::pair<int, int>, std::size_t>>
        childValueProfiles;
    for (const DRW_Field& field : data.fields) {
        typedFieldHandles.insert(field.handle);
        for (const DRW_Field::ChildValue& child : field.m_childValues) {
            if (child.m_key != "ACFD_FIELDTEXT_CHECKSUM")
                continue;
            ++checksumFieldRecords;
            if (!field.hasCompleteDwgPayload()
                || !field.isDwgPayloadValid(DRW::AC1021)
                || child.m_value.m_formatFlags != 2
                || child.m_value.m_dataType != 2
                || !child.m_value.hasDwgFieldPayload(DRW::AC1021)
                || child.m_value.m_value.type() != DRW_Variant::DOUBLE
                || !std::isfinite(child.m_value.m_value.d_val()))
                return fail("AC1021 checksum child did not consume a valid flags=2/type=2 BD payload");
        }
        if (field.m_value.m_formatFlags != 4
            || field.m_value.m_dataType != 2)
            continue;
        ++typedRoots;
        if (!field.hasCompleteDwgPayload()
            || !field.isDwgPayloadValid(DRW::AC1021)
            || field.m_value.m_value.type() != DRW_Variant::DOUBLE
            || !std::isfinite(field.m_value.m_value.d_val()))
            return fail("AC1021 flags=4/type=2 FIELD lost a complete finite double");

        if (field.m_evaluatorId == "AcExpr") {
            ++acExprRoots;
            if (!field.m_childValues.empty())
                return fail("AcExpr FIELD unexpectedly has child CadValues");
            continue;
        }
        if (field.m_evaluatorId != "AcObjProp.16.2")
            return fail("AC1021 flags=4/type=2 FIELD has an unexpected evaluator");
        ++acObjPropRoots;
        if (field.m_childValues.size() != 3u)
            return fail("AcObjProp FIELD lost its three typed dependency values");

        const DRW_Field::ChildValue& parameter = field.m_childValues[0];
        const DRW_Field::ChildValue& objectId = field.m_childValues[1];
        const DRW_Field::ChildValue& propertyName = field.m_childValues[2];
        if (parameter.m_key != "ObjectPropertyParameterId"
            || parameter.m_value.m_dataType != 1
            || parameter.m_value.m_value.type() != DRW_Variant::INTEGER
            || objectId.m_key != "ObjectPropertyId"
            || propertyName.m_key != "ObjectPropertyName"
            || propertyName.m_value.m_dataType != 4
            || propertyName.m_value.m_value.type() != DRW_Variant::STRING)
            return fail("AcObjProp FIELD child value roles or types changed");

        for (const DRW_Field::ChildValue& child : field.m_childValues)
            ++childValueProfiles[child.m_key][{
                child.m_value.m_formatFlags, child.m_value.m_dataType}];
    }

    std::set<std::uint32_t> rawFieldHandles(
        iface.rawFieldFrames.begin(), iface.rawFieldFrames.end());
    std::set<std::uint32_t> rawOnlyFieldHandles;
    std::set_difference(rawFieldHandles.begin(), rawFieldHandles.end(),
                        typedFieldHandles.begin(), typedFieldHandles.end(),
                        std::inserter(rawOnlyFieldHandles,
                                      rawOnlyFieldHandles.end()));
    const std::set<std::uint32_t> peerAcObjPropHandles{
        0x144FAu, 0x1455Fu, 0x14583u, 0x14598u, 0x145ACu, 0x145EAu,
        0x14621u, 0x1462Fu, 0x14643u, 0x14658u, 0x146B1u, 0x146B4u,
        0x146B7u, 0x146BAu, 0x146E8u, 0x14704u, 0x14731u, 0x1475Eu,
        0x1476Eu, 0x1478Cu, 0x147B6u, 0x147CBu, 0x147E8u, 0x147F6u,
        0x1480Au, 0x1481Eu, 0x14832u, 0x1485Cu, 0x14870u, 0x14884u,
        0x14898u, 0x148ACu, 0x148C1u, 0x148F5u, 0x14925u, 0x14934u,
        0x14948u, 0x14965u, 0x14974u, 0x14988u, 0x1499Cu, 0x149B2u};
    const bool peerRootHandlesAreRawOnly = std::includes(
        rawOnlyFieldHandles.begin(), rawOnlyFieldHandles.end(),
        peerAcObjPropHandles.begin(), peerAcObjPropHandles.end());

    std::map<std::uint32_t, std::size_t> tableFieldReferences;
    std::unordered_map<std::uint32_t, DRW_DwgFramePublication>
        publicationsByHandle;
    std::unordered_set<std::uint32_t> typedFieldHandleSet;
    for (const DRW_Field& field : data.fields)
        typedFieldHandleSet.insert(field.handle);
    for (const DRW_DwgFramePublication& publication : iface.publications)
        publicationsByHandle.emplace(publication.m_handle, publication);
    for (const DRW_Table& table : data.tables) {
        for (const DRW_TableRow& row : table.m_content.m_rows) {
            for (const DRW_TableCell& cell : row.m_cells) {
                for (const DRW_TableCellContent& content : cell.m_contents) {
                    if (content.m_type == 2)
                        ++tableFieldReferences[content.m_handle];
                }
            }
        }
    }
    for (const DRW_TableContentObject& table : data.tableContents) {
        for (const DRW_TableRow& row : table.m_content.m_rows) {
            for (const DRW_TableCell& cell : row.m_cells) {
                for (const DRW_TableCellContent& content : cell.m_contents) {
                    if (content.m_type == 2)
                        ++tableFieldReferences[content.m_handle];
                }
            }
        }
    }

    std::cerr << "AC1021 FIELD profile: total=" << data.fields.size()
              << " rawFieldFrames=" << rawFieldHandles.size()
              << " rawOnlyShells=" << rawOnlyFieldHandles.size()
              << " checksumFields=" << checksumFieldRecords
              << " peerAcObjPropRawOnly="
              << (peerRootHandlesAreRawOnly ? peerAcObjPropHandles.size() : 0u)
              << " typed=" << typedRoots << " AcExpr=" << acExprRoots
              << " AcObjProp=" << acObjPropRoots;
    for (const auto& entry : childValueProfiles)
        for (const auto& profile : entry.second)
            std::cerr << " " << entry.first << "(flags=" << profile.first.first
                      << ",type=" << profile.first.second << ")="
                      << profile.second;
    std::cerr << '\n';
    std::size_t acExprParentLinks = 0u;
    std::size_t acExprListMemberships = 0u;
    std::size_t acExprTableReferences = 0u;
    for (const DRW_Field& field : data.fields) {
        if (field.m_evaluatorId != "AcExpr")
            continue;
        const DRW_Field* typedParent = nullptr;
        for (const DRW_Field& candidate : data.fields) {
            if (candidate.handle == field.parentHandle) {
                typedParent = &candidate;
                break;
            }
        }
        std::cerr << "AcExpr handle=" << field.handle
                  << " owner=" << field.parentHandle
                  << " typedParent=" << (typedParent != nullptr)
                  << " parentListsChild="
                  << (typedParent != nullptr
                      && std::find(typedParent->m_childHandles.begin(),
                                   typedParent->m_childHandles.end(),
                                   field.handle)
                          != typedParent->m_childHandles.end())
                  << " ownerPublication=";
        const auto ownerPublication =
            publicationsByHandle.find(field.parentHandle);
        if (ownerPublication == publicationsByHandle.end()) {
            std::cerr << "missing";
        } else {
            std::cerr << ownerPublication->second.m_recordName << '/'
                      << ownerPublication->second.m_className << ":type="
                      << ownerPublication->second.m_resolvedType
                      << ":carrier=" << static_cast<int>(
                             ownerPublication->second.m_carrier)
                      << ":offset="
                      << ownerPublication->second.m_sourceOffset;
        }
        std::cerr
                  << " fieldListMembers=";
        std::size_t listMemberships = 0u;
        for (const DRW_FieldList& list : data.fieldLists) {
            const std::size_t matches = static_cast<std::size_t>(
                std::count(list.m_fieldHandles.begin(),
                           list.m_fieldHandles.end(), field.handle));
            if (matches != 0u) {
                std::cerr << "[list=" << list.handle
                          << ",owner=" << list.parentHandle
                          << ",slots=" << matches << ']';
                listMemberships += matches;
            }
        }
        if (typedParent != nullptr
            && std::find(typedParent->m_childHandles.begin(),
                         typedParent->m_childHandles.end(), field.handle)
                != typedParent->m_childHandles.end())
            ++acExprParentLinks;
        acExprListMemberships += listMemberships;
        acExprTableReferences += tableFieldReferences[field.handle];
        std::cerr << "(" << listMemberships << ") tableReferences="
                  << tableFieldReferences[field.handle]
                  << " codeBytes=" << field.m_fieldCode.size()
                  << " valueType=" << field.m_value.m_dataType
                  << " valueFlags=" << field.m_value.m_formatFlags
                  << " valueBits=" << field.m_value.m_value.code()
                  << " complete=" << field.hasCompleteDwgPayload()
                  << " children=" << field.m_childHandles.size()
                  << " objectRefs=" << field.m_objectHandles.size() << '\n';
    }
    std::cerr << "FIELDLISTs=" << data.fieldLists.size()
              << " TABLECONTENTs=" << data.tableContents.size()
              << " TABLEs=" << data.tables.size()
              << " AcExprParentLinks=" << acExprParentLinks
              << " AcExprListMemberships=" << acExprListMemberships
              << " AcExprTableReferences=" << acExprTableReferences << '\n';
    const std::size_t listSlots = data.fieldLists.size() == 1u
        ? data.fieldLists.front().m_fieldHandles.size() : 0u;
    std::size_t typedListMembers = 0u;
    for (const DRW_FieldList& list : data.fieldLists) {
        for (const std::uint32_t member : list.m_fieldHandles)
            typedListMembers += typedFieldHandleSet.count(member) != 0u
                ? 1u : 0u;
        const auto publication = publicationsByHandle.find(list.handle);
        std::cerr << "FIELDLIST handle=" << list.handle
                  << " owner=" << list.parentHandle
                  << " slots=" << list.m_fieldHandles.size()
                  << " typedMembers=" << typedListMembers
                  << " publication="
                  << (publication == publicationsByHandle.end()
                      ? "missing" : publication->second.m_recordName)
                  << '\n';
    }
    for (const DRW_Table& table : data.tables) {
        std::cerr << "TABLE handle=" << table.handle
                  << " fields=" << table.m_content.m_fieldHandles.size()
                  << " rows=" << table.m_content.m_rows.size() << '\n';
    }
    if (data.fields.size() != 86u || typedRoots != 15u || acExprRoots != 15u
        || acObjPropRoots != 0u
        || checksumFieldRecords != 71u
        || rawFieldHandles.size() != 142u
        || rawOnlyFieldHandles.size() != 56u
        || data.fieldLists.size() != 1u || listSlots != 142u
        || typedListMembers != 86u || data.tableContents.size() != 0u
        || data.tables.size() != 2u || acExprParentLinks != 15u
        || acExprListMemberships != 15u || acExprTableReferences != 0u
        || peerAcObjPropHandles.size() != 42u
        || !peerRootHandlesAreRawOnly)
        return fail("AC1021 FIELD census differs from the source-bounded flags=2 payload profile");
    return true;
}

bool fieldListMembershipOutput() {
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    };
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    {
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-fieldlist-empty-diagnostic-" + std::to_string(nonce) + ".dxf");
        Cleanup cleanup{output};
        dx_data data;
        dx_iface writer;
        const auto attempt = [&](std::string& message) {
            std::ostringstream diagnostics;
            struct Redirect {
                std::streambuf* previous;
                ~Redirect() { std::cerr.rdbuf(previous); }
            } redirect{std::cerr.rdbuf(diagnostics.rdbuf())};
            const bool result = writer.fileExport(output.string(), DRW::AC1027,
                                                  false, &data, true);
            message = diagnostics.str();
            return result;
        };
        std::string message;
        if (!attempt(message)
            || message.find("FIELDLIST profile is not closed") != std::string::npos)
            return fail("absent FIELD/FIELDLIST graph emitted a closure warning");
        const std::string sentinel = "FIELDLIST diagnostic sentinel\n";
        { std::ofstream file(output, std::ios::binary | std::ios::trunc); file << sentinel; }
        data.fieldLists.emplace_back();
        message.clear();
        if (attempt(message)
            || message.find("FIELD/FIELDLIST") == std::string::npos)
            return fail("unclosed FIELDLIST graph was not refused diagnostically");
        std::ifstream preserved(output, std::ios::binary);
        if (std::string(std::istreambuf_iterator<char>(preserved), {}) != sentinel)
            return fail("unclosed FIELDLIST graph replaced the destination");
        data.fieldLists.clear();
        message.clear();
        if (!attempt(message)
            || message.find("FIELDLIST profile is not closed") != std::string::npos)
            return fail("empty FIELDLIST corrected retry failed or warned");
    }
    for (const bool binary : {false, true}) {
        dx_data data;
        dx_iface writer;
        writer.cData = &data;
        writer.currentBlock = data.mBlock;

        auto *referenceTarget = new DRW_Line();
        referenceTarget->handle = 0x701u;
        referenceTarget->basePoint = DRW_Coord(1.0, 2.0, 3.0);
        referenceTarget->secPoint = DRW_Coord(4.0, 5.0, 6.0);
        data.mBlock->ent.push_back(referenceTarget);

        DRW_Field first;
        first.handle = 0x501u;
        first.m_evaluatorId = "Text";
        first.m_fieldCode = "FIELD_LIST_FIRST";
        first.m_objectHandles = {referenceTarget->handle};
        first.m_value.m_dataType = 4;
        first.m_value.m_value = DRW_Variant(1, UTF8STRING("first-value"));
        writer.addField(first);
        DRW_Field second;
        second.handle = 0x502u;
        second.m_evaluatorId = "Text";
        second.m_fieldCode = "FIELD_LIST_SECOND";
        second.m_value.m_dataType = 64;
        second.m_value.m_handle = referenceTarget->handle;
        second.m_value.m_value.addInt(330, referenceTarget->handle);
        writer.addField(second);
        DRW_Field child;
        child.handle = 0x504u;
        child.parentHandle = first.handle;
        child.m_evaluatorId = "Text";
        child.m_fieldCode = "FIELD_LIST_CHILD";
        child.m_value.m_dataType = 4;
        child.m_value.m_value = DRW_Variant(1, UTF8STRING("child-value"));
        DRW_Field::ChildValue childObjectId;
        childObjectId.m_key = "TARGET_ID";
        childObjectId.m_value.m_dataType = 64;
        childObjectId.m_value.m_handle = referenceTarget->handle;
        childObjectId.m_value.m_value.addInt(330, referenceTarget->handle);
        child.m_childValues.push_back(childObjectId);
        DRW_Field::ChildValue childString;
        childString.m_key = "CHILD_STRING";
        childString.m_value.m_dataType = 4;
        childString.m_value.m_value =
            DRW_Variant(1, UTF8STRING("child-cache"));
        child.m_childValues.push_back(childString);
        DRW_Field::ChildValue childInteger0;
        childInteger0.m_key = "CHILD_INTEGER_0";
        childInteger0.m_value.m_dataType = 0;
        childInteger0.m_value.m_value = DRW_Variant(91, std::int32_t{11});
        child.m_childValues.push_back(childInteger0);
        DRW_Field::ChildValue childInteger;
        childInteger.m_key = "CHILD_INTEGER";
        childInteger.m_value.m_dataType = 1;
        childInteger.m_value.m_value = DRW_Variant(91, std::int32_t{17});
        child.m_childValues.push_back(childInteger);
        DRW_Field::ChildValue childDouble;
        childDouble.m_key = "ACFD_FIELDTEXT_CHECKSUM";
        childDouble.m_value.m_formatFlags = 2;
        childDouble.m_value.m_dataType = 2;
        childDouble.m_value.m_value = DRW_Variant(140, 2.75);
        child.m_childValues.push_back(childDouble);
        const std::vector<std::uint8_t> childBinaryBytes{
            0x12u, 0x34u, 0x56u, 0x78u};
        DRW_Field::ChildValue childBinary;
        childBinary.m_key = "CHILD_BINARY";
        childBinary.m_value.m_dataType = 8;
        childBinary.m_value.m_dataSize = childBinaryBytes.size();
        childBinary.m_value.m_rawData = childBinaryBytes;
        childBinary.m_value.m_value = DRW_Variant(310, childBinaryBytes);
        child.m_childValues.push_back(childBinary);
        DRW_Field::ChildValue childPoint3d;
        childPoint3d.m_key = "CHILD_POINT_3D";
        childPoint3d.m_value.m_dataType = 32;
        childPoint3d.m_value.m_dataSize = 24u;
        childPoint3d.m_value.m_value.addCoord(
            11, DRW_Coord(-1.25, 2.5, 7.75));
        child.m_childValues.push_back(childPoint3d);
        writer.addField(child);
        data.fields.front().m_childHandles.push_back(child.handle);

        DRW_Field mainInteger0;
        mainInteger0.handle = 0x505u;
        mainInteger0.m_evaluatorId = "Text";
        mainInteger0.m_fieldCode = "FIELD_LIST_MAIN_INTEGER_0";
        mainInteger0.m_value.m_dataType = 0;
        mainInteger0.m_value.m_value = DRW_Variant(91, std::int32_t{10});
        writer.addField(mainInteger0);
        DRW_Field mainInteger;
        mainInteger.handle = 0x506u;
        mainInteger.m_evaluatorId = "Text";
        mainInteger.m_fieldCode = "FIELD_LIST_MAIN_INTEGER";
        mainInteger.m_value.m_dataType = 1;
        mainInteger.m_value.m_value = DRW_Variant(91, std::int32_t{20});
        writer.addField(mainInteger);
        DRW_Field mainDouble;
        mainDouble.handle = 0x507u;
        mainDouble.m_evaluatorId = "Text";
        mainDouble.m_fieldCode = "FIELD_LIST_MAIN_DOUBLE";
        mainDouble.m_value.m_dataType = 2;
        mainDouble.m_value.m_value = DRW_Variant(140, 3.75);
        writer.addField(mainDouble);
        const std::vector<std::uint8_t> mainBinaryBytes{0xABu, 0xCDu};
        DRW_Field mainBinary;
        mainBinary.handle = 0x508u;
        mainBinary.m_evaluatorId = "Text";
        mainBinary.m_fieldCode = "FIELD_LIST_MAIN_BINARY";
        mainBinary.m_value.m_dataType = 8;
        mainBinary.m_value.m_dataSize = mainBinaryBytes.size();
        mainBinary.m_value.m_rawData = mainBinaryBytes;
        mainBinary.m_value.m_value = DRW_Variant(310, mainBinaryBytes);
        writer.addField(mainBinary);
        DRW_Field mainPoint2d;
        mainPoint2d.handle = 0x509u;
        mainPoint2d.m_evaluatorId = "Text";
        mainPoint2d.m_fieldCode = "FIELD_LIST_MAIN_POINT_2D";
        mainPoint2d.m_value.m_dataType = 16;
        mainPoint2d.m_value.m_dataSize = 16u;
        mainPoint2d.m_value.m_value.addCoord(
            11, DRW_Coord(2.5, -4.25, 0.0));
        writer.addField(mainPoint2d);
        DRW_Field mainPoint3d;
        mainPoint3d.handle = 0x50Au;
        mainPoint3d.m_evaluatorId = "Text";
        mainPoint3d.m_fieldCode = "FIELD_LIST_MAIN_POINT_3D";
        mainPoint3d.m_value.m_dataType = 32;
        mainPoint3d.m_value.m_dataSize = 24u;
        mainPoint3d.m_value.m_value.addCoord(
            11, DRW_Coord(0.125, -2.75, 5.5));
        writer.addField(mainPoint3d);

        DRW_FieldList fieldList;
        fieldList.handle = 0x503u;
        fieldList.m_unknown = binary ? 1 : 0;
        fieldList.m_fieldHandles = {
            first.handle, second.handle, child.handle, mainInteger0.handle,
            mainInteger.handle, mainDouble.handle, mainBinary.handle,
            mainPoint2d.handle, mainPoint3d.handle};
        writer.addFieldList(fieldList);

        DRW_TableContentObject content;
        content.handle = 0x601u;
        content.m_parseComplete = true;
        content.m_semanticContentComplete = true;
        content.m_content.m_columns.push_back({"", 1.0});
        content.m_content.m_rows.resize(1u);
        DRW_TableCell cell;
        for (const std::uint32_t fieldHandle :
                {first.handle, second.handle, mainInteger0.handle,
                 mainInteger.handle, mainDouble.handle, mainBinary.handle,
                 mainPoint2d.handle, mainPoint3d.handle}) {
            DRW_TableCellContent reference;
            reference.m_type = 2;
            reference.m_handle = fieldHandle;
            cell.m_contents.push_back(reference);
        }
        content.m_content.m_rows.front().m_cells.push_back(cell);
        writer.addTableContent(content);

        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-fieldlist-membership-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        Cleanup cleanup{output};
        const std::string sentinel = "FIELDLIST destination sentinel\n";
        {
            std::ofstream existing(output,
                std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not create FIELDLIST destination sentinel");
        }

        if (data.fieldLists.size() != 1u)
            return fail("authored FIELDLIST callback was not retained");
        data.fieldLists.front().m_fieldHandles = {
            first.handle, second.handle, child.handle, mainInteger0.handle,
            mainInteger.handle, mainDouble.handle, mainBinary.handle,
            mainPoint2d.handle, mainPoint3d.handle};
        const auto sourceChecksumField = std::find_if(
            data.fields.begin(), data.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_CHILD";
            });
        if (sourceChecksumField == data.fields.end())
            return fail("checksum FIELD child was not retained");
        auto sourceChecksum = std::find_if(
            sourceChecksumField->m_childValues.begin(),
            sourceChecksumField->m_childValues.end(),
            [](const DRW_Field::ChildValue& value) {
                return value.m_key == "ACFD_FIELDTEXT_CHECKSUM";
            });
        if (sourceChecksum == sourceChecksumField->m_childValues.end())
            return fail("checksum FIELD child value was not retained");
        DRW_Field& secondField = *std::next(data.fields.begin());
        const auto mainPoint3dRecord = std::find_if(
            data.fields.begin(), data.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_MAIN_POINT_3D";
            });
        if (mainPoint3dRecord == data.fields.end())
            return fail("authored 3D FIELD value was not retained");
        secondField.m_value.m_handle = 0xDEADu;
        secondField.m_value.m_value.addInt(330, 0xDEADu);
        if (writer.fileExport(output.string(), DRW::AC1027, binary,
                              &data, false))
            return fail("FIELD with unresolved CadValue object ID was exported");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel)
                return fail("unresolved FIELD CadValue ID replaced destination");
        }
        secondField.m_value.m_handle = referenceTarget->handle;
        secondField.m_value.m_value.addInt(
            330, referenceTarget->handle);
        if (!writer.fileExport(output.string(), DRW::AC1027, binary,
                               &data, true))
            return fail("corrected FIELD object references did not retry on the same adapter");

        {
            std::ofstream existing(output,
                std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not restore FIELD retry sentinel");
        }
        mainPoint3dRecord->m_value.m_value.setCoordZ(
            std::numeric_limits<double>::infinity());
        if (writer.fileExport(output.string(), DRW::AC1027, binary,
                              &data, false))
            return fail("FIELD with non-finite coordinate was exported");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel)
                return fail("invalid FIELD coordinate replaced destination");
        }
        mainPoint3dRecord->m_value.m_value.setCoordZ(5.5);
        if (!writer.fileExport(output.string(), DRW::AC1027, binary,
                               &data, false))
            return fail("corrected FIELD coordinate did not retry on the same adapter");

        {
            std::ofstream existing(output,
                std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not restore FIELD profile refusal sentinel");
        }
        sourceChecksum->m_key = "UNQUALIFIED_CHECKSUM_PROFILE";
        if (writer.fileExport(output.string(), DRW::AC1027, binary,
                              &data, false))
            return fail("FIELD with flags=2 under an unqualified key was exported");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel)
                return fail("unqualified FIELD flags=2 replaced destination");
        }
        sourceChecksum->m_key = "ACFD_FIELDTEXT_CHECKSUM";
        if (!writer.fileExport(output.string(), DRW::AC1027, binary,
                               &data, false))
            return fail("corrected FIELD flags=2 profile did not retry");

        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false))
            return fail("nested FIELDLIST output did not import");
        if (readback.fields.size() != 9u || readback.fieldLists.size() != 1u
            || readback.tableContents.size() != 1u
            || !readback.hasNamedObjectDictionary)
            return fail("FIELDLIST readback counts: fields="
                + std::to_string(readback.fields.size()) + " lists="
                + std::to_string(readback.fieldLists.size()) + " tables="
                + std::to_string(readback.tableContents.size()) + " nod="
                + std::to_string(readback.hasNamedObjectDictionary));
        const DRW_FieldList& parsedList = readback.fieldLists.front();
        const DRW_TableContentObject& parsedContent =
            readback.tableContents.front();
        if (parsedList.parentHandle != readback.namedObjectDictionary.handle
            || parsedList.m_unknown != (binary ? 1 : 0)
            || parsedList.m_fieldHandles.size() != 9u
            || parsedContent.m_content.m_rows.size() != 1u
            || parsedContent.m_content.m_rows.front().m_cells.size() != 1u
            || parsedContent.m_content.m_rows.front().m_cells.front()
                   .m_contents.size() != 8u)
            return fail("FIELDLIST owner, membership, or TABLECONTENT shape changed");
        const auto parsedFirst = std::find_if(
            readback.fields.begin(), readback.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_FIRST";
            });
        const auto parsedSecond = std::find_if(
            readback.fields.begin(), readback.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_SECOND";
            });
        const auto parsedChild = std::find_if(
            readback.fields.begin(), readback.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_CHILD";
            });
        const auto parsedMainInteger0 = std::find_if(
            readback.fields.begin(), readback.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_MAIN_INTEGER_0";
            });
        const auto parsedMainInteger = std::find_if(
            readback.fields.begin(), readback.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_MAIN_INTEGER";
            });
        const auto parsedMainDouble = std::find_if(
            readback.fields.begin(), readback.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_MAIN_DOUBLE";
            });
        const auto parsedMainBinary = std::find_if(
            readback.fields.begin(), readback.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_MAIN_BINARY";
            });
        const auto parsedMainPoint2d = std::find_if(
            readback.fields.begin(), readback.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_MAIN_POINT_2D";
            });
        const auto parsedMainPoint3d = std::find_if(
            readback.fields.begin(), readback.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_MAIN_POINT_3D";
            });
        if (parsedFirst == readback.fields.end()
            || parsedSecond == readback.fields.end()
            || parsedChild == readback.fields.end())
            return fail("FIELDLIST output lost a FIELD identity");
        if (parsedMainInteger0 == readback.fields.end()
            || parsedMainInteger == readback.fields.end()
            || parsedMainDouble == readback.fields.end()
            || parsedMainBinary == readback.fields.end()
            || parsedMainPoint2d == readback.fields.end()
            || parsedMainPoint3d == readback.fields.end())
            return fail("FIELD output lost a typed main-cache identity");
        const auto rootEntry = std::find_if(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(),
            [&parsedList](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_FIELDLIST"
                    && entry.m_handle == parsedList.handle;
            });
        if (rootEntry == readback.namedObjectDictionary.m_entries.end())
            return fail("FIELDLIST was not reachable from the output NOD");
        for (const DRW_Field& parsedField : readback.fields) {
            if (std::find(parsedList.m_fieldHandles.begin(),
                          parsedList.m_fieldHandles.end(),
                          parsedField.handle)
                    == parsedList.m_fieldHandles.end()
                || (parsedField.m_fieldCode == "FIELD_LIST_CHILD"
                    ? parsedField.parentHandle
                        != parsedFirst->handle
                    : parsedField.parentHandle
                        != readback.namedObjectDictionary.handle)
                || parsedField.m_evaluatorId != "Text")
                return fail("FIELDLIST membership or FIELD owner changed");
        }
        const auto parsedTarget = std::find_if(
            readback.mBlock->ent.begin(), readback.mBlock->ent.end(),
            [](const DRW_Entity *entity) {
                return entity != nullptr && entity->eType == DRW::LINE;
            });
        if (parsedTarget == readback.mBlock->ent.end())
            return fail("FIELD object-reference target was not read back");
        if ((*parsedTarget)->handle == referenceTarget->handle)
            return fail("FIELD output did not exercise entity-handle remapping");
        const auto parsedChildIdValue = std::find_if(
            parsedChild->m_childValues.begin(), parsedChild->m_childValues.end(),
            [](const DRW_Field::ChildValue& value) {
                return value.m_key == "TARGET_ID";
            });
        const auto parsedChildString = std::find_if(
            parsedChild->m_childValues.begin(), parsedChild->m_childValues.end(),
            [](const DRW_Field::ChildValue& value) {
                return value.m_key == "CHILD_STRING";
            });
        const auto parsedChildInteger = std::find_if(
            parsedChild->m_childValues.begin(), parsedChild->m_childValues.end(),
            [](const DRW_Field::ChildValue& value) {
                return value.m_key == "CHILD_INTEGER";
            });
        const auto parsedChildInteger0 = std::find_if(
            parsedChild->m_childValues.begin(), parsedChild->m_childValues.end(),
            [](const DRW_Field::ChildValue& value) {
                return value.m_key == "CHILD_INTEGER_0";
            });
        const auto parsedChildDouble = std::find_if(
            parsedChild->m_childValues.begin(), parsedChild->m_childValues.end(),
            [](const DRW_Field::ChildValue& value) {
                return value.m_key == "ACFD_FIELDTEXT_CHECKSUM";
            });
        const auto parsedChildBinary = std::find_if(
            parsedChild->m_childValues.begin(), parsedChild->m_childValues.end(),
            [](const DRW_Field::ChildValue& value) {
                return value.m_key == "CHILD_BINARY";
            });
        if (parsedFirst->m_value.m_dataType != 4
            || parsedFirst->m_value.m_value.type() != DRW_Variant::STRING
            || parsedFirst->m_value.m_value.c_str() == nullptr
            || std::string(parsedFirst->m_value.m_value.c_str())
                != "first-value"
            || parsedFirst->m_objectHandles
                != std::vector<std::uint32_t>{(*parsedTarget)->handle}
            || parsedSecond->m_value.m_dataType != 64
            || parsedSecond->m_value.m_handle != (*parsedTarget)->handle
            || parsedSecond->m_value.m_value.type() != DRW_Variant::INTEGER
            || parsedSecond->m_value.m_value.i_val()
                != static_cast<std::int32_t>((*parsedTarget)->handle)
            || parsedMainInteger0->m_value.m_dataType != 0
            || parsedMainInteger0->m_value.m_value.type()
                != DRW_Variant::INTEGER
            || parsedMainInteger0->m_value.m_value.code() != 91
            || parsedMainInteger0->m_value.m_value.i_val() != 10
            || parsedMainInteger->m_value.m_dataType != 1
            || parsedMainInteger->m_value.m_value.type()
                != DRW_Variant::INTEGER
            || parsedMainInteger->m_value.m_value.code() != 91
            || parsedMainInteger->m_value.m_value.i_val() != 20
            || parsedMainDouble->m_value.m_dataType != 2
            || parsedMainDouble->m_value.m_value.type()
                != DRW_Variant::DOUBLE
            || parsedMainDouble->m_value.m_value.code() != 140
            || parsedMainDouble->m_value.m_value.d_val() != 3.75
            || parsedMainBinary->m_value.m_dataType != 8
            || parsedMainBinary->m_value.m_dataSize
                != mainBinaryBytes.size()
            || parsedMainBinary->m_value.m_rawData != mainBinaryBytes
            || parsedMainBinary->m_value.m_value.type()
                != DRW_Variant::BINARY
            || parsedMainBinary->m_value.m_value.binary() == nullptr
            || *parsedMainBinary->m_value.m_value.binary()
                != mainBinaryBytes
            || parsedMainPoint2d->m_value.m_dataType != 16
            || parsedMainPoint2d->m_value.m_dataSize != 16u
            || parsedMainPoint2d->m_value.m_value.type() != DRW_Variant::COORD
            || parsedMainPoint2d->m_value.m_value.coord() == nullptr
            || parsedMainPoint2d->m_value.m_value.coord()->x != 2.5
            || parsedMainPoint2d->m_value.m_value.coord()->y != -4.25
            || parsedMainPoint3d->m_value.m_dataType != 32
            || parsedMainPoint3d->m_value.m_dataSize != 24u
            || parsedMainPoint3d->m_value.m_value.type() != DRW_Variant::COORD
            || parsedMainPoint3d->m_value.m_value.coord() == nullptr
            || parsedMainPoint3d->m_value.m_value.coord()->x != 0.125
            || parsedMainPoint3d->m_value.m_value.coord()->y != -2.75
            || parsedMainPoint3d->m_value.m_value.coord()->z != 5.5
            || parsedFirst->m_childHandles
                != std::vector<std::uint32_t>{parsedChild->handle}
            || parsedChild->parentHandle != parsedFirst->handle
            || parsedChild->m_value.m_dataType != 4
            || parsedChild->m_value.m_value.type() != DRW_Variant::STRING
            || parsedChild->m_value.m_value.c_str() == nullptr
            || std::string(parsedChild->m_value.m_value.c_str())
                != "child-value"
            || parsedChild->m_childValues.size() != 7u
            || parsedChildIdValue == parsedChild->m_childValues.end()
            || parsedChildIdValue->m_value.m_dataType != 64
            || parsedChildIdValue->m_value.m_handle
                != (*parsedTarget)->handle
            || parsedChildIdValue->m_value.m_value.type()
                != DRW_Variant::INTEGER
            || parsedChildIdValue->m_value.m_value.i_val()
                != static_cast<std::int32_t>((*parsedTarget)->handle)
            || parsedChildString == parsedChild->m_childValues.end()
            || parsedChildString->m_value.m_dataType != 4
            || parsedChildString->m_value.m_value.type()
                != DRW_Variant::STRING
            || parsedChildString->m_value.m_value.c_str() == nullptr
            || std::string(parsedChildString->m_value.m_value.c_str())
                != "child-cache"
            || parsedChildInteger0 == parsedChild->m_childValues.end()
            || parsedChildInteger0->m_value.m_dataType != 0
            || parsedChildInteger0->m_value.m_value.type()
                != DRW_Variant::INTEGER
            || parsedChildInteger0->m_value.m_value.code() != 91
            || parsedChildInteger0->m_value.m_value.i_val() != 11
            || parsedChildInteger == parsedChild->m_childValues.end()
            || parsedChildInteger->m_value.m_dataType != 1
            || parsedChildInteger->m_value.m_value.type()
                != DRW_Variant::INTEGER
            || parsedChildInteger->m_value.m_value.code() != 91
            || parsedChildInteger->m_value.m_value.i_val() != 17
            || parsedChildDouble == parsedChild->m_childValues.end()
            || parsedChildDouble->m_value.m_dataType != 2
            || parsedChildDouble->m_value.m_formatFlags != 2
            || parsedChildDouble->m_value.m_value.type()
                != DRW_Variant::DOUBLE
            || parsedChildDouble->m_value.m_value.code() != 140
            || parsedChildDouble->m_value.m_value.d_val() != 2.75
            || parsedChildBinary == parsedChild->m_childValues.end()
            || parsedChildBinary->m_value.m_dataType != 8
            || parsedChildBinary->m_value.m_dataSize
                != childBinaryBytes.size()
            || parsedChildBinary->m_value.m_rawData != childBinaryBytes
            || parsedChildBinary->m_value.m_value.type()
                != DRW_Variant::BINARY
            || parsedChildBinary->m_value.m_value.binary() == nullptr
            || *parsedChildBinary->m_value.m_value.binary()
                != childBinaryBytes
            || parsedChild->m_childValues.back().m_key != "CHILD_POINT_3D"
            || parsedChild->m_childValues.back().m_value.m_dataType != 32
            || parsedChild->m_childValues.back().m_value.m_dataSize != 24u
            || parsedChild->m_childValues.back().m_value.m_value.type()
                != DRW_Variant::COORD
            || parsedChild->m_childValues.back().m_value.m_value.coord() == nullptr
            || parsedChild->m_childValues.back().m_value.m_value.coord()->x != -1.25
            || parsedChild->m_childValues.back().m_value.m_value.coord()->y != 2.5
            || parsedChild->m_childValues.back().m_value.m_value.coord()->z != 7.75)
            return fail("FIELD scalar/object values changed on DXF readback");
        for (const DRW_TableCellContent& reference :
                parsedContent.m_content.m_rows.front().m_cells.front().m_contents) {
            if (reference.m_type != 2
                || std::none_of(readback.fields.begin(), readback.fields.end(),
                    [&reference](const DRW_Field& parsedField) {
                        return parsedField.handle == reference.m_handle;
                    }))
                return fail("TABLECONTENT FIELD target did not resolve on readback");
        }

        const std::filesystem::path importedOutput =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-imported-fieldlist-membership-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        Cleanup importedCleanup{importedOutput};
        const std::string importedSentinel =
            "imported FIELDLIST destination sentinel\n";
        {
            std::ofstream existing(importedOutput,
                std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << importedSentinel))
                return fail("could not create imported FIELDLIST sentinel");
        }
        dx_iface importedWriter;
        importedWriter.cData = &readback;
        importedWriter.currentBlock = readback.mBlock;
        const auto preservedImportedDestination = [&]() {
            std::ifstream existing(importedOutput, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(existing),
                               std::istreambuf_iterator<char>());
        };
        const std::string originalFieldCode = readback.fields.front().m_fieldCode;
        readback.fields.front().m_fieldCode = "MUTATED_FIELD_SOURCE_BODY";
        if (importedWriter.fileExport(importedOutput.string(), DRW::AC1027,
                                      binary, &readback, false)
            || preservedImportedDestination() != importedSentinel)
            return fail("imported FIELD typed/source mismatch was emitted");
        readback.fields.front().m_fieldCode = originalFieldCode;

        auto importedParent = std::find_if(
            readback.fields.begin(), readback.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_FIRST";
            });
        if (importedParent == readback.fields.end())
            return fail("imported nested FIELD parent disappeared");
        const std::vector<std::uint32_t> originalChildren =
            importedParent->m_childHandles;
        importedParent->m_childHandles.clear();
        if (importedWriter.fileExport(importedOutput.string(), DRW::AC1027,
                                      binary, &readback, false)
            || preservedImportedDestination() != importedSentinel)
            return fail("imported nested FIELD edge/source mismatch was emitted");
        importedParent->m_childHandles = originalChildren;

        DRW_RawDxfObject& rawList = readback.rawFieldLists.front();
        std::size_t memberGroupIndex = rawList.groups.size();
        bool sawIdSet = false;
        bool sawCount = false;
        for (std::size_t index = 0u; index < rawList.groups.size(); ++index) {
            const DRW_Variant& group = rawList.groups[index];
            if (group.code() == 100 && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr
                && std::string_view(group.c_str()) == "AcDbIdSet") {
                sawIdSet = true;
            } else if (sawIdSet && group.code() == 90) {
                sawCount = true;
            } else if (sawCount && group.code() == 330) {
                memberGroupIndex = index;
                break;
            }
        }
        if (memberGroupIndex == rawList.groups.size())
            return fail("could not locate captured FIELDLIST member");
        const DRW_Variant originalMemberGroup =
            rawList.groups[memberGroupIndex];
        const UTF8STRING originalMemberRawValue = rawList.hasRawValues
            ? rawList.rawValues[memberGroupIndex] : UTF8STRING();
        rawList.groups[memberGroupIndex] =
            DRW_Variant(330, UTF8STRING("DEAD"));
        if (rawList.hasRawValues)
            rawList.rawValues[memberGroupIndex] = "DEAD";
        if (importedWriter.fileExport(importedOutput.string(), DRW::AC1027,
                                      binary, &readback, false)
            || preservedImportedDestination() != importedSentinel)
            return fail("imported FIELDLIST raw/typed membership mismatch was emitted");
        rawList.groups[memberGroupIndex] = originalMemberGroup;
        if (rawList.hasRawValues)
            rawList.rawValues[memberGroupIndex] = originalMemberRawValue;
        if (!importedWriter.fileExport(importedOutput.string(), DRW::AC1027,
                                       binary, &readback, false))
            return fail("corrected imported FIELDLIST did not retry on same adapter");
        dx_data importedReadback;
        dx_iface importedReader;
        if (!importedReader.fileImport(
                importedOutput.string(), &importedReadback, false)
            || importedReadback.fields.size() != 9u
            || importedReadback.fieldLists.size() != 1u
            || importedReadback.tableContents.size() != 1u
            || !importedReadback.hasNamedObjectDictionary)
            return fail("imported FIELDLIST output did not read back");
        const DRW_FieldList& importedList =
            importedReadback.fieldLists.front();
        if (importedList.parentHandle
                != importedReadback.namedObjectDictionary.handle
            || importedList.m_fieldHandles.size() != 9u
            || std::any_of(importedList.m_fieldHandles.begin(),
                           importedList.m_fieldHandles.end(),
                [&importedReadback](std::uint32_t handle) {
                    return std::none_of(importedReadback.fields.begin(),
                        importedReadback.fields.end(),
                        [handle](const DRW_Field& field) {
                            return field.handle == handle;
                        });
                }))
            return fail("imported nested FIELDLIST owner or membership changed on retry");
        importedParent = std::find_if(
            importedReadback.fields.begin(), importedReadback.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_FIRST";
            });
        const auto importedChild = std::find_if(
            importedReadback.fields.begin(), importedReadback.fields.end(),
            [](const DRW_Field& field) {
                return field.m_fieldCode == "FIELD_LIST_CHILD";
            });
        if (importedParent == importedReadback.fields.end()
            || importedChild == importedReadback.fields.end()
            || importedChild->parentHandle != importedParent->handle
            || importedParent->m_childHandles
                != std::vector<std::uint32_t>{importedChild->handle})
            return fail("nested FIELD owner or child edge changed on imported retry");
    }
    return true;
}

void populateAutoCadFieldGraph(dx_data& data) {
    data.importGeneration = 1;
    data.sourceFormat = dx_source_format::DXF;
    data.sourceVersion = DRW::AC1027;
    data.dxfReadOutcome.attempted = true;
    data.dxfReadOutcome.readReturned = true;
    data.dxfReadOutcome.operationSucceeded = true;
    data.dxfReadOutcome.sourceVersion = DRW::AC1027;
    data.fieldCarrierImport.generation = 1;
    data.fieldCarrierImport.sourceFormat = dx_source_format::DXF;
    data.fieldCarrierImport.sourceVersion = DRW::AC1027;
    data.fieldCarrierImport.successful = true;

    DRW_Field rootField;
    rootField.handle = 0x50u;
    rootField.parentHandle = 0x20u;
    rootField.m_childHandles = {0x60u};
    rootField.m_objectHandles = {0x40u};
    rootField.m_value.m_dataType = 64;
    rootField.m_value.m_handle = 0x30u;
    data.fields.push_back(rootField);
    DRW_Field childField;
    childField.handle = 0x60u;
    childField.parentHandle = rootField.handle;
    data.fields.push_back(childField);
    DRW_Field entityField;
    entityField.handle = 0x80u;
    entityField.parentHandle = 0x21u;
    data.fields.push_back(entityField);
    data.fieldCarrierImport.fieldRange = {0u, data.fields.size()};

    DRW_FieldList fieldList;
    fieldList.handle = 0x70u;
    fieldList.parentHandle = 0xCu;
    fieldList.m_fieldHandles = {
        rootField.handle, childField.handle, entityField.handle};
    data.fieldLists.push_back(fieldList);
    data.fieldCarrierImport.fieldListRange = {0u, data.fieldLists.size()};

    data.fieldCarrierTypedRetainedRecords =
        data.fields.size() + data.fieldLists.size();
    data.fieldCarrierTypedItemCount = fieldList.m_fieldHandles.size();
    for (const DRW_Field& field : data.fields) {
        data.fieldCarrierTypedItemCount += field.m_childHandles.size()
            + field.m_objectHandles.size() + field.m_childValues.size();
    }
    data.fieldCarrierTypedRetainedBytes =
        data.fields.size() * sizeof(DRW_Field)
        + data.fieldLists.size() * sizeof(DRW_FieldList);
    data.fieldCarrierImport.typedCallbacks =
        data.fieldCarrierTypedRetainedRecords;
    data.fieldCarrierImport.typedItemCount =
        data.fieldCarrierTypedItemCount;
    data.fieldCarrierImport.typedRetainedBytes =
        data.fieldCarrierTypedRetainedBytes;

    for (const DRW_Field& field : data.fields) {
        DRW_RawDxfObject raw;
        raw.name = "FIELD";
        raw.handle = field.handle;
        raw.parentHandle = field.parentHandle;
        raw.m_version = DRW::AC1027;
        data.rawFields.push_back(raw);
    }
    data.fieldCarrierImport.rawCallbacks = 0u;
    data.rawFieldCarrierRetainedRecords = 0u;
    data.rawFieldCarrierRawGroups = 0u;
    data.rawFieldCarrierRetainedBytes = 0u;
    const auto accountRaw = [&](const std::list<DRW_RawDxfObject>& objects) {
        for (const DRW_RawDxfObject& item : objects) {
            ++data.fieldCarrierImport.rawCallbacks;
            ++data.rawFieldCarrierRetainedRecords;
            data.rawFieldCarrierRetainedBytes += sizeof(DRW_RawDxfObject)
                + item.name.size() + 1u + 2u * sizeof(void*);
        }
    };
    accountRaw(data.rawFields);
    data.fieldCarrierImport.rawFieldRange = {0u, data.rawFields.size()};
    DRW_RawDxfObject rawFieldList;
    rawFieldList.name = "FIELDLIST";
    rawFieldList.handle = fieldList.handle;
    rawFieldList.parentHandle = fieldList.parentHandle;
    rawFieldList.m_version = DRW::AC1027;
    data.rawFieldLists.push_back(rawFieldList);
    accountRaw(data.rawFieldLists);
    data.fieldCarrierImport.rawFieldListRange = {0u, data.rawFieldLists.size()};
    data.fieldCarrierImport.retainedBytes =
        data.rawFieldCarrierRetainedBytes;

    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 0xCu;
    data.namedObjectDictionary.m_entries.push_back(
        {"ACAD_FIELDLIST", fieldList.handle});

    DRW_Dictionary extensionDictionary;
    extensionDictionary.handle = 0x20u;
    extensionDictionary.parentHandle = 0x30u;
    extensionDictionary.m_entries.push_back({"ACAD_FIELD", rootField.handle});
    data.dictionaries.push_back(extensionDictionary);

    DRW_Line* owningEntity = new DRW_Line();
    owningEntity->handle = 0x40u;
    owningEntity->xDictHandle = 0x21u;
    data.mBlock->ent.push_back(owningEntity);
    DRW_Dictionary entityExtensionDictionary;
    entityExtensionDictionary.handle = 0x21u;
    entityExtensionDictionary.parentHandle = owningEntity->handle;
    entityExtensionDictionary.m_entries.push_back(
        {"ACAD_FIELD", entityField.handle});
    data.dictionaries.push_back(entityExtensionDictionary);

    DRW_Table table;
    table.handle = 0x30u;
    table.xDictHandle = extensionDictionary.handle;
    table.m_content.m_fieldHandles = {rootField.handle};
    data.tables.push_back(table);
}

bool validateAutoCadFieldGraph() {
    dx_data data;
    populateAutoCadFieldGraph(data);
    if (!data.hasSingleSuccessfulFieldCarrierImport())
        return fail("complete FIELD graph import receipt was rejected");
    if (!data.hasCompleteAutoCadFieldGraph())
        return fail("complete AutoCAD TABLE/entity FIELD graph was rejected");

    auto expectRejectedAndRestore = [&data](const auto& mutate,
                                             const auto& restore,
                                             const char* message) {
        mutate();
        const bool rejected = !data.hasCompleteAutoCadFieldGraph();
        restore();
        if (!rejected || !data.hasCompleteAutoCadFieldGraph())
            return fail(message);
        return true;
    };
    if (!expectRejectedAndRestore(
            [&data]() { data.namedObjectDictionary.m_entries.front().m_handle = 0x71u; },
            [&data]() { data.namedObjectDictionary.m_entries.front().m_handle = 0x70u; },
            "NOD ACAD_FIELDLIST root mismatch was not rejected")
        || !expectRejectedAndRestore(
            [&data]() { data.fieldLists.front().m_fieldHandles.pop_back(); },
            [&data]() { data.fieldLists.front().m_fieldHandles.push_back(0x80u); },
            "FIELDLIST membership omission was not rejected")
        || !expectRejectedAndRestore(
            [&data]() { std::next(data.fields.begin())->parentHandle = 0x99u; },
            [&data]() { std::next(data.fields.begin())->parentHandle = 0x50u; },
            "nested FIELD owner mismatch was not rejected")
        || !expectRejectedAndRestore(
            [&data]() { data.dictionaries.front().parentHandle = 0x31u; },
            [&data]() { data.dictionaries.front().parentHandle = 0x30u; },
            "TABLE extension-dictionary owner mismatch was not rejected")
        || !expectRejectedAndRestore(
            [&data]() { data.dictionaries.front().m_entries.clear(); },
            [&data]() { data.dictionaries.front().m_entries.push_back(
                {"ACAD_FIELD", 0x50u}); },
            "extension dictionary missing its FIELD target was not rejected")
        || !expectRejectedAndRestore(
            [&data]() { data.tables.front().m_content.m_fieldHandles.front() = 0x99u; },
            [&data]() { data.tables.front().m_content.m_fieldHandles.front() = 0x50u; },
            "unresolved TABLE group-344 target was not rejected")
        || !expectRejectedAndRestore(
            [&data]() { data.fields.front().m_objectHandles.front() = 0x99u; },
            [&data]() { data.fields.front().m_objectHandles.front() = 0x40u; },
            "unresolved FIELD object-pointer edge was not rejected")
        || !expectRejectedAndRestore(
            [&data]() { data.fields.front().m_value.m_handle = 0x99u; },
            [&data]() { data.fields.front().m_value.m_handle = 0x30u; },
            "unresolved FIELD CadValue object-id edge was not rejected")
        || !expectRejectedAndRestore(
            [&data]() { data.fields.back().m_childHandles.push_back(0x99u); },
            [&data]() { data.fields.back().m_childHandles.clear(); },
            "unresolved nested FIELD child was not rejected"))
        return false;
    return true;
}

bool rejectIncompleteAutoCadFieldGraph() {
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    };
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::array<const char*, 4> cases{{
        "complete-but-unqualified", "wrong-owner", "missing-target",
        "root-alias"}};
    for (const bool binary : {false, true}) {
        for (std::size_t index = 0; index < cases.size(); ++index) {
            dx_data data;
            populateAutoCadFieldGraph(data);
            if (!data.hasCompleteAutoCadFieldGraph())
                return fail("generated baseline FIELD graph is incomplete");
            if (index == 1u)
                data.dictionaries.front().parentHandle = 0x31u;
            else if (index == 2u)
                data.dictionaries.front().m_entries.clear();
            else if (index == 3u)
                data.namedObjectDictionary.m_entries.push_back(
                    {"ACAD_FIELDLIST_ALIAS", data.fieldLists.front().handle});
            const bool graphComplete = data.hasCompleteAutoCadFieldGraph();
            if ((index == 0u && !graphComplete)
                || (index != 0u && graphComplete))
                return fail(std::string("FIELD graph closure expectation failed for ")
                    + cases[index] + " closure");

            dx_iface iface;
            iface.cData = &data;
            iface.currentBlock = data.mBlock;
            const std::filesystem::path output =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-field-graph-export-reject-"
                   + std::to_string(nonce) + "-" + cases[index]
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            Cleanup cleanup{output};
            if (std::filesystem::exists(output))
                return fail("FIELD graph refusal destination unexpectedly exists");
            const std::string sentinel = "existing destination must survive\n";
            {
                std::ofstream existing(output, std::ios::binary | std::ios::trunc);
                if (!existing)
                    return fail("could not create FIELD graph destination sentinel");
                existing.write(sentinel.data(),
                    static_cast<std::streamsize>(sentinel.size()));
                if (!existing)
                    return fail("could not write FIELD graph destination sentinel");
            }
            if (iface.fileExport(output.string(), DRW::AC1027, binary,
                                 &data, false))
                return fail(std::string("writer accepted FIELD graph case: ")
                    + cases[index]);
            std::ifstream preserved(output, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>(preserved),
                std::istreambuf_iterator<char>()};
            if (contents != sentinel)
                return fail(std::string("FIELD graph ") + cases[index]
                    + " refusal replaced the existing destination");
        }
    }
    return true;
}

bool retainDataLinkCallbackAndFailClosed() {
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    };

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    for (const bool binary : {false, true}) {
        dx_data data;
        dx_iface iface;
        iface.cData = &data;
        std::string drawing =
            "0\nSECTION\n2\nOBJECTS\n"
            "0\nDATALINK\n5\nA710\n330\nC\n"
            "100\nAcDbObject\n100\nAcDbDataLink\n"
            "1\nExcel\n300\ngenerated DATALINK callback\n"
            "302\nsource-authored-control.xlsx\n94\n1\n"
            "305\nCUSTOMDATA\n330\nA711\n"
            "304\nDATALINK_CUSTOM_SENTINEL\n309\nDATAMAP_END\n"
            "0\nENDSEC\n0\nEOF\n";
        dxfRW reader("generated-datalink-adapter-control");
        if (!reader.readAscii(&iface, true, drawing)) {
            return fail("could not parse generated DATALINK callback control; error="
                + std::to_string(static_cast<int>(reader.getError())));
        }
        if (data.dataLinks.size() != 1u
            || data.dataLinks.front().handle != 0xA710u
            || data.dataLinks.front().parentHandle != 0xCu
            || data.dataLinks.front().m_dataAdapter != "Excel"
            || data.dataLinks.front().m_description
                != "generated DATALINK callback"
            || data.dataLinks.front().m_connectionString
                != "source-authored-control.xlsx"
            || data.dataLinks.front().m_customDataCount != 1
            || data.dataLinks.front().m_customData.size() != 1u
            || data.dataLinks.front().m_customData.front().m_targetHandle
                != 0xA711u
            || data.dataLinks.front().m_customData.front().m_text
                != "DATALINK_CUSTOM_SENTINEL")
            return fail("DATALINK parse-to-adapter callback lost owned fields");

        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-datalink-fail-closed-"
               + std::to_string(nonce) + (binary ? "-binary.dxf" : "-ascii.dxf"));
        OutputCleanup cleanup{output};
        const std::string sentinel = "existing destination must survive\n";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create DATALINK destination sentinel");
        }
        if (iface.fileExport(output.string(), DRW::AC1027, binary, &data,
                             false))
            return fail("DATALINK export passed without a qualified object graph");
        {
            std::ifstream preservedInput(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(preservedInput),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel)
                return fail("DATALINK refusal replaced the existing destination");
        }

        // A rejected attempt must not poison the reusable adapter or leave
        // preflight state behind once the unsupported object is removed.
        data.dataLinks.clear();
        if (!iface.fileExport(output.string(), DRW::AC1027, binary, &data,
                              false))
            return fail("adapter could not retry after DATALINK refusal");
    }
    return true;
}

bool dataLinkTypedCaptureLimitsFailClosed() {
    DRW_DataLink source;
    source.name = "generated-datalink";
    source.m_dataAdapter = "Excel";
    source.m_description = "generated description";
    source.m_tooltip = "generated tooltip";
    source.m_connectionString = "generated-source.xlsx";
    source.m_updateStatus = "generated status";
    source.m_customDataCount = 1;
    source.m_customData.push_back(
        {0xA711u, "generated custom-data payload"});

    std::size_t expectedBytes = sizeof(DRW_DataLink)
        + source.name.size() + 1u
        + source.m_dataAdapter.size() + 1u
        + source.m_description.size() + 1u
        + source.m_tooltip.size() + 1u
        + source.m_connectionString.size() + 1u
        + source.m_updateStatus.size() + 1u
        + source.m_customData.size() * sizeof(DRW_DataLinkCustomData);
    for (const DRW_DataLinkCustomData& customData : source.m_customData)
        expectedBytes += customData.m_text.size() + 1u;

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addDataLink(source);
    if (captured.dataLinkCaptureFailed
        || captured.dataLinks.size() != 1u
        || captured.dataLinkRetainedRecords != 1u
        || captured.dataLinkRetainedItems != 1u
        || captured.dataLinkRetainedBytes != expectedBytes)
        return fail("typed DATALINK callback copy was not bounded and accounted");

    source.m_description = "mutated source";
    source.m_customData.front().m_text = "mutated custom data";
    if (captured.dataLinks.front().m_description != "generated description"
        || captured.dataLinks.front().m_customData.front().m_text
            != "generated custom-data payload")
        return fail("typed DATALINK callback did not retain a deep copy");

    const auto rejected = [&source](const std::string& label,
                             std::size_t retainedRecords,
                             std::size_t retainedItems,
                             std::size_t retainedBytes) {
        dx_data data;
        data.dataLinkRetainedRecords = retainedRecords;
        data.dataLinkRetainedItems = retainedItems;
        data.dataLinkRetainedBytes = retainedBytes;
        dx_iface iface;
        iface.cData = &data;
        iface.addDataLink(source);
        iface.addDataLink(source);
        if (!data.dataLinkCaptureFailed || !data.dataLinks.empty()
            || data.dataLinkRetainedRecords != retainedRecords
            || data.dataLinkRetainedItems != retainedItems
            || data.dataLinkRetainedBytes != retainedBytes)
            return fail("typed DATALINK " + label
                        + " limit did not refuse copy and remain sticky");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-datalink-typed-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        struct OutputCleanup {
            std::filesystem::path path;
            ~OutputCleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{output};
        const std::string sentinel = "existing destination must survive\n";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create typed DATALINK destination sentinel");
        }

        std::ostringstream diagnostics;
        std::streambuf* oldCerr = std::cerr.rdbuf(diagnostics.rdbuf());
        const bool exported = iface.fileExport(
            output.string(), DRW::AC1027, false, &data, true);
        std::cerr.rdbuf(oldCerr);
        if (exported
            || diagnostics.str().find(
                "DATALINK callback capture incomplete or over budget")
                == std::string::npos)
            return fail("DATALINK capture failure did not stop at export preflight");
        std::ifstream preservedInput(output, std::ios::binary);
        const std::string preserved{
            std::istreambuf_iterator<char>(preservedInput),
            std::istreambuf_iterator<char>()};
        if (preserved != sentinel)
            return fail("DATALINK capture refusal replaced the destination");
        return true;
    };

    return rejected("records", 100000u, 0u, 0u)
        && rejected("items", 0u, 1000000u, 0u)
        && rejected("bytes", 0u, 0u, DRW::kMaxDxfBinaryPayloadBytes);
}

bool xRecordTypedCaptureLimitsFailClosed() {
    constexpr std::size_t kMaxRecords = 100000u;
    constexpr std::size_t kMaxItems = 1000000u;
    constexpr std::size_t kMaxBytes = DRW::kMaxDxfBinaryPayloadBytes;
    DRW_XRecord source;
    source.name = "generated-xrecord";
    source.reactorHandles.push_back(0xA772u);
    source.m_values.emplace_back(1, std::string("generated\0text payload", 22));
    DRW_DwgCmColor capturedColor;
    capturedColor.colorName = std::string("color\0suffix", 12);
    capturedColor.bookName = "book";
    source.m_values.front().setDwgCmColor(capturedColor);
    source.m_handleValues.emplace_back(330, 0xA773u);
    source.m_dataEntries.emplace_back(310,
        std::vector<std::uint8_t>{0x13u, 0x37u, 0xA5u});
    source.m_rawData = {0x08u, 0x09u, 0x0Au};

    const std::size_t expectedItems = source.m_values.size()
        + source.m_handleValues.size() + source.m_dataEntries.size();
    const std::size_t expectedBytes = sizeof(DRW_XRecord)
        + source.name.size() + 1u
        + source.reactorHandles.size() * sizeof(std::uint32_t)
        + source.m_values.size() * sizeof(DRW_Variant)
        + source.m_handleValues.size()
            * sizeof(std::pair<int, std::uint32_t>)
        + source.m_dataEntries.size() * sizeof(DRW_Variant)
        + source.m_values.front().content.s->size() + 2u
        + sizeof(DRW_DwgCmColor) + 2u * sizeof(void*)
        + capturedColor.colorName.size() + 1u + capturedColor.bookName.size() + 1u
        + source.m_dataEntries.front().binary()->size() + 2u
        + source.m_rawData.size()
        + 2u * sizeof(void*);

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addXRecord(source);
    if (captured.xRecordCaptureFailed || captured.xRecords.size() != 1u
        || captured.xRecordRetainedRecords != 1u
        || captured.xRecordRetainedItems != expectedItems
        || captured.xRecordRetainedBytes != expectedBytes)
        return fail("typed XRECORD callback copy was not bounded and accounted");

    DRW_XRecord mutated = source;
    mutated.name = "mutated source";
    mutated.m_values.front().addString(1, "mutated text");
    mutated.m_dataEntries.front().addBinary(
        310, std::vector<std::uint8_t>{0xFFu});
    if (captured.xRecords.front().name != "generated-xrecord"
        || *captured.xRecords.front().m_values.front().content.s
            != std::string("generated\0text payload", 22)
        || captured.xRecords.front().m_values.front().dwgCmColorValue() == nullptr
        || captured.xRecords.front().m_values.front().dwgCmColorValue()->colorName
            != std::string("color\0suffix", 12)
        || captured.xRecords.front().m_dataEntries.front().binary()->size()
            != 3u)
        return fail("typed XRECORD callback did not retain an owned copy");

    const auto rejected = [&source](const std::string& label,
            std::size_t retainedRecords, std::size_t retainedItems,
            std::size_t retainedBytes) {
        dx_data data;
        data.xRecordRetainedRecords = retainedRecords;
        data.xRecordRetainedItems = retainedItems;
        data.xRecordRetainedBytes = retainedBytes;
        dx_iface iface;
        iface.cData = &data;
        iface.addXRecord(source);
        iface.addXRecord(source);
        if (!data.xRecordCaptureFailed || !data.xRecords.empty()
            || data.xRecordRetainedRecords != retainedRecords
            || data.xRecordRetainedItems != retainedItems
            || data.xRecordRetainedBytes != retainedBytes)
            return fail("typed XRECORD " + label
                        + " limit did not refuse copy and remain sticky");
        return true;
    };
    if (!rejected("records", kMaxRecords, 0u, 0u)
        || !rejected("items", 0u, kMaxItems, 0u)
        || !rejected("bytes", 0u, 0u, kMaxBytes))
        return false;

    dx_data exact;
    exact.xRecordRetainedRecords = kMaxRecords - 1u;
    exact.xRecordRetainedItems = kMaxItems - expectedItems;
    exact.xRecordRetainedBytes = kMaxBytes - expectedBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addXRecord(source);
    if (exact.xRecordCaptureFailed
        || exact.xRecordRetainedRecords != kMaxRecords
        || exact.xRecordRetainedItems != kMaxItems
        || exact.xRecordRetainedBytes != kMaxBytes
        || exact.xRecords.size() != 1u)
        return fail("typed XRECORD exact aggregate limits were not admitted");

    dx_data overBytes;
    overBytes.xRecordRetainedBytes = kMaxBytes - expectedBytes + 1u;
    dx_iface overBytesIface;
    overBytesIface.cData = &overBytes;
    overBytesIface.addXRecord(source);
    if (!overBytes.xRecordCaptureFailed || !overBytes.xRecords.empty())
        return fail("typed XRECORD byte overrun was not rejected");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-xrecord-typed-limit-" + std::to_string(nonce) + ".dxf");
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{output};
    const std::string sentinel = "existing destination must survive\n";
    {
        std::ofstream existing(output, std::ios::binary | std::ios::trunc);
        existing << sentinel;
        if (!existing)
            return fail("could not create typed XRECORD destination sentinel");
    }
    std::ostringstream diagnostics;
    struct CerrRestore {
        std::streambuf* previous;
        explicit CerrRestore(std::streambuf* replacement)
            : previous(std::cerr.rdbuf(replacement)) {}
        ~CerrRestore() { std::cerr.rdbuf(previous); }
    } cerrRestore(diagnostics.rdbuf());
    if (overBytesIface.fileExport(output.string(), DRW::AC1027, false,
                                  &overBytes, true)
        || diagnostics.str().find(
            "XRECORD callback capture incomplete or over budget")
            == std::string::npos)
        return fail("typed XRECORD refusal did not stop at export preflight");
    std::ifstream preservedInput(output, std::ios::binary);
    const std::string preserved{
        std::istreambuf_iterator<char>(preservedInput),
        std::istreambuf_iterator<char>()};
    if (preserved != sentinel)
        return fail("typed XRECORD capture refusal replaced the destination");
    return true;
}

bool materialTypedCaptureLimitsFailClosed() {
    constexpr std::size_t kMaxRecords = 100000u;
    constexpr std::size_t kMaxBytes = DRW::kMaxDxfBinaryPayloadBytes;
    DRW_Material source;
    source.name = "generated-material";
    source.m_name = "generated material name";
    source.m_description = "generated material description";
    source.m_diffuseMapFileName="diffuse.png";source.m_specularMapFileName="specular.png";
    source.m_reflectionMapFileName="reflection.png";source.m_opacityMapFileName="opacity.png";
    source.m_bumpMapFileName="bump.png";source.m_refractionMapFileName="refraction.png";source.m_normalMapFileName="normal.png";
    source.reactorHandles.push_back(0xA774u);
    if (!source.setDwgRawData({0x13u, 0x37u, 0xA5u}, 24u,
                              DRW::AC1027))
        return fail("could not prepare generated MATERIAL payload");
    const std::size_t expectedBytes = sizeof(DRW_Material)
        + source.name.size() + 1u
        + source.reactorHandles.size() * sizeof(std::uint32_t)
        + source.m_name.size() + 1u
        + source.m_description.size() + 1u
        + source.m_diffuseMapFileName.size()+source.m_specularMapFileName.size()+source.m_reflectionMapFileName.size()
        + source.m_opacityMapFileName.size()+source.m_bumpMapFileName.size()+source.m_refractionMapFileName.size()+source.m_normalMapFileName.size()+7u
        + source.dwgRawData().size()
        + 2u * sizeof(void*);

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addMaterial(source);
    if (captured.materialCaptureFailed || captured.materials.size() != 1u
        || captured.materialRetainedRecords != 1u
        || captured.materialRetainedBytes != expectedBytes)
        return fail("typed MATERIAL callback copy was not bounded and accounted");

    DRW_Material mutated = source;
    mutated.m_description = "mutated description";
    if (!mutated.setDwgRawData({0xFFu}, 8u, DRW::AC1027)
        || captured.materials.front().m_description
            != "generated material description"
        || captured.materials.front().dwgRawData().size() != 3u)
        return fail("typed MATERIAL callback did not retain an owned copy");

    dx_data exact;
    exact.materialRetainedRecords = kMaxRecords - 1u;
    exact.materialRetainedBytes = kMaxBytes - expectedBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addMaterial(source);
    if (exact.materialCaptureFailed
        || exact.materialRetainedRecords != kMaxRecords
        || exact.materialRetainedBytes != kMaxBytes
        || exact.materials.size() != 1u)
        return fail("typed MATERIAL exact aggregate limits were not admitted");

    const auto rejected = [&source](std::size_t retainedRecords,
                                    std::size_t retainedBytes) {
        dx_data data;
        data.materialRetainedRecords = retainedRecords;
        data.materialRetainedBytes = retainedBytes;
        dx_iface iface;
        iface.cData = &data;
        iface.addMaterial(source);
        iface.addMaterial(source);
        if (!data.materialCaptureFailed || !data.materials.empty()
            || data.materialRetainedRecords != retainedRecords
            || data.materialRetainedBytes != retainedBytes)
            return fail("typed MATERIAL aggregate limit did not refuse copy and remain sticky");
        return true;
    };
    if (!rejected(kMaxRecords, 0u)
        || !rejected(0u, kMaxBytes - expectedBytes + 1u))
        return false;

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-material-typed-limit-" + std::to_string(nonce) + ".dxf");
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{output};
    const std::string sentinel = "existing destination must survive\n";
    {
        std::ofstream existing(output, std::ios::binary | std::ios::trunc);
        existing << sentinel;
        if (!existing)
            return fail("could not create typed MATERIAL destination sentinel");
    }
    dx_data overBytes;
    overBytes.materialRetainedBytes = kMaxBytes - expectedBytes + 1u;
    dx_iface overBytesIface;
    overBytesIface.cData = &overBytes;
    overBytesIface.addMaterial(source);
    std::ostringstream diagnostics;
    struct CerrRestore {
        std::streambuf* previous;
        explicit CerrRestore(std::streambuf* replacement)
            : previous(std::cerr.rdbuf(replacement)) {}
        ~CerrRestore() { std::cerr.rdbuf(previous); }
    } cerrRestore(diagnostics.rdbuf());
    if (!overBytes.materialCaptureFailed
        || overBytesIface.fileExport(output.string(), DRW::AC1027, false,
                                     &overBytes, true)
        || diagnostics.str().find(
            "MATERIAL typed callback capture incomplete or over budget")
            == std::string::npos)
        return fail("typed MATERIAL refusal did not stop at export preflight");
    std::ifstream preservedInput(output, std::ios::binary);
    const std::string preserved{
        std::istreambuf_iterator<char>(preservedInput),
        std::istreambuf_iterator<char>()};
    if (preserved != sentinel)
        return fail("typed MATERIAL capture refusal replaced the destination");
    return true;
}

bool backgroundSunTypedCaptureLimitsFailClosed() {
    constexpr std::size_t kMaxRecords = 100000u;
    constexpr std::size_t kMaxBytes = DRW::kMaxDxfBinaryPayloadBytes;
    DRW_Background background;
    background.name = "generated-background";
    background.m_fileName = "generated-background-image.png";
    background.m_iblName = "generated-ibl";
    background.reactorHandles.push_back(0xA775u);
    DRW_Sun sun;
    sun.name = "generated-sun";
    sun.handle = 0xA776u;
    const std::size_t backgroundBytes = sizeof(DRW_Background)
        + background.name.size() + 1u
        + background.reactorHandles.size() * sizeof(std::uint32_t)
        + background.m_fileName.size() + 1u
        + background.m_iblName.size() + 1u
        + 2u * sizeof(void*);
    const std::size_t sunBytes = sizeof(DRW_Sun) + sun.name.size() + 1u
        + 2u * sizeof(void*);
    const std::size_t expectedBytes = backgroundBytes + sunBytes;

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addBackground(background);
    captureIface.addSun(sun);
    if (captured.backgroundSunTypedCaptureFailed
        || captured.backgrounds.size() != 1u || captured.suns.size() != 1u
        || captured.backgroundSunTypedRetainedRecords != 2u
        || captured.backgroundSunTypedRetainedBytes != expectedBytes)
        return fail("typed BACKGROUND/SUN callbacks were not bounded and accounted");

    dx_data exact;
    exact.backgroundSunTypedRetainedRecords = kMaxRecords - 2u;
    exact.backgroundSunTypedRetainedBytes = kMaxBytes - expectedBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addBackground(background);
    exactIface.addSun(sun);
    if (exact.backgroundSunTypedCaptureFailed
        || exact.backgroundSunTypedRetainedRecords != kMaxRecords
        || exact.backgroundSunTypedRetainedBytes != kMaxBytes
        || exact.backgrounds.size() != 1u || exact.suns.size() != 1u)
        return fail("typed BACKGROUND/SUN exact aggregate limits were not admitted");

    dx_data overRecords;
    overRecords.backgroundSunTypedRetainedRecords = kMaxRecords - 1u;
    dx_iface overRecordsIface;
    overRecordsIface.cData = &overRecords;
    overRecordsIface.addBackground(background);
    overRecordsIface.addSun(sun);
    if (!overRecords.backgroundSunTypedCaptureFailed
        || overRecords.backgroundSunTypedRetainedRecords != kMaxRecords
        || overRecords.backgrounds.size() != 1u || !overRecords.suns.empty())
        return fail("typed BACKGROUND/SUN record limit was not sticky and bounded");

    dx_data overBytes;
    overBytes.backgroundSunTypedRetainedBytes =
        kMaxBytes - backgroundBytes + 1u;
    dx_iface overBytesIface;
    overBytesIface.cData = &overBytes;
    overBytesIface.addBackground(background);
    if (!overBytes.backgroundSunTypedCaptureFailed
        || !overBytes.backgrounds.empty())
        return fail("typed BACKGROUND/SUN byte overrun was not rejected");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-background-sun-typed-limit-"
           + std::to_string(nonce) + ".dxf");
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{output};
    const std::string sentinel = "existing destination must survive\n";
    {
        std::ofstream existing(output, std::ios::binary | std::ios::trunc);
        existing << sentinel;
        if (!existing)
            return fail("could not create typed BACKGROUND/SUN destination sentinel");
    }
    std::ostringstream diagnostics;
    struct CerrRestore {
        std::streambuf* previous;
        explicit CerrRestore(std::streambuf* replacement)
            : previous(std::cerr.rdbuf(replacement)) {}
        ~CerrRestore() { std::cerr.rdbuf(previous); }
    } cerrRestore(diagnostics.rdbuf());
    if (overBytesIface.fileExport(output.string(), DRW::AC1027, false,
                                  &overBytes, true)
        || diagnostics.str().find(
            "BACKGROUND/SUN typed callback capture incomplete or over budget")
            == std::string::npos)
        return fail("typed BACKGROUND/SUN refusal did not stop at export preflight");
    std::ifstream preservedInput(output, std::ios::binary);
    const std::string preserved{
        std::istreambuf_iterator<char>(preservedInput),
        std::istreambuf_iterator<char>()};
    if (preserved != sentinel)
        return fail("typed BACKGROUND/SUN capture refusal replaced the destination");
    background.m_fileName = "mutated.png";
    sun.name = "mutated-sun";
    if (captured.backgrounds.front().m_fileName
            != "generated-background-image.png"
        || captured.suns.front().name != "generated-sun")
        return fail("typed BACKGROUND/SUN callbacks did not retain owned copies");
    return true;
}
}
