// SPDX-License-Identifier: GPL-2.0-or-later
#include "libdwgr.h"
#include "libdxfrw.h"
#include "test_scratch.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {
class PreviewWriter : public DRW_Interface {
public:
    dwgRW* writer = nullptr;
    std::vector<DRW_DwgPreviewChunk> chunks;
    bool controls = false;
    void writeDwgClasses() override {
        auto invalid = chunks;
        invalid.clear();
        const bool empty = writer->writeDwgFilePreview(invalid);
        invalid = {{1u, {1u}}};
        const bool noImage = writer->writeDwgFilePreview(invalid);
        invalid.assign(256u, {2u, {1u}});
        const bool tooMany = writer->writeDwgFilePreview(invalid);
        invalid = {{7u, {1u}}};
        const bool unknown = writer->writeDwgFilePreview(invalid);
        const bool accepted = writer->writeDwgFilePreview(chunks);
        const bool duplicate = writer->writeDwgFilePreview(chunks);
        controls = !empty && !noImage && !tooMany && !unknown
            && accepted && !duplicate;
    }
    void addHeader(const DRW_Header*) override {}
    void addLType(const DRW_LType&) override {}
    void addLayer(const DRW_Layer&) override {}
    void addDimStyle(const DRW_Dimstyle&) override {}
    void addVport(const DRW_Vport&) override {}
    void addTextStyle(const DRW_Textstyle&) override {}
    void addAppId(const DRW_AppId&) override {}
    void addBlock(const DRW_Block&) override {}
    void setBlock(int) override {}
    void endBlock() override {}
    void addPoint(const DRW_Point&) override {}
    void addLine(const DRW_Line&) override {}
    void addRay(const DRW_Ray&) override {}
    void addXline(const DRW_Xline&) override {}
    void addArc(const DRW_Arc&) override {}
    void addCircle(const DRW_Circle&) override {}
    void addEllipse(const DRW_Ellipse&) override {}
    void addLWPolyline(const DRW_LWPolyline&) override {}
    void addPolyline(const DRW_Polyline&) override {}
    void addSpline(const DRW_Spline*) override {}
    void addKnot(const DRW_Entity&) override {}
    void addInsert(const DRW_Insert&) override {}
    void addTrace(const DRW_Trace&) override {}
    void add3dFace(const DRW_3Dface&) override {}
    void addSolid(const DRW_Solid&) override {}
    void addMText(const DRW_MText&) override {}
    void addText(const DRW_Text&) override {}
    void addDimAlign(const DRW_DimAligned*) override {}
    void addDimLinear(const DRW_DimLinear*) override {}
    void addDimRadial(const DRW_DimRadial*) override {}
    void addDimDiametric(const DRW_DimDiametric*) override {}
    void addDimAngular(const DRW_DimAngular*) override {}
    void addDimAngular3P(const DRW_DimAngular3p*) override {}
    void addDimOrdinate(const DRW_DimOrdinate*) override {}
    void addLeader(const DRW_Leader*) override {}
    void addHatch(const DRW_Hatch*) override {}
    void addViewport(const DRW_Viewport&) override {}
    void addImage(const DRW_Image*) override {}
    void linkImage(const DRW_ImageDef*) override {}
    void addComment(const char*) override {}
    void writeHeader(DRW_Header&) override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeObjects() override {}
    void writeAppId() override {}
};

using Bytes = std::vector<std::uint8_t>;
constexpr std::array<std::uint8_t, 16> start{{0x1F, 0x25, 0x6D, 0x07, 0xD4, 0x36, 0x28, 0x28, 0x9D,
                                              0x57, 0xCA, 0x3F, 0x9D, 0x44, 0x10, 0x2B}};
constexpr std::array<std::uint8_t, 16> end{{0xE0, 0xDA, 0x92, 0xF8, 0x2B, 0xC9, 0xD7, 0xD7, 0x62,
                                            0xA8, 0x35, 0xC0, 0x62, 0xBB, 0xEF, 0xD4}};

void put32(Bytes &bytes, std::size_t offset, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i)
        bytes[offset + i] = static_cast<std::uint8_t>(value >> (8u * i));
}

Bytes fixture() {
    Bytes bytes(64u, 0u);
    const std::string version = "AC1015";
    std::copy(version.begin(), version.end(), bytes.begin());
    put32(bytes, 13u, 64u);
    bytes[19] = 0x1E; // ANSI_1252
    bytes.insert(bytes.end(), start.begin(), start.end());
    bytes.resize(84u);
    put32(bytes, 80u, 24u); // count, two directory entries and five data bytes
    bytes.push_back(2u);
    bytes.push_back(1u);
    bytes.resize(94u);
    put32(bytes, 86u, 103u);
    put32(bytes, 90u, 2u);
    bytes.push_back(2u);
    bytes.resize(103u);
    put32(bytes, 95u, 105u);
    put32(bytes, 99u, 3u);
    bytes.insert(bytes.end(), {0xAA, 0xBB, 0x42, 0x4D, 0x01});
    bytes.insert(bytes.end(), end.begin(), end.end());
    return bytes;
}

bool write(const std::string &path, const Bytes &bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    return out.good();
}

