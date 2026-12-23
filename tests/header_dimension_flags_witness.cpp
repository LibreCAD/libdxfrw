// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"

#include <array>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

namespace {
#ifdef LIBDXFRW_HEADER_DIMENSION_LAYOUT
constexpr std::array<const char*, 14> keys{{
    "DIMJUST", "DIMALTZ", "DIMUPT", "DIMFRAC", "DIMLUNIT", "DIMDSEP", "DIMTMOVE",
    "DIMSD1", "DIMSD2", "DIMTOLJ", "DIMTZIN", "DIMALTTZ", "DIMATFIT", "DIMADEC"
}};
#else
constexpr std::array<const char*, 20> keys{{
    "DIMTOL", "DIMLIM", "DIMTIH", "DIMTOH", "DIMSE1",
    "DIMSE2", "DIMTAD", "DIMZIN", "DIMAZIN", "DIMALT",
    "DIMALTD", "DIMTOFL", "DIMSAH", "DIMTIX", "DIMSOXD",
    "DIMDEC", "DIMTDEC", "DIMALTU", "DIMALTTD", "DIMAUNIT"
}};
#endif
constexpr std::array<DRW::Version, 6> versions{{DRW::AC1015, DRW::AC1018,
    DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}};
constexpr std::array<const char*, 6> names{{"AC1015", "AC1018", "AC1021",
    "AC1024", "AC1027", "AC1032"}};
#ifdef LIBDXFRW_HEADER_DIMENSION_LAYOUT
constexpr int values[][keys.size()] = {
    {1, 1, 1, 1, 2, 44, 1, 1, 0, 1, 8, 1, 2, 3},
    {3, 2, 0, 2, 4, 46, 2, 0, 1, 2, 4, 2, 3, 5},
    {0, 0, 0, 0, 1, 59, 0, 0, 0, 0, 0, 0, 0, 0}
};
#else
constexpr int values[][keys.size()] = {
    {
        1, 0, 1, 0, 1,
        0, 1, 8, 2, 1,
        3, 0, 1, 0, 1,
        3, 2, 2, 4, 1
    },
    {
        0, 1, 0, 1, 0,
        1, 2, 4, 1, 0,
        5, 1, 0, 1, 0,
        5, 4, 3, 6, 2
    },
    {
        0, 0, 0, 0, 0,
        0, 0, 0, 0, 0,
        2, 1, 0, 0, 0,
        2, 2, 1, 2, 0
    }
};
#endif

bool report(const DRW_Header& header, bool dollar) {
    for (const char* key : keys) {
        auto it = header.vars.find(dollar ? std::string("$") + key : key);
        if (it == header.vars.end() && !dollar)
            it = header.vars.find(std::string("$") + key);
        if (it == header.vars.end() || !it->second
            || it->second->type() != DRW_Variant::INTEGER) return false;
        std::cout << key << "=" << it->second->i_val() << "\n";
    }
    return true;
}

struct HeaderProbe final : DRW_Header {
    using DRW_Header::parseCode;
};

struct Source final : LC3CompatCheck {
    explicit Source(const int* profile) : profile(profile) {}
    void writeHeader(DRW_Header& header) override {
        header.vars.clear();
        for (std::size_t i = 0; i < keys.size(); ++i)
            header.addInt(keys[i], profile[i], 70);
    }
    const int* profile;
};

struct Reader final : LC3CompatCheck {
    bool received{false};
    void addHeader(const DRW_Header* header) override { received = report(*header, false); }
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
        if ((code == 9 || code == 70 || code == 1) && !header.parseCode(code, reader))
            return 4;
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
    if (argc == 7 && std::string(argv[1]) == "--dxf") return convertDxf(argv);
    if (argc == 3 && std::string(argv[1]) == "--read") {
        dwgRW reader(argv[2]);
        Reader sink;
        return reader.read(&sink, true) && sink.received ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--write") {
        for (std::size_t i = 0; i < versions.size(); ++i) {
            for (std::size_t j = 0; j < sizeof(values) / sizeof(values[0]); ++j) {
                const auto path = std::string(argv[2]) + "/" + names[i] + "-" + std::to_string(j) + ".dwg";
                dwgRW writer(path.c_str());
                Source source(values[j]);
                if (!writer.write(&source, versions[i], true)) return 1;
            }
        }
        return 0;
    }
    return 2;
}
