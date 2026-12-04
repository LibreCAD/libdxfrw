// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgwriter21.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

class DwgBlockRecordXrefWireTestAccess {
public:
    static bool frame(dwgWriter21& writer, std::uint32_t handle,
                      std::vector<std::uint8_t>& body) {
        const auto it = std::find_if(
            writer.m_objectMap.cbegin(), writer.m_objectMap.cend(),
            [handle](const auto& item) { return item.first == handle; });
        if (it == writer.m_objectMap.cend())
            return false;
        const auto& bytes = writer.m_buf.data();
        if (it->second >= bytes.size())
            return false;
        dwgBuffer frameBytes(const_cast<std::uint8_t*>(
            bytes.data() + it->second), bytes.size() - it->second);
        const std::int32_t length = frameBytes.getModularShort();
        const std::size_t offset = frameBytes.getPosition();
        if (!frameBytes.isGood() || length <= 0
            || offset + static_cast<std::size_t>(length) + 2u
                > bytes.size() - it->second)
            return false;
        body.assign(bytes.begin() + static_cast<std::ptrdiff_t>(
                        it->second + offset),
                    bytes.begin() + static_cast<std::ptrdiff_t>(
                        it->second + offset + static_cast<std::size_t>(length)));
        return true;
    }
};

struct LineProbe : DRW_Line {
    using DRW_Line::parseDwg;

    bool scanExtrusion(const std::vector<std::uint8_t>& body,
                       std::uint64_t& sizeFieldStartBit,
                       std::uint32_t& objectDataEndBit,
                       std::uint64_t& extrusionStartBit,
                       std::uint64_t& extrusionEndBit) {
        dwgBuffer prefix(body.data(), body.size());
        if (prefix.getObjType(DRW::AC1021) != 19u || !prefix.isGood())
            return false;
        sizeFieldStartBit = prefix.getPosition() * 8u + prefix.getBitPos();
        objectDataEndBit = prefix.getRawLong32();
        if (!prefix.isGood())
            return false;

        dwgBuffer input(body.data(), body.size());
        if (!DRW_Entity::parseDwg(DRW::AC1021, &input, nullptr, 0u)
            || !input.isGood())
            return false;
        const bool zIsZero = input.getBit() != 0u;
        const double startX = input.getRawDouble();
        const double endX = input.getDefaultDouble(startX);
        const double startY = input.getRawDouble();
        const double endY = input.getDefaultDouble(startY);
        if (!zIsZero) {
            const double startZ = input.getRawDouble();
            (void)input.getDefaultDouble(startZ);
        }
        const double parsedThickness = input.getThickness(true);
        extrusionStartBit = input.getPosition() * 8u + input.getBitPos();
        const DRW_Coord extrusion = input.getExtrusion(true);
        extrusionEndBit = input.getPosition() * 8u + input.getBitPos();
        return input.isGood() && zIsZero && startX == 10.0
            && endX == 30.0 && startY == 20.0 && endY == 40.0
            && parsedThickness == 0.0 && extrusion.x == 0.0
            && extrusion.y == 0.0 && extrusion.z == 1.0
            && extrusionStartBit < extrusionEndBit
            && objectDataEndBit >= extrusionEndBit;
    }
};

static bool patchRawLong32(std::vector<std::uint8_t>& body,
                           std::uint64_t fieldStartBit,
                           std::uint32_t value) {
    dwgBufferW encoded;
    encoded.putRawLong32(value);
    if (!encoded.isGood() || encoded.bitCount() != 32u
        || fieldStartBit + 32u > body.size() * 8u)
        return false;
    dwgBuffer bits(encoded.data().data(), encoded.data().size());
    for (std::uint64_t i = 0u; i < 32u; ++i) {
        const std::uint64_t targetBit = fieldStartBit + i;
        const std::size_t byteIndex = static_cast<std::size_t>(targetBit / 8u);
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(targetBit & 7u)));
        if (bits.getBit() != 0u)
            body[byteIndex] = static_cast<std::uint8_t>(body[byteIndex] | mask);
        else
            body[byteIndex] = static_cast<std::uint8_t>(body[byteIndex] & ~mask);
    }
    return bits.isGood();
}