bool dump(const char *path) {
    dwgR reader(path);
    std::vector<DRW_DwgPreviewChunk> chunks;
    if (!reader.getPreview(chunks))
        return false;
    for (const auto &chunk : chunks) {
        std::cout << unsigned(chunk.code) << ' ' << std::hex << std::setfill('0');
        for (auto byte : chunk.data)
            std::cout << std::setw(2) << unsigned(byte);
        std::cout << std::dec << '\n';
    }
    return true;
}
} // namespace

int main(int argc, char **argv) {
    if (argc == 3 && std::string(argv[1]) == "--dump")
        return dump(argv[2]) ? 0 : 1;
    if ((argc == 4 || argc == 5) && std::string(argv[1]) == "--replay") {
        dwgR source(argv[2]);
        PreviewWriter adapter;
        if (!source.getPreview(adapter.chunks))
            return 1;
        dwgRW writer(argv[3]);
        adapter.writer = &writer;
        DRW::Version version = DRW::AC1015;
        if (argc == 5) {
            const std::string name(argv[4]);
            if (name == "AC1018") version = DRW::AC1018;
            else if (name == "AC1021") version = DRW::AC1021;
            else if (name == "AC1024") version = DRW::AC1024;
            else if (name == "AC1027") version = DRW::AC1027;
            else if (name == "AC1032") version = DRW::AC1032;
            else return 1;
        }
        return writer.write(&adapter, version, false) && adapter.controls ? 0 : 1;
    }
    if (argc != 1)
        return 2;
    std::error_code error;
    const auto dir = libdxfrw_test::reserveTestScratch(std::filesystem::temp_directory_path(),
                                                       "dwg-preview", error);
    if (error || dir.empty())
        return 3;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{dir};
    const std::string path = (dir / "preview.dwg").string();
    const Bytes valid = fixture();
    if (!write(path, valid))
        return 4;
    dwgR reader(path.c_str());
    std::vector<DRW_DwgPreviewChunk> chunks;
    if (!reader.getPreview() || !reader.getPreview(chunks) || chunks.size() != 2u ||
        chunks[0].code != 1u || chunks[0].data != Bytes({0xAA, 0xBB}) || chunks[1].code != 2u ||
        chunks[1].data != Bytes({0x42, 0x4D, 0x01}))
        return 5;
    std::vector<Bytes> invalid;
    auto bad = valid;
    bad[64] ^= 1u;
    invalid.push_back(bad);
    bad = valid;
    put32(bad, 80u, 1u);
    invalid.push_back(bad);
    bad = valid;
    put32(bad, 80u, 0xFFFFFFFFu);
    invalid.push_back(bad);
    bad = valid;
    bad[84] = 0u;
    invalid.push_back(bad);
    bad = valid;
    put32(bad, 95u, 104u);
    invalid.push_back(bad);
    bad = valid;
    put32(bad, 99u, 100u);
    invalid.push_back(bad);
    bad = valid;
    bad[108] ^= 1u;
    invalid.push_back(bad);
    bad = valid;
    bad.pop_back();
    invalid.push_back(bad);
    bad = valid;
    bad[94] = 1u;
    invalid.push_back(bad);
    bad = valid;
    bad[94] = 0u;
    invalid.push_back(bad);
    for (const auto &bytes : invalid) {
        if (!write(path, bytes))
            return 6;
        chunks = {{9u, {0x55u}}};
        if (reader.getPreview(chunks) || chunks.size() != 1u || chunks[0].code != 9u ||
            chunks[0].data != Bytes({0x55}) || reader.getPreview())
            return 7;
    }
    if (!write(path, valid) || !reader.getPreview(chunks) || chunks.size() != 2u)
        return 8;
    const auto expected = chunks;
    const std::string output = (dir / "written.dwg").string();
    dwgRW writer(output.c_str());
    PreviewWriter adapter;
    adapter.writer = &writer;
    adapter.chunks = expected;
    if (!writer.write(&adapter, DRW::AC1015, false) || !adapter.controls)
        return 9;
    dwgR result(output.c_str());
    if (!result.getPreview(chunks) || chunks.size() != expected.size() ||
        !result.read(&adapter, false))
        return 10;
    for (std::size_t i = 0; i < chunks.size(); ++i)
        if (chunks[i].code != expected[i].code || chunks[i].data != expected[i].data)
            return 11;
    for (const auto version : {DRW::AC1018, DRW::AC1021, DRW::AC1024,
                               DRW::AC1027, DRW::AC1032}) {
        const auto output = (dir / (std::to_string(int(version)) + ".dwg")).string();
        dwgRW other(output.c_str());
        PreviewWriter adapter;
        adapter.writer = &other;
        adapter.chunks = expected;
        if (version >= DRW::AC1027) adapter.chunks.back().code = 6u;
        const bool written = other.write(&adapter, version, false);
        if (!written || !adapter.controls) {
            std::cerr << "preview write failed version=" << int(version)
                      << " written=" << written << " controls=" << adapter.controls << '\n';
            return 12;
        }
        dwgR replay(output.c_str());
        if (!replay.getPreview(chunks) || chunks.size() != adapter.chunks.size()
            || !replay.read(&adapter, false))
            return 13;
        for (std::size_t i = 0; i < chunks.size(); ++i)
            if (chunks[i].code != adapter.chunks[i].code
                || chunks[i].data != adapter.chunks[i].data)
                return 14;
    }
    return 0;
}
