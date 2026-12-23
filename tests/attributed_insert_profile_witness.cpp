// SPDX-License-Identifier: GPL-2.0-or-later
#include "geometry_display_profile.h"
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "libdxfrw.h"
#include <iomanip>
#include <type_traits>
#include <vector>

namespace {
using namespace geometry_profile;
constexpr const char *blockName = "PROFILE_BLOCK";
#ifdef LIBDXFRW_ATTDEF_PROFILE
constexpr bool withDefinitions = true;
#else
constexpr bool withDefinitions = false;
#endif

DRW_Insert makeInsert(unsigned i) {
    DRW_Insert e;
    e.name = blockName;
    e.basePoint = {double(i * 10 + 1), double(i * 3 + 2), double(i + 1)};
    e.xscale = i == 0 ? 1 : i == 1 ? 2 : 0.5;
    e.yscale = i == 0 ? 1 : i == 1 ? 3 : 0.75;
    e.zscale = i == 0 ? 1 : i == 1 ? 4 : 1.25;
    e.angle = i == 0 ? 0 : i == 1 ? 0.5 : 1.25;
    if (i == 1)
        e.extPoint = {0, 1, 0};
    style(e, i);
    for (unsigned j = 0; j < (i == 0 ? 2u : i == 1 ? 1u : 0u); ++j) {
        auto a = std::make_shared<DRW_Attrib>();
        a->tag = j == 0 ? "ID" : "NOTE";
        a->text = i == 0 ? (j == 0 ? "A1" : "first") : "B2";
        a->basePoint = {double(10 * i + j + 2), double(3 * i + j + 3), 0};
        a->secPoint = a->basePoint;
        a->height = 0.5 + 0.25 * (i + j);
        a->angle = 15.0 + 5.0 * (i + j);
        a->style = "STANDARD";
        e.attlist.push_back(a);
    }
    return e;
}
DRW_Attdef makeDefinition(unsigned i) {
    DRW_Attdef d;
    d.tag = i == 0 ? "ID" : "NOTE";
    d.text = i == 0 ? "DEFAULT" : "memo";
    d.prompt = i == 0 ? "Identifier" : "Note";
    d.basePoint = {double(i + 2), double(i + 3), 0};
    d.secPoint = d.basePoint;
    d.height = 0.5 + 0.25 * i;
    d.angle = 15 + 5 * i;
    d.style = "STANDARD";
    d.attribFlags = i == 0 ? 0 : 4;
    return d;
}
DRW_Line makeLine() {
    DRW_Line line;
    line.basePoint = {1, 2, 3};
    line.secPoint = {4, 5, 6};
    return line;
}
template <class Writer> struct Source : LC3CompatCheck {
    Writer &writer;
    bool accepted = true;
    explicit Source(Writer &w) : writer(w) {}
    void writeHeader(DRW_Header &h) override { h.vars.clear(); }
    void writeBlockRecords() override {
        if constexpr (std::is_same_v<Writer, dxfRW>)
            accepted = writer.writeBlockRecord(blockName) && accepted;
    }
    void writeBlocks() override {
        if constexpr (std::is_same_v<Writer, dxfRW>) {
            DRW_Block block;
            block.name = blockName;
            accepted = writer.writeBlock(&block) && accepted;
            auto line = makeLine();
            accepted = writer.writeLine(&line) && accepted;
            if (withDefinitions) {
                for (unsigned i = 0; i < 2; ++i) {
                    auto definition = makeDefinition(i);
                    accepted = writer.writeAttdef(&definition) && accepted;
                }
            }
            accepted = writer.writeBlockEnd() && accepted;
        } else {
            auto h = writer.defineBlock(blockName, DRW_Coord{});
            accepted = h != 0 && accepted;
            if (!h || !writer.beginBlockContent(h)) {
                accepted = false;
                return;
            }
            auto line = makeLine();
            accepted = writer.writeLine(&line) && accepted;
            if (withDefinitions) {
                for (unsigned i = 0; i < 2; ++i) {
                    auto definition = makeDefinition(i);
                    accepted = writer.writeAttdef(&definition) && accepted;
                }
            }
            accepted = writer.endBlockContent() && accepted;
        }
    }
    void writeEntities() override {
        for (unsigned i = 0; i < 3; ++i) {
            auto e = makeInsert(i);
            accepted = writer.writeInsert(&e) && accepted;
        }
    }
};
struct Capture final : LC3CompatCheck, DRW_DxfSparseMaterialRawPolicy, Report {
    bool wantsDxfSparseMaterialRawCapture() const noexcept override { return true; }
    bool inBlock = false;
    unsigned blocks = 0, lines = 0;
    DRW_Block block;
    DRW_Line line;
    std::vector<DRW_Insert> entries;
    std::vector<DRW_Attdef> definitions;
    void addBlock(const DRW_Block &b) override {
        inBlock = b.name == blockName;
        if (inBlock) {
            ++blocks;
            block = b;
        }
    }
    void endBlock() override { inBlock = false; }
    void addLine(const DRW_Line &l) override {
        if (inBlock) {
            ++lines;
            line = l;
            std::cout << "L";
            coord(l.basePoint);
            coord(l.secPoint);
            std::cout << '\n';
        }
    }
    void addAttDef(const DRW_Attdef &d) override {
        if (inBlock)
            definitions.push_back(d);
    }
    void addInsert(const DRW_Insert &e) override {
        entries.push_back(e);
    }
    void report() const {
        std::cout << "B " << blocks << ' ' << lines << '\n';
        for (const auto &d : definitions) {
            std::cout << "D " << d.tag << ' ' << d.text << ' ' << d.prompt;
            coord(d.basePoint);
            std::cout << ' ' << d.height << ' ' << d.angle << ' ' << d.style << ' '
                      << unsigned(d.attribFlags) << '\n';
        }
        for (const auto &e : entries) {
            std::cout << "I " << e.name;
            coord(e.basePoint);
            std::cout << ' ' << e.xscale << ' ' << e.yscale << ' ' << e.zscale << ' ' << e.angle
                      << ' ' << e.colcount << ' ' << e.rowcount << ' ' << e.colspace << ' '
                      << e.rowspace;
            coord(e.extPoint);
            common(e);
            for (const auto& a : e.attlist) {
                if (!a) { std::cout << "invalid\n"; continue; }
                std::cout << "A " << a->tag << ' ' << a->text;
                coord(a->basePoint);
                std::cout << ' ' << a->height << ' ' << a->angle << ' ' << a->style << '\n';
            }
        }
    }
};
struct Project final : Source<dxfRW> {
    std::vector<DRW_Insert> &entries;
    DRW_Block block;
    DRW_Line line;
    std::vector<DRW_Attdef> &definitions;
    Project(dxfRW &w, Capture &c)
        : Source(w), entries(c.entries), block(c.block), line(c.line), definitions(c.definitions) {}
    void writeBlocks() override {
        block.handle = DRW::NoHandle;
        block.parentHandle = DRW::NoHandle;
        line.handle = DRW::NoHandle;
        line.parentHandle = DRW::NoHandle;
        accepted = writer.writeBlock(&block) && accepted;
        accepted = writer.writeLine(&line) && accepted;
        for (auto &definition : definitions) {
            definition.handle = DRW::NoHandle;
            definition.parentHandle = DRW::NoHandle;
            accepted = writer.writeAttdef(&definition) && accepted;
        }
        accepted = writer.writeBlockEnd() && accepted;
    }
    void writeEntities() override {
        for (auto &e : entries) {
            e.handle = DRW::NoHandle;
            e.parentHandle = DRW::NoHandle;
            e.blockRecH = {};
            e.seqendH = {};
            e.attribHandles.clear();
            e.seqEndEntity.reset();
            for (auto& a : e.attlist) {
                if (!a) { accepted = false; continue; }
                a->handle = DRW::NoHandle;
                a->parentHandle = DRW::NoHandle;
            }
            accepted = writer.writeInsert(&e) && accepted;
        }
    }
};
} // namespace
int main(int argc, char **argv) {
    std::cout << std::setprecision(17);
    if (argc == 3 && std::string(argv[1]) == "--write-dwg") {
        for (std::size_t i = 0; i < versions.size(); ++i) {
            auto path = std::string(argv[2]) + "/" + names[i] + ".dwg";
            dwgRW w(path.c_str());
            Source<dwgRW> s(w);
            if (!w.write(&s, versions[i], true) || !s.accepted)
                return 1;
        }
        return 0;
    }
    if (argc == 3 &&
        (std::string(argv[1]) == "--read-dwg" || std::string(argv[1]) == "--read-dxf")) {
        Capture c;
        bool ok;
        if (std::string(argv[1]) == "--read-dwg") {
            dwgR r(argv[2]);
            ok = r.read(&c, false);
        } else {
            dxfRW r(argv[2]);
            ok = r.read(&c, false);
        }
        c.report();
        return ok && c.entries.size() == 3 && c.blocks == 1 && c.lines == 1
            && c.definitions.size() == (withDefinitions ? 2u : 0u) ? 0 : 1;
    }
    if (argc == 6 && std::string(argv[1]) == "--project-dxf") {
        auto v = versionFor(argv[2]);
        if (v == DRW::UNKNOWNV)
            return 2;
        Capture c;
        dxfRW r(argv[3]), w(argv[4]);
        if (!r.read(&c, false) || c.entries.size() != 3 || c.blocks != 1 || c.lines != 1 || c.definitions.size() != (withDefinitions ? 2u : 0u))
            return 1;
        Project p(w, c);
        return w.write(&p, v, std::string(argv[5]) == "binary") && p.accepted ? 0 : 1;
    }
    return 2;
}
