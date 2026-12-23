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

DRW_Line line(unsigned i) {
    DRW_Line p;
    const double n = static_cast<double>(i + 1u);
    p.basePoint = {n, 2*n, 3*n};
    p.secPoint = {4*n, 5*n, 6*n};
    p.thickness = i == 0u ? 0 : 0.5*n;
    p.extPoint = i == 1u ? DRW_Coord(0, 1, 0) : DRW_Coord(0, 0, 1);
    p.color = i == 0u ? 256 : (i == 1u ? 1 : 42);
    p.lWeight = DRW_LW_Conv::dxfInt2lineWidth(i == 0u ? -1 : (i == 1u ? 25 : 50));
    p.ltypeScale = i == 0u ? 1 : (i == 1u ? 2.5 : 0.5);
    p.visible = i != 1u;
    p.lineType = i == 0u ? "BYLAYER" : (i == 1u ? "BYBLOCK" : "CONTINUOUS");
    return p;
}

template<class Writer>
struct Source final : LC3CompatCheck {
    explicit Source(Writer& writer) : writer(writer) {}
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeEntities() override {
        for (unsigned i = 0; i < 3u; ++i) {
            auto p = line(i);
            accepted = writer.writeLine(&p) && accepted;
        }
    }
    Writer& writer;
    bool accepted = true;
};

struct Capture final : LC3CompatCheck, DRW_DxfSparseMaterialRawPolicy {
    bool wantsDxfSparseMaterialRawCapture() const noexcept override { return true; }
    std::vector<DRW_Line> lines;
    void addLine(const DRW_Line& p) override { lines.push_back(p); }
    void report() const {
        for (const auto& p : lines) {
            std::cout << "L " << p.basePoint.x << ' ' << p.basePoint.y << ' ' << p.basePoint.z
                << ' ' << p.secPoint.x << ' ' << p.secPoint.y << ' ' << p.secPoint.z
                << ' ' << p.thickness << ' ' << p.extPoint.x << ' ' << p.extPoint.y
                << ' ' << p.extPoint.z << ' ' << p.color << ' '
                << DRW_LW_Conv::lineWidth2dxfInt(p.lWeight) << ' ' << p.ltypeScale
                << ' ' << int(p.visible) << ' ' << p.lineType << ' ' << p.layer << '\n';
        }
    }
};

struct Projection final : LC3CompatCheck, DRW_DxfSparseMaterialRawPolicy {
    explicit Projection(dxfRW& writer) : writer(writer) {}
    bool wantsDxfSparseMaterialRawCapture() const noexcept override { return true; }
    std::vector<DRW_Line> lines;
    bool accepted = true;
    void addLine(const DRW_Line& p) override { lines.push_back(p); }
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeEntities() override {
        for (auto& p : lines) {
            p.handle = DRW::NoHandle;
            p.parentHandle = DRW::NoHandle;
            accepted = writer.writeLine(&p) && accepted;
        }
    }
    dxfRW& writer;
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
        return ok && capture.lines.size() == 3u ? 0 : 1;
    }
    if (argc == 6 && std::string(argv[1]) == "--project-dxf") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        dxfRW input(argv[3]), output(argv[4]);
        Projection projection(output);
        if (!input.read(&projection, false) || projection.lines.size() != 3u) return 1;
        const bool written = output.write(&projection, version, std::string(argv[5]) == "binary");
        return written && projection.accepted ? 0 : 1;
    }
    return 2;
}
