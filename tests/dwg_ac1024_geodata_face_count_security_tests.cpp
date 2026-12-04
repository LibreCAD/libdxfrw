// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "drw_objects.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"

class TestableGeoData final : public DRW_GeoData {
public:
    using DRW_GeoData::parseDwg;
};

class DwgGeoDataMeshCountTestAccess {
public:
    static bool parse(TestableGeoData& geoData, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return geoData.parseDwg(DRW::AC1024, &input, handleBits);
    }

    static bool cleared(const DRW_GeoData& geoData) {
        return geoData.handle == 0u && geoData.m_version == 0
            && geoData.m_hostBlockHandle == 0u && geoData.m_points.empty()
            && geoData.m_faces.empty() && geoData.parentHandle == 0u
            && geoData.reactorHandles.empty() && geoData.xDictHandle == 0u;
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kMeshItemLimit = 50000u;
constexpr std::uint32_t kObjectHandle = 0xA100u;
constexpr std::uint32_t kParentHandle = 0xA200u;
constexpr std::uint32_t kHostBlockHandle = 0xA300u;

struct GeoDataObject {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0u};
    std::uint32_t pointCount {0u};
    std::uint64_t pointCountStartBit {0u};
    std::uint64_t pointCountEndBit {0u};
    std::uint32_t faceCount {0u};
    std::uint64_t faceCountStartBit {0u};
    std::uint64_t faceCountEndBit {0u};
    std::uint64_t bodyEndBit {0u};
};

dwgHandle reference(std::uint8_t role, std::uint32_t value) {
    dwgHandle result;
    result.code = value == 0u ? DRW::DwgNullReference : role;
    result.ref = value;
    result.ref64 = value;
    for (std::uint32_t remaining = value; remaining != 0u;
         remaining >>= 8u)
        ++result.size;
    return result;
}

void appendBits(dwgBufferW& destination, const dwgBufferW& source) {
    for (std::uint64_t bit = 0u; bit < source.bitCount(); ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (source.data()[static_cast<std::size_t>(bit / 8u)]
             >> (7u - bit % 8u)) & 1u);
        destination.putBit(value);
    }
}

void appendStringStream(dwgBufferW& object, const dwgBufferW& strings) {
    appendBits(object, strings);
    std::uint64_t encodedStringBits = strings.bitCount();
    while ((encodedStringBits & 7u) != 7u) {
        object.putBit(0u);
        ++encodedStringBits;
    }
    object.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    object.putBit(1u); // R2007+ bounded string stream.
    object.alignToByte();
}

GeoDataObject makeGeoData(std::uint32_t pointCount,
                          std::uint32_t faceCount) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBufferW object(&codec), strings(&codec), handles(&codec);

    object.putObjType(kVersion, DRW_GeoData::kDwgClassNum);
    object.putFixedHandle(0u, 2u, kObjectHandle);
    object.putBitShort(0u); // no EED.
    object.putBitLong(0); // no reactors.
    object.putBit(1u); // no extension dictionary handle follows.

    object.putBitLong(2); // AutoCAD 2010 GEODATA body.
    object.putBitShort(2); // projected grid.
    object.put3BitDouble(DRW_Coord{0.0, 0.0, 0.0}); // design point.
    object.put3BitDouble(DRW_Coord{0.0, 0.0, 0.0}); // reference point.
    object.putBitDouble(1.0); // horizontal scale.
    object.putBitLong(6); // meters.
    object.putBitDouble(1.0); // vertical scale.
    object.putBitLong(6); // meters.
    object.put3BitDouble(DRW_Coord{0.0, 0.0, 1.0}); // up direction.
    object.put2RawDouble(DRW_Coord{0.0, 1.0, 0.0}); // north direction.
    object.putBitLong(1); // no scale estimation.
    object.putBitDouble(1.0); // user scale.
    object.putBit(0u); // sea-level correction disabled.
    object.putBitDouble(0.0); // sea-level elevation.
    object.putBitDouble(0.0); // projection radius.

    // GEODATA's five TV fields are in the R2007+ string stream.
    for (int field = 0; field < 5; ++field)
        strings.putVariableText(kVersion, std::string());

    GeoDataObject result;
    result.pointCount = pointCount;
    result.pointCountStartBit = object.bitCount();
    object.putBitLong(static_cast<std::int32_t>(pointCount));
    result.pointCountEndBit = object.bitCount();
    for (std::uint32_t index = 0u; index < pointCount; ++index) {
        const double x = static_cast<double>(index);
        object.put2RawDouble(DRW_Coord{x, 0.0, 0.0});
        object.put2RawDouble(DRW_Coord{x, 1.0, 0.0});
    }

    result.faceCount = faceCount;
    result.faceCountStartBit = object.bitCount();
    object.putBitLong(static_cast<std::int32_t>(faceCount));
    result.faceCountEndBit = object.bitCount();
    for (std::uint32_t index = 0u; index < faceCount; ++index) {
        object.putBitLong(0);
        object.putBitLong(1);
        object.putBitLong(2);
    }

    // AC1024 includes the target-version-gated fixed CIVIL tail.
    object.putBit(1u); // has civil data.
    object.putBit(0u); // reserved.
    for (int value = 0; value < 4; ++value)
        object.putRawDouble(0.0);
    object.putBitLong(0);
    object.putBitLong(0);
    object.put2RawDouble(DRW_Coord{0.0, 0.0, 0.0});
    object.put2RawDouble(DRW_Coord{0.0, 0.0, 0.0});
    object.putBit(0u);
    object.putBitDouble(0.0);
    object.putBitDouble(0.0);
    object.putBitLong(1);
    object.putBitDouble(1.0);
    object.putBit(0u);
    object.putBitDouble(0.0);
    object.putBitDouble(0.0);
    object.alignToByte();
    result.bodyEndBit = object.bitCount();

    appendStringStream(object, strings);
    handles.putHandle(reference(DRW::DwgSoftPointer, kParentHandle));
    handles.putHandle(reference(DRW::DwgSoftPointer, kHostBlockHandle));
    handles.alignToByte();
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());

    if (!object.isGood() || !strings.isGood() || !handles.isGood())
        return {};
    result.bytes = object.data();
    return result;
}

