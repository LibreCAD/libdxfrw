// SPDX-License-Identifier: GPL-2.0-or-later
// Dump typed XRECORD payloads for an independent DWG comparison.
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
    void addXRecord(const DRW_XRecord& x) override {
        if (!seen.insert(x.handle).second) { duplicate = true; return; }
        std::cout << "X " << x.handle << ' ' << x.parentHandle << ' ' << x.m_cloning
                  << ' ' << x.m_rawDataValid << ' ' << x.m_dataEntries.size() << '\n';
        for (const auto& v : x.m_dataEntries) {
            std::cout << "V " << v.code() << ' ' << v.type() << ' ';
            switch (v.type()) {
            case DRW_Variant::STRING: {
                const std::string s(v.c_str());
                for (unsigned char c : s) std::cout << std::hex << std::setw(2) << std::setfill('0') << unsigned(c);
                std::cout << std::dec; break;
            }
            case DRW_Variant::BINARY:
                for (auto c : *v.binary()) std::cout << std::hex << std::setw(2) << std::setfill('0') << unsigned(c);
                std::cout << std::dec; break;
            case DRW_Variant::INTEGER: std::cout << v.i_val(); break;
            case DRW_Variant::INTEGER64: std::cout << v.i64_val(); break;
            case DRW_Variant::DOUBLE: std::cout << std::setprecision(17) << v.d_val(); break;
            case DRW_Variant::COORD: {
                const auto c = v.coord();
                std::cout << std::setprecision(17) << c->x << ',' << c->y << ',' << c->z; break;
            }
            default: break;
            }
            std::cout << '\n';
        }
    }
};
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    Capture capture; dwgR reader(argv[1]);
    if (!reader.read(&capture, false) || capture.duplicate) return 3;
    return std::cout ? 0 : 4;
}
