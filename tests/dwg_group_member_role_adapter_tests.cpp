// SPDX-License-Identifier: GPL-2.0-or-later
// Generated AC1015 GROUP member-role mutation through the real DXF adapter.
#include "lc3_compat_check.cpp"
#include "dx_iface.h"
#include "libdwgr.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {
class Author final : public LC3CompatCheck {
public:
    explicit Author(dwgRW& writer) : writer_(writer) {}
    void writeDwgClasses() override {
        ok &= writer_.registerDwgGroupDictionaryEntry("ROLE_PROBE", 0x700u);
    }
    void writeEntities() override {
        DRW_Line line; line.handle = 0x701u;
        line.basePoint = {11, 12, 0}; line.secPoint = {21, 22, 0};
        ok &= writer_.writeLine(&line);
    }
    void writeObjects() override {
        DRW_Group group; group.handle = 0x700u;
        group.parentHandle = DRW::DwgAcadGroupDictionaryHandle;
        group.name = "ROLE_PROBE"; group.m_description = "role test";
        group.m_entityHandles = {0x701u}; ok &= writer_.writeGroup(&group);
    }
    bool ok = true;
private:
    dwgRW& writer_;
};
std::vector<std::uint8_t> read(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), {}};
}
bool write(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return stream.good();
}
std::uint16_t crc16(const std::uint8_t* begin, std::size_t size) {
    std::uint16_t crc = 0xc0c1u;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= begin[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = static_cast<std::uint16_t>((crc >> 1) ^ ((crc & 1u) ? 0xa001u : 0u));
    }
    return crc;
}
bool makeWrongRole(std::vector<std::uint8_t>& bytes) {
    // Complete locally authored AC1015 GROUP frame (including size and CRC).
    // Refuse a changed wire profile rather than mutate an unproven span.
    const std::vector<std::uint8_t> frame = {0x1d,0x00,0x52,0x2d,0x80,0x00,0x00,0x00,0x81,0xc0,0x29,0x0a,0x72,0x6f,0x6c,0x65,0x20,0x74,0x65,0x73,0x74,0x00,0x90,0x14,0x05,0x04,0x34,0x01,0x48,0x1c,0x04,0xc9,0x4a};
    const auto at = std::search(bytes.begin(), bytes.end(), frame.begin(), frame.end());
    if (at == bytes.end() || std::search(at + 1, bytes.end(), frame.begin(), frame.end()) != bytes.end())
        return false;
    const auto offset = static_cast<std::size_t>(at - bytes.begin());
    if (crc16(bytes.data() + offset, 31) != 0x4ac9u) return false;
    // The member token begins at body bit 206: H(5,2,0x701).
    const std::size_t bit = (offset + 2u) * 8u + 206u;
    std::uint32_t token = 0;
    for (std::size_t i = 0; i < 24; ++i)
        token = (token << 1) | ((bytes[(bit+i)/8u] >> (7u-(bit+i)%8u)) & 1u);
    if (token != 0x520701u) return false;
    // Replace only role 5 (hard pointer) with 3 (hard owner).
    for (std::size_t i = 0; i < 4; ++i) {
        const std::size_t b = bit + i;
        const auto mask = static_cast<std::uint8_t>(0x80u >> (b % 8u));
        if ((3u >> (3u-i)) & 1u) bytes[b/8u] |= mask;
        else bytes[b/8u] &= static_cast<std::uint8_t>(~mask);
    }
    const auto crc = crc16(bytes.data() + offset, 31);
    bytes[offset+31] = static_cast<std::uint8_t>(crc);
    bytes[offset+32] = static_cast<std::uint8_t>(crc >> 8);
    return true;
}
bool exportMode(dx_iface& adapter, dx_data& data, const std::filesystem::path& path,
                bool binary, dx_dwgReadCompletenessPolicy policy) {
    return adapter.fileExport(path.string(), DRW::AC1021, binary, &data, false, false,
        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
        dx_dxfProxyGraphicsPolicy::Compatible, policy);
}
}
int main() {
    const auto dir = std::filesystem::temp_directory_path() / ("group-role-adapter-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directories(dir, ec) || ec) return 1;
    struct Cleanup {std::filesystem::path path; ~Cleanup() {std::error_code e; std::filesystem::remove_all(path,e);}} cleanup{dir};
    const auto valid = dir / "valid.dwg", bad = dir / "bad.dwg", out = dir / "out.dxf";
    dwgRW writer(valid.string().c_str()); Author author(writer);
    if (!writer.write(&author, DRW::AC1015, true) || !author.ok) return 2;
    const auto original = read(valid); auto mutation = original;
    if (!makeWrongRole(mutation) || !write(bad, mutation)) return 3;
    dx_iface reader, adapter; dx_data invalid, corrected;
    if (!reader.fileImport(bad.string(), &invalid, false) ||
        !invalid.dwgReadOutcome.standardObjectCaptureFailed || !invalid.groups.empty()) return 4;
    const std::vector<std::uint8_t> sentinel{'s','e','n','t','i','n','e','l'};
    for (const bool binary : {false, true}) {
        for (const auto policy : {dx_dwgReadCompletenessPolicy::RequireComplete,
                                  dx_dwgReadCompletenessPolicy::AllowPartial}) {
            if (!write(out, sentinel) || exportMode(adapter, invalid, out, binary, policy) || read(out) != sentinel)
                return 5;
        }
    }
    if (!reader.fileImport(valid.string(), &corrected, false) ||
        corrected.dwgReadOutcome.standardObjectCaptureFailed || corrected.groups.size() != 1u ||
        corrected.groups.front().m_entityHandles != std::vector<std::uint32_t>{0x701u}) return 6;
    for (const bool binary : {false, true}) {
        if (!write(out, sentinel) || !exportMode(adapter, corrected, out, binary,
                                                 dx_dwgReadCompletenessPolicy::AllowPartial) || read(out) == sentinel)
            return 7;
        dx_iface verifier; dx_data reopened;
        if (!verifier.fileImport(out.string(), &reopened, false) || reopened.groups.size() != 1u ||
            reopened.groups.front().m_entityHandles.size() != 1u || reopened.mBlock == nullptr) return 8;
        std::size_t matchingLines = 0;
        for (const auto* entity : reopened.mBlock->ent)
            if (entity && entity->eType == DRW::LINE &&
                entity->handle == reopened.groups.front().m_entityHandles.front()) ++matchingLines;
        if (matchingLines != 1u) return 8;
    }
    if (read(valid) != original || read(bad) != mutation) return 9;
    std::cout << "GROUP wrong-role strict/partial refusal and corrected partial retry passed\n";
}
