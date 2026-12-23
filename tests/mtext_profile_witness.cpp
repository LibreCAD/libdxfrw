// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"
#include "libdwgr.h"
#include "geometry_display_profile.h"

#include <iomanip>
#include <vector>

namespace {
using namespace geometry_profile;

DRW_MText makeMText(unsigned i) {
    const double n = i + 1u;
    DRW_MText p;
    p.basePoint = {n, 2*n, 0};
    p.secPoint = {0, 0, 0};
    p.extPoint = {0, 0, 1};
    p.height = 1.5*n;
    p.widthscale = 2.5*n;
    p.angle = i == 0u ? 0 : 15*n;
    p.textgen = i == 0u ? 1 : (i == 1u ? 5 : 9);
    p.alignH = static_cast<DRW_Text::HAlign>(i == 0u ? 1 : (i == 1u ? 3 : 5));
    p.interlin = i == 0u ? 1 : 1.25;
    p.linespacingStyle = i == 0u ? 1 : 2;
    p.text = i == 0u ? "plain" : (i == 1u ? "first\\Psecond" : "last\\Pline");
    p.style = "STANDARD";
    style(p, i);
    return p;
}

template<class Writer>
struct Source final : LC3CompatCheck {
    explicit Source(Writer& writer) : writer(writer) {}
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeEntities() override {
        for (unsigned i = 0; i < 3u; ++i) {
            auto p = makeMText(i);
            accepted = writer.writeMText(&p) && accepted;
        }
    }
    Writer& writer;
    bool accepted = true;
};

struct Capture final : LC3CompatCheck, DRW_DxfSparseMaterialRawPolicy, Report {
    bool wantsDxfSparseMaterialRawCapture() const noexcept override { return true; }
    std::vector<DRW_MText> entries;
    void addMText(const DRW_MText& p) override { entries.push_back(p); }
    void report() const {
        for (const auto& p : entries) {
            std::cout << "M"; coord(p.basePoint); coord(p.extPoint);
            std::cout << ' ' << p.height << ' ' << p.widthscale << ' ' << p.angle
                      << ' ' << p.textgen << ' ' << int(p.alignH) << ' ' << p.interlin << ' ' << p.linespacingStyle
                      << ' ' << p.text << ' ' << p.style;
            common(p);
        }
    }
};

struct Projection final : LC3CompatCheck {
    Projection(dxfRW& writer, std::vector<DRW_MText>& entries) : writer(writer), entries(entries) {}
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeEntities() override {
        for (auto& p : entries) {
            p.handle = DRW::NoHandle;
            p.parentHandle = DRW::NoHandle;
            accepted = writer.writeMText(&p) && accepted;
        }
    }
    dxfRW& writer;
    std::vector<DRW_MText>& entries;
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
    if (argc == 3 && (std::string(argv[1]) == "--read-dwg" || std::string(argv[1]) == "--read-dxf")) {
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
        return ok && capture.entries.size() == 3 ? 0 : 1;
    }
    if (argc == 6 && std::string(argv[1]) == "--project-dxf") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        Capture capture;
        dxfRW input(argv[3]), output(argv[4]);
        if (!input.read(&capture, false) || capture.entries.size() != 3) return 1;
        Projection projection(output, capture.entries);
        return output.write(&projection, version, std::string(argv[5]) == "binary")
            && projection.accepted ? 0 : 1;
    }
    return 2;
}
