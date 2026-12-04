// SPDX-License-Identifier: GPL-2.0-or-later
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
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
constexpr std::uint32_t kLeaderHandle = 0x159u;
constexpr std::uint32_t kPointCount = 5000u;
constexpr std::uint32_t kOverLimitPointCount = 5001u;

struct Frame {
    std::vector<std::uint8_t> body;
    std::uint32_t handleStreamBits{0u};
};

class Probe final : public DRW_Leader {
public:
    bool parseBody(dwgBuffer& input, std::uint32_t handleStreamBits) {
        return DRW_Leader::parseDwg(kVersion, &input, handleStreamBits);
    }

    bool parse(std::vector<std::uint8_t>& bytes,
               std::uint32_t handleStreamBits) {
        DRW_TextCodec codec;
        codec.setVersion(kVersion, false);
        dwgBuffer input(bytes.data(), bytes.size(), &codec);
        return parseBody(input, handleStreamBits) && input.isGood();
    }

    bool locatePointCount(const Frame& frame, dwgBuffer& body,
                          dwgBuffer& strings, std::uint64_t& countStartBit,
                          std::uint64_t& countEndBit, std::int32_t& count) {
        body = dwgBuffer(frame.body.data(), frame.body.size());
        strings = body.forkIndependent();
        if (!DRW_Entity::parseDwg(kVersion, &body, &strings,
                                  frame.handleStreamBits)
            || !body.isGood() || !strings.isGood())
            return false;
        const std::uint8_t unknown = body.getBit();
        const std::uint16_t annotationType = body.getBitShort();
        const std::uint16_t leaderType = body.getBitShort();
        if (!body.isGood() || unknown != 0u || annotationType > 3u
            || leaderType > 1u)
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

DRW_Leader makeLeader(std::uint32_t pointCount) {
    DRW_Leader leader;
    leader.handle = kLeaderHandle;
    leader.flag = 3;
    leader.leadertype = 0;
    leader.vertexlist.reserve(pointCount);
    for (std::uint32_t i = 0u; i < pointCount; ++i) {
        leader.vertexlist.push_back(std::make_shared<DRW_Coord>(
            static_cast<double>(i), 1.0, -1.0));
    }
    return leader;
}

bool makeFrame(DRW_Leader& leader, Frame& output) {
    DRW_Header header;
    FrameWriter writer(nullptr, &header);
    const bool prepared = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects();
    return prepared && writer.encodeEntity(&leader)
        && writer.copyFrame(leader.handle, output);
}

bool scanPoints(const Frame& frame, std::int32_t expectedCount,
                std::uint64_t& countStartBit,
                std::uint64_t& countEndBit) {
    Probe scanner;
    dwgBuffer body(frame.body.data(), frame.body.size());
    dwgBuffer strings = body.forkIndependent();
    std::int32_t count = 0;
    if (!scanner.locatePointCount(frame, body, strings, countStartBit,
                                  countEndBit, count)
        || count != expectedCount)
        return false;
    for (std::int32_t i = 0; i < count; ++i) {
        const DRW_Coord point = body.get3BitDouble();
        if (!body.isGood() || point.x != static_cast<double>(i)
            || point.y != 1.0 || point.z != -1.0)
            return false;
    }
    return body.isGood();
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

int runPointCountCase() {
    DRW_Leader source = makeLeader(kPointCount);
    Frame positive;
    if (!makeFrame(source, positive)) {
        std::cerr << "could not encode AC1024 LEADER point-count control\n";
        return 1;
    }

    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    if (!scanPoints(positive, static_cast<std::int32_t>(kPointCount),
                    countStartBit, countEndBit)) {
        std::cerr << "LEADER scanner could not verify all positive points\n";
        return 2;
    }

    Probe probe;
    if (!probe.parse(positive.body, positive.handleStreamBits)
        || probe.vertexlist.size() != kPointCount
        || !probe.vertexlist.front() || !probe.vertexlist.back()
        || probe.vertexlist.front()->x != 0.0
        || probe.vertexlist.back()->x != static_cast<double>(kPointCount - 1u)) {
        std::cerr << "AC1024 LEADER maximum point-count control failed\n";
        return 3;
    }

    Frame mutation = positive;
    if (!patchBitLong(mutation.body, countStartBit, kOverLimitPointCount,
                      countEndBit)) {
        std::cerr << "could not patch same-width LEADER point count\n";
        return 4;
    }
    std::uint64_t verifiedStartBit = 0u;
    std::uint64_t verifiedEndBit = 0u;
    std::int32_t mutatedCount = 0;
    Probe mutationScanner;
    dwgBuffer mutationBody(mutation.body.data(), mutation.body.size());
    dwgBuffer mutationStrings = mutationBody.forkIndependent();
    if (!mutationScanner.locatePointCount(
            mutation, mutationBody, mutationStrings, verifiedStartBit,
            verifiedEndBit, mutatedCount)
        || mutatedCount != static_cast<std::int32_t>(kOverLimitPointCount)
        || verifiedStartBit != countStartBit
        || verifiedEndBit != countEndBit) {
        std::cerr << "mutated LEADER count left its original field\n";
        return 5;
    }

    std::size_t changedBits = 0u;
    for (std::uint64_t bit = 0u; bit < positive.body.size() * 8u; ++bit) {
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        const bool before =
            (positive.body[static_cast<std::size_t>(bit / 8u)] & mask) != 0u;
        const bool after =
            (mutation.body[static_cast<std::size_t>(bit / 8u)] & mask) != 0u;
        if (before != after) {
            if (bit < countStartBit || bit >= countEndBit) {
                std::cerr << "LEADER count mutation changed a neighboring field\n";
                return 6;
            }
            ++changedBits;
        }
    }
    if (changedBits != 1u) {
        std::cerr << "same-width LEADER mutation changed " << changedBits
                  << " bits instead of one\n";
        return 7;
    }

    DRW_TextCodec badCodec;
    badCodec.setVersion(kVersion, false);
    dwgBuffer badInput(mutation.body.data(), mutation.body.size(), &badCodec);
    if (probe.parseBody(badInput, mutation.handleStreamBits)
        || badInput.isGood() || probe.handle != DRW::NoHandle
        || !probe.vertexlist.empty()) {
        std::cerr << "over-limit LEADER count did not refuse and reset\n";
        return 8;
    }

    DRW_Leader correctedSource = makeLeader(1u);
    Frame corrected;
    if (!makeFrame(correctedSource, corrected)
        || !probe.parse(corrected.body, corrected.handleStreamBits)
        || probe.vertexlist.size() != 1u || !probe.vertexlist.front()
        || probe.vertexlist.front()->x != 0.0) {
        std::cerr << "corrected same-instance LEADER count retry failed\n";
        return 9;
    }

    std::cout << "AC1024 LEADER point count and retry: PASS "
              << "positiveCount=" << kPointCount
              << " mutatedCount=" << kOverLimitPointCount
              << " objectBytes=" << positive.body.size()
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main() {
    return runPointCountCase();
}
