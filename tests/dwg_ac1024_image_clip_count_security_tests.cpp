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
constexpr std::uint32_t kImageHandle = 0x142u;
constexpr std::uint32_t kClipVertexCount = 100000u;
constexpr std::int32_t kOverLimitClipVertexCount = 100001;

struct Frame {
    std::vector<std::uint8_t> body;
    std::uint32_t handleStreamBits{0u};
};

class Probe final : public DRW_Image {
public:
    using DRW_Image::parseDwg;

    bool parse(std::vector<std::uint8_t>& bytes,
               std::uint32_t handleStreamBits) {
        DRW_TextCodec codec;
        codec.setVersion(kVersion, false);
        dwgBuffer input(bytes.data(), bytes.size(), &codec);
        return parseDwg(kVersion, &input, handleStreamBits) && input.isGood();
    }

    bool beginScan(const Frame& frame, dwgBuffer& body) {
        body = dwgBuffer(frame.body.data(), frame.body.size());
        if (!DRW_Entity::parseDwgCommon(kVersion, &body,
                                        frame.handleStreamBits)
            || !body.isGood() || oType != 101u)
            return false;
        const std::int32_t classVersion = body.getBitLong();
        const DRW_Coord basePoint = body.get3BitDouble();
        const DRW_Coord uVector = body.get3BitDouble();
        const DRW_Coord vVector = body.get3BitDouble();
        const double sizeU = body.getRawDouble();
        const double sizeV = body.getRawDouble();
        (void)body.getBitShort(); // display properties
        (void)body.getBit(); // clipping enabled
        (void)body.getRawChar8(); // brightness
        (void)body.getRawChar8(); // contrast
        (void)body.getRawChar8(); // fade
        (void)body.getBit(); // R2010+ clip mode
        const std::uint16_t boundaryType = body.getBitShort();
        return body.isGood() && classVersion >= 0 && classVersion <= 10
            && std::isfinite(basePoint.x) && std::isfinite(basePoint.y)
            && std::isfinite(basePoint.z) && std::isfinite(uVector.x)
            && std::isfinite(uVector.y) && std::isfinite(uVector.z)
            && std::isfinite(vVector.x) && std::isfinite(vVector.y)
            && std::isfinite(vVector.z) && std::isfinite(sizeU)
            && std::isfinite(sizeV) && boundaryType == 2u;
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

bool makeFrame(DRW_Image& image, Frame& output) {
    DRW_Header header;
    FrameWriter writer(nullptr, &header);
    const bool prepared = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects();
    return prepared && writer.encodeEntity(&image)
        && writer.copyFrame(image.handle, output);
}

bool locateClipCount(const Frame& frame, std::uint64_t& countStartBit,
                     std::uint64_t& countEndBit, std::int32_t& count,
                     dwgBuffer& body) {
    Probe scanner;
    if (!scanner.beginScan(frame, body))
        return false;
    countStartBit = body.getPosition() * 8u + body.getBitPos();
    count = body.getBitLong();
    countEndBit = body.getPosition() * 8u + body.getBitPos();
    return body.isGood() && countStartBit < countEndBit;
}

bool scanClipVertices(const Frame& frame, std::int32_t expectedCount) {
    dwgBuffer body(frame.body.data(), frame.body.size());
    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t count = 0;
    if (!locateClipCount(frame, countStartBit, countEndBit, count, body)
        || count != expectedCount)
        return false;
    for (std::int32_t i = 0; i < count; ++i) {
        const double x = body.getRawDouble();
        const double y = body.getRawDouble();
        if (!body.isGood() || !std::isfinite(x) || !std::isfinite(y))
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

DRW_Image makeImage(std::uint32_t vertexCount) {
    DRW_Image image;
    image.handle = kImageHandle;
    image.clip = 1;
    image.m_clipBoundaryType = 2;
    image.clipPath.reserve(vertexCount);
    const double twoPi = 2.0 * std::acos(-1.0);
    for (std::uint32_t i = 0u; i < vertexCount; ++i) {
        const double angle = twoPi * static_cast<double>(i)
            / static_cast<double>(vertexCount);
        image.clipPath.emplace_back(std::cos(angle), std::sin(angle), 0.0);
    }
    return image;
}

int runClipVertexCountCase() {
    DRW_Image source = makeImage(kClipVertexCount);
    Frame maximum;
    if (!makeFrame(source, maximum)) {
        std::cerr << "could not encode AC1024 IMAGE clip-vertex control\n";
        return 1;
    }

    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t encodedCount = 0;
    dwgBuffer body(maximum.body.data(), maximum.body.size());
    if (!locateClipCount(maximum, countStartBit, countEndBit, encodedCount,
                         body)
        || encodedCount != static_cast<std::int32_t>(kClipVertexCount)
        || !scanClipVertices(maximum, encodedCount)) {
        std::cerr << "AC1024 IMAGE clip count scanner found an invalid body\n";
        return 2;
    }

    Probe probe;
    if (!probe.parse(maximum.body, maximum.handleStreamBits)
        || probe.m_clipBoundaryType != 2
        || probe.clipPath.size() != kClipVertexCount
        || probe.clipPath.front().x != source.clipPath.front().x
        || probe.clipPath.back().y != source.clipPath.back().y) {
        std::cerr << "AC1024 IMAGE maximum clip-vertex control failed\n";
        return 3;
    }

    std::vector<std::uint8_t> overLimit = maximum.body;
    if (!patchBitLong(overLimit, countStartBit, kOverLimitClipVertexCount,
                      countEndBit)) {
        std::cerr << "could not patch same-width AC1024 IMAGE clip count\n";
        return 4;
    }
    Frame mutation = maximum;
    mutation.body = overLimit;
    std::uint64_t verifyStartBit = 0u;
    std::uint64_t verifyEndBit = 0u;
    std::int32_t mutatedCount = 0;
    dwgBuffer mutatedBody(mutation.body.data(), mutation.body.size());
    if (!locateClipCount(mutation, verifyStartBit, verifyEndBit, mutatedCount,
                         mutatedBody)
        || verifyStartBit != countStartBit || verifyEndBit != countEndBit
        || mutatedCount != kOverLimitClipVertexCount) {
        std::cerr << "mutated IMAGE clip count left its original field\n";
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
                std::cerr << "IMAGE clip-count mutation changed a neighboring field\n";
                return 6;
            }
            ++changedBits;
        }
    }
    if (changedBits != 1u) {
        std::cerr << "same-width IMAGE clip-count mutation changed " << changedBits
                  << " bits instead of one\n";
        return 7;
    }

    DRW_TextCodec badCodec;
    badCodec.setVersion(kVersion, false);
    dwgBuffer badInput(overLimit.data(), overLimit.size(), &badCodec);
    if (probe.parseDwg(kVersion, &badInput, maximum.handleStreamBits)
        || badInput.isGood() || probe.handle != DRW::NoHandle
        || !probe.clipPath.empty() || probe.m_clipBoundaryType != 0) {
        std::cerr << "over-limit IMAGE clip count did not refuse and reset\n";
        return 8;
    }

    DRW_Image correctedSource = makeImage(3u);
    Frame corrected;
    if (!makeFrame(correctedSource, corrected)
        || !probe.parse(corrected.body, corrected.handleStreamBits)
        || probe.m_clipBoundaryType != 2 || probe.clipPath.size() != 3u) {
        std::cerr << "corrected same-instance IMAGE clip-count retry failed\n";
        return 9;
    }

    std::cout << "AC1024 IMAGE clip-vertex count and retry: PASS "
              << "positiveCount=" << kClipVertexCount
              << " mutatedCount=" << mutatedCount
              << " objectBytes=" << maximum.body.size()
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main() {
    return runClipVertexCountCase();
}
