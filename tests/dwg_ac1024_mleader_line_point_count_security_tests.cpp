// SPDX-License-Identifier: GPL-2.0-or-later
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <utility>
#include <vector>

#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwgwriter24.h"
#include "support/dwg_ac1024_mleader_count_test_helpers.h"

namespace {

using mleader_count_security::Frame;
using mleader_count_security::FrameWriter;
using mleader_count_security::makeFrame;
using mleader_count_security::patchBitLong;

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kMLeaderHandle = 0x159u;
constexpr std::uint32_t kPointCount = 5000u;
constexpr std::int32_t kOverLimitPointCount = 5001;

class Probe final : public DRW_MLeader {
public:
    using DRW_MLeader::parseDwg;

    bool parse(std::vector<std::uint8_t>& bytes,
               std::uint32_t handleStreamBits) {
        DRW_TextCodec codec;
        codec.setVersion(kVersion, false);
        dwgBuffer input(bytes.data(), bytes.size(), &codec);
        return parseDwg(kVersion, &input, handleStreamBits) && input.isGood();
    }

    bool locateFirstLinePointCount(const Frame& frame, dwgBuffer& body,
                                   std::uint64_t& countStartBit,
                                   std::uint64_t& countEndBit,
                                   std::int32_t& count) {
        body = dwgBuffer(frame.body.data(), frame.body.size());
        if (!DRW_Entity::parseDwgCommon(kVersion, &body,
                                        frame.handleStreamBits)
            || !body.isGood() || oType != DRW_MLeader::kDwgClassNum)
            return false;
        const std::uint16_t classVersion = body.getBitShort();
        if (!body.isGood() || classVersion != 2u
            || body.getBitLong() != 1)
            return false;
        const std::uint8_t contentValid = body.getBit();
        const std::uint8_t unknown291 = body.getBit();
        const DRW_Coord connection = body.get3BitDouble();
        const DRW_Coord direction = body.get3BitDouble();
        const std::int32_t rootBreakCount = body.getBitLong();
        if (!body.isGood() || contentValid != 1u || unknown291 != 1u
            || !std::isfinite(connection.x) || !std::isfinite(connection.y)
            || !std::isfinite(connection.z) || !std::isfinite(direction.x)
            || !std::isfinite(direction.y) || !std::isfinite(direction.z)
            || rootBreakCount != 0)
            return false;
        (void)body.getBitLong(); // leader index
        (void)body.getBitDouble(); // landing distance
        const std::int32_t lineCount = body.getBitLong();
        if (!body.isGood() || lineCount != 1)
            return false;
        countStartBit = body.getPosition() * 8u + body.getBitPos();
        count = body.getBitLong();
        countEndBit = body.getPosition() * 8u + body.getBitPos();
        return body.isGood() && countStartBit < countEndBit;
    }
};

bool scanPoints(const Frame& frame, std::int32_t expectedCount) {
    Probe scanner;
    dwgBuffer body(frame.body.data(), frame.body.size());
    std::uint64_t startBit = 0u;
    std::uint64_t endBit = 0u;
    std::int32_t count = 0;
    if (!scanner.locateFirstLinePointCount(frame, body, startBit, endBit,
                                           count)
        || count != expectedCount)
        return false;
    for (std::int32_t i = 0; i < count; ++i) {
        const DRW_Coord point = body.get3BitDouble();
        if (!body.isGood() || !std::isfinite(point.x)
            || !std::isfinite(point.y) || !std::isfinite(point.z))
            return false;
    }
    return true;
}

DRW_MLeader makeMLeader(std::uint32_t pointCount) {
    DRW_MLeader mleader;
    mleader.handle = kMLeaderHandle;
    DRW_MLeaderRoot root;
    root.isContentValid = true;
    root.unknown291 = true;
    root.connectionPoint = DRW_Coord{0.0, 0.0, 0.0};
    root.direction = DRW_Coord{1.0, 0.0, 0.0};
    DRW_MLeaderLeaderLine line;
    line.points.reserve(pointCount);
    for (std::uint32_t i = 0u; i < pointCount; ++i)
        line.points.emplace_back(static_cast<double>(i), 0.0, 0.0);
    root.leaderLines.push_back(std::move(line));
    mleader.context.roots.push_back(std::move(root));
    return mleader;
}

int runLinePointCountCase() {
    DRW_MLeader source = makeMLeader(kPointCount);
    Frame maximum;
    if (!makeFrame(source, maximum)) {
        std::cerr << "could not encode AC1024 MLEADER line-point control\n";
        return 1;
    }

    Probe scanner;
    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t encodedCount = 0;
    dwgBuffer body(maximum.body.data(), maximum.body.size());
    if (!scanner.locateFirstLinePointCount(
            maximum, body, countStartBit, countEndBit, encodedCount)
        || encodedCount != static_cast<std::int32_t>(kPointCount)
        || !scanPoints(maximum, encodedCount)) {
        std::cerr << "AC1024 MLEADER line-point scanner found an invalid body\n";
        return 2;
    }

    Probe probe;
    if (!probe.parse(maximum.body, maximum.handleStreamBits)
        || probe.context.roots.size() != 1u
        || probe.context.roots.front().leaderLines.size() != 1u
        || probe.context.roots.front().leaderLines.front().points.size()
            != kPointCount
        || probe.context.roots.front().leaderLines.front().points.front().x
            != 0.0
        || probe.context.roots.front().leaderLines.front().points.back().x
            != static_cast<double>(kPointCount - 1u)) {
        std::cerr << "AC1024 MLEADER maximum line-point control failed\n";
        return 3;
    }

    std::vector<std::uint8_t> overLimit = maximum.body;
    if (!patchBitLong(overLimit, countStartBit, kOverLimitPointCount,
                      countEndBit)) {
        std::cerr << "could not patch same-width AC1024 MLEADER point count\n";
        return 4;
    }
    Frame mutation = maximum;
    mutation.body = overLimit;
    std::uint64_t verifyStartBit = 0u;
    std::uint64_t verifyEndBit = 0u;
    std::int32_t mutatedCount = 0;
    dwgBuffer mutatedBody(mutation.body.data(), mutation.body.size());
    Probe mutationScanner;
    if (!mutationScanner.locateFirstLinePointCount(
            mutation, mutatedBody, verifyStartBit, verifyEndBit, mutatedCount)
        || verifyStartBit != countStartBit || verifyEndBit != countEndBit
        || mutatedCount != kOverLimitPointCount) {
        std::cerr << "mutated MLEADER point count left its original field\n";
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
                std::cerr << "MLEADER mutation changed a neighboring field\n";
                return 6;
            }
            ++changedBits;
        }
    }
    if (changedBits != 1u) {
        std::cerr << "same-width MLEADER point mutation changed " << changedBits
                  << " bits instead of one\n";
        return 7;
    }

    DRW_TextCodec badCodec;
    badCodec.setVersion(kVersion, false);
    dwgBuffer badInput(overLimit.data(), overLimit.size(), &badCodec);
    if (probe.parseDwg(kVersion, &badInput, maximum.handleStreamBits)
        || badInput.isGood() || probe.handle != DRW::NoHandle
        || !probe.context.roots.empty()) {
        std::cerr << "over-limit MLEADER point count did not refuse and reset\n";
        return 8;
    }

    DRW_MLeader correctedSource = makeMLeader(1u);
    Frame corrected;
    if (!makeFrame(correctedSource, corrected)
        || !probe.parse(corrected.body, corrected.handleStreamBits)
        || probe.context.roots.size() != 1u
        || probe.context.roots.front().leaderLines.size() != 1u
        || probe.context.roots.front().leaderLines.front().points.size() != 1u) {
        std::cerr << "corrected same-instance MLEADER point-count retry failed\n";
        return 9;
    }

    std::cout << "AC1024 MLEADER line-point count and retry: PASS "
              << "positiveCount=" << kPointCount
              << " mutatedCount=" << mutatedCount
              << " objectBytes=" << maximum.body.size()
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main() {
    return runLinePointCountCase();
}
