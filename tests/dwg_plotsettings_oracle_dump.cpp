// SPDX-License-Identifier: GPL-2.0-or-later
// Dump typed PLOTSETTINGS fields for independent comparison.
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "dwg_plotsettings_dump_fields.h"
#include <iomanip>
#include <iostream>
#include <unordered_set>
namespace {
class Capture final : public LC3CompatCheck {
public:
    std::unordered_set<std::uint32_t> seen;
    bool duplicate = false;
    void addPlotSettings(const DRW_PlotSettings* p) override {
        const auto& x = *p;
        if (!seen.insert(x.handle).second) { duplicate = true; return; }
        std::cout << std::setprecision(17) << x.handle << '\t' << x.parentHandle;
        // The shared writer includes a leading tab.
        writePlotFields(x); std::cout << '\n';
    }
};
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    Capture capture; dwgR reader(argv[1]);
    if (!reader.read(&capture, false) || capture.duplicate) return 3;
    return std::cout ? 0 : 4;
}
