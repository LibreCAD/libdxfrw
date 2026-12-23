// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"
#include "libdwgr.h"
#include "geometry_display_profile.h"

#include <iomanip>
#include <vector>

namespace {
using namespace geometry_profile;

template<class Writer>
struct Source final : LC3CompatCheck {
    explicit Source(Writer& writer) : writer(writer) {}
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeEntities() override {
        for (unsigned i = 0; i < 3u; ++i) {
            const double n = i + 1u;
            DRW_Ellipse p;
            p.basePoint = {n, 2*n, 3*n};
            p.secPoint = {2*n, 0, 0};
            p.extPoint = {0, 0, 1};
            p.ratio = 0.25*n;
            p.staparam = i == 0u ? 0 : 0.375*n;
            p.endparam = i == 0u ? 6.283185307179586 : 0.75*n;
            style(p, i);
            accepted = writer.writeEllipse(&p) && accepted;
        }
        for (unsigned i = 0; i < 3u; ++i) {
            const double n = i + 1u;
            DRW_Ray p;
            p.basePoint = {n, 2*n, 3*n};
            p.secPoint = {0, 1, 0};
            style(p, i);
            accepted = writer.writeRay(&p) && accepted;
        }
        for (unsigned i = 0; i < 3u; ++i) {
            const double n = i + 1u;
            DRW_Xline p;
            p.basePoint = {n, 2*n, 3*n};
            p.secPoint = {1, 0, 0};
            style(p, i);
            accepted = writer.writeXline(&p) && accepted;
        }
        for (unsigned i = 0; i < 3u; ++i) {
            const double n = i + 1u;
            DRW_Solid p;
            p.basePoint = {n, 2*n, 3*n};
            p.secPoint = {4*n, 2*n, 3*n};
            p.thirdPoint = {n, 5*n, 3*n};
            p.fourPoint = {4*n, 5*n, 3*n};
            p.thickness = i == 0u ? 0 : 0.5*n;
            p.extPoint = {0, 0, 1};
            style(p, i);
            accepted = writer.writeSolid(&p) && accepted;
        }
        for (unsigned i = 0; i < 3u; ++i) {
            const double n = i + 1u;
            DRW_3Dface p;
            p.basePoint = {n, 2*n, 3*n};
            p.secPoint = {4*n, 2*n, 3*n};
            p.thirdPoint = {n, 5*n, 3*n};
            p.fourPoint = {4*n, 5*n, 3*n};
            p.invisibleflag = i == 0u ? 0 : (i == 1u ? 5 : 10);
            style(p, i);
            accepted = writer.write3dface(&p) && accepted;
        }
        for (unsigned i = 0; i < 3u; ++i) {
            const double n = i + 1u;
            DRW_Trace p;
            p.basePoint = {n, 2*n, 3*n};
            p.secPoint = {4*n, 2*n, 3*n};
            p.thirdPoint = {n, 5*n, 3*n};
            p.fourPoint = {4*n, 5*n, 3*n};
            p.thickness = i == 0u ? 0 : 0.5*n;
            p.extPoint = {0, 0, 1};
            style(p, i);
            accepted = writer.writeTrace(&p) && accepted;
        }
    }
    Writer& writer;
    bool accepted = true;
};

struct Capture : LC3CompatCheck, DRW_DxfSparseMaterialRawPolicy, Report {
    bool wantsDxfSparseMaterialRawCapture() const noexcept override { return true; }
    std::vector<DRW_Ellipse> ellipses;
    std::vector<DRW_Ray> rays;
    std::vector<DRW_Xline> xlines;
    std::vector<DRW_Solid> solids;
    std::vector<DRW_3Dface> faces;
    std::vector<DRW_Trace> traces;
    void addEllipse(const DRW_Ellipse& p) override { ellipses.push_back(p); }
    void addRay(const DRW_Ray& p) override { rays.push_back(p); }
    void addXline(const DRW_Xline& p) override { xlines.push_back(p); }
    void addSolid(const DRW_Solid& p) override { solids.push_back(p); }
    void add3dFace(const DRW_3Dface& p) override { faces.push_back(p); }
    void addTrace(const DRW_Trace& p) override { traces.push_back(p); }
    bool complete() const {
        return ellipses.size() == 3 && rays.size() == 3 && xlines.size() == 3
            && solids.size() == 3 && faces.size() == 3 && traces.size() == 3;
    }
    void report() const {
        for (const auto& p : ellipses) {
            std::cout << "E"; coord(p.basePoint); coord(p.secPoint); coord(p.extPoint);
            std::cout << ' ' << p.ratio << ' ' << p.staparam << ' ' << p.endparam; common(p);
        }
        for (const auto& p : rays) {
            std::cout << "R"; coord(p.basePoint); coord(p.secPoint); common(p);
        }
        for (const auto& p : xlines) {
            std::cout << "X"; coord(p.basePoint); coord(p.secPoint); common(p);
        }
        for (const auto& p : solids) {
            std::cout << "S"; coord(p.basePoint); coord(p.secPoint); coord(p.thirdPoint);
            coord(p.fourPoint); std::cout << ' ' << p.thickness; coord(p.extPoint); common(p);
        }
        for (const auto& p : faces) {
            std::cout << "F"; coord(p.basePoint); coord(p.secPoint); coord(p.thirdPoint);
            coord(p.fourPoint); std::cout << ' ' << int(p.edgeFlags()); common(p);
        }
        for (const auto& p : traces) {
            std::cout << "T"; coord(p.basePoint); coord(p.secPoint); coord(p.thirdPoint);
            coord(p.fourPoint); std::cout << ' ' << p.thickness; coord(p.extPoint); common(p);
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
        write(ellipses, &dxfRW::writeEllipse);
        write(rays, &dxfRW::writeRay);
        write(xlines, &dxfRW::writeXline);
        write(solids, &dxfRW::writeSolid);
        write(faces, &dxfRW::write3dface);
        write(traces, &dxfRW::writeTrace);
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
