// SPDX-License-Identifier: GPL-2.0-or-later
// Dump fixed type-71 viewport entity headers for independent comparison.
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <iomanip>
#include <iostream>
#include <unordered_set>

namespace {
class Capture final : public LC3CompatCheck {
public:
    std::unordered_set<std::uint32_t> handles;
    bool duplicate = false;

    void addViewportEntityHeader(const DRW_ViewportEntityHeader& value) override {
        if (!handles.insert(value.handle).second) {
            duplicate = true;
            return;
        }
        std::cout << "V " << value.handle << ' ' << value.parentHandle << ' '
                  << value.isOn << ' ' << value.xrefBlockHandle << ' '
                  << value.viewportEntityHandle << ' '
                  << value.previousViewportEntityHeaderHandle << ' ';
        for (unsigned char c : value.name)
            std::cout << std::hex << std::setw(2) << std::setfill('0') << unsigned(c);
        std::cout << std::dec << '\n';
    }
};
}

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    Capture capture;
    dwgR reader(argv[1]);
    if (!reader.read(&capture, false) || capture.duplicate)
        return 3;
    return std::cout ? 0 : 4;
}
