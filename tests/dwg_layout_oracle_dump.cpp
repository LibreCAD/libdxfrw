// SPDX-License-Identifier: GPL-2.0-or-later
// Dump typed LAYOUT fields for independent comparison.
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "dwg_plotsettings_dump_fields.h"
#include <iomanip>
#include <iostream>
#include <unordered_set>
namespace {
void text(const std::string& s) {
    constexpr char h[] = "0123456789abcdef";
    for (unsigned char c : s) std::cout << h[c >> 4] << h[c & 15];
}
class Capture final : public LC3CompatCheck {
public:
    std::unordered_set<std::uint32_t> seen;
    bool duplicate = false;
    void addLayout(const DRW_Layout& x) override {
        if (!seen.insert(x.handle).second) { duplicate = true; return; }
        std::cout << std::setprecision(17) << x.handle << '\t' << x.parentHandle << '\t';
        text(x.name);
        std::cout << '\t' << x.tabOrder << '\t' << x.layoutFlags;
        for (const auto& p : {x.insPoint, x.ucsOrigin, x.ucsXAxis, x.ucsYAxis, x.extMin, x.extMax})
            std::cout << '\t' << p.x << '\t' << p.y << '\t' << p.z;
        std::cout << '\t' << x.limMinX << '\t' << x.limMinY << '\t' << x.limMaxX
            << '\t' << x.limMaxY << '\t' << x.elevation << '\t' << x.orthoViewType
            << '\t' << x.viewportCount << '\t' << x.paperSpaceBlockRecordHandle.ref64
            << '\t' << x.lastActiveViewportHandle.ref64 << '\t' << x.baseUcsHandle.ref64
            << '\t' << x.namedUcsHandle.ref64 << '\t' << x.viewportHandles.size();
        for (auto h : x.viewportHandles) std::cout << '\t' << h;
        writePlotFields(x);
        std::cout << '\n';
    }
};
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    Capture capture; dwgR reader(argv[1]);
    if (!reader.read(&capture, false) || capture.duplicate) return 3;
    return std::cout ? 0 : 4;
}
