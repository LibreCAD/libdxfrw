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

class GeneratedSource final : public LC3CompatCheck {
public:
    explicit GeneratedSource(dwgRW& output) : writer(output) {}
    dwgRW& writer;
    bool ok = true;
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeVports() override {
        for (unsigned i = 0; i < 3; ++i) {
            DRW_ViewportEntityHeader header;
            header.handle = 0x1000u + i;
            header.parentHandle = 0x0Bu;
            header.name = i == 1 ? "1" : "";
            header.isOn = i != 0;
            header.previousViewportEntityHeaderHandle = i == 1 ? 0x1002u : 0u;
            ok = writer.addViewportEntityHeader(&header) && ok;
        }
    }
};
}

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--generate") {
        dwgRW writer(argv[2]);
        GeneratedSource source(writer);
        return writer.write(&source, DRW::AC1015, true) && source.ok ? 0 : 3;
    }
    if (argc != 2)
        return 2;
    Capture capture;
    dwgR reader(argv[1]);
    if (!reader.read(&capture, false) || capture.duplicate)
        return 3;
    return std::cout ? 0 : 4;
}
