// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "libdxfrw.h"

#include <iomanip>
#include <iostream>
#include <string>

namespace {
void configureDash(DRW_LType& dash) {
    dash.name = "WitnessDash";
    dash.desc = "Dash 10 gap 5";
    dash.size = 2;
    dash.length = 15.0;
    dash.path = {10.0, -5.0};
}
void configureLayer(DRW_Layer& layer, unsigned profile) {
    if (profile == 0) {
        layer.name = "WitnessDefault";
    } else if (profile == 1) {
        layer.name = "WitnessExplicit";
        layer.lineType = "WitnessDash";
        layer.flags = 7;
        layer.color = 5;
        layer.plotF = false;
        layer.lWeight = DRW_LW_Conv::width07;
    } else {
        layer.name = "WitnessRgb";
        layer.color = 256;
        layer.color24 = 0x123456;
    }
}
struct LayerSource final : LC3CompatCheck {
    LayerSource(dwgRW& output, bool rgb) : writer(output), hasRgb(rgb) {}
    dwgRW& writer;
    bool hasRgb;
    DRW_Layer defaults, explicitLayer, rgbLayer;
    DRW_LType dash;
    bool ok = true;

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeLTypes() override {
        configureDash(dash);
        ok = writer.addLType(&dash) && ok;
    }
    void writeLayers() override {
        configureLayer(defaults, 0);
        configureLayer(explicitLayer, 1);
        ok = writer.addLayer(&defaults) && writer.addLayer(&explicitLayer);
        if (ok && hasRgb) {
            configureLayer(rgbLayer, 2);
            ok = writer.addLayer(&rgbLayer);
        }
    }
};
struct DxfSource final : LC3CompatCheck {
    DxfSource(dxfRW& output, bool rgb) : writer(output), hasRgb(rgb) {}
    dxfRW& writer;
    bool hasRgb;
    bool accepted = false;
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeLTypes() override {
        DRW_LType dash;
        configureDash(dash);
        accepted = writer.writeLineType(&dash);
    }
    void writeLayers() override {
        DRW_Layer layer;
        for (unsigned i = 0; i < (hasRgb ? 3u : 2u); ++i) {
            layer.reset();
            configureLayer(layer, i);
            accepted = writer.writeLayer(&layer) && accepted;
        }
    }
    bool finalizeDxfWrite() override { return accepted; }
};
struct LTypeCapture final : LC3CompatCheck {
    unsigned count = 0;
    void addLType(const DRW_LType& value) override {
        if (value.name != "WitnessDash") return;
        ++count;
        std::cout << std::setprecision(17) << value.handle << '\t' << value.parentHandle
                  << '\t' << value.name << '\t' << value.desc << '\t' << value.flags
                  << '\t' << value.size << '\t' << value.length << '\t' << value.alignment;
        for (double element : value.path) std::cout << '\t' << element;
        std::cout << '\n';
    }
};
struct LayerCapture final : LC3CompatCheck {
    unsigned count = 0;
    void addLayer(const DRW_Layer& layer) override {
        if (layer.name.compare(0, 7, "Witness") != 0) return;
        ++count;
        std::cout << layer.name << '\t' << layer.handle << '\t' << layer.parentHandle
                  << '\t' << layer.flags << '\t' << layer.color << '\t' << layer.color24
                  << '\t' << layer.plotF << '\t' << int(layer.lWeight)
                  << '\t' << layer.lineType << '\n';
    }
};
}

int main(int argc, char** argv) {
    if (argc == 4 && std::string(argv[1]) == "--write-dxf") {
        dxfRW writer(argv[2]);
        const std::string name(argv[3]);
        const DRW::Version version = name == "AC1015" ? DRW::AC1015
            : name == "AC1018" ? DRW::AC1018 : name == "AC1021" ? DRW::AC1021
            : name == "AC1024" ? DRW::AC1024 : name == "AC1027" ? DRW::AC1027
            : name == "AC1032" ? DRW::AC1032 : DRW::UNKNOWNV;
        if (version == DRW::UNKNOWNV) return 2;
        DxfSource source(writer, version != DRW::AC1015);
        return writer.write(&source, version, false) && source.accepted ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--read-dxf-layer") {
        LayerCapture capture;
        dxfRW reader(argv[2]);
        return reader.read(&capture, false) && capture.count >= 1 ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--read-dxf") {
        LTypeCapture capture;
        dxfRW reader(argv[2]);
        return reader.read(&capture, false) && capture.count == 1 ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--read-ltype") {
        LTypeCapture capture;
        dwgR reader(argv[2]);
        return reader.read(&capture, false) && capture.count == 1 ? 0 : 1;
    }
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
