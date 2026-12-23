// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"

#include <iomanip>
#include <iostream>
#include <string>

namespace {
DRW::Version version(const std::string& name) {
    if (name == "AC1015") return DRW::AC1015;
    if (name == "AC1018") return DRW::AC1018;
    if (name == "AC1021") return DRW::AC1021;
    if (name == "AC1024") return DRW::AC1024;
    if (name == "AC1027") return DRW::AC1027;
    if (name == "AC1032") return DRW::AC1032;
    return DRW::UNKNOWNV;
}

template<class T> void common(T& v) {
    v.ucsOrigin = {7, 8, 9};
    v.ucsXAxis = {1, 0, 0};
    v.ucsYAxis = {0, 1, 0};
    v.ucsElevation = 2.5;
    v.ucsOrthoType = 3;
    v.viewMode = 5;
}
struct Source final : LC3CompatCheck {
    explicit Source(dxfRW& out, bool linked) : out(out), linked(linked) {}
    dxfRW& out;
    bool linked;
    bool ok = true;
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeViews() override {
        DRW_View v;
        common(v);
        v.name = "PROFILE_VIEW";
        v.handle = 0xE1;
        v.size = {20, 10, 0};
        v.center = {1, 2, 0};
        v.viewDirectionFromTarget = {0, 0, 1};
        v.targetPoint = {3, 4, 5};
        v.lensLen = 50;
        v.frontClippingPlaneOffset = 0.25;
        v.backClippingPlaneOffset = 100;
        v.twistAngle = 30;
        v.hasUCS = true;
        if (linked) {
            v.namedUCS_ID = 0xE3;
            v.baseUCS_ID = 0xE4;
        }
        ok = out.writeView(&v) && ok;
    }
    void writeUCSs() override {
        if (!linked) return;
        DRW_UCS named, base;
        named.name = "NAMED_UCS";
        named.handle = 0xE3;
        named.xAxisDirection = {1, 0, 0};
        named.yAxisDirection = {0, 1, 0};
        base.name = "BASE_UCS";
        base.handle = 0xE4;
        base.xAxisDirection = {1, 0, 0};
        base.yAxisDirection = {0, 1, 0};
        ok = out.writeUCS(&named) && ok;
        ok = out.writeUCS(&base) && ok;
    }
    void writeVports() override {
        DRW_Vport v;
        common(v);
        v.name = "*ACTIVE";
        v.handle = 0xE2;
        v.center = {1, 2, 0};
        v.viewDir = {0, 0, 1};
        v.viewTarget = {3, 4, 5};
        v.height = 10;
        v.ratio = 2;
        v.lensHeight = 50;
        v.frontClip = 0.25;
        v.backClip = 100;
        v.twistAngle = 30;
        v.ucsPerVP = true;
        if (linked) {
            v.namedUcsHandle = 0xE3;
            v.baseUcsHandle = 0xE4;
        }
        ok = out.writeVport(&v) && ok;
    }
    bool finalizeDxfWrite() override { return ok; }
};

void point(const DRW_Coord& p) {
    std::cout << '\t' << p.x << '\t' << p.y << '\t' << p.z;
}
template<class T> void ucs(const T& v) {
    std::cout << '\t' << v.ucsOrthoType << '\t' << v.ucsElevation;
    point(v.ucsOrigin);
    point(v.ucsXAxis);
    point(v.ucsYAxis);
}
struct Capture final : LC3CompatCheck {
    unsigned count = 0;
    void addView(const DRW_View& v) override {
        if (v.name != "PROFILE_VIEW") return;
        ++count;
        std::cout << "VIEW\t" << v.name << '\t' << v.handle << '\t' << v.parentHandle
                  << '\t' << v.size.x << '\t' << v.size.y;
        point(v.center);
        point(v.viewDirectionFromTarget);
        point(v.targetPoint);
        std::cout << '\t' << v.lensLen << '\t' << v.frontClippingPlaneOffset
                  << '\t' << v.backClippingPlaneOffset << '\t' << v.twistAngle
                  << '\t' << v.viewMode << '\t' << v.hasUCS;
        ucs(v);
        std::cout << '\n';
    }
    void addVport(const DRW_Vport& v) override {
        if (v.name != "*ACTIVE") return;
        ++count;
        std::cout << "VPORT\t" << v.name << '\t' << v.handle << '\t' << v.parentHandle
                  << '\t' << v.height * v.ratio << '\t' << v.height;
        point(v.center);
        point(v.viewDir);
        point(v.viewTarget);
        std::cout << '\t' << v.lensHeight << '\t' << v.frontClip << '\t' << v.backClip
                  << '\t' << v.twistAngle << '\t' << v.viewMode << '\t' << v.ucsPerVP;
        ucs(v);
        std::cout << '\n';
    }
};
struct GraphCapture final : LC3CompatCheck {
    unsigned count = 0;
    void addView(const DRW_View& v) override {
        if (v.name != "PROFILE_VIEW") return;
        ++count;
        std::cout << "VIEW " << v.handle << ' ' << v.parentHandle << ' '
                  << v.namedUCS_ID << ' ' << v.baseUCS_ID << '\n';
    }
    void addVport(const DRW_Vport& v) override {
        if (v.name != "*ACTIVE") return;
        ++count;
        std::cout << "VPORT " << v.handle << ' ' << v.parentHandle << ' '
                  << v.namedUcsHandle << ' ' << v.baseUcsHandle << '\n';
    }
    void addUCS(const DRW_UCS& v) override {
        if (v.name != "NAMED_UCS" && v.name != "BASE_UCS") return;
        ++count;
        std::cout << v.name << ' ' << v.handle << ' ' << v.parentHandle << '\n';
    }
};
}

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--graph") {
        GraphCapture capture;
        dxfRW input(argv[2]);
        return input.read(&capture, false) && capture.count == 4 ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--read") {
        Capture capture;
        dxfRW input(argv[2]);
        std::cout << std::setprecision(17);
        return input.read(&capture, false) && capture.count == 2 ? 0 : 1;
    }
    if (argc != 5 || (std::string(argv[1]) != "--write"
                      && std::string(argv[1]) != "--write-linked")) return 2;
    const auto v = version(argv[3]);
    if (v == DRW::UNKNOWNV) return 2;
    dxfRW output(argv[2]);
    Source source(output, std::string(argv[1]) == "--write-linked");
    return output.write(&source, v, std::string(argv[4]) == "binary") && source.ok ? 0 : 1;
}
