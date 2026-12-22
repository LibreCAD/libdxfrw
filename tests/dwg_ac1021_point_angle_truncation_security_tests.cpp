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
#include "intern/dwgobjectframe.h"
#include "intern/dwgwriter21.h"

class DwgBlockRecordXrefWireTestAccess {
public:
    static bool frame(dwgWriter21& writer, std::uint32_t handle,
                      std::vector<std::uint8_t>& body) {
        const auto found = std::find_if(
            writer.m_objectMap.cbegin(), writer.m_objectMap.cend(),
            [handle](const auto& item) { return item.first == handle; });
        if (found == writer.m_objectMap.cend())
            return false;
        const auto& bytes = writer.buffer();
        if (found->second >= bytes.size())
            return false;
        dwgBuffer frameBytes(const_cast<std::uint8_t*>(
            bytes.data() + found->second), bytes.size() - found->second);
        const std::int32_t length = frameBytes.getModularShort();
        const std::size_t offset = frameBytes.getPosition();
        if (!frameBytes.isGood() || length <= 0
            || offset + static_cast<std::size_t>(length) + 2u
                > bytes.size() - found->second)
            return false;
        body.assign(bytes.begin() + static_cast<std::ptrdiff_t>(
                        found->second + offset),
                    bytes.begin() + static_cast<std::ptrdiff_t>(
                        found->second + offset + static_cast<std::size_t>(length)));
        return true;
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1021;
constexpr std::uint32_t kPointHandle = 0x159u;

struct PointFrame {
    std::vector<std::uint8_t> body;
};

class PointProbe final : public DRW_Point {
public:
    using DRW_Point::parseDwg;

    bool scanXAxisAngle(const PointFrame& frame, std::uint64_t& startBit,
                        std::uint64_t& endBit, std::uint64_t& sizeStartBit,
                        std::uint32_t& objectDataEndBit, double& angle) {
        dwgBuffer prefix(frame.body.data(), frame.body.size());
        if (prefix.getObjType(kVersion) != 27u || !prefix.isGood())
            return false;
        sizeStartBit = prefix.getPosition() * 8u + prefix.getBitPos();
        objectDataEndBit = prefix.getRawLong32();
        if (!prefix.isGood())
            return false;

        dwgBuffer input(frame.body.data(), frame.body.size());
        const bool common = DRW_Entity::parseDwg(kVersion, &input, nullptr,
                                                 0u);
        if (!common || !input.isGood()) {
            std::cerr << "common scan failed common=" << common
                      << " good=" << input.isGood() << " pos="
                      << input.getPosition() << " bit="
                      << static_cast<unsigned>(input.getBitPos()) << "\n";
            return false;
        }
        const DRW_Coord point = input.get3BitDouble();
        const bool zeroThickness = input.getBit() != 0u;
        const bool defaultExtrusion = input.getBit() != 0u;
        startBit = input.getPosition() * 8u + input.getBitPos();
        angle = input.getBitDouble();
        endBit = input.getPosition() * 8u + input.getBitPos();
        if (!input.isGood() || point.x != 11.0 || point.y != 12.0
            || point.z != 13.0 || !zeroThickness || !defaultExtrusion
            || angle != 0.375) {
            std::cerr << "scan values point=" << point.x << "," << point.y
                      << "," << point.z << " zeroThickness="
                      << zeroThickness << " defaultExtrusion="
                      << defaultExtrusion << " angle=" << angle
                      << " good=" << input.isGood() << " bits=" << startBit
                      << ".." << endBit << "\n";
        }
        return input.isGood() && point.x == 11.0 && point.y == 12.0
            && point.z == 13.0 && zeroThickness && defaultExtrusion
            && startBit < endBit
            && angle == 0.375;
    }

    bool parse(std::vector<std::uint8_t>& bytes) {
        dwgBuffer input(bytes.data(), bytes.size());
        return DRW_Point::parseDwg(kVersion, &input, 0u) && input.isGood();
    }
};

bool makeFrame(PointFrame& output) {
    DRW_Header header;
    dwgWriter21 writer(nullptr, &header);
    DRW_Point point;
    point.handle = kPointHandle;
    point.basePoint = {11.0, 12.0, 13.0};
    point.thickness = 0.0;
    point.extPoint = {0.0, 0.0, 1.0};
    point.xAxisAngle = 0.375;
    return writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects()
        && writer.encodeEntity(&point)
        && DwgBlockRecordXrefWireTestAccess::frame(writer, point.handle,
                                                   output.body);
}

bool patchObjectDataEnd(std::vector<std::uint8_t>& body,
                        std::uint64_t fieldStartBit, std::uint64_t endBit) {
    dwgBufferW encoded;
    encoded.putRawLong32(static_cast<std::uint32_t>(endBit));
    if (!encoded.isGood() || encoded.bitCount() != 32u
        || body.size() < 5u
        || fieldStartBit + encoded.bitCount() > body.size() * 8u)
        return false;
    dwgBuffer source(encoded.data().data(), encoded.data().size());
    for (std::uint64_t i = 0u; i < encoded.bitCount(); ++i) {
        const std::uint64_t targetBit = fieldStartBit + i;
        const std::size_t byteIndex = static_cast<std::size_t>(targetBit / 8u);
        if (byteIndex >= body.size())
            return false;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(targetBit & 7u)));
        if (source.getBit() != 0u)
            body[byteIndex] = static_cast<std::uint8_t>(body[byteIndex] | mask);
        else
            body[byteIndex] = static_cast<std::uint8_t>(body[byteIndex] & ~mask);
    }
    return source.isGood();
}

