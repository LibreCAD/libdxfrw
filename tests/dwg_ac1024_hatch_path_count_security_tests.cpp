// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdint>
#include <iostream>
#include <limits>
#include <string_view>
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
    std::uint32_t vertexCount {0u};
    std::uint32_t boundaryHandleCount {0u};
    std::vector<std::uint8_t> handleBytes;
    std::uint64_t handleBitCount {0u};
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

void expectedVertex(std::uint32_t index, double& x, double& y) {
    if (index == 0u) {
        x = 0.0;
        y = 0.0;
    } else if (index == 1u) {
        x = 1.0;
        y = 0.0;
    } else if (index == 2u) {
        x = 0.0;
        y = 1.0;
    } else {
        x = static_cast<double>(index);
        y = (index & 1u) == 0u ? 0.25 : 0.5;
    }
}

BoundaryPaths makeBoundaryPaths(std::uint32_t pathCount,
                                std::uint32_t vertexCount,
                                std::uint32_t boundaryHandleCount = 0u) {
    dwgBufferW output;
    output.putBitLong(static_cast<std::int32_t>(pathCount));
    for (std::uint32_t path = 0u; path < pathCount; ++path) {
        output.putBitLong(2); // Polyline path.
        output.putBit(0u); // No bulges.
        output.putBit(1u); // Closed.
        output.putBitLong(static_cast<std::int32_t>(vertexCount));
        for (std::uint32_t vertex = 0u; vertex < vertexCount; ++vertex) {
            double x = 0.0;
            double y = 0.0;
            expectedVertex(vertex, x, y);
            output.putRawDouble(x);
            output.putRawDouble(y);
        }
        output.putBitLong(static_cast<std::int32_t>(boundaryHandleCount));
    }

    BoundaryPaths result;
    result.bytes = output.data();
    result.bitCount = output.bitCount();
    result.pathCount = pathCount;
    result.vertexCount = vertexCount;
    result.boundaryHandleCount = boundaryHandleCount;
    dwgBufferW handles;
    for (std::uint32_t index = 0u; index < boundaryHandleCount; ++index) {
        dwgHandle reference;
        reference.code = DRW::DwgSoftPointer;
        reference.ref = 0xA00000u + index;
        reference.ref64 = reference.ref;
        for (std::uint32_t value = reference.ref; value != 0u;
             value >>= 8u)
            ++reference.size;
        handles.putHandle(reference);
    }
    handles.alignToByte();
    result.handleBytes = handles.data();
    result.handleBitCount = handles.bitCount();
    return result;
}

bool scanCompleteBoundaryBody(const BoundaryPaths& source,
                              std::uint32_t expectedPathCount,
                              std::uint32_t expectedVertexCount) {
    if (source.pathCount != expectedPathCount
        || source.vertexCount != expectedVertexCount || source.bytes.empty())
        return false;

    dwgBuffer input(source.bytes.data(), source.bytes.size());
    if (input.getBitLong()
            != static_cast<std::int32_t>(source.pathCount))
        return false;

    for (std::uint32_t path = 0u; path < source.pathCount; ++path) {
        if (input.getBitLong() != 2 || input.getBit() || !input.getBit()
            || input.getBitLong()
                != static_cast<std::int32_t>(source.vertexCount))
            return false;
        for (std::uint32_t vertex = 0u; vertex < source.vertexCount;
             ++vertex) {
            double expectedX = 0.0;
            double expectedY = 0.0;
            expectedVertex(vertex, expectedX, expectedY);
            if (input.getRawDouble() != expectedX
                || input.getRawDouble() != expectedY)
                return false;
        }
        if (input.getBitLong()
            != static_cast<std::int32_t>(source.boundaryHandleCount))
            return false;
    }

    return input.isGood()
        && input.getPosition() * 8u + input.getBitPos() == source.bitCount;
}

