// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "intern/dwgutil.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {

void integer(std::vector<std::uint8_t>& bytes, std::uint32_t value, unsigned size) {
    for (unsigned i = 0; i < size; ++i)
        bytes.push_back(static_cast<std::uint8_t>(value >> (8u * i)));
}

void string32(std::vector<std::uint8_t>& bytes, const std::string& value, bool wide) {
    integer(bytes, static_cast<std::uint32_t>((value.size() + 1u) * (wide ? 4u : 1u)), 4u);
    for (unsigned char character : value) {
        bytes.push_back(character);
        if (wide) bytes.insert(bytes.end(), 3u, 0u);
    }
    bytes.insert(bytes.end(), wide ? 4u : 1u, 0u);
}

// ODA v5.4.1 section 17, with enough dependencies to span data pages.
DRW_RawDwgSection dependencies(DRW::Version version) {
    DRW_RawDwgSection section;
    section.m_name = "AcDb:FileDepList";
    section.m_version = version;
    section.m_encoding = 1;
    section.m_encrypted = 2;
    section.m_maxSize = 0x7400;
    auto& data = section.m_data;
    const bool wide = version >= DRW::AC1021;
    integer(data, 2, 4);
    string32(data, "Acad:Image", wide);
    string32(data, "Acad:Text", wide);
    integer(data, 600, 4);
    for (unsigned i = 0; i < 600; ++i) {
        string32(data, "assets/file-" + std::to_string(i) + ".dat", wide);
        string32(data, "/drawing/assets", wide);
        string32(data, "fingerprint-" + std::to_string(i), wide);
        string32(data, "version-" + std::to_string(i), wide);
        integer(data, i % 2u, 4);
        integer(data, 123456u + i, 4);
        integer(data, 1024u + i, 4);
        integer(data, i % 2u, 2);
        integer(data, 1, 4);
    }
    return section;
}

// Edit the generated fixture's first filename without changing its wire size.
bool editFirstFilename(DRW_RawDwgSection& section) {
    const bool wide = section.m_version >= DRW::AC1021;
    std::vector<std::uint8_t> original;
    string32(original, "assets/file-0.dat", wide);
    auto found = std::search(section.m_data.begin(), section.m_data.end(),
                             original.begin(), original.end());
    if (found == section.m_data.end()) return false;
    const auto offset = 4u + std::string("assets/file-").size() * (wide ? 4u : 1u);
    *(found + static_cast<std::ptrdiff_t>(offset)) = 'X';
    return true;
}

struct Writer final : LC3CompatCheck {
    explicit Writer(dwgRW& writer, DRW_RawDwgSection section)
        : writer(writer), section(std::move(section)) {}
    void writeObjects() override {
        auto invalid = section;
        invalid.m_version = DRW::UNKNOWNV;
        controls = !writer.writeRawDwgSection(&invalid);
        invalid = section;
        invalid.m_encrypted = 1;
        controls = !writer.writeRawDwgSection(&invalid) && controls;
        invalid.m_encrypted = 3;
        controls = !writer.writeRawDwgSection(&invalid) && controls;
        invalid = section;
        invalid.m_encrypted = 0;
        invalid.m_name = "AcDb:Signature";
        controls = !writer.writeRawDwgSection(&invalid) && controls;
        invalid.m_name = "AcDb:Security";
        controls = !writer.writeRawDwgSection(&invalid) && controls;
        accepted = writer.writeRawDwgSection(&section);
        controls = !writer.writeRawDwgSection(&section) && controls;
        if (fail || !accepted) writer.markDwgWriteFailure();
    }
    dwgRW& writer;
    DRW_RawDwgSection section;
    bool controls = true, accepted = false, fail = false;
};

struct Reader final : LC3CompatCheck {
    void addRawDwgSection(const DRW_RawDwgSection& section) override {
        if (section.m_name == "AcDb:FileDepList") {
            ++count;
            observed = section;
        }
    }
    unsigned count = 0;
    DRW_RawDwgSection observed;
};

bool readSection(const std::string& path, DRW_RawDwgSection& section) {
    dwgRW input(path.c_str());
    Reader reader;
    if (!input.read(&reader, false) || reader.count != 1u) return false;
    section = std::move(reader.observed);
    return true;
}

// Some producers count the physical 32-byte header in a stored page's uSize.
// Retain the checksum and descriptor checks when accepting this layout.
bool checkStoredPageEnvelope(const std::filesystem::path& dir, DRW::Version version) {
    const auto path = (dir / "stored-envelope.dwg").string();
    auto section = dependencies(version);
    section.m_maxSize = 128;
    section.m_data.clear();
    integer(section.m_data, 1, 4);
    string32(section.m_data, "Acad:FileDepEnvelope", version >= DRW::AC1021);
    integer(section.m_data, 0, 4);
    dwgRW output(path.c_str());
    Writer writer(output, section);
    if (!output.write(&writer, version, false) || !writer.accepted) return false;
    std::ifstream input(path, std::ios::binary);
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
    input.close();
    const auto put32 = [](std::uint8_t* p, std::uint32_t v) {
        for (unsigned i = 0; i < 4; ++i) p[i] = static_cast<std::uint8_t>(v >> (8u * i));
    };
    const auto get32 = [](const std::uint8_t* p) {
        return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8u)
            | (std::uint32_t(p[2]) << 16u) | (std::uint32_t(p[3]) << 24u);
    };
    std::size_t matches = 0;
    for (std::size_t pos = 0; pos + 160 <= bytes.size(); ++pos) {
        if (!std::equal(section.m_data.begin(), section.m_data.end(), bytes.begin() + pos + 32))
            continue;
        std::uint8_t hdr[32];
        std::copy_n(bytes.data() + pos, 32, hdr);
        dwgCompressor::decrypt18Hdr(hdr, 32, pos);
        if (get32(hdr) != 0x4163043bu || get32(hdr + 8) != 128u
            || get32(hdr + 12) != 128u || get32(hdr + 16) != 0u) continue;
        ++matches;
        put32(hdr + 12, 160u);
        const auto dataChecksum = get32(hdr + 28);
        put32(hdr + 24, 0);
        put32(hdr + 24, dwgUtil::checksum18(dataChecksum, hdr, 32));
        dwgCompressor::decrypt18Hdr(hdr, 32, pos);
        std::copy_n(hdr, 32, bytes.data() + pos);
    }
    if (matches != 1) return false;
    { std::ofstream file(path, std::ios::binary | std::ios::trunc);
      file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size()); }
    DRW_RawDwgSection observed;
    return readSection(path, observed) && observed.m_data == section.m_data;
}

