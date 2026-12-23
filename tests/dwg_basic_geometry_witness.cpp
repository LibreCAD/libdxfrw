// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"

#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

namespace {
struct GeometryCapture final : LC3CompatCheck {
    bool retainPolyline = false;
    unsigned polylineCount = 0;
    std::unique_ptr<DRW_LWPolyline> polyline;
    static void hexText(const std::string& text) {
        std::cout << ' ';
        if (text.empty())
            std::cout << '-';
        for (unsigned char c : text)
            std::cout << std::hex << std::setw(2) << std::setfill('0') << int(c);
        std::cout << std::dec;
    }

    void addText(const DRW_Text& p) override {
        std::cout << "T"; coord(p.basePoint); coord(p.secPoint); coord(p.extPoint);
        std::cout << ' ' << p.thickness << ' ' << p.height << ' ' << p.widthscale
                  << ' ' << p.angle << ' ' << p.oblique << ' ' << p.textgen
                  << ' ' << int(p.alignH) << ' ' << int(p.alignV);
        hexText(p.text); std::cout << '\n';
    }

    void addMText(const DRW_MText& p) override {
        std::cout << "M"; coord(p.basePoint); coord(p.extPoint); coord(p.secPoint);
        std::cout << ' ' << p.widthscale << ' ' << p.m_definedHeight << ' ' << p.height
                  << ' ' << p.textgen << ' ' << int(p.alignH) << ' ' << p.linespacingStyle
                  << ' ' << p.interlin << ' ' << p.m_backgroundFlags;
        hexText(p.text); std::cout << '\n';
    }

    void addLWPolyline(const DRW_LWPolyline& p) override {
        if (retainPolyline) {
            ++polylineCount;
            polyline = std::make_unique<DRW_LWPolyline>(p);
        }
        std::cout << "W " << p.flags << ' ' << p.elevation << ' ' << p.thickness
                  << ' ' << p.width;
        coord(p.extPoint);
        std::cout << ' ' << p.vertexnum << ' ' << p.vertlist.size();
        for (const auto& v : p.vertlist) {
            if (!v) { std::cout << " invalid"; break; }
            std::cout << ' ' << v->x << ' ' << v->y << ' ' << v->stawidth
                      << ' ' << v->endwidth << ' ' << v->bulge << ' ' << v->identifier;
        }
        std::cout << '\n';
    }

    static void coord(const DRW_Coord& p) {
        std::cout << ' ' << p.x << ' ' << p.y << ' ' << p.z;
    }

    void addEllipse(const DRW_Ellipse& p) override {
        std::cout << "E"; coord(p.basePoint); coord(p.secPoint); coord(p.extPoint);
        std::cout << ' ' << p.ratio << ' ' << p.staparam << ' ' << p.endparam << '\n';
    }
    void addRay(const DRW_Ray& p) override {
        std::cout << "R"; coord(p.basePoint); coord(p.secPoint); std::cout << '\n';
    }
    void addXline(const DRW_Xline& p) override {
        std::cout << "X"; coord(p.basePoint); coord(p.secPoint); std::cout << '\n';
    }
    void addSolid(const DRW_Solid& p) override {
        std::cout << "S"; coord(p.basePoint); coord(p.secPoint); coord(p.thirdPoint); coord(p.fourPoint);
        std::cout << ' ' << p.thickness; coord(p.extPoint); std::cout << '\n';
    }
    void add3dFace(const DRW_3Dface& p) override {
        std::cout << "F"; coord(p.basePoint); coord(p.secPoint); coord(p.thirdPoint); coord(p.fourPoint);
        std::cout << ' ' << int(p.edgeFlags()) << '\n';
    }

    void addPoint(const DRW_Point& p) override {
        std::cout << "P";
        coord(p.basePoint);
        std::cout << ' ' << p.thickness;
        coord(p.extPoint);
        std::cout << ' ' << p.xAxisAngle << '\n';
    }

    void addLine(const DRW_Line& p) override {
        std::cout << "L";
        coord(p.basePoint);
        coord(p.secPoint);
        std::cout << ' ' << p.thickness;
        coord(p.extPoint);
        std::cout << '\n';
    }

