// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdint>
#include <iostream>
#include <limits>
#include <vector>

#include "drw_entities.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kPathLimit =
    static_cast<std::uint32_t>(DRW_Hatch::kMaxDxfItems);

struct BoundaryPaths {
    std::vector<std::uint8_t> bytes;
    std::uint64_t bitCount {0u};
    std::uint32_t pathCount {0u};
};

class TestableHatch final : public DRW_Hatch {
public:
    using DRW_Hatch::parseDwgBoundaryData;
    using DRW_Hatch::resetDwgState;

    bool parseBoundary(const BoundaryPaths& source) {
        if (source.bitCount
            > static_cast<std::uint64_t>(
                std::numeric_limits<std::uint32_t>::max()))
            return false;
        objSize = static_cast<std::uint32_t>(source.bitCount);
        dwgDataEndBit = source.bitCount;

        dwgBuffer input(source.bytes.data(), source.bytes.size());
        std::uint32_t totalBoundItems = 0u;
        std::vector<std::uint32_t> boundaryHandleCounts;
        bool havePixelSize = false;
        return parseDwgBoundaryData(kVersion, &input, totalBoundItems,
                                    boundaryHandleCounts, havePixelSize);
    }
};

BoundaryPaths makeBoundaryPaths(std::uint32_t pathCount) {
    dwgBufferW output;
    output.putBitLong(static_cast<std::int32_t>(pathCount));
    for (std::uint32_t path = 0u; path < pathCount; ++path) {
        output.putBitLong(2); // Polyline path.
        output.putBit(0u); // No bulges.
        output.putBit(1u); // Closed.
        output.putBitLong(3); // Three vertices.
        output.putRawDouble(0.0);
        output.putRawDouble(0.0);
        output.putRawDouble(1.0);
        output.putRawDouble(0.0);
        output.putRawDouble(0.0);
        output.putRawDouble(1.0);
        output.putBitLong(0); // No source boundary handles.
    }

    BoundaryPaths result;
    result.bytes = output.data();
    result.bitCount = output.bitCount();
    result.pathCount = pathCount;
    return result;
}

bool scanCompleteBoundaryPaths(const BoundaryPaths& source) {
    if (source.pathCount != kPathLimit + 1u || source.bytes.empty())
        return false;

    dwgBuffer input(source.bytes.data(), source.bytes.size());
    if (input.getBitLong()
            != static_cast<std::int32_t>(source.pathCount))
        return false;

    for (std::uint32_t path = 0u; path < source.pathCount; ++path) {
        if (input.getBitLong() != 2 || input.getBit() || !input.getBit()
            || input.getBitLong() != 3)
            return false;
        const double expected[] = {0.0, 0.0, 1.0, 0.0, 0.0, 1.0};
        for (double value : expected) {
            if (input.getRawDouble() != value)
                return false;
        }
        if (input.getBitLong() != 0)
            return false;
    }

    return input.isGood()
        && input.getPosition() * 8u + input.getBitPos() == source.bitCount;
}

bool containsTriangle(const TestableHatch& hatch) {
    if (hatch.loopsnum != 1 || hatch.looplist.size() != 1u
        || !hatch.looplist.front()
        || hatch.looplist.front()->objlist.size() != 1u)
        return false;
    const auto* polyline = dynamic_cast<const DRW_LWPolyline*>(
        hatch.looplist.front()->objlist.front().get());
    return polyline != nullptr && polyline->flags == 1
        && polyline->vertlist.size() == 3u
        && polyline->vertlist[0]->x == 0.0
        && polyline->vertlist[0]->y == 0.0
        && polyline->vertlist[1]->x == 1.0
        && polyline->vertlist[1]->y == 0.0
        && polyline->vertlist[2]->x == 0.0
        && polyline->vertlist[2]->y == 1.0;
}

} // namespace

int main() {
    const BoundaryPaths valid = makeBoundaryPaths(1u);
    const BoundaryPaths overLimit = makeBoundaryPaths(kPathLimit + 1u);
    if (!scanCompleteBoundaryPaths(overLimit)) {
        std::cerr << "complete HATCH path run scan failed\n";
        return 1;
    }

    TestableHatch hatch;
    if (!hatch.parseBoundary(valid) || !containsTriangle(hatch)) {
        std::cerr << "valid AC1024 HATCH boundary control failed\n";
        return 2;
    }

    if (hatch.parseBoundary(overLimit) || !containsTriangle(hatch)) {
        std::cerr << "over-limit HATCH path refusal or state preservation failed\n";
        return 3;
    }

    hatch.resetDwgState();
    if (!hatch.parseBoundary(valid) || !containsTriangle(hatch)) {
        std::cerr << "corrected same-instance HATCH retry failed\n";
        return 4;
    }

    std::cout << "AC1024 HATCH complete boundary-path count guard and retry: "
              << "PASS paths=" << overLimit.pathCount
              << " bodyBytes=" << overLimit.bytes.size() << '\n';
    return 0;
}
