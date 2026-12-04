// SPDX-License-Identifier: GPL-2.0-or-later
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>

#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwgwriter24.h"

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kMaximumVertexCount = 1000000u;
constexpr std::int32_t kOverLimitVertexCount = 1000001;
constexpr std::uint32_t kEntityHandle = 0x120u;

class FrameWriter24 final : public dwgWriter24 {
public:
    using dwgWriter24::dwgWriter24;

    bool copyFrameBody(std::uint32_t handle,
                       std::vector<std::uint8_t>& body,
                       std::uint32_t& handleStreamBits) const {
        const auto found = std::find_if(m_objectMap.cbegin(), m_objectMap.cend(),
            [handle](const std::pair<std::uint32_t, std::uint32_t>& item) {
                return item.first == handle;
            });
        if (found == m_objectMap.cend())
            return false;
        const auto& bytes = buffer();
        if (found->second >= bytes.size())
            return false;
        dwgBuffer source(const_cast<std::uint8_t*>(bytes.data()), bytes.size());
        DwgObjectFrame frame;
        if (!frame.readAt(source, kVersion, found->second))
            return false;
        body = frame.body();
        handleStreamBits = frame.handleStreamBitSize();
        return !body.empty();
    }
};

class LWPolylineProbe final : public DRW_LWPolyline {
public:
    using DRW_LWPolyline::parseDwg;

    bool findVertexIdCount(const std::vector<std::uint8_t>& data,
                           std::uint32_t handleStreamBits,
                           std::uint64_t& countStartBit,
                           std::uint64_t& countEndBit,
                           std::int32_t& count) {
        dwgBuffer body(const_cast<std::uint8_t*>(data.data()), data.size());
        if (!DRW_Entity::parseDwgCommon(kVersion, &body, handleStreamBits)
            || !body.isGood() || oType != 77u)
            return false;
        const std::uint16_t flags = body.getBitShort();
        if (!body.isGood() || (flags & 1024u) == 0u)
            return false;
        const std::int32_t vertexCount = body.getBitLong();
        if (!body.isGood()
            || vertexCount != static_cast<std::int32_t>(kMaximumVertexCount))
            return false;
        countStartBit = body.getPosition() * 8u + body.getBitPos();
        count = body.getBitLong();
        countEndBit = body.getPosition() * 8u + body.getBitPos();
        return body.isGood() && countStartBit < countEndBit;
    }
};

bool prepareWriter(FrameWriter24& writer) {
    return writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub()
        && writer.writeDwgHeader()
        && writer.writeDwgClasses()
        && writer.writeDwgObjects();
}

