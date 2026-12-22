// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
struct Source final : LC3CompatCheck {
    Source(dwgRW& output, bool compound) : writer(output), useCompound(compound) {}
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeEntities() override {
        if (useCompound) {
            DRW_Polyline poly;
            poly.handle = 0x100u;
            poly.addVertex(DRW_Vertex(1, 2, 0, 0));
            poly.addVertex(DRW_Vertex(3, 4, 0, 0));
            poly.vertlist[0]->handle = 0x101u;
            poly.vertlist[1]->handle = 0x102u;
            ok = writer.writePolyline(&poly);
            collision = poly.dwgSeqEndHandle() + 1u;
        } else {
            DRW_Line line;
            line.handle = 0x100u;
            line.secPoint = {1, 2, 0};
            ok = writer.writeLine(&line);
            collision = line.handle + 1u;
        }
    }
    void writeObjects() override {
        // This unrelated object occupies the slot immediately after the
        // final entity or its SEQEND.
        DRW_Dictionary dictionary;
        dictionary.handle = collision;
        dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        ok = ok && writer.writeDictionary(&dictionary);
    }
    dwgRW& writer;
    bool useCompound;
    bool ok = false;
    std::uint32_t collision = 0;
};

struct Capture final : LC3CompatCheck {
    void addPolyline(const DRW_Polyline& poly) override {
        ++polylines;
        valid = poly.handle == 0x100u && poly.vertlist.size() == 2
            && poly.vertlist[0]->handle == 0x101u
            && poly.vertlist[1]->handle == 0x102u
            && poly.vertlist[0]->parentHandle == poly.handle
            && poly.vertlist[1]->parentHandle == poly.handle
            && poly.vertlist[0]->basePoint.x == 1
            && poly.vertlist[1]->basePoint.x == 3
            && poly.dwgSeqEndHandle() + 1u == collision;
    }
    void addDictionary(const DRW_Dictionary& dictionary) override {
        if (dictionary.handle == collision) ++matches;
    }
    std::uint32_t collision = 0;
    int polylines = 0, matches = 0;
    bool valid = false;
};
} // namespace

int main(int argc, char** argv) {
    if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--witness"))
        return 2;
    const auto dir = std::filesystem::temp_directory_path() /
        ("dwg-link-slots-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!std::filesystem::create_directory(dir)) return 2;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
    } cleanup{dir};

    for (const bool compound : {true, false}) {
        const auto path = (dir / (compound ? "compound.dwg" : "implicit.dwg")).string();
        { std::ofstream prior(path, std::ios::binary); prior << "prior"; }
        dwgRW writer(path.c_str());
        Source source(writer, compound);
        const bool written = writer.write(&source, DRW::AC1015, true);
        if (!source.ok || written != compound
            || source.collision != (compound ? 0x104u : 0x101u)) return 1;
        if (!compound) {
            std::ifstream prior(path, std::ios::binary);
            if (std::string(std::istreambuf_iterator<char>(prior), {}) != "prior")
                return 1;
            continue;
        }
        Capture capture;
        capture.collision = source.collision;
        dwgRW reader(path.c_str());
        if (!reader.read(&capture, false) || capture.polylines != 1
            || !capture.valid || capture.matches != 1) return 1;
        if (argc == 3) {
            std::error_code error;
            if (!std::filesystem::copy_file(path, argv[2], error)) return 1;
        }
    }
    std::cout << "AC1015 explicit compound links and implicit collision PASS\n";
    return 0;
}
