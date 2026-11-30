// SPDX-License-Identifier: GPL-2.0-or-later
// Generated AC1015 GROUP/IDBUFFER role mutations through the real DXF adapter.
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
#include <sstream>
#include <string>
#include <vector>

namespace {
class Author final : public LC3CompatCheck {
public:
    explicit Author(dwgRW& writer, bool idbuffer = false)
        : writer_(writer), idbuffer_(idbuffer) {
        object_.handle = 0x700u;
        object_.parentHandle = DRW::DwgModelSpaceBlockRecordHandle;
        object_.objIds = {0x701u};
    }
    void writeDwgClasses() override {
        if (idbuffer_) ok &= writer_.registerIDBufferObjectClass(&object_);
        else ok &= writer_.registerDwgGroupDictionaryEntry("ROLE_PROBE", 0x700u);
    }
    void writeEntities() override {
        DRW_Line line; line.handle = 0x701u;
        line.basePoint = {11, 12, 0}; line.secPoint = {21, 22, 0};
        ok &= writer_.writeLine(&line);
    }
    void writeObjects() override {
        if (idbuffer_) { ok &= writer_.writeIDBuffer(&object_); return; }
        DRW_Group group; group.handle = 0x700u;
        group.parentHandle = DRW::DwgAcadGroupDictionaryHandle;
        group.name = "ROLE_PROBE"; group.m_description = "role test";
        group.m_entityHandles = {0x701u}; ok &= writer_.writeGroup(&group);
    }
    bool ok = true;
private:
    dwgRW& writer_;
    bool idbuffer_;
    DRW_IDBuffer object_;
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
bool makeWrongRole(std::vector<std::uint8_t>& bytes, bool idbuffer = false) {
    // Complete locally authored AC1015 object frame (including size and CRC).
    // Refuse a changed wire profile rather than mutate an unproven span.
    const std::vector<std::uint8_t> frame = idbuffer
        ? std::vector<std::uint8_t>{0x12,0x00,0x3f,0x40,0x58,0x00,0x00,0x00,0x00,0x81,0xc0,0x28,0x01,0x01,0x41,0x17,0x00,0x42,0x07,0x01,0x02,0x6f}
        : std::vector<std::uint8_t>{0x1d,0x00,0x52,0x2d,0x80,0x00,0x00,0x00,0x81,0xc0,0x29,0x0a,0x72,0x6f,0x6c,0x65,0x20,0x74,0x65,0x73,0x74,0x00,0x90,0x14,0x05,0x04,0x34,0x01,0x48,0x1c,0x04,0xc9,0x4a};
    const auto at = std::search(bytes.begin(), bytes.end(), frame.begin(), frame.end());
    if (at == bytes.end() || std::search(at + 1, bytes.end(), frame.begin(), frame.end()) != bytes.end())
        return false;
    const auto offset = static_cast<std::size_t>(at - bytes.begin());
    const std::size_t crcOffset = frame.size() - 2u;
    if (crc16(bytes.data() + offset, crcOffset) != (idbuffer ? 0x6f02u : 0x4ac9u)) return false;
    // GROUP H(5,2,0x701) at body bit 206; IDBUFFER H(4,2,0x701) at 120.
    const std::size_t bit = (offset + 2u) * 8u + (idbuffer ? 120u : 206u);
    std::uint32_t token = 0;
    for (std::size_t i = 0; i < 24; ++i)
        token = (token << 1) | ((bytes[(bit+i)/8u] >> (7u-(bit+i)%8u)) & 1u);
    if (token != (idbuffer ? 0x420701u : 0x520701u)) return false;
    // Replace only the expected pointer role with 3 (hard owner).
    for (std::size_t i = 0; i < 4; ++i) {
        const std::size_t b = bit + i;
        const auto mask = static_cast<std::uint8_t>(0x80u >> (b % 8u));
        if ((3u >> (3u-i)) & 1u) bytes[b/8u] |= mask;
        else bytes[b/8u] &= static_cast<std::uint8_t>(~mask);
    }
    const auto crc = crc16(bytes.data() + offset, crcOffset);
    bytes[offset+crcOffset] = static_cast<std::uint8_t>(crc);
    bytes[offset+crcOffset+1u] = static_cast<std::uint8_t>(crc >> 8);
    return true;
}
bool exportMode(dx_iface& adapter, dx_data& data, const std::filesystem::path& path,
                bool binary, dx_dwgReadCompletenessPolicy policy) {
    return adapter.fileExport(path.string(), DRW::AC1021, binary, &data, false, false,
        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
        dx_dxfProxyGraphicsPolicy::Compatible, policy);
}
class OutputReader final : public dx_iface {
public:
    void addIDBuffer(const DRW_IDBuffer&) override { ++idbuffers; }
    void addLine(const DRW_Line& line) override { ++lines; dx_iface::addLine(line); }
    int idbuffers = 0, lines = 0;
};
int idbufferControl(const std::filesystem::path& dir) {
    const auto valid = dir / "valid.dwg", bad = dir / "bad.dwg", out = dir / "out.dxf";
    dwgRW writer(valid.string().c_str()); Author author(writer, true);
    if (!writer.write(&author, DRW::AC1015, true) || !author.ok) return 10;
    const auto original = read(valid); auto mutation = original;
    if (!makeWrongRole(mutation, true) || !write(bad, mutation)) return 11;
    dx_iface reader, adapter; dx_data invalid, corrected;
    if (!reader.fileImport(bad.string(), &invalid, false)) return 12;
    const auto& observations = invalid.dwgReadOutcome.observations;
    if (observations.skippedCustomClasses.instances != 1u ||
        observations.skippedUnsupportedObjects.instances != 1u ||
        observations.skippedUnsupportedObjects.retained != 1u ||
        observations.frames.status != DRW_DwgFrameCoverageStatus::FinalizedComplete ||
        observations.entityParseFailures != 0u || observations.objectParseFailures != 0u) return 13;
    const auto& name = observations.skippedUnsupportedObjects.rows[0].name;
    if (name.length != 8u ||
        std::string(name.bytes.begin(), name.bytes.begin() + name.length) != "IDBUFFER") return 13;
    std::ostringstream report;
    dx_iface::reportDwgReadOutcome(report, invalid.dwgReadOutcome);
    if (report.str().find("skippedUnsupportedObjects") == std::string::npos) return 14;
    const std::vector<std::uint8_t> sentinel{'s','e','n','t','i','n','e','l'};
    for (const bool binary : {false, true}) {
        if (!write(out, sentinel) || exportMode(adapter, invalid, out, binary,
                dx_dwgReadCompletenessPolicy::RequireComplete) || read(out) != sentinel) return 15;
        // Explicit partial output may omit this raw-only object, but must not
        // publish a falsely typed or truncated IDBUFFER.
        if (!exportMode(adapter, invalid, out, binary, dx_dwgReadCompletenessPolicy::AllowPartial) ||
            read(out) == sentinel) return 16;
        OutputReader verifier; dx_data reopened;
        if (!verifier.fileImport(out.string(), &reopened, false) || verifier.idbuffers != 0 ||
            verifier.lines != 1) return 17;
    }
    // Reuse both facades with the original frame; the corrected source must no
    // longer report a skipped IDBUFFER. Its partial output remains an omission.
    if (!reader.fileImport(valid.string(), &corrected, false) ||
        corrected.dwgReadOutcome.observations.skippedUnsupportedObjects.instances != 0u ||
        corrected.dwgReadOutcome.observations.skippedCustomClasses.instances != 0u) return 18;
    for (const bool binary : {false, true}) {
        if (!write(out, sentinel) || !exportMode(adapter, corrected, out, binary,
                dx_dwgReadCompletenessPolicy::AllowPartial) || read(out) == sentinel) return 19;
        OutputReader verifier; dx_data reopened;
        if (!verifier.fileImport(out.string(), &reopened, false) || verifier.idbuffers != 0 ||
            verifier.lines != 1) return 20;
    }
    if (read(valid) != original || read(bad) != mutation) return 21;
    std::cout << "IDBUFFER wrong-role strict refusal, explicit partial omission and retry passed\n";
    return 0;
}
}
int main(int argc, char** argv) {
    const auto dir = std::filesystem::temp_directory_path() / ("group-role-adapter-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directories(dir, ec) || ec) return 1;
    struct Cleanup {std::filesystem::path path; ~Cleanup() {std::error_code e; std::filesystem::remove_all(path,e);}} cleanup{dir};
    if (argc == 2 && std::string(argv[1]) == "idbuffer") return idbufferControl(dir);
    if (argc != 1) return 1;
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
