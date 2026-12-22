// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgwriter21.h"
#include "support/dwg_ac1021_geometry_wire_test_helpers.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>



struct CircleProbe : DRW_Circle {
    using DRW_Circle::parseDwg;
};

struct ArcProbe : DRW_Arc {
    using DRW_Arc::parseDwg;

    bool scanEndAngle(const std::vector<std::uint8_t>& body,
                      std::uint64_t& sizeFieldStartBit,
                      std::uint32_t& objectDataEndBit,
                      std::uint64_t& angleStartBit,
                      std::uint64_t& angleEndBit) {
        dwgBuffer prefix(body.data(), body.size());
        if (prefix.getObjType(DRW::AC1021) != 17u || !prefix.isGood())
            return false;
        sizeFieldStartBit = prefix.getPosition() * 8u + prefix.getBitPos();
        objectDataEndBit = prefix.getRawLong32();
        if (!prefix.isGood())
            return false;

        dwgBuffer input(body.data(), body.size());
        if (!DRW_Entity::parseDwg(DRW::AC1021, &input, nullptr, 0u)
            || !input.isGood())
            return false;
        const DRW_Coord center = input.get3BitDouble();
        const double radius = input.getBitDouble();
        const double parsedThickness = input.getThickness(true);
        const DRW_Coord extrusion = input.getExtrusion(true);
        const double parsedStart = input.getBitDouble();
        angleStartBit = input.getPosition() * 8u + input.getBitPos();
        const double parsedEnd = input.getBitDouble();
        angleEndBit = input.getPosition() * 8u + input.getBitPos();
        return input.isGood() && center.x == 21.0 && center.y == 22.0
            && center.z == 23.0 && radius == 2.5 && parsedThickness == 0.0
            && extrusion.x == 0.0 && extrusion.y == 0.0
            && extrusion.z == 1.0 && parsedStart == 0.25
            && parsedEnd == 1.0 && angleStartBit < angleEndBit
            && objectDataEndBit >= angleEndBit;
    }
};



static bool runEndAngleTruncation(std::uint64_t& angleStartBit,
                                  std::uint64_t& angleEndBit,
                                  std::uint32_t& originalDataEndBit,
                                  std::uint32_t& truncatedDataEndBit,
                                  std::size_t& objectBytes) {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
        || !writer.writeDwgHeader() || !writer.writeDwgClasses()
        || !writer.writeDwgObjects())
        return false;

    DRW_Arc arc;
    arc.handle = 0x15Au;
    arc.basePoint = {21.0, 22.0, 23.0};
    arc.radious = 2.5;
    arc.staangle = 0.25;
    arc.endangle = 1.0;
    if (!writer.encodeEntity(&arc))
        return false;

    std::vector<std::uint8_t> complete;
    if (!DwgBlockRecordXrefWireTestAccess::frame(writer, arc.handle, complete))
        return false;
    objectBytes = complete.size();

    std::uint64_t sizeFieldStartBit = 0u;
    ArcProbe scanner;
    if (!scanner.scanEndAngle(complete, sizeFieldStartBit,
                              originalDataEndBit, angleStartBit,
                              angleEndBit))
        return false;

    ArcProbe parser;
    dwgBuffer valid(complete.data(), complete.size());
    if (!parser.parseDwg(DRW::AC1021, &valid, 0u)
        || parser.endangle != 1.0 || parser.staangle != 0.25
        || parser.radious != 2.5 || parser.basePoint.x != 21.0)
        return false;

    std::vector<std::uint8_t> truncated = complete;
    truncatedDataEndBit = static_cast<std::uint32_t>(angleEndBit - 1u);
    if (!patchRawLong32(truncated, sizeFieldStartBit, truncatedDataEndBit)
        || !onlyObjectSizeChanged(complete, truncated, sizeFieldStartBit)
        || !objectSizeEquals(truncated, sizeFieldStartBit, truncatedDataEndBit))
        return false;
    dwgBuffer malformed(truncated.data(), truncated.size());
    if (parser.parseDwg(DRW::AC1021, &malformed, 0u)
        || malformed.isGood() || parser.endangle != 0.0
        || parser.staangle != 0.0 || parser.radious != 0.0
        || parser.basePoint.x != 0.0 || parser.basePoint.y != 0.0
        || parser.basePoint.z != 0.0)
        return false;

    dwgBuffer retry(complete.data(), complete.size());
    return parser.parseDwg(DRW::AC1021, &retry, 0u) && retry.isGood()
        && parser.endangle == 1.0 && parser.staangle == 0.25
        && parser.radious == 2.5 && parser.basePoint.x == 21.0;
}