bool verifyCivilTailAndAlignment(dwgBuffer& input,
                                 std::uint64_t bodyEndBit) {
    if (input.getBit() != 1u || input.getBit() != 0u)
        return false;
    for (int value = 0; value < 4; ++value) {
        if (input.getRawDouble() != 0.0)
            return false;
    }
    if (input.getBitLong() != 0 || input.getBitLong() != 0)
        return false;
    for (int pair = 0; pair < 2; ++pair) {
        if (input.getRawDouble() != 0.0 || input.getRawDouble() != 0.0)
            return false;
    }
    if (input.getBit() != 0u || input.getBitDouble() != 0.0
        || input.getBitDouble() != 0.0 || input.getBitLong() != 1
        || input.getBitDouble() != 1.0 || input.getBit() != 0u
        || input.getBitDouble() != 0.0 || input.getBitDouble() != 0.0)
        return false;
    while (input.getPosition() * 8u + input.getBitPos() < bodyEndBit) {
        if (input.getBit() != 0u)
            return false;
    }
    return input.isGood()
        && input.getPosition() * 8u + input.getBitPos() == bodyEndBit;
}

bool verifyCompleteFaceRun(const GeoDataObject& source) {
    if (source.faceCount != kMeshItemLimit + 1u
        || source.faceCountStartBit >= source.faceCountEndBit
        || source.faceCountEndBit >= source.bodyEndBit
        || source.handleBits % 8u != 0u
        || source.bytes.empty())
        return false;

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    if (!input.setPosition(source.faceCountStartBit / 8u))
        return false;
    input.setBitPos(static_cast<std::uint8_t>(source.faceCountStartBit % 8u));
    if (input.getBitLong() != static_cast<std::int32_t>(source.faceCount)
        || input.getPosition() * 8u + input.getBitPos()
               != source.faceCountEndBit)
        return false;
    for (std::uint32_t index = 0u; index < source.faceCount; ++index) {
        if (input.getBitLong() != 0 || input.getBitLong() != 1
            || input.getBitLong() != 2 || !input.isGood())
            return false;
    }
    return verifyCivilTailAndAlignment(input, source.bodyEndBit);
}

