// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgwriter21.h"
#include "support/dwg_ac1021_geometry_wire_test_helpers.h"

#include <cstddef>
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>



class EllipseProbe : public DRW_Ellipse {
public:
    using DRW_Ellipse::parseDwg;

    bool scanEndParameter(const std::vector<std::uint8_t>& body,
                          std::uint64_t& sizeFieldStartBit,
                          std::uint32_t& objectDataEndBit,
                          std::uint64_t& angleStartBit,
                          std::uint64_t& angleEndBit) {
        dwgBuffer prefix(body.data(), body.size());
        if (prefix.getObjType(DRW::AC1021) != 35u || !prefix.isGood())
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
        const DRW_Coord axis = input.get3BitDouble();
        const DRW_Coord extrusion = input.get3BitDouble();
        const double parsedRatio = input.getBitDouble();
        const double parsedStart = input.getBitDouble();
        angleStartBit = input.getPosition() * 8u + input.getBitPos();
        const double parsedEnd = input.getBitDouble();
        angleEndBit = input.getPosition() * 8u + input.getBitPos();
        return input.isGood() && center.x == 10.0 && center.y == 20.0
            && center.z == 30.0 && axis.x == 4.0 && axis.y == 0.0
            && axis.z == 0.0 && extrusion.x == 0.0 && extrusion.y == 0.0
            && extrusion.z == 1.0 && parsedRatio == 0.5
            && parsedStart == 0.25 && parsedEnd == 1.5
            && angleStartBit < angleEndBit
            && objectDataEndBit >= angleEndBit;
    }
};




static bool run() {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
        || !writer.writeDwgHeader() || !writer.writeDwgClasses()
        || !writer.writeDwgObjects())
        return false;

    DRW_Ellipse ellipse;
    ellipse.basePoint = {10.0, 20.0, 30.0};
    ellipse.secPoint = {4.0, 0.0, 0.0};
    ellipse.extPoint = {0.0, 0.0, 1.0};
    ellipse.ratio = 0.5;
    ellipse.staparam = 0.25;
    ellipse.endparam = 1.5;
    if (!writer.encodeEntity(&ellipse))
        return false;

    std::vector<std::uint8_t> validBody;
    if (!DwgBlockRecordXrefWireTestAccess::frame(writer, ellipse.handle,
                                                  validBody))
        return false;
    EllipseProbe parsed;
    dwgBuffer valid(validBody.data(), validBody.size());
    if (!parsed.parseDwg(DRW::AC1021, &valid, 0u)
        || parsed.ratio != 0.5 || parsed.basePoint.x != 10.0
        || parsed.secPoint.x != 4.0 || parsed.extPoint.z != 1.0)
        return false;

    std::vector<std::uint8_t> invalidBody = validBody;
    if (!replaceBitDouble(invalidBody, 0.5, 1.5))
        return false;
    dwgBuffer invalid(invalidBody.data(), invalidBody.size());
    if (parsed.parseDwg(DRW::AC1021, &invalid, 0u)
        || parsed.ratio != 1.0 || parsed.basePoint.x != 0.0
        || parsed.secPoint.x != 0.0 || parsed.extPoint.z != 1.0)
        return false;

    dwgBuffer retry(validBody.data(), validBody.size());
    return parsed.parseDwg(DRW::AC1021, &retry, 0u)
        && parsed.ratio == 0.5 && parsed.basePoint.x == 10.0;
}

static bool runEndParameterTruncation(std::uint64_t& angleStartBit,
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

    DRW_Ellipse ellipse;
    ellipse.handle = 0x159u;
    ellipse.basePoint = {10.0, 20.0, 30.0};
    ellipse.secPoint = {4.0, 0.0, 0.0};
    ellipse.extPoint = {0.0, 0.0, 1.0};
    ellipse.ratio = 0.5;
    ellipse.staparam = 0.25;
    ellipse.endparam = 1.5;
    if (!writer.encodeEntity(&ellipse))
        return false;

    std::vector<std::uint8_t> complete;
    if (!DwgBlockRecordXrefWireTestAccess::frame(writer, ellipse.handle,
                                                  complete))
        return false;
    objectBytes = complete.size();

    std::uint64_t sizeFieldStartBit = 0u;
    EllipseProbe scanner;
    if (!scanner.scanEndParameter(complete, sizeFieldStartBit,
                                  originalDataEndBit, angleStartBit,
                                  angleEndBit))
        return false;

    EllipseProbe parser;
    dwgBuffer valid(complete.data(), complete.size());
    if (!parser.parseDwg(DRW::AC1021, &valid, 0u)
        || parser.endparam != 1.5 || parser.ratio != 0.5
        || parser.basePoint.x != 10.0)
        return false;

    std::vector<std::uint8_t> truncated = complete;
    truncatedDataEndBit = static_cast<std::uint32_t>(angleEndBit - 1u);
    if (!patchRawLong32(truncated, sizeFieldStartBit, truncatedDataEndBit)
        || !onlyObjectSizeChanged(complete, truncated, sizeFieldStartBit)
        || !objectSizeEquals(truncated, sizeFieldStartBit, truncatedDataEndBit))
        return false;
    dwgBuffer malformed(truncated.data(), truncated.size());
    if (parser.parseDwg(DRW::AC1021, &malformed, 0u)
        || malformed.isGood() || parser.endparam != 0.0
        || parser.staparam != 0.0 || parser.ratio != 1.0
        || parser.basePoint.x != 0.0 || parser.secPoint.x != 0.0
        || parser.extPoint.z != 1.0)
        return false;

    dwgBuffer retry(complete.data(), complete.size());
    return parser.parseDwg(DRW::AC1021, &retry, 0u) && retry.isGood()
        && parser.endparam == 1.5 && parser.staparam == 0.25
        && parser.ratio == 0.5 && parser.basePoint.x == 10.0;
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--security-end-angle-truncation") {
        std::uint64_t angleStartBit = 0u;
        std::uint64_t angleEndBit = 0u;
        std::uint32_t originalDataEndBit = 0u;
        std::uint32_t truncatedDataEndBit = 0u;
        std::size_t objectBytes = 0u;
        const bool passed = runEndParameterTruncation(
            angleStartBit, angleEndBit, originalDataEndBit,
            truncatedDataEndBit, objectBytes);
        std::cout << "AC1021 ELLIPSE end-parameter field truncation and retry: "
                  << (passed ? "PASS" : "FAIL")
                  << " objectBytes=" << objectBytes
                  << " fieldBits=" << angleStartBit << ".." << angleEndBit
                  << " objectDataEnd=" << originalDataEndBit << "->"
                  << truncatedDataEndBit << " changedOutsideField=0\n";
        return passed ? 0 : 1;
    }
    const bool passed = run();
    std::cout << "DWG ELLIPSE invalid-ratio parser refusal/reset/retry: "
              << (passed ? "PASS" : "FAIL") << '\n';
    return passed ? 0 : 1;
}
