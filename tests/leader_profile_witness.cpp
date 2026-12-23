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
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDimstyles() override {
        DRW_Dimstyle custom;
        custom.name = "LEADER_CUSTOM";
        if (version >= DRW::AC1018)
            custom.setDwgCommonObjectState(0, 1, false);
        custom.syncStructToVars();
        accepted = writer.addDimstyle(&custom) && accepted;
    }
    void writeEntities() override {
        for (unsigned i = 0; i < 3; ++i) {
            const double n = i + 1;
            DRW_Leader p;
            p.style = unknown ? "MISSING_STYLE" : (i == 2 ? "STANDARD" : "LEADER_CUSTOM");
            p.flag = 3;
            p.leadertype = i == 1 ? 1 : 0;
            p.arrow = i == 1 ? 0 : 1;
            p.hookline = i == 1 ? 0 : 1;
            p.textheight = 0;
            p.textwidth = 0;
            p.origin = {n, 2*n, 3*n};
            p.offsetblock = {0.5*n, n, 1.5*n};
            p.offsettext = {2*n, 3*n, 4*n};
            for (unsigned j = 0; j < i + 2; ++j)
                p.vertexlist.push_back(std::make_shared<DRW_Coord>(n+j, 2*n+j, 3*n+j));
            style(p, i);
            accepted = writer.writeLeader(&p) && accepted;
        }
    }
    dwgRW& writer;
    DRW::Version version;
    bool unknown = false;
    bool accepted = true;
};

struct Capture final : LC3CompatCheck {
    std::vector<DRW_Leader> leaders;
    void addLeader(const DRW_Leader* p) override {
        if (p != nullptr) leaders.push_back(*p);
    }
    static void point(const DRW_Coord& p) {
        std::cout << " [" << p.x << "," << p.y << "," << p.z << "]";
    }
    void report() const {
        for (const auto& p : leaders) {
            std::cout << "{\"style\":" << std::quoted(p.style)
                      << ",\"flag\":" << p.flag << ",\"path\":" << p.leadertype
                      << ",\"arrow\":" << p.arrow << ",\"hook\":" << p.hookline
                      << ",\"hookflag\":" << p.hookflag << ",\"blockColor\":" << p.coloruse
                      << ",\"annotationHandle\":" << p.annotHandle
                      << ",\"height\":" << p.textheight << ",\"width\":" << p.textwidth
                      << ",\"origin\":";
            point(p.origin);
            std::cout << ",\"normal\":";
            point(p.extrusionPoint);
            std::cout << ",\"horizontal\":";
            point(p.horizdir);
            std::cout << ",\"block\":";
            point(p.offsetblock);
            std::cout << ",\"annotation\":";
            point(p.offsettext);
            std::cout << ",\"vertices\":[";
            for (std::size_t i = 0; i < p.vertexlist.size(); ++i) {
                if (i) std::cout << ",";
                if (p.vertexlist[i]) point(*p.vertexlist[i]);
                else std::cout << "null";
            }
            std::cout << "],\"color\":" << p.color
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
    void addLeader(const DRW_Leader* p) override {
        if (p) leaders.push_back(*p);
    }
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDimstyles() override {
        DRW_Dimstyle custom;
        custom.name = "LEADER_CUSTOM";
        accepted = writer.writeDimstyle(&custom) && accepted;
    }
    void writeEntities() override {
        for (auto& p : leaders) {
            p.handle = DRW::NoHandle;
            p.parentHandle = DRW::NoHandle;
            accepted = writer.writeLeader(&p) && accepted;
        }
    }
    dxfRW& writer;
    std::vector<DRW_Leader> leaders;
    bool accepted = true;
};

struct DwgReplay final : LC3CompatCheck {
    DwgReplay(dwgRW& writer, std::vector<DRW_Leader>& leaders)
        : writer(writer), leaders(leaders) {}
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDimstyles() override {
        for (const char* name : {"LEADER_DECOY", "LEADER_CUSTOM"}) {
            DRW_Dimstyle style;
            style.name = name;
            style.setDwgCommonObjectState(0, 1, false);
            style.syncStructToVars();
            accepted = writer.addDimstyle(&style) && accepted;
        }
    }
    void writeEntities() override {
        for (auto& p : leaders) {
            p.handle = DRW::NoHandle;
            p.parentHandle = DRW::NoHandle;
            accepted = writer.writeLeader(&p) && accepted;
        }
    }
    dwgRW& writer;
    std::vector<DRW_Leader>& leaders;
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
    if (argc == 3 && (std::string(argv[1]) == "--read-dwg"
                      || std::string(argv[1]) == "--read-dxf")) {
        Capture capture;
        bool ok;
        if (std::string(argv[1]) == "--read-dwg") {
            dwgRW reader(argv[2]);
            ok = reader.read(&capture, false);
        } else {
            dxfRW reader(argv[2]);
            DxfProjection sink(reader);
            ok = reader.read(&sink, false);
            capture.leaders = std::move(sink.leaders);
        }
        capture.report();
        return ok && capture.leaders.size() == 3 ? 0 : 1;
    }
    if (argc == 6 && std::string(argv[1]) == "--project-dxf") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        dxfRW input(argv[3]), output(argv[4]);
        DxfProjection projection(output);
        if (!input.read(&projection, false) || projection.leaders.size() != 3) return 1;
        return output.write(&projection, version, std::string(argv[5]) == "binary")
            && projection.accepted ? 0 : 1;
    }
    if (argc == 4 && std::string(argv[1]) == "--reject-unknown") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        dwgRW writer(argv[3]);
        Source source(writer, version);
        source.unknown = true;
        if (writer.write(&source, version, true) || source.accepted) return 1;
        std::ifstream prior(argv[3], std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>(prior),
                                std::istreambuf_iterator<char>()};
        if (bytes != "prior destination") return 1;
        prior.close();
        source.unknown = false;
        source.accepted = true;
        return writer.write(&source, version, true) && source.accepted ? 0 : 1;
    }
    if (argc == 5 && std::string(argv[1]) == "--replay-dwg") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        dwgRW input(argv[3]), output(argv[4]);
        Capture capture;
        if (!input.read(&capture, false) || capture.leaders.size() != 3) return 1;
        DwgReplay replay(output, capture.leaders);
        return output.write(&replay, version, true) && replay.accepted ? 0 : 1;
    }
    return 2;
}
