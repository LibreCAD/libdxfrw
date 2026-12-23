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

static void annotationPoint(const DRW_Coord& p) {
    std::cout << '[' << p.x << ',' << p.y << ',' << p.z << ']';
}
static void annotationHex(const std::string& s) {
    const char* digits = "0123456789abcdef";
    std::cout << '"';
    for (unsigned char c : s) std::cout << digits[c >> 4] << digits[c & 15];
    std::cout << '"';
}
class AnnotationProbe final : public LC3CompatCheck {
    static void common(const DRW_Entity& e) {
        std::cout << "\"handle\":" << e.handle << ",\"owner\":" << e.parentHandle
                  << ",\"layer\":" << e.dwgLayerHandle()
                  << ",\"layer_role\":" << unsigned(e.dwgLayerHandleRole())
                  << ",\"layer_name\":";
        annotationHex(e.layer);
    }
public:
    void addLeader(const DRW_Leader* e) override {
        if (!e) return;
        std::cout << "{\"kind\":\"leader\",";
        common(*e);
        std::cout << ",\"style\":"; annotationHex(e->style);
        std::cout << ",\"annotation\":" << e->annotHandle
                  << ",\"arrow\":" << e->arrow << ",\"path\":" << e->leadertype
                  << ",\"flag\":" << e->flag << ",\"hook\":" << e->hookline
                  << ",\"hookflag\":" << e->hookflag << ",\"color\":" << e->coloruse
                  << ",\"origin\":"; annotationPoint(e->origin);
        std::cout << ",\"extrusion\":"; annotationPoint(e->extrusionPoint);
        std::cout << ",\"direction\":"; annotationPoint(e->horizdir);
        std::cout << ",\"offsetblock\":"; annotationPoint(e->offsetblock);
        std::cout << ",\"offsettext\":"; annotationPoint(e->offsettext);
        std::cout << ",\"vertices\":[";
        bool first = true;
        for (const auto& p : e->vertexlist) {
            if (!first) std::cout << ',';
            first = false;
            if (p) annotationPoint(*p); else std::cout << "null";
        }
        std::cout << "]}\n";
    }
    void addTolerance(const DRW_Tolerance& e) override {
        std::cout << "{\"kind\":\"tolerance\",";
        common(e);
        std::cout << ",\"style\":"; annotationHex(e.dimStyleName);
        std::cout << ",\"style_handle\":" << e.dimStyleH.ref
                  << ",\"style_role\":" << unsigned(e.dimStyleH.rawCode)
                  << ",\"text\":"; annotationHex(e.text);
        std::cout << ",\"insertion\":"; annotationPoint(e.insertionPoint);
        std::cout << ",\"direction\":"; annotationPoint(e.xAxisDirectionVector);
        std::cout << ",\"extrusion\":"; annotationPoint(e.extPoint);
        std::cout << "}\n";
    }
};

class MLeaderProbe final : public LC3CompatCheck {
public:
    void addMLeader(const DRW_MLeader* p) override {
        if (!p) return;
        const auto& c = p->context;
        std::cout << "{\"handle\":" << p->handle << ",\"layer\":" << p->dwgLayerHandle()
                  << ",\"layer_role\":" << unsigned(p->dwgLayerHandleRole())
                  << ",\"style\":" << p->styleHandle.ref
                  << ",\"style_role\":" << unsigned(p->styleHandle.rawCode)
                  << ",\"version\":" << p->classVersion
                  << ",\"scale\":" << c.overallScale << ",\"base\":";
        annotationPoint(c.contentBasePoint);
        std::cout << ",\"height\":" << c.textHeight << ",\"arrow\":" << c.arrowHeadSize
                  << ",\"gap\":" << c.landingGap << ",\"roots\":[";
        bool first = true;
        for (const auto& root : c.roots) {
            if (!first) std::cout << ',';
            first = false;
            std::cout << "{\"connection\":"; annotationPoint(root.connectionPoint);
            std::cout << ",\"direction\":"; annotationPoint(root.direction);
            std::cout << ",\"index\":" << root.leaderIndex << ",\"distance\":" << root.landingDistance
                      << ",\"lines\":[";
            bool firstLine = true;
            for (const auto& line : root.leaderLines) {
                if (!firstLine) std::cout << ',';
                firstLine = false;
                std::cout << "{\"points\":[";
                bool firstPoint = true;
                for (const auto& pnt : line.points) {
                    if (!firstPoint) std::cout << ',';
                    firstPoint = false; annotationPoint(pnt);
                }
                std::cout << "]}";
            }
            std::cout << "]}";
        }
        std::cout << "]}\n";
    }
};


