// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <memory>

class CompoundOwnerWriter final : public LC3CompatCheck {
public:
    CompoundOwnerWriter(dwgRW& output, int year) : output_(output), year_(year) {}

    void writeBlocks() override {
        block_ = output_.defineBlock("COMPOUND_OWNER", DRW_Coord{}, 0);
    }

    void writeEntities() override {
        DRW_Insert insert;
        insert.name = "COMPOUND_OWNER";
        insert.blockRecH.ref = block_;
        for (int i = 0; i < 2; ++i) {
            auto attribute = std::make_shared<DRW_Attrib>();
            attribute->tag = i ? "SECOND" : "FIRST";
            attribute->text = i ? "two" : "one";
            attribute->basePoint = DRW_Coord(i + 1.0, 2.0, 0.0);
            attribute->height = 2.5;
            insert.attlist.push_back(attribute);
        }
        inserted_ = block_ != 0 && output_.writeInsert(&insert);
        if (year_ <= 2010) {
            DRW_Polyline polyline;
            for (int i = 0; i < 3; ++i) {
                auto vertex = std::make_shared<DRW_Vertex>();
                vertex->basePoint = DRW_Coord(i + 2.0, i + 3.0, 0.0);
                polyline.vertlist.push_back(vertex);
            }
            polyline_ = output_.writePolyline(&polyline);
        } else {
            polyline_ = true;
        }
        DRW_Line line;
        line.basePoint = DRW_Coord(0.0, 0.0, 0.0);
        line.secPoint = DRW_Coord(1.0, 1.0, 0.0);
        following_ = output_.writeLine(&line);
    }

    bool complete() const { return inserted_ && polyline_ && following_; }

private:
    dwgRW& output_;
    int year_;
    std::uint32_t block_ = 0;
    bool inserted_ = false;
    bool polyline_ = false;
    bool following_ = false;
};

int main(int argc, char** argv) {
    if (argc != 3)
        return 2;
    const int year = std::stoi(argv[2]);
    DRW::Version version;
    switch (year) {
    case 2000: version = DRW::AC1015; break;
    case 2004: version = DRW::AC1018; break;
    case 2007: version = DRW::AC1021; break;
    case 2010: version = DRW::AC1024; break;
    case 2013: version = DRW::AC1027; break;
    case 2018: version = DRW::AC1032; break;
    default: return 2;
    }
    dwgRW output(argv[1]);
    CompoundOwnerWriter source(output, year);
    return output.write(&source, version, true) && source.complete() ? 0 : 1;
}
