// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"

#include <string>

namespace {
struct LayerSource final : LC3CompatCheck {
    LayerSource(dwgRW& output, bool rgb) : writer(output), hasRgb(rgb) {}
    dwgRW& writer;
    bool hasRgb;
    DRW_Layer defaults, explicitLayer, rgbLayer;
    bool ok = true;

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeLayers() override {
        defaults.name = "WitnessDefault";
        explicitLayer.name = "WitnessExplicit";
        explicitLayer.flags = 7;
        explicitLayer.color = 5;
        explicitLayer.plotF = false;
        explicitLayer.lWeight = DRW_LW_Conv::width07;
        ok = writer.addLayer(&defaults) && writer.addLayer(&explicitLayer);
        if (ok && hasRgb) {
            rgbLayer.name = "WitnessRgb";
            rgbLayer.color = 256;
            rgbLayer.color24 = 0x123456;
            ok = writer.addLayer(&rgbLayer);
        }
    }
};
}

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    const DRW::Version versions[] = {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                    DRW::AC1024, DRW::AC1027, DRW::AC1032};
    const char* names[] = {"AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"};
    for (unsigned i = 0; i < 6; ++i) {
        const auto path = std::string(argv[1]) + "/" + names[i] + ".dwg";
        dwgRW writer(path.c_str());
        LayerSource source(writer, i != 0);
        if (!writer.write(&source, versions[i], true) || !source.ok)
            return 1;
    }
}