    void addCircle(const DRW_Circle& p) override {
        std::cout << "C";
        coord(p.basePoint);
        std::cout << ' ' << p.radious << ' ' << p.thickness;
        coord(p.extPoint);
        std::cout << '\n';
    }

    void addArc(const DRW_Arc& p) override {
        std::cout << "A";
        coord(p.basePoint);
        std::cout << ' ' << p.radious << ' ' << p.thickness;
        coord(p.extPoint);
        std::cout << ' ' << p.staangle << ' ' << p.endangle << '\n';
    }
};

// Report the public source identities separately from the geometry values.
// A space-mode entity may have an implicit owner and no explicit owner handle.
struct EntityGraphCapture final : LC3CompatCheck {
    static void hexName(const std::string& name) {
        if (name.empty()) std::cout << '-';
        for (unsigned char c : name)
            std::cout << std::hex << std::setw(2) << std::setfill('0') << int(c);
        std::cout << std::dec;
    }
    static void prefix(const char* type, const DRW_Entity& entity) {
        std::cout << type << ' ' << entity.handle << ' ' << entity.parentHandle
                  << ' ' << entity.dwgLayerHandle() << ' '
                  << unsigned(entity.dwgLayerHandleRole()) << ' ';
        hexName(entity.layer);
    }
    static void row(const char* type, const DRW_Entity& entity,
                    const DRW_Text* text = nullptr) {
        prefix(type, entity);
        if (text != nullptr) {
            std::cout << ' ' << text->styleH.ref << ' ' << unsigned(text->styleH.rawCode) << ' ';
            hexName(text->style);
        }
        std::cout << '\n';
    }
    void addLine(const DRW_Line& p) override { row("LINE", p); }
    void addPoint(const DRW_Point& p) override { row("POINT", p); }
    void addCircle(const DRW_Circle& p) override { row("CIRCLE", p); }
    void addArc(const DRW_Arc& p) override { row("ARC", p); }
    void addEllipse(const DRW_Ellipse& p) override { row("ELLIPSE", p); }
    void addRay(const DRW_Ray& p) override { row("RAY", p); }
    void addXline(const DRW_Xline& p) override { row("XLINE", p); }
    void addSolid(const DRW_Solid& p) override { row("SOLID", p); }
    void add3dFace(const DRW_3Dface& p) override { row("3DFACE", p); }
};

struct TextGraphCapture final : LC3CompatCheck {
    void addText(const DRW_Text& p) override { EntityGraphCapture::row("TEXT", p, &p); }
    void addMText(const DRW_MText& p) override { EntityGraphCapture::row("MTEXT", p, &p); }
};

struct PolylineGraphCapture final : LC3CompatCheck {
    void addLWPolyline(const DRW_LWPolyline& p) override {
        EntityGraphCapture::row("LWPOLYLINE", p);
    }
};

struct InsertGraphCapture final : LC3CompatCheck {
    void addTable(const DRW_Table&) override {}
    void addInsert(const DRW_Insert& p) override {
        EntityGraphCapture::prefix("INSERT", p);
        std::cout << ' ' << p.blockRecH.ref << ' ' << unsigned(p.blockRecH.rawCode) << ' ';
        EntityGraphCapture::hexName(p.name);
        std::cout << ' ' << p.seqendH.ref << ' ' << unsigned(p.seqendH.rawCode)
                  << ' ' << p.attribHandles.size();
        for (const auto& ref : p.attribHandles)
            std::cout << ' ' << ref.ref << ' ' << unsigned(ref.rawCode);
        std::cout << '\n';
        for (const auto& attribute : p.attlist) {
            if (!attribute) continue;
            EntityGraphCapture::prefix("ATTRIB", *attribute);
            std::cout << ' ' << p.handle << ' ' << attribute->styleH.ref
                      << ' ' << unsigned(attribute->styleH.rawCode) << ' ';
            EntityGraphCapture::hexName(attribute->style);
            std::cout << ' ';
            EntityGraphCapture::hexName(attribute->tag);
            std::cout << ' ';
            EntityGraphCapture::hexName(attribute->text);
            if (attribute->mtext) {
                std::cout << ' ' << attribute->mtext->styleH.ref << ' '
                          << unsigned(attribute->mtext->styleH.rawCode) << ' ';
                EntityGraphCapture::hexName(attribute->mtext->style);
                std::cout << ' ';
                EntityGraphCapture::hexName(attribute->mtext->text);
            }
            std::cout << '\n';
        }
    }
};

// Project only the geometry into a new drawing; source graph identities are
// deliberately not carried into this scoped output control.
template <typename Writer>
struct PolylineProjection final : LC3CompatCheck {
    Writer& output;
    DRW_LWPolyline polyline;
    bool accepted = false;

