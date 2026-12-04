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

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kMLeaderHandle = 0x158u;
constexpr std::uint32_t kBreakCount = 5000u;
constexpr std::int32_t kOverLimitBreakCount = 5001;

struct Frame {
    std::vector<std::uint8_t> body;
    std::uint32_t handleStreamBits{0u};
};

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

    bool locateRootBreakCount(const Frame& frame, dwgBuffer& body,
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
        if (!body.isGood() || contentValid != 1u || unknown291 != 1u
            || !std::isfinite(connection.x) || !std::isfinite(connection.y)
            || !std::isfinite(connection.z) || !std::isfinite(direction.x)
            || !std::isfinite(direction.y) || !std::isfinite(direction.z))
            return false;
        countStartBit = body.getPosition() * 8u + body.getBitPos();
        count = body.getBitLong();
        countEndBit = body.getPosition() * 8u + body.getBitPos();
        return body.isGood() && countStartBit < countEndBit;
    }
};

class FrameWriter final : public dwgWriter24 {
public:
    using dwgWriter24::dwgWriter24;

    bool copyFrame(std::uint32_t handle, Frame& output) const {
        const auto found = std::find_if(
            m_objectMap.cbegin(), m_objectMap.cend(),
            [handle](const std::pair<std::uint32_t, std::uint32_t>& item) {
                return item.first == handle;
            });
        if (found == m_objectMap.cend())
            return false;
        const auto& bytes = buffer();
        if (found->second >= bytes.size())
            return false;
        dwgBuffer source(bytes.data(), bytes.size());
        DwgObjectFrame objectFrame;
        if (!objectFrame.readAt(source, kVersion, found->second))
            return false;
        output.body = objectFrame.body();
        output.handleStreamBits = objectFrame.handleStreamBitSize();
        return !output.body.empty();
    }
};

bool makeFrame(DRW_MLeader& mleader, Frame& output) {
    DRW_Header header;
    FrameWriter writer(nullptr, &header);
    const bool prepared = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects();
    return prepared && writer.encodeEntity(&mleader)
        && writer.copyFrame(mleader.handle, output);
}

bool scanBreakPairs(const Frame& frame, std::int32_t expectedCount) {
    Probe scanner;
    dwgBuffer body(frame.body.data(), frame.body.size());
    std::uint64_t startBit = 0u;
    std::uint64_t endBit = 0u;
    std::int32_t count = 0;
    if (!scanner.locateRootBreakCount(frame, body, startBit, endBit, count)
        || count != expectedCount)
        return false;
    for (std::int32_t i = 0; i < count; ++i) {
        const DRW_Coord from = body.get3BitDouble();
        const DRW_Coord to = body.get3BitDouble();
        if (!body.isGood() || !std::isfinite(from.x)
            || !std::isfinite(from.y) || !std::isfinite(from.z)
            || !std::isfinite(to.x) || !std::isfinite(to.y)
            || !std::isfinite(to.z))
            return false;
    }
    return true;
}

bool patchBitLong(std::vector<std::uint8_t>& data,
                  std::uint64_t startBit, std::int32_t value,
                  std::uint64_t expectedEndBit) {
    dwgBufferW encoded;
    encoded.putBitLong(value);
    if (!encoded.isGood() || encoded.bitCount() != expectedEndBit - startBit)
        return false;
    dwgBuffer bits(encoded.data().data(), encoded.data().size());
    for (std::uint64_t index = 0u; index < encoded.bitCount(); ++index) {
        const std::uint64_t targetBit = startBit + index;
        const std::size_t byteIndex = static_cast<std::size_t>(targetBit / 8u);
        if (byteIndex >= data.size())
            return false;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(targetBit & 7u)));
        if (bits.getBit() != 0u)
            data[byteIndex] = static_cast<std::uint8_t>(data[byteIndex] | mask);
        else
            data[byteIndex] = static_cast<std::uint8_t>(data[byteIndex] & ~mask);
    }
    return bits.isGood();
}

