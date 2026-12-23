// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "geometry_display_profile.h"

#include <fstream>
#include <iomanip>
#include <iterator>
#include <string>
#include <vector>

namespace {
using namespace geometry_profile;

struct Source final : LC3CompatCheck {
    Source(dwgRW& writer, DRW::Version version) : writer(writer), version(version) {}
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDimstyles() override {
        DRW_Dimstyle custom;
        custom.name = "TOL_CUSTOM";
        if (version >= DRW::AC1018) custom.setDwgCommonObjectState(0, 1, false);
        custom.syncStructToVars();
        accepted = writer.addDimstyle(&custom) && accepted;
    }
    void writeEntities() override {
        for (unsigned i = 0; i < 3; ++i) {
            const double n = i + 1;
            DRW_Tolerance p;
            p.dimStyleName = unknown ? "MISSING_STYLE" : (i == 2 ? "STANDARD" : "TOL_CUSTOM");
            p.text = "POS " + std::to_string(i + 1);
            p.insertionPoint = {n, 2*n, 3*n};
            p.xAxisDirectionVector = {1, 0, 0};
            style(p, i);
            accepted = writer.writeTolerance(&p) && accepted;
        }
    }
    dwgRW& writer;
    DRW::Version version;
    bool unknown = false;
    bool accepted = true;
};

struct Capture final : LC3CompatCheck {
    std::vector<DRW_Tolerance> values;
    void addTolerance(const DRW_Tolerance& p) override { values.push_back(p); }
    static void point(const DRW_Coord& p) {
        std::cout << "[" << p.x << "," << p.y << "," << p.z << "]";
    }
    void report() const {
        for (const auto& p : values) {
            std::cout << "{\"style\":" << std::quoted(p.dimStyleName)
                      << ",\"text\":" << std::quoted(p.text) << ",\"insert\":";
            point(p.insertionPoint);
            std::cout << ",\"xdir\":";
            point(p.xAxisDirectionVector);
            std::cout << ",\"normal\":";
            point(p.extPoint);
            std::cout << ",\"color\":" << p.color
                      << ",\"weight\":" << DRW_LW_Conv::lineWidth2dxfInt(p.lWeight)
                      << ",\"scale\":" << p.ltypeScale << ",\"visible\":" << int(p.visible)
                      << ",\"linetype\":" << std::quoted(p.lineType)
                      << ",\"layer\":" << std::quoted(p.layer) << "}\n";
        }
    }
};

struct DxfProjection final : LC3CompatCheck, DRW_DxfSparseMaterialRawPolicy {
    explicit DxfProjection(dxfRW& writer) : writer(writer) {}
    bool wantsDxfSparseMaterialRawCapture() const noexcept override { return true; }
    void addTolerance(const DRW_Tolerance& p) override { values.push_back(p); }
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDimstyles() override {
        DRW_Dimstyle custom; custom.name = "TOL_CUSTOM";
        accepted = writer.writeDimstyle(&custom) && accepted;
    }
    void writeEntities() override {
        for (auto& p : values) {
            p.handle = DRW::NoHandle; p.parentHandle = DRW::NoHandle;
            accepted = writer.writeTolerance(&p) && accepted;
        }
    }
    dxfRW& writer;
    std::vector<DRW_Tolerance> values;
    bool accepted = true;
};

struct Replay final : LC3CompatCheck {
    Replay(dwgRW& writer, std::vector<DRW_Tolerance>& values)
        : writer(writer), values(values) {}
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDimstyles() override {
        for (const char* name : {"TOL_DECOY", "TOL_CUSTOM"}) {
            DRW_Dimstyle s; s.name = name;
            s.setDwgCommonObjectState(0, 1, false);
            s.syncStructToVars();
            accepted = writer.addDimstyle(&s) && accepted;
        }
    }
    void writeEntities() override {
        for (auto& p : values) {
            p.handle = DRW::NoHandle; p.parentHandle = DRW::NoHandle;
            accepted = writer.writeTolerance(&p) && accepted;
        }
    }
    dwgRW& writer;
    std::vector<DRW_Tolerance>& values;
    bool accepted = true;
};
}

int main(int argc, char** argv) {
    std::cout << std::setprecision(17);
    if (argc == 3 && std::string(argv[1]) == "--write-dwg") {
        for (std::size_t i = 0; i < names.size(); ++i) {
            const auto path = std::string(argv[2]) + "/" + names[i] + ".dwg";
            dwgRW writer(path.c_str()); Source source(writer, versions[i]);
            if (!writer.write(&source, versions[i], true) || !source.accepted) return 1;
        }
        return 0;
    }
    if (argc == 3 && (std::string(argv[1]) == "--read-dwg"
                      || std::string(argv[1]) == "--read-dxf")) {
        Capture capture; bool ok;
        if (std::string(argv[1]) == "--read-dwg") {
            dwgRW reader(argv[2]); ok = reader.read(&capture, false);
        } else {
            dxfRW reader(argv[2]); DxfProjection sink(reader);
            ok = reader.read(&sink, false); capture.values = std::move(sink.values);
        }
        capture.report(); return ok && capture.values.size() == 3 ? 0 : 1;
    }
    if (argc == 6 && std::string(argv[1]) == "--project-dxf") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        dxfRW input(argv[3]), output(argv[4]); DxfProjection projection(output);
        if (!input.read(&projection, false) || projection.values.size() != 3) return 1;
        return output.write(&projection, version, std::string(argv[5]) == "binary")
            && projection.accepted ? 0 : 1;
    }
    if (argc == 4 && std::string(argv[1]) == "--reject-unknown") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        dwgRW writer(argv[3]); Source source(writer, version); source.unknown = true;
        if (writer.write(&source, version, true) || source.accepted) return 1;
        std::ifstream prior(argv[3], std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>(prior), std::istreambuf_iterator<char>()};
        if (bytes != "prior destination") return 1;
        prior.close(); source.unknown = false; source.accepted = true;
        return writer.write(&source, version, true) && source.accepted ? 0 : 1;
    }
    if (argc == 5 && std::string(argv[1]) == "--replay-dwg") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        dwgRW input(argv[3]), output(argv[4]); Capture capture;
        if (!input.read(&capture, false) || capture.values.size() != 3) return 1;
        Replay replay(output, capture.values);
        return output.write(&replay, version, true) && replay.accepted ? 0 : 1;
    }
    return 2;
}
