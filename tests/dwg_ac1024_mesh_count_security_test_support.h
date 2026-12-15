// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DWG_AC1024_MESH_COUNT_SECURITY_TEST_SUPPORT_H
#define DWG_AC1024_MESH_COUNT_SECURITY_TEST_SUPPORT_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwgwriter24.h"

namespace MeshCountSecurityTest {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kEntityHandle = 0x120u;

struct Frame {
    std::vector<std::uint8_t> body;
    std::uint32_t objectDataBits{0u};
    std::uint32_t handleStreamBits{0u};
};

class Probe final : public DRW_Mesh {
public:
    using DRW_Mesh::parseDwg;

    bool parse(std::vector<std::uint8_t>& body,
               std::uint32_t handleStreamBits) {
        DRW_TextCodec codec;
        codec.setVersion(kVersion, false);
        dwgBuffer input(body.data(), body.size(), &codec);
        return parseDwg(kVersion, &input, handleStreamBits) && input.isGood();
    }

    bool beginScan(const std::vector<std::uint8_t>& bytes,
                   std::uint32_t handleStreamBits,
                   dwgBuffer& body) {
        body = dwgBuffer(const_cast<std::uint8_t*>(bytes.data()), bytes.size());
        if (!DRW_Entity::parseDwgCommon(kVersion, &body, handleStreamBits)
            || !body.isGood() || oType != DRW_Mesh::kDwgClassNum)
            return false;
        const std::uint16_t meshVersion = body.getBitShort();
        const std::uint8_t blendCrease = body.getBit();
        const std::int32_t subdivisionLevel = body.getBitLong();
        return body.isGood() && meshVersion == 2u && blendCrease == 0u
            && subdivisionLevel == 0;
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
        dwgBuffer source(const_cast<std::uint8_t*>(bytes.data()), bytes.size());
        DwgObjectFrame frame;
        if (!frame.readAt(source, kVersion, found->second))
            return false;
        output.body = frame.body();
        output.objectDataBits = frame.objectDataBitSize();
        output.handleStreamBits = frame.handleStreamBitSize();
        return !output.body.empty();
    }
};

inline bool makeFrame(DRW_Mesh& mesh, Frame& output) {
    DRW_Header header;
    FrameWriter writer(nullptr, &header);
    const bool prepared = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub()
        && writer.writeDwgHeader()
        && writer.writeDwgClasses()
        && writer.writeDwgObjects();
    return prepared && writer.encodeEntity(&mesh)
        && writer.copyFrame(mesh.handle, output);
}

inline bool patchBitLong(std::vector<std::uint8_t>& data,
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

} // namespace MeshCountSecurityTest

#endif // DWG_AC1024_MESH_COUNT_SECURITY_TEST_SUPPORT_H
