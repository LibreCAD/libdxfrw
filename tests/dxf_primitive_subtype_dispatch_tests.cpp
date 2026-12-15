// SPDX-License-Identifier: GPL-2.0-or-later
#include "libdxfrw.h"
#include "lc3_compat_check.cpp"
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>

namespace {
enum class Entry { Point, Line, Circle, Ray, Xline, Trace, Face, Text, Attrib, Hatch, Dimension };
class Writer : public LC3CompatCheck {
public:
    explicit Writer(dxfRW& writer) : out(writer) {}
    void writeEntities() override {
        switch (entry) {
        case Entry::Point: ok = out.writePoint(dynamic_cast<DRW_Point*>(entity)); break;
        case Entry::Line: ok = out.writeLine(dynamic_cast<DRW_Line*>(entity)); break;
        case Entry::Circle: ok = out.writeCircle(dynamic_cast<DRW_Circle*>(entity)); break;
        case Entry::Ray: ok = out.writeRay(dynamic_cast<DRW_Ray*>(entity)); break;
        case Entry::Xline: ok = out.writeXline(dynamic_cast<DRW_Xline*>(entity)); break;
        case Entry::Trace: ok = out.writeTrace(dynamic_cast<DRW_Trace*>(entity)); break;
        case Entry::Face: ok = out.write3dface(dynamic_cast<DRW_3Dface*>(entity)); break;
        case Entry::Text: ok = out.writeText(dynamic_cast<DRW_Text*>(entity)); break;
        case Entry::Attrib: ok = out.writeAttrib(dynamic_cast<DRW_Attrib*>(entity)); break;
        case Entry::Hatch: ok = out.writeHatch(dynamic_cast<DRW_Hatch*>(entity)); break;
        case Entry::Dimension: ok = out.writeDimension(dynamic_cast<DRW_Dimension*>(entity)); break;
        }
    }
    bool finalizeDxfWrite() override { return ok; }
    dxfRW& out;
    DRW_Entity* entity = nullptr;
    Entry entry = Entry::Line;
    bool ok = false;
};
class Reader : public LC3CompatCheck {
public:
    void addPoint(const DRW_Point& value) override { name = "POINT"; valid = value.basePoint.x == 2.; }
    void addDimLinear(const DRW_DimLinear* value) override { name = "DIMLINEAR"; valid = value && value->getDef1Point().x == 3.; }
    void addDimAlign(const DRW_DimAligned* value) override { name = "DIMALIGNED"; valid = value != nullptr; }
    void addDimRadial(const DRW_DimRadial* value) override {
        if (const auto* large = dynamic_cast<const DRW_DimLargeRadial*>(value)) {
            name = "DIMLARGERADIAL"; valid = large->jogAngle == .25;
        } else { name = "DIMRADIAL"; valid = value != nullptr; }
    }
    void addDimDiametric(const DRW_DimDiametric* value) override { name = "DIMDIAMETRIC"; valid = value != nullptr; }
    void addDimAngular(const DRW_DimAngular* value) override { name = "DIMANGULAR"; valid = value != nullptr; }
    void addDimAngular3P(const DRW_DimAngular3p* value) override { name = "DIMANGULAR3P"; valid = value != nullptr; }
    void addDimOrdinate(const DRW_DimOrdinate* value) override { name = "DIMORDINATE"; valid = value != nullptr; }
    void addDimArc(const DRW_DimArc* value) override { name = "DIMARC"; valid = value != nullptr; }
    void addViewport(const DRW_Viewport& value) override { name = "VIEWPORT"; valid = value.pswidth == 9.; }
    void addPolyline(const DRW_Polyline& value) override { name = "POLYLINE"; valid = value.vertlist.size() == 1; }
    void addInsert(const DRW_Insert& value) override { name = "INSERT"; valid = value.name == "TEST_BLOCK"; }
    void addHatch(const DRW_Hatch* value) override { name = "HATCH"; valid = value && value->looplist.size() == 1; }
    void addMPolygon(const DRW_MPolygon* value) override { name = "MPOLYGON"; valid = value && value->looplist.size() == 1; }
    void addLine(const DRW_Line& value) override { name = "LINE"; valid = value.secPoint.x == 3.; }
    void add3DLine(const DRW_3DLine& value) override { name = "3DLINE"; valid = value.secPoint.z == 4.; }
    void addRay(const DRW_Ray& value) override { name = "RAY"; valid = std::fabs(value.secPoint.x - 0.6) < 1e-12 && std::fabs(value.secPoint.y - 0.8) < 1e-12 && value.basePoint.x == 1. && value.basePoint.y == 2. && value.basePoint.z == 0. && value.secPoint.z == 0.; }
    void addXline(const DRW_Xline& value) override { name = "XLINE"; valid = std::fabs(value.secPoint.x - 0.6) < 1e-12 && std::fabs(value.secPoint.y - 0.8) < 1e-12 && value.basePoint.x == 1. && value.basePoint.y == 2. && value.basePoint.z == 0. && value.secPoint.z == 0.; }
    void addCircle(const DRW_Circle&) override { name = "CIRCLE"; valid = true; }
    void addArc(const DRW_Arc& value) override {
        name = "ARC"; valid = value.radious == 5. && std::fabs(value.endangle - 1.5707963267948966) < 1e-10;
    }
    void addEllipse(const DRW_Ellipse& value) override { name = "ELLIPSE"; valid = value.ratio == 0.5; }
    void addTrace(const DRW_Trace& value) override { name = "TRACE"; valid = value.thirdPoint.x == 2.; }
    void addSolid(const DRW_Solid& value) override { name = "SOLID"; valid = value.thirdPoint.x == 2.; }
    void add3dFace(const DRW_3Dface& value) override { name = "3DFACE"; valid = value.invisibleflag == 3; }
    void addMText(const DRW_MText& value) override { name = "MTEXT"; valid = value.text == "text"; }
    void addText(const DRW_Text& value) override {
        if (const auto* rtext = dynamic_cast<const DRW_RText*>(&value)) {
            name = "RTEXT"; valid = rtext->m_rTextFlags == 1 && value.text == "text";
        } else if (const auto* arc = dynamic_cast<const DRW_ArcAlignedText*>(&value)) {
            name = "ARCALIGNEDTEXT"; valid = arc->m_radius == 5. && value.text == "text";
        } else { name = "TEXT"; valid = value.text == "text"; }
    }
    void addAttDef(const DRW_Attdef& value) override { name = "ATTDEF"; valid = value.tag == "TAG" && value.prompt == "prompt"; }
    void addWipeout(const DRW_Wipeout* value) override { name = "WIPEOUT"; valid = value && value->clipPath.size() == 3; }
    std::string name;
    bool valid = false;
};
std::string contents(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
struct CustomLine : DRW_Line {};
struct CustomRay : DRW_Ray {};
struct CustomXline : DRW_Xline {};
struct CustomText : DRW_Text {};
struct CustomPoint : DRW_Point {};
struct CustomCircle : DRW_Circle {};
struct CustomFace : DRW_3Dface {};
struct CustomRText : DRW_RText {};
struct CustomArcAlignedText : DRW_ArcAlignedText {};
struct CustomMPolygon : DRW_MPolygon {};
struct CustomDimension : DRW_Dimension {};
struct CustomLinearDimension : DRW_DimLinear {};
struct CustomAttdef : DRW_Attdef {};
class FaceShadowReader : public LC3CompatCheck {
public:
    void add3dFace(const DRW_3Dface& value) override {
        ++count; mode = value.shadow;
        valid = value.basePoint.x == 1. && value.basePoint.y == 2. && value.basePoint.z == 3.
            && value.secPoint.x == 4. && value.secPoint.y == 5. && value.secPoint.z == 6.
            && value.thirdPoint.x == 7. && value.thirdPoint.y == 8. && value.thirdPoint.z == 9.
            && value.fourPoint.x == 10. && value.fourPoint.y == 11. && value.fourPoint.z == 12.
            && value.invisibleflag == 5;
    }
    unsigned count = 0;
    DRW::ShadowMode mode = DRW::CastAndReceieveShadows;
    bool valid = false;
};
bool exerciseFaceShadow(const std::filesystem::path& path, bool binary) {
    dxfRW output(path.string().c_str()); Writer writer(output);
    DRW_3Dface face; face.basePoint = {1.,2.,3.}; face.secPoint = {4.,5.,6.};
    face.thirdPoint = {7.,8.,9.}; face.fourPoint = {10.,11.,12.}; face.invisibleflag = 5;
    CustomFace custom; custom.basePoint = face.basePoint; custom.secPoint = face.secPoint;
    custom.thirdPoint = face.thirdPoint; custom.fourPoint = face.fourPoint; custom.invisibleflag = 5;
    const auto check = [&](DRW::ShadowMode mode) {
        dxfRW input(path.string().c_str()); FaceShadowReader reader;
        return input.read(&reader, false) && reader.count == 1u && reader.valid && reader.mode == mode;
    };
    for (const auto& candidate : {std::make_pair(static_cast<DRW_3Dface*>(&face), Entry::Face),
                                  std::make_pair(static_cast<DRW_3Dface*>(&face), Entry::Trace),
                                  std::make_pair(static_cast<DRW_3Dface*>(&face), Entry::Line),
                                  std::make_pair(static_cast<DRW_3Dface*>(&face), Entry::Point),
                                  std::make_pair(static_cast<DRW_3Dface*>(&custom), Entry::Face)}) {
        for (const auto version : {DRW::AC1009, DRW::AC1014, DRW::AC1015, DRW::AC1018}) {
            for (const auto mode : {DRW::CastShadows, DRW::ReceiveShadows, DRW::IgnoreShadows}) {
                { std::ofstream file(path, std::ios::binary | std::ios::trunc); file << "sentinel"; }
                candidate.first->shadow = mode; writer.entity = candidate.first;
                writer.entry = candidate.second; writer.ok = false;
                if (output.write(&writer, version, binary) || writer.ok || contents(path) != "sentinel") return false;
                candidate.first->shadow = DRW::CastAndReceieveShadows; writer.ok = false;
                if (!output.write(&writer, version, binary) || !writer.ok
                    || !check(DRW::CastAndReceieveShadows)) return false;
            }
        }
        for (const auto mode : {DRW::CastAndReceieveShadows, DRW::CastShadows,
                                DRW::ReceiveShadows, DRW::IgnoreShadows}) {
            candidate.first->shadow = mode; writer.entity = candidate.first;
            writer.entry = candidate.second; writer.ok = false;
            if (!output.write(&writer, DRW::AC1021, binary) || !writer.ok || !check(mode)) return false;
        }
    }
    // A caller can mutate the public eType, but write3dface still selects
    // the 3DFACE wire record. Nonzero shadow must not bypass the guard.
    for (const auto wrongTag : {DRW::POINT, DRW::CIRCLE, DRW::DXF_TRACE}) {
        for (const auto mode : {DRW::CastShadows, DRW::ReceiveShadows, DRW::IgnoreShadows}) {
            { std::ofstream file(path, std::ios::binary | std::ios::trunc); file << "sentinel"; }
            face.eType = wrongTag; face.shadow = mode; writer.entity = &face;
            writer.entry = Entry::Face; writer.ok = false;
            if (output.write(&writer, DRW::AC1018, binary) || writer.ok || contents(path) != "sentinel") return false;
            face.eType = DRW::E3DFACE; face.shadow = DRW::CastAndReceieveShadows; writer.ok = false;
            if (!output.write(&writer, DRW::AC1018, binary) || !writer.ok
                || !check(DRW::CastAndReceieveShadows)) return false;
        }
    }
    // This guard intentionally does not change an unrelated TRACE path.
    DRW_Trace trace; trace.basePoint = face.basePoint; trace.secPoint = face.secPoint;
    trace.thirdPoint = face.thirdPoint; trace.fourPoint = face.fourPoint;
    trace.shadow = DRW::IgnoreShadows; writer.entity = &trace; writer.entry = Entry::Trace; writer.ok = false;
    return output.write(&writer, DRW::AC1018, binary) && writer.ok;
}
class PointAlphaReader : public LC3CompatCheck {
public:
    void addPoint(const DRW_Point& value) override {
        ++count; alpha = value.transparency;
        valid = value.basePoint.x == 1. && value.basePoint.y == 2. && value.basePoint.z == 3.;
    }
    unsigned count = 0;
    int alpha = -2;
    bool valid = false;
};
bool exercisePointAlpha(const std::filesystem::path& path, bool binary) {
    dxfRW output(path.string().c_str()); Writer writer(output);
    DRW_Point point; point.basePoint = {1., 2., 3.};
    CustomPoint custom; custom.basePoint = point.basePoint;
    const auto check = [&](int expected) {
        dxfRW input(path.string().c_str()); PointAlphaReader reader;
        return input.read(&reader, false) && reader.count == 1u
            && reader.valid && reader.alpha == expected;
    };
    for (DRW_Point* candidate : {&point, static_cast<DRW_Point*>(&custom)}) {
        for (const auto version : {DRW::AC1009, DRW::AC1014, DRW::AC1015}) {
            // Both direct DXF and normalized DWG type bytes, plus the legacy
            // transparent sentinel, are explicit alpha rather than ByLayer.
            for (const int alpha : {0x02000000, 0x02000080, 0x020000ff,
                                    0x03000000, 0x03000080, 0x030000ff, -1}) {
                { std::ofstream file(path, std::ios::binary | std::ios::trunc); file << "sentinel"; }
                candidate->transparency = alpha; writer.entity = candidate;
                writer.entry = Entry::Point; writer.ok = false;
                if (output.write(&writer, version, binary) || writer.ok || contents(path) != "sentinel") return false;
                candidate->transparency = 0; writer.ok = false;
                if (!output.write(&writer, version, binary) || !writer.ok || !check(0)) return false;
            }
            // The previous default and ByBlock paths remain unchanged; the
            // latter still omits 440 and is not semantically qualified here.
            for (const int inherited : {0, 0x01000000}) {
                candidate->transparency = inherited; writer.entity = candidate;
                writer.entry = Entry::Point; writer.ok = false;
                if (!output.write(&writer, version, binary) || !writer.ok || !check(0)) return false;
            }
        }
        for (const int alpha : {0x02000000, 0x02000080, 0x020000ff,
                                0x03000000, 0x03000080, 0x030000ff, -1}) {
            candidate->transparency = alpha; writer.entity = candidate;
            writer.entry = Entry::Point; writer.ok = false;
            const int expected = alpha == -1 ? 0x03000000 : 0x03000000 | (alpha & 0xff);
            if (!output.write(&writer, DRW::AC1024, binary) || !writer.ok || !check(expected)) return false;
        }
        for (const int inherited : {0, 0x01000000}) {
            candidate->transparency = inherited; writer.entity = candidate;
            writer.entry = Entry::Point; writer.ok = false;
            if (!output.write(&writer, DRW::AC1024, binary) || !writer.ok || !check(inherited)) return false;
        }
    }
    // LINE has its own legacy alpha refusal and supported-version carrier.
    DRW_Line line; line.secPoint = {3., 0., 0.}; line.transparency = 0x03000080;
    class LineAlphaReader : public LC3CompatCheck {
    public:
        void addLine(const DRW_Line& value) override {
            ++count; alpha = value.transparency; valid = value.secPoint.x == 3.;
        }
        unsigned count = 0u;
        int alpha = -2;
        bool valid = false;
    };
    const auto checkLine = [&](int expected) {
        dxfRW input(path.string().c_str()); LineAlphaReader reader;
        return input.read(&reader, false) && reader.count == 1u
            && reader.valid && reader.alpha == expected;
    };
    { std::ofstream file(path, std::ios::binary | std::ios::trunc); file << "sentinel"; }
    writer.entity = &line; writer.entry = Entry::Line; writer.ok = false;
    if (output.write(&writer, DRW::AC1015, binary) || writer.ok
        || contents(path) != "sentinel") return false;
    line.transparency = 0; writer.ok = false;
    if (!output.write(&writer, DRW::AC1015, binary) || !writer.ok
        || !checkLine(0)) return false;
    line.transparency = 0x03000080; writer.ok = false;
    return output.write(&writer, DRW::AC1018, binary) && writer.ok
        && checkLine(0x03000080);
}
class CircleColorReader : public LC3CompatCheck {
public:
    void addCircle(const DRW_Circle& value) override {
        ++count;
        color = value.color; trueColor = value.color24;
        valid = value.basePoint.x == 1. && value.basePoint.y == 2.
            && value.basePoint.z == 0. && value.radious == 4.;
    }
    unsigned count = 0;
    int color = 0, trueColor = -2;
    bool valid = false;
};
bool exerciseCircleColor(const std::filesystem::path& path, bool binary) {
    dxfRW output(path.string().c_str()); Writer writer(output);
    DRW_Circle circle; circle.basePoint = {1., 2., 0.}; circle.radious = 4.; circle.color = 3;
    CustomCircle custom; custom.basePoint = circle.basePoint; custom.radious = circle.radious; custom.color = 3;
    const auto check = [&](int expected) {
        dxfRW input(path.string().c_str()); CircleColorReader reader;
        return input.read(&reader, false) && reader.count == 1u && reader.valid
            && reader.color == 3 && reader.trueColor == expected;
    };
    // A positive black (zero) and an off-palette RGB both have a real group
    // 420 carrier; -1 is the explicit absence sentinel.
    for (const auto& candidate : {std::make_pair(static_cast<DRW_Circle*>(&circle), Entry::Circle),
                                  std::make_pair(static_cast<DRW_Circle*>(&circle), Entry::Point),
                                  std::make_pair(static_cast<DRW_Circle*>(&custom), Entry::Circle),
                                  std::make_pair(static_cast<DRW_Circle*>(&custom), Entry::Point)}) {
        for (const auto version : {DRW::AC1009, DRW::AC1014, DRW::AC1015}) {
            for (const int rgb : {0, 0x336699}) {
                { std::ofstream file(path, std::ios::binary | std::ios::trunc); file << "sentinel"; }
                candidate.first->color24 = rgb; writer.entity = candidate.first;
                writer.entry = candidate.second; writer.ok = false;
                if (output.write(&writer, version, binary) || writer.ok || contents(path) != "sentinel") return false;
                candidate.first->color24 = -1; writer.ok = false;
                if (!output.write(&writer, version, binary) || !writer.ok || !check(-1)) return false;
            }
        }
        for (const auto version : {DRW::AC1018, DRW::AC1024}) {
            for (const int rgb : {0, 0x336699}) {
                candidate.first->color24 = rgb; writer.entity = candidate.first;
                writer.entry = candidate.second; writer.ok = false;
                if (!output.write(&writer, version, binary) || !writer.ok || !check(rgb)) return false;
            }
        }
    }
    // ARC has its own legacy truecolor refusal even through CIRCLE dispatch.
    DRW_Arc arc; arc.basePoint = circle.basePoint; arc.radious = circle.radious;
    arc.endangle = 1.; arc.color = 3; arc.color24 = 0x336699;
    class ArcReader : public LC3CompatCheck {
    public:
        void addArc(const DRW_Arc& value) override {
            ++count; color = value.color24;
            valid = value.basePoint.x == 1. && value.basePoint.y == 2.
                && value.radious == 4. && std::fabs(value.endangle - 1.) < 1e-10;
        }
        unsigned count = 0u;
        int color = -2;
        bool valid = false;
    };
    const auto checkArc = [&](int expected) {
        dxfRW input(path.string().c_str()); ArcReader reader;
        return input.read(&reader, false) && reader.count == 1u
            && reader.valid && reader.color == expected;
    };
    { std::ofstream file(path, std::ios::binary | std::ios::trunc); file << "sentinel"; }
    writer.entity = &arc; writer.entry = Entry::Circle; writer.ok = false;
    if (output.write(&writer, DRW::AC1015, binary) || writer.ok
        || contents(path) != "sentinel") return false;
    arc.color24 = -1; writer.ok = false;
    if (!output.write(&writer, DRW::AC1015, binary) || !writer.ok
        || !checkArc(-1)) return false;
    arc.color24 = 0x336699; writer.ok = false;
    return output.write(&writer, DRW::AC1018, binary) && writer.ok
        && checkArc(0x336699);
}
bool exercise(const std::filesystem::path& path, bool binary) {
    dxfRW output(path.string().c_str());
    Writer writer(output);
    const auto check = [&](DRW_Entity& value, Entry entry, const char* expected) {
        writer.entity = &value; writer.entry = entry; writer.ok = false;
        if (!output.write(&writer, DRW::AC1027, binary) || !writer.ok) {
            std::cerr << "write failed for " << expected << '\n'; return false;
        }
        dxfRW input(path.string().c_str()); Reader reader;
        if (!input.read(&reader, false) || reader.name != expected || !reader.valid) {
            std::cerr << "read failed for " << expected << ", got " << reader.name << '\n'; return false;
        }
        return true;
    };
    DRW_Point point; point.basePoint.x = 2.;
    CustomPoint customPoint; customPoint.basePoint.x = 2.;
    if (!check(point, Entry::Point, "POINT") || !check(customPoint, Entry::Point, "POINT")) return false;
    DRW_Line line; line.secPoint = {3., 0., 0.};
    CustomLine customLine; customLine.secPoint = line.secPoint;
    if (!check(line, Entry::Line, "LINE") || !check(line, Entry::Point, "LINE")
        || !check(customLine, Entry::Line, "LINE")) return false;
    DRW_3DLine line3d; line3d.secPoint = {3., 0., 4.};
    if (!check(line3d, Entry::Line, "3DLINE")) return false;
    DRW_Ray ray; ray.basePoint = {1., 2., 0.}; ray.secPoint = {0.6, 0.8, 0.};
    DRW_Xline xline; xline.basePoint = ray.basePoint; xline.secPoint = ray.secPoint;
    if (!check(ray, Entry::Line, "RAY") || !check(xline, Entry::Line, "XLINE")
        || !check(xline, Entry::Ray, "XLINE")) return false;
    // R12 cannot faithfully represent either infinite geometry.  Exercise
    // direct and base entry points, preserve the existing destination, and
    // retry through the same writer with an ordinary representable LINE.
    CustomRay customRay; customRay.basePoint = ray.basePoint; customRay.secPoint = ray.secPoint;
    CustomXline customXline; customXline.basePoint = ray.basePoint; customXline.secPoint = ray.secPoint;
    for (const auto& candidate : {std::make_pair(static_cast<DRW_Entity*>(&ray), Entry::Ray),
                                  std::make_pair(static_cast<DRW_Entity*>(&ray), Entry::Line),
                                  std::make_pair(static_cast<DRW_Entity*>(&ray), Entry::Point),
                                  std::make_pair(static_cast<DRW_Entity*>(&xline), Entry::Xline),
                                  std::make_pair(static_cast<DRW_Entity*>(&xline), Entry::Ray),
                                  std::make_pair(static_cast<DRW_Entity*>(&xline), Entry::Line),
                                  std::make_pair(static_cast<DRW_Entity*>(&xline), Entry::Point),
                                  std::make_pair(static_cast<DRW_Entity*>(&customRay), Entry::Ray),
                                  std::make_pair(static_cast<DRW_Entity*>(&customXline), Entry::Xline)}) {
        { std::ofstream existing(path, std::ios::binary | std::ios::trunc); existing << "sentinel"; }
        writer.entity = candidate.first; writer.entry = candidate.second; writer.ok = false;
        if (output.write(&writer, DRW::AC1009, binary) || writer.ok || contents(path) != "sentinel") return false;
        writer.entity = &line; writer.entry = Entry::Line; writer.ok = false;
        if (!output.write(&writer, DRW::AC1009, binary) || !writer.ok) return false;
        dxfRW corrected(path.string().c_str()); Reader sink;
        if (!corrected.read(&sink, false) || sink.name != "LINE" || !sink.valid) return false;
    }
    // Supported R14 and R2000 infinite geometry must remain unchanged.
    for (const auto version : {DRW::AC1014, DRW::AC1015}) {
        for (const auto& candidate : {std::make_pair(static_cast<DRW_Entity*>(&ray), Entry::Ray),
                                      std::make_pair(static_cast<DRW_Entity*>(&xline), Entry::Xline),
                                      std::make_pair(static_cast<DRW_Entity*>(&customRay), Entry::Ray),
                                      std::make_pair(static_cast<DRW_Entity*>(&customXline), Entry::Xline)}) {
            writer.entity = candidate.first; writer.entry = candidate.second; writer.ok = false;
            if (!output.write(&writer, version, binary) || !writer.ok) return false;
            dxfRW corrected(path.string().c_str()); Reader sink;
            if (!corrected.read(&sink, false) || !sink.valid ||
                sink.name != (candidate.second == Entry::Ray ? "RAY" : "XLINE")) return false;
        }
    }
    DRW_Arc arc; arc.radious = 5.; arc.endangle = 1.5707963267948966;
    if (!check(arc, Entry::Circle, "ARC") || !check(arc, Entry::Point, "ARC")) return false;
    DRW_Ellipse ellipse; ellipse.secPoint = {2., 0., 0.}; ellipse.ratio = 0.5;
    ellipse.staparam = 0.; ellipse.endparam = 1.;
    if (!check(ellipse, Entry::Line, "ELLIPSE")) return false;
    DRW_Trace trace; trace.thirdPoint = {2., 2., 0.};
    DRW_Solid solid; solid.thirdPoint = trace.thirdPoint;
    DRW_3Dface face; face.thirdPoint = trace.thirdPoint; face.invisibleflag = 3;
    if (!check(trace, Entry::Line, "TRACE") || !check(solid, Entry::Line, "SOLID")
        || !check(face, Entry::Line, "3DFACE") || !check(solid, Entry::Trace, "SOLID")
        || !check(face, Entry::Trace, "3DFACE")) return false;
    DRW_Text text; text.text = "text"; text.height = 1.;
    CustomText customText; customText.text = text.text; customText.height = text.height;
    DRW_MText mtext; mtext.text = "text"; mtext.height = 1.;
    DRW_RText rtext; rtext.text = "text"; rtext.height = 1.; rtext.m_rTextFlags = 1;
    DRW_ArcAlignedText arctext; arctext.text = "text"; arctext.height = 1.; arctext.m_radius = 5.;
    DRW_Attdef attdef; attdef.text = "text"; attdef.height = 1.; attdef.tag = "TAG"; attdef.prompt = "prompt";
    CustomAttdef customAttdef; customAttdef.text = "text"; customAttdef.height = 1.;
    customAttdef.tag = "TAG"; customAttdef.prompt = "prompt";
    if (!check(text, Entry::Line, "TEXT") || !check(customText, Entry::Text, "TEXT")
        || !check(mtext, Entry::Line, "MTEXT") || !check(rtext, Entry::Text, "RTEXT")
        || !check(rtext, Entry::Point, "RTEXT")
        || !check(arctext, Entry::Text, "ARCALIGNEDTEXT") || !check(attdef, Entry::Text, "ATTDEF")
        || !check(customAttdef, Entry::Attrib, "ATTDEF")) return false;
    DRW_Wipeout wipeout; wipeout.clipPath = {{0., 0., 0.}, {4., 0., 0.}, {0., 3., 0.}};
    if (!check(wipeout, Entry::Line, "WIPEOUT")) return false;
    DRW_Viewport viewport; viewport.pswidth = 9.; viewport.psheight = 10.;
    if (!check(viewport, Entry::Point, "VIEWPORT")) return false;
    DRW_Polyline polyline; polyline.vertlist.push_back(std::make_shared<DRW_Vertex>());
    if (!check(polyline, Entry::Point, "POLYLINE")) return false;
    DRW_Insert insert; insert.name = "TEST_BLOCK";
    if (!check(insert, Entry::Point, "INSERT")) return false;
    auto edge = std::make_shared<DRW_Line>(); edge->secPoint.x = 1.;
    auto loop = std::make_shared<DRW_HatchLoop>(0); loop->numedges = 1; loop->objlist.push_back(edge);
    DRW_Hatch hatch; hatch.name = "SOLID"; hatch.looplist.push_back(loop);
    DRW_MPolygon polygon; polygon.name = "SOLID"; polygon.looplist.push_back(loop);
    if (!check(hatch, Entry::Point, "HATCH") || !check(polygon, Entry::Point, "MPOLYGON")
        || !check(polygon, Entry::Hatch, "MPOLYGON")) return false;
    DRW_DimLinear linearDimension;
    linearDimension.setDef1Point(DRW_Coord(3., 4., 0.));
    if (!check(linearDimension, Entry::Dimension, "DIMLINEAR")) return false;
    CustomLinearDimension customLinear;
    customLinear.setDef1Point(DRW_Coord(3., 4., 0.));
    if (!check(customLinear, Entry::Dimension, "DIMLINEAR")) return false;
    DRW_DimAligned alignedDimension;
    DRW_DimRadial radialDimension;
    DRW_DimLargeRadial largeRadialDimension; largeRadialDimension.jogAngle = .25;
    DRW_DimDiametric diametricDimension;
    DRW_DimAngular angularDimension;
    DRW_DimAngular3p angular3pDimension;
    DRW_DimOrdinate ordinateDimension;
    DRW_DimArc arcDimension;
    if (!check(alignedDimension, Entry::Dimension, "DIMALIGNED")
        || !check(radialDimension, Entry::Dimension, "DIMRADIAL")
        || !check(largeRadialDimension, Entry::Dimension, "DIMLARGERADIAL")
        || !check(diametricDimension, Entry::Dimension, "DIMDIAMETRIC")
        || !check(angularDimension, Entry::Dimension, "DIMANGULAR")
        || !check(angular3pDimension, Entry::Dimension, "DIMANGULAR3P")
        || !check(ordinateDimension, Entry::Dimension, "DIMORDINATE")
        || !check(arcDimension, Entry::Dimension, "DIMARC")) return false;
    // A plain generic DIMENSION is used by existing consumers; it remains
    // admitted while the public subtype tag is checked before any downcast.
    DRW_Dimension genericDimension;
    writer.entity = &genericDimension; writer.entry = Entry::Dimension;
    if (!output.write(&writer, DRW::AC1027, binary) || !writer.ok) return false;
    CustomDimension customDimension;
    writer.entity = &customDimension;
    if (!output.write(&writer, DRW::AC1027, binary) || !writer.ok) return false;
    for (const auto tag : {DRW::DIMALIGNED, DRW::DIMLINEAR, DRW::DIMRADIAL,
                           DRW::DIMDIAMETRIC, DRW::DIMANGULAR, DRW::DIMANGULAR3P,
                           DRW::DIMORDINATE, DRW::DIMARC}) {
        { std::ofstream existing(path, std::ios::binary | std::ios::trunc); existing << "sentinel"; }
        genericDimension.eType = tag;
        writer.entity = &genericDimension; writer.entry = Entry::Dimension;
        if (output.write(&writer, DRW::AC1027, binary) || writer.ok || contents(path) != "sentinel") return false;
        genericDimension.eType = DRW::DIMENSION;
        if (!output.write(&writer, DRW::AC1027, binary) || !writer.ok) return false;
    }
    { std::ofstream existing(path, std::ios::binary | std::ios::trunc); existing << "sentinel"; }
    linearDimension.eType = DRW::DIMALIGNED;
    writer.entity = &linearDimension; writer.entry = Entry::Dimension;
    if (output.write(&writer, DRW::AC1027, binary) || writer.ok || contents(path) != "sentinel") return false;
    linearDimension.eType = DRW::DIMLINEAR;
    if (!check(linearDimension, Entry::Dimension, "DIMLINEAR")) return false;
    { std::ofstream existing(path, std::ios::binary | std::ios::trunc); existing << "sentinel"; }
    largeRadialDimension.eType = DRW::DIMARC;
    writer.entity = &largeRadialDimension; writer.entry = Entry::Dimension;
    if (output.write(&writer, DRW::AC1027, binary) || writer.ok || contents(path) != "sentinel") return false;
    largeRadialDimension.eType = DRW::DIMRADIAL;
    if (!check(largeRadialDimension, Entry::Dimension, "DIMLARGERADIAL")) return false;

    DRW_Image image;
    DRW_Block block;
    DRW_Vertex vertex;
    DRW_Table incompleteTable;
    DRW_Viewport wrongViewport; wrongViewport.eType = DRW::POINT;
    CustomRText customRtext; customRtext.text = "text"; customRtext.m_rTextFlags = 1;
    CustomArcAlignedText customArcText; customArcText.text = "text"; customArcText.m_radius = 5.;
    CustomMPolygon customPolygon;
    DRW_MPolygon wrongPolygon; wrongPolygon.eType = DRW::HATCH;
    DRW_Attrib attrib; attrib.text = "text"; attrib.tag = "TAG";
    DRW_Arc wrongTag; wrongTag.eType = DRW::CIRCLE;
    DRW_Xline wrongXline; wrongXline.eType = DRW::RAY;
    DRW_Solid wrongSolid; wrongSolid.eType = DRW::DXF_TRACE;
    DRW_MText wrongMtext; wrongMtext.eType = DRW::TEXT;
    for (DRW_Entity* invalid : {static_cast<DRW_Entity*>(&image),
                                static_cast<DRW_Entity*>(&attrib),
                                static_cast<DRW_Entity*>(&block),
                                static_cast<DRW_Entity*>(&vertex),
                                static_cast<DRW_Entity*>(&incompleteTable),
                                static_cast<DRW_Entity*>(&wrongViewport),
                                static_cast<DRW_Entity*>(&customRtext),
                                static_cast<DRW_Entity*>(&customArcText),
                                static_cast<DRW_Entity*>(&customPolygon),
                                static_cast<DRW_Entity*>(&wrongPolygon),
                                static_cast<DRW_Entity*>(&wrongTag),
                                static_cast<DRW_Entity*>(&wrongXline),
                                static_cast<DRW_Entity*>(&wrongSolid),
                                static_cast<DRW_Entity*>(&wrongMtext)}) {
        { std::ofstream existing(path, std::ios::binary | std::ios::trunc); existing << "sentinel"; }
        writer.entity = invalid;
        writer.entry = invalid == &wrongTag ? Entry::Circle
            : invalid == &block || invalid == &vertex || invalid == &incompleteTable
                || invalid == &wrongViewport ? Entry::Point
            : invalid == &customRtext || invalid == &customArcText ? Entry::Text
            : invalid == &customPolygon || invalid == &wrongPolygon ? Entry::Hatch
            : Entry::Line;
        if (output.write(&writer, DRW::AC1027, binary) || writer.ok || contents(path) != "sentinel")
            return false;
        if (!check(line, Entry::Line, "LINE")) return false;
    }
    { std::ofstream existing(path, std::ios::binary | std::ios::trunc); existing << "sentinel"; }
    writer.entity = &rtext; writer.entry = Entry::Text;
    if (output.write(&writer, DRW::AC1009, binary) || writer.ok || contents(path) != "sentinel") return false;
    if (!check(line, Entry::Line, "LINE")) return false;
    { std::ofstream existing(path, std::ios::binary | std::ios::trunc); existing << "sentinel"; }
    writer.entity = &line3d; writer.entry = Entry::Line;
    if (output.write(&writer, DRW::AC1014, binary) || writer.ok || contents(path) != "sentinel") return false;
    return check(line, Entry::Line, "LINE");
}
}
int main() {
    const auto path = std::filesystem::temp_directory_path()
        / ("dxf-primitive-dispatch-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    struct Cleanup { std::filesystem::path path; ~Cleanup() {
        std::error_code ignored; std::filesystem::remove(path, ignored); } } cleanup{path};
    for (bool binary : {false, true})
        if (!exercise(path, binary) || !exerciseCircleColor(path, binary)
            || !exercisePointAlpha(path, binary) || !exerciseFaceShadow(path, binary)) return 1;
    return 0;
}
