// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "libdxfrw.h"

#include <iomanip>
#include <iostream>
#include <string>

namespace {
void configure(DRW_Textstyle& style, bool explicitStyle) {
    style.name = explicitStyle ? "WitnessStyle" : "WitnessDefault";
    if (!explicitStyle) return;
    style.flags = 4; // vertical text
    style.height = 2.5;
    style.width = 0.75;
    style.oblique = 12.0;
    style.genFlag = 2;
    style.lastHeight = 3.5;
    style.font = "simplex.shx";
    style.bigFont = "bigfont.shx";
}

struct DwgSource final : LC3CompatCheck {
    explicit DwgSource(dwgRW& output) : writer(output) {}
    dwgRW& writer;
    bool ok = true;
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeTextstyles() override {
        DRW_Textstyle style;
        configure(style, false);
        ok = writer.addTextstyle(&style);
        style.reset();
        configure(style, true);
        ok = writer.addTextstyle(&style) && ok;
    }
};
struct DxfSource final : LC3CompatCheck {
    explicit DxfSource(dxfRW& output) : writer(output) {}
    dxfRW& writer;
    bool ok = false;
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeTextstyles() override {
        DRW_Textstyle style;
        configure(style, false);
        ok = writer.writeTextstyle(&style);
        style.reset();
        configure(style, true);
        ok = writer.writeTextstyle(&style) && ok;
    }
    bool finalizeDxfWrite() override { return ok; }
};
struct Capture final : LC3CompatCheck {
    unsigned count = 0;
    void addTextStyle(const DRW_Textstyle& style) override {
        if (style.name.compare(0, 7, "Witness") != 0) return;
        ++count;
        std::cout << std::setprecision(17) << style.name << '\t' << style.handle
                  << '\t' << style.parentHandle << '\t' << style.flags
                  << '\t' << style.height << '\t' << style.width
                  << '\t' << style.oblique << '\t' << style.genFlag
                  << '\t' << style.lastHeight << '\t' << style.font
                  << '\t' << style.bigFont << '\t' << style.xrefBlockHandle.ref << '\n';
    }
};
DRW::Version version(const std::string& name) {
    if (name == "AC1015") return DRW::AC1015;
    if (name == "AC1018") return DRW::AC1018;
    if (name == "AC1021") return DRW::AC1021;
    if (name == "AC1024") return DRW::AC1024;
    if (name == "AC1027") return DRW::AC1027;
    if (name == "AC1032") return DRW::AC1032;
    return DRW::UNKNOWNV;
}
}

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--read-dxf") {
        Capture capture;
        dxfRW reader(argv[2]);
        return reader.read(&capture, false) && capture.count ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--read-dwg") {
        Capture capture;
        dwgR reader(argv[2]);
        return reader.read(&capture, false) && capture.count ? 0 : 1;
    }
    if (argc != 4) return 2;
    const auto v = version(argv[3]);
    if (v == DRW::UNKNOWNV) return 2;
    if (std::string(argv[1]) == "--write-dxf") {
        dxfRW writer(argv[2]);
        DxfSource source(writer);
        return writer.write(&source, v, false) && source.ok ? 0 : 1;
    }
    if (std::string(argv[1]) == "--write-dwg") {
        dwgRW writer(argv[2]);
        DwgSource source(writer);
        return writer.write(&source, v, true) && source.ok ? 0 : 1;
    }
    return 2;
}
