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
constexpr std::uint32_t kMaximumVertexCount = 1000000u;
constexpr std::int32_t kOverLimitVertexCount = 1000001;

enum class CountField { VertexCount, BulgeCount, WidthCount };

class LWPolylineProbe final : public DRW_LWPolyline {
public:
    using DRW_LWPolyline::parseDwg;

    bool findCount(const std::vector<std::uint8_t>& data, CountField field,
                   std::uint64_t& countStartBit,
                   std::uint64_t& countEndBit, std::int32_t& count) {
        dwgBuffer body(data.data(), data.size());
        if (!DRW_Entity::parseDwgCommon(kVersion, &body, 0u)
            || !body.isGood() || oType != 77u)
            return false;
        const std::uint16_t flags = body.getBitShort();
        if (field != CountField::VertexCount) {
            const std::uint16_t requiredFlag =
                field == CountField::BulgeCount ? 16u : 32u;
            if (!body.isGood() || (flags & requiredFlag) == 0u)
                return false;
            const std::int32_t vertexCount = body.getBitLong();
            if (!body.isGood()
                || vertexCount != static_cast<std::int32_t>(
                    kMaximumVertexCount))
                return false;
        }
        countStartBit = body.getPosition() * 8u + body.getBitPos();
        count = body.getBitLong();
        countEndBit = body.getPosition() * 8u + body.getBitPos();
        return body.isGood() && countStartBit < countEndBit;
    }
};

std::vector<std::uint8_t> makeLWPolylineObject(std::uint32_t vertexCount,
                                               bool includeBulges = false,
                                               bool includeWidths = false) {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    DRW_LWPolyline polyline;
    polyline.handle = 0x120u;

    // Shared input points keep the generated source compact in memory. The
    // writer emits their complete 2D coordinates for each AC1021 vertex.
    auto vertex = std::make_shared<DRW_Vertex2D>();
    vertex->x = 0.0;
    vertex->y = 0.0;
    if (includeBulges)
        vertex->bulge = 1.0;
    if (includeWidths) {
        vertex->stawidth = 1.0;
        vertex->endwidth = 2.0;
    }
    polyline.vertlist.assign(vertexCount, vertex);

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
            framed.begin() + static_cast<std::ptrdiff_t>(
                objectStart + static_cast<std::size_t>(objectBytes))};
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

int runCountCase(CountField field) {
    const bool bulgeCount = field == CountField::BulgeCount;
    const bool widthCount = field == CountField::WidthCount;
    const char* const countName = bulgeCount ? "bulge"
        : (widthCount ? "width" : "vertex");
    std::vector<std::uint8_t> maximum =
        makeLWPolylineObject(kMaximumVertexCount, bulgeCount, widthCount);
    if (maximum.empty()) {
        std::cerr << "could not encode AC1021 LWPOLYLINE maximum "
                  << countName << "-count control\n";
        return 1;
    }

    LWPolylineProbe probe;
    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t encodedCount = 0;
    if (!probe.findCount(maximum, field, countStartBit, countEndBit,
                         encodedCount)
        || encodedCount != static_cast<std::int32_t>(kMaximumVertexCount)) {
        std::cerr << "LWPOLYLINE " << countName
                  << " count scanner found an unexpected field\n";
        return 2;
    }

    dwgBuffer validInput(maximum.data(), maximum.size());
    if (!probe.parseDwg(kVersion, &validInput, 0u) || !validInput.isGood()
        || probe.handle != 0x120u
        || probe.vertexnum != static_cast<std::int32_t>(kMaximumVertexCount)
        || probe.vertlist.size() != kMaximumVertexCount
        || (bulgeCount
            && (probe.vertlist.front()->bulge != 1.0
                || probe.vertlist.back()->bulge != 1.0))
        || (widthCount
            && (probe.vertlist.front()->stawidth != 1.0
                || probe.vertlist.front()->endwidth != 2.0
                || probe.vertlist.back()->stawidth != 1.0
                || probe.vertlist.back()->endwidth != 2.0))) {
        std::cerr << "AC1021 LWPOLYLINE maximum " << countName
                  << "-count control failed\n";
        return 3;
    }

    std::vector<std::uint8_t> overLimit = maximum;
    if (!patchBitLong(overLimit, countStartBit, kOverLimitVertexCount,
                      countEndBit)) {
        std::cerr << "could not patch same-width LWPOLYLINE " << countName
                  << " count\n";
        return 4;
    }
    std::uint64_t verifyStartBit = 0u;
    std::uint64_t verifyEndBit = 0u;
    std::int32_t mutatedCount = 0;
    if (!probe.findCount(overLimit, field, verifyStartBit, verifyEndBit,
                         mutatedCount)
        || verifyStartBit != countStartBit || verifyEndBit != countEndBit
        || mutatedCount != kOverLimitVertexCount) {
        std::cerr << "mutated LWPOLYLINE " << countName
                  << " count did not stay in its field\n";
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
                std::cerr << countName
                          << " count mutation changed bits outside the field\n";
                return 6;
            }
            ++changedBits;
        }
    }
    if (changedBits != 1u) {
        std::cerr << "same-width LWPOLYLINE " << countName
                  << " count mutation changed " << changedBits
                  << " bits instead of one\n";
        return 7;
    }

    dwgBuffer overLimitInput(overLimit.data(), overLimit.size());
    if (probe.parseDwg(kVersion, &overLimitInput, 0u)
        || overLimitInput.isGood() || probe.handle != 0u
        || probe.vertexnum != 0 || !probe.vertlist.empty()) {
        std::cerr << "over-limit LWPOLYLINE " << countName
                  << " count did not refuse and reset\n";
        return 8;
    }

    const std::vector<std::uint8_t> corrected =
        makeLWPolylineObject(2u, bulgeCount, widthCount);
    dwgBuffer retryInput(corrected.data(), corrected.size());
    if (corrected.empty() || !probe.parseDwg(kVersion, &retryInput, 0u)
        || !retryInput.isGood() || probe.handle != 0x120u
        || probe.vertexnum != 2 || probe.vertlist.size() != 2u
        || (bulgeCount && probe.vertlist[0]->bulge != 1.0)
        || (widthCount && (probe.vertlist[0]->stawidth != 1.0
                           || probe.vertlist[0]->endwidth != 2.0))) {
        std::cerr << "corrected same-object LWPOLYLINE " << countName
                  << "-count retry failed\n";
        return 9;
    }

    std::cout << "AC1021 LWPOLYLINE " << countName
              << " count and retry: PASS "
              << "positiveCount=" << kMaximumVertexCount
              << " mutatedCount=" << kOverLimitVertexCount
              << " objectBytes=" << maximum.size()
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 1)
        return runCountCase(CountField::VertexCount);
    if (argc == 2 && std::string(argv[1]) == "--bulge-count")
        return runCountCase(CountField::BulgeCount);
    if (argc == 2 && std::string(argv[1]) == "--width-count")
        return runCountCase(CountField::WidthCount);
    std::cerr << "expected optional --bulge-count or --width-count selector\n";
    return 64;
}
