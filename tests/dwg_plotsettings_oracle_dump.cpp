// SPDX-License-Identifier: GPL-2.0-or-later
// Dump typed PLOTSETTINGS fields for independent comparison.
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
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
    void addPlotSettings(const DRW_PlotSettings* p) override {
        const auto& x = *p;
        if (!seen.insert(x.handle).second) { duplicate = true; return; }
        std::cout << std::setprecision(17) << x.handle << '\t' << x.parentHandle << '\t';
        for (const auto* s : {&x.pageSetupName, &x.printerConfig, &x.paperSize,
                              &x.plotViewName, &x.currentStyleSheet}) {
            text(*s); std::cout << '\t';
        }
        std::cout << x.plotLayoutFlags << '\t' << x.marginLeft << '\t' << x.marginBottom
            << '\t' << x.marginRight << '\t' << x.marginTop << '\t' << x.paperWidth
            << '\t' << x.paperHeight << '\t' << x.plotOriginX << '\t' << x.plotOriginY
            << '\t' << x.paperUnits << '\t' << x.plotRotation << '\t' << x.plotType
            << '\t' << x.windowMinX << '\t' << x.windowMinY << '\t' << x.windowMaxX
            << '\t' << x.windowMaxY << '\t' << x.realWorldUnits << '\t' << x.drawingUnits
            << '\t' << x.scaleType << '\t' << x.scaleFactor << '\t' << x.paperImageOriginX
            << '\t' << x.paperImageOriginY << '\t' << x.shadePlotMode << '\t'
            << x.shadePlotResLevel << '\t' << x.shadePlotCustomDPI << '\t'
            << x.plotViewHandle.ref64 << '\t' << x.shadePlotHandle.ref64 << '\n';
    }
};
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    Capture capture; dwgR reader(argv[1]);
    if (!reader.read(&capture, false) || capture.duplicate) return 3;
    return std::cout ? 0 : 4;
}
