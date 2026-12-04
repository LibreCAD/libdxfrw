// SPDX-License-Identifier: GPL-2.0-or-later
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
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
constexpr std::uint32_t kMaximumVertexCount = DRW_Mesh::kMaxMeshItems;
constexpr std::int32_t kOverLimitVertexCount =
    static_cast<std::int32_t>(kMaximumVertexCount + 1u);
constexpr std::uint32_t kEntityHandle = 0x120u;

class FrameWriter24 final : public dwgWriter24 {
public:
    using dwgWriter24::dwgWriter24;

    bool copyFrameBody(std::uint32_t handle,
                       std::vector<std::uint8_t>& body,
                       std::uint32_t& objectDataBits,
                       std::uint32_t& handleStreamBits) const {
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
        dwgBuffer source(const_cast<std::uint8_t*>(bytes.data()), bytes.size());
        DwgObjectFrame frame;
        if (!frame.readAt(source, kVersion, found->second))
            return false;
        body = frame.body();
        objectDataBits = frame.objectDataBitSize();
        handleStreamBits = frame.handleStreamBitSize();
        return !body.empty();
    }
};

class MeshProbe final : public DRW_Mesh {
public:
    using DRW_Mesh::parseDwg;

    bool findVertexCount(const std::vector<std::uint8_t>& data,
                         std::uint32_t handleStreamBits,
                         std::uint64_t& countStartBit,
                         std::uint64_t& countEndBit,
                         std::int32_t& count) {
        dwgBuffer body(const_cast<std::uint8_t*>(data.data()), data.size());
        if (!DRW_Entity::parseDwgCommon(kVersion, &body, handleStreamBits)
            || !body.isGood())
            return false;
        if (oType != DRW_Mesh::kDwgClassNum)
            return false;
        const std::uint16_t meshVersion = body.getBitShort();
        const std::uint8_t blendCrease = body.getBit();
        const std::int32_t subdivisionLevel = body.getBitLong();
        if (!body.isGood() || meshVersion != 2u || blendCrease != 0u
            || subdivisionLevel != 0)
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

bool makeMeshFrame(std::uint32_t vertexCount,
                   std::vector<std::uint8_t>& body,
                   std::uint32_t& objectDataBits,
                   std::uint32_t& handleStreamBits) {
    DRW_Header header;
    FrameWriter24 writer(nullptr, &header);
    if (!prepareWriter(writer))
        return false;

    DRW_Mesh mesh;
    mesh.handle = kEntityHandle;
    mesh.vertices.assign(vertexCount, DRW_Coord{0.0, 0.0, 0.0});
    return writer.encodeEntity(&mesh)
        && writer.copyFrameBody(mesh.handle, body, objectDataBits,
                                handleStreamBits);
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

bool parseMesh(MeshProbe& mesh, std::vector<std::uint8_t>& body,
               std::uint32_t handleStreamBits) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(body.data(), body.size(), &codec);
    return mesh.parseDwg(kVersion, &input, handleStreamBits)
        && input.isGood();
}

int runVertexCountCase() {
    std::vector<std::uint8_t> maximum;
    std::uint32_t objectDataBits = 0u;
    std::uint32_t handleStreamBits = 0u;
    if (!makeMeshFrame(kMaximumVertexCount, maximum, objectDataBits,
                       handleStreamBits)) {
        std::cerr << "could not encode AC1024 MESH vertex-count control\n";
        return 1;
    }

    MeshProbe probe;
    std::uint64_t countStartBit = 0u;
    std::uint64_t countEndBit = 0u;
    std::int32_t encodedCount = 0;
    const bool countFound = probe.findVertexCount(
        maximum, handleStreamBits, countStartBit, countEndBit, encodedCount);
    if (!countFound || encodedCount != static_cast<std::int32_t>(kMaximumVertexCount)) {
        std::cerr << "count scanner found=" << countFound << " count="
                  << encodedCount << '\n';
        std::cerr << "AC1024 MESH vertex-count scanner found an unexpected frame\n";
        return 2;
    }
    if (!parseMesh(probe, maximum, handleStreamBits)
        || probe.vertices.size() != kMaximumVertexCount
        || !probe.faces.empty() || !probe.edges.empty() || !probe.creases.empty()) {
        std::cerr << "AC1024 MESH maximum vertex-count control failed\n";
        return 3;
    }

    std::vector<std::uint8_t> overLimit = maximum;
    if (!patchBitLong(overLimit, countStartBit, kOverLimitVertexCount,
                      countEndBit)) {
        std::cerr << "could not patch same-width AC1024 MESH vertex count\n";
        return 4;
    }
    std::uint64_t verifyStartBit = 0u;
    std::uint64_t verifyEndBit = 0u;
    std::int32_t mutatedCount = 0;
    if (!probe.findVertexCount(overLimit, handleStreamBits, verifyStartBit,
                               verifyEndBit, mutatedCount)
        || verifyStartBit != countStartBit || verifyEndBit != countEndBit
        || mutatedCount != kOverLimitVertexCount) {
        std::cerr << "mutated AC1024 MESH vertex count changed fields\n";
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
                std::cerr << "MESH mutation changed bits outside vertex count\n";
                return 6;
            }
            ++changedBits;
        }
    }
    if (changedBits != 1u) {
        std::cerr << "same-width MESH count mutation changed " << changedBits
                  << " bits instead of one\n";
        return 7;
    }

    DRW_TextCodec badCodec;
    badCodec.setVersion(kVersion, false);
    dwgBuffer badInput(overLimit.data(), overLimit.size(), &badCodec);
    if (probe.parseDwg(kVersion, &badInput, handleStreamBits)
        || badInput.isGood() || probe.handle != DRW::NoHandle
        || !probe.vertices.empty() || !probe.faces.empty() || !probe.edges.empty()
        || !probe.creases.empty()) {
        std::cerr << "over-limit AC1024 MESH count did not refuse and reset\n";
        return 8;
    }

    std::vector<std::uint8_t> corrected;
    std::uint32_t correctedObjectDataBits = 0u;
    std::uint32_t correctedHandleStreamBits = 0u;
    if (!makeMeshFrame(2u, corrected, correctedObjectDataBits,
                       correctedHandleStreamBits)) {
        std::cerr << "could not encode corrected AC1024 MESH retry\n";
        return 9;
    }
    if (!parseMesh(probe, corrected, correctedHandleStreamBits)
        || probe.vertices.size() != 2u || probe.vertices[0].x != 0.0
        || probe.vertices[1].x != 0.0 || !probe.faces.empty()) {
        std::cerr << "corrected same-object AC1024 MESH retry failed\n";
        return 10;
    }

    std::cout << "AC1024 MESH vertex count and retry: PASS "
              << "positiveCount=" << kMaximumVertexCount
              << " mutatedCount=" << mutatedCount
              << " objectBytes=" << maximum.size()
              << " objectDataBits=" << objectDataBits
              << " handleStreamBits=" << handleStreamBits
              << " changedCountBits=" << changedBits << '\n';
    return 0;
}

} // namespace

int main() {
    return runVertexCountCase();
}
