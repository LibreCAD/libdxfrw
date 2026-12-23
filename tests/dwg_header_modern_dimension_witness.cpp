// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"

#include <array>
#include <fstream>
#include <iomanip>
#include <memory>
#include <iostream>
#include <string>

namespace {
constexpr std::array<const char*, 4> keys{{"DIMFXL", "DIMJOGANG", "DIMALTMZF", "DIMMZF"}};
constexpr std::array<DRW::Version, 4> versions{{DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}};
constexpr std::array<const char*, 4> names{{"AC1021", "AC1024", "AC1027", "AC1032"}};
constexpr double values[][4] = {
    {1.25, 0.375, 2.5, 3.75},
    {4.5, 0.875, 1.25, 2.25},
    {0.0, 0.0, 1.0, 1.0}
};

struct Source final : LC3CompatCheck {
    Source(const double* profile, bool r2007) : profile(profile), r2007(r2007) {}
    void writeHeader(DRW_Header& header) override {
        header.vars.clear();
        for (std::size_t i = 0; i < (r2007 ? 2u : keys.size()); ++i)
            header.addDouble(keys[i], profile[i], 40);
    }
    const double* profile;
    bool r2007;
};

struct Reader final : LC3CompatCheck {
    explicit Reader(bool r2007) : r2007(r2007) {}
    void addHeader(const DRW_Header* header) override {
        for (std::size_t i = 0; i < (r2007 ? 2u : keys.size()); ++i) {
            const char* key = keys[i];
            auto it = header->vars.find(key);
            if (it == header->vars.end())
                it = header->vars.find(std::string("$") + key);
            if (it == header->vars.end() || !it->second
                || it->second->type() != DRW_Variant::DOUBLE) {
                valid = false;
                return;
            }
            std::cout << key << "=" << std::setprecision(17) << it->second->d_val() << "\n";
        }
        received = true;
    }
    bool r2007;
    bool valid{true}, received{false};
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
        if ((code == 9 || code == 40 || code == 1) && !header.parseCode(code, reader))
            return 4;
    }
    for (std::size_t i = 0; i < 2u; ++i) {
        auto it = header.vars.find(std::string("$") + keys[i]);
        if (it == header.vars.end() || !it->second
            || it->second->type() != DRW_Variant::DOUBLE) return 5;
        std::cout << keys[i] << "=" << std::setprecision(17) << it->second->d_val() << "\n";
    }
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
    if (argc == 7 && std::string(argv[1]) == "--dxf") return convertDxf(argv);
    if (argc != 3)
        return 2;
    if (std::string(argv[1]) == "--read" || std::string(argv[1]) == "--read-2007") {
        dwgRW input(argv[2]);
        Reader reader(std::string(argv[1]) == "--read-2007");
        return input.read(&reader, true) && reader.valid && reader.received ? 0 : 1;
    }
    if (std::string(argv[1]) != "--write")
        return 2;
    for (std::size_t i = 0; i < versions.size(); ++i) {
        for (std::size_t j = 0; j < sizeof(values) / sizeof(values[0]); ++j) {
            const auto path = std::string(argv[2]) + "/" + names[i] + "-" + std::to_string(j) + ".dwg";
            dwgRW output(path.c_str());
            Source source(values[j], versions[i] == DRW::AC1021);
            if (!output.write(&source, versions[i], true))
                return 1;
        }
    }
    return 0;
}
