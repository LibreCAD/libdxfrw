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
constexpr std::uint32_t kLineCount = 5000u;
constexpr std::int32_t kOverLimitLineCount = 5001;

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

    bool locateRootLineCount(const Frame& frame, dwgBuffer& body,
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
        countStartBit = body.getPosition() * 8u + body.getBitPos();
        count = body.getBitLong();
        countEndBit = body.getPosition() * 8u + body.getBitPos();
        return body.isGood() && countStartBit < countEndBit;
    }
};

bool scanLeaderLineCount(const Frame& frame, std::int32_t expectedCount) {
    Probe scanner;
    dwgBuffer body(frame.body.data(), frame.body.size());
    std::uint64_t startBit = 0u;
    std::uint64_t endBit = 0u;
    std::int32_t count = 0;
    if (!scanner.locateRootLineCount(frame, body, startBit, endBit, count)
        || count != expectedCount)
        return false;
    for (std::int32_t i = 0; i < count; ++i) {
        const std::int32_t pointCount = body.getBitLong();
        if (!body.isGood() || pointCount != 2)
            return false;
        for (std::int32_t j = 0; j < pointCount; ++j) {
            const DRW_Coord point = body.get3BitDouble();
            if (!body.isGood() || !std::isfinite(point.x)
                || !std::isfinite(point.y) || !std::isfinite(point.z))
                return false;
        }
        const std::int32_t breakCount = body.getBitLong();
        const std::int32_t lineIndex = body.getBitLong();
        const std::uint16_t leaderType = body.getBitShort();
        std::int32_t rgb = -1;
        bool hasRgb = false;
        std::uint8_t method = 0u;
        std::uint8_t flags = 0u;
        const std::uint32_t color = body.getCmColor(
            kVersion, &rgb, nullptr, nullptr, nullptr, &hasRgb, &method,
            &flags, nullptr);
        const std::int32_t lineWeight = body.getBitLong();
        const double arrowSize = body.getBitDouble();
        const std::int32_t overrideFlags = body.getBitLong();
        if (!body.isGood() || breakCount != 0 || lineIndex != i
            || leaderType != 1u || color != 0u || rgb != -1 || hasRgb
            || flags != 0u || lineWeight != 0 || arrowSize != 0.0
            || overrideFlags != 0)
            return false;
    }
    return body.isGood();
}

DRW_MLeader makeMLeader(std::uint32_t lineCount) {
    DRW_MLeader mleader;
    mleader.handle = kMLeaderHandle;
    DRW_MLeaderRoot root;
    root.isContentValid = true;
    root.unknown291 = true;
    root.connectionPoint = DRW_Coord{0.0, 0.0, 0.0};
    root.direction = DRW_Coord{1.0, 0.0, 0.0};
    root.leaderLines.reserve(lineCount);
    for (std::uint32_t i = 0u; i < lineCount; ++i) {
        DRW_MLeaderLeaderLine line;
        line.leaderLineIndex = static_cast<std::int32_t>(i);
        line.points.emplace_back(static_cast<double>(i), 0.0, 0.0);
        line.points.emplace_back(static_cast<double>(i), 1.0, 0.0);
        root.leaderLines.push_back(std::move(line));
    }
    mleader.context.roots.push_back(std::move(root));
    return mleader;
}

int runLeaderLineCountCase() {
    DRW_MLeader source = makeMLeader(kLineCount);
    Frame maximum;
    if (!makeFrame(source, maximum)) {
        std::cerr << "could not encode AC1024 MLEADER leader-line control\n";
        return 1;
    }

    Probe scanner;
    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t encodedCount = 0;
    dwgBuffer body(maximum.body.data(), maximum.body.size());
    if (!scanner.locateRootLineCount(
            maximum, body, countStartBit, countEndBit, encodedCount)
        || encodedCount != static_cast<std::int32_t>(kLineCount)
        || !scanLeaderLineCount(maximum, encodedCount)) {
        std::cerr << "AC1024 MLEADER leader-line scanner found an invalid body\n";
        return 2;
    }

    Probe probe;
    if (!probe.parse(maximum.body, maximum.handleStreamBits)
        || probe.context.roots.size() != 1u
        || probe.context.roots.front().leaderLines.size() != kLineCount
        || probe.context.roots.front().leaderLines.front().points.size() != 2u
        || probe.context.roots.front().leaderLines.front().points.front().x
            != 0.0
        || probe.context.roots.front().leaderLines.back().points.size() != 2u
        || probe.context.roots.front().leaderLines.back().points.back().y
            != 1.0) {
        std::cerr << "AC1024 MLEADER maximum leader-line control failed\n";
        return 3;
    }

    std::vector<std::uint8_t> overLimit = maximum.body;
    if (!patchBitLong(overLimit, countStartBit, kOverLimitLineCount,
                      countEndBit)) {
        std::cerr << "could not patch same-width AC1024 MLEADER leader-line count\n";
        return 4;
    }
    Frame mutation = maximum;
    mutation.body = overLimit;
    std::uint64_t verifyStartBit = 0u;
    std::uint64_t verifyEndBit = 0u;
    std::int32_t mutatedCount = 0;
    dwgBuffer mutatedBody(mutation.body.data(), mutation.body.size());
    Probe mutationScanner;
    if (!mutationScanner.locateRootLineCount(
            mutation, mutatedBody, verifyStartBit, verifyEndBit, mutatedCount)
        || verifyStartBit != countStartBit || verifyEndBit != countEndBit
        || mutatedCount != kOverLimitLineCount) {
        std::cerr << "mutated MLEADER leader-line count left its original field\n";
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
        std::cerr << "same-width MLEADER count mutation changed " << changedBits
                  << " bits instead of one\n";
        return 7;
    }

    DRW_TextCodec badCodec;
    badCodec.setVersion(kVersion, false);
    dwgBuffer badInput(overLimit.data(), overLimit.size(), &badCodec);
    if (probe.parseDwg(kVersion, &badInput, maximum.handleStreamBits)
        || badInput.isGood() || probe.handle != DRW::NoHandle
        || !probe.context.roots.empty()) {
        std::cerr << "over-limit MLEADER leader-line count did not refuse and reset\n";
        return 8;
    }

    DRW_MLeader correctedSource = makeMLeader(1u);
    Frame corrected;
    if (!makeFrame(correctedSource, corrected)
        || !probe.parse(corrected.body, corrected.handleStreamBits)
        || probe.context.roots.size() != 1u
        || probe.context.roots.front().leaderLines.size() != 1u
        || probe.context.roots.front().leaderLines.front().points.size() != 2u) {
        std::cerr << "corrected same-instance MLEADER leader-line-count retry failed\n";
        return 9;
    }

    std::cout << "AC1024 MLEADER leader-line count and retry: PASS "
              << "positiveCount=" << kLineCount
              << " mutatedCount=" << mutatedCount
              << " objectBytes=" << maximum.body.size()
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main() {
    return runLeaderLineCountCase();
}