static bool onlyObjectSizeChanged(const std::vector<std::uint8_t>& original,
                                  const std::vector<std::uint8_t>& changed,
                                  std::uint64_t fieldStartBit) {
    if (original.size() != changed.size())
        return false;
    for (std::uint64_t bit = 0u; bit < original.size() * 8u; ++bit) {
        if (bit >= fieldStartBit && bit < fieldStartBit + 32u)
            continue;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        if ((original[static_cast<std::size_t>(bit / 8u)] & mask)
            != (changed[static_cast<std::size_t>(bit / 8u)] & mask))
            return false;
    }
    return true;
}

static bool run() {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
        || !writer.writeDwgHeader() || !writer.writeDwgClasses()
        || !writer.writeDwgObjects())
        return false;

    DRW_Line line;
    line.handle = 0x15Bu;
    line.basePoint = {10.0, 20.0, 0.0};
    line.secPoint = {30.0, 40.0, 0.0};
    line.thickness = 0.0;
    line.extPoint = {0.0, 0.0, 1.0};
    if (!writer.encodeEntity(&line))
        return false;

    std::vector<std::uint8_t> complete;
    if (!DwgBlockRecordXrefWireTestAccess::frame(writer, line.handle, complete))
        return false;

    std::uint64_t sizeFieldStartBit = 0u;
    std::uint64_t extrusionStartBit = 0u;
    std::uint64_t extrusionEndBit = 0u;
    std::uint32_t originalDataEndBit = 0u;
    LineProbe scanner;
    if (!scanner.scanExtrusion(complete, sizeFieldStartBit,
                               originalDataEndBit, extrusionStartBit,
                               extrusionEndBit))
        return false;

    LineProbe parser;
    dwgBuffer valid(complete.data(), complete.size());
    if (!parser.parseDwg(DRW::AC1021, &valid, 0u)
        || parser.basePoint.x != 10.0 || parser.basePoint.y != 20.0
        || parser.secPoint.x != 30.0 || parser.secPoint.y != 40.0
        || parser.extPoint.z != 1.0)
        return false;

    std::vector<std::uint8_t> truncated = complete;
    const std::uint32_t truncatedDataEndBit =
        static_cast<std::uint32_t>(extrusionEndBit - 1u);
    if (!patchRawLong32(truncated, sizeFieldStartBit, truncatedDataEndBit)
        || !onlyObjectSizeChanged(complete, truncated, sizeFieldStartBit))
        return false;
    dwgBuffer malformed(truncated.data(), truncated.size());
    if (parser.parseDwg(DRW::AC1021, &malformed, 0u)
        || malformed.isGood() || parser.basePoint.x != 0.0
        || parser.basePoint.y != 0.0 || parser.secPoint.x != 0.0
        || parser.secPoint.y != 0.0 || parser.thickness != 0.0)
        return false;

    dwgBuffer retry(complete.data(), complete.size());
    if (!parser.parseDwg(DRW::AC1021, &retry, 0u) || !retry.isGood()
        || parser.basePoint.x != 10.0 || parser.basePoint.y != 20.0
        || parser.secPoint.x != 30.0 || parser.secPoint.y != 40.0
        || parser.extPoint.z != 1.0)
        return false;

    std::cout << "AC1021 LINE extrusion field truncation and retry: PASS"
              << " objectBytes=" << complete.size()
              << " fieldBits=" << extrusionStartBit << ".."
              << extrusionEndBit << " objectDataEnd=" << originalDataEndBit
              << "->" << truncatedDataEndBit
              << " changedOutsideField=0\n";
    return true;
}

int main() {
    const bool passed = run();
    if (!passed)
        std::cerr << "AC1021 LINE extrusion field truncation and retry: FAIL\n";
    return passed ? 0 : 1;
}
