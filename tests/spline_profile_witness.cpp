// SPDX-License-Identifier: GPL-2.0-or-later
#include "geometry_display_profile.h"
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "libdxfrw.h"
#include <iomanip>
#include <vector>
namespace {
using namespace geometry_profile;
DRW_Spline makeSpline(unsigned i) {
    DRW_Spline s;
    s.degree = 3;
    s.flags = i == 0 ? 8 : i == 1 ? 12 : 0;
    if (i < 2)
        s.tolknot = 0.0002;
    if (i < 2)
        s.tolcontrol = 0.0003;
    if (i == 2)
        s.tolfit = 0.0004;
    if (i < 2) {
        s.knotslist = {0, 0, 0, 0, 1, 1, 1, 1};
        for (unsigned j = 0; j < 4; ++j)
            s.controllist.push_back(
                std::make_shared<DRW_Coord>(double(i * 10 + j * 2), double(j * j + 1), 0));
        if (i == 1)
            s.weightlist = {1, 0.75, 2, 1};
    } else {
        s.tgStart = {1, 2, 3};
        s.tgEnd = {2, 3, 4};
        for (unsigned j = 0; j < 4; ++j)
            s.fitlist.push_back(
                std::make_shared<DRW_Coord>(double(i * 10 + j * 2), double(j * j + 1), double(j)));
    }
    s.nknots = static_cast<int>(s.knotslist.size());
    s.ncontrol = static_cast<int>(s.controllist.size());
    s.nfit = static_cast<int>(s.fitlist.size());
    style(s, i);
    return s;
}
template <class Writer> struct Source final : LC3CompatCheck {
    Writer &writer;
    bool accepted = true;
    explicit Source(Writer &w) : writer(w) {}
    void writeHeader(DRW_Header &h) override { h.vars.clear(); }
    void writeEntities() override {
        for (unsigned i = 0; i < 3; ++i) {
            auto s = makeSpline(i);
            accepted = writer.writeSpline(&s) && accepted;
        }
    }
};
struct Capture final : LC3CompatCheck, DRW_DxfSparseMaterialRawPolicy, Report {
    bool wantsDxfSparseMaterialRawCapture() const noexcept override { return true; }
    std::vector<DRW_Spline> entries;
    void addSpline(const DRW_Spline *s) override {
        if (s)
            entries.push_back(*s);
    }
    void report() const {
        for (const auto &s : entries) {
            std::cout << "S " << s.flags << ' ' << s.degree << ' ' << s.m_scenario << ' '
                      << s.tolknot << ' ' << s.tolcontrol << ' ' << s.tolfit;
            coord(s.normalVec);
            coord(s.tgStart);
            coord(s.tgEnd);
            std::cout << ' ' << s.knotslist.size() << ' ' << s.weightlist.size() << ' '
                      << s.controllist.size() << ' ' << s.fitlist.size();
            common(s);
            std::cout << "K";
            for (auto k : s.knotslist)
                std::cout << ' ' << k;
            std::cout << '\n';
            std::cout << "W";
            for (auto w : s.weightlist)
                std::cout << ' ' << w;
            std::cout << '\n';
            for (auto p : s.controllist) {
                std::cout << "C";
                coord(*p);
                std::cout << '\n';
            }
            for (auto p : s.fitlist) {
                std::cout << "F";
                coord(*p);
                std::cout << '\n';
            }
        }
    }
};
struct Projection final : LC3CompatCheck {
    dxfRW &writer;
    std::vector<DRW_Spline> &entries;
    bool accepted = true;
    Projection(dxfRW &w, std::vector<DRW_Spline> &e) : writer(w), entries(e) {}
    void writeHeader(DRW_Header &h) override { h.vars.clear(); }
    void writeEntities() override {
        for (auto &s : entries) {
            s.handle = DRW::NoHandle;
            s.parentHandle = DRW::NoHandle;
            accepted = writer.writeSpline(&s) && accepted;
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
