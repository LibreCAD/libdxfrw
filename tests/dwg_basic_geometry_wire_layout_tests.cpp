// SPDX-License-Identifier: GPL-2.0-or-later
// ODA 5.4.1 sections 20.4.18, 20.4.20, 20.4.21 and 20.4.31: check fields in both directions.
#include "drw_entities.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"

#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

struct LineProbe : DRW_Line {
    static constexpr unsigned objectType = 19;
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


struct PointProbe : DRW_Point {
    static constexpr unsigned objectType = 27;
    using DRW_Point::encodeDwg;
    using DRW_Point::parseDwg;

    bool writeSpec(DRW::Version version, dwgBufferW &out, bool defaults,
                   std::uint64_t &dataEnd) {
        oType = 27;
        if (!encodeDwgCommon(version, &out)) return false;
        out.putBitDouble(11);
        out.putBitDouble(12);
        out.putBitDouble(13);
        out.putThickness(defaults ? 0 : 7, true);
        out.putExtrusion(defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{0, 1, 0}, true);
        out.putBitDouble(defaults ? 0 : 0.375);
        dataEnd = out.bitCount();
        return encodeDwgEntHandle(version, &out, nullptr);
    }

    bool scan(DRW::Version version, dwgBuffer &input, bool defaults,
              std::uint64_t &dataEnd) {
        if (!parseDwgCommon(version, &input, 0) || !input.isGood()) return false;
        const DRW_Coord point = input.get3BitDouble();
        const double thickness = input.getThickness(true);
        const DRW_Coord extrusion = input.getExtrusion(true);
        const double angle = input.getBitDouble();
        dataEnd = input.getPosition() * 8u + input.getBitPos();
        return input.isGood() && point.x == 11 && point.y == 12 && point.z == 13
            && thickness == (defaults ? 0 : 7) && extrusion.x == 0
            && extrusion.y == (defaults ? 0 : 1) && extrusion.z == (defaults ? 1 : 0)
            && angle == (defaults ? 0 : 0.375);
    }
};


static void configure(LineProbe &line, bool zeroZ) {
    line.handle = 0x123;
    line.basePoint = {1, 2, zeroZ ? 0.0 : 3.0};
    line.secPoint = {4, 5, zeroZ ? 0.0 : 6.0};
    line.thickness = 7;
    line.extPoint = {0, 1, 0};
}

static void configure(PointProbe &point, bool defaults) {
    point.handle = 0x123;
    point.basePoint = {11, 12, 13};
    point.thickness = defaults ? 0 : 7;
    point.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{0, 1, 0};
    point.xAxisAngle = defaults ? 0 : 0.375;
}

static bool matches(const LineProbe &line, bool zeroZ) {
    return line.basePoint.x == 1 && line.basePoint.y == 2
        && line.basePoint.z == (zeroZ ? 0 : 3)
        && line.secPoint.x == 4 && line.secPoint.y == 5
        && line.secPoint.z == (zeroZ ? 0 : 6)
        && line.thickness == 7 && line.extPoint.x == 0
        && line.extPoint.y == 1 && line.extPoint.z == 0;
}

static bool matches(const PointProbe &point, bool defaults) {
    return point.basePoint.x == 11 && point.basePoint.y == 12 && point.basePoint.z == 13
        && point.thickness == (defaults ? 0 : 7) && point.extPoint.x == 0
        && point.extPoint.y == (defaults ? 0 : 1)
        && point.extPoint.z == (defaults ? 1 : 0)
        && point.xAxisAngle == (defaults ? 0 : 0.375);
}

template <typename Base, unsigned Type>
struct RoundProbe : Base {
    static constexpr unsigned objectType = Type;
    using Base::encodeDwg;
    using Base::parseDwg;

    bool writeSpec(DRW::Version version, dwgBufferW &out, bool defaults,
                   std::uint64_t &dataEnd) {
        this->oType = Type;
        if (!this->encodeDwgCommon(version, &out)) return false;
        out.putBitDouble(11);
        out.putBitDouble(12);
        out.putBitDouble(13);
        out.putBitDouble(4.5);
        out.putThickness(defaults ? 0 : 7, true);
        out.putExtrusion(defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{0, 1, 0}, true);
        if constexpr (Type == 17) {
            out.putBitDouble(0.375);
            out.putBitDouble(2.25);
        }
        dataEnd = out.bitCount();
        return this->encodeDwgEntHandle(version, &out, nullptr);
    }

