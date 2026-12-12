// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "dwg_ac1024_count_frame_fixture.h"
#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "dwg_count_bitlong_patch_fixture.h"
#include "intern/dwgobjectframe.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgwriter24.h"
#include <algorithm>
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace mleader_count_security {
using dwg_ac1024_count_frame::Frame;
using dwg_ac1024_count_frame::FrameWriter;
constexpr DRW::Version kVersion = DRW::AC1024;


class ProbeBase : public DRW_MLeader {
public:
    using DRW_MLeader::parseDwg;

    bool parse(std::vector<std::uint8_t>& bytes,
               std::uint32_t handleStreamBits) {
        DRW_TextCodec codec;
        codec.setVersion(kVersion, false);
        dwgBuffer input(bytes.data(), bytes.size(), &codec);
        return parseDwg(kVersion, &input, handleStreamBits) && input.isGood();
    }

    bool locateRootLinePrefix(const Frame& frame, dwgBuffer& body) {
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
        const std::int32_t rootBreakCount = body.getBitLong();
        if (!body.isGood() || contentValid != 1u || unknown291 != 1u
            || !std::isfinite(connection.x) || !std::isfinite(connection.y)
            || !std::isfinite(connection.z) || !std::isfinite(direction.x)
            || !std::isfinite(direction.y) || !std::isfinite(direction.z)
            || rootBreakCount != 0)
            return false;
        (void)body.getBitLong(); // leader index
        (void)body.getBitDouble(); // landing distance
        return true;
    }
};


inline bool makeFrame(DRW_MLeader& mleader, Frame& output) {
    DRW_Header header;
    FrameWriter writer(nullptr, &header);
    const bool prepared = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects();
    return prepared && writer.encodeEntity(&mleader)
        && writer.copyFrame(mleader.handle, output);
}

using dwg_count_patch_fixture::patchBitLong;

} // namespace mleader_count_security
