// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

#include "drw_entities.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kMaxSplineItems = 1000000u;
constexpr std::uint32_t kDegree = 1u;
constexpr std::uint32_t kKnotCount = kMaxSplineItems;
constexpr std::uint32_t kMaximumValidControlCount =
    kKnotCount - kDegree - 1u;
constexpr std::uint32_t kOverLimitControlCount = kMaxSplineItems + 1u;

struct SplineBody {
    std::vector<std::uint8_t> bytes;
    std::uint64_t bitCount{0u};
    std::uint64_t controlCountStartBit{0u};
    std::uint64_t controlCountEndBit{0u};
};

class TestableSplineBody final : public DRW_Spline {
public:
    bool parse(dwgBuffer& input, std::uint64_t bodyEndBit) {
        if (bodyEndBit > UINT32_MAX)
            return false;
        objSize = static_cast<std::uint32_t>(bodyEndBit);
        dwgDataEndBit = bodyEndBit;
        return parseDwgSplineBody(kVersion, &input);
    }
};

SplineBody makeMaximumValidSplineBody() {
    dwgBufferW body;
    body.putBitLong(1); // Control-point and knot scenario.
    body.putBitLong(static_cast<std::int32_t>(kDegree));
    body.putBoolBit(false); // Rational.
    body.putBoolBit(false); // Closed.
    body.putBoolBit(false); // Periodic.
    body.putBitDouble(0.000001); // Knot tolerance.
    body.putBitDouble(0.000001); // Control-point tolerance.
    body.putBitLong(static_cast<std::int32_t>(kKnotCount));
    const std::uint64_t countStartBit = body.bitCount();
    body.putBitLong(static_cast<std::int32_t>(kMaximumValidControlCount));
    const std::uint64_t countEndBit = body.bitCount();
    body.putBoolBit(false); // No control-point weights.

    // For degree one, knotCount == controlCount + degree + 1. This is the
    // largest valid control-point count while both counts stay within the
    // reader's one-million-item bound.
    for (std::uint32_t i = 0u; i < kKnotCount; ++i)
        body.putBitDouble(static_cast<double>(i));
    for (std::uint32_t i = 0u; i < kMaximumValidControlCount; ++i)
        body.put3BitDouble(DRW_Coord(0.0, 0.0, 0.0));

    SplineBody result;
    result.bytes = body.data();
    result.bitCount = body.bitCount();
    result.controlCountStartBit = countStartBit;
    result.controlCountEndBit = countEndBit;
    return body.isGood() && countStartBit < countEndBit
        ? result : SplineBody{};
}

bool scanSplineBody(const SplineBody& body, std::uint32_t encodedControlCount,
                    std::uint32_t physicalControlCount) {
    dwgBuffer input(body.bytes.data(), body.bytes.size());
    if (input.getBitLong() != 1
        || input.getBitLong() != static_cast<std::int32_t>(kDegree)
        || input.getBit() != 0u || input.getBit() != 0u || input.getBit() != 0u
        || input.getBitDouble() != 0.000001
        || input.getBitDouble() != 0.000001
        || input.getBitLong() != static_cast<std::int32_t>(kKnotCount))
        return false;
    const std::uint64_t countStart =
        input.getPosition() * 8u + input.getBitPos();
    if (countStart != body.controlCountStartBit
        || input.getBitLong() != static_cast<std::int32_t>(encodedControlCount)
        || input.getPosition() * 8u + input.getBitPos()
               != body.controlCountEndBit
        || input.getBit() != 0u)
        return false;

    for (std::uint32_t i = 0u; i < kKnotCount; ++i) {
        if (input.getBitDouble() != static_cast<double>(i) || !input.isGood())
            return false;
    }
    for (std::uint32_t i = 0u; i < physicalControlCount; ++i) {
        const DRW_Coord point = input.get3BitDouble();
        if (!input.isGood() || point.x != 0.0 || point.y != 0.0
            || point.z != 0.0)
            return false;
    }
    return input.isGood()
        && input.getPosition() * 8u + input.getBitPos() == body.bitCount;
}

