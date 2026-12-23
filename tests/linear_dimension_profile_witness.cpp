// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "geometry_display_profile.h"

#include <array>
#include <iomanip>
#include <string>
#include <type_traits>
#include <vector>

namespace {
using namespace geometry_profile;

template<class Dimension>
struct Source final : LC3CompatCheck {
    Source(dwgRW& writer, DRW::Version version) : writer(writer), version(version) {
        for (unsigned i = 0; i < dimensions.size(); ++i) {
            auto& d = dimensions[i];
            const double n = i + 1;
            if constexpr (std::is_same_v<Dimension, DRW_DimLinear>) d.type = 0xA0;
            else if constexpr (std::is_same_v<Dimension, DRW_DimAligned>) d.type = 0xA1;
            else if constexpr (std::is_same_v<Dimension, DRW_DimRadial>) d.type = 0xA4;
            else d.type = 0xA3;
            d.setStyle(i == 2 ? "STANDARD" : "DIM_CUSTOM");
            d.setText("DIM " + std::to_string(i + 1));
            d.setDefPoint({10*n, 5*n, 0});
            d.setTextPoint({5*n, 5*n, 0});
            if constexpr (std::is_same_v<Dimension, DRW_DimLinear>
                || std::is_same_v<Dimension, DRW_DimAligned>) {
                d.setDef1Point({0, 0, 0});
                d.setDef2Point({10*n, 0, 0});
            } else {
                if constexpr (std::is_same_v<Dimension, DRW_DimRadial>)
                    d.setDiameterPoint({20*n, 5*n, 0});
                else d.setDiameter1Point({20*n, 5*n, 0});
                d.setLeaderLength(n + 0.5);
            }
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
    std::array<Dimension, 3> dimensions;
    bool accepted = true;
};

template<class Dimension>
struct Capture final : LC3CompatCheck {
    std::vector<Dimension> dimensions;
    void addDimLinear(const DRW_DimLinear* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimLinear>)
            if (d) dimensions.push_back(*d);
    }
    void addDimAlign(const DRW_DimAligned* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimAligned>)
            if (d) dimensions.push_back(*d);
    }
    void addDimRadial(const DRW_DimRadial* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimRadial>)
            if (d) dimensions.push_back(*d);
    }
    void addDimDiametric(const DRW_DimDiametric* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimDiametric>)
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
            if constexpr (std::is_same_v<Dimension, DRW_DimLinear>
                || std::is_same_v<Dimension, DRW_DimAligned>) {
                std::cout << ",\"first\":";
                point(d.getDef1Point());
                std::cout << ",\"second\":";
                point(d.getDef2Point());
            } else {
                std::cout << ",\"chord\":";
                if constexpr (std::is_same_v<Dimension, DRW_DimRadial>)
                    point(d.getDiameterPoint());
                else point(d.getDiameter1Point());
                std::cout << ",\"leader\":" << d.getLeaderLength();
            }
            std::cout << "}\n";
        }
    }
};

template<class Dimension>
struct Replay final : LC3CompatCheck {
    Replay(dwgRW& writer, std::vector<Dimension>& dimensions)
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
    std::vector<Dimension>& dimensions;
    bool accepted = true;
};
template<class Dimension>
int process(int argc, char** argv, const std::string& mode) {
    if (argc == 3 && mode == "write") {
        for (std::size_t i = 0; i < names.size(); ++i) {
            const auto path = std::string(argv[2]) + "/" + names[i] + ".dwg";
            dwgRW writer(path.c_str());
            Source<Dimension> source(writer, versions[i]);
            if (!writer.write(&source, versions[i], true) || !source.accepted) return 1;
        }
        return 0;
    }
    if (argc == 3 && mode == "read") {
        dwgRW reader(argv[2]);
        Capture<Dimension> capture;
        const bool ok = reader.read(&capture, false);
        capture.report();
        return ok && capture.dimensions.size() == 3 ? 0 : 1;
    }
    if (argc == 5 && mode == "replay") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        dwgRW input(argv[3]), output(argv[4]);
        Capture<Dimension> capture;
        if (!input.read(&capture, false) || capture.dimensions.size() != 3) return 1;
        Replay<Dimension> replay(output, capture.dimensions);
        return output.write(&replay, version, true) && replay.accepted ? 0 : 1;
    }
    return 2;
}
}

int main(int argc, char** argv) {
    std::cout << std::setprecision(17);
    if (argc < 2) return 2;
    const std::string mode = argv[1];
    if (mode == "--write-dwg") return process<DRW_DimLinear>(argc, argv, "write");
    if (mode == "--read-dwg") return process<DRW_DimLinear>(argc, argv, "read");
    if (mode == "--replay-dwg") return process<DRW_DimLinear>(argc, argv, "replay");
    if (mode == "--write-aligned") return process<DRW_DimAligned>(argc, argv, "write");
    if (mode == "--read-aligned") return process<DRW_DimAligned>(argc, argv, "read");
    if (mode == "--replay-aligned") return process<DRW_DimAligned>(argc, argv, "replay");
    if (mode == "--write-radial") return process<DRW_DimRadial>(argc, argv, "write");
    if (mode == "--read-radial") return process<DRW_DimRadial>(argc, argv, "read");
    if (mode == "--replay-radial") return process<DRW_DimRadial>(argc, argv, "replay");
    if (mode == "--write-diametric") return process<DRW_DimDiametric>(argc, argv, "write");
    if (mode == "--read-diametric") return process<DRW_DimDiametric>(argc, argv, "read");
    if (mode == "--replay-diametric") return process<DRW_DimDiametric>(argc, argv, "replay");
    return 2;
}
