// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgwriter21.h"
#include "support/dwg_ac1021_geometry_wire_test_helpers.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>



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
        || !onlyObjectSizeChanged(complete, truncated, sizeFieldStartBit)
        || !objectSizeEquals(truncated, sizeFieldStartBit, truncatedDataEndBit))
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
