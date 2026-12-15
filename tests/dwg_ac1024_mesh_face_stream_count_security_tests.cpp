// SPDX-License-Identifier: GPL-2.0-or-later
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

#include "dwg_ac1024_mesh_count_security_test_support.h"

namespace {

using namespace MeshCountSecurityTest;

constexpr std::uint32_t kVertexCount = 3u;
constexpr std::uint32_t kFaceStreamLimit = 100000u;
constexpr std::uint32_t kTriangleCount = kFaceStreamLimit / 4u;
constexpr std::int32_t kOverLimitFaceStream =
    static_cast<std::int32_t>(kFaceStreamLimit + 1u);

bool locateFaceStreamCount(const Frame& frame, std::uint64_t& countStartBit,
                           std::uint64_t& countEndBit,
                           std::int32_t& count) {
    Probe scanner;
    dwgBuffer body(frame.body.data(), frame.body.size());
    if (!scanner.beginScan(frame.body, frame.handleStreamBits, body))
        return false;
    if (body.getBitLong() != static_cast<std::int32_t>(kVertexCount))
        return false;
    for (std::uint32_t i = 0u; i < kVertexCount; ++i) {
        const DRW_Coord point = body.get3BitDouble();
        if (!body.isGood() || !std::isfinite(point.x)
            || !std::isfinite(point.y) || !std::isfinite(point.z))
            return false;
    }
    countStartBit = body.getPosition() * 8u + body.getBitPos();
    count = body.getBitLong();
    countEndBit = body.getPosition() * 8u + body.getBitPos();
    return body.isGood() && countStartBit < countEndBit;
}

bool scanFaceStream(const Frame& frame, std::int32_t expectedCount) {
    Probe scanner;
    dwgBuffer body(frame.body.data(), frame.body.size());
    if (!scanner.beginScan(frame.body, frame.handleStreamBits, body)
        || body.getBitLong() != static_cast<std::int32_t>(kVertexCount))
        return false;
    for (std::uint32_t i = 0u; i < kVertexCount; ++i)
        (void)body.get3BitDouble();
    if (!body.isGood() || body.getBitLong() != expectedCount)
        return false;
    std::int32_t remaining = expectedCount;
    while (remaining > 0 && body.isGood()) {
        const std::int32_t faceSize = body.getBitLong();
        --remaining;
        if (faceSize != 3 || faceSize > remaining)
            return false;
        for (std::int32_t i = 0; i < faceSize; ++i) {
            const std::int32_t index = body.getBitLong();
            if (!body.isGood() || index < 0 || index >= 3)
                return false;
            --remaining;
        }
    }
    return body.isGood() && remaining == 0;
}

DRW_Mesh makeMesh(std::uint32_t triangles) {
    DRW_Mesh mesh;
    mesh.handle = kEntityHandle;
    mesh.vertices = {DRW_Coord{0.0, 0.0, 0.0},
                     DRW_Coord{1.0, 0.0, 0.0},
                     DRW_Coord{0.0, 1.0, 0.0}};
    mesh.faces.assign(triangles, std::vector<std::int32_t>{0, 1, 2});
    return mesh;
}

int runFaceStreamCountCase() {
    DRW_Mesh source = makeMesh(kTriangleCount);
    Frame maximum;
    if (!makeFrame(source, maximum)) {
        std::cerr << "could not encode AC1024 MESH face-stream control\n";
        return 1;
    }

    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t encodedCount = 0;
    if (!locateFaceStreamCount(maximum, countStartBit, countEndBit,
                               encodedCount)
        || encodedCount != static_cast<std::int32_t>(kFaceStreamLimit)
        || !scanFaceStream(maximum, encodedCount)) {
        std::cerr << "AC1024 MESH face-stream count scanner found an invalid body\n";
        return 2;
    }

    Probe probe;
    if (!probe.parse(maximum.body, maximum.handleStreamBits)
        || probe.vertices.size() != kVertexCount
        || probe.faces.size() != kTriangleCount
        || probe.faces.front() != std::vector<std::int32_t>{0, 1, 2}
        || probe.faces.back() != std::vector<std::int32_t>{0, 1, 2}
        || !probe.edges.empty() || !probe.creases.empty()) {
        std::cerr << "AC1024 MESH maximum face-stream control failed\n";
        return 3;
    }

    std::vector<std::uint8_t> overLimit = maximum.body;
    if (!patchBitLong(overLimit, countStartBit, kOverLimitFaceStream,
                      countEndBit)) {
        std::cerr << "could not patch same-width AC1024 MESH face-stream count\n";
        return 4;
    }
    Frame mutation = maximum;
    mutation.body = overLimit;
    std::uint64_t verifyStartBit = 0u;
    std::uint64_t verifyEndBit = 0u;
    std::int32_t mutatedCount = 0;
    if (!locateFaceStreamCount(mutation, verifyStartBit, verifyEndBit,
                               mutatedCount)
        || verifyStartBit != countStartBit || verifyEndBit != countEndBit
        || mutatedCount != kOverLimitFaceStream) {
        std::cerr << "mutated MESH face-stream count left its original field\n";
        return 5;
    }

    std::size_t changedBits = 0u;
    for (std::uint64_t bit = 0u; bit < maximum.body.size() * 8u; ++bit) {
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        const bool before =
            (maximum.body[static_cast<std::size_t>(bit / 8u)] & mask) != 0u;
        const bool after =
            (overLimit[static_cast<std::size_t>(bit / 8u)] & mask) != 0u;
        if (before != after) {
            if (bit < countStartBit || bit >= countEndBit) {
                std::cerr << "MESH face-stream mutation changed a neighboring field\n";
                return 6;
            }
            ++changedBits;
        }
    }
    if (changedBits != 1u) {
        std::cerr << "same-width MESH face-stream mutation changed " << changedBits
                  << " bits instead of one\n";
        return 7;
    }

    DRW_TextCodec badCodec;
    badCodec.setVersion(kVersion, false);
    dwgBuffer badInput(overLimit.data(), overLimit.size(), &badCodec);
    if (probe.parseDwg(kVersion, &badInput, maximum.handleStreamBits)
        || badInput.isGood() || probe.handle != DRW::NoHandle
        || !probe.vertices.empty() || !probe.faces.empty()
        || !probe.edges.empty() || !probe.creases.empty()) {
        std::cerr << "over-limit MESH face-stream count did not refuse and reset\n";
        return 8;
    }

    DRW_Mesh correctedSource = makeMesh(1u);
    Frame corrected;
    if (!makeFrame(correctedSource, corrected)
        || !probe.parse(corrected.body, corrected.handleStreamBits)
        || probe.vertices.size() != kVertexCount || probe.faces.size() != 1u
        || probe.faces.front() != std::vector<std::int32_t>{0, 1, 2}) {
        std::cerr << "corrected same-object MESH face-stream retry failed\n";
        return 9;
    }

    std::cout << "AC1024 MESH face-stream count and retry: PASS "
              << "positiveCount=" << kFaceStreamLimit
              << " triangles=" << kTriangleCount
              << " mutatedCount=" << mutatedCount
              << " objectBytes=" << maximum.body.size()
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main() {
    return runFaceStreamCountCase();
}
