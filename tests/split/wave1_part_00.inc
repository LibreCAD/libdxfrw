#line 1 "tests/wave1_tests.cpp"
#include <cstdint>
#include <chrono>
#include <array>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <initializer_list>
#include <functional>
#include <filesystem>
#include <fstream>
#include <cmath>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <streambuf>
#include <vector>

#include "drw_base.h"
#include "drw_header.h"
#include "handle_allocator.h"
#define private public
#include "libdxfrw.h"
#include "dx_iface.h"
#undef private
#include "intern/drw_textcodec.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgwriter15.h"
#include "intern/dxfcode.h"
#include "intern/dwgreaderR11.h"
#include "intern/dwgutil.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "dx_standard_output.h"
#include "intern/rscodec.h"

// Link the production adapter: inherited publication callbacks and the
// write/short-append probes require its actual implementation.

// Keep access to the protected header codec limited to this test translation
// unit. The production API remains unchanged.
class DwgHandseedTestAccess {
public:
    static bool encode(DRW_Header& header, DRW::Version version,
                       dwgBufferW* data, dwgBufferW* handles) {
        return header.encodeDwg(version, data, handles);
    }
};

namespace {

struct TestContext {
    int failures {0};

    void expect(bool condition, const char* label) {
        if (!condition) {
            ++failures;
            std::cerr << "FAIL: " << label << '\n';
        }
    }
};

std::vector<std::string> numericWireProjection(
    const std::string& bytes, bool binary, bool& ended,
    DxfClassifierProfile profile);

class RejectingStreambuf final : public std::streambuf {
public:
    std::size_t acceptedBytes() const { return 0; }

protected:
    std::streamsize xsputn(const char*, std::streamsize) override { return 0; }

    int_type overflow(int_type) override { return traits_type::eof(); }
};

class ProfileProbeInterface final : public dx_iface {
public:
    ProfileProbeInterface() {
        cData = &storage;
        currentBlock = storage.mBlock;
    }

    void addRawDxfObject(const DRW_RawDxfObject& data) override {
        objects.push_back(data);
    }

    void addRawDxfSection(const DRW_RawDxfSection& data) override {
        sections.push_back(data);
    }

    void addRawDxfEntity(const DRW_RawDxfObject& data) override {
        entities.push_back(data);
    }

