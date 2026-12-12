// SPDX-License-Identifier: GPL-2.0-or-later
#include <cmath>
#include <cstdint>
#include <iostream>
#include <utility>
#include <vector>

#include "dwg_ac1024_mesh_count_security_test_support.h"

namespace {

using namespace MeshCountSecurityTest;

constexpr std::uint32_t kVertexCount = 2u;
constexpr std::uint32_t kEdgeCount = 100000u;
constexpr std::uint32_t kCreaseCount = 100000u;
constexpr std::int32_t kOverLimitCreaseCount =
    static_cast<std::int32_t>(kCreaseCount + 1u);

bool locateCreaseCount(const Frame& frame, std::uint64_t& countStartBit,
                       std::uint64_t& countEndBit, std::int32_t& count,
                       dwgBuffer& body) {
    Probe scanner;
    if (!scanner.beginScan(frame.body, frame.handleStreamBits, body)
        || body.getBitLong() != static_cast<std::int32_t>(kVertexCount))
        return false;
    for (std::uint32_t i = 0u; i < kVertexCount; ++i) {
        const DRW_Coord point = body.get3BitDouble();
        if (!body.isGood() || !std::isfinite(point.x)
            || !std::isfinite(point.y) || !std::isfinite(point.z))
            return false;
    }
    if (body.getBitLong() != 0
        || body.getBitLong() != static_cast<std::int32_t>(kEdgeCount))
        return false;
    for (std::uint32_t i = 0u; i < kEdgeCount; ++i) {
        if (body.getBitLong() != 0 || body.getBitLong() != 1
            || !body.isGood())
            return false;
    }
    countStartBit = body.getPosition() * 8u + body.getBitPos();
    count = body.getBitLong();
    countEndBit = body.getPosition() * 8u + body.getBitPos();
    return body.isGood() && countStartBit < countEndBit;
}

bool scanCreases(const Frame& frame, std::int32_t expectedCount) {
    dwgBuffer body(frame.body.data(), frame.body.size());
    std::uint64_t start = 0u;
    std::uint64_t end = 0u;
    std::int32_t count = 0;
    if (!locateCreaseCount(frame, start, end, count, body)
        || count != expectedCount)
        return false;
    for (std::int32_t i = 0; i < count; ++i) {
        const double value = body.getBitDouble();
        if (!body.isGood() || !std::isfinite(value) || value != 1.0)
            return false;
    }
    return true;
}

DRW_Mesh makeMesh(std::uint32_t creaseCount) {
    DRW_Mesh mesh;
    mesh.handle = kEntityHandle;
    mesh.vertices = {DRW_Coord{0.0, 0.0, 0.0},
                     DRW_Coord{1.0, 0.0, 0.0}};
    mesh.edges.assign(kEdgeCount, std::make_pair(0, 1));
    mesh.creases.assign(creaseCount, 1.0);
    return mesh;
}

int runCreaseCountCase() {
    DRW_Mesh source = makeMesh(kCreaseCount);
    Frame maximum;
    if (!makeFrame(source, maximum)) {
        std::cerr << "could not encode AC1024 MESH crease-count control\n";
        return 1;
    }

    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t encodedCount = 0;
    dwgBuffer body(maximum.body.data(), maximum.body.size());
    if (!locateCreaseCount(maximum, countStartBit, countEndBit, encodedCount,
                           body)
        || encodedCount != static_cast<std::int32_t>(kCreaseCount)
        || !scanCreases(maximum, encodedCount)) {
        std::cerr << "AC1024 MESH crease-count scanner found an invalid body\n";
        return 2;
    }

    Probe probe;
    if (!probe.parse(maximum.body, maximum.handleStreamBits)
        || probe.vertices.size() != kVertexCount || !probe.faces.empty()
        || probe.edges.size() != kEdgeCount || probe.creases.size() != kCreaseCount
        || probe.creases.front() != 1.0 || probe.creases.back() != 1.0) {
        std::cerr << "AC1024 MESH maximum crease-count control failed\n";
        return 3;
    }

    std::vector<std::uint8_t> overLimit = maximum.body;
    if (!patchBitLong(overLimit, countStartBit, kOverLimitCreaseCount,
                      countEndBit)) {
        std::cerr << "could not patch same-width AC1024 MESH crease count\n";
        return 4;
    }
    Frame mutation = maximum;
    mutation.body = overLimit;
    std::uint64_t verifyStartBit = 0u;
    std::uint64_t verifyEndBit = 0u;
    std::int32_t mutatedCount = 0;
    dwgBuffer mutatedBody(mutation.body.data(), mutation.body.size());
    if (!locateCreaseCount(mutation, verifyStartBit, verifyEndBit, mutatedCount,
                           mutatedBody)
        || verifyStartBit != countStartBit || verifyEndBit != countEndBit
        || mutatedCount != kOverLimitCreaseCount) {
        std::cerr << "mutated MESH crease count left its original field\n";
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
                std::cerr << "MESH crease-count mutation changed a neighboring field\n";
                return 6;
            }
            ++changedBits;
        }
    }
    if (changedBits != 1u) {
        std::cerr << "same-width MESH crease mutation changed " << changedBits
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
        std::cerr << "over-limit MESH crease count did not refuse and reset\n";
        return 8;
    }

    DRW_Mesh correctedSource = makeMesh(1u);
    correctedSource.edges.resize(1u);
    Frame corrected;
    if (!makeFrame(correctedSource, corrected)
        || !probe.parse(corrected.body, corrected.handleStreamBits)
        || probe.vertices.size() != kVertexCount || !probe.faces.empty()
        || probe.edges.size() != 1u || probe.creases.size() != 1u
        || probe.creases.front() != 1.0) {
        std::cerr << "corrected same-object MESH crease-count retry failed\n";
        return 9;
    }

    std::cout << "AC1024 MESH crease count and retry: PASS "
              << "positiveCount=" << kCreaseCount
              << " edges=" << kEdgeCount
              << " mutatedCount=" << mutatedCount
              << " objectBytes=" << maximum.body.size()
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main() {
    return runCreaseCountCase();
}
