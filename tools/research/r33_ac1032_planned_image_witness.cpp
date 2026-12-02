// SPDX-License-Identifier: GPL-2.0-or-later
// Opt-in selected AC1032 planned IMAGE witness; not a native producer claim.
#include "dx_iface.h"
#include <cstdint>
#include <iostream>
#include <string>

namespace {
constexpr std::uint32_t imageHandle = 0xA71Fu;
constexpr std::uint32_t definitionHandle = 0xA720u;
constexpr std::uint32_t reactorHandle = 0xA721u;
constexpr const char* filename = "version-matrix-image.png";

class ImageAuthor final : public dx_iface {
public:
    ImageAuthor() {
        cData = &data;
        currentBlock = data.mBlock;
        image.handle = imageHandle;
        image.ref = definitionHandle;
        image.m_imageDefReactorHandle = reactorHandle;
        image.m_classVersion = 2;
        image.basePoint = {1., 2., 3.};
        image.secPoint = {1., 0., 0.};
        image.vVector = {0., 1., 0.};
        image.sizeu = 640.; image.sizev = 480.;
        image.clip = 1; image.brightness = 61;
        image.contrast = 72; image.fade = 13;
        image.m_clipBoundaryType = 2;
        image.clipPath = {{0., 0., 0.}, {640., 0., 0.}, {640., 480., 0.}};
        image.clipMode = true;
    }
    void writeEntities() override {
        written = dxfW->writeImage(&image, filename, 9u, definitionHandle) != nullptr;
    }
    void writeObjects() override { dx_iface::writeObjects(); }
    dx_data data;
    DRW_Image image;
    bool written = false;
};
}

int main(int argc, char** argv) {
    if (argc != 3 || (std::string(argv[2]) != "ascii" && std::string(argv[2]) != "binary")) {
        std::cerr << "usage: r33_image_witness OUTPUT ascii|binary\n";
        return 2;
    }
    const bool binary = std::string(argv[2]) == "binary";
    dxfRW writer(argv[1]); ImageAuthor author; author.dxfW = &writer;
    dxfRW::ImageDefinitionPlanEntry plan;
    plan.importGeneration = 9u; plan.sourceHandle = definitionHandle;
    plan.definition.handle = definitionHandle; plan.definition.name = filename;
    plan.definition.imgVersion = 2; plan.definition.u = 640.; plan.definition.v = 480.;
    plan.definition.up = .25; plan.definition.vp = .5;
    plan.definition.loaded = 1; plan.definition.resolution = 5;
    plan.definition.reactorHandles = {reactorHandle};
    DRW_ImageDefinitionReactor reactor;
    reactor.handle = reactorHandle; reactor.parentHandle = imageHandle; reactor.m_classVersion = 2;
    plan.selectedReactors.push_back(reactor);
    const bool ok = writer.setImageDefinitionPlan({plan}) && writer.write(&author, DRW::AC1032, binary) && author.written;
    author.dxfW = nullptr;
    if (!ok) { std::cerr << "selected planned IMAGE export failed\n"; return 1; }
    return 0;
}
