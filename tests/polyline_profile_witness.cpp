// SPDX-License-Identifier: GPL-2.0-or-later
#include "geometry_display_profile.h"
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "libdxfrw.h"
#include <iomanip>
#include <vector>
namespace {
using namespace geometry_profile;

DRW_Polyline makePolyline(unsigned i) {
    DRW_Polyline p;
    p.flags = i == 0 ? 0 : i == 1 ? 1 : 9;
    p.basePoint.z = i == 1 ? 2.5 : 0;
    p.thickness = i == 1 ? 0.75 : 0;
    p.defstawidth = i == 1 ? 0.5 : 0;
    p.defendwidth = i == 1 ? 0.75 : 0;
    if (i == 1)
        p.extPoint = {0, 1, 0};
    style(p, i);
    for (unsigned j = 0; j < 4; ++j) {
        auto v = std::make_shared<DRW_Vertex>();
        v->basePoint = {double(i * 10 + j * 2 + 1), double(i * 3 + j * j + 2),
                        i == 2 ? double(j + 1) : 0};
        v->flags = i == 2 ? 32 : 0;
        if (i == 1) {
            v->stawidth = j == 0 ? 0 : 0.25 * j;
            v->endwidth = j == 3 ? 0 : 0.5 * (j + 1);
            v->bulge = j == 1 ? 0.5 : j == 2 ? -0.25 : 0;
        }
        p.vertlist.push_back(v);
    }
    return p;
}
template <class Writer> struct Source final : LC3CompatCheck {
    Writer &writer;
    bool accepted = true;
    explicit Source(Writer &w) : writer(w) {}
    void writeHeader(DRW_Header &h) override { h.vars.clear(); }
    void writeEntities() override {
        for (unsigned i = 0; i < 3; ++i) {
            auto p = makePolyline(i);
            accepted = writer.writePolyline(&p) && accepted;
        }
    }
};
struct Capture final : LC3CompatCheck, DRW_DxfSparseMaterialRawPolicy, Report {
    bool wantsDxfSparseMaterialRawCapture() const noexcept override { return true; }
    std::vector<DRW_Polyline> entries;
    void addPolyline(const DRW_Polyline &p) override { entries.push_back(p); }
    void report() const {
        for (const auto &p : entries) {
            std::cout << "P " << p.flags << ' ' << p.basePoint.z << ' ' << p.thickness << ' '
                      << p.defstawidth << ' ' << p.defendwidth;
            coord(p.extPoint);
            std::cout << ' ' << p.vertlist.size();
            common(p);
            for (const auto &v : p.vertlist) {
                if (!v) {
                    std::cout << "invalid\n";
                    continue;
                }
                std::cout << "V " << v->flags;
                coord(v->basePoint);
                std::cout << ' ' << v->stawidth << ' ' << v->endwidth << ' ' << v->bulge << '\n';
            }
        }
    }
};
struct Projection final : LC3CompatCheck {
    dxfRW &writer;
    std::vector<DRW_Polyline> &entries;
    bool accepted = true;
    Projection(dxfRW &w, std::vector<DRW_Polyline> &e) : writer(w), entries(e) {}
    void writeHeader(DRW_Header &h) override { h.vars.clear(); }
    void writeEntities() override {
        for (auto &p : entries) {
            p.handle = DRW::NoHandle;
            p.parentHandle = DRW::NoHandle;
            for (auto &v : p.vertlist) {
                v->handle = DRW::NoHandle;
                v->parentHandle = DRW::NoHandle;
            }
            p.setDwgSeqEndHandle(0);
            accepted = writer.writePolyline(&p) && accepted;
        }
    }
};
} // namespace

int main(int argc, char **argv) {
    std::cout << std::setprecision(17);
    if (argc == 3 && std::string(argv[1]) == "--write-dwg") {
        for (std::size_t i = 0; i < versions.size(); ++i) {
            auto path = std::string(argv[2]) + "/" + names[i] + ".dwg";
            dwgRW writer(path.c_str());
            Source<dwgRW> source(writer);
            if (!writer.write(&source, versions[i], true) || !source.accepted)
                return 1;
        }
        return 0;
    }
    if (argc == 3 &&
        (std::string(argv[1]) == "--read-dwg" || std::string(argv[1]) == "--read-dxf")) {
        Capture capture;
        bool ok;
        if (std::string(argv[1]) == "--read-dwg") {
            dwgR reader(argv[2]);
            ok = reader.read(&capture, false);
        } else {
            dxfRW reader(argv[2]);
            ok = reader.read(&capture, false);
        }
        capture.report();
        return ok && capture.entries.size() == 3 ? 0 : 1;
    }
    if (argc == 6 && std::string(argv[1]) == "--project-dxf") {
        auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV)
            return 2;
        Capture capture;
        dxfRW input(argv[3]), output(argv[4]);
        if (!input.read(&capture, false) || capture.entries.size() != 3)
            return 1;
        Projection projection(output, capture.entries);
        return output.write(&projection, version, std::string(argv[5]) == "binary") &&
                       projection.accepted
                   ? 0
                   : 1;
    }
    return 2;
}
