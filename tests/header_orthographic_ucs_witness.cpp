// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"

#include <array>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace {
std::vector<const char*> keys{
    "UCSORGTOP", "UCSORGBOTTOM", "UCSORGLEFT", "UCSORGRIGHT", "UCSORGFRONT", "UCSORGBACK",
    "PUCSORGTOP", "PUCSORGBOTTOM", "PUCSORGLEFT", "PUCSORGRIGHT", "PUCSORGFRONT", "PUCSORGBACK"
};
bool axes = false;
constexpr std::array<DRW::Version, 6> versions{{DRW::AC1015, DRW::AC1018, DRW::AC1021,
    DRW::AC1024, DRW::AC1027, DRW::AC1032}};
constexpr std::array<const char*, 6> names{{"AC1015", "AC1018", "AC1021",
    "AC1024", "AC1027", "AC1032"}};

DRW_Coord value(unsigned profile, std::size_t index) {
    if (axes) {
        const auto role = index % 3u;
        if (role == 0u) {
            if (profile == 2u) return {0, 0, 0};
            const double n = static_cast<double>(index + 1u) + 20.0 * profile;
            return {n + 0.25, -n - 0.5, n + 0.75};
        }
        if (profile == 2u) return role == 1u ? DRW_Coord(1, 0, 0) : DRW_Coord(0, 1, 0);
        if ((profile + index / 3u) % 2u == 0u)
            return role == 1u ? DRW_Coord(0, 1, 0) : DRW_Coord(-1, 0, 0);
        return role == 1u ? DRW_Coord(0, 0, 1) : DRW_Coord(1, 0, 0);
    }
    if (profile == 2u) return {0, 0, 0};
    const double n = static_cast<double>(index + 1u) + 20.0 * profile;
    return {n + 0.25, -n - 0.5, n + 0.75};
}

bool report(const DRW_Header& header, bool dollar) {
    for (const char* key : keys) {
        auto it = header.vars.find(dollar ? std::string("$") + key : key);
        if (it == header.vars.end() && !dollar)
            it = header.vars.find(std::string("$") + key);
        if (it == header.vars.end() || !it->second
            || it->second->type() != DRW_Variant::COORD || !it->second->coord()) return false;
        const auto& p = *it->second->coord();
        std::cout << key << "=" << std::setprecision(17) << p.x << "," << p.y << "," << p.z << "\n";
    }
    return true;
}

struct Source final : LC3CompatCheck {
    explicit Source(unsigned profile) : profile(profile) {}
    void writeHeader(DRW_Header& header) override {
        header.vars.clear();
        for (std::size_t i = 0; i < keys.size(); ++i)
            header.addCoord(keys[i], value(profile, i), 10);
    }
    unsigned profile;
};

struct Reader final : LC3CompatCheck {
    bool received{false};
    void addHeader(const DRW_Header* header) override { received = report(*header, false); }
};

struct HeaderProbe final : DRW_Header {
    using DRW_Header::parseCode;
};

int convertDxf(char** argv) {
    std::size_t index = 0;
    while (index < names.size() && std::string(argv[2]) != names[index]) ++index;
    if (index == names.size()) return 2;
    std::ifstream input(argv[5], std::ios::binary);
    if (!input) return 3;
    const bool binaryInput = std::string(argv[3]) == "binary";
    const bool binaryOutput = std::string(argv[4]) == "binary";
    if (binaryInput) input.seekg(22);
    std::unique_ptr<dxfReader> reader;
    if (binaryInput) reader.reset(new dxfReaderBinary(&input));
    else reader.reset(new dxfReaderAscii(&input));
    HeaderProbe header;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0 && reader->getString() == "ENDSEC") break;
        if ((code == 9 || code == 10 || code == 20 || code == 30 || code == 1)
            && !header.parseCode(code, reader)) return 4;
    }
    if (!report(header, true)) return 5;
    std::ofstream output(argv[6], std::ios::binary);
    if (!output) return 6;
    if (binaryOutput) {
        output.write("AutoCAD Binary DXF\r\n\x1a", 21);
        output.put('\0');
    }
    std::unique_ptr<dxfWriter> writer;
    if (binaryOutput) writer.reset(new dxfWriterBinary(&output));
    else writer.reset(new dxfWriterAscii(&output));
    writer->writeString(0, "SECTION");
    header.write(writer, versions[index]);
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return writer->hasWriteError() || !output ? 7 : 0;
}
}

int main(int argc, char** argv) {
    std::string operation = argc > 1 ? argv[1] : "";
    if (argc > 1 && std::string(argv[1]).find("--axes-") == 0u) {
        axes = true;
        keys = {"UCSORG", "UCSXDIR", "UCSYDIR", "PUCSORG", "PUCSXDIR", "PUCSYDIR"};
        const std::string mode = std::string(argv[1]).substr(7);
        if (mode == "dxf" || mode == "read" || mode == "write") operation = "--" + mode;
        else return 2;
    }
    if (argc == 7 && operation == "--dxf") return convertDxf(argv);
    if (argc != 3) return 2;
    if (operation == "--read") {
        dwgRW input(argv[2]);
        Reader reader;
        return input.read(&reader, true) && reader.received ? 0 : 1;
    }
    if (operation != "--write") return 2;
    for (std::size_t i = 0; i < versions.size(); ++i) {
        for (unsigned profile = 0; profile < 3u; ++profile) {
            const auto path = std::string(argv[2]) + "/" + names[i] + "-"
                + std::to_string(profile) + ".dwg";
            dwgRW output(path.c_str());
            Source source(profile);
            if (!output.write(&source, versions[i], true)) return 1;
        }
    }
    return 0;
}
