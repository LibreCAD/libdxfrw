// SPDX-License-Identifier: GPL-2.0-or-later
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwgwriter24.h"

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::uint32_t kPolylineHandle = 0x120u;

struct Frame {
    std::vector<std::uint8_t> body;
    std::uint32_t objectDataBits{0u};
    std::uint32_t handleStreamBits{0u};
};

class FrameWriter24 final : public dwgWriter24 {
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
        output.objectDataBits = objectFrame.objectDataBitSize();
        output.handleStreamBits = objectFrame.handleStreamBitSize();
        return !output.body.empty();
    }
};

class PolylineProbe final : public DRW_Polyline {
public:
    using DRW_Polyline::parseDwg;

    struct MeshFields {
        std::uint64_t mStartBit{0u};
        std::uint64_t nStartBit{0u};
        std::uint16_t mCount{0u};
        std::uint16_t nCount{0u};
    };

    bool parse(std::vector<std::uint8_t>& body,
               std::uint32_t handleStreamBits) {
        DRW_TextCodec codec;
        codec.setVersion(kVersion, false);
        dwgBuffer input(body.data(), body.size(), &codec);
        return parseDwg(kVersion, &input, handleStreamBits) && input.isGood();
    }

    bool locateMeshFields(const Frame& frame, MeshFields& fields) {
        dwgBuffer body(frame.body.data(), frame.body.size());
        if (!DRW_Entity::parseDwgCommon(kVersion, &body,
                                        frame.handleStreamBits)
            || !body.isGood() || oType != 0x1eu)
            return false;
        (void)body.getBitShort(); // Flags.
        (void)body.getBitShort(); // Curve type.
        fields.mStartBit = body.getPosition() * 8u + body.getBitPos();
        fields.mCount = body.getBitShort();
        fields.nStartBit = body.getPosition() * 8u + body.getBitPos();
        fields.nCount = body.getBitShort();
        return body.isGood() && fields.mStartBit < fields.nStartBit
            && fields.nStartBit < frame.objectDataBits;
    }
};

bool prepareWriter(FrameWriter24& writer) {
    return writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub()
        && writer.writeDwgHeader()
        && writer.writeDwgClasses()
        && writer.writeDwgObjects();
}

bool makeMeshFrame(Frame& output) {
    DRW_Header header;
    FrameWriter24 writer(nullptr, &header);
    if (!prepareWriter(writer))
        return false;

    DRW_Polyline polyline;
    polyline.handle = kPolylineHandle;
    polyline.flags = 16;
    polyline.vertexcount = 2;
    polyline.facecount = 3;
    polyline.smoothM = 4;
    polyline.smoothN = 5;
    polyline.curvetype = 1;
    polyline.setDwgSeqEndHandle(0xa50u);
    for (std::uint32_t i = 0u; i < 6u; ++i) {
        auto vertex = std::make_shared<DRW_Vertex>();
        vertex->handle = 0x130u + i;
        vertex->setDwgSubtype(DRW_Vertex::DwgSubtype::Mesh);
        polyline.appendVertex(vertex);
    }
    return writer.encodeEntity(&polyline)
        && writer.copyFrame(polyline.handle, output);
}

bool parseComplete(PolylineProbe& parser, const Frame& frame) {
    std::vector<std::uint8_t> body = frame.body;
    return parser.parse(body, frame.handleStreamBits)
        && parser.handle == kPolylineHandle
        && parser.flags == 16
        && parser.vertexcount == 2 && parser.facecount == 3
        && parser.smoothM == 4 && parser.smoothN == 5
        && parser.curvetype == 1
        && parser.dwgHandleListSize() == 6u
        && parser.dwgSeqEndHandle() == 0xa50u;
}

bool truncateAndRetry(PolylineProbe& parser, const Frame& frame,
                      std::uint64_t fieldStartBit, const char* fieldName) {
    const std::uint64_t totalBits = frame.body.size() * 8u;
    const std::uint64_t bodyEndBit = fieldStartBit + 1u;
    if (bodyEndBit >= totalBits
        || totalBits - bodyEndBit > UINT32_MAX) {
        std::cerr << "invalid AC1024 MESH " << fieldName
                  << " field/body window\n";
        return false;
    }

    const std::uint32_t shortenedHandleBits =
        static_cast<std::uint32_t>(totalBits - bodyEndBit);
    std::vector<std::uint8_t> truncated = frame.body;
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer malformedInput(truncated.data(), truncated.size(), &codec);
    if (parser.parseDwg(kVersion, &malformedInput, shortenedHandleBits)
        || malformedInput.isGood() || parser.handle != 0u
        || parser.flags != 0 || parser.vertexcount != 0
        || parser.facecount != 0 || parser.smoothM != 0
        || parser.smoothN != 0 || parser.dwgHandleListSize() != 0u
        || parser.dwgSeqEndHandle() != 0u) {
        std::cerr << "truncated AC1024 MESH " << fieldName
                  << " count did not refuse and clear parser state\n";
        return false;
    }

    if (!parseComplete(parser, frame)) {
        std::cerr << "corrected same-instance AC1024 MESH " << fieldName
                  << " count retry failed\n";
        return false;
    }
    return true;
}

int runDimensionTruncationCase() {
    Frame frame;
    if (!makeMeshFrame(frame)) {
        std::cerr << "could not encode generated AC1024 POLYLINE MESH control\n";
        return 1;
    }
    PolylineProbe scanner;
    PolylineProbe::MeshFields fields;
    if (!scanner.locateMeshFields(frame, fields)
        || fields.mCount != 2u || fields.nCount != 3u) {
        std::cerr << "ODA AC1024 POLYLINE MESH M/N fields were not located\n";
        return 2;
    }

    PolylineProbe parser;
    if (!parseComplete(parser, frame)) {
        std::cerr << "generated AC1024 POLYLINE MESH positive control failed\n";
        return 3;
    }
    if (!truncateAndRetry(parser, frame, fields.mStartBit, "M")
        || !truncateAndRetry(parser, frame, fields.nStartBit, "N"))
        return 4;

    std::cout << "AC1024 POLYLINE MESH M/N count-field truncation and retry: PASS "
              << "M=" << fields.mCount << " N=" << fields.nCount
              << " objectBytes=" << frame.body.size()
              << " handleBits=" << frame.handleStreamBits
              << " truncatedAtBits=" << fields.mStartBit + 1u << ","
              << fields.nStartBit + 1u << '\n';
    return 0;
}

} // namespace

int main() {
    return runDimensionTruncationCase();
}