bool makeLWPolylineFrame(std::uint32_t vertexCount,
                         std::vector<std::uint8_t>& body,
                         std::uint32_t& handleStreamBits) {
    DRW_Header header;
    FrameWriter24 writer(nullptr, &header);
    if (!prepareWriter(writer))
        return false;

    DRW_LWPolyline polyline;
    polyline.handle = kEntityHandle;
    auto vertex = std::make_shared<DRW_Vertex2D>();
    vertex->x = 0.0;
    vertex->y = 0.0;
    vertex->identifier = 1;
    polyline.vertlist.assign(vertexCount, vertex);
    return writer.encodeEntity(&polyline)
        && writer.copyFrameBody(polyline.handle, body, handleStreamBits);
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

int runVertexIdCountCase() {
    std::vector<std::uint8_t> maximum;
    std::uint32_t handleStreamBits = 0u;
    if (!makeLWPolylineFrame(kMaximumVertexCount, maximum,
                             handleStreamBits)) {
        std::cerr << "could not encode AC1024 LWPOLYLINE vertex-ID control\n";
        return 1;
    }

    LWPolylineProbe probe;
    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t encodedCount = 0;
    if (!probe.findVertexIdCount(maximum, handleStreamBits,
                                 countStartBit, countEndBit, encodedCount)
        || encodedCount != static_cast<std::int32_t>(kMaximumVertexCount)) {
        std::cerr << "AC1024 vertex-ID count scanner found an unexpected field\n";
        return 2;
    }

    dwgBuffer validInput(maximum.data(), maximum.size());
    if (!probe.parseDwg(kVersion, &validInput, handleStreamBits)
        || !validInput.isGood() || probe.handle != kEntityHandle
        || probe.vertexnum != static_cast<std::int32_t>(kMaximumVertexCount)
        || probe.vertlist.size() != kMaximumVertexCount
        || probe.vertlist.front()->identifier != 1
        || probe.vertlist.back()->identifier != 1) {
        std::cerr << "AC1024 LWPOLYLINE maximum vertex-ID control failed\n";
        return 3;
    }

    std::vector<std::uint8_t> overLimit = maximum;
    if (!patchBitLong(overLimit, countStartBit, kOverLimitVertexCount,
                      countEndBit)) {
        std::cerr << "could not patch same-width AC1024 vertexIdCount\n";
        return 4;
    }
    std::uint64_t verifyStartBit = 0u;
    std::uint64_t verifyEndBit = 0u;
    std::int32_t mutatedCount = 0;
    if (!probe.findVertexIdCount(overLimit, handleStreamBits,
                                 verifyStartBit, verifyEndBit, mutatedCount)
        || verifyStartBit != countStartBit || verifyEndBit != countEndBit
        || mutatedCount != kOverLimitVertexCount) {
        std::cerr << "mutated vertexIdCount did not stay in its field\n";
        return 5;
    }

    std::size_t changedBits = 0u;
    for (std::uint64_t bit = 0u; bit < overLimit.size() * 8u; ++bit) {
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        const bool before =
            (maximum[static_cast<std::size_t>(bit / 8u)] & mask) != 0u;
        const bool after =
            (overLimit[static_cast<std::size_t>(bit / 8u)] & mask) != 0u;
        if (before != after) {
            if (bit < countStartBit || bit >= countEndBit) {
                std::cerr << "vertex-ID mutation changed bits outside its count\n";
                return 6;
            }
            ++changedBits;
        }
    }
    if (changedBits != 1u) {
        std::cerr << "same-width vertexIdCount mutation changed " << changedBits
                  << " bits instead of one\n";
        return 7;
    }

    dwgBuffer overLimitInput(overLimit.data(), overLimit.size());
    if (probe.parseDwg(kVersion, &overLimitInput, handleStreamBits)
        || overLimitInput.isGood() || probe.handle != 0u
        || probe.vertexnum != 0 || !probe.vertlist.empty()) {
        std::cerr << "over-limit AC1024 vertexIdCount did not refuse and reset\n";
        return 8;
    }

    std::vector<std::uint8_t> corrected;
    std::uint32_t correctedHandleStreamBits = 0u;
    if (!makeLWPolylineFrame(2u, corrected, correctedHandleStreamBits)) {
        std::cerr << "could not encode corrected AC1024 vertex-ID retry\n";
        return 9;
    }
    dwgBuffer retryInput(corrected.data(), corrected.size());
    if (!probe.parseDwg(kVersion, &retryInput, correctedHandleStreamBits)
        || !retryInput.isGood() || probe.handle != kEntityHandle
        || probe.vertexnum != 2 || probe.vertlist.size() != 2u
        || probe.vertlist[0]->identifier != 1
        || probe.vertlist[1]->identifier != 1) {
        std::cerr << "corrected same-object AC1024 vertex-ID retry failed\n";
        return 10;
    }

    std::cout << "AC1024 LWPOLYLINE vertexIdCount and retry: PASS "
              << "positiveCount=" << kMaximumVertexCount
              << " mutatedCount=" << kOverLimitVertexCount
              << " objectBytes=" << maximum.size()
              << " handleStreamBits=" << handleStreamBits
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main() {
    return runVertexIdCountCase();
}
