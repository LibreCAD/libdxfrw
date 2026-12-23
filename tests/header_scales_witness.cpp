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

namespace {
constexpr std::array<const char*, 34> keys{{
    "LTSCALE", "CMLSCALE", "CELTSCALE", "DIMSCALE", "DIMASZ",
    "DIMEXO", "DIMDLI", "DIMRND", "DIMEXE", "DIMDLE",
    "DIMTP", "DIMTM", "DIMTXT", "DIMCEN", "DIMTSZ",
    "DIMLFAC", "DIMTVP", "DIMTFAC", "DIMGAP", "DIMALTF",
    "PDSIZE", "PLINEWID", "THICKNESS", "TRACEWID", "SKETCHINC",
    "FILLETRAD", "CHAMFERA", "CHAMFERB", "CHAMFERC", "CHAMFERD",
    "ELEVATION", "PELEVATION", "DIMALTRND", "PSVPSCALE"
}};
constexpr std::array<DRW::Version, 6> versions{{DRW::AC1015, DRW::AC1018,
    DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}};
constexpr std::array<const char*, 6> names{{"AC1015", "AC1018", "AC1021",
    "AC1024", "AC1027", "AC1032"}};
constexpr double values[][34] = {
    {
        1.25, 2.5, 0.75, 3.5, 0.125,
        0.25, 1.5, 0.375, 0.625, 0.25,
        0.5, 0.75, 1.125, -0.25, 0.125,
        2.5, 0.25, 0.75, 0.125, 3.5,
        0.125, 0.25, -0.5, 1.5, 0.75,
        2.25, 0.5, 0.75, 1.25, 1.75,
        -2.5, 3.5, 0.375, 1.25
    },
    {
        4.5, 0.5, 2.25, 1.25, 2.75,
        0.625, 0.875, 0.0, 1.5, 0.5,
        0.25, 0.125, 2.25, 0.5, 0.0,
        0.5, -0.5, 1.5, 0.375, 2.25,
        2.0, 1.25, 0.5, 2.75, 1.5,
        0.125, 1.5, 0.25, 0.75, 2.5,
        4.25, -1.5, 0.625, 4.5
    },
    {
        1.0, 20.0, 1.0, 1.0, 0.18,
        0.0625, 0.38, 0.5, 0.18, 0.0,
        0.0, 0.0, 0.18, 0.09, 0.0,
        1.0, 0.0, 1.0, 0.09, 25.4,
        0.0, 0.0, 0.0, 1.0, 1.0,
        0.0, 0.0, 0.0, 0.0, 0.0,
        0.0, 0.0, 0.0, 1.0
    }
};

bool report(const DRW_Header& header, bool dollar) {
    for (const char* key : keys) {
        auto it = header.vars.find(dollar ? std::string("$") + key : key);
        if (it == header.vars.end() && !dollar)
            it = header.vars.find(std::string("$") + key);
        if (it == header.vars.end() || !it->second
            || it->second->type() != DRW_Variant::DOUBLE) return false;
        std::cout << key << "=" << std::setprecision(17) << it->second->d_val() << "\n";
    }
    return true;
}

struct HeaderProbe final : DRW_Header {
    using DRW_Header::parseCode;
};

struct Source final : LC3CompatCheck {
    explicit Source(const double* profile) : profile(profile) {}
    void writeHeader(DRW_Header& header) override {
        header.vars.clear();
        for (std::size_t i = 0; i < keys.size(); ++i)
            header.addDouble(keys[i], profile[i], 40);
    }
    const double* profile;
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
        if ((code == 9 || code == 40 || code == 1) && !header.parseCode(code, reader))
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
