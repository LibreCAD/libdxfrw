// SPDX-License-Identifier: GPL-2.0-or-later
// Dump typed SCALE fields for an independent DWG comparison.
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <iostream>
#include <iomanip>
#include <unordered_set>
namespace {
class Capture final : public LC3CompatCheck {
public:
    std::unordered_set<std::uint32_t> seen;
    bool duplicate = false;
    void addScale(const DRW_Scale& x) override {
        if (!seen.insert(x.handle).second) { duplicate = true; return; }
        std::cout << x.handle << ' ' << x.parentHandle << ' ' << x.flag << ' '
                  << std::setprecision(17) << x.paperUnits << ' ' << x.drawingUnits
                  << ' ' << x.isUnitScale << ' ';
        constexpr char hex[] = "0123456789abcdef";
        for (unsigned char c : x.name) std::cout << hex[c >> 4] << hex[c & 15];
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