    dx_data storage;
    std::vector<DRW_RawDxfObject> objects;
    std::vector<DRW_RawDxfSection> sections;
    std::vector<DRW_RawDxfObject> entities;
};

std::vector<std::uint8_t> literalRunHeader(std::uint32_t count) {
    std::vector<std::uint8_t> result;
    std::uint32_t remainder = count - 3u - 0x0Fu;
    result.push_back(0x00);
    while (remainder > 0xFFu) {
        result.push_back(0x00);
        remainder -= 0xFFu;
    }
    result.push_back(static_cast<std::uint8_t>(remainder));
    return result;
}

void testBufferRoundTrip(TestContext& t) {
    dwgBufferW writer;
    writer.putBoolBit(true);
    writer.putBit(0);
    writer.put2Bits(2);
    writer.put3Bits(5);
    writer.putBitShort(0x1234);
    writer.putSBitShort(-42);
    writer.putBitLong(-123456);
    writer.alignToByte();
    const std::size_t rawStart = writer.size();
    writer.putRawChar8(0xA5);
    writer.putRawShort16(0xBEEF);
    writer.putRawLong32(0x12345678u);
    writer.putRawLong64(0x0123456789ABCDEFULL);
    writer.putRawDouble(3.5);
    dwgHandle expected;
    expected.code = 4;
    expected.ref = 0x1234;
    writer.putHandle(expected);

    auto bytes = writer.data();
    dwgBuffer reader(bytes.data(), bytes.size());
    t.expect(reader.getBoolBit(), "buffer bool bit");
    t.expect(reader.getBit() == 0, "buffer bit");
    t.expect(reader.get2Bits() == 2, "buffer two bits");
    t.expect(reader.get3Bits() == 5, "buffer three bits");
    t.expect(reader.getBitShort() == 0x1234, "buffer bit short");
    t.expect(reader.getSBitShort() == -42, "buffer signed bit short");
    t.expect(reader.getBitLong() == -123456, "buffer bit long");
    reader.setPosition(rawStart);
    t.expect(reader.getRawChar8() == 0xA5, "buffer raw char");
    t.expect(reader.getRawShort16() == 0xBEEF, "buffer raw short");
    t.expect(reader.getRawLong32() == 0x12345678u, "buffer raw long");
    t.expect(reader.getRawLong64() == 0x0123456789ABCDEFULL,
             "buffer raw long long");
    t.expect(reader.getRawDouble() == 3.5, "buffer raw double");
    const dwgHandle actual = reader.getHandle();
    t.expect(actual.code == 4 && actual.ref == 0x1234 && actual.size == 2,
             "buffer handle");
    t.expect(reader.isGood(), "buffer round trip remains good");
}

void testTextAndPreR13(TestContext& t) {
    t.expect(dxfValueKindForCode(79) == DxfValueKind::I16
                 && dxfValueKindForCode(80) == DxfValueKind::Unknown
                 && dxfValueKindForCode(89) == DxfValueKind::Unknown
                 && dxfValueKindForCode(90) == DxfValueKind::I32,
             "DXF undocumented 80-89 span is unknown between assigned integer ranges");
    t.expect(dxfValueKindForCode(260) == DxfValueKind::Unknown
                 && dxfValueKindForCode(269) == DxfValueKind::Unknown,
             "DXF undocumented 260-269 span remains unclassified");
    t.expect(dxfValueKindForCode(482) == DxfValueKind::Unknown
                 && dxfValueKindForCode(998) == DxfValueKind::Unknown,
             "DXF unassigned 482-998 span is unknown");
    t.expect(dxfValueKindForCode(999) == DxfValueKind::Str
                 && dxfValueKindForCode(1004) == DxfValueKind::Bin,
             "DXF comment and binary chunk boundaries are explicit");
    std::stringstream opaqueAsciiRecords("80\nlegacy-looking\n89\n3.5\n");
    dxfReaderAscii opaqueAsciiReader(&opaqueAsciiRecords);
    int opaqueCode = 0;
    t.expect(opaqueAsciiReader.readRec(&opaqueCode) && opaqueCode == 80
                 && opaqueAsciiReader.type == dxfReader::STRING
                 && opaqueAsciiReader.getRawValue() == "legacy-looking"
                 && opaqueAsciiReader.readRec(&opaqueCode) && opaqueCode == 89
                 && opaqueAsciiReader.type == dxfReader::STRING
                 && opaqueAsciiReader.getRawValue() == "3.5",
             "DXF standalone ASCII retains unknown 80-89 value spellings");
    std::stringstream records("260\n2147483647\n482\n3.14\n999\ncomment\n1004\nAB\n1071\n-7\n");
    dxfReaderAscii reader(&records);
    int code = 0;
    t.expect(reader.readRec(&code) && code == 260
                 && reader.type == dxfReader::STRING
                 && reader.getRawValue() == "2147483647",
             "DXF standalone ASCII preserves unknown code 260 spelling");
    t.expect(reader.readRec(&code) && code == 482
                 && reader.type == dxfReader::STRING
                 && reader.getString() == "3.14"
                 && reader.getRawValue() == "3.14",
             "DXF ASCII reader preserves unknown code source spelling");
    t.expect(reader.readRec(&code) && code == 999
                 && reader.type == dxfReader::STRING
                 && reader.getString() == "comment",
             "DXF ASCII reader retains comment records");
    t.expect(reader.readRec(&code) && code == 1004
                 && reader.type == dxfReader::BINARY,
             "DXF ASCII reader recognizes binary chunk boundary");
    t.expect(reader.readRec(&code) && code == 1071
                 && reader.type == dxfReader::INT32 && reader.getInt32() == -7,
             "DXF ASCII reader preserves code 1071 as INT32");
    DRW_TextCodec codec;
    codec.setCodePage("ANSI_1252", false);
    t.expect(codec.fromUtf8("\xE4\xB8\x80") == "\\U+4E00",
             "text codec four-digit escape");
    t.expect(codec.fromUtf8("\xF0\xA0\x80\xA1") == "?",
             "text codec supplementary fallback");

    std::vector<std::uint8_t> field(32, 0);
    field[0] = 'A';
    field[1] = 'B';
    dwgBuffer buffer(field.data(), field.size());
    t.expect(preR13FixedText(buffer, 32, codec) == "AB",
             "pre-R13 fixed text decode");
    t.expect(buffer.getPosition() == 32, "pre-R13 fixed text consumes width");
    t.expect(preR13SectionSize(0x41585E43u) == 0x01585E43u,
             "pre-R13 30-bit section size");
    t.expect(preR13StyleRecordMinSize(DRW::AC1009) == 196,
             "pre-R13 R11 style width");
    const PreR13VertexLayout layout = preR13VertexLayout(0x0008);
    t.expect(layout.hasPoint && layout.hasFlag && !layout.hasBulge,
             "pre-R13 vertex layout");
}

void testDxfClassifierBoundaryMatrix(TestContext& t) {
    t.expect(dxfCodeRangesAreCanonical(),
             "DXF classifier ranges are contiguous and complete");
    t.expect(dxfValueKindForCode(79) == DxfValueKind::I16
                 && dxfValueKindForCode(80) == DxfValueKind::Unknown
                 && dxfValueKindForCode(89) == DxfValueKind::Unknown
                 && dxfValueKindForCode(90) == DxfValueKind::I32,
             "DXF 79-90 boundary leaves undocumented 80-89 unclassified");
    t.expect(dxfValueKindForCode(149) == DxfValueKind::Dbl
                 && dxfValueKindForCode(150) == DxfValueKind::Unknown
                 && dxfValueKindForCode(159) == DxfValueKind::Unknown
                 && dxfValueKindForCode(160) == DxfValueKind::I64,
             "DXF 149-160 boundary leaves undocumented 150-159 unclassified");
    t.expect(dxfValueKindForCode(179) == DxfValueKind::I16
                 && dxfValueKindForCode(180) == DxfValueKind::Unknown
                 && dxfValueKindForCode(209) == DxfValueKind::Unknown
                 && dxfValueKindForCode(210) == DxfValueKind::Dbl,
             "DXF 179-210 boundary leaves undocumented 180-209 unclassified");
    t.expect(dxfValueKindForCode(239) == DxfValueKind::Dbl
                 && dxfValueKindForCode(240) == DxfValueKind::Unknown
                 && dxfValueKindForCode(242) == DxfValueKind::Unknown
                 && dxfValueKindForCode(259) == DxfValueKind::Unknown
                 && dxfValueKindForCode(260) == DxfValueKind::Unknown
                 && dxfValueKindForCode(269) == DxfValueKind::Unknown
                 && dxfValueKindForCode(270) == DxfValueKind::I16,
             "DXF 239-270 leaves undocumented 240-269 unclassified");
    t.expect(dxfValueKindForCode(481) == DxfValueKind::Str
                 && dxfValueKindForCode(482) == DxfValueKind::Unknown
                 && dxfValueKindForCode(998) == DxfValueKind::Unknown
                 && dxfValueKindForCode(999) == DxfValueKind::Str,
             "DXF 481-999 unknown span is non-overlapping");
    t.expect(dxfValueKindForCode(1003) == DxfValueKind::Str
                 && dxfValueKindForCode(1004) == DxfValueKind::Bin
                 && dxfValueKindForCode(1005) == DxfValueKind::Str
                 && dxfValueKindForCode(1006) == DxfValueKind::Unknown
                 && dxfValueKindForCode(1009) == DxfValueKind::Unknown
                 && dxfValueKindForCode(1010) == DxfValueKind::Dbl
                 && dxfValueKindForCode(1059) == DxfValueKind::Dbl
                 && dxfValueKindForCode(1071) == DxfValueKind::I32
                 && dxfValueKindForCode(1072) == DxfValueKind::Unknown,
             "DXF binary/XDATA boundaries are explicit");
    t.expect(dxfValueKindForCode(240, DxfClassifierProfile::StandaloneSafe)
                 == DxfValueKind::Unknown
                 && dxfValueKindForCode(260, DxfClassifierProfile::StandaloneSafe)
                 == DxfValueKind::Unknown
                 && dxfValueKindForCode(80,
                                        DxfClassifierProfile::StandaloneSafe)
                        == DxfValueKind::Unknown
                 && dxfValueKindForCode(150,
                                        DxfClassifierProfile::StandaloneSafe)
                        == DxfValueKind::Unknown
                 && dxfValueKindForCode(180,
                                        DxfClassifierProfile::StandaloneSafe)
                        == DxfValueKind::Unknown
                 && dxfValueKindForCode(482,
                                        DxfClassifierProfile::StandaloneSafe)
                        == DxfValueKind::Unknown,
             "standalone-safe classifier profile remains the default");
    t.expect(dxfValueKindForCode(260,
                                 DxfClassifierProfile::LibreCadMasterLegacy)
                 == DxfValueKind::Bln
                 && dxfValueKindForCode(
                        269, DxfClassifierProfile::LibreCadMasterLegacy)
                        == DxfValueKind::Bln
                 && dxfValueKindForCode(
                        240, DxfClassifierProfile::LibreCadMasterLegacy)
                        == DxfValueKind::Dbl
                 && dxfValueKindForCode(
                        259, DxfClassifierProfile::LibreCadMasterLegacy)
                        == DxfValueKind::Dbl
                 && dxfValueKindForCode(
                        80, DxfClassifierProfile::LibreCadMasterLegacy)
                        == DxfValueKind::Str
                 && dxfValueKindForCode(
                        150, DxfClassifierProfile::LibreCadMasterLegacy)
                        == DxfValueKind::Str
                 && dxfValueKindForCode(
                        180, DxfClassifierProfile::LibreCadMasterLegacy)
                        == DxfValueKind::Str
                 && dxfValueKindForCode(
                        209, DxfClassifierProfile::LibreCadMasterLegacy)
                        == DxfValueKind::Str
                 && dxfValueKindForCode(
                        482, DxfClassifierProfile::LibreCadMasterLegacy)
                        == DxfValueKind::Dbl
                 && dxfValueKindForCode(
                        1009, DxfClassifierProfile::LibreCadMasterLegacy)
                        == DxfValueKind::Str,
             "target legacy classifier profile is explicit and opt-in");

    std::stringstream records(
        "149\n9.5\n150\nopaque150\n159\nopaque159\n"
        "160\n1234567890123\n179\n7\n180\nopaque180\n"
        "209\nopaque209\n210\n2.5\n"
        "240\nopaque240\n242\nopaque242\n259\nopaque259\n"
        "260\n2147483647\n269\n-7\n270\n7\n"
        "481\nABCD\n482\n3.14\n998\nopaque-after\n"
        "999\ncomment\n1004\nAB\n1005\nABC\n"
        "1009\nxdata-string\n1010\n1.25\n1059\n2.5\n1071\n9\n");
    dxfReaderAscii reader(&records);
    int code = 0;
    const std::vector<dxfReader::TYPE> expectedTypes {
        dxfReader::DOUBLE, dxfReader::STRING, dxfReader::STRING,
        dxfReader::INT64, dxfReader::INT32, dxfReader::STRING,
        dxfReader::STRING, dxfReader::DOUBLE,
        dxfReader::STRING, dxfReader::STRING, dxfReader::STRING,
        dxfReader::STRING, dxfReader::STRING,
        dxfReader::INT32, dxfReader::STRING, dxfReader::STRING,
        dxfReader::STRING, dxfReader::STRING, dxfReader::BINARY,
        dxfReader::STRING, dxfReader::STRING, dxfReader::DOUBLE,
        dxfReader::DOUBLE, dxfReader::INT32};
    std::size_t index = 0;
    while (reader.readRec(&code)) {
        t.expect(index < expectedTypes.size() && reader.type == expectedTypes[index],
                 "DXF parser boundary type agrees with classifier");
        if (code == 150 || code == 159 || code == 180 || code == 209
            || code == 240 || code == 242 || code == 259)
            t.expect(reader.getRawValue().rfind("opaque", 0) == 0,
                     "DXF ASCII preserves opaque spelling for unassigned ranges");
        if (code == 260 || code == 269)
            t.expect(reader.getRawValue() == (code == 260 ? "2147483647" : "-7"),
                     "DXF ASCII preserves numeric-looking unknown spelling");
        if (code == 1009)
            t.expect(reader.getRawValue() == "xdata-string",
                     "DXF ASCII preserves the unassigned code-1009 spelling");
        ++index;
    }
    t.expect(index == expectedTypes.size(),
             "DXF parser consumes every boundary vector");

    std::stringstream capturedRecords(
        "260\n2147483647\n482\n3.14\n998\nopaque\n"
        "1009\nxdata-string\n1010\n1.25\n");
    dxfRW owner("");
    owner.binFile = false;
    owner.reader = std::make_unique<dxfReaderAscii>(&capturedRecords);
    DRW_RawDxfObject object;
    index = 0;
    while (owner.reader->readRec(&code)) {
        t.expect(owner.captureRawGroup(object, code),
                 "raw capture accepts classifier boundary vector");
        ++index;
    }
    t.expect(index == 5 && object.groups.size() == 5
                 && object.groups[0].type() == DRW_Variant::STRING
                 && object.groups[1].type() == DRW_Variant::STRING
                 && object.groups[2].type() == DRW_Variant::STRING
                 && object.rawValues.size() == object.groups.size(),
             "raw capture preserves typed/opaque boundary values");
    t.expect(index == 5 && object.groups.size() == 5
                 && object.groups[3].code() == 1009
                 && object.groups[3].type() == DRW_Variant::STRING
                 && object.groups[3].c_str() != nullptr
                 && std::string(object.groups[3].c_str()) == "xdata-string"
                 && object.groups[4].code() == 1010
                 && object.groups[4].type() == DRW_Variant::DOUBLE,
             "raw capture keeps code 1009 opaque and separates it from real 1010");

    std::ostringstream binaryBytes;
    dxfWriterBinary binaryWriter(&binaryBytes);
    t.expect(binaryWriter.writeString(1005, "1A")
                 && binaryWriter.writeDouble(1010, 1.25)
                 && binaryWriter.writeString(0, "EOF"),
             "binary XDATA handle boundary control is emitted");

    for (const bool binary : {false, true}) {
        std::ostringstream typedXdataBytes;
        dxfRW typedXdataWriter("");
        typedXdataWriter.version = DRW::AC1027;
        typedXdataWriter.binFile = binary;
        if (binary)
            typedXdataWriter.writer =
                std::make_unique<dxfWriterBinary>(&typedXdataBytes);
        else
            typedXdataWriter.writer =
                std::make_unique<dxfWriterAscii>(&typedXdataBytes);
        DRW_Variant appId(1001, std::string("LOCAL_1009"));
        DRW_Variant recognizedString(1000, std::string("before"));
        DRW_Variant genericStringCode(1009, std::string("unclassified-role"));
        const std::vector<DRW_Variant*> typedValues{
            &appId, &recognizedString, &genericStringCode};
        t.expect(!typedXdataWriter.writeExtData(typedValues)
                     && typedXdataBytes.str().empty(),
                 "typed XDATA refuses a generic string code without emitting the valid prefix");
    }

    std::istringstream binaryRecords(binaryBytes.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    t.expect(binaryReader.readRec(&code) && code == 1005
                 && binaryReader.type == dxfReader::STRING
                 && binaryReader.getString() == "1A"
                 && binaryReader.readRec(&code) && code == 1010
                 && binaryReader.type == dxfReader::DOUBLE
                 && binaryReader.getDouble() == 1.25
                 && binaryReader.readRec(&code) && code == 0
                 && binaryReader.type == dxfReader::STRING
                 && binaryReader.getString() == "EOF"
                 && !binaryReader.readRec(&code),
             "binary XDATA group 1005 stays aligned through following EOF sentinel");
}

void testDxfBinaryWriterTypeGuard(TestContext& t) {
    std::ostringstream validBytes;
    dxfWriterBinary validWriter(&validBytes);
    t.expect(validWriter.writeString(100, "AcDbEntity")
                 && validWriter.writeDouble(10, 1.25)
                 && validWriter.writeInt16(70, 7)
                 && validWriter.writeInt32(90, 70001)
                 && validWriter.writeInt64(160, 0x123456789LL)
                 && validWriter.writeBool(290, true)
                 && validWriter.writeString(1004, "A1")
                 && validWriter.writeString(310, "A1B2C3")
                 && validWriter.writeString(319, "FE")
                 && validWriter.writeString(0, "EOF"),
             "binary DXF writer accepts canonical group-code value kinds");

    struct WireTag {
        int code;
        std::size_t fixedPayloadBytes;
        bool nulTerminatedString;
        bool binaryChunk;
        const char* chunkHex;
    };
    // Independent test oracle copied from the published DXF value-kind table;
    // it intentionally does not call the production classifier.
    const WireTag expectedTags[] = {
        {100, 0u, true, false, nullptr}, {10, 8u, false, false, nullptr},
        {70, 2u, false, false, nullptr}, {90, 4u, false, false, nullptr},
        {160, 8u, false, false, nullptr}, {290, 1u, false, false, nullptr},
        {1004, 0u, false, true, "A1"},
        {310, 0u, false, true, "A1B2C3"},
        {319, 0u, false, true, "FE"},
        {0, 0u, true, false, nullptr}};
    const std::string wireBytes = validBytes.str();
    const auto readLittleEndian = [&wireBytes](std::size_t offset,
                                                std::size_t width) {
        std::uint64_t value = 0;
        for (std::size_t index = 0; index < width; ++index)
            value |= static_cast<std::uint64_t>(
                static_cast<unsigned char>(wireBytes[offset + index]))
                << (index * 8u);
        return value;
    };
    std::size_t wireOffset = 0;
    bool wireWalkValid = true;
    for (const WireTag& expected : expectedTags) {
        if (wireOffset + 2u > wireBytes.size()) {
            wireWalkValid = false;
            break;
        }
        const unsigned char low = static_cast<unsigned char>(wireBytes[wireOffset]);
        const unsigned char high = static_cast<unsigned char>(wireBytes[wireOffset + 1u]);
        const unsigned int actualCode = low | (static_cast<unsigned int>(high) << 8u);
        wireOffset += 2u;
        if (actualCode != static_cast<unsigned int>(expected.code)) {
            wireWalkValid = false;
            break;
        }
        if (expected.nulTerminatedString) {
            const std::size_t terminator = wireBytes.find('\0', wireOffset);
            if (terminator == std::string::npos) {
                wireWalkValid = false;
                break;
            }
            if (expected.code == 100
                && wireBytes.compare(wireOffset, terminator - wireOffset,
                                     "AcDbEntity") != 0) {
                wireWalkValid = false;
                break;
            }
            if (expected.code == 0
                && wireBytes.compare(wireOffset, terminator - wireOffset, "EOF") != 0) {
                wireWalkValid = false;
                break;
            }
            wireOffset = terminator + 1u;
        } else if (expected.binaryChunk) {
            if (wireOffset >= wireBytes.size()) {
                wireWalkValid = false;
                break;
            }
            const std::size_t chunkBytes = static_cast<unsigned char>(wireBytes[wireOffset++]);
            const std::size_t expectedChunkBytes = std::strlen(expected.chunkHex) / 2u;
            if (chunkBytes != expectedChunkBytes
                || chunkBytes > wireBytes.size() - wireOffset) {
                wireWalkValid = false;
                break;
            }
            const auto hexNibble = [](char value) -> int {
                if (value >= '0' && value <= '9')
                    return value - '0';
                if (value >= 'A' && value <= 'F')
                    return value - 'A' + 10;
                if (value >= 'a' && value <= 'f')
                    return value - 'a' + 10;
                return -1;
            };
            for (std::size_t index = 0; index < chunkBytes; ++index) {
                const int high = hexNibble(expected.chunkHex[index * 2u]);
                const int low = hexNibble(expected.chunkHex[index * 2u + 1u]);
                if (high < 0 || low < 0
                    || static_cast<unsigned char>(wireBytes[wireOffset + index])
                        != static_cast<unsigned char>((high << 4) | low)) {
                    wireWalkValid = false;
                    break;
                }
            }
            if (!wireWalkValid)
                break;
            wireOffset += chunkBytes;
        } else {
            if (expected.fixedPayloadBytes > wireBytes.size() - wireOffset) {
                wireWalkValid = false;
                break;
            }
            const std::uint64_t actualValue = readLittleEndian(
                wireOffset, expected.fixedPayloadBytes);
            const std::uint64_t expectedValue = expected.code == 10
                ? 0x3FF4000000000000ULL
                : expected.code == 70 ? 7u
                : expected.code == 90 ? 70001u
                : expected.code == 160 ? 0x123456789ULL
                : expected.code == 290 ? 1u : 0u;
            if (actualValue != expectedValue) {
                wireWalkValid = false;
                break;
            }
            wireOffset += expected.fixedPayloadBytes;
        }
    }
    t.expect(wireWalkValid && wireOffset == wireBytes.size(),
             "independent binary byte walker checks ordered widths, chunk, and EOF sentinel");

    const auto rejectsWithoutBytes = [](int code, DxfValueKind kind) {
        std::ostringstream bytes;
        dxfWriterBinary writer(&bytes);
        bool accepted = false;
        switch (kind) {
        case DxfValueKind::Str:
            accepted = writer.writeString(code, "wrong");
            break;
        case DxfValueKind::Dbl:
            accepted = writer.writeDouble(code, 1.25);
            break;
        case DxfValueKind::I16:
            accepted = writer.writeInt16(code, 7);
            break;
        case DxfValueKind::I32:
            accepted = writer.writeInt32(code, 7);
            break;
        case DxfValueKind::I64:
            accepted = writer.writeInt64(code, 7);
            break;
        case DxfValueKind::Bln:
            accepted = writer.writeBool(code, true);
            break;
        case DxfValueKind::Bin:
            accepted = writer.writeString(code, "A1");
            break;
        case DxfValueKind::Unknown:
            accepted = writer.writeDouble(code, 1.25);
            break;
        }
        return !accepted && bytes.str().empty() && writer.hasWriteError();
    };
    t.expect(rejectsWithoutBytes(260, DxfValueKind::Bln)
                 && rejectsWithoutBytes(70, DxfValueKind::I32)
                 && rejectsWithoutBytes(90, DxfValueKind::I16)
                 && rejectsWithoutBytes(160, DxfValueKind::I32)
                 && rejectsWithoutBytes(482, DxfValueKind::Dbl)
                 && rejectsWithoutBytes(310, DxfValueKind::Dbl)
                 && rejectsWithoutBytes(1004, DxfValueKind::I32)
                 && rejectsWithoutBytes(999, DxfValueKind::Str),
             "binary DXF writer rejects wrong-width and wrong-kind routes before emission");

    std::ostringstream unknownTypedBytes;
    dxfWriterBinary unknownTypedWriter(&unknownTypedBytes);
    t.expect(!unknownTypedWriter.writeString(80, "opaque")
                 && !unknownTypedWriter.writeString(482, "opaque")
                 && !unknownTypedWriter.writeString(1009, "opaque")
                 && unknownTypedBytes.str().empty(),
             "binary DXF typed writer rejects unclassified string values");
    std::ostringstream unknownRawBytes;
    dxfWriterBinary unknownRawWriter(&unknownRawBytes);
    t.expect(!unknownRawWriter.writeRawString(80, "opaque")
                 && !unknownRawWriter.writeRawString(150, "opaque")
                 && !unknownRawWriter.writeRawString(180, "opaque")
                 && !unknownRawWriter.writeRawString(240, "opaque")
                 && !unknownRawWriter.writeRawString(242, "opaque")
                 && !unknownRawWriter.writeRawString(482, "opaque")
                 && !unknownRawWriter.writeRawString(1009, "opaque")
                 && unknownRawBytes.str().empty(),
             "binary DXF raw replay refuses every unclassified value width");

    std::ostringstream legacyBytes;
    dxfWriterBinary legacyWriter(&legacyBytes);
    legacyWriter.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(legacyWriter.writeBool(260, true)
                 && legacyWriter.writeDouble(240, 2.25)
                 && legacyWriter.writeDouble(482, 3.5),
             "binary DXF writer retains explicit legacy-profile kinds");
    std::ostringstream legacyWalkBytes;
    dxfWriterBinary legacyWalkWriter(&legacyWalkBytes);
    legacyWalkWriter.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(legacyWalkWriter.writeBool(260, true)
                 && legacyWalkWriter.writeDouble(240, 2.25)
                 && legacyWalkWriter.writeDouble(482, 3.5)
                 && legacyWalkWriter.writeString(0, "EOF"),
             "legacy-profile wire vector writes through the typed sink");
    const std::string legacyExpected(
        "\x04\x01\x01\xF0\x00\x00\x00\x00\x00\x00\x00\x02\x40"
        "\xE2\x01\x00\x00\x00\x00\x00\x00\x0C\x40"
        "\x00\x00" "EOF\0", 29u);
    const std::string legacyActual = legacyWalkBytes.str();
    t.expect(legacyActual == legacyExpected,
             "independent legacy-profile byte expectation checks Boolean, double, and EOF widths");
    std::ostringstream legacyMismatchBytes;
    dxfWriterBinary legacyMismatchWriter(&legacyMismatchBytes);
    legacyMismatchWriter.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(!legacyMismatchWriter.writeString(482, "opaque")
                 && legacyMismatchBytes.str().empty(),
             "legacy-profile binary writer rejects safe-only unknown string route");

    std::ostringstream r12Bytes;
    dxfWriterBinaryR12 r12Writer(&r12Bytes);
    t.expect(r12Writer.writeInt32(90, 70001)
                 && r12Bytes.str().size() == 5u
                 && static_cast<unsigned char>(r12Bytes.str()[0]) == 90u,
             "binary group-type guard preserves R12 code framing");

    std::ostringstream r12ExtendedBytes;
    dxfWriterBinaryR12 r12ExtendedWriter(&r12ExtendedBytes);
    t.expect(r12ExtendedWriter.writeString(1005, "1A")
                 && r12ExtendedWriter.writeDouble(1010, 1.25)
                 && r12ExtendedWriter.writeString(0, "EOF"),
             "R12 binary writer emits extended XDATA string and double codes");
    std::vector<unsigned char> expectedR12Extended{
        0xffu, 0xedu, 0x03u};
    const std::string xdataText = "1A";
    expectedR12Extended.insert(expectedR12Extended.end(), xdataText.begin(),
                               xdataText.end());
    expectedR12Extended.push_back(0u);
    expectedR12Extended.insert(expectedR12Extended.end(),
                               {0xffu, 0xf2u, 0x03u,
                                0x00u, 0x00u, 0x00u, 0x00u,
                                0x00u, 0x00u, 0xf4u, 0x3fu,
                                0x00u, 'E', 'O', 'F', 0u});
    const std::string actualR12Extended = r12ExtendedBytes.str();
    bool exactR12ExtendedBytes =
        actualR12Extended.size() == expectedR12Extended.size();
    for (std::size_t index = 0;
         exactR12ExtendedBytes && index < expectedR12Extended.size();
         ++index) {
        exactR12ExtendedBytes = static_cast<unsigned char>(
            actualR12Extended[index]) == expectedR12Extended[index];
    }
    t.expect(exactR12ExtendedBytes,
             "R12 binary byte walk checks 0xFF escape, code bytes, values, and EOF sentinel");

    std::istringstream r12ExtendedInput(actualR12Extended);
    dxfReaderBinaryR12 r12ExtendedReader(&r12ExtendedInput);
    int r12ExtendedCode = 0;
    t.expect(r12ExtendedReader.readRec(&r12ExtendedCode)
                 && r12ExtendedCode == 1005
                 && r12ExtendedReader.type == dxfReader::STRING
                 && r12ExtendedReader.getString() == "1A"
                 && r12ExtendedReader.readRec(&r12ExtendedCode)
                 && r12ExtendedCode == 1010
                 && r12ExtendedReader.type == dxfReader::DOUBLE
                 && r12ExtendedReader.getDouble() == 1.25
                 && r12ExtendedReader.readRec(&r12ExtendedCode)
                 && r12ExtendedCode == 0
                 && r12ExtendedReader.type == dxfReader::STRING
                 && r12ExtendedReader.getString() == "EOF"
                 && !r12ExtendedReader.readRec(&r12ExtendedCode),
             "R12 binary reader independently consumes extended codes and following record");
}

void testDxfAsciiWriterTypeGuard(TestContext& t) {
    std::ostringstream encoded;
    dxfWriterAscii writer(&encoded);
    t.expect(writer.writeString(100, "AcDbEntity")
                 && writer.writeDouble(10, 1.25)
                 && writer.writeInt16(70, 7)
                 && writer.writeInt32(90, 70001)
                 && writer.writeInt64(160, 123456789012LL)
                 && writer.writeBool(290, true)
                 && writer.writeString(1004, "A1")
                 && writer.writeString(310, "A1B2C3")
                 && writer.writeString(0, "EOF"),
             "ASCII DXF writer accepts canonical group-code value kinds");

    std::stringstream input(encoded.str());
    dxfReaderAscii reader(&input);
    struct ExpectedTag {
        int code;
        dxfReader::TYPE type;
    };
    const ExpectedTag expected[] = {
        {100, dxfReader::STRING}, {10, dxfReader::DOUBLE},
        {70, dxfReader::INT32}, {90, dxfReader::INT32},
        {160, dxfReader::INT64}, {290, dxfReader::BOOL},
        {1004, dxfReader::BINARY}, {310, dxfReader::BINARY},
        {0, dxfReader::STRING}
    };
    int code = 0;
    bool sequenceValid = true;
    for (const ExpectedTag& tag : expected) {
        if (!reader.readRec(&code) || code != tag.code
            || reader.type != tag.type) {
            sequenceValid = false;
            break;
        }
        if (code == 10 && reader.getDouble() != 1.25)
            sequenceValid = false;
        if (code == 70 && reader.getInt32() != 7)
            sequenceValid = false;
        if (code == 90 && reader.getInt32() != 70001)
            sequenceValid = false;
        if (code == 160 && reader.getInt64() != 123456789012LL)
            sequenceValid = false;
        if (code == 290 && !reader.getBool())
            sequenceValid = false;
        if (code == 100 && reader.getString() != "AcDbEntity")
            sequenceValid = false;
        if (code == 1004 && reader.getString() != "A1")
            sequenceValid = false;
        if (code == 310 && reader.getString() != "A1B2C3")
            sequenceValid = false;
        if (code == 0 && reader.getString() != "EOF")
            sequenceValid = false;
    }
    t.expect(sequenceValid && !reader.readRec(&code),
             "ASCII DXF typed wire sequence remains readable through EOF sentinel");

    const auto rejectsStringWithoutBytes = [](int code,
                                               std::string_view value) {
        std::ostringstream bytes;
        dxfWriterAscii candidate(&bytes);
        return !candidate.writeString(code, value) && bytes.str().empty()
            && candidate.hasWriteError();
    };
    t.expect(rejectsStringWithoutBytes(90, "70001")
                 && rejectsStringWithoutBytes(70, "7")
                 && rejectsStringWithoutBytes(290, "1")
                 && rejectsStringWithoutBytes(482, "opaque")
                 && rejectsStringWithoutBytes(1009, "opaque"),
             "ASCII DXF typed string writer rejects numeric and unknown codes before emission");

    std::ostringstream rawUnknownBytes;
    dxfWriterAscii rawUnknownWriter(&rawUnknownBytes);
    t.expect(rawUnknownWriter.writeRawString(482, "opaque")
                 && !rawUnknownBytes.str().empty(),
             "ASCII DXF unknown string requires the explicit raw replay route");

    const auto rejectsChunkWithoutBytes = [](int code,
                                              std::string_view value) {
        std::ostringstream bytes;
        dxfWriterAscii candidate(&bytes);
        return !candidate.writeString(code, value) && bytes.str().empty()
            && candidate.hasWriteError();
    };
    t.expect(rejectsChunkWithoutBytes(310, "ABC")
                 && rejectsChunkWithoutBytes(1004, "G1")
                 && rejectsChunkWithoutBytes(310, std::string(256u, 'A')),
             "ASCII DXF binary chunks require bounded even-length hexadecimal text");

    for (const bool mtext : {false, true}) {
        std::ostringstream bytes;
        dxfWriterAscii candidate(&bytes);
        const bool accepted = mtext
            ? candidate.writeUtf8MTextChunks("AB", 90, 1, 1u, 1u)
            : candidate.writeUtf8Chunks("AB", 90, 1, 1u);
        t.expect(!accepted && bytes.str().empty() && candidate.hasWriteError(),
                 "ASCII UTF-8 chunk helper rejects dynamically selected numeric continuation code");
    }
    std::ostringstream utf8StringBytes;
    dxfWriterAscii utf8StringWriter(&utf8StringBytes);
    t.expect(!utf8StringWriter.writeUtf8String(90, "wrong")
                 && utf8StringBytes.str().empty(),
             "ASCII UTF-8 wrapper inherits the typed string group-code guard");

    const auto rejectsWithoutBytes = [](int code, DxfValueKind kind) {
        std::ostringstream bytes;
        dxfWriterAscii candidate(&bytes);
        bool accepted = false;
        switch (kind) {
        case DxfValueKind::Dbl:
            accepted = candidate.writeDouble(code, 1.25);
            break;
        case DxfValueKind::I16:
            accepted = candidate.writeInt16(code, 7);
            break;
        case DxfValueKind::I32:
            accepted = candidate.writeInt32(code, 7);
            break;
        case DxfValueKind::I64:
            accepted = candidate.writeInt64(code, 7);
            break;
        case DxfValueKind::Bln:
            accepted = candidate.writeBool(code, true);
            break;
        case DxfValueKind::Str:
        case DxfValueKind::Bin:
        case DxfValueKind::Unknown:
            return false;
        }
        return !accepted && bytes.str().empty() && candidate.hasWriteError();
    };
    t.expect(rejectsWithoutBytes(10, DxfValueKind::I16)
                 && rejectsWithoutBytes(70, DxfValueKind::I32)
                 && rejectsWithoutBytes(90, DxfValueKind::I16)
                 && rejectsWithoutBytes(160, DxfValueKind::I32)
                 && rejectsWithoutBytes(290, DxfValueKind::I16)
                 && rejectsWithoutBytes(482, DxfValueKind::Dbl)
                 && rejectsWithoutBytes(80, DxfValueKind::I16),
             "ASCII DXF writer rejects wrong-kind and unassigned numeric routes before emission");

    std::ostringstream legacyBytes;
    dxfWriterAscii legacyWriter(&legacyBytes);
    legacyWriter.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(legacyWriter.writeBool(260, true)
                 && legacyWriter.writeDouble(482, 3.5),
             "ASCII DXF writer preserves explicit legacy-profile kinds");
    std::ostringstream legacyMismatchBytes;
    dxfWriterAscii legacyMismatchWriter(&legacyMismatchBytes);
    legacyMismatchWriter.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(!legacyMismatchWriter.writeInt32(260, 1)
                 && legacyMismatchBytes.str().empty(),
             "ASCII DXF writer rejects safe-profile integer kind under legacy Boolean profile");

    std::ostringstream legacyStringBytes;
    dxfWriterAscii legacyStringWriter(&legacyStringBytes);
    legacyStringWriter.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(!legacyStringWriter.writeString(260, "1")
                 && legacyStringBytes.str().empty(),
             "ASCII DXF typed string route honors the active legacy classifier profile");
    std::ostringstream legacyRawBytes;
    dxfWriterAscii legacyRawWriter(&legacyRawBytes);
    legacyRawWriter.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(legacyRawWriter.writeRawString(260, "2")
                 && legacyRawWriter.writeRawString(482, "3.5"),
             "ASCII DXF raw replay preserves valid legacy-profile scalar spellings");
}

void testDxfClassifierProfileProbe(TestContext& t) {
    std::stringstream asciiRecords("260\n7\n482\n3.5\n");
    dxfReaderAscii safeReader(&asciiRecords);
    t.expect(safeReader.classifierProfile()
                 == DxfClassifierProfile::StandaloneSafe,
             "DXF reader defaults to standalone-safe classifier profile");
    int code = 0;
    t.expect(safeReader.readRec(&code) && code == 260
                 && safeReader.type == dxfReader::STRING
                 && safeReader.getRawValue() == "7",
             "standalone-safe probe preserves code 260 as opaque ASCII");
    t.expect(safeReader.readRec(&code) && code == 482
                 && safeReader.type == dxfReader::STRING
                 && safeReader.getString() == "3.5",
             "standalone-safe probe retains opaque ASCII spelling");

    std::stringstream legacyAsciiRecords("260\n7\n482\n3.5\n");
    dxfReaderAscii legacyReader(&legacyAsciiRecords);
    legacyReader.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(legacyReader.classifierProfile()
                 == DxfClassifierProfile::LibreCadMasterLegacy,
             "legacy classifier profile is explicit on the reader");
    t.expect(legacyReader.readRec(&code) && code == 260
                 && legacyReader.type == dxfReader::BOOL
                 && legacyReader.getInt32() == 7,
             "legacy probe reproduces code 260 boolean route");
    t.expect(legacyReader.readRec(&code) && code == 482
                 && legacyReader.type == dxfReader::DOUBLE
                 && legacyReader.getDouble() == 3.5,
             "legacy probe reproduces code 482 double route");

    std::ostringstream binaryBytes;
    dxfWriterBinary binaryWriter(&binaryBytes);
    binaryWriter.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(binaryWriter.writeBool(260, true)
                 && binaryWriter.writeDouble(482, 3.5),
             "legacy binary probe fixture writes locally");
    std::stringstream legacyBinaryRecords(binaryBytes.str());
    dxfReaderBinary legacyBinaryReader(&legacyBinaryRecords);
    legacyBinaryReader.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(legacyBinaryReader.readRec(&code) && code == 260
                 && legacyBinaryReader.type == dxfReader::BOOL
                 && legacyBinaryReader.getBool(),
             "legacy binary probe reproduces code 260 width");
    t.expect(legacyBinaryReader.readRec(&code) && code == 482
                 && legacyBinaryReader.type == dxfReader::DOUBLE
                 && legacyBinaryReader.getDouble() == 3.5,
             "legacy binary probe reproduces code 482 width");

    std::ostringstream legacyString80Bytes;
    dxfWriterBinary legacyString80Writer(&legacyString80Bytes);
    legacyString80Writer.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(legacyString80Writer.writeString(80, "legacy-value"),
             "legacy binary profile writes its historical code-80 string route");
    std::stringstream safeString80Records(legacyString80Bytes.str());
    dxfReaderBinary safeString80Reader(&safeString80Records);
    t.expect(!safeString80Reader.readRec(&code) && code == 80
                 && safeString80Reader.type == dxfReader::INVALID,
             "standalone binary profile refuses an undocumented code-80 width");
    std::stringstream legacyString80Records(legacyString80Bytes.str());
    dxfReaderBinary legacyString80Reader(&legacyString80Records);
    legacyString80Reader.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(legacyString80Reader.readRec(&code) && code == 80
                 && legacyString80Reader.type == dxfReader::STRING
                 && legacyString80Reader.getString() == "legacy-value",
             "legacy binary profile preserves its explicit code-80 string route");

    std::ostringstream legacyString1009Bytes;
    dxfWriterBinary legacyString1009Writer(&legacyString1009Bytes);
    legacyString1009Writer.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(legacyString1009Writer.writeString(1009, "legacy-value"),
             "legacy profile retains the old 1000-1009 string assignment");
    std::stringstream safeString1009Records(legacyString1009Bytes.str());
    dxfReaderBinary safeString1009Reader(&safeString1009Records);
    t.expect(!safeString1009Reader.readRec(&code) && code == 1009
                 && safeString1009Reader.type == dxfReader::INVALID,
             "standalone binary profile refuses the unassigned code-1009 width");
    std::stringstream legacyString1009Records(legacyString1009Bytes.str());
    dxfReaderBinary legacyString1009Reader(&legacyString1009Records);
    legacyString1009Reader.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(legacyString1009Reader.readRec(&code) && code == 1009
                 && legacyString1009Reader.type == dxfReader::STRING
                 && legacyString1009Reader.getString() == "legacy-value",
             "legacy binary profile reads code 1009 with its historical string width");

    std::ostringstream legacyStringRangesBytes;
    dxfWriterBinary legacyStringRangesWriter(&legacyStringRangesBytes);
    legacyStringRangesWriter.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(legacyStringRangesWriter.writeString(150, "legacy-150")
                 && legacyStringRangesWriter.writeString(180, "legacy-180")
                 && legacyStringRangesWriter.writeString(209, "legacy-209"),
             "legacy binary profile retains historical strings in omitted ranges");
    std::stringstream safeStringRangesRecords(legacyStringRangesBytes.str());
    dxfReaderBinary safeStringRangesReader(&safeStringRangesRecords);
    t.expect(!safeStringRangesReader.readRec(&code) && code == 150
                 && safeStringRangesReader.type == dxfReader::INVALID,
             "standalone binary reader refuses an undocumented 150-range width");
    std::stringstream legacyStringRangesRecords(legacyStringRangesBytes.str());
    dxfReaderBinary legacyStringRangesReader(&legacyStringRangesRecords);
    legacyStringRangesReader.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    const std::vector<std::pair<int, std::string>> legacyStringRanges{
        {150, "legacy-150"}, {180, "legacy-180"}, {209, "legacy-209"}};
    bool legacyStringRangesRead = true;
    for (const auto& item : legacyStringRanges) {
        legacyStringRangesRead = legacyStringRangesRead
            && legacyStringRangesReader.readRec(&code) && code == item.first
            && legacyStringRangesReader.type == dxfReader::STRING
            && legacyStringRangesReader.getString() == item.second;
    }
    t.expect(legacyStringRangesRead
                 && !legacyStringRangesReader.readRec(&code),
             "legacy binary reader preserves exact historical range strings");

    std::stringstream captureRecords("5\n1A\n260\n7\n482\n3.5\n");
    std::ostringstream replayBytes;
    dxfRW owner("");
    owner.setDxfCompatibilityProfile(
        dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
    owner.version = DRW::AC1027;
    owner.binFile = false;
    owner.reader = std::make_unique<dxfReaderAscii>(&captureRecords);
    owner.reader->setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    DRW_RawDxfObject object;
    object.name = "RAW_PROFILE";
    object.m_version = DRW::AC1027;
    int captured = 0;
    while (owner.reader->readRec(&code)) {
        t.expect(owner.captureRawGroup(object, code, true),
                 "legacy profile capture accepts its typed groups");
        ++captured;
    }
    t.expect(captured == 3 && object.groups.size() == 3
                 && object.groups[1].type() == DRW_Variant::INTEGER
                 && object.groups[2].type() == DRW_Variant::DOUBLE,
             "legacy profile capture aligns typed raw variants");
    owner.writer = std::make_unique<dxfWriterAscii>(&replayBytes);
    t.expect(owner.writeRawDxfObject(&object),
             "legacy profile raw capture replays through matching writer");
    std::stringstream replayRecords(replayBytes.str());
    dxfReaderAscii replayReader(&replayRecords);
    replayReader.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    t.expect(replayReader.readRec(&code) && code == 0
                 && replayReader.getString() == "RAW_PROFILE"
                 && replayReader.readRec(&code) && code == 5,
             "legacy profile raw replay preserves object framing");
    t.expect(replayReader.readRec(&code) && code == 260
                 && replayReader.type == dxfReader::BOOL
                 && replayReader.getInt32() == 7,
             "legacy profile raw replay preserves code 260 value");
    t.expect(replayReader.readRec(&code) && code == 482
                 && replayReader.type == dxfReader::DOUBLE
                 && replayReader.getDouble() == 3.5,
             "legacy profile raw replay preserves code 482 value");
}

void testDxfBinaryLegacyProfileReplay(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "RAW_LEGACY_BINARY";
    object.m_version = DRW::AC1027;
    object.groups = {
        DRW_Variant(5, std::string("2A")),
        DRW_Variant(260, static_cast<std::int32_t>(1)),
        DRW_Variant(482, 3.5)};

    std::ostringstream legacyBytes;
    dxfRW legacyOwner("");
    legacyOwner.setDxfCompatibilityProfile(
        dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
    legacyOwner.version = DRW::AC1027;
    legacyOwner.binFile = true;
    legacyOwner.writer = std::make_unique<dxfWriterBinary>(&legacyBytes);
    t.expect(legacyOwner.writeRawDxfObject(&object),
             "legacy profile binary raw object writes");
    std::stringstream legacyRecords(legacyBytes.str());
    dxfReaderBinary legacyReader(&legacyRecords);
    legacyReader.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    int code = 0;
    t.expect(legacyReader.readRec(&code) && code == 0
                 && legacyReader.getString() == "RAW_LEGACY_BINARY"
                 && legacyReader.readRec(&code) && code == 5,
             "legacy profile binary object framing round-trips");
    t.expect(legacyReader.readRec(&code) && code == 260
                 && legacyReader.type == dxfReader::BOOL
                 && legacyReader.getBool(),
             "legacy profile binary object preserves one-byte code 260");
    t.expect(legacyReader.readRec(&code) && code == 482
                 && legacyReader.type == dxfReader::DOUBLE
                 && legacyReader.getDouble() == 3.5,
             "legacy profile binary object preserves eight-byte code 482");

    DRW_RawDxfSection section;
    section.m_name = "LOCAL_LEGACY_BINARY";
    section.m_version = DRW::AC1027;
    section.m_groups = {
        DRW_Variant(260, static_cast<std::int32_t>(1)),
        DRW_Variant(482, 3.5)};
    std::ostringstream sectionBytes;
    dxfRW sectionOwner("");
    sectionOwner.setDxfCompatibilityProfile(
        dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
    sectionOwner.version = DRW::AC1027;
    sectionOwner.binFile = true;
    sectionOwner.writer = std::make_unique<dxfWriterBinary>(&sectionBytes);
    t.expect(sectionOwner.writeRawDxfSection(section),
             "legacy profile binary raw section writes");
    std::stringstream sectionRecords(sectionBytes.str());
    dxfReaderBinary sectionReader(&sectionRecords);
    sectionReader.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    const std::vector<int> expectedCodes {0, 2, 260, 482, 0};
    std::size_t index = 0;
    while (sectionReader.readRec(&code)) {
        t.expect(index < expectedCodes.size()
                     && code == expectedCodes[index],
                 "legacy profile binary section framing round-trips");
        ++index;
    }
    t.expect(index == expectedCodes.size(),
             "legacy profile binary section consumes complete frame");

    std::ostringstream safeBytes;
    dxfRW safeOwner("");
    safeOwner.version = DRW::AC1027;
    safeOwner.binFile = true;
    safeOwner.writer = std::make_unique<dxfWriterBinary>(&safeBytes);
    t.expect(!safeOwner.writeRawDxfObject(&object) && safeBytes.str().empty(),
             "standalone-safe binary writer rejects legacy-only double route");
}

void testDxfFacadeClassifierProfile(TestContext& t) {
    const std::string content =
        "0\nSECTION\n2\nCUSTOM_PROFILE\n5\n1A\n260\n7\n"
        "482\n3.5\n0\nENDSEC\n0\nEOF\n";

    ProfileProbeInterface safeInterface;
    dxfRW safeOwner("");
    t.expect(safeOwner.dxfCompatibilityProfile()
                 == dxfRW::DxfCompatibilityProfile::StandaloneSafe,
             "DXF facade defaults to standalone-safe compatibility profile");
    std::string safeContent = content;
    t.expect(safeOwner.readAscii(&safeInterface, false, safeContent),
             "safe profile reaches DXF facade raw section");
    t.expect(safeInterface.sections.size() == 1
                 && safeInterface.sections.front().m_groups.size() == 3
                 && safeInterface.sections.front().m_groups[1].type()
                        == DRW_Variant::STRING
                 && safeInterface.sections.front().m_groups[2].type()
                        == DRW_Variant::STRING,
             "safe facade profile publishes safe raw carrier types");

    ProfileProbeInterface legacyInterface;
    dxfRW legacyOwner("");
    legacyOwner.setDxfCompatibilityProfile(
        dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
    t.expect(legacyOwner.dxfCompatibilityProfile()
                 == dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy,
             "DXF facade legacy profile is explicit and observable");
    std::string legacyContent = content;
    t.expect(legacyOwner.readAscii(&legacyInterface, false, legacyContent),
             "legacy profile reaches DXF facade raw section");
    t.expect(legacyInterface.sections.size() == 1
                 && legacyInterface.sections.front().m_groups.size() == 3
                 && legacyInterface.sections.front().m_groups[1].type()
                        == DRW_Variant::INTEGER
                 && legacyInterface.sections.front().m_groups[2].type()
                        == DRW_Variant::DOUBLE,
             "legacy facade profile publishes matching raw carrier types");
}

void testDxfProfilePromotionPolicy(TestContext& t) {
    dxfRW codec("");
    codec.setBinary(true);
    t.expect(codec.dxfCompatibilityProfile()
                 == dxfRW::DxfCompatibilityProfile::StandaloneSafe,
             "binary-format selection does not silently promote DXF profile");
    codec.setDxfCompatibilityProfile(
        dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
    t.expect(codec.dxfCompatibilityProfile()
                 == dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy,
             "legacy DXF profile requires explicit adapter selection");
    codec.setBinary(false);
    t.expect(codec.dxfCompatibilityProfile()
                 == dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy,
             "format changes do not discard explicit DXF profile");
    codec.setDxfCompatibilityProfile(
        dxfRW::DxfCompatibilityProfile::StandaloneSafe);
    t.expect(codec.dxfCompatibilityProfile()
                 == dxfRW::DxfCompatibilityProfile::StandaloneSafe,
             "adapter can restore standalone-safe DXF profile explicitly");
}

void testDxfProfileMatrix(TestContext& t) {
    struct ProfileCase {
        DxfClassifierProfile profile;
        dxfRW::DxfCompatibilityProfile facadeProfile;
        dxfReader::TYPE code260Type;
        dxfReader::TYPE code482Type;
        bool legacy;
    };
    const ProfileCase cases[] = {
        {DxfClassifierProfile::StandaloneSafe,
         dxfRW::DxfCompatibilityProfile::StandaloneSafe,
         dxfReader::STRING, dxfReader::STRING, false},
        {DxfClassifierProfile::LibreCadMasterLegacy,
         dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy,
         dxfReader::BOOL, dxfReader::DOUBLE, true}};

    for (const ProfileCase &profileCase : cases) {
        std::stringstream asciiRecords("260\n7\n482\n3.5\n");
        dxfReaderAscii asciiReader(&asciiRecords);
        asciiReader.setClassifierProfile(profileCase.profile);
        int code = 0;
        const bool code260Read = asciiReader.readRec(&code);
        t.expect(code260Read && code == 260
                     && asciiReader.type == profileCase.code260Type,
                 "DXF profile matrix agrees on ASCII code 260");
        const bool code482Read = asciiReader.readRec(&code);
        t.expect(code482Read && code == 482
                     && asciiReader.type == profileCase.code482Type,
                 "DXF profile matrix agrees on ASCII code 482");

        if (profileCase.legacy) {
            std::ostringstream binaryBytes;
            dxfWriterBinary binaryWriter(&binaryBytes);
            binaryWriter.setClassifierProfile(profileCase.profile);
            const bool wroteLegacy = binaryWriter.writeBool(260, true)
                && binaryWriter.writeDouble(482, 3.5);
            std::stringstream binaryRecords(binaryBytes.str());
            dxfReaderBinary binaryReader(&binaryRecords);
            binaryReader.setClassifierProfile(profileCase.profile);
            int code = 0;
            t.expect(wroteLegacy
                         && binaryReader.readRec(&code) && code == 260
                         && binaryReader.type == profileCase.code260Type
                         && binaryReader.getBool()
                         && binaryReader.readRec(&code) && code == 482
                         && binaryReader.type == profileCase.code482Type
                         && binaryReader.getDouble() == 3.5,
                     "DXF legacy profile retains explicit binary 260/482 widths");
        } else {
            std::ostringstream rejectedBytes;
            dxfWriterBinary binaryWriter(&rejectedBytes);
            binaryWriter.setClassifierProfile(profileCase.profile);
            t.expect(!binaryWriter.writeInt32(260, 7)
                         && rejectedBytes.str().empty()
                         && binaryWriter.hasWriteError(),
                     "DXF standalone binary writer refuses undocumented 260 width");

            // Deliberately malformed reader input: bypass the writer guard
            // to verify that the binary reader independently refuses to
            // guess a payload width for code 260.
            const unsigned char malformedRecord[] = {
                0x04u, 0x01u, 0x07u, 0x00u, 0x00u, 0x00u};
            std::string malformedBytes(
                reinterpret_cast<const char*>(malformedRecord),
                sizeof(malformedRecord));
            std::stringstream binaryRecords(malformedBytes);
            dxfReaderBinary binaryReader(&binaryRecords);
            binaryReader.setClassifierProfile(profileCase.profile);
            int code = 0;
            t.expect(!binaryReader.readRec(&code) && code == 260
                         && binaryReader.type == dxfReader::INVALID,
                     "DXF standalone binary reader refuses undocumented 260 width");
        }

        dxfRW facade("");
        facade.setDxfCompatibilityProfile(profileCase.facadeProfile);
        t.expect(facade.dxfCompatibilityProfile()
                     == profileCase.facadeProfile,
                 "DXF profile matrix preserves façade selection");
    }
}

void testDxfFacadeProfileReplayAgreement(TestContext& t) {
    struct ReplayCase {
        dxfRW::DxfCompatibilityProfile facadeProfile;
        DxfClassifierProfile readerProfile;
        DRW_Variant code260;
        DRW_Variant code482;
        dxfReader::TYPE code260Type;
        dxfReader::TYPE code482Type;
    };
    const ReplayCase cases[] = {
        {dxfRW::DxfCompatibilityProfile::StandaloneSafe,
         DxfClassifierProfile::StandaloneSafe,
         DRW_Variant(260, std::string("7")),
         DRW_Variant(482, std::string("3.5")), dxfReader::STRING,
         dxfReader::STRING},
        {dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy,
         DxfClassifierProfile::LibreCadMasterLegacy,
         DRW_Variant(260, static_cast<std::int32_t>(7)),
         DRW_Variant(482, 3.5), dxfReader::BOOL, dxfReader::DOUBLE}};

    for (const ReplayCase &replayCase : cases) {
        DRW_RawDxfObject object;
        object.name = "PROFILE_REPLAY";
        object.m_version = DRW::AC1027;
        object.groups = {DRW_Variant(5, std::string("2A")),
                         replayCase.code260,
                         replayCase.code482};
        std::ostringstream objectBytes;
        dxfRW objectWriter("");
        objectWriter.setDxfCompatibilityProfile(replayCase.facadeProfile);
        objectWriter.version = DRW::AC1027;
        objectWriter.binFile = false;
        objectWriter.writer = std::make_unique<dxfWriterAscii>(&objectBytes);
        t.expect(objectWriter.writeRawDxfObject(&object),
                 "profile façade writes matching raw object");
        std::stringstream objectRecords(objectBytes.str());
        dxfReaderAscii objectReader(&objectRecords);
        objectReader.setClassifierProfile(replayCase.readerProfile);
        int code = 0;
        t.expect(objectReader.readRec(&code) && code == 0
                     && objectReader.readRec(&code) && code == 5
                     && objectReader.readRec(&code) && code == 260
                     && objectReader.type == replayCase.code260Type,
                 "profile façade raw object framing and code 260 agree");
        t.expect(objectReader.readRec(&code) && code == 482
                     && objectReader.type == replayCase.code482Type,
                 "profile façade raw object code 482 agrees");

        DRW_RawDxfSection section;
        section.m_name = "PROFILE_REPLAY_SECTION";
        section.m_version = DRW::AC1027;
        section.m_groups = {replayCase.code260,
                            replayCase.code482};
        std::ostringstream sectionBytes;
        dxfRW sectionWriter("");
        sectionWriter.setDxfCompatibilityProfile(replayCase.facadeProfile);
        sectionWriter.version = DRW::AC1027;
        sectionWriter.binFile = false;
        sectionWriter.writer = std::make_unique<dxfWriterAscii>(&sectionBytes);
        t.expect(sectionWriter.writeRawDxfSection(section),
                 "profile façade writes matching raw section");
        std::stringstream sectionRecords(sectionBytes.str());
        dxfReaderAscii sectionReader(&sectionRecords);
        sectionReader.setClassifierProfile(replayCase.readerProfile);
        t.expect(sectionReader.readRec(&code) && code == 0
                     && sectionReader.readRec(&code) && code == 2
                     && sectionReader.readRec(&code) && code == 260
                     && sectionReader.type == replayCase.code260Type
                     && sectionReader.readRec(&code) && code == 482
                     && sectionReader.type == replayCase.code482Type
                     && sectionReader.readRec(&code) && code == 0,
                 "profile façade raw section framing and types agree");
    }

    DRW_RawDxfObject legacyOnly;
    legacyOnly.name = "PROFILE_MISMATCH";
    legacyOnly.m_version = DRW::AC1027;
    legacyOnly.groups = {DRW_Variant(5, std::string("2A")),
                         DRW_Variant(260, static_cast<std::int32_t>(7)),
                         DRW_Variant(482, 3.5)};
    std::ostringstream safeBytes;
    dxfRW safeWriter("");
    safeWriter.version = DRW::AC1027;
    safeWriter.binFile = false;
    safeWriter.writer = std::make_unique<dxfWriterAscii>(&safeBytes);
    t.expect(!safeWriter.writeRawDxfObject(&legacyOnly)
                 && safeBytes.str().empty(),
             "safe façade rejects legacy double raw object transactionally");

    DRW_RawDxfObject safeOnly = legacyOnly;
    safeOnly.groups.back() = DRW_Variant(482, std::string("opaque"));
    std::ostringstream legacyBytes;
    dxfRW legacyWriter("");
    legacyWriter.setDxfCompatibilityProfile(
        dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
    legacyWriter.version = DRW::AC1027;
    legacyWriter.binFile = false;
    legacyWriter.writer = std::make_unique<dxfWriterAscii>(&legacyBytes);
    t.expect(!legacyWriter.writeRawDxfObject(&safeOnly)
                 && legacyBytes.str().empty(),
             "legacy façade rejects safe opaque raw object transactionally");
}

void testDxfProfileDiagnostics(TestContext& t) {
    struct FailureCase {
        dxfRW::DxfCompatibilityProfile facadeProfile;
        const char *value;
    };
    const FailureCase cases[] = {
        {dxfRW::DxfCompatibilityProfile::StandaloneSafe, "not-an-int"},
        {dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy, "opaque"}};
    for (const FailureCase &failureCase : cases) {
        const bool legacy = failureCase.facadeProfile
            == dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy;
        const std::string content = legacy
            ? "0\nSECTION\n2\nPROFILE_FAILURE\n482\nopaque\n"
              "0\nENDSEC\n0\nEOF\n"
            : "0\nSECTION\n2\nPROFILE_FAILURE\n90\nnot-an-int\n"
              "0\nENDSEC\n0\nEOF\n";
        ProfileProbeInterface interface_;
        dxfRW reader("");
        reader.setDxfCompatibilityProfile(failureCase.facadeProfile);
        std::string input = content;
        t.expect(!reader.readAscii(&interface_, false, input)
                     && reader.getError() == DRW::BAD_READ_SECTION,
                 "profile malformed ASCII keeps section error precedence");
        const DRW_OperationDiagnostic diagnostic = reader.getLastDiagnostic();
        t.expect(diagnostic.operation == DRW::OperationKind::Read
                     && diagnostic.phase == DRW::OperationPhase::RawSection
                     && diagnostic.cause == DRW::OperationCause::ReadFailure
                     && diagnostic.code == "read-section",
                 "profile malformed ASCII preserves structured section diagnostic");
        t.expect(interface_.sections.empty() && interface_.objects.empty(),
                 "profile malformed ASCII publishes no callbacks");
    }

    std::ostringstream malformedBytes;
    const unsigned char malformedRecord[] = {
        0xE2u, 0x01u, 0x07u, 0x00u, 0x00u, 0x00u};
    malformedBytes.write(reinterpret_cast<const char*>(malformedRecord),
                          sizeof(malformedRecord));
    t.expect(malformedBytes.good(),
             "profile malformed binary vector is created independently");
    std::stringstream malformedRecords(malformedBytes.str());
    dxfReaderBinary malformedReader(&malformedRecords);
    malformedReader.setClassifierProfile(
        DxfClassifierProfile::LibreCadMasterLegacy);
    int code = 0;
    t.expect(!malformedReader.readRec(&code) && code == 482
                 && malformedReader.type == dxfReader::INVALID,
             "legacy profile rejects malformed binary double width");
}

DRW_RawDxfObject rawBoundaryObject() {
    DRW_RawDxfObject object;
    object.name = "RAW_BOUNDARY";
    object.handle = 0x1Au;
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {
        DRW_Variant(5, std::string("1A")),
        DRW_Variant(260, std::string("2147483647")),
        DRW_Variant(269, std::string("-7")),
        DRW_Variant(482, std::string("3.14")),
        DRW_Variant(998, std::string("opaque-after")),
        DRW_Variant(1004, std::string("AB"))};
    object.rawValues = {"1A", "2147483647", "-7", "3.14",
                        "opaque-after", "AB"};
    return object;
}

bool writeRawBoundaryObject(const DRW_RawDxfObject& source,
                            std::string& output) {
    std::ostringstream stream;
    dxfRW owner("");
    owner.version = DRW::AC1027;
    owner.binFile = false;
    owner.writer = std::make_unique<dxfWriterAscii>(&stream);
    DRW_RawDxfObject object = source;
    const bool written = owner.writeRawDxfObject(&object);
    output = stream.str();
    return written;
}

void testDxfRawBoundaryReplay(TestContext& t) {
    const DRW_RawDxfObject object = rawBoundaryObject();
    std::string output;
    t.expect(writeRawBoundaryObject(object, output),
             "DXF raw boundary object writes through ASCII replay");
    t.expect(!output.empty(), "DXF raw boundary replay commits a record");

    std::stringstream records(output);
    dxfReaderAscii reader(&records);
    const std::vector<int> expectedCodes {0, 5, 260, 269, 482, 998, 1004};
    const std::vector<dxfReader::TYPE> expectedTypes {
        dxfReader::STRING, dxfReader::STRING, dxfReader::STRING,
        dxfReader::STRING, dxfReader::STRING, dxfReader::STRING,
        dxfReader::BINARY};
    const std::vector<std::string> expectedRaw {
        "RAW_BOUNDARY", "1A", "2147483647", "-7", "3.14",
        "opaque-after", "AB"};
    int code = 0;
    std::size_t index = 0;
    while (reader.readRec(&code)) {
        t.expect(index < expectedCodes.size() && code == expectedCodes[index],
                 "DXF raw replay code order matches source");
        t.expect(index < expectedTypes.size() && reader.type == expectedTypes[index],
                 "DXF raw replay type matches canonical classifier");
        t.expect(index < expectedRaw.size() && reader.getRawValue() == expectedRaw[index],
                 "DXF raw replay preserves source spelling");
        ++index;
    }
    t.expect(index == expectedCodes.size(),
             "DXF raw replay parser consumes complete record");

    DRW_RawDxfObject badNumeric = object;
    badNumeric.groups[1] = DRW_Variant(260, static_cast<std::int32_t>(7));
    badNumeric.rawValues[1] = "not-an-int";
    output.clear();
    t.expect(!writeRawBoundaryObject(badNumeric, output)
                 && output.empty(),
             "DXF raw replay rejects malformed typed numeric boundary");

    DRW_RawDxfObject badOpaque = object;
    badOpaque.groups[3] = DRW_Variant(482, static_cast<std::int32_t>(7));
    badOpaque.rawValues[3] = "7";
    output.clear();
    t.expect(!writeRawBoundaryObject(badOpaque, output)
                 && output.empty(),
             "DXF raw replay rejects non-string opaque boundary");

    DRW_RawDxfObject missingHandle = object;
    missingHandle.groups.erase(missingHandle.groups.begin());
    missingHandle.rawValues.erase(missingHandle.rawValues.begin());
    output.clear();
    t.expect(!writeRawBoundaryObject(missingHandle, output)
                 && output.empty(),
             "DXF raw replay rejects a missing self handle");

    DRW_RawDxfObject zeroHandle = object;
    zeroHandle.groups[0] = DRW_Variant(5, std::string("0"));
    zeroHandle.rawValues[0] = "0";
    output.clear();
    t.expect(!writeRawBoundaryObject(zeroHandle, output)
                 && output.empty(),
             "DXF raw replay rejects a zero self handle");

    DRW_RawDxfObject wideHandle = object;
    wideHandle.groups[0] = DRW_Variant(5, std::string("123456789ABCDEF0"));
    wideHandle.rawValues[0] = "123456789ABCDEF0";
    output.clear();
    t.expect(writeRawBoundaryObject(wideHandle, output)
                 && !output.empty(),
             "DXF raw replay accepts a bounded wide self handle");

    ProfileProbeInterface duplicateInterface;
    std::string duplicateContent =
        "0\nSECTION\n2\nOBJECTS\n0\nLOCAL_DUPLICATE\n"
        "5\n1A\n5\n1A\n0\nENDSEC\n0\nEOF\n";
    dxfRW duplicateReader("");
    t.expect(!duplicateReader.readAscii(
                  &duplicateInterface, false, duplicateContent)
                 && duplicateInterface.objects.empty(),
             "DXF raw object capture rejects duplicate self handles");
}

DRW_RawDxfSection rawBoundarySection() {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_RAW_BOUNDARY";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {
        DRW_Variant(260, std::string("2147483647")),
        DRW_Variant(269, std::string("-7")),
        DRW_Variant(482, std::string("3.14")),
        DRW_Variant(998, std::string("opaque-after")),
        DRW_Variant(1004, std::string("AB"))};
    section.m_rawValues = {"2147483647", "-7", "3.14", "opaque-after",
                           "AB"};
    return section;
}

bool writeRawBoundarySection(const DRW_RawDxfSection& source,
                             std::string& output) {
    std::ostringstream stream;
    dxfRW owner("");
    owner.version = DRW::AC1027;
    owner.binFile = false;
    owner.writer = std::make_unique<dxfWriterAscii>(&stream);
    const bool written = owner.writeRawDxfSection(source);
    output = stream.str();
    return written;
}

void testDxfRawSectionBoundaryReplay(TestContext& t) {
    const DRW_RawDxfSection section = rawBoundarySection();
    std::string output;
    t.expect(writeRawBoundarySection(section, output),
             "DXF raw boundary section writes through ASCII replay");
    t.expect(!output.empty(), "DXF raw boundary section commits a record");

    std::stringstream records(output);
    dxfReaderAscii reader(&records);
    const std::vector<int> expectedCodes {0, 2, 260, 269, 482, 998, 1004, 0};
    const std::vector<dxfReader::TYPE> expectedTypes {
        dxfReader::STRING, dxfReader::STRING, dxfReader::STRING,
        dxfReader::STRING, dxfReader::STRING, dxfReader::STRING,
        dxfReader::BINARY, dxfReader::STRING};
    const std::vector<std::string> expectedRaw {
        "SECTION", "LOCAL_RAW_BOUNDARY", "2147483647", "-7", "3.14",
        "opaque-after", "AB", "ENDSEC"};
    int code = 0;
    std::size_t index = 0;
    while (reader.readRec(&code)) {
        t.expect(index < expectedCodes.size() && code == expectedCodes[index],
                 "DXF raw section code order matches framing");
        t.expect(index < expectedTypes.size() && reader.type == expectedTypes[index],
                 "DXF raw section type matches canonical classifier");
        t.expect(index < expectedRaw.size() && reader.getRawValue() == expectedRaw[index],
                 "DXF raw section preserves source spelling");
        ++index;
    }
    t.expect(index == expectedCodes.size(),
             "DXF raw section parser consumes SECTION and ENDSEC");

    DRW_RawDxfSection badNumeric = section;
    badNumeric.m_groups[0] = DRW_Variant(260, static_cast<std::int32_t>(7));
    badNumeric.m_rawValues[0] = "not-an-int";
    output.clear();
    t.expect(!writeRawBoundarySection(badNumeric, output)
                 && output.empty(),
             "DXF raw section rejects malformed typed numeric boundary");

    DRW_RawDxfSection badOpaque = section;
    badOpaque.m_groups[2] = DRW_Variant(482, static_cast<std::int32_t>(7));
    badOpaque.m_rawValues[2] = "7";
    output.clear();
    t.expect(!writeRawBoundarySection(badOpaque, output)
                 && output.empty(),
             "DXF raw section rejects non-string opaque boundary");
}

void testDxfRawSectionCaptureReplay(TestContext& t) {
    const std::string content =
        "0\nSECTION\n2\nLOCAL_CAPTURE\n260\n2147483647\n"
        "269\n-7\n482\n3.5\n1004\nAB\n"
        "0\nENDSEC\n0\nEOF\n";
    const dxfRW::DxfCompatibilityProfile profiles[] = {
        dxfRW::DxfCompatibilityProfile::StandaloneSafe,
        dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy};
    for (const dxfRW::DxfCompatibilityProfile profile : profiles) {
        ProfileProbeInterface interface_;
        dxfRW reader("");
        reader.setDxfCompatibilityProfile(profile);
        std::string input = content;
        t.expect(reader.readAscii(&interface_, false, input)
                     && interface_.sections.size() == 1,
                 "DXF raw section capture publishes one section");
        if (interface_.sections.size() != 1)
            continue;
        const DRW_RawDxfSection& captured = interface_.sections.front();
        t.expect(captured.m_hasRawValues && captured.m_groups.size() == 4
                     && captured.m_rawValues.size() == 4
                     && captured.m_rawValues[0] == "2147483647"
                     && captured.m_rawValues[1] == "-7"
                     && captured.m_rawValues[2] == "3.5"
                     && captured.m_rawValues[3] == "AB",
                 "DXF raw section capture retains source spellings");
        if (captured.m_groups.size() == 4) {
            const bool legacy = profile
                == dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy;
            t.expect(captured.m_groups[2].type()
                         == (legacy ? DRW_Variant::DOUBLE
                                    : DRW_Variant::STRING),
                     "DXF profile capture retains canonical code-482 type");
        }

        std::ostringstream output;
        dxfRW writer("");
        writer.setDxfCompatibilityProfile(profile);
        writer.version = DRW::AC1027;
        writer.binFile = false;
        writer.writer = std::make_unique<dxfWriterAscii>(&output);
        t.expect(writer.writeRawDxfSection(captured),
                 "DXF captured raw section replays through matching profile");
        const std::string replay = output.str();
        t.expect(replay.find("260\n2147483647\n") != std::string::npos
                     && replay.find("269\n-7\n") != std::string::npos
                     && replay.find("482\n3.5\n") != std::string::npos
                     && replay.find("1004\nAB\n") != std::string::npos,
                 "DXF captured raw section replay preserves source text");
    }
}

void testDxfAcdsDataOpaqueSectionCaptureReplay(TestContext& t) {
    // Locally generated, unknown ACDSDATA-shaped tags exercise only the
    // generic raw-section carrier. An ASM_Data record instead requires an
    // emitted modeler owner; check that orphan separately below.
    const std::string content =
        "0\nSECTION\n2\nACDSDATA\n"
        "0\nACDSRECORD\n90\n1\n2\nAcDbDs::ID\n280\n10\n"
        "320\nD2\n2\nOpaqueData\n280\n15\n94\n4\n310\n41424344\n"
        "0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface sourceInterface;
    dxfRW reader("");
    std::string input = content;
    const bool sourceRead = reader.readAscii(
        &sourceInterface, false, input);
    t.expect(sourceRead && sourceInterface.sections.size() == 1,
             "ACDSDATA DXF is delivered through raw-section callback");
    if (!sourceRead || sourceInterface.sections.size() != 1)
        return;

    const DRW_RawDxfSection& captured = sourceInterface.sections.front();
    const std::vector<int> expectedCodes {
        0, 90, 2, 280, 320, 2, 280, 94, 310};
    const std::vector<std::string> expectedRaw {
        "ACDSRECORD", "1", "AcDbDs::ID", "10", "D2", "OpaqueData",
        "15", "4", "41424344"};
    bool payloadMatches = captured.m_name == "ACDSDATA"
        && captured.m_hasRawValues
        && captured.m_groups.size() == expectedCodes.size()
        && captured.m_rawValues == expectedRaw;
    for (std::size_t i = 0;
         payloadMatches && i < expectedCodes.size(); ++i) {
        payloadMatches = captured.m_groups[i].code() == expectedCodes[i];
    }
    t.expect(payloadMatches,
             "ACDSDATA opaque capture preserves ordered tags and raw values");
    t.expect(sourceInterface.storage.mBlock->ent.empty(),
             "orphaned ACDS record creates no typed modeler entity");
    if (!payloadMatches)
        return;

    DRW_RawDxfSection orphanedAsm = captured;
    orphanedAsm.m_groups[5].addString(2, "ASM_Data");
    orphanedAsm.m_rawValues[5] = "ASM_Data";
    std::ostringstream rejected;
    dxfRW rejectingWriter("");
    rejectingWriter.version = DRW::AC1027;
    rejectingWriter.writer = std::make_unique<dxfWriterAscii>(&rejected);
    t.expect(!rejectingWriter.writeRawDxfSection(orphanedAsm)
                 && rejected.str().empty(),
             "orphaned ASM_Data rejects transactionally without weakening owner association");

    std::ostringstream output;
    dxfRW writer("");
    writer.version = DRW::AC1027;
    writer.binFile = false;
    writer.writer = std::make_unique<dxfWriterAscii>(&output);
    const bool replayWritten = writer.writeRawDxfSection(captured);
    std::string replay = output.str() + "0\nEOF\n";
    ProfileProbeInterface replayInterface;
    dxfRW replayReader("");
    const bool replayRead = replayWritten
        && replayReader.readAscii(&replayInterface, false, replay);
    t.expect(replayRead && replayInterface.sections.size() == 1,
             "ACDSDATA opaque section replays and is readable again");
    if (!replayRead || replayInterface.sections.size() != 1)
        return;

    const DRW_RawDxfSection& replayed = replayInterface.sections.front();
    bool replayMatches = replayed.m_name == captured.m_name
        && replayed.m_hasRawValues
        && replayed.m_rawValues == captured.m_rawValues
        && replayed.m_groups.size() == captured.m_groups.size();
    for (std::size_t i = 0;
         replayMatches && i < captured.m_groups.size(); ++i) {
        replayMatches = replayed.m_groups[i].code()
                == captured.m_groups[i].code()
            && replayed.m_groups[i].type()
                == captured.m_groups[i].type();
    }
    t.expect(replayMatches,
             "ACDSDATA raw replay preserves ordered group types and spellings");
    t.expect(replayInterface.storage.mBlock->ent.empty(),
             "ACDSDATA raw replay remains distinct from entity association");
}

DRW_RawDxfObject rawBinaryBoundaryObject() {
    DRW_RawDxfObject object;
    object.name = "RAW_BINARY_BOUNDARY";
    object.handle = 0x2Au;
    object.m_version = DRW::AC1027;
    object.groups = {
        DRW_Variant(5, std::string("2A")),
        DRW_Variant(90, static_cast<std::int32_t>(2147483647)),
        DRW_Variant(91, static_cast<std::int32_t>(-7)),
        DRW_Variant(1004, std::string("ABCD"))};
    return object;
}

bool writeRawBinaryBoundaryObject(const DRW_RawDxfObject& source,
                                  std::string& output) {
    std::ostringstream stream;
    dxfRW owner("");
    owner.version = DRW::AC1027;
    owner.binFile = true;
    owner.writer = std::make_unique<dxfWriterBinary>(&stream);
    DRW_RawDxfObject object = source;
    const bool written = owner.writeRawDxfObject(&object);
    output = stream.str();
    return written;
}

DRW_RawDxfSection rawBinaryBoundarySection() {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_RAW_BINARY";
    section.m_version = DRW::AC1027;
    section.m_groups = {
        DRW_Variant(90, static_cast<std::int32_t>(2147483647)),
        DRW_Variant(91, static_cast<std::int32_t>(-7)),
        DRW_Variant(1004, std::string("ABCD"))};
    return section;
}

bool writeRawBinaryBoundarySection(const DRW_RawDxfSection& source,
                                   std::string& output) {
    std::ostringstream stream;
    dxfRW owner("");
    owner.version = DRW::AC1027;
    owner.binFile = true;
    owner.writer = std::make_unique<dxfWriterBinary>(&stream);
    const bool written = owner.writeRawDxfSection(source);
    output = stream.str();
    return written;
}

void testViewFlagWireKinds(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1014, DRW::AC1015,
                                       DRW::AC1021, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            for (const bool hasUcs : {false, true}) {
                std::ostringstream output;
                dxfRW owner("");
                owner.version = version;
                owner.binFile = binary;
                if (binary)
                    owner.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    owner.writer = std::make_unique<dxfWriterAscii>(&output);
                DRW_View view;
                view.name = "WIRE_VIEW";
                view.hasUCS = hasUcs;
                view.cameraPlottable = version > DRW::AC1018 && !hasUcs;
                view.ucsOrigin = DRW_Coord(11.0, 12.0, 13.0);
                view.m_brightness = version > DRW::AC1018 ? 1.25 : 0.0;
                if (version == DRW::AC1014 && hasUcs) {
                    t.expect(!owner.writeView(&view) && output.str().empty(),
                             "R14 VIEW refuses an associated UCS it cannot preserve");
                    continue;
                }
                t.expect(owner.writeView(&view)
                             && owner.writer->writeString(0, "ENDTAB"),
                         "VIEW flag sentinel writes without a full document");
                std::istringstream input(output.str());
                std::unique_ptr<dxfReader> reader;
                if (binary)
                    reader = std::make_unique<dxfReaderBinary>(&input);
                else
                    reader = std::make_unique<dxfReaderAscii>(&input);
                int code = 0;
                int ucsFlags = 0;
                int cameraFlags = 0;
                int origins = 0;
                int brightness = 0;
                bool ended = false;
                while (reader->readRec(&code)) {
                    if (code == 72) {
                        ++ucsFlags;
                        t.expect(reader->type == dxfReader::INT32
                                     && reader->getInt32() == (hasUcs ? 1 : 0),
                                 "VIEW 72 is a 16-bit integer flag on the wire");
                    } else if (code == 73) {
                        ++cameraFlags;
                        t.expect(reader->type == dxfReader::INT32
                                     && reader->getInt32() == (hasUcs ? 0 : 1),
                                 "VIEW 73 is a 16-bit integer flag on the wire");
                    } else if (code == 110) {
                        ++origins;
                        t.expect(reader->getDouble() == 11.0,
                                 "VIEW flag width preserves following UCS data");
                    } else if (code == 141) {
                        ++brightness;
                        t.expect(reader->getDouble() == 1.25,
                                 "VIEW camera width preserves later light data");
                    } else if (code == 0 && reader->getString() == "ENDTAB") {
                        ended = true;
                        break;
                    }
                }
                const bool modern = version > DRW::AC1018;
                t.expect(ucsFlags == 1 && cameraFlags == (modern ? 1 : 0)
                             && origins == (hasUcs ? 1 : 0)
                             && brightness == (modern ? 1 : 0) && ended,
                         "VIEW flags preserve complete ASCII/binary framing");
            }
        }
    }
}

void testIntegerValuedBooleanWireKinds(TestContext& t) {
    // Preserve integer-valued DXF fields and their following-code framing.
    // DIMASSOC specifically checks that group 70 is trans-space and group 71
    // is the rotated-dimension type.
    for (int kind = 0; kind != 5; ++kind) {
        for (const bool binary : {false, true}) {
            for (const bool flag : {false, true}) {
                std::ostringstream output;
                dxfRW owner("");
                owner.version = kind == 4 ? DRW::AC1021 : DRW::AC1032;
                owner.binFile = binary;
                if (binary)
                    owner.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    owner.writer = std::make_unique<dxfWriterAscii>(&output);
                bool written = false;
                int flagCode = 0;
                int followingCode = 0;
                if (kind < 2) {
                    DRW_PointCloudDef definition;
                    definition.m_kind = kind == 0
                        ? DRW_PointCloudDef::Definition
                        : DRW_PointCloudDef::DefinitionEx;
                    definition.handle = 0x201u;
                    definition.m_isLoaded = flag;
                    definition.m_pointCount = 0x123456789abcdefULL;
                    written = owner.writePointCloudDef(&definition);
                    flagCode = 280;
                    followingCode = 160;
                } else if (kind == 2) {
                    DRW_Section section;
                    section.handle = 0x202u;
                    section.m_kind = DRW_Section::Manager;
                    section.m_isLive = flag;
                    section.m_sectionCount = 1;
                    section.m_sectionHandles.push_back(0x456u);
                    written = owner.writeSection(&section, "SECTIONMANAGER");
                    flagCode = 70;
                    followingCode = 90;
                } else if (kind == 3) {
                    DRW_DimensionAssociation association;
                    association.handle = 0x203u;
                    association.m_isTransSpace = flag;
                    association.m_rotatedDimensionType = 1;
                    association.m_associativityFlags = 1;
                    DRW_DimensionAssociationOsnapRef ref;
                    ref.m_className = "AcDbOsnapPointRef";
                    ref.m_objectHandle = 0x456u;
                    association.m_osnapRefs.push_back(ref);
                    written = owner.writeDimensionAssociation(&association);
                    flagCode = 70;
                    followingCode = 71;
                } else {
                    DRW_MLeader leader;
                    leader.styleRightAttach = 3;
                    leader.styleTextAngleType = 2;
                    DRW_MLeader::ArrowHeadEntry arrow;
                    arrow.dxfIndex = flag ? 1 : 0;
                    arrow.hasDxfIndex = true;
                    arrow.handle.ref = 0x456u;
                    arrow.handle.ref64 = arrow.handle.ref;
                    leader.arrowHeads.push_back(arrow);
                    written = owner.writeMultiLeader(&leader);
                    flagCode = 94;
                    followingCode = 345;
                }
                t.expect(written
                             && owner.writer->writeString(0, "WIRE_END"),
                         "integer-valued Boolean sentinel writes a full record");
                std::istringstream input(output.str());
                std::unique_ptr<dxfReader> reader;
                if (binary)
                    reader = std::make_unique<dxfReaderBinary>(&input);
                else
                    reader = std::make_unique<dxfReaderAscii>(&input);
                int code = 0;
                int seenFlags = 0;
                bool needFollowing = false;
                bool sawFollowing = false;
                bool needAttachmentFollowing = false;
                bool sawAttachment = false;
                bool sawAttachmentFollowing = false;
                bool ended = false;
                while (reader->readRec(&code)) {
                    if (needAttachmentFollowing) {
                        sawAttachmentFollowing = code == 174
                            && reader->getInt32() == 2;
                        t.expect(sawAttachmentFollowing,
                                 "MLEADER 95 width preserves the next attachment tag");
                        needAttachmentFollowing = false;
                    }
                    if (kind == 4 && code == 95) {
                        sawAttachment = reader->type == dxfReader::INT32
                            && reader->getInt32() == 3;
                        t.expect(sawAttachment,
                                 "MLEADER 95 retains its literal 32-bit value");
                        needAttachmentFollowing = true;
                    }
                    if (needFollowing) {
                        t.expect(code == followingCode,
                                 "integer flag width preserves the next group code");
                        const bool valueMatches = kind < 2
                            ? reader->type == dxfReader::INT64
                                && reader->getInt64() == 0x123456789abcdefLL
                            : kind == 2
                                ? reader->type == dxfReader::INT32
                                    && reader->getInt32() == 1
                            : kind == 3
                                ? reader->type == dxfReader::INT32
                                    && reader->getInt32() == 1
                                : reader->type == dxfReader::STRING
                                    && reader->getString()
                                        == "456";
                        t.expect(valueMatches,
                                 "integer flag width preserves the next value");
                        sawFollowing = code == followingCode && valueMatches;
                        needFollowing = false;
                    }
                    if (code == flagCode) {
                        ++seenFlags;
                        t.expect(reader->type == dxfReader::INT32
                                     && reader->getInt32() == (flag ? 1 : 0),
                                 kind == 4
                                     ? "MLEADER code 94 retains its integer index"
                                     : "Boolean-valued integer tag retains its literal value");
                        needFollowing = true;
                    } else if (code == 0 && reader->getString() == "WIRE_END") {
                        ended = true;
                        break;
                    }
                }
                if (seenFlags != 1 || !sawFollowing || !ended)
                    std::cerr << "integer flag framing: kind=" << kind
                              << " binary=" << binary << " flag=" << flag
                              << " flags=" << seenFlags
                              << " next=" << sawFollowing
                              << " end=" << ended << '\n';
                t.expect(seenFlags == 1 && sawFollowing && ended,
                         "integer-valued Boolean preserves ASCII/binary framing");
                if (kind == 4)
                    t.expect(sawAttachment && sawAttachmentFollowing,
                             "MLEADER integer attachment framing is complete");
            }
        }
    }

    const auto verifyDimensionAssociationReferences =
        [&t](bool binary, bool useResolver) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap({
                {0x203u, 0xA03u}, {0x110u, 0xA10u},
                {0x220u, 0xA20u}, {0x330u, 0xA30u}, {0x440u, 0xA40u}});
            if (useResolver) {
                owner.setReferenceResolver([](std::uint32_t source) {
                    switch (source) {
                    case 0x220u: return std::uint32_t{0xB20u};
                    case 0x330u: return std::uint32_t{0xB30u};
                    case 0x440u: return std::uint32_t{0xB40u};
                    default: return source;
                    }
                });
            }
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_DimensionAssociation association;
            association.handle = 0x203u;
            association.parentHandle = 0x110u;
            association.m_dimensionHandle = 0x220u;
            association.m_associativityFlags = 3;
            for (const std::uint32_t handle : {0x330u, 0x440u}) {
                DRW_DimensionAssociationOsnapRef ref;
                ref.m_className = "AcDbOsnapPointRef";
                ref.m_objectHandle = handle;
                association.m_osnapRefs.push_back(ref);
            }
            const bool wrote = owner.writeDimensionAssociation(&association)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote,
                     "DIMASSOC writes after resolving every association handle");
            if (!wrote)
                return;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::uint32_t own = 0;
            std::uint32_t objectOwner = 0;
            std::uint32_t dimension = 0;
            std::vector<std::uint32_t> osnapHandles;
            bool inAssociationBody = false;
            bool ended = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    const std::string recordName = reader->getString();
                    if (recordName == "WIRE_END") {
                        ended = true;
                        break;
                    }
                } else if (code == 5) {
                    own = reader->getHandleString();
                } else if (code == 100) {
                    inAssociationBody = reader->getString() == "AcDbDimAssoc";
                } else if (code == 330) {
                    if (inAssociationBody)
                        dimension = reader->getHandleString();
                    else
                        objectOwner = reader->getHandleString();
                } else if (code == 331) {
                    osnapHandles.push_back(reader->getHandleString());
                }
            }
            const std::vector<std::uint32_t> expectedOsnaps = useResolver
                ? std::vector<std::uint32_t>{0xB30u, 0xB40u}
                : std::vector<std::uint32_t>{0xA30u, 0xA40u};
            t.expect(ended && own == 0xA03u && objectOwner == 0xA10u
                         && dimension == (useResolver ? 0xB20u : 0xA20u)
                         && osnapHandles == expectedOsnaps,
                     useResolver
                         ? "DIMASSOC uses final resolver identities without remapping twice"
                         : "DIMASSOC uses source-handle remaps for identity and links");
        };

    for (const bool binary : {false, true}) {
        verifyDimensionAssociationReferences(binary, false);
        verifyDimensionAssociationReferences(binary, true);

        for (const std::uint32_t missingHandle : {0x220u, 0x440u}) {
            std::ostringstream output;
            output << "sentinel";
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setReferenceResolver([missingHandle](std::uint32_t source) {
                return source == missingHandle ? 0u : source;
            });
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));
            DRW_DimensionAssociation association;
            association.handle = 0x203u;
            association.m_dimensionHandle = 0x220u;
            association.m_associativityFlags = 3;
            for (const std::uint32_t handle : {0x330u, 0x440u}) {
                DRW_DimensionAssociationOsnapRef ref;
                ref.m_className = "AcDbOsnapPointRef";
                ref.m_objectHandle = handle;
                association.m_osnapRefs.push_back(ref);
            }
            t.expect(!owner.writeDimensionAssociation(&association)
                         && output.str() == "sentinel",
                     "DIMASSOC rejects a dropped required link before publishing bytes");
        }
    }
}
}
