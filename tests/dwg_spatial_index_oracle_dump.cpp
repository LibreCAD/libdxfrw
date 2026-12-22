// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "intern/dwgbufferw.h"
#include <iomanip>
#include <iostream>
class Capture final : public LC3CompatCheck {
public:
    unsigned count = 0;
    void addSpatialIndex(const DRW_SpatialIndex& index) override {
        ++count;
        struct Probe : DRW_SpatialIndex {
            explicit Probe(const DRW_SpatialIndex& value) : DRW_SpatialIndex(value) {}
            using DRW_SpatialIndex::encodeDwg;
        } probe(index);
        dwgBufferW body, handles;
        bool ok = probe.encodeDwg(DRW::AC1014, &body, nullptr, &handles);
        std::cout << index.handle << ' ' << index.parentHandle << ' '
                  << index.timestamp1 << ' ' << index.timestamp2 << ' '
                  << index.reactorHandles.size() << ' ' << ok << ' '
                  << body.bitCount() << ' ';
        for (auto b : body.data()) std::cout << std::hex << std::setw(2) << std::setfill('0') << unsigned(b);
        std::cout << std::dec << '\n';
    }
};
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    Capture capture;
    dwgR reader(argv[1]);
    return reader.read(&capture, false) && capture.count == 1 ? 0 : 3;
}