DRW_MLeader makeMLeader(std::uint32_t breakCount) {
    DRW_MLeader mleader;
    mleader.handle = kMLeaderHandle;
    DRW_MLeaderRoot root;
    root.isContentValid = true;
    root.unknown291 = true;
    root.connectionPoint = DRW_Coord{0.0, 0.0, 0.0};
    root.direction = DRW_Coord{1.0, 0.0, 0.0};
    root.breaks.reserve(breakCount);
    for (std::uint32_t i = 0u; i < breakCount; ++i) {
        const double x = static_cast<double>(i);
        root.breaks.emplace_back(DRW_Coord{x, 0.0, 0.0},
                                 DRW_Coord{x, 1.0, 0.0});
    }
    mleader.context.roots.push_back(std::move(root));
    return mleader;
}

int runRootBreakCountCase() {
    DRW_MLeader source = makeMLeader(kBreakCount);
    Frame maximum;
    if (!makeFrame(source, maximum)) {
        std::cerr << "could not encode AC1024 MLEADER root-break control\n";
        return 1;
    }

    Probe scanner;
    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t encodedCount = 0;
    dwgBuffer body(maximum.body.data(), maximum.body.size());
    if (!scanner.locateRootBreakCount(maximum, body, countStartBit,
                                      countEndBit, encodedCount)
        || encodedCount != static_cast<std::int32_t>(kBreakCount)
        || !scanBreakPairs(maximum, encodedCount)) {
        std::cerr << "AC1024 MLEADER root-break scanner found an invalid body\n";
        return 2;
    }

    Probe probe;
    if (!probe.parse(maximum.body, maximum.handleStreamBits)
        || probe.context.roots.size() != 1u
        || probe.context.roots.front().breaks.size() != kBreakCount
        || probe.context.roots.front().breaks.front().first.x != 0.0
        || probe.context.roots.front().breaks.back().second.y != 1.0) {
        std::cerr << "AC1024 MLEADER maximum root-break control failed\n";
        return 3;
    }

    std::vector<std::uint8_t> overLimit = maximum.body;
    if (!patchBitLong(overLimit, countStartBit, kOverLimitBreakCount,
                      countEndBit)) {
        std::cerr << "could not patch same-width AC1024 MLEADER break count\n";
        return 4;
    }
    Frame mutation = maximum;
    mutation.body = overLimit;
    std::uint64_t verifyStartBit = 0u;
    std::uint64_t verifyEndBit = 0u;
    std::int32_t mutatedCount = 0;
    dwgBuffer mutatedBody(mutation.body.data(), mutation.body.size());
    Probe mutationScanner;
    if (!mutationScanner.locateRootBreakCount(
            mutation, mutatedBody, verifyStartBit, verifyEndBit, mutatedCount)
        || verifyStartBit != countStartBit || verifyEndBit != countEndBit
        || mutatedCount != kOverLimitBreakCount) {
        std::cerr << "mutated MLEADER break count left its original field\n";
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
        std::cerr << "same-width MLEADER break mutation changed " << changedBits
                  << " bits instead of one\n";
        return 7;
    }

    DRW_TextCodec badCodec;
    badCodec.setVersion(kVersion, false);
    dwgBuffer badInput(overLimit.data(), overLimit.size(), &badCodec);
    if (probe.parseDwg(kVersion, &badInput, maximum.handleStreamBits)
        || badInput.isGood() || probe.handle != DRW::NoHandle
        || !probe.context.roots.empty()) {
        std::cerr << "over-limit MLEADER root-break count did not refuse and reset\n";
        return 8;
    }

    DRW_MLeader correctedSource = makeMLeader(1u);
    Frame corrected;
    if (!makeFrame(correctedSource, corrected)
        || !probe.parse(corrected.body, corrected.handleStreamBits)
        || probe.context.roots.size() != 1u
        || probe.context.roots.front().breaks.size() != 1u) {
        std::cerr << "corrected same-instance MLEADER break-count retry failed\n";
        return 9;
    }

    std::cout << "AC1024 MLEADER root-break count and retry: PASS "
              << "positiveCount=" << kBreakCount
              << " mutatedCount=" << mutatedCount
              << " objectBytes=" << maximum.body.size()
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main() {
    return runRootBreakCountCase();
}
