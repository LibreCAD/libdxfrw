// SPDX-License-Identifier: GPL-2.0-or-later
// Literal parent handle-stream controls for classic POLYLINE encoders.
#include "drw_entities.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgwriter21.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>

class DwgPolylineTraceTestAccess {
public:
    static std::vector<std::uint32_t> vertices(const DRW_Polyline& polyline) {
        return {polyline.hadlesList.begin(), polyline.hadlesList.end()};
    }
    static std::uint8_t sequenceRole(const DRW_Polyline& polyline) {
        return polyline.seqEndH.code;
    }
};

namespace {
struct Probe : DRW_Polyline {
    using DRW_Polyline::encodeDwg;
    using DRW_Polyline::parseDwg;
};

constexpr std::array<std::uint32_t, 4> vertices{{0x130u, 0x451u, 0x999u, 0x21fu}};
constexpr std::uint32_t seqEnd = 0xa50u;

std::size_t prepare(Probe& polyline, int flags) {
    polyline.handle = 0x120u;
    polyline.flags = flags;
    const bool mesh = flags == 16;
    const bool polyface = flags == 64;
    if (mesh || polyface) {
        polyline.vertexcount = mesh ? 2 : 3;
        polyline.facecount = mesh ? 2 : 1;
    }
    const std::array<DRW_Coord, 4> corners{{
        {0., 0., 0.}, {1., 0., 0.}, {1., 1., 0.}, {0., 1., 0.}}};
    const std::size_t vertexCount = mesh || polyface ? vertices.size() : 3u;
    for (std::size_t i = 0; i < vertexCount; ++i) {
        auto vertex = std::make_shared<DRW_Vertex>();
        vertex->handle = vertices[i];
        if (polyface && i == 3u) {
            vertex->flags = 128;
            vertex->vindex1 = 1;
            vertex->vindex2 = 2;
            vertex->vindex3 = 3;
        } else {
            vertex->basePoint = corners[i];
            vertex->flags = mesh ? 64 : polyface ? (64 | 128) : flags == 8 ? 32 : 0;
        }
        polyline.appendVertex(vertex);
    }
    polyline.setDwgSeqEndHandle(seqEnd);
    return vertexCount;
}

bool check(DRW::Version version, int flags) {
    Probe polyline;
    const auto vertexCount = prepare(polyline, flags);
    dwgBufferW body, handles;
    if (!polyline.encodeDwg(version, &body, 0u, nullptr, &handles)
        || !body.isGood() || !handles.isGood()) return false;
    const auto& occurrences = handles.handleOccurrences();
    const bool modern = version >= DRW::AC1018;
    const std::size_t count = modern ? vertexCount + 1u : 3u;
    if (occurrences.size() < count) return false;
    const auto first = occurrences.size() - count;
    const bool surface = flags == 16 || flags == 64;
    // The modern mesh/polyface vertex role still needs a specification and
    // producer reconciliation. The SEQEND role is supported by both.
    const auto role = modern && !surface ? DRW::DwgHardOwnership
        : !modern && surface ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
    const auto sequenceRole = modern || surface ? DRW::DwgHardOwnership : DRW::DwgHardPointer;
    const auto start = occurrences[first].startBit;
    if ((start & 7u) != 0u) return false;
    dwgHandle sentinel; sentinel.code = DRW::DwgSoftPointer; sentinel.ref = 0xbeefu;
    handles.putHandle(sentinel);
    dwgBuffer reader(handles.data().data(), handles.size());
    if (!reader.setPosition(start / 8u)) return false;
    for (std::size_t i = 0; i < count - 1u; ++i) {
        const auto expected = modern || i == 0u ? vertices[i] : vertices[vertexCount - 1u];
        const auto token = reader.getHandle();
        if (!reader.isGood() || token.code != role || token.ref != expected) return false;
    }
    const auto terminator = reader.getHandle();
    if (!reader.isGood() || terminator.code != sequenceRole || terminator.ref != seqEnd) return false;
    const auto after = reader.getHandle();
    return reader.isGood() && after.code == DRW::DwgSoftPointer && after.ref == 0xbeefu;
}

bool checkHistoricalReader(int flags) {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    Probe polyline;
    const auto vertexCount = prepare(polyline, flags);
    const bool surface = flags == 16 || flags == 64;
    if (!writer.encodeEntity(&polyline)) return false;
    const auto& frame = writer.buffer();
    dwgBuffer framed(frame.data(), frame.size());
    const auto length = framed.getModularShort();
    const auto offset = framed.getPosition();
    if (!framed.isGood() || length <= 0 || offset > frame.size()
        || static_cast<std::size_t>(length) > frame.size() - offset) return false;
    const std::vector<std::uint8_t> data(frame.begin() + offset, frame.begin() + offset + length);
    const std::vector<std::uint32_t> expectedVertices(vertices.begin(), vertices.begin() + vertexCount);
    for (const bool oldRole : {false, true}) {
        auto candidate = data;
        for (std::size_t i = 0; i <= vertexCount; ++i) {
            const bool sequence = i == vertexCount;
            const auto target = sequence ? seqEnd : vertices[i];
            const std::array<std::uint8_t, 3> token{{
                static_cast<std::uint8_t>(surface && !sequence ? 0x52u : 0x32u),
                static_cast<std::uint8_t>(target >> 8u), static_cast<std::uint8_t>(target)}};
            const auto match = std::search(candidate.begin(), candidate.end(), token.begin(), token.end());
            if (match == candidate.end()
                || std::search(match + 1, candidate.end(), token.begin(), token.end()) != candidate.end())
                return false;
            if (oldRole) *match = 0x52u;
        }
        dwgBuffer buffer(candidate.data(), candidate.size());
        Probe parsed;
        if (!parsed.parseDwg(DRW::AC1021, &buffer, 0u) || !buffer.isGood()
            || parsed.flags != flags
            || DwgPolylineTraceTestAccess::vertices(parsed) != expectedVertices
            || parsed.dwgSeqEndHandle() != seqEnd
            || DwgPolylineTraceTestAccess::sequenceRole(parsed)
                != (oldRole ? DRW::DwgHardPointer : DRW::DwgHardOwnership)) return false;
    }
    return true;
}
}
int main() {
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                DRW::AC1024, DRW::AC1027, DRW::AC1032})
        for (const int flags : {0, 8, 16, 64})
            if (!check(version, flags)) {
                std::cerr << "POLYLINE owned-handle role mismatch version="
                          << int(version) << " flags=" << flags << '\n';
                return 1;
            }
    for (const int flags : {0, 8, 16, 64})
        if (!checkHistoricalReader(flags)) {
            std::cerr << "historical POLYLINE handle-role readback failed, flags=" << flags << '\n';
            return 1;
        }
    std::cout << "POLYLINE owned-handle roles PASS\n";
    return 0;
}
