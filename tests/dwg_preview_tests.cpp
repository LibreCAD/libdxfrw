// SPDX-License-Identifier: GPL-2.0-or-later
#include "libdwgr.h"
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
    return 0;
}