// Encode zero as a raw BD so the mutation keeps the original 66-bit field
// width and leaves all following fields and handle offsets untouched.
static bool replaceRadiusWithZero(std::vector<std::uint8_t>& body) {
    dwgBufferW original, zero;
    original.putBitDouble(2.5);
    zero.put2Bits(0);
    zero.putRawDouble(0.0);
    if (!original.isGood() || !zero.isGood()
        || original.bitCount() != zero.bitCount())
        return false;
    const auto bit = [](const auto& bytes, std::size_t pos) {
        return (bytes[pos / 8u] >> (7u - pos % 8u)) & 1u;
    };
    std::size_t match = body.size() * 8u;
    const auto width = original.bitCount();
    for (std::size_t pos = 0; pos + width <= body.size() * 8u; ++pos) {
        std::size_t offset = 0;
        while (offset < width && bit(body, pos + offset) == bit(original.data(), offset))
            ++offset;
        if (offset != width) continue;
        if (match != body.size() * 8u) return false;
        match = pos;
    }
    if (match == body.size() * 8u) return false;
    for (std::size_t offset = 0; offset < width; ++offset) {
        const auto pos = match + offset;
        const auto mask = static_cast<std::uint8_t>(0x80u >> (pos % 8u));
        if (bit(zero.data(), offset)) body[pos / 8u] |= mask;
        else body[pos / 8u] &= static_cast<std::uint8_t>(~mask);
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

    DRW_Circle circle;
    circle.basePoint = {11.0, 12.0, 13.0};
    circle.radious = 2.5;
    if (!writer.encodeEntity(&circle))
        return false;
    DRW_Arc arc;
    arc.basePoint = {21.0, 22.0, 23.0};
    arc.radious = 2.5;
    arc.staangle = 0.25;
    arc.endangle = 1.0;
    if (!writer.encodeEntity(&arc))
        return false;

    std::vector<std::uint8_t> circleBody;
    std::vector<std::uint8_t> arcBody;
    if (!DwgBlockRecordXrefWireTestAccess::frame(writer, circle.handle, circleBody)
        || !DwgBlockRecordXrefWireTestAccess::frame(writer, arc.handle, arcBody)
        || !replaceBitDouble(circleBody, 2.5, -2.5)
        || !replaceBitDouble(arcBody, 2.5, -2.5))
        return false;

    auto zeroCircle = circleBody;
    auto zeroArc = arcBody;
    // Recover the original radius before applying the zero mutation.
    if (!replaceBitDouble(zeroCircle, -2.5, 2.5)
        || !replaceBitDouble(zeroArc, -2.5, 2.5)
        || !replaceRadiusWithZero(zeroCircle) || !replaceRadiusWithZero(zeroArc))
        return false;
    CircleProbe parsedCircle;
    dwgBuffer zeroCircleInput(zeroCircle.data(), zeroCircle.size());
    if (parsedCircle.parseDwg(DRW::AC1021, &zeroCircleInput, 0u)
        || zeroCircleInput.isGood() || parsedCircle.radious != 0.0)
        return false;
    dwgBuffer badCircle(circleBody.data(), circleBody.size());
    if (parsedCircle.parseDwg(DRW::AC1021, &badCircle, 0u)
        || parsedCircle.radious != 0.0
        || parsedCircle.basePoint.x != 0.0)
        return false;
    std::vector<std::uint8_t> validCircle;
    if (!DwgBlockRecordXrefWireTestAccess::frame(writer, circle.handle, validCircle))
        return false;
    dwgBuffer retryCircle(validCircle.data(), validCircle.size());
    if (!parsedCircle.parseDwg(DRW::AC1021, &retryCircle, 0u)
        || parsedCircle.radious != 2.5 || parsedCircle.basePoint.x != 11.0)
        return false;

    ArcProbe parsedArc;
    dwgBuffer zeroArcInput(zeroArc.data(), zeroArc.size());
    if (parsedArc.parseDwg(DRW::AC1021, &zeroArcInput, 0u)
        || zeroArcInput.isGood() || parsedArc.radious != 0.0
        || parsedArc.staangle != 0.0 || parsedArc.endangle != 0.0)
        return false;
    dwgBuffer badArc(arcBody.data(), arcBody.size());
    if (parsedArc.parseDwg(DRW::AC1021, &badArc, 0u)
        || parsedArc.radious != 0.0 || parsedArc.basePoint.x != 0.0
        || parsedArc.staangle != 0.0 || parsedArc.endangle != 0.0)
        return false;
    std::vector<std::uint8_t> validArc;
    if (!DwgBlockRecordXrefWireTestAccess::frame(writer, arc.handle, validArc))
        return false;
    dwgBuffer retryArc(validArc.data(), validArc.size());
    if (!parsedArc.parseDwg(DRW::AC1021, &retryArc, 0u)
        || parsedArc.radious != 2.5 || parsedArc.basePoint.x != 21.0
        || parsedArc.staangle != 0.25 || parsedArc.endangle != 1.0)
        return false;
    return true;
}

static bool runTruncation() {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
        || !writer.writeDwgHeader() || !writer.writeDwgClasses()
        || !writer.writeDwgObjects())
        return false;

    DRW_Circle circle;
    circle.basePoint = {11.0, 12.0, 13.0};
    circle.radious = 2.5;
    if (!writer.encodeEntity(&circle))
        return false;
    DRW_Arc arc;
    arc.basePoint = {21.0, 22.0, 23.0};
    arc.radious = 2.5;
    arc.staangle = 0.25;
    arc.endangle = 1.0;
    if (!writer.encodeEntity(&arc))
        return false;

    std::vector<std::uint8_t> circleBody;
    std::vector<std::uint8_t> arcBody;
    if (!DwgBlockRecordXrefWireTestAccess::frame(writer, circle.handle, circleBody)
        || !DwgBlockRecordXrefWireTestAccess::frame(writer, arc.handle, arcBody))
        return false;

    std::size_t circleTruncatedBytes = 0;
    CircleProbe parsedCircle;
    dwgBuffer validCircle(circleBody.data(), circleBody.size());
    if (!parsedCircle.parseDwg(DRW::AC1021, &validCircle, 0u))
        return false;
    for (std::size_t removed = 1; removed < circleBody.size(); ++removed) {
        auto truncated = circleBody;
        truncated.resize(truncated.size() - removed);
        dwgBuffer input(truncated.data(), truncated.size());
        if (parsedCircle.parseDwg(DRW::AC1021, &input, 0u))
            continue;
        if (input.isGood() || parsedCircle.radious != 0.0
            || parsedCircle.basePoint.x != 0.0
            || parsedCircle.basePoint.y != 0.0
            || parsedCircle.basePoint.z != 0.0)
            return false;
        circleTruncatedBytes = removed;
        dwgBuffer retry(circleBody.data(), circleBody.size());
        if (!parsedCircle.parseDwg(DRW::AC1021, &retry, 0u)
            || parsedCircle.radious != 2.5
            || parsedCircle.basePoint.x != 11.0
            || parsedCircle.basePoint.y != 12.0
            || parsedCircle.basePoint.z != 13.0)
            return false;
        break;
    }
    if (circleTruncatedBytes == 0u)
        return false;

    std::size_t arcTruncatedBytes = 0;
    ArcProbe parsedArc;
    dwgBuffer validArc(arcBody.data(), arcBody.size());
    if (!parsedArc.parseDwg(DRW::AC1021, &validArc, 0u))
        return false;
    for (std::size_t removed = 1; removed < arcBody.size(); ++removed) {
        auto truncated = arcBody;
        truncated.resize(truncated.size() - removed);
        dwgBuffer input(truncated.data(), truncated.size());
        if (parsedArc.parseDwg(DRW::AC1021, &input, 0u))
            continue;
        if (input.isGood() || parsedArc.radious != 0.0
            || parsedArc.basePoint.x != 0.0
            || parsedArc.basePoint.y != 0.0
            || parsedArc.basePoint.z != 0.0
            || parsedArc.staangle != 0.0 || parsedArc.endangle != 0.0)
            return false;
        arcTruncatedBytes = removed;
        dwgBuffer retry(arcBody.data(), arcBody.size());
        if (!parsedArc.parseDwg(DRW::AC1021, &retry, 0u)
            || parsedArc.radious != 2.5
            || parsedArc.basePoint.x != 21.0
            || parsedArc.basePoint.y != 22.0
            || parsedArc.basePoint.z != 23.0
            || parsedArc.staangle != 0.25 || parsedArc.endangle != 1.0)
            return false;
        break;
    }
    if (arcTruncatedBytes == 0u)
        return false;
    std::cout << "AC1021 generated CIRCLE removed=" << circleTruncatedBytes
              << " bytes; ARC removed=" << arcTruncatedBytes
              << " bytes; refusal/reset/same-parser retry PASS\n";
    return true;
}

int main(int argc, char **argv) {
    if (argc == 2 && std::string(argv[1])
            == "--security-end-angle-truncation") {
        std::uint64_t angleStartBit = 0u;
        std::uint64_t angleEndBit = 0u;
        std::uint32_t originalDataEndBit = 0u;
        std::uint32_t truncatedDataEndBit = 0u;
        std::size_t objectBytes = 0u;
        const bool passed = runEndAngleTruncation(
            angleStartBit, angleEndBit, originalDataEndBit,
            truncatedDataEndBit, objectBytes);
        std::cout << "AC1021 ARC end-angle field truncation and retry: "
                  << (passed ? "PASS" : "FAIL")
                  << " objectBytes=" << objectBytes
                  << " fieldBits=" << angleStartBit << ".." << angleEndBit
                  << " objectDataEnd=" << originalDataEndBit << "->"
                  << truncatedDataEndBit << " changedOutsideField=0\n";
        return passed ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--security-truncation") {
        const bool passed = runTruncation();
        return passed ? 0 : 1;
    }
    const bool passed = run();
    std::cout << "DWG CIRCLE/ARC positive-radius parser refusal and retry: "
              << (passed ? "PASS" : "FAIL") << '\n';
    return passed ? 0 : 1;
}
