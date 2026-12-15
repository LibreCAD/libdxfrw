// SPDX-License-Identifier: GPL-2.0-or-later
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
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

struct SplineFitBody {
    std::vector<std::uint8_t> bytes;
    std::uint64_t bitCount{0u};
    std::uint64_t fitCountStartBit{0u};
    std::uint64_t fitCountEndBit{0u};
    std::uint64_t lastFitZStartBit{0u};
    std::uint32_t fitCount{0u};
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

SplineFitBody makeSplineFitBody(bool overLimit,
                                std::uint32_t regularFitCount = 2u,
                                double regularFitPointStep = 2.0) {
    const std::uint32_t fitCount = overLimit ? kOversizedKnotCount
                                             : regularFitCount;
    dwgBufferW body;
    body.putBitLong(2); // Fit-point-only scenario.
    body.putBitLong(1); // Degree.
    body.putBitDouble(0.000001); // Fit tolerance.
    body.put3BitDouble(DRW_Coord(0.0, 0.0, 0.0)); // Start tangent.
    body.put3BitDouble(DRW_Coord(0.0, 0.0, 0.0)); // End tangent.
    const std::uint64_t fitCountStartBit = body.bitCount();
    body.putBitLong(static_cast<std::int32_t>(fitCount));
    const std::uint64_t fitCountEndBit = body.bitCount();
    for (std::uint32_t i = 0u; i < fitCount; ++i) {
        const double x = overLimit ? static_cast<double>(i)
                                   : static_cast<double>(i)
                                         * regularFitPointStep;
        body.put3BitDouble(DRW_Coord(x, 0.0, 0.0));
    }

    SplineFitBody result;
    result.bytes = body.data();
    result.bitCount = body.bitCount();
    result.fitCountStartBit = fitCountStartBit;
    result.fitCountEndBit = fitCountEndBit;
    result.fitCount = fitCount;
    if (!overLimit && fitCount != 0u) {
        dwgBuffer probe(result.bytes.data(), result.bytes.size());
        if (probe.getBitLong() != 2 || probe.getBitLong() != 1)
            return {};
        (void)probe.getBitDouble();
        (void)probe.get3BitDouble();
        (void)probe.get3BitDouble();
        if (!probe.isGood()
            || probe.getBitLong() != static_cast<std::int32_t>(fitCount))
            return {};
        for (std::uint32_t i = 0u; i < fitCount; ++i) {
            (void)probe.getBitDouble();
            (void)probe.getBitDouble();
            if (i + 1u == fitCount)
                result.lastFitZStartBit =
                    probe.getPosition() * 8u + probe.getBitPos();
            (void)probe.getBitDouble();
            if (!probe.isGood())
                return {};
        }
        if (probe.getPosition() * 8u + probe.getBitPos() != result.bitCount)
            return {};
    }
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

bool verifyCompleteOversizedFitBody(const SplineFitBody& source) {
    if (source.fitCount != kOversizedKnotCount
        || source.fitCountStartBit >= source.fitCountEndBit
        || source.fitCountEndBit >= source.bitCount)
        return false;

    dwgBuffer input(source.bytes.data(), source.bytes.size());
    if (input.getBitLong() != 2 || input.getBitLong() != 1
        || input.getBitDouble() != 0.000001)
        return false;
    const DRW_Coord startTangent = input.get3BitDouble();
    const DRW_Coord endTangent = input.get3BitDouble();
    if (!input.isGood() || startTangent.x != 0.0 || startTangent.y != 0.0
        || startTangent.z != 0.0 || endTangent.x != 0.0
        || endTangent.y != 0.0 || endTangent.z != 0.0
        || input.getPosition() * 8u + input.getBitPos()
               != source.fitCountStartBit
        || input.getBitLong() != static_cast<std::int32_t>(source.fitCount)
        || input.getPosition() * 8u + input.getBitPos()
               != source.fitCountEndBit)
        return false;

    for (std::uint32_t i = 0u; i < source.fitCount; ++i) {
        const DRW_Coord point = input.get3BitDouble();
        if (!input.isGood() || point.x != static_cast<double>(i)
            || point.y != 0.0 || point.z != 0.0)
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

bool fitSeedMatches(const TestableSplineBody& spline) {
    return spline.m_scenario == 2 && spline.degree == 1
        && spline.nfit == 2 && spline.nknots == 0 && spline.ncontrol == 0
        && spline.fitlist.size() == 2u
        && spline.fitlist[0] != nullptr && spline.fitlist[0]->x == 0.0
        && spline.fitlist[1] != nullptr && spline.fitlist[1]->x == 2.0;
}

bool runFitCountSecurityControl(const SplineFitBody& overLimit) {
    const SplineFitBody valid = makeSplineFitBody(false);
    if (valid.bytes.empty() || overLimit.bytes.empty()
        || !verifyCompleteOversizedFitBody(overLimit))
        return false;

    TestableSplineBody spline;
    dwgBuffer validInput(valid.bytes.data(), valid.bytes.size());
    if (!spline.parseBody(validInput, valid.bitCount)
        || !validInput.isGood() || !fitSeedMatches(spline))
        return false;

    dwgBuffer malformedInput(overLimit.bytes.data(), overLimit.bytes.size());
    if (spline.parseBody(malformedInput, overLimit.bitCount)
        || !malformedInput.isGood()
        || malformedInput.getPosition() * 8u + malformedInput.getBitPos()
               != overLimit.fitCountStartBit
        || !fitSeedMatches(spline))
        return false;

    dwgBuffer retryInput(valid.bytes.data(), valid.bytes.size());
    return spline.parseBody(retryInput, valid.bitCount)
        && retryInput.isGood() && fitSeedMatches(spline);
}

bool runFitPointTailTruncationControl(const SplineFitBody& complete) {
    const SplineFitBody seed = makeSplineFitBody(false, 2u, 2.0);
    if (seed.bytes.empty() || complete.bytes.empty()
        || complete.lastFitZStartBit >= complete.bitCount
        || complete.bitCount < 2u)
        return false;

    TestableSplineBody spline;
    dwgBuffer seedInput(seed.bytes.data(), seed.bytes.size());
    if (!spline.parseBody(seedInput, seed.bitCount)
        || !seedInput.isGood() || !fitSeedMatches(spline))
        return false;

    dwgBuffer truncatedInput(complete.bytes.data(), complete.bytes.size());
    const std::uint64_t truncatedEndBit = complete.bitCount - 1u;
    if (spline.parseBody(truncatedInput, truncatedEndBit)
        || !truncatedInput.isGood()
        || truncatedInput.getPosition() * 8u + truncatedInput.getBitPos()
               != complete.lastFitZStartBit
        || spline.fitlist.size() != 2u || spline.fitlist[0] == nullptr
        || spline.fitlist[0]->x != 0.0 || spline.fitlist[1] == nullptr
        || spline.fitlist[1]->x != 2.0)
        return false;

    dwgBuffer correctedInput(complete.bytes.data(), complete.bytes.size());
    return spline.parseBody(correctedInput, complete.bitCount)
        && correctedInput.isGood() && spline.m_scenario == 2
        && spline.degree == 1 && spline.nfit == 3
        && spline.fitlist.size() == 3u && spline.fitlist[0] != nullptr
        && spline.fitlist[0]->x == 0.0 && spline.fitlist[1] != nullptr
        && spline.fitlist[1]->x == 4.0 && spline.fitlist[2] != nullptr
        && spline.fitlist[2]->x == 8.0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--fit-point-tail-truncation") {
        const SplineFitBody complete = makeSplineFitBody(false, 3u, 4.0);
        const bool passed = runFitPointTailTruncationControl(complete);
        std::cout << "AC1024 SPLINE final fit-point coordinate truncation and retry: "
                  << (passed ? "PASS" : "FAIL")
                  << " fitCount=" << complete.fitCount
                  << " bodyBytes=" << complete.bytes.size()
                  << " bodyBits=" << complete.bitCount
                  << " truncationBits=1\n";
        return passed ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--fit-count") {
        const SplineFitBody overLimit = makeSplineFitBody(true);
        const bool passed = runFitCountSecurityControl(overLimit);
        std::cout << "AC1024 SPLINE fit-count boundary and retry: "
                  << (passed ? "PASS" : "FAIL")
                  << " fitCount=" << overLimit.fitCount
                  << " bodyBytes=" << overLimit.bytes.size()
                  << " bodyBits=" << overLimit.bitCount << '\n';
        return passed ? 0 : 1;
    }
    if (argc != 1)
        return 2;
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
