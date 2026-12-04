// SPDX-License-Identifier: GPL-2.0-or-later
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

#include "drw_entities.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"

class TestableSplineBody : public DRW_Spline {
public:
    bool parseBody(dwgBuffer& input, std::uint64_t bodyEndBit) {
        if (bodyEndBit > UINT32_MAX)
            return false;
        objSize = static_cast<std::uint32_t>(bodyEndBit);
        dwgDataEndBit = bodyEndBit;
        return parseDwgSplineBody(DRW::AC1024, &input);
    }
};

namespace {

constexpr std::uint32_t kKnotCountLimit = 1000000u;
constexpr std::uint32_t kOversizedKnotCount = kKnotCountLimit + 1u;
constexpr std::uint32_t kOversizedControlCount = kOversizedKnotCount - 2u;

struct SplineBody {
    std::vector<std::uint8_t> bytes;
    std::uint64_t bitCount{0u};
    std::uint64_t knotCountStartBit{0u};
    std::uint64_t knotCountEndBit{0u};
    std::uint32_t knotCount{0u};
    std::uint32_t controlCount{0u};
};

SplineBody makeSplineBody(bool overLimit) {
    const std::uint32_t knotCount = overLimit ? kOversizedKnotCount : 4u;
    const std::uint32_t controlCount = overLimit ? kOversizedControlCount : 2u;
    dwgBufferW body;
    body.putBitLong(1); // Control-point and knot scenario.
    body.putBitLong(1); // Degree.
    body.putBoolBit(false); // Rational.
    body.putBoolBit(false); // Closed.
    body.putBoolBit(false); // Periodic.
    body.putBitDouble(0.000001); // Knot tolerance.
    body.putBitDouble(0.000001); // Control-point tolerance.
    const std::uint64_t knotCountStartBit = body.bitCount();
    body.putBitLong(static_cast<std::int32_t>(knotCount));
    const std::uint64_t knotCountEndBit = body.bitCount();
    body.putBitLong(static_cast<std::int32_t>(controlCount));
    body.putBoolBit(false); // No control-point weights.

    if (overLimit) {
        // Strictly increasing knots make this a structurally consistent
        // degree-one B-spline: knot count = control count + degree + 1.
        for (std::uint32_t i = 0u; i < knotCount; ++i)
            body.putBitDouble(static_cast<double>(i));
        for (std::uint32_t i = 0u; i < controlCount; ++i)
            body.put3BitDouble(DRW_Coord(0.0, 0.0, 0.0));
    } else {
        for (const double knot : {0.0, 0.0, 1.0, 1.0})
            body.putBitDouble(knot);
        body.put3BitDouble(DRW_Coord(0.0, 0.0, 0.0));
        body.put3BitDouble(DRW_Coord(2.0, 0.0, 0.0));
    }

    SplineBody result;
    result.bytes = body.data();
    result.bitCount = body.bitCount();
    result.knotCountStartBit = knotCountStartBit;
    result.knotCountEndBit = knotCountEndBit;
    result.knotCount = knotCount;
    result.controlCount = controlCount;
    return result;
}

bool verifyCompleteOversizedBody(const SplineBody& source) {
    if (source.knotCount != kOversizedKnotCount
        || source.controlCount != kOversizedControlCount
        || source.knotCount != source.controlCount + 2u
        || source.knotCountStartBit >= source.knotCountEndBit
        || source.knotCountEndBit >= source.bitCount)
        return false;

    dwgBuffer input(source.bytes.data(), source.bytes.size());
    if (input.getBitLong() != 1 || input.getBitLong() != 1
        || input.getBit() != 0u || input.getBit() != 0u || input.getBit() != 0u
        || input.getBitDouble() != 0.000001
        || input.getBitDouble() != 0.000001
        || input.getPosition() * 8u + input.getBitPos()
               != source.knotCountStartBit
        || input.getBitLong() != static_cast<std::int32_t>(source.knotCount)
        || input.getPosition() * 8u + input.getBitPos()
               != source.knotCountEndBit
        || input.getBitLong() != static_cast<std::int32_t>(source.controlCount)
        || input.getBit() != 0u || !input.isGood())
        return false;

    for (std::uint32_t i = 0u; i < source.knotCount; ++i) {
        if (input.getBitDouble() != static_cast<double>(i) || !input.isGood())
            return false;
    }
    for (std::uint32_t i = 0u; i < source.controlCount; ++i) {
        const DRW_Coord point = input.get3BitDouble();
        if (!input.isGood() || point.x != 0.0 || point.y != 0.0
            || point.z != 0.0)
            return false;
    }
    return input.isGood()
        && input.getPosition() * 8u + input.getBitPos() == source.bitCount;
}

bool seedMatches(const TestableSplineBody& spline) {
    return spline.m_scenario == 1 && spline.degree == 1
        && spline.nknots == 4 && spline.ncontrol == 2 && spline.nfit == 0
        && spline.knotslist == std::vector<double>({0.0, 0.0, 1.0, 1.0})
        && spline.controllist.size() == 2u
        && spline.controllist[0] != nullptr
        && spline.controllist[0]->x == 0.0
        && spline.controllist[1] != nullptr
        && spline.controllist[1]->x == 2.0;
}

bool runSecurityControl(const SplineBody& overLimit) {
    const SplineBody valid = makeSplineBody(false);
    if (valid.bytes.empty() || overLimit.bytes.empty()
        || !verifyCompleteOversizedBody(overLimit))
        return false;

    TestableSplineBody spline;
    dwgBuffer validInput(valid.bytes.data(), valid.bytes.size());
    if (!spline.parseBody(validInput, valid.bitCount)
        || !validInput.isGood() || !seedMatches(spline))
        return false;

    dwgBuffer malformedInput(overLimit.bytes.data(), overLimit.bytes.size());
    if (spline.parseBody(malformedInput, overLimit.bitCount)
        || !malformedInput.isGood()
        || malformedInput.getPosition() * 8u + malformedInput.getBitPos()
               != overLimit.knotCountStartBit
        || !seedMatches(spline))
        return false;

    dwgBuffer retryInput(valid.bytes.data(), valid.bytes.size());
    return spline.parseBody(retryInput, valid.bitCount)
        && retryInput.isGood() && seedMatches(spline);
}

} // namespace

int main() {
    const SplineBody overLimit = makeSplineBody(true);
    const bool passed = runSecurityControl(overLimit);
    std::cout << "AC1024 SPLINE knot-count boundary and retry: "
              << (passed ? "PASS" : "FAIL")
              << " knotCount=" << kOversizedKnotCount
              << " controlCount=" << kOversizedControlCount
              << " bodyBytes=" << overLimit.bytes.size()
              << " bodyBits=" << overLimit.bitCount << '\n';
    return passed ? 0 : 1;
}