template<class Dimension>
struct Source final : LC3CompatCheck {
    Source(dwgRW& writer, DRW::Version version) : writer(writer), version(version) {
        for (unsigned i = 0; i < dimensions.size(); ++i) {
            auto& d = dimensions[i];
            const double n = i + 1;
            if constexpr (std::is_same_v<Dimension, DRW_DimLinear>) d.type = 0xA0;
            else if constexpr (std::is_same_v<Dimension, DRW_DimAligned>) d.type = 0xA1;
            else if constexpr (std::is_same_v<Dimension, DRW_DimRadial>) d.type = 0xA4;
            else if constexpr (std::is_same_v<Dimension, DRW_DimDiametric>) d.type = 0xA3;
            else if constexpr (std::is_same_v<Dimension, DRW_DimAngular>) d.type = 0xA2;
            else if constexpr (std::is_same_v<Dimension, DRW_DimAngular3p>) d.type = 0xA5;
            else d.type = i == 1 ? 0xE6 : 0xA6;
            d.setStyle(i == 2 ? "STANDARD" : "DIM_CUSTOM");
            d.setText("DIM " + std::to_string(i + 1));
            d.setDefPoint({10*n, 5*n, 0});
            d.setTextPoint({5*n, 5*n, 0});
            if constexpr (std::is_same_v<Dimension, DRW_DimLinear>
                || std::is_same_v<Dimension, DRW_DimAligned>) {
                d.setDef1Point({0, 0, 0});
                d.setDef2Point({10*n, 0, 0});
            } else if constexpr (std::is_same_v<Dimension, DRW_DimRadial>
                || std::is_same_v<Dimension, DRW_DimDiametric>) {
                if constexpr (std::is_same_v<Dimension, DRW_DimRadial>)
                    d.setDiameterPoint({20*n, 5*n, 0});
                else d.setDiameter1Point({20*n, 5*n, 0});
                d.setLeaderLength(n + 0.5);
            } else if constexpr (std::is_same_v<Dimension, DRW_DimAngular>) {
                d.setFirstLine1({0, 0, 0});
                d.setFirstLine2({10*n, 0, 0});
                d.setSecondLine1({0, 0, 0});
                d.setDimPoint({15*n, 10*n, 0});
            } else if constexpr (std::is_same_v<Dimension, DRW_DimAngular3p>) {
                d.setFirstLine({10*n, 0, 0});
                d.setSecondLine({0, 10*n, 0});
                d.SetVertexPoint({0, 0, 0});
            } else {
                d.setFirstLine({20*n, 5*n, 0});
                d.setSecondLine({25*n, 10*n, 0});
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
    void addDimAngular(const DRW_DimAngular* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimAngular>)
            if (d) dimensions.push_back(*d);
    }
    void addDimAngular3P(const DRW_DimAngular3p* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimAngular3p>)
            if (d) dimensions.push_back(*d);
    }
    void addDimOrdinate(const DRW_DimOrdinate* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimOrdinate>)
            if (d) dimensions.push_back(*d);
    }
    static void point(const DRW_Coord& p) {
        std::cout << "[" << p.x << "," << p.y << "," << p.z << "]";
    }
    void report(bool includeHandle = false) const {
        for (const auto& d : dimensions) {
            std::cout << "{";
            if (includeHandle) {
                const auto& style = d.dwgDimensionStyleHandle();
                const auto& block = d.dwgDimensionBlockHandle();
                std::cout << "\"handle\":" << d.handle
                          << ",\"owner\":" << d.parentHandle
                          << ",\"layer\":" << d.dwgLayerHandle()
                          << ",\"layer_role\":" << unsigned(d.dwgLayerHandleRole())
                          << ",\"layer_name\":" << std::quoted(d.layer)
                          << ",\"style_handle\":" << style.ref
                          << ",\"style_role\":" << unsigned(style.rawCode)
                          << ",\"block_handle\":" << block.ref
                          << ",\"block_role\":" << unsigned(block.rawCode) << ",";
            }
            std::cout << "\"style\":" << std::quoted(d.getStyle())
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
            } else if constexpr (std::is_same_v<Dimension, DRW_DimRadial>
                || std::is_same_v<Dimension, DRW_DimDiametric>) {
                std::cout << ",\"chord\":";
                if constexpr (std::is_same_v<Dimension, DRW_DimRadial>)
                    point(d.getDiameterPoint());
                else point(d.getDiameter1Point());
                std::cout << ",\"leader\":" << d.getLeaderLength();
            } else if constexpr (std::is_same_v<Dimension, DRW_DimAngular>) {
                std::cout << ",\"first\":"; point(d.getFirstLine1());
                std::cout << ",\"second\":"; point(d.getFirstLine2());
                std::cout << ",\"third\":"; point(d.getSecondLine1());
                std::cout << ",\"arc\":"; point(d.getDimPoint());
            } else if constexpr (std::is_same_v<Dimension, DRW_DimAngular3p>) {
                std::cout << ",\"first\":"; point(d.getFirstLine());
                std::cout << ",\"second\":"; point(d.getSecondLine());
                std::cout << ",\"third\":"; point(d.getVertexPoint());
            } else {
                std::cout << ",\"first\":"; point(d.getFirstLine());
                std::cout << ",\"second\":"; point(d.getSecondLine());
                std::cout << ",\"x_axis\":" << ((d.type & 0x40) ? 1 : 0);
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
    if (argc == 3 && (mode == "read" || mode == "inspect")) {
        dwgRW reader(argv[2]);
        Capture<Dimension> capture;
        const bool ok = reader.read(&capture, false);
        capture.report(mode == "inspect");
        return ok && (mode == "inspect" || capture.dimensions.size() == 3) ? 0 : 1;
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
    if (mode == "--inspect-mleaders" && argc == 3) {
        dwgRW input(argv[2]);
        MLeaderProbe probe;
        return input.read(&probe, false) ? 0 : 1;
    }
    if (mode == "--inspect-annotations" && argc == 3) {
        dwgRW input(argv[2]);
        AnnotationProbe probe;
        return input.read(&probe, false) ? 0 : 1;
    }
    if (mode == "--inspect" && argc == 4) {
        const std::string kind = argv[2];
        if (kind == "linear") return process<DRW_DimLinear>(3, argv + 1, "inspect");
        if (kind == "aligned") return process<DRW_DimAligned>(3, argv + 1, "inspect");
        if (kind == "radial") return process<DRW_DimRadial>(3, argv + 1, "inspect");
        if (kind == "diametric") return process<DRW_DimDiametric>(3, argv + 1, "inspect");
        if (kind == "angular") return process<DRW_DimAngular>(3, argv + 1, "inspect");
        if (kind == "angular3p") return process<DRW_DimAngular3p>(3, argv + 1, "inspect");
        if (kind == "ordinate") return process<DRW_DimOrdinate>(3, argv + 1, "inspect");
        return 2;
    }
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
    if (mode == "--write-angular") return process<DRW_DimAngular>(argc, argv, "write");
    if (mode == "--read-angular") return process<DRW_DimAngular>(argc, argv, "read");
    if (mode == "--replay-angular") return process<DRW_DimAngular>(argc, argv, "replay");
    if (mode == "--write-angular3p") return process<DRW_DimAngular3p>(argc, argv, "write");
    if (mode == "--read-angular3p") return process<DRW_DimAngular3p>(argc, argv, "read");
    if (mode == "--replay-angular3p") return process<DRW_DimAngular3p>(argc, argv, "replay");
    if (mode == "--write-ordinate") return process<DRW_DimOrdinate>(argc, argv, "write");
    if (mode == "--read-ordinate") return process<DRW_DimOrdinate>(argc, argv, "read");
    if (mode == "--replay-ordinate") return process<DRW_DimOrdinate>(argc, argv, "replay");
    return 2;
}
