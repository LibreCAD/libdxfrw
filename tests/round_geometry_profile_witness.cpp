// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"
#include "libdwgr.h"

#include <array>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {
constexpr std::array<DRW::Version, 6> versions{{DRW::AC1015, DRW::AC1018,
    DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}};
constexpr std::array<const char*, 6> names{{"AC1015", "AC1018", "AC1021",
    "AC1024", "AC1027", "AC1032"}};

DRW::Version versionFor(const std::string& name) {
    for (std::size_t i = 0; i < names.size(); ++i)
        if (name == names[i]) return versions[i];
    return DRW::UNKNOWNV;
}

void style(DRW_Entity& p, unsigned i) {
    p.color = i == 0u ? 256 : (i == 1u ? 1 : 42);
    p.lWeight = DRW_LW_Conv::dxfInt2lineWidth(i == 0u ? -1 : (i == 1u ? 25 : 50));
    p.ltypeScale = i == 0u ? 1 : (i == 1u ? 2.5 : 0.5);
    p.visible = i != 1u;
    p.lineType = i == 0u ? "BYLAYER" : (i == 1u ? "BYBLOCK" : "CONTINUOUS");
}

template<class Writer>
struct Source final : LC3CompatCheck {
    explicit Source(Writer& writer) : writer(writer) {}
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeEntities() override {
        for (unsigned i = 0; i < 3u; ++i) {
            const double n = i + 1u;
            DRW_Point p;
            p.basePoint = {n, 2*n, 3*n};
            p.thickness = i == 0u ? 0 : 0.5*n;
            p.extPoint = i == 1u ? DRW_Coord(1, 0, 0) : DRW_Coord(0, 0, 1);
            p.xAxisAngle = i == 0u ? 0 : 0.375*n;
            style(p, i);
            accepted = writer.writePoint(&p) && accepted;
        }
        for (unsigned i = 0; i < 3u; ++i) {
            const double n = i + 1u;
            DRW_Circle p;
            p.basePoint = {n, 2*n, 3*n};
            p.radious = 2.5*n;
            p.thickness = i == 0u ? 0 : 0.5*n;
            p.extPoint = {0, 0, 1};
            style(p, i);
            accepted = writer.writeCircle(&p) && accepted;
        }
        for (unsigned i = 0; i < 3u; ++i) {
            const double n = i + 1u;
            DRW_Arc p;
            p.basePoint = {n, 2*n, 3*n};
            p.radious = 3.5*n;
            p.thickness = i == 0u ? 0 : 0.5*n;
            p.extPoint = {0, 0, 1};
            p.staangle = i == 0u ? 0 : 0.375*n;
            p.endangle = 0.75*n;
            style(p, i);
            accepted = writer.writeArc(&p) && accepted;
        }
    }
    Writer& writer;
    bool accepted = true;
};

struct Capture : LC3CompatCheck, DRW_DxfSparseMaterialRawPolicy {
    bool wantsDxfSparseMaterialRawCapture() const noexcept override { return true; }
    std::vector<DRW_Point> points;
    std::vector<DRW_Circle> circles;
    std::vector<DRW_Arc> arcs;
    void addPoint(const DRW_Point& p) override { points.push_back(p); }
    void addCircle(const DRW_Circle& p) override { circles.push_back(p); }
    void addArc(const DRW_Arc& p) override { arcs.push_back(p); }
    bool complete() const { return points.size() == 3 && circles.size() == 3 && arcs.size() == 3; }
    static void coord(const DRW_Coord& p) {
        std::cout << ' ' << p.x << ' ' << p.y << ' ' << p.z;
    }
    static void common(const DRW_Entity& p) {
        std::cout << ' ' << p.color << ' ' << DRW_LW_Conv::lineWidth2dxfInt(p.lWeight)
            << ' ' << p.ltypeScale << ' ' << int(p.visible) << ' ' << p.lineType
            << ' ' << p.layer << '\n';
    }
    void report() const {
        for (const auto& p : points) {
            std::cout << "P"; coord(p.basePoint); std::cout << ' ' << p.thickness;
            coord(p.extPoint); std::cout << ' ' << p.xAxisAngle; common(p);
        }
        for (const auto& p : circles) {
            std::cout << "C"; coord(p.basePoint); std::cout << ' ' << p.radious
                << ' ' << p.thickness; coord(p.extPoint); common(p);
        }
        for (const auto& p : arcs) {
            std::cout << "A"; coord(p.basePoint); std::cout << ' ' << p.radious
                << ' ' << p.thickness; coord(p.extPoint);
            std::cout << ' ' << p.staangle << ' ' << p.endangle; common(p);
        }
    }
};

struct Projection final : Capture {
    explicit Projection(dxfRW& writer) : writer(writer) {}
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeEntities() override {
        const auto write = [&](auto& entries, auto method) {
            for (auto& p : entries) {
                p.handle = DRW::NoHandle;
                p.parentHandle = DRW::NoHandle;
                accepted = (writer.*method)(&p) && accepted;
            }
        };
        write(points, &dxfRW::writePoint);
        write(circles, &dxfRW::writeCircle);
        write(arcs, &dxfRW::writeArc);
    }
    dxfRW& writer;
    bool accepted = true;
};
}

int main(int argc, char** argv) {
    std::cout << std::setprecision(17);
    if (argc == 3 && std::string(argv[1]) == "--write-dwg") {
        for (std::size_t i = 0; i < names.size(); ++i) {
            const auto path = std::string(argv[2]) + "/" + names[i] + ".dwg";
            dwgRW writer(path.c_str());
            Source<dwgRW> source(writer);
            if (!writer.write(&source, versions[i], true) || !source.accepted) return 1;
        }
        return 0;
    }
    if (argc == 3 && (std::string(argv[1]) == "--read-dwg"
                      || std::string(argv[1]) == "--read-dxf")) {
        Capture capture;
        bool ok;
        if (std::string(argv[1]) == "--read-dwg") {
            dwgRW reader(argv[2]);
            ok = reader.read(&capture, false);
        } else {
            dxfRW reader(argv[2]);
            ok = reader.read(&capture, false);
        }
        capture.report();
        return ok && capture.complete() ? 0 : 1;
    }
    if (argc == 6 && std::string(argv[1]) == "--project-dxf") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        dxfRW input(argv[3]), output(argv[4]);
        Projection projection(output);
        if (!input.read(&projection, false) || !projection.complete()) return 1;
        return output.write(&projection, version, std::string(argv[5]) == "binary")
            && projection.accepted ? 0 : 1;
    }
    return 2;
}
