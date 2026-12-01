// SPDX-License-Identifier: GPL-2.0-or-later
// Optional ODA-produced tilted-plane MLINE callback control.
#include "libdwgr.h"
#include "lc3_compat_check.cpp"
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {
bool near(double a, double b) { return std::fabs(a - b) <= 1e-10; }
bool same(const DRW_Coord& actual, double x, double y, double z) {
    return near(actual.x, x) && near(actual.y, y) && near(actual.z, z);
}
class Sink final : public LC3CompatCheck {
public:
    unsigned mlines{0}, styles{0}, lines{0};
    bool valid{true};
    void addMLine(const DRW_MLine* mline) override {
        ++mlines;
        if (!mline) { valid = false; return; }
        valid = valid && mline->handle == 0x42u && mline->styleHandle == 0x41u
            && (mline->styleName.empty() || mline->styleName == "Standard")
            && mline->numVerts == 3u && mline->numLines == 2u && mline->vertlist.size() == 3u
            && same(mline->basePoint, 0, 0, 0) && same(mline->extPoint, 0, 1, 0);
        if (mline->vertlist.size() != 3u) return;
        const double t = 1.0 / std::sqrt(29.0), dx = 5*t, dz = 2*t;
        const auto& a = mline->vertlist[0];
        const auto& b = mline->vertlist[1];
        const auto& c = mline->vertlist[2];
        valid = valid && same(a.position,0,0,0) && same(b.position,10,0,4) && same(c.position,15,0,2)
            && same(a.vertexDir,dx,0,dz) && same(b.vertexDir,dx,0,-dz) && same(c.vertexDir,dx,0,-dz)
            && same(a.miterDir,dz,0,-dx) && same(b.miterDir,0,0,-1) && same(c.miterDir,-dz,0,-dx);
        const double offsets[] = {-1.0, -std::sqrt(29.0)/5.0, -1.0};
        for (std::size_t i=0; i<3u; ++i) {
            const auto& vertex = mline->vertlist[i];
            if (vertex.segParms.size() != 2u || vertex.areaFillParms.size() != 2u
                || vertex.segParms[0].size() != 2u || vertex.segParms[1].size() != 2u) {
                valid = false;
                continue;
            }
            valid = valid && near(vertex.segParms[0][0],0) && near(vertex.segParms[0][1],0)
                && near(vertex.segParms[1][0],offsets[i]) && near(vertex.segParms[1][1],0)
                && vertex.areaFillParms[0].empty() && vertex.areaFillParms[1].empty();
        }
    }
    void addMLineStyle(const DRW_MLineStyle& style) override {
        ++styles;
        valid = valid && style.handle == 0x41u && style.parentHandle == 0x44u
            && style.name == "Standard" && style.elements.size() == 2u;
        if (style.elements.size() == 2u)
            valid = valid && near(style.elements[0].offset,0.5) && near(style.elements[1].offset,-0.5);
    }
    void addLine(const DRW_Line& line) override {
        ++lines;
        valid = valid && line.handle == 0x43u && same(line.basePoint,30,0,0)
            && same(line.secPoint,40,0,0);
    }
    bool complete() const { return valid && mlines == 1u && styles == 1u && lines == 1u; }
    bool empty() const { return mlines == 0u && styles == 0u && lines == 0u; }
};
}
int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const std::string expected = argv[2];
    const DRW::Version version = expected == "AC1018" ? DRW::AC1018
        : expected == "AC1024" ? DRW::AC1024 : DRW::UNKNOWNV;
    if (version == DRW::UNKNOWNV) return 2;
    std::ifstream input(argv[1],std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
    if (bytes.size() < 6u || std::string(bytes.begin(), bytes.begin()+6) != expected) return 2;
    for (bool extrusion : {false, true}) {
        dwgR reader(argv[1]); Sink rejected, accepted;
        if (reader.readBuffer(bytes.data(),6u,&rejected,extrusion) || !rejected.empty()) {
            std::cerr << "Truncated input was accepted or published selected callbacks\n";
            return 1;
        }
        if (!reader.read(&accepted,extrusion) || reader.getError() != DRW::BAD_NONE
            || reader.getVersion() != version || !accepted.complete()) {
            std::cerr << "Tilted MLINE callback mismatch: version=" << expected
                      << " extrusion=" << extrusion << " error=" << reader.getError() << '\n';
            return 1;
        }
    }
    std::cout << expected << ": tilted MLINE, style, following LINE and same-reader retry passed\n";
}
