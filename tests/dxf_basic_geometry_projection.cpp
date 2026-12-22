// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"

#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace {
// Project geometry into a new drawing with fresh identities and layer records.
struct Projection final : LC3CompatCheck {
    explicit Projection(dxfRW& destination) : output(destination) {}
    dxfRW& output;
    std::vector<std::function<bool()>> entities;
    bool accepted = true;

    template<class T>
    void retain(const T& source, bool (dxfRW::*write)(T*)) {
        T entity(source);
        entity.handle = 0;
        entity.parentHandle = 0;
        entities.emplace_back([this, entity, write]() mutable {
            return (output.*write)(&entity);
        });
    }

    void addLine(const DRW_Line& p) override { retain(p, &dxfRW::writeLine); }
    void addPoint(const DRW_Point& p) override { retain(p, &dxfRW::writePoint); }
    void addCircle(const DRW_Circle& p) override { retain(p, &dxfRW::writeCircle); }
    void addArc(const DRW_Arc& p) override { retain(p, &dxfRW::writeArc); }
    void addEllipse(const DRW_Ellipse& p) override { retain(p, &dxfRW::writeEllipse); }
    void addRay(const DRW_Ray& p) override { retain(p, &dxfRW::writeRay); }
    void addXline(const DRW_Xline& p) override { retain(p, &dxfRW::writeXline); }
    void addSolid(const DRW_Solid& p) override { retain(p, &dxfRW::writeSolid); }
    void add3dFace(const DRW_3Dface& p) override { retain(p, &dxfRW::write3dface); }

    void writeLayers() override {
        for (const char* name : {"GEOM_A", "GEOM_B"}) {
            DRW_Layer layer;
            layer.name = name;
            accepted = output.writeLayer(&layer) && accepted;
        }
    }
    void writeEntities() override {
        for (auto& write : entities) accepted = write() && accepted;
    }
};

DRW::Version versionFor(const std::string& name) {
    const std::pair<const char*, DRW::Version> versions[] = {
        {"AC1015", DRW::AC1015}, {"AC1018", DRW::AC1018},
        {"AC1021", DRW::AC1021}, {"AC1024", DRW::AC1024},
        {"AC1027", DRW::AC1027}, {"AC1032", DRW::AC1032}};
    for (const auto& version : versions)
        if (name == version.first) return version.second;
    return DRW::UNKNOWNV;
}
}

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    const auto version = versionFor(argv[1]);
    const std::string encoding(argv[2]);
    if (version == DRW::UNKNOWNV || (encoding != "ascii" && encoding != "binary")) return 2;
    dxfRW input(argv[3]), output(argv[4]);
    Projection projection(output);
    const bool read = input.read(&projection, false);
    if (!read || input.getSourceVersion() != version || projection.entities.size() != 18) {
        std::cerr << "read=" << read << " version=" << int(input.getSourceVersion())
                  << " entities=" << projection.entities.size() << '\n';
        return 1;
    }
    const bool written = output.write(&projection, version, encoding == "binary");
    if (!written || !projection.accepted)
        std::cerr << "written=" << written << " accepted=" << projection.accepted << '\n';
    return written && projection.accepted ? 0 : 1;
}
