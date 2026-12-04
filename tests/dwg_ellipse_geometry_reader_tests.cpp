// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_entities.h"
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgwriter21.h"

#include <cstddef>
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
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

static bool replaceBitDouble(std::vector<std::uint8_t>& body, double from,
                             double to) {
    dwgBufferW source;
    dwgBufferW replacement;
    source.putBitDouble(from);
    replacement.putBitDouble(to);
    if (!source.isGood() || !replacement.isGood()
        || source.bitCount() != replacement.bitCount())
        return false;
    const std::size_t fieldBits = source.bitCount();
    const auto bitAt = [](const std::vector<std::uint8_t>& bytes,
                          std::size_t bit) {
        return (bytes[bit / 8u] >> (7u - bit % 8u)) & 1u;
    };
    for (std::size_t start = 0; start + fieldBits <= body.size() * 8u;
         ++start) {
        bool matches = true;
        for (std::size_t offset = 0; offset < fieldBits; ++offset) {
            if (bitAt(body, start + offset) != bitAt(source.data(), offset)) {
                matches = false;
                break;
            }
        }
        if (!matches)
            continue;
        for (std::size_t offset = 0; offset < fieldBits; ++offset) {
            const std::size_t target = start + offset;
            const auto mask = static_cast<std::uint8_t>(
                0x80u >> (target % 8u));
            if (bitAt(replacement.data(), offset) != 0u)
                body[target / 8u] |= mask;
            else
                body[target / 8u] &= static_cast<std::uint8_t>(~mask);
        }
        return true;
    }
    return false;
}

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
        || !onlyObjectSizeChanged(complete, truncated, sizeFieldStartBit))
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
