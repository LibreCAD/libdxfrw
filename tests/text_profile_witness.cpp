// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"
#include "libdwgr.h"
#include "geometry_display_profile.h"

#include <iomanip>
#include <vector>

namespace {
using namespace geometry_profile;

DRW_Text makeText(unsigned i) {
    const double n = i + 1u;
    DRW_Text p;
    p.basePoint = {n, 2*n, 0};
    if (i != 0u) p.secPoint = {3*n, 4*n, 0};
    p.height = 1.5*n;
    p.widthscale = i == 0u ? 1 : 0.75*n;
    p.angle = i == 0u ? 0 : 15*n;
    p.oblique = i == 0u ? 0 : 5*n;
    p.textgen = i == 2u ? 2 : 0;
    p.alignH = i == 0u ? DRW_Text::HLeft : (i == 1u ? DRW_Text::HCenter : DRW_Text::HRight);
    p.alignV = i == 0u ? DRW_Text::VBaseLine : (i == 1u ? DRW_Text::VMiddle : DRW_Text::VTop);
    p.text = i == 0u ? "plain" : (i == 1u ? "center" : "right");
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
            auto p = makeText(i);
            accepted = writer.writeText(&p) && accepted;
        }
    }
    Writer& writer;
    bool accepted = true;
};

struct Capture final : LC3CompatCheck, DRW_DxfSparseMaterialRawPolicy, Report {
    bool wantsDxfSparseMaterialRawCapture() const noexcept override { return true; }
    std::vector<DRW_Text> entries;
    void addText(const DRW_Text& p) override { entries.push_back(p); }
    void report() const {
        for (const auto& p : entries) {
            std::cout << "T"; coord(p.basePoint); coord(p.secPoint); coord(p.extPoint);
            std::cout << ' ' << p.height << ' ' << p.widthscale << ' ' << p.angle
                      << ' ' << p.oblique << ' ' << p.textgen << ' ' << int(p.alignH)
                      << ' ' << int(p.alignV) << ' ' << p.text << ' ' << p.style;
            common(p);
        }
    }
};

struct Projection final : LC3CompatCheck {
    Projection(dxfRW& writer, std::vector<DRW_Text>& entries) : writer(writer), entries(entries) {}
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeEntities() override {
        for (auto& p : entries) {
            p.handle = DRW::NoHandle;
            p.parentHandle = DRW::NoHandle;
            accepted = writer.writeText(&p) && accepted;
        }
    }
    dxfRW& writer;
    std::vector<DRW_Text>& entries;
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