    PolylineProjection(Writer& writer, const DRW_LWPolyline& source)
        : output(writer) {
        polyline.flags = source.flags;
        polyline.elevation = source.elevation;
        polyline.thickness = source.thickness;
        polyline.width = source.width;
        polyline.extPoint = source.extPoint;
        polyline.vertexnum = source.vertexnum;
        for (const auto& vertex : source.vertlist)
            if (vertex) polyline.addVertex(*vertex);
    }
    void writeEntities() override { accepted = output.writeLWPolyline(&polyline); }
};

DRW::Version projectionVersion(const std::string& name) {
    const std::pair<const char*, DRW::Version> versions[] = {
        {"AC1015", DRW::AC1015}, {"AC1018", DRW::AC1018},
        {"AC1021", DRW::AC1021}, {"AC1024", DRW::AC1024},
        {"AC1027", DRW::AC1027}, {"AC1032", DRW::AC1032}};
    for (const auto& version : versions)
        if (name == version.first)
            return version.second;
    return DRW::UNKNOWNV;
}
}

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--insert-graph") {
        InsertGraphCapture capture;
        dwgR reader(argv[2]);
        return reader.read(&capture, false) ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--polyline-graph") {
        PolylineGraphCapture capture;
        dwgR reader(argv[2]);
        return reader.read(&capture, false) ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--text-graph") {
        TextGraphCapture capture;
        dwgR reader(argv[2]);
        return reader.read(&capture, false) ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--graph") {
        EntityGraphCapture capture;
        dwgR reader(argv[2]);
        return reader.read(&capture, false) ? 0 : 1;
    }
    const bool readDxf = argc == 4 && std::string(argv[1]) == "--read-dxf";
    const bool projectDxf = argc == 6 && std::string(argv[2]) == "--project";
    const bool projectDwg = argc == 5 && std::string(argv[2]) == "--project-dwg";
    const bool project = projectDxf || projectDwg;
    if (argc != 2 && !readDxf && !project)
        return 2;
    std::cout << std::setprecision(17);
    GeometryCapture capture;
    if (readDxf) {
        const auto version = projectionVersion(argv[3]);
        if (version == DRW::UNKNOWNV)
            return 2;
        dxfRW reader(argv[2]);
        return reader.read(&capture, false) && reader.getSourceVersion() == version ? 0 : 1;
    }
    capture.retainPolyline = project;
    dwgR reader(argv[1]);
    const bool ok = reader.read(&capture, false);
    if (!ok)
        std::cerr << "DWG read error=" << int(reader.getError()) << '\n';
    if (!ok || !project)
        return ok ? 0 : 1;
    if (capture.polylineCount != 1u || !capture.polyline)
        return 1;
    const std::string encoding(argv[4]);
    const auto version = projectionVersion(projectDwg ? encoding : argv[5]);
    if (version == DRW::UNKNOWNV)
        return 2;
    if (projectDwg) {
        dwgRW output(argv[3]);
        PolylineProjection<dwgRW> projection(output, *capture.polyline);
        return output.write(&projection, version, true) && projection.accepted ? 0 : 1;
    }
    if (encoding != "ascii" && encoding != "binary")
        return 2;
    dxfRW output(argv[3]);
    PolylineProjection<dxfRW> projection(output, *capture.polyline);
    return output.write(&projection, version, encoding == "binary")
        && projection.accepted ? 0 : 1;
}
