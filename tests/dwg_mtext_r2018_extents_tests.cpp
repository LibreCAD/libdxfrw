// SPDX-License-Identifier: GPL-2.0-or-later
#include "libdwgr.h"
#include "entities/drw_entities_detail.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "lc3_compat_check.cpp"

#include <chrono>
#include <filesystem>
#include <iostream>

namespace {
DRW_MText sample() {
    DRW_MText t;
    t.text = "asymmetric extents";
    t.height = 2.5;
    t.widthscale = 42.0;
    t.m_r2018IsNotAnnotative = true;
    t.m_r2018Version = 1;
    t.m_r2018DefaultFlag = true;
    t.m_r2018Attachment = 4;
    t.m_r2018XAxisDir = {1, 0, 0};
    t.m_r2018InsertionPoint = {11, 12, 13};
    t.m_r2018RectWidth = 42;
    t.m_r2018RectHeight = 19;
    t.m_r2018ExtentsWidth = 37;
    t.m_r2018ExtentsHeight = 9;
    t.m_r2018ColumnType = 2;
    t.m_r2018ColumnCount = 2;
    t.m_r2018ColumnWidth = 16;
    t.m_r2018ColumnGutter = 3;
    t.m_r2018ColumnHeights = {7, 8};
    return t;
}

bool wireOrder() {
    const auto source = sample();
    dwgBufferW output;
    if (!drw_detail::writeR2018MTextContext(output, source)) return false;
    output.putBitLong(1234); // field after the context
    const auto& bytes = output.data();
    dwgBuffer input(bytes.data(), bytes.size());
    const auto direction = [&] (double x, double y, double z) {
        const auto p = input.get3BitDouble();
        return p.x == x && p.y == y && p.z == z;
    };
    return input.getBit() == 1 && input.getBitShort() == 1
        && input.getBit() == 1 && input.getBitLong() == 4
        && direction(1, 0, 0) && direction(11, 12, 13)
        && input.getBitDouble() == 42 && input.getBitDouble() == 19
        && input.getBitDouble() == 37 && input.getBitDouble() == 9
        && input.getBitShort() == 2 && input.getBitLong() == 2
        && input.getBitDouble() == 16 && input.getBitDouble() == 3
        && input.getBit() == 0 && input.getBit() == 0
        && input.getBitDouble() == 7 && input.getBitDouble() == 8
        && input.getBitLong() == 1234 && input.isGood();
}

class Author final : public LC3CompatCheck {
public:
    explicit Author(dwgRW& writer) : writer_(writer) {}
    void writeTextstyles() override {
        DRW_Textstyle style;
        style.name = "ISO3098";
        if (writer_.addTextstyle(&style)) style_ = style.handle;
        style.name = "NESTED_STYLE";
        style.handle = 0;
        if (writer_.addTextstyle(&style)) nestedStyle_ = style.handle;
    }
    void writeBlocks() override {
        block_ = writer_.defineBlock("SPACING", DRW_Coord{}, 0);
        if (!block_ || !style_ || !nestedStyle_ || !writer_.beginBlockContent(block_)) return;
        DRW_Attdef definition;
        definition.tag = "DEFINITION";
        definition.text = "fallback";
        definition.prompt = "prompt";
        definition.height = 2.5;
        definition.styleH.ref = style_;
        definition.m_attributeType = 4;
        definition.mtext = std::make_unique<DRW_MText>();
        definition.mtext->text = "embedded definition";
        definition.mtext->height = 2.5;
        definition.mtext->styleH.ref = nestedStyle_;
        definitionOk_ = writer_.writeAttdef(&definition) && writer_.endBlockContent();
    }
    void writeEntities() override {
        auto t = sample();
        DRW_Line line;
        line.basePoint = {21, 22, 23};
        line.secPoint = {31, 32, 33};
        DRW_Insert insert;
        insert.name = "SPACING";
        insert.blockRecH.ref = block_;
        for (std::uint16_t style : {0u, 1u, 2u}) {
            auto attribute = std::make_shared<DRW_Attrib>();
            attribute->tag = "TAG" + std::to_string(style);
            attribute->text = "fallback";
            attribute->height = 2.5;
            attribute->styleH.ref = style_;
            attribute->m_attributeType = 2;
            attribute->mtext = std::make_unique<DRW_MText>();
            attribute->mtext->text = "embedded" + std::to_string(style);
            attribute->mtext->height = 2.5;
            attribute->mtext->styleH.ref = nestedStyle_;
            attribute->mtext->linespacingStyle = style;
            attribute->mtext->interlin = 1.25;
            insert.attlist.push_back(attribute);
        }
        ok = definitionOk_ && writer_.writeMText(&t) && writer_.writeInsert(&insert)
            && writer_.writeLine(&line);
    }
    bool finalizeDwgWrite() override { return ok; }
    bool ok = false;
private:
    dwgRW& writer_;
    std::uint32_t block_ = 0;
    std::uint32_t style_ = 0;
    std::uint32_t nestedStyle_ = 0;
    bool definitionOk_ = false;
};

class Reader final : public LC3CompatCheck {
public:
    void addMText(const DRW_MText& t) override {
        ++texts;
        correct = t.text == "asymmetric extents"
            && t.m_r2018IsNotAnnotative && t.m_r2018Attachment == 4
            && t.m_r2018XAxisDir.x == 1 && t.m_r2018InsertionPoint.z == 13
            && t.m_r2018RectWidth == 42 && t.m_r2018RectHeight == 19
            && t.m_r2018ExtentsWidth == 37 && t.m_r2018ExtentsHeight == 9
            && t.m_r2018ColumnType == 2 && t.m_r2018ColumnCount == 2
            && t.m_r2018ColumnHeights == std::vector<double>({7, 8});
        if (!correct)
            std::cerr << "extents read: width=" << t.m_r2018ExtentsWidth
                      << " height=" << t.m_r2018ExtentsHeight << '\n';
    }
    void addAttDef(const DRW_Attdef& definition) override {
        if (definition.tag == "DEFINITION" && definition.style == "ISO3098"
            && definition.mtext && definition.mtext->style == "NESTED_STYLE"
            && definition.mtext->text == "embedded definition")
            ++definitions;
    }
    void addInsert(const DRW_Insert& insert) override {
        if (insert.attlist.size() != 3) return;
        for (std::size_t i = 0; i < insert.attlist.size(); ++i) {
            const auto& attribute = insert.attlist[i];
            if (!attribute || !attribute->mtext
                || attribute->style != "ISO3098"
                || attribute->mtext->style != "NESTED_STYLE"
                || attribute->mtext->linespacingStyle != i
                || attribute->mtext->interlin != 1.25
                || attribute->mtext->text != "embedded" + std::to_string(i))
                return;
        }
        ++spacingGroups;
    }
    void addLine(const DRW_Line& line) override {
        if (line.basePoint.x == 21 && line.secPoint.z == 33) ++lines;
    }
    int texts = 0;
    int spacingGroups = 0;
    int definitions = 0;
    int lines = 0;
    bool correct = false;
};
}

int main(int argc, char** argv) {
    if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--output")) return 2;
    if (!wireOrder()) { std::cerr << "R2018 context wire order failed\n"; return 1; }
    const auto path = argc == 3 ? std::filesystem::path(argv[2])
        : std::filesystem::temp_directory_path()
            / ("mtext-extents-" + std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count()) + ".dwg");
    if (std::filesystem::exists(path)) return 2;
    struct Cleanup {
        std::filesystem::path path;
        bool remove;
        ~Cleanup() { if (remove) { std::error_code e; std::filesystem::remove(path, e); } }
    } cleanup{path, argc == 1};
    dwgRW writer(path.string().c_str());
    Author author(writer);
    if (!writer.write(&author, DRW::AC1032, true) || !author.ok) return 1;
    dwgRW reader(path.string().c_str());
    Reader capture;
    return reader.read(&capture, false) && capture.texts == 1
        && capture.lines == 1 && capture.spacingGroups == 1 && capture.definitions == 1 && capture.correct ? 0 : 1;
}
