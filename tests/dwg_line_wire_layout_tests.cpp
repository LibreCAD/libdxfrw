// SPDX-License-Identifier: GPL-2.0-or-later
// ODA 5.4.1 section 20.4.21: check LINE fields in both directions.
#include "drw_entities.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"

#include <cstdint>
#include <iostream>
#include <vector>

struct LineProbe : DRW_Line {
    using DRW_Line::encodeDwg;
    using DRW_Line::parseDwg;

    bool writeSpec(DRW::Version version, dwgBufferW &out, bool zeroZ,
                   std::uint64_t &dataEnd) {
        oType = 19;
        if (!encodeDwgCommon(version, &out)) return false;
        out.putBit(zeroZ);
        out.putRawDouble(1);
        out.putDefaultDouble(1, 4);
        out.putRawDouble(2);
        out.putDefaultDouble(2, 5);
        if (!zeroZ) {
            out.putRawDouble(3);
            out.putDefaultDouble(3, 6);
        }
        out.putThickness(7, true);
        out.putExtrusion({0, 1, 0}, true);
        dataEnd = out.bitCount();
        return encodeDwgEntHandle(version, &out, nullptr);
    }

    bool scan(DRW::Version version, dwgBuffer &input, bool zeroZ,
              std::uint64_t &dataEnd) {
        if (!parseDwgCommon(version, &input, 0) || !input.isGood())
            return false;
        if ((input.getBit() != 0) != zeroZ) return false;
        const double x = input.getRawDouble();
        const double x2 = input.getDefaultDouble(x);
        const double y = input.getRawDouble();
        const double y2 = input.getDefaultDouble(y);
        const double z = zeroZ ? 0.0 : input.getRawDouble();
        const double z2 = zeroZ ? 0.0 : input.getDefaultDouble(z);
        const double thickness = input.getThickness(true);
        const DRW_Coord extrusion = input.getExtrusion(true);
        dataEnd = input.getPosition() * 8u + input.getBitPos();
        return input.isGood() && x == 1 && x2 == 4 && y == 2 && y2 == 5
            && z == (zeroZ ? 0 : 3) && z2 == (zeroZ ? 0 : 6)
            && thickness == 7 && extrusion.x == 0 && extrusion.y == 1
            && extrusion.z == 0;
    }
};

static bool matches(const LineProbe &line, bool zeroZ) {
    return line.basePoint.x == 1 && line.basePoint.y == 2
        && line.basePoint.z == (zeroZ ? 0 : 3)
        && line.secPoint.x == 4 && line.secPoint.y == 5
        && line.secPoint.z == (zeroZ ? 0 : 6)
        && line.thickness == 7 && line.extPoint.x == 0
        && line.extPoint.y == 1 && line.extPoint.z == 0;
}

static bool patchSize(DRW::Version version, dwgBufferW &out,
                      std::uint64_t dataEnd) {
    if (version >= DRW::AC1024) return true;
    dwgBuffer prefix(out.data().data(), out.data().size());
    if (prefix.getObjType(version) != 19) return false;
    const auto offset = prefix.getPosition() * 8 + prefix.getBitPos();
    out.patchRawLong32AtBit(offset, static_cast<std::uint32_t>(dataEnd));
    return out.isGood();
}

static bool run(DRW::Version version, bool zeroZ) {
    LineProbe line;
    line.handle = 0x123;
    line.basePoint = {1, 2, zeroZ ? 0.0 : 3.0};
    line.secPoint = {4, 5, zeroZ ? 0.0 : 6.0};
    line.thickness = 7;
    line.extPoint = {0, 1, 0};

    // A standalone encoder leaves the frame size to its enclosing writer.
    dwgBufferW encoded;
    if (!line.encodeDwg(version, &encoded)
        || !patchSize(version, encoded, encoded.size() * 8u))
        return false;
    std::uint64_t encodedEnd = 0;
    LineProbe scanner;
    dwgBuffer scanInput(encoded.data().data(), encoded.data().size());
    if (!scanner.scan(version, scanInput, zeroZ, encodedEnd)
        || !patchSize(version, encoded, encodedEnd)) return false;
    const auto encodedHandleBits = version >= DRW::AC1024
        ? static_cast<std::uint32_t>(encoded.size() * 8u - encodedEnd) : 0u;
    LineProbe roundTrip;
    dwgBuffer encodedInput(encoded.data().data(), encoded.data().size());
    if (!roundTrip.parseDwg(version, &encodedInput, encodedHandleBits)
        || !encodedInput.isGood() || !matches(roundTrip, zeroZ)) return false;

    // Construct the entity body in specification order independently of
    // DRW_Line::encodeDwg, then supply its actual data/handle boundary.
    dwgBufferW spec;
    std::uint64_t dataEnd = 0;
    if (!line.writeSpec(version, spec, zeroZ, dataEnd)
        || !patchSize(version, spec, dataEnd)) return false;
    const auto handleBits = version >= DRW::AC1024
        ? static_cast<std::uint32_t>(spec.size() * 8u - dataEnd) : 0u;
    LineProbe decoded;
    std::vector<std::uint8_t> truncated = spec.data();
    if (truncated.empty()) return false;
    truncated.pop_back();
    dwgBuffer malformed(truncated.data(), truncated.size());
    if (decoded.parseDwg(version, &malformed, handleBits) || malformed.isGood())
        return false;
    dwgBuffer source(spec.data().data(), spec.data().size());
    return decoded.parseDwg(version, &source, handleBits) && source.isGood()
        && matches(decoded, zeroZ);
}

int main() {
    const DRW::Version versions[] = {DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032};
    for (auto version : versions) for (bool zeroZ : {false, true}) {
        if (!run(version, zeroZ)) {
            std::cerr << "LINE field layout failed: version=" << version
                      << " zeroZ=" << zeroZ << '\n';
            return 1;
        }
    }
    std::cout << "12 LINE field layouts and retries passed\n";
}
