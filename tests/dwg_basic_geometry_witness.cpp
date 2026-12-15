// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"

#include <iomanip>
#include <iostream>

namespace {
struct GeometryCapture final : LC3CompatCheck {
    static void coord(const DRW_Coord& p) {
        std::cout << ' ' << p.x << ' ' << p.y << ' ' << p.z;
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