bool patchBitLong(std::vector<std::uint8_t>& bytes,
                  std::uint64_t startBit, std::uint32_t value,
                  std::uint64_t expectedEndBit) {
    dwgBufferW encoded;
    encoded.putBitLong(static_cast<std::int32_t>(value));
    if (!encoded.isGood() || encoded.bitCount() != expectedEndBit - startBit)
        return false;
    dwgBuffer bits(encoded.data().data(), encoded.data().size());
    for (std::uint64_t i = 0u; i < encoded.bitCount(); ++i) {
        const std::uint64_t targetBit = startBit + i;
        const std::size_t byteIndex = static_cast<std::size_t>(targetBit / 8u);
        if (byteIndex >= bytes.size())
            return false;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(targetBit & 7u)));
        if (bits.getBit() != 0u)
            bytes[byteIndex] = static_cast<std::uint8_t>(bytes[byteIndex] | mask);
        else
            bytes[byteIndex] = static_cast<std::uint8_t>(bytes[byteIndex] & ~mask);
    }
    return bits.isGood();
}

bool sameParsedSpline(const TestableSplineBody& spline) {
    return spline.m_scenario == 1 && spline.degree == 1
        && spline.nknots == static_cast<std::int32_t>(kKnotCount)
        && spline.ncontrol
               == static_cast<std::int32_t>(kMaximumValidControlCount)
        && spline.nfit == 0 && spline.knotslist.size() == kKnotCount
        && spline.controllist.size() == kMaximumValidControlCount
        && !spline.controllist.empty() && spline.controllist.front()
        && spline.controllist.back()
        && spline.controllist.front()->x == 0.0
        && spline.controllist.back()->x == 0.0;
}

bool runControlCountCase() {
    const SplineBody positive = makeMaximumValidSplineBody();
    if (positive.bytes.empty() || positive.bitCount == 0u
        || !scanSplineBody(positive, kMaximumValidControlCount,
                           kMaximumValidControlCount))
        return false;

    TestableSplineBody spline;
    dwgBuffer positiveInput(positive.bytes.data(), positive.bytes.size());
    if (!spline.parse(positiveInput, positive.bitCount)
        || !positiveInput.isGood()
        || positiveInput.getPosition() * 8u + positiveInput.getBitPos()
               != positive.bitCount
        || !sameParsedSpline(spline))
        return false;

    SplineBody mutation = positive;
    if (!patchBitLong(mutation.bytes, mutation.controlCountStartBit,
                      kOverLimitControlCount, mutation.controlCountEndBit)
        || !scanSplineBody(mutation, kOverLimitControlCount,
                           kMaximumValidControlCount))
        return false;

    std::size_t changedBits = 0u;
    for (std::uint64_t bit = 0u; bit < positive.bitCount; ++bit) {
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        const bool before =
            (positive.bytes[static_cast<std::size_t>(bit / 8u)] & mask) != 0u;
        const bool after =
            (mutation.bytes[static_cast<std::size_t>(bit / 8u)] & mask) != 0u;
        if (before != after) {
            if (bit < positive.controlCountStartBit
                || bit >= positive.controlCountEndBit)
                return false;
            ++changedBits;
        }
    }
    if (changedBits == 0u)
        return false;

    dwgBuffer malformedInput(mutation.bytes.data(), mutation.bytes.size());
    if (spline.parse(malformedInput, mutation.bitCount)
        || !malformedInput.isGood()
        || malformedInput.getPosition() * 8u + malformedInput.getBitPos()
               != positive.controlCountStartBit
        || !sameParsedSpline(spline))
        return false;

    dwgBuffer retryInput(positive.bytes.data(), positive.bytes.size());
    if (!spline.parse(retryInput, positive.bitCount) || !retryInput.isGood()
        || !sameParsedSpline(spline))
        return false;

    std::cout << "AC1024 SPLINE control-point count and retry: PASS "
              << "positiveCount=" << kMaximumValidControlCount
              << " mutatedCount=" << kOverLimitControlCount
              << " objectBytes=" << positive.bytes.size()
              << " changedCountBits=" << changedBits << '\n';
    return true;
}

} // namespace

int main() {
    return runControlCountCase() ? 0 : 1;
}