bool objectDataEnd(const std::vector<std::uint8_t>& body,
                   std::uint32_t& endBit) {
    dwgBuffer prefix(body.data(), body.size());
    if (prefix.getObjType(kVersion) != 27u)
        return false;
    endBit = prefix.getRawLong32();
    return prefix.isGood();
}

bool onlyObjectSizeChanged(const std::vector<std::uint8_t>& original,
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

bool run(std::uint64_t& angleStartBit, std::uint64_t& angleEndBit,
         std::uint32_t& originalDataEndBit,
         std::uint32_t& truncatedDataEndBit, std::size_t& objectBytes) {
    PointFrame complete;
    if (!makeFrame(complete)) {
        std::cerr << "point frame generation failed\n";
        return false;
    }

    std::uint64_t objectSizeStartBit = 0u;
    originalDataEndBit = 0u;
    double angle = 0.0;
    PointProbe scanner;
    if (!scanner.scanXAxisAngle(complete, angleStartBit, angleEndBit,
                                objectSizeStartBit, originalDataEndBit, angle)
        || originalDataEndBit != angleEndBit + 8u) {
        std::cerr << "point angle scan failed bodyBytes=" << complete.body.size()
                  << " declaredDataEnd=" << originalDataEndBit
                  << " angleEnd=" << angleEndBit
                  << "\n";
        return false;
    }
    objectBytes = complete.body.size();

    PointProbe parser;
    if (!parser.parse(complete.body) || parser.basePoint.x != 11.0
        || parser.basePoint.y != 12.0 || parser.basePoint.z != 13.0
        || parser.xAxisAngle != angle) {
        std::cerr << "positive point parse failed bodyBytes="
                  << complete.body.size() << " angle=" << angle
                  << " parsed=" << parser.xAxisAngle << "\n";
        return false;
    }

    std::vector<std::uint8_t> truncated = complete.body;
    truncatedDataEndBit = static_cast<std::uint32_t>(angleEndBit - 1u);
    if (!patchObjectDataEnd(truncated, objectSizeStartBit,
                            truncatedDataEndBit)) {
        std::cerr << "could not patch object data end at "
                  << truncatedDataEndBit
                  << "\n";
        return false;
    }
    std::uint32_t verifiedDataEndBit = 0u;
    if (!objectDataEnd(truncated, verifiedDataEndBit)
        || verifiedDataEndBit != truncatedDataEndBit
        || !onlyObjectSizeChanged(complete.body, truncated,
                                  objectSizeStartBit))
        return false;
    dwgBuffer malformed(truncated.data(), truncated.size());
    if (parser.parseDwg(kVersion, &malformed, 0u)
        || malformed.isGood() || parser.basePoint.x != 0.0
        || parser.basePoint.y != 0.0 || parser.basePoint.z != 0.0
        || parser.xAxisAngle != 0.0) {
        std::cerr << "one-bit-short point parse did not reset angle start="
                  << angleStartBit << " end=" << angleEndBit
                  << " inputGood=" << malformed.isGood()
                  << " parsedAngle=" << parser.xAxisAngle << "\n";
        return false;
    }

    const bool retry = parser.parse(complete.body) && parser.basePoint.x == 11.0
        && parser.basePoint.y == 12.0 && parser.basePoint.z == 13.0
        && parser.xAxisAngle == angle;
    if (!retry)
        std::cerr << "corrected same-instance point retry failed\n";
    return retry;
}

} // namespace

int main() {
    std::uint64_t angleStartBit = 0u;
    std::uint64_t angleEndBit = 0u;
    std::uint32_t originalDataEndBit = 0u;
    std::uint32_t truncatedDataEndBit = 0u;
    std::size_t objectBytes = 0u;
    const bool passed = run(angleStartBit, angleEndBit, originalDataEndBit,
                            truncatedDataEndBit, objectBytes);
    std::cout << "AC1021 POINT X-axis angle field truncation and retry: "
              << (passed ? "PASS" : "FAIL")
              << " objectBytes=" << objectBytes
              << " angleBits=" << angleStartBit << ".." << angleEndBit
              << " objectDataEnd=" << originalDataEndBit << "->"
              << truncatedDataEndBit << " changedOutsideField=0\n";
    return passed ? 0 : 1;
}
