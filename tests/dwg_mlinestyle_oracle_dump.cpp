// SPDX-License-Identifier: GPL-2.0-or-later
// Dump typed MLINESTYLE fields for independent comparison.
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
    void addMLineStyle(const DRW_MLineStyle& x) override {
        if (!seen.insert(x.handle).second) { duplicate = true; return; }
        std::cout << std::setprecision(17) << x.handle << '\t' << x.parentHandle << '\t';
        text(x.name); std::cout << '\t'; text(x.description);
        std::cout << '\t' << x.flags << '\t' << x.fillColor << '\t' << x.fillColor24
            << '\t' << +x.fillColorMethod << '\t' << x.startAngle << '\t' << x.endAngle
            << '\t' << x.reactorHandles.size();
        for (auto h : x.reactorHandles) std::cout << '\t' << h;
        std::cout << '\t' << x.elements.size();
        for (const auto& e : x.elements)
            std::cout << '\t' << e.offset << '\t' << e.color << '\t' << e.color24
                << '\t' << +e.colorMethod << '\t' << e.linetypeIndex << '\t' << e.linetypeHandle;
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