bool scanCompleteBoundaryHandleRun(const BoundaryPaths& source) {
    if (source.boundaryHandleCount != kPathLimit + 1u
        || source.handleBytes.empty())
        return false;
    dwgBuffer handles(source.handleBytes.data(), source.handleBytes.size());
    for (std::uint32_t index = 0u;
         index < source.boundaryHandleCount; ++index) {
        const dwgHandle reference = handles.getHandle();
        if (!handles.isGood() || reference.code != DRW::DwgSoftPointer
            || reference.ref64 != 0xA00000u + index)
            return false;
    }
    return handles.isGood()
        && handles.getPosition() * 8u + handles.getBitPos()
               == source.handleBitCount;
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
        && polyline->vertlist[0] && polyline->vertlist[1]
        && polyline->vertlist[2]
        && polyline->vertlist[0]->x == 0.0
        && polyline->vertlist[0]->y == 0.0
        && polyline->vertlist[1]->x == 1.0
        && polyline->vertlist[1]->y == 0.0
        && polyline->vertlist[2]->x == 0.0
        && polyline->vertlist[2]->y == 1.0;
}

} // namespace

int runCountCase(bool vertexCountCase) {
    const BoundaryPaths valid = makeBoundaryPaths(1u, 3u);
    const std::uint32_t overLimitPathCount = vertexCountCase
        ? 1u : kPathLimit + 1u;
    const std::uint32_t overLimitVertexCount = vertexCountCase
        ? kPathLimit + 1u : 3u;
    const BoundaryPaths overLimit = makeBoundaryPaths(
        overLimitPathCount, overLimitVertexCount);
    if (!scanCompleteBoundaryBody(overLimit, overLimitPathCount,
                                  overLimitVertexCount)) {
        std::cerr << "complete HATCH boundary-body scan failed\n";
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

    std::cout << "AC1024 HATCH complete "
              << (vertexCountCase ? "polyline vertex" : "boundary-path")
              << " count guard and retry: PASS "
              << (vertexCountCase ? "vertices=" : "paths=")
              << (vertexCountCase ? overLimit.vertexCount
                                  : overLimit.pathCount)
              << " bodyBytes=" << overLimit.bytes.size() << '\n';
    return 0;
}

int runBoundaryHandleCountCase() {
    const BoundaryPaths valid = makeBoundaryPaths(1u, 3u);
    const BoundaryPaths overLimit = makeBoundaryPaths(
        1u, 3u, kPathLimit + 1u);
    if (!scanCompleteBoundaryBody(overLimit, 1u, 3u)
        || !scanCompleteBoundaryHandleRun(overLimit)) {
        std::cerr << "complete HATCH boundary-handle control scan failed\n";
        return 1;
    }

    TestableHatch hatch;
    if (!hatch.parseBoundary(valid) || !containsTriangle(hatch)) {
        std::cerr << "valid AC1024 HATCH boundary control failed\n";
        return 2;
    }
    if (hatch.parseBoundary(overLimit) || !containsTriangle(hatch)) {
        std::cerr << "over-limit HATCH boundary-handle refusal or state "
                     "preservation failed\n";
        return 3;
    }

    hatch.resetDwgState();
    if (!hatch.parseBoundary(valid) || !containsTriangle(hatch)) {
        std::cerr << "corrected same-instance HATCH retry failed\n";
        return 4;
    }
    std::cout << "AC1024 HATCH complete boundary-handle count guard and retry: "
              << "PASS refs=" << overLimit.boundaryHandleCount
              << " bodyBytes=" << overLimit.bytes.size()
              << " handleBytes=" << overLimit.handleBytes.size() << '\n';
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 1)
        return runCountCase(false);
    if (argc == 2 && std::string_view(argv[1]) == "--polyline-vertex-count")
        return runCountCase(true);
    if (argc == 2 && std::string_view(argv[1]) == "--boundary-handle-count")
        return runBoundaryHandleCountCase();
    return 2;
}
