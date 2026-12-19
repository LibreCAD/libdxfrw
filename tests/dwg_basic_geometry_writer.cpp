// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"

#include <iostream>
#include <string>

namespace {
struct GeometrySource : LC3CompatCheck {
    explicit GeometrySource(dwgRW& output) : writer(output) {}

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }

    void writeEntities() override {
        std::uint32_t nextHandle = 0x100u;
        const auto assign = [&](DRW_Entity& entity) {
            if (explicitLegacy) {
                entity.handle = nextHandle;
                nextHandle += 0x100u;
            }
        };
        for (bool defaults : {false, true}) {
            DRW_Line line;
            line.basePoint = defaults ? DRW_Coord{-1, -2, 0} : DRW_Coord{1, 2, 3};
            line.secPoint = defaults ? DRW_Coord{3, 4, 0} : DRW_Coord{4, 5, 6};
            line.thickness = defaults ? 0 : 0.5;
            line.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{0, 1, 0};

            DRW_Point point;
            point.basePoint = defaults ? DRW_Coord{-11, -12, 0} : DRW_Coord{11, 12, 13};
            point.thickness = defaults ? 0 : 0.75;
            point.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{1, 0, 0};
            point.xAxisAngle = defaults ? 0 : 0.375;

            DRW_Circle circle;
            circle.basePoint = defaults ? DRW_Coord{-21, -22, 0} : DRW_Coord{21, 22, 23};
            circle.radious = defaults ? 2.5 : 4.5;
            circle.thickness = defaults ? 0 : 1.25;
            circle.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{0, 1, 0};

            DRW_Arc arc;
            arc.basePoint = defaults ? DRW_Coord{-31, -32, 0} : DRW_Coord{31, 32, 33};
            arc.radious = defaults ? 3.5 : 5.5;
            arc.thickness = defaults ? 0 : 1.5;
            arc.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{1, 0, 0};
            arc.staangle = defaults ? 0 : 0.375;
            arc.endangle = defaults ? 1.25 : 2.25;

            DRW_Ellipse ellipse;
            ellipse.basePoint = defaults ? DRW_Coord{-1, -2, 0} : DRW_Coord{1, 2, 3};
            ellipse.secPoint = defaults ? DRW_Coord{4, 0, 0} : DRW_Coord{2, 0, 0};
            ellipse.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{0, 1, 0};
            ellipse.ratio = defaults ? 0.5 : 0.25;
            ellipse.staparam = defaults ? 0 : 0.375;
            ellipse.endparam = defaults ? 6.283185307179586 : 2.25;
            DRW_Ray ray;
            DRW_Xline xline;
            ray.basePoint = xline.basePoint = defaults ? DRW_Coord{-2, -3, 0} : DRW_Coord{4, 5, 6};
            ray.secPoint = xline.secPoint = defaults ? DRW_Coord{0, 1, 0} : DRW_Coord{1, 2, 3};
            DRW_Solid solid;
            solid.basePoint = defaults ? DRW_Coord{-1, -2, 0} : DRW_Coord{1, 2, 3};
            solid.secPoint = defaults ? DRW_Coord{-3, -4, 0} : DRW_Coord{4, 2, 3};
            solid.thirdPoint = defaults ? DRW_Coord{-5, -6, 0} : DRW_Coord{1, 5, 3};
            solid.fourPoint = defaults ? DRW_Coord{-7, -8, 0} : DRW_Coord{4, 5, 3};
            solid.thickness = defaults ? 0 : 0.5;
            solid.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{0, 1, 0};
            DRW_3Dface face;
            face.basePoint = solid.basePoint;
            face.secPoint = solid.secPoint;
            face.thirdPoint = solid.thirdPoint;
            face.fourPoint = solid.fourPoint;
            face.invisibleflag = defaults ? 0 : 5;
            assign(ellipse);
            assign(ray);
            assign(xline);
            assign(solid);
            assign(face);
            assign(line);
            assign(point);
            assign(circle);
            assign(arc);
            ok = writer.writeEllipse(&ellipse) && writer.writeRay(&ray)
                && writer.writeXline(&xline) && writer.writeSolid(&solid)
                && writer.write3dface(&face) && ok;
            ok = writer.writeLine(&line) && writer.writePoint(&point)
                && writer.writeCircle(&circle) && writer.writeArc(&arc) && ok;
        }
    }

    dwgRW& writer;
    bool ok = true;
    bool explicitLegacy = false;
};

// The explicit R2000 chain fixes both boundary links before each frame is
// emitted. Use nonconsecutive handles to exercise the actual link roles.
struct LegacyGeometrySource final : GeometrySource, DRW_DwgLegacyModelChainProvider {
    explicit LegacyGeometrySource(dwgRW& output) : GeometrySource(output) {
        explicitLegacy = true;
    }

    std::vector<DRW_DwgLegacyModelChainEntry> dwgLegacyModelChain() const override {
        const DRW::ETYPE types[] = {DRW::ELLIPSE, DRW::RAY, DRW::XLINE, DRW::SOLID,
            DRW::E3DFACE, DRW::LINE, DRW::POINT, DRW::CIRCLE, DRW::ARC};
        std::vector<DRW_DwgLegacyModelChainEntry> plan;
        std::uint32_t handle = 0x100u;
        for (int repeat = 0; repeat < 2; ++repeat) {
            for (auto type : types) {
                plan.push_back({handle, type});
                handle += 0x100u;
            }
        }
        return plan;
    }
};
}

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[2]) == "--legacy-chain") {
        const auto path = std::string(argv[1]) + "/AC1015.dwg";
        dwgRW writer(path.c_str());
        LegacyGeometrySource source(writer);
        return writer.write(&source, DRW::AC1015, true) && source.ok ? 0 : 1;
    }
    if (argc != 2)
        return 2;
    const DRW::Version versions[] = {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                    DRW::AC1024, DRW::AC1027, DRW::AC1032};
    const char* names[] = {"AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"};
    for (unsigned i = 0; i < 6; ++i) {
        const auto path = std::string(argv[1]) + "/" + names[i] + ".dwg";
        dwgRW writer(path.c_str());
        GeometrySource source(writer);
        if (!writer.write(&source, versions[i], true) || !source.ok) {
            std::cerr << "DWG write failed: " << names[i] << '\n';
            return 1;
        }
    }
}
