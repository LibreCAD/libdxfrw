// SPDX-License-Identifier: GPL-2.0-or-later
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

#include "drw_objects.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"

class DwgBlockOwnershipTestAccess {
public:
    static bool parseCommon(DRW_SpatialFilter& filter, dwgBuffer& body,
                            dwgBuffer& strings, std::uint32_t handleBits) {
        return filter.DRW_TableEntry::parseDwg(
            DRW::AC1024, &body, &strings, handleBits);
    }

    static bool parse(DRW_SpatialFilter& filter, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return filter.parseDwg(DRW::AC1024, &input, handleBits);
    }

    static std::uint32_t objectSize(const DRW_SpatialFilter& filter) {
        return filter.objSize;
    }

    static std::size_t pointCount(const DRW_SpatialFilter& filter) {
        return filter.m_boundaryPoints.size();
    }

    static std::uint32_t firstHandle(const DRW_SpatialFilter& filter) {
        return filter.handle;
    }

    static bool cleared(const DRW_SpatialFilter& filter) {
        return filter.handle == 0u && filter.name.empty()
            && filter.m_boundaryPoints.empty()
            && filter.reactorHandles.empty() && filter.parentHandle == 0u
            && filter.xDictHandle == 0u && filter.m_inverseInsertTransform.empty()
            && filter.m_insertTransform.empty();
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kPointCountGuard = 10000u;
constexpr std::uint32_t kObjectHandle = 0x600u;
constexpr double kPi = 3.141592653589793238462643383279502884;

struct SpatialFilterObject {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0u};
    std::uint32_t pointCount {0u};
    std::uint64_t bodyEndBit {0u};
    std::uint64_t handleStartBit {0u};
};

DRW_Coord pointAt(std::uint32_t index, std::uint32_t pointCount) {
    if (pointCount == 4u) {
        const DRW_Coord square[] = {
            DRW_Coord{0.0, 0.0, 0.0}, DRW_Coord{1.0, 0.0, 0.0},
            DRW_Coord{1.0, 1.0, 0.0}, DRW_Coord{0.0, 1.0, 0.0}
        };
        return square[index];
    }
    const double angle = 2.0 * kPi * static_cast<double>(index)
        / static_cast<double>(pointCount);
    return DRW_Coord{std::cos(angle), std::sin(angle), 0.0};
}

dwgHandle reference(std::uint8_t role, std::uint32_t value) {
    dwgHandle result;
    result.code = value == 0u ? DRW::DwgNullReference : role;
    result.size = 0u;
    result.ref = value;
    result.ref64 = value;
    for (std::uint32_t remaining = value; remaining != 0u;
         remaining >>= 8u)
        ++result.size;
    return result;
}

void appendBits(dwgBufferW& destination, const dwgBufferW& source) {
    const std::uint64_t bitCount = source.bitCount();
    for (std::uint64_t bit = 0u; bit < bitCount; ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (source.data()[static_cast<std::size_t>(bit / 8u)]
             >> (7u - bit % 8u)) & 1u);
        destination.putBit(value);
    }
}

void appendEmptyStringStream(dwgBufferW& object) {
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0u);
    object.putRawShort16(7u);
    object.putBit(1u);
    object.alignToByte();
}

SpatialFilterObject makeSpatialFilter(std::uint32_t pointCount) {
    dwgBufferW object;
    dwgBufferW body;
    dwgBufferW handles;

    body.putBitShort(static_cast<std::int32_t>(pointCount));
    for (std::uint32_t index = 0u; index < pointCount; ++index) {
        const DRW_Coord point = pointAt(index, pointCount);
        body.putRawDouble(point.x);
        body.putRawDouble(point.y);
    }
    body.put3BitDouble(DRW_Coord{0.0, 0.0, 1.0}); // extrusion
    body.put3BitDouble(DRW_Coord{0.0, 0.0, 0.0}); // clip-bound origin
    body.putBitShort(0); // display boundary off
    body.putBitShort(0); // front clip off
    body.putBitShort(0); // back clip off
    for (int value = 0; value < 24; ++value)
        body.putBitDouble(0.0); // inverse and forward 4x3 transforms

    object.putObjType(kVersion, 0u); // direct parser body control; dispatch is not under test
    object.putFixedHandle(0u, 2u, kObjectHandle);
    object.putBitShort(0u); // EED terminator
    object.putBitLong(0); // no reactors
    object.putBit(1u); // XDictionary absent
    appendBits(object, body);
    object.alignToByte();
    const std::uint64_t bodyEndBit = object.bitCount();
    appendEmptyStringStream(object);
    const std::uint64_t handleStartBit = object.bitCount();

    handles.putHandle(reference(DRW::DwgNullReference, 0u)); // parent
    handles.alignToByte();

    SpatialFilterObject result;
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    result.pointCount = pointCount;
    result.bodyEndBit = bodyEndBit;
    result.handleStartBit = handleStartBit;
    object.putBytes(handles.data().data(), handles.size());
    result.bytes = object.data();
    return result;
}

