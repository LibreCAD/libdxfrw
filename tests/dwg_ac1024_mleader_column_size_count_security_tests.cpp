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
constexpr std::uint32_t kColumnSizeCount = 5000u;
constexpr std::int32_t kOverLimitColumnSizeCount = 5001;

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

    bool locateColumnSizeCount(const Frame& frame, dwgBuffer& body,
                              dwgBuffer& strings,
                              std::uint64_t& countStartBit,
                              std::uint64_t& countEndBit,
                              std::int32_t& count) {
        body = dwgBuffer(frame.body.data(), frame.body.size());
        strings = body.forkIndependent();
        if (!DRW_Entity::parseDwg(kVersion, &body, &strings,
                                  frame.handleStreamBits)
            || !body.isGood() || !strings.isGood()
            || oType != DRW_MLeader::kDwgClassNum)
            return false;
        if (body.getBitShort() != 2u || body.getBitLong() != 1)
            return false;
        const std::uint8_t hasLastPoint = body.getBit();
        const std::uint8_t hasDogleg = body.getBit();
        const DRW_Coord connection = body.get3BitDouble();
        const DRW_Coord direction = body.get3BitDouble();
        const std::int32_t rootBreakCount = body.getBitLong();
        const std::int32_t leaderIndex = body.getBitLong();
        const double landingDistance = body.getBitDouble();
        const std::int32_t leaderLineCount = body.getBitLong();
        const std::uint16_t attachmentDirection = body.getBitShort();
        if (!body.isGood() || hasLastPoint != 1u || hasDogleg != 1u
            || !std::isfinite(connection.x) || !std::isfinite(connection.y)
            || !std::isfinite(connection.z) || !std::isfinite(direction.x)
            || !std::isfinite(direction.y) || !std::isfinite(direction.z)
            || rootBreakCount != 0 || leaderIndex != 0
            || landingDistance != 0.0 || leaderLineCount != 0
            || attachmentDirection != 0u)
            return false;

        (void)body.getBitDouble(); // overall scale
        const DRW_Coord base = body.get3BitDouble();
        (void)body.getBitDouble(); // text height
        (void)body.getBitDouble(); // arrow head size
        (void)body.getBitDouble(); // landing gap
        (void)body.getBitShort(); // style left attach
        (void)body.getBitShort(); // style right attach
        (void)body.getBitShort(); // text alignment
        (void)body.getBitShort(); // attachment type
        const std::uint8_t hasText = body.getBit();
        const UTF8STRING label = strings.getVariableText(kVersion);
        const DRW_Coord textNormal = body.get3BitDouble();
        const DRW_Coord textLocation = body.get3BitDouble();
        const DRW_Coord textDirection = body.get3BitDouble();
        (void)body.getBitDouble(); // text rotation
        (void)body.getBitDouble(); // boundary width
        (void)body.getBitDouble(); // boundary height
        (void)body.getBitDouble(); // line spacing factor
        (void)body.getBitShort(); // line spacing style
        std::int32_t textRgb = -1;
        bool textHasRgb = false;
        std::uint8_t textMethod = 0u;
        std::uint8_t textFlags = 0u;
        (void)body.getCmColor(kVersion, &textRgb, &strings, nullptr, nullptr,
                              &textHasRgb, &textMethod, &textFlags, nullptr);
        (void)body.getBitShort(); // alignment
        (void)body.getBitShort(); // flow direction
        std::int32_t fillRgb = -1;
        bool fillHasRgb = false;
        std::uint8_t fillMethod = 0u;
        std::uint8_t fillFlags = 0u;
        (void)body.getCmColor(kVersion, &fillRgb, &strings, nullptr, nullptr,
                              &fillHasRgb, &fillMethod, &fillFlags, nullptr);
        (void)body.getBitDouble(); // background scale
        (void)body.getBitLong(); // background transparency
        (void)body.getBit(); // fill enabled
        (void)body.getBit(); // mask fill
        (void)body.getBitShort(); // column type
        (void)body.getBit(); // automatic text height
        (void)body.getBitDouble(); // column width
        (void)body.getBitDouble(); // column gutter
        (void)body.getBit(); // reversed column flow
        if (!body.isGood() || !strings.isGood() || hasText != 1u
            || label.empty() || label.front() != 'M' || !std::isfinite(base.x)
            || !std::isfinite(base.y) || !std::isfinite(base.z)
            || !std::isfinite(textNormal.x) || !std::isfinite(textNormal.y)
            || !std::isfinite(textNormal.z) || !std::isfinite(textLocation.x)
            || !std::isfinite(textLocation.y) || !std::isfinite(textLocation.z)
            || !std::isfinite(textDirection.x) || !std::isfinite(textDirection.y)
            || !std::isfinite(textDirection.z) || textRgb != -1 || textHasRgb
            || textFlags != 0u || fillRgb != -1 || fillHasRgb
            || fillFlags != 0u)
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

bool scanColumnSizes(const Frame& frame, std::int32_t expectedCount) {
    Probe scanner;
    dwgBuffer body(frame.body.data(), frame.body.size());
    dwgBuffer strings = body.forkIndependent();
    std::uint64_t startBit = 0u;
    std::uint64_t endBit = 0u;
    std::int32_t count = 0;
    if (!scanner.locateColumnSizeCount(frame, body, strings, startBit, endBit,
                                       count)
        || count != expectedCount)
        return false;
    for (std::int32_t i = 0; i < count; ++i) {
        const double size = body.getBitDouble();
        if (!body.isGood() || !std::isfinite(size) || size != 1.0)
            return false;
    }
    return body.isGood();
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

DRW_MLeader makeMLeader(std::uint32_t columnSizeCount) {
    DRW_MLeader mleader;
    mleader.handle = kMLeaderHandle;
    DRW_MLeaderRoot root;
    root.isContentValid = true;
    root.unknown291 = true;
    root.connectionPoint = DRW_Coord{0.0, 0.0, 0.0};
    root.direction = DRW_Coord{1.0, 0.0, 0.0};
    mleader.context.roots.push_back(std::move(root));
    mleader.context.hasTextContents = true;
    mleader.context.textLabel = "M";
    mleader.context.textNormal = DRW_Coord{0.0, 0.0, 1.0};
    mleader.context.textDirection = DRW_Coord{1.0, 0.0, 0.0};
    mleader.context.columnSizes.reserve(columnSizeCount);
    for (std::uint32_t i = 0u; i < columnSizeCount; ++i)
        mleader.context.columnSizes.push_back(1.0);
    return mleader;
}

int runColumnSizeCountCase() {
    DRW_MLeader source = makeMLeader(kColumnSizeCount);
    Frame maximum;
    if (!makeFrame(source, maximum)) {
        std::cerr << "could not encode AC1024 MLEADER text-column control\n";
        return 1;
    }

    Probe scanner;
    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t encodedCount = 0;
    dwgBuffer body(maximum.body.data(), maximum.body.size());
    dwgBuffer strings = body.forkIndependent();
    if (!scanner.locateColumnSizeCount(maximum, body, strings, countStartBit,
                                      countEndBit, encodedCount)
        || encodedCount != static_cast<std::int32_t>(kColumnSizeCount)
        || !scanColumnSizes(maximum, encodedCount)) {
        std::cerr << "AC1024 MLEADER column-size scanner found an invalid body\n";
        return 2;
    }

    Probe probe;
    if (!probe.parse(maximum.body, maximum.handleStreamBits)
        || probe.context.roots.size() != 1u
        || !probe.context.hasTextContents
        || probe.context.columnSizes.size() != kColumnSizeCount
        || probe.context.columnSizes.front() != 1.0
        || probe.context.columnSizes.back() != 1.0) {
        std::cerr << "AC1024 MLEADER maximum column-size control failed\n";
        return 3;
    }

    std::vector<std::uint8_t> overLimit = maximum.body;
    if (!patchBitLong(overLimit, countStartBit, kOverLimitColumnSizeCount,
                      countEndBit)) {
        std::cerr << "could not patch same-width AC1024 MLEADER column-size count\n";
        return 4;
    }
    Frame mutation = maximum;
    mutation.body = overLimit;
    std::uint64_t verifyStartBit = 0u;
    std::uint64_t verifyEndBit = 0u;
    std::int32_t mutatedCount = 0;
    dwgBuffer mutatedBody(mutation.body.data(), mutation.body.size());
    dwgBuffer mutatedStrings = mutatedBody.forkIndependent();
    Probe mutationScanner;
    if (!mutationScanner.locateColumnSizeCount(
            mutation, mutatedBody, mutatedStrings, verifyStartBit,
            verifyEndBit, mutatedCount)
        || verifyStartBit != countStartBit || verifyEndBit != countEndBit
        || mutatedCount != kOverLimitColumnSizeCount) {
        std::cerr << "mutated MLEADER column-size count left its original field\n";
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
        std::cerr << "same-width MLEADER column-size mutation changed " << changedBits
                  << " bits instead of one\n";
        return 7;
    }

    DRW_TextCodec badCodec;
    badCodec.setVersion(kVersion, false);
    dwgBuffer badInput(overLimit.data(), overLimit.size(), &badCodec);
    if (probe.parseDwg(kVersion, &badInput, maximum.handleStreamBits)
        || badInput.isGood() || probe.handle != DRW::NoHandle
        || !probe.context.roots.empty()) {
        std::cerr << "over-limit MLEADER column-size count did not refuse and reset\n";
        return 8;
    }

    DRW_MLeader correctedSource = makeMLeader(1u);
    Frame corrected;
    if (!makeFrame(correctedSource, corrected)
        || !probe.parse(corrected.body, corrected.handleStreamBits)
        || probe.context.roots.size() != 1u
        || !probe.context.hasTextContents
        || probe.context.columnSizes.size() != 1u) {
        std::cerr << "corrected same-instance MLEADER column-size-count retry failed\n";
        return 9;
    }

    std::cout << "AC1024 MLEADER column-size count and retry: PASS "
              << "positiveCount=" << kColumnSizeCount
              << " mutatedCount=" << mutatedCount
              << " objectBytes=" << maximum.body.size()
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main() {
    return runColumnSizeCountCase();
}