bool verifyCompletePointRun(const GeoDataObject& source) {
    if (source.pointCount != kMeshItemLimit + 1u
        || source.pointCountStartBit >= source.pointCountEndBit
        || source.pointCountEndBit >= source.bodyEndBit
        || source.handleBits % 8u != 0u || source.bytes.empty())
        return false;

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    if (!input.setPosition(source.pointCountStartBit / 8u))
        return false;
    input.setBitPos(static_cast<std::uint8_t>(source.pointCountStartBit % 8u));
    if (input.getBitLong() != static_cast<std::int32_t>(source.pointCount)
        || input.getPosition() * 8u + input.getBitPos()
               != source.pointCountEndBit)
        return false;
    for (std::uint32_t index = 0u; index < source.pointCount; ++index) {
        const DRW_Coord sourcePoint = input.get2RawDouble();
        const DRW_Coord destinationPoint = input.get2RawDouble();
        const double expectedX = static_cast<double>(index);
        if (!input.isGood() || sourcePoint.x != expectedX
            || sourcePoint.y != 0.0 || destinationPoint.x != expectedX
            || destinationPoint.y != 1.0)
            return false;
    }
    return input.getBitLong() == 0 && input.isGood()
        && verifyCivilTailAndAlignment(input, source.bodyEndBit);
}

bool parse(TestableGeoData& geoData, const GeoDataObject& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    return DwgGeoDataMeshCountTestAccess::parse(
        geoData, input, source.handleBits);
}

} // namespace

int runFaceCount() {
    const GeoDataObject valid = makeGeoData(3u, 1u);
    const GeoDataObject oversized = makeGeoData(3u, kMeshItemLimit + 1u);
    if (valid.bytes.empty() || oversized.bytes.empty()
        || !verifyCompleteFaceRun(oversized)) {
        std::cerr << "generated AC1024 GEODATA face-count controls are invalid\n";
        return 1;
    }

    TestableGeoData geoData;
    if (!parse(geoData, valid) || geoData.handle != kObjectHandle
        || geoData.m_version != 2
        || geoData.m_hostBlockHandle != kHostBlockHandle
        || geoData.m_points.size() != 3u || geoData.m_faces.size() != 1u
        || geoData.m_faces[0].m_index1 != 0
        || geoData.m_faces[0].m_index2 != 1
        || geoData.m_faces[0].m_index3 != 2) {
        std::cerr << "valid AC1024 GEODATA one-face control failed\n";
        return 2;
    }

    if (parse(geoData, oversized)
        || !DwgGeoDataMeshCountTestAccess::cleared(geoData)) {
        std::cerr << "GEODATA parser did not refuse over-limit face count and reset\n";
        return 3;
    }
    if (!parse(geoData, valid) || geoData.handle != kObjectHandle
        || geoData.m_faces.size() != 1u
        || geoData.m_faces[0].m_index2 != 1) {
        std::cerr << "GEODATA corrected same-object retry failed\n";
        return 4;
    }

    std::cout << "AC1024 GEODATA complete face-count guard and retry: PASS "
              << "faces=" << oversized.faceCount
              << " bodyBytes=" << (oversized.bodyEndBit + 7u) / 8u
              << " objectBytes=" << oversized.bytes.size()
              << "\n";
    return 0;
}

int runPointCount() {
    const GeoDataObject valid = makeGeoData(3u, 1u);
    const GeoDataObject oversized = makeGeoData(kMeshItemLimit + 1u, 0u);
    if (valid.bytes.empty() || oversized.bytes.empty()
        || !verifyCompletePointRun(oversized)) {
        std::cerr << "generated AC1024 GEODATA point-count controls are invalid\n";
        return 1;
    }

    TestableGeoData geoData;
    if (!parse(geoData, valid) || geoData.handle != kObjectHandle
        || geoData.m_version != 2 || geoData.m_points.size() != 3u
        || geoData.m_faces.size() != 1u) {
        std::cerr << "valid AC1024 GEODATA mesh control did not parse\n";
        return 2;
    }

    if (parse(geoData, oversized)
        || !DwgGeoDataMeshCountTestAccess::cleared(geoData)) {
        std::cerr << "GEODATA parser did not refuse over-limit point count and reset\n";
        return 3;
    }
    if (!parse(geoData, valid) || geoData.handle != kObjectHandle
        || geoData.m_points.size() != 3u || geoData.m_faces.size() != 1u) {
        std::cerr << "GEODATA corrected same-object point-count retry failed\n";
        return 4;
    }

    std::cout << "AC1024 GEODATA complete point-count guard and retry: PASS "
              << "points=" << oversized.pointCount
              << " bodyBytes=" << (oversized.bodyEndBit + 7u) / 8u
              << " objectBytes=" << oversized.bytes.size() << "\n";
    return 0;
}

int main(int argc, char** argv) {
    return argc > 1 && std::string(argv[1]) == "--point-count"
        ? runPointCount() : runFaceCount();
}
