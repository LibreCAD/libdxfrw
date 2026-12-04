// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgwriter21.h"

namespace {

constexpr DRW::Version kVersion = DRW::AC1021;
constexpr std::uint32_t kMaxOwnedObjectCount = 1000000u;
constexpr std::int32_t kOverLimitOwnedObjectCount = 1000001;

class PolylineProbe final : public DRW_Polyline {
public:
    using DRW_Polyline::parseDwg;

    bool findOwnedObjectCount(std::vector<std::uint8_t>& data,
                              std::uint64_t& countStartBit,
                              std::uint64_t& countEndBit,
                              std::int32_t& count) {
        dwgBuffer body(data.data(), data.size());
        if (!DRW_Entity::parseDwgCommon(kVersion, &body, 0u)
            || !body.isGood() || oType != 0x0f) // 2D POLYLINE
            return false;

        // ODA v5.4.1 §20.4.16: 2D POLYLINE fields before the R2004+ owned
        // object count, followed by one VERTEX hard-owner handle per count.
        (void)body.getBitShort(); // Flags.
        (void)body.getBitShort(); // Curve type.
        (void)body.getBitDouble(); // Default start width.
        (void)body.getBitDouble(); // Default end width.
        (void)body.getThickness(true);
        (void)body.getBitDouble(); // Elevation.
        (void)body.getExtrusion(true);
        countStartBit = body.getPosition() * 8u + body.getBitPos();
        count = body.getBitLong();
        countEndBit = body.getPosition() * 8u + body.getBitPos();
        return body.isGood() && countStartBit < countEndBit;
    }
};

std::vector<std::uint8_t> makePolylineObject(std::uint32_t vertexCount) {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    DRW_Polyline polyline;
    polyline.handle = 0x120u;
    polyline.setDwgSeqEndHandle(0xa50u);

    // Repeated references keep the generated full-count handle run compact.
    // This low-level entity parser test qualifies the count guard, not target
    // graph uniqueness or complete drawing closure.
    auto vertex = std::make_shared<DRW_Vertex>();
    vertex->handle = 0x130u;
    for (std::uint32_t i = 0u; i < vertexCount; ++i)
        polyline.appendVertex(vertex);

    if (!writer.encodeEntity(&polyline))
        return {};
    const std::vector<std::uint8_t>& framed = writer.buffer();
    dwgBuffer reader(framed.data(), framed.size());
    const int objectBytes = reader.getModularShort();
    const std::size_t objectStart = reader.getPosition();
    if (!reader.isGood() || objectBytes <= 0
        || objectStart > framed.size()
        || static_cast<std::size_t>(objectBytes) > framed.size() - objectStart)
        return {};
    return {framed.begin() + static_cast<std::ptrdiff_t>(objectStart),
            framed.begin() + static_cast<std::ptrdiff_t>(objectStart
                + static_cast<std::size_t>(objectBytes))};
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

int runOwnedCountCase() {
    std::vector<std::uint8_t> maximum =
        makePolylineObject(kMaxOwnedObjectCount);
    if (maximum.empty()) {
        std::cerr << "could not encode AC1021 POLYLINE maximum-count control\n";
        return 1;
    }

    PolylineProbe probe;
    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t encodedCount = 0;
    if (!probe.findOwnedObjectCount(maximum, countStartBit, countEndBit,
                                    encodedCount)
        || encodedCount != static_cast<std::int32_t>(kMaxOwnedObjectCount)) {
        std::cerr << "AC1021 POLYLINE count scanner found an unexpected field\n";
        return 2;
    }

    dwgBuffer validInput(maximum.data(), maximum.size());
    if (!probe.parseDwg(kVersion, &validInput, 0u) || !validInput.isGood()
        || probe.handle != 0x120u
        || probe.dwgHandleListSize() != kMaxOwnedObjectCount
        || probe.dwgSeqEndHandle() != 0xa50u) {
        std::cerr << "AC1021 POLYLINE maximum-count control failed\n";
        return 3;
    }

    std::vector<std::uint8_t> overLimit = maximum;
    if (!patchBitLong(overLimit, countStartBit, kOverLimitOwnedObjectCount,
                      countEndBit)) {
        std::cerr << "could not patch same-width POLYLINE owned count\n";
        return 4;
    }
    std::uint64_t verifyStartBit = 0u;
    std::uint64_t verifyEndBit = 0u;
    std::int32_t mutatedCount = 0;
    if (!probe.findOwnedObjectCount(overLimit, verifyStartBit, verifyEndBit,
                                    mutatedCount)
        || verifyStartBit != countStartBit || verifyEndBit != countEndBit
        || mutatedCount != kOverLimitOwnedObjectCount) {
        std::cerr << "mutated POLYLINE owned count did not stay in its field\n";
        return 5;
    }
    std::size_t changedBits = 0u;
    for (std::uint64_t bit = 0u; bit < overLimit.size() * 8u; ++bit) {
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        const bool before = (maximum[static_cast<std::size_t>(bit / 8u)] & mask) != 0u;
        const bool after = (overLimit[static_cast<std::size_t>(bit / 8u)] & mask) != 0u;
        if (before != after) {
            if (bit < countStartBit || bit >= countEndBit) {
                std::cerr << "POLYLINE mutation changed bits outside the count\n";
                return 6;
            }
            ++changedBits;
        }
    }
    if (changedBits != 1u) {
        std::cerr << "same-width POLYLINE count mutation was not isolated\n";
        return 7;
    }

    dwgBuffer overLimitInput(overLimit.data(), overLimit.size());
    if (probe.parseDwg(kVersion, &overLimitInput, 0u)
        || overLimitInput.isGood() || probe.handle != 0u
        || probe.flags != 0 || probe.dwgHandleListSize() != 0u
        || probe.dwgSeqEndHandle() != 0u) {
        std::cerr << "over-limit POLYLINE count did not refuse and reset\n";
        return 8;
    }

    const std::vector<std::uint8_t> corrected = makePolylineObject(2u);
    dwgBuffer retryInput(corrected.data(), corrected.size());
    if (corrected.empty() || !probe.parseDwg(kVersion, &retryInput, 0u)
        || !retryInput.isGood() || probe.handle != 0x120u
        || probe.dwgHandleListSize() != 2u
        || probe.dwgSeqEndHandle() != 0xa50u) {
        std::cerr << "corrected same-object POLYLINE retry failed\n";
        return 9;
    }

    std::cout << "AC1021 POLYLINE owned-object count and retry: PASS "
              << "maximumCount=" << kMaxOwnedObjectCount
              << " mutatedCount=" << kOverLimitOwnedObjectCount
              << " objectBytes=" << maximum.size()
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2 || std::string(argv[1]) != "--security-owned-count") {
        std::cerr << "expected --security-owned-count\n";
        return 64;
    }
    return runOwnedCountCase();
}
