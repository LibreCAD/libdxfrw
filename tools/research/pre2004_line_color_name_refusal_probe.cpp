// SPDX-License-Identifier: GPL-2.0-or-later
// Generated ordinary LINE controls; no native or producer claim.
#include "../../tests/lc3_compat_check.cpp"
#include "dx_iface.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace {
const std::string kColorName = "Palette$Blue";
const std::string kSentinel = "prior destination bytes\n";
class DerivedLine final : public DRW_Line {};
class Author final : public LC3CompatCheck {
public:
    Author(dxfRW& target, unsigned route) : writer(target), mode(route) {
        for (auto* line : {&plain, static_cast<DRW_Line*>(&derived)}) {
            line->basePoint = DRW_Coord(1, 2, 3);
            line->secPoint = DRW_Coord(4, 5, 6);
            line->color = 3;
        }
    }
    DRW_Line* selected() { return mode >= 2u ? static_cast<DRW_Line*>(&derived) : &plain; }
    void writeEntities() override {
        if (mode % 2u) { DRW_Point* base = selected(); emitted = writer.writePoint(base); }
        else emitted = writer.writeLine(selected());
    }
    bool finalizeDxfWrite() override { return emitted; }
    dxfRW& writer;
    unsigned mode;
    DRW_Line plain;
    DerivedLine derived;
    bool emitted = false;
};
class Reader final : public LC3CompatCheck {
public:
    void addLine(const DRW_Line& line) override {
        ++count;
        name = line.colorName;
        valid = line.color == 3 && line.color24 == -1
            && line.basePoint.x == 1 && line.basePoint.y == 2 && line.basePoint.z == 3
            && line.secPoint.x == 4 && line.secPoint.y == 5 && line.secPoint.z == 6;
    }
    unsigned count = 0;
    bool valid = false;
    std::string name;
};
bool seed(const std::filesystem::path& path) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    return f && static_cast<bool>(f << kSentinel);
}
bool preserved(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    return f && std::string(std::istreambuf_iterator<char>(f), {}) == kSentinel;
}
bool readLine(const std::filesystem::path& path, const std::string& name) {
    dxfRW reader(path.string().c_str());
    Reader sink;
    return reader.read(&sink, false) && sink.count == 1u && sink.valid && sink.name == name;
}
const char* revision(DRW::Version v) {
    return v == DRW::AC1009 ? "r12" : v == DRW::AC1014 ? "r14"
        : v == DRW::AC1015 ? "r2000" : "r2004";
}
const char* textPolicy(bool lossless) { return lossless ? "lossless" : "compatible"; }
bool sourceIntact(const DRW_Line& line, const std::string& name) {
    return line.eType == DRW::LINE && line.colorName == name && line.color24 == -1
        && line.color == 3 && line.basePoint.x == 1 && line.basePoint.y == 2
        && line.basePoint.z == 3 && line.secPoint.x == 4 && line.secPoint.y == 5
        && line.secPoint.z == 6 && line.handle == DRW::NoHandle;
}
bool direct(const std::filesystem::path& root) {
    for (const bool binary : {false, true}) for (const bool lossless : {false, true}) {
        for (unsigned route = 0; route < 4u; ++route) {
            const auto path = root / (std::string("direct-") + (binary ? "binary-" : "ascii-")
                + textPolicy(lossless) + "-route" + std::to_string(route) + ".dxf");
            dxfRW writer(path.string().c_str());
            if (lossless) writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
            Author author(writer, route);
            for (const auto version : {DRW::AC1009, DRW::AC1014, DRW::AC1015}) {
                author.selected()->colorName = kColorName;
                author.emitted = false;
                if (!seed(path) || writer.write(&author, version, binary) || author.emitted
                    || !preserved(path) || !sourceIntact(*author.selected(), kColorName)) return false;
                author.selected()->colorName.clear();
                author.emitted = false;
                if (!writer.write(&author, version, binary) || !author.emitted
                    || !sourceIntact(*author.selected(), "") || !readLine(path, "")) return false;
                const auto kept = root / (std::string("direct-") + (binary ? "binary-" : "ascii-")
                    + textPolicy(lossless) + "-route" + std::to_string(route)
                    + "-" + revision(version) + "-corrected.dxf");
                std::filesystem::copy_file(path, kept, std::filesystem::copy_options::overwrite_existing);
            }
            author.selected()->colorName = kColorName;
            author.emitted = false;
            if (!writer.write(&author, DRW::AC1018, binary) || !author.emitted
                || !sourceIntact(*author.selected(), kColorName) || !readLine(path, kColorName)) return false;
            const auto kept = root / (std::string("direct-") + (binary ? "binary-" : "ascii-")
                + textPolicy(lossless) + "-route" + std::to_string(route) + "-r2004.dxf");
            std::filesystem::copy_file(path, kept, std::filesystem::copy_options::overwrite_existing);
            if (route == 0u) {
                author.plain.eType = DRW::POINT;
                author.plain.colorName.clear();
                author.emitted = false;
                if (!seed(path) || writer.write(&author, DRW::AC1018, binary)
                    || author.emitted || !preserved(path) || author.plain.eType != DRW::POINT) return false;
                author.plain.eType = DRW::LINE;
                author.emitted = false;
                if (!writer.write(&author, DRW::AC1018, binary) || !author.emitted
                    || !readLine(path, "")) return false;
            }
        }
    }
    return true;
}
bool adapter(const std::filesystem::path& root) {
    const auto sourceFile = root / "adapter-source.dxf";
    {
        std::ofstream source(sourceFile, std::ios::binary | std::ios::trunc);
        source << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n"
                  "0\nSECTION\n2\nENTITIES\n0\nLINE\n100\nAcDbEntity\n8\n0\n62\n3\n"
                  "430\nPalette$Blue\n100\nAcDbLine\n10\n1\n20\n2\n30\n3\n"
                  "11\n4\n21\n5\n31\n6\n0\nENDSEC\n0\nEOF\n";
        if (!source) return false;
    }
    for (const bool binary : {false, true}) for (const bool strict : {false, true})
        for (const bool lossless : {false, true}) {
            dx_iface codec;
            dx_data data;
            if (!codec.fileImport(sourceFile.string(), &data, false)
                || !data.mBlock || data.mBlock->ent.size() != 1u) return (std::cerr << "adapter failed at " << __LINE__ << " binary=" << binary << " strict=" << strict << " lossless=" << lossless << "\n", false);
            auto* line = dynamic_cast<DRW_Line*>(data.mBlock->ent.front());
            if (!line || line->eType != DRW::LINE || line->colorName != kColorName
                || line->color24 != -1 || line->color != 3) return (std::cerr << "adapter failed at " << __LINE__ << " binary=" << binary << " strict=" << strict << " lossless=" << lossless << "\n", false);
            const auto policy = lossless ? DRW::DxfTextWritePolicy::RequireLossless
                                         : DRW::DxfTextWritePolicy::Compatible;
            const auto inputPolicy = strict ? dx_dxfSourceTextPolicy::RequireValidSource
                                            : dx_dxfSourceTextPolicy::Compatible;
            const auto proxyPolicy = strict ? dx_dxfProxyGraphicsPolicy::FailIfNotPreserved
                                            : dx_dxfProxyGraphicsPolicy::Compatible;
            const auto completeness = strict ? dx_dwgReadCompletenessPolicy::RequireComplete
                                             : dx_dwgReadCompletenessPolicy::Legacy;
            for (const auto version : {DRW::AC1009, DRW::AC1014, DRW::AC1015}) {
                const auto path = root / (std::string("adapter-") + (binary ? "binary-" : "ascii-")
                    + (strict ? "strict-" : "compatible-") + textPolicy(lossless)
                    + "-" + revision(version) + "-corrected.dxf");
                if (!seed(path) || codec.fileExport(path.string(), version, binary, &data, false,
                    strict, inputPolicy, policy, proxyPolicy, completeness) || !preserved(path)
                    || line->colorName != kColorName || line->color != 3 || line->color24 != -1) return (std::cerr << "adapter failed at " << __LINE__ << " binary=" << binary << " strict=" << strict << " lossless=" << lossless << "\n", false);
                line->colorName.clear();
                if (!codec.fileExport(path.string(), version, binary, &data, false,
                    strict, inputPolicy, policy, proxyPolicy, completeness) || !readLine(path, "")) return (std::cerr << "adapter failed at " << __LINE__ << " binary=" << binary << " strict=" << strict << " lossless=" << lossless << "\n", false);
                line->colorName = kColorName;
            }
            const auto modern = root / (std::string("adapter-") + (binary ? "binary-" : "ascii-")
                + (strict ? "strict-" : "compatible-") + textPolicy(lossless) + "-r2004.dxf");
            if (!codec.fileExport(modern.string(), DRW::AC1018, binary, &data, false,
                strict, inputPolicy, policy, proxyPolicy, completeness) || !readLine(modern, kColorName)) return (std::cerr << "adapter failed at " << __LINE__ << " binary=" << binary << " strict=" << strict << " lossless=" << lossless << "\n", false);
        }
    return true;
}
} // namespace
int main(int argc, char** argv) {
    if (argc != 2 || !std::filesystem::is_directory(argv[1])) return 2;
    const auto root = std::filesystem::path(argv[1]);
    if (!direct(root)) { std::cerr << "direct/refusal/retry failed\n"; return 1; }
    if (!adapter(root)) { std::cerr << "adapter/refusal/retry failed\n"; return 1; }
    std::cout << "PASS: direct/base/derived, public-tag mismatch, compatible/strict adapter, both text policies and both encodings\n";
}
