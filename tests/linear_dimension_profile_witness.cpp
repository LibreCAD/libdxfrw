// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "geometry_display_profile.h"

#include <array>
#include <iomanip>
#include <string>
#include <vector>

namespace {
using namespace geometry_profile;

struct Source final : LC3CompatCheck {
    Source(dwgRW& writer, DRW::Version version) : writer(writer), version(version) {
        for (unsigned i = 0; i < dimensions.size(); ++i) {
            auto& d = dimensions[i];
            const double n = i + 1;
            d.type = 0xA0;
            d.setStyle(i == 2 ? "STANDARD" : "DIM_CUSTOM");
            d.setText("DIM " + std::to_string(i + 1));
            d.setDefPoint({10*n, 5*n, 0});
            d.setTextPoint({5*n, 5*n, 0});
            d.setDef1Point({0, 0, 0});
            d.setDef2Point({10*n, 0, 0});
        }
    }
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDimstyles() override {
        DRW_Dimstyle s;
        s.name = "DIM_CUSTOM";
        if (version >= DRW::AC1018) s.setDwgCommonObjectState(0, 1, false);
        s.syncStructToVars();
        accepted = writer.addDimstyle(&s) && accepted;
    }
    void writeEntities() override {
        for (auto& d : dimensions)
            accepted = writer.writeDimension(&d) && accepted;
    }
    dwgRW& writer;
    DRW::Version version;
    std::array<DRW_DimLinear, 3> dimensions;
    bool accepted = true;
};

struct Capture final : LC3CompatCheck {
    std::vector<DRW_DimLinear> dimensions;
    void addDimLinear(const DRW_DimLinear* d) override {
        if (d) dimensions.push_back(*d);
    }
    static void point(const DRW_Coord& p) {
        std::cout << "[" << p.x << "," << p.y << "," << p.z << "]";
    }
    void report() const {
        for (const auto& d : dimensions) {
            std::cout << "{\"style\":" << std::quoted(d.getStyle())
                      << ",\"text\":" << std::quoted(d.getText()) << ",\"def\":";
            point(d.getDefPoint());
            std::cout << ",\"mid\":";
            point(d.getTextPoint());
            std::cout << ",\"first\":";
            point(d.getDef1Point());
            std::cout << ",\"second\":";
            point(d.getDef2Point());
            std::cout << "}\n";
        }
    }
};

struct Replay final : LC3CompatCheck {
    Replay(dwgRW& writer, std::vector<DRW_DimLinear>& dimensions)
        : writer(writer), dimensions(dimensions) {}
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDimstyles() override {
        for (const char* name : {"DIM_DECOY", "DIM_CUSTOM"}) {
            DRW_Dimstyle s;
            s.name = name;
            s.setDwgCommonObjectState(0, 1, false);
            s.syncStructToVars();
            accepted = writer.addDimstyle(&s) && accepted;
        }
    }
    void writeEntities() override {
        for (auto& d : dimensions) {
            d.handle = DRW::NoHandle;
            d.parentHandle = DRW::NoHandle;
            accepted = writer.writeDimension(&d) && accepted;
        }
    }
    dwgRW& writer;
    std::vector<DRW_DimLinear>& dimensions;
    bool accepted = true;
};
}

int main(int argc, char** argv) {
    std::cout << std::setprecision(17);
    if (argc == 3 && std::string(argv[1]) == "--write-dwg") {
        for (std::size_t i = 0; i < names.size(); ++i) {
            const auto path = std::string(argv[2]) + "/" + names[i] + ".dwg";
            dwgRW writer(path.c_str());
            Source source(writer, versions[i]);
            if (!writer.write(&source, versions[i], true) || !source.accepted) return 1;
        }
        return 0;
    }
    if (argc == 3 && std::string(argv[1]) == "--read-dwg") {
        dwgRW reader(argv[2]);
        Capture capture;
        const bool ok = reader.read(&capture, false);
        capture.report();
        return ok && capture.dimensions.size() == 3 ? 0 : 1;
    }
    if (argc == 5 && std::string(argv[1]) == "--replay-dwg") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        dwgRW input(argv[3]), output(argv[4]);
        Capture capture;
        if (!input.read(&capture, false) || capture.dimensions.size() != 3) return 1;
        Replay replay(output, capture.dimensions);
        return output.write(&replay, version, true) && replay.accepted ? 0 : 1;
    }
    return 2;
}