bool checkVersion(const std::filesystem::path& dir, DRW::Version version,
                  std::uint64_t descriptorFlag) {
    const auto source = (dir / "source.dwg").string();
    const auto copy = (dir / "copy.dwg").string();
    const std::string sentinel = "prior destination";
    { std::ofstream file(source, std::ios::binary); file << sentinel; }
    dwgRW output(source.c_str());
    Writer writer(output, dependencies(version));
    writer.section.m_encrypted = descriptorFlag;
    writer.fail = true;
    if (output.write(&writer, version, false) || !writer.accepted || !writer.controls) {
        std::cerr << "initial refusal accepted=" << writer.accepted << " controls=" << writer.controls << '\n';
        return false;
    }
    { std::ifstream file(source, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(file), {}) != sentinel) return false; }
    writer.fail = false;
    writer.accepted = false;
    const auto other = version == DRW::AC1018 ? DRW::AC1021 : DRW::AC1018;
    if (output.write(&writer, other, false) || writer.accepted) return false;
    { std::ifstream file(source, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(file), {}) != sentinel) return false; }
    writer.accepted = false;
    if (!output.write(&writer, version, false) || !writer.accepted || !writer.controls) {
        std::cerr << "retry error=" << output.getError() << " accepted=" << writer.accepted << " controls=" << writer.controls << '\n';
        return false;
    }
    DRW_RawDwgSection observed, replay;
    if (!readSection(source, observed) || observed.m_version != version
        || observed.m_encrypted != writer.section.m_encrypted
        || observed.m_data != writer.section.m_data) {
        std::cerr << "read mismatch marker=" << observed.m_encrypted << " bytes=" << observed.m_data.size() << '\n';
        return false;
    }
    dwgRW copyOutput(copy.c_str());
    Writer copyWriter(copyOutput, observed);
    if (!(copyOutput.write(&copyWriter, version, false) && copyWriter.accepted
        && copyWriter.controls && readSection(copy, replay)
        && replay.m_version == version && replay.m_data == observed.m_data)) return false;
    if (!editFirstFilename(observed)) return false;
    Writer editWriter(copyOutput, observed);
    return copyOutput.write(&editWriter, version, false) && editWriter.accepted
        && editWriter.controls && readSection(copy, replay) && replay.m_data == observed.m_data;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 4 && std::string(argv[1]) == "--generate") {
        const std::string name = argv[2];
        const auto version = name == "AC1018" ? DRW::AC1018 : name == "AC1021" ? DRW::AC1021
            : name == "AC1024" ? DRW::AC1024 : name == "AC1027" ? DRW::AC1027
            : name == "AC1032" ? DRW::AC1032 : DRW::UNKNOWNV;
        if (version == DRW::UNKNOWNV) return 2;
        dwgRW output(argv[3]);
        Writer writer(output, dependencies(version));
        return output.write(&writer, version, false) && writer.accepted && writer.controls ? 0 : 1;
    }
    if (argc == 4 && (std::string(argv[1]) == "--replay" || std::string(argv[1]) == "--edit"
                      || std::string(argv[1]) == "--extract")) {
        DRW_RawDwgSection section;
        if (!readSection(argv[2], section)) return 1;
        if (std::string(argv[1]) == "--extract") {
            std::ofstream bytes(argv[3], std::ios::binary);
            bytes.write(reinterpret_cast<const char*>(section.m_data.data()),
                        static_cast<std::streamsize>(section.m_data.size()));
            return bytes ? 0 : 1;
        }
        if (std::string(argv[1]) == "--edit" && !editFirstFilename(section)) return 1;
        dwgRW output(argv[3]);
        Writer writer(output, section);
        return output.write(&writer, section.m_version, false)
            && writer.accepted && writer.controls ? 0 : 1;
    }
    if (argc != 1) return 2;
    const auto dir = std::filesystem::temp_directory_path() /
        ("libdxfrw-filedep-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!std::filesystem::create_directory(dir)) return 2;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
    } cleanup{dir};
    for (const auto version : {DRW::AC1018, DRW::AC1024})
        if (!checkStoredPageEnvelope(dir, version)) {
            std::cerr << "FileDepList stored envelope failed for version " << version << '\n';
            return 1;
        }
    for (const auto version : {DRW::AC1018, DRW::AC1021, DRW::AC1024,
                               DRW::AC1027, DRW::AC1032}) {
        for (const std::uint64_t flag : {0u, 2u}) {
            if (!checkVersion(dir, version, flag)) {
                std::cerr << "FileDepList failed for version " << version << " flag " << flag << '\n';
                return 1;
            }
        }
    }
    return 0;
}