bool inspectPointsAndHandles(const SpatialFilterObject& source,
                             std::uint64_t& remainingBytes,
                             std::uint64_t& objectBytesAfterCount) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    dwgBuffer strings = body;
    DRW_SpatialFilter common;
    if (!DwgBlockOwnershipTestAccess::parseCommon(
            common, body, strings, source.handleBits))
        return false;

    const std::uint32_t objectSize =
        DwgBlockOwnershipTestAccess::objectSize(common);
    if (!body.isGood() || objectSize != source.handleStartBit
        || source.bodyEndBit > objectSize)
        return false;
    const std::int32_t count = body.getBitShort();
    const std::uint64_t countEndBit =
        body.getPosition() * 8u + body.getBitPos();
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(source.bytes.size()) * 8u;
    const int available = body.numRemainingBytes();
    remainingBytes = available < 0 ? 0u : static_cast<std::uint64_t>(available);
    const std::uint64_t minimumPointBits =
        static_cast<std::uint64_t>(source.pointCount) * 128u;
    if (!body.isGood() || count != static_cast<std::int32_t>(kPointCountGuard + 1u)
        || source.pointCount != kPointCountGuard + 1u
        || countEndBit >= source.bodyEndBit
        || source.bodyEndBit - countEndBit < minimumPointBits
        || remainingBytes < static_cast<std::uint64_t>(source.pointCount) * 16u
        || source.handleBits % 8u != 0u
        || source.handleStartBit + source.handleBits != totalBits)
        return false;
    objectBytesAfterCount = (source.bodyEndBit - countEndBit) / 8u;

    for (std::uint32_t index = 0u; index < source.pointCount; ++index) {
        const double x = body.getRawDouble();
        const double y = body.getRawDouble();
        const DRW_Coord expected = pointAt(index, source.pointCount);
        if (!body.isGood() || x != expected.x || y != expected.y)
            return false;
    }
    const DRW_Coord normal = body.get3BitDouble();
    const DRW_Coord origin = body.get3BitDouble();
    if (!body.isGood() || normal.x != 0.0 || normal.y != 0.0
        || normal.z != 1.0 || origin.x != 0.0 || origin.y != 0.0
        || origin.z != 0.0 || body.getBitShort() != 0
        || body.getBitShort() != 0 || body.getBitShort() != 0)
        return false;
    for (int value = 0; value < 24; ++value) {
        if (body.getBitDouble() != 0.0)
            return false;
    }
    while (body.getPosition() * 8u + body.getBitPos() < source.bodyEndBit) {
        if (body.getBit() != 0u)
            return false;
    }
    if (!body.isGood()
        || body.getPosition() * 8u + body.getBitPos() != source.bodyEndBit)
        return false;

    dwgBuffer handles(source.bytes.data(), source.bytes.size(), &codec);
    if (!handles.setPosition(source.handleStartBit / 8u))
        return false;
    handles.setBitPos(static_cast<std::uint8_t>(source.handleStartBit % 8u));
    const dwgHandle parent = handles.getHandle();
    return handles.isGood() && parent.ref64 == 0u
        && handles.getPosition() * 8u + handles.getBitPos() == totalBits;
}

bool parse(DRW_SpatialFilter& filter, const SpatialFilterObject& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    const bool parsed = DwgBlockOwnershipTestAccess::parse(
        filter, input, source.handleBits);
    if (!parsed || !input.isGood())
        std::cerr << "SPATIAL_FILTER parser rejected generated control\n";
    return parsed && input.isGood();
}

} // namespace

int main() {
    const SpatialFilterObject valid = makeSpatialFilter(4u);
    DRW_SpatialFilter filter;
    if (!parse(filter, valid)
        || DwgBlockOwnershipTestAccess::pointCount(filter) != 4u
        || DwgBlockOwnershipTestAccess::firstHandle(filter) != kObjectHandle) {
        std::cerr << "valid AC1024 SPATIAL_FILTER count control failed\n";
        return 1;
    }

    const SpatialFilterObject oversized =
        makeSpatialFilter(kPointCountGuard + 1u);
    std::uint64_t remainingBytes = 0u;
    std::uint64_t objectBytesAfterCount = 0u;
    if (!inspectPointsAndHandles(oversized, remainingBytes,
                                 objectBytesAfterCount)) {
        std::cerr << "independent prefix probe did not verify the exact "
                  << "over-limit SPATIAL_FILTER point count and complete body; "
                  << "bytes=" << remainingBytes << " object-bytes="
                  << objectBytesAfterCount << '\n';
        return 2;
    }

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer malformed(oversized.bytes.data(), oversized.bytes.size(),
                        &codec);
    if (DwgBlockOwnershipTestAccess::parse(filter, malformed,
                                          oversized.handleBits)
        || malformed.isGood()
        || !DwgBlockOwnershipTestAccess::cleared(filter)) {
        std::cerr << "over-limit AC1024 SPATIAL_FILTER point count was not "
                  << "refused/reset\n";
        return 3;
    }

    if (!parse(filter, valid)
        || DwgBlockOwnershipTestAccess::pointCount(filter) != 4u
        || DwgBlockOwnershipTestAccess::firstHandle(filter) != kObjectHandle) {
        std::cerr << "corrected AC1024 SPATIAL_FILTER same-instance retry failed\n";
        return 4;
    }

    std::cout << "AC1024 generated SPATIAL_FILTER point count "
              << (kPointCountGuard + 1u) << " exceeds the reader guard "
              << kPointCountGuard << " with " << remainingBytes
              << " bytes and " << objectBytesAfterCount
              << " object bytes available; complete point body; reset/retry PASS\n";
    return 0;
}
