// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"

#include <iomanip>
#include <iostream>

namespace {
struct GeometryCapture final : LC3CompatCheck {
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
}

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    std::cout << std::setprecision(17);
    GeometryCapture capture;
    dwgR reader(argv[1]);
    const bool ok = reader.read(&capture, false);
    if (!ok)
        std::cerr << "DWG read error=" << int(reader.getError()) << '\n';
    return ok ? 0 : 1;
}