    bool scan(DRW::Version version, dwgBuffer &input, bool defaults,
              std::uint64_t &dataEnd) {
        if (!this->parseDwgCommon(version, &input, 0) || !input.isGood()) return false;
        const DRW_Coord center = input.get3BitDouble();
        const double radius = input.getBitDouble();
        const double thickness = input.getThickness(true);
        const DRW_Coord extrusion = input.getExtrusion(true);
        bool angles = true;
        if constexpr (Type == 17) {
            const double start = input.getBitDouble();
            const double end = input.getBitDouble();
            angles = start == 0.375 && end == 2.25;
        }
        dataEnd = input.getPosition() * 8u + input.getBitPos();
        return input.isGood() && center.x == 11 && center.y == 12 && center.z == 13
            && radius == 4.5 && thickness == (defaults ? 0 : 7) && extrusion.x == 0
            && extrusion.y == (defaults ? 0 : 1) && extrusion.z == (defaults ? 1 : 0)
            && angles;
    }
};

using CircleProbe = RoundProbe<DRW_Circle, 18>;
using ArcProbe = RoundProbe<DRW_Arc, 17>;

template <typename Base, unsigned Type>
static void configure(RoundProbe<Base, Type> &entity, bool defaults) {
    entity.handle = 0x123;
    entity.basePoint = {11, 12, 13};
    entity.radious = 4.5;
    entity.thickness = defaults ? 0 : 7;
    entity.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{0, 1, 0};
    if constexpr (Type == 17) {
        entity.staangle = 0.375;
        entity.endangle = 2.25;
    }
}

template <typename Base, unsigned Type>
static bool matches(const RoundProbe<Base, Type> &entity, bool defaults) {
    bool angles = true;
    if constexpr (Type == 17)
        angles = entity.staangle == 0.375 && entity.endangle == 2.25;
    return entity.basePoint.x == 11 && entity.basePoint.y == 12 && entity.basePoint.z == 13
        && entity.radious == 4.5 && entity.thickness == (defaults ? 0 : 7)
        && entity.extPoint.x == 0 && entity.extPoint.y == (defaults ? 0 : 1)
        && entity.extPoint.z == (defaults ? 1 : 0) && angles;
}

template <typename Probe>
static bool patchSize(DRW::Version version, dwgBufferW &out, std::uint64_t dataEnd) {
    if (version >= DRW::AC1024) return true;
    dwgBuffer prefix(out.data().data(), out.data().size());
    if (prefix.getObjType(version) != Probe::objectType) return false;
    const auto offset = prefix.getPosition() * 8 + prefix.getBitPos();
    out.patchRawLong32AtBit(offset, static_cast<std::uint32_t>(dataEnd));
    return out.isGood();
}

template <typename Probe>
static bool run(DRW::Version version, bool option) {
    Probe entity;
    configure(entity, option);

    // Standalone encoders leave the frame size to the enclosing writer.
    dwgBufferW encoded;
    if (!entity.encodeDwg(version, &encoded)
        || !patchSize<Probe>(version, encoded, encoded.size() * 8u)) return false;
    std::uint64_t encodedEnd = 0;
    Probe scanner;
    dwgBuffer scanInput(encoded.data().data(), encoded.size());
    if (!scanner.scan(version, scanInput, option, encodedEnd)
        || !patchSize<Probe>(version, encoded, encodedEnd)) return false;
    const auto encodedHandleBits = version >= DRW::AC1024
        ? static_cast<std::uint32_t>(encoded.size() * 8u - encodedEnd) : 0u;
    Probe roundTrip;
    dwgBuffer encodedInput(encoded.data().data(), encoded.size());
    if (!roundTrip.parseDwg(version, &encodedInput, encodedHandleBits)
        || !encodedInput.isGood() || !matches(roundTrip, option)) return false;

    // Construct the body in specification order independently of the encoder.
    dwgBufferW spec;
    std::uint64_t dataEnd = 0;
    if (!entity.writeSpec(version, spec, option, dataEnd)
        || !patchSize<Probe>(version, spec, dataEnd)) return false;
    const auto handleBits = version >= DRW::AC1024
        ? static_cast<std::uint32_t>(spec.size() * 8u - dataEnd) : 0u;
    std::vector<std::uint8_t> truncated = spec.data();
    if (truncated.empty()) return false;
    truncated.pop_back();
    Probe decoded;
    dwgBuffer malformed(truncated.data(), truncated.size());
    if (decoded.parseDwg(version, &malformed, handleBits) || malformed.isGood())
        return false;
    dwgBuffer source(spec.data().data(), spec.size());
    return decoded.parseDwg(version, &source, handleBits) && source.isGood()
        && matches(decoded, option);
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    const std::string_view kind(argv[1]);
    if (kind != "line" && kind != "point" && kind != "circle" && kind != "arc") return 2;
    const DRW::Version versions[] = {DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032};
    for (auto version : versions) for (bool option : {false, true}) {
        const bool ok = kind == "line" ? run<LineProbe>(version, option)
            : kind == "point" ? run<PointProbe>(version, option)
            : kind == "circle" ? run<CircleProbe>(version, option)
                               : run<ArcProbe>(version, option);
        if (!ok) {
            std::cerr << kind << " field layout failed: version=" << version
                      << " option=" << option << '\n';
            return 1;
        }
    }
    std::cout << "12 " << kind << " field layouts and retries passed\n";
}
