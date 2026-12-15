// SPDX-License-Identifier: GPL-2.0-or-later
// Dump typed SORTENTSTABLE identities and ordered handle pairs.
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <iostream>
#include <unordered_set>

namespace {
class Capture final : public LC3CompatCheck {
public:
    std::unordered_set<std::uint32_t> seen;
    bool duplicate = false;
    void addSortEntsTable(const DRW_SortEntsTable& x) override {
        if (!seen.insert(x.handle).second) { duplicate = true; return; }
        std::cout << x.handle << ' ' << x.parentHandle << ' ' << x.m_blockOwnerHandle
                  << ' ' << x.hasCompleteDwgEntries() << ' ' << x.m_sortHandles.size();
        for (auto h : x.m_sortHandles) std::cout << ' ' << h;
        std::cout << ' ' << x.m_entityHandles.size();
        for (auto h : x.m_entityHandles) std::cout << ' ' << h;
        std::cout << '\n';
    }
};
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    Capture capture;
    dwgR reader(argv[1]);
    if (!reader.read(&capture, false) || capture.duplicate) return 3;
    return std::cout ? 0 : 4;
}
