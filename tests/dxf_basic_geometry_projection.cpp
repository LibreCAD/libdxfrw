// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"
#include "libdwgr.h"
#include <type_traits>

#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace {
// Project geometry into a new drawing with fresh identities and layer records.
template<class Writer>
struct Projection final : LC3CompatCheck {
    explicit Projection(Writer& destination) : output(destination) {}
    Writer& output;
    std::vector<std::function<bool()>> entities;
    bool accepted = true;

    template<class T>
    void retain(const T& source, bool (Writer::*write)(T*)) {
        T entity(source);
        entity.handle = 0;
        entity.parentHandle = 0;
        entities.emplace_back([this, entity, write]() mutable {
            return (output.*write)(&entity);
        });
    }

    void addLine(const DRW_Line& p) override { retain(p, &Writer::writeLine); }
    void addPoint(const DRW_Point& p) override { retain(p, &Writer::writePoint); }
    void addCircle(const DRW_Circle& p) override { retain(p, &Writer::writeCircle); }
    void addArc(const DRW_Arc& p) override { retain(p, &Writer::writeArc); }
    void addEllipse(const DRW_Ellipse& p) override { retain(p, &Writer::writeEllipse); }
    void addRay(const DRW_Ray& p) override { retain(p, &Writer::writeRay); }
    void addXline(const DRW_Xline& p) override { retain(p, &Writer::writeXline); }
    void addSolid(const DRW_Solid& p) override { retain(p, &Writer::writeSolid); }
    void add3dFace(const DRW_3Dface& p) override { retain(p, &Writer::write3dface); }

    void writeLayers() override {
        for (const char* name : {"GEOM_A", "GEOM_B"}) {
            DRW_Layer layer;
            layer.name = name;
            bool result;
            if constexpr (std::is_same_v<Writer, dxfRW>)
                result = output.writeLayer(&layer);
            else
                result = output.addLayer(&layer);
            accepted = result && accepted;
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

template<class Writer>
int project(const char* inputPath, const char* outputPath, DRW::Version version, bool binary) {
    dxfRW input(inputPath);
    Writer output(outputPath);
    Projection<Writer> projection(output);
    const bool read = input.read(&projection, false);
    if (!read || input.getSourceVersion() != version || projection.entities.size() != 18) {
        std::cerr << "read=" << read << " version=" << int(input.getSourceVersion())
                  << " entities=" << projection.entities.size() << '\n';
        return 1;
    }
    const bool written = output.write(&projection, version, binary);
    if (!written || !projection.accepted)
        std::cerr << "written=" << written << " accepted=" << projection.accepted << '\n';
    return written && projection.accepted ? 0 : 1;
}

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    const auto version = versionFor(argv[1]);
    const std::string encoding(argv[2]);
    if (version == DRW::UNKNOWNV) return 2;
    if (encoding == "dwg") return project<dwgRW>(argv[3], argv[4], version, true);
    if (encoding != "ascii" && encoding != "binary") return 2;
    return project<dxfRW>(argv[3], argv[4], version, encoding == "binary");
}
