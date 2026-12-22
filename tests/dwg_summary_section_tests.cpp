// SPDX-License-Identifier: GPL-2.0-or-later
#include "libdwgr.h"
#include "drw_summary_info.h"
#include "libdxfrw.h"
#include "test_scratch.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {
class SummaryWriter : public DRW_Interface {
public:
    dwgRW* writer = nullptr;
    DRW_RawDwgSection section;
    bool accepted = false;
    bool controls = false;
    unsigned summariesRead = 0;
    void addRawDwgSection(const DRW_RawDwgSection& data) override {
        if (data.m_name == "AcDb:SummaryInfo") ++summariesRead;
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
    void writeObjects() override {
        if (!writer) return;
        auto invalid = section;
        invalid.m_data.resize(1u);
        const bool truncated = writer->writeRawDwgSection(&invalid);
        invalid = section;
        invalid.m_encrypted = 1u;
        const bool encrypted = writer->writeRawDwgSection(&invalid);
        invalid = section;
        invalid.m_version = DRW::UNKNOWNV;
        const bool version = writer->writeRawDwgSection(&invalid);
        accepted = writer->writeRawDwgSection(&section);
        const bool duplicate = writer->writeRawDwgSection(&section);
        controls = !truncated && !encrypted && !version && !duplicate;
    }
    void writeAppId() override {}
};

void shortValue(std::vector<std::uint8_t>& bytes, unsigned value) {
    bytes.push_back(static_cast<std::uint8_t>(value));
    bytes.push_back(static_cast<std::uint8_t>(value >> 8));
}
void textValue(std::vector<std::uint8_t>& bytes, const std::string& text, bool wide) {
    shortValue(bytes, static_cast<unsigned>(text.size() + 1u));
    for (unsigned char c : text) {
        bytes.push_back(c);
        if (wide) bytes.push_back(0);
    }
    bytes.push_back(0);
    if (wide) bytes.push_back(0);
}
DRW_RawDwgSection summary(DRW::Version version) {
    DRW_RawDwgSection section;
    section.m_name = "AcDb:SummaryInfo";
    section.m_version = version;
    section.m_encoding = 1;
    section.m_maxSize = 256;
    const bool wide = version >= DRW::AC1021;
    for (const char* value : {"Title", "Subject", "Author", "Keys", "Comments", "Saver", "Rev", "Base"})
        textValue(section.m_data, value, wide);
    section.m_data.insert(section.m_data.end(), 24, 0);
    shortValue(section.m_data, 1);
    textValue(section.m_data, "Project", wide);
    textValue(section.m_data, "Example", wide);
    section.m_data.insert(section.m_data.end(), 8, 0);
    return section;
}
bool readSummary(const std::string& path, DRW_RawDwgSection& section) {
    dwgR file(path.c_str());
    if (!file.getRawDwgSummaryInfo(section)) {
        std::cerr << "Summary read failed, error " << file.getError()
                  << '\n';
        return false;
    }
    return true;
}
bool writeSummary(const std::string& path, DRW_RawDwgSection section) {
    SummaryWriter adapter;
    adapter.section = std::move(section);
    dwgRW writer(path.c_str());
    adapter.writer = &writer;
    return writer.write(&adapter, adapter.section.m_version, false)
        && adapter.accepted && adapter.controls;
}
bool typedControls() {
    for (const auto version : {DRW::AC1018, DRW::AC1021, DRW::AC1024,
                               DRW::AC1027, DRW::AC1032}) {
        DRW_DwgSummaryInfo input;
        input.version = version;
        input.codePage = "ANSI_1252";
        input.title = u8"Café";
        input.author = version == DRW::AC1018 ? u8"Åsa" : u8"Åsa 🗺";
        input.properties = {{"same", "one"}, {"same", "two"}};
        input.created = {123, 456};
        input.footer = {{7, 8}};
        input.trailing = {0x12, 0x34};
        DRW_RawDwgSection raw;
        DRW_DwgSummaryInfo result;
        if (!DRW_encodeDwgSummaryInfo(input, raw)
            || !DRW_decodeDwgSummaryInfo(raw, input.codePage, result)
            || result.title != input.title || result.author != input.author
            || result.properties != input.properties
            || result.created.days != 123 || result.created.milliseconds != 456
            || result.footer != input.footer || result.trailing != input.trailing)
            return false;
        const auto before = raw.m_data;
        result.version = version == DRW::AC1018 ? DRW::AC1021 : DRW::AC1018;
        if (DRW_encodeDwgSummaryInfo(result, raw) || raw.m_data != before) return false;
        result.version = version;
        for (std::size_t n = 0; n < before.size() - input.trailing.size(); ++n) {
            auto truncated = raw;
            truncated.m_data.resize(n);
            result.title = "sentinel";
            if (DRW_decodeDwgSummaryInfo(truncated, input.codePage, result)
                || result.title != "sentinel") return false;
        }
        auto encrypted = raw;
        encrypted.m_encrypted = 1;
        if (DRW_decodeDwgSummaryInfo(encrypted, input.codePage, result)) return false;
        if (version >= DRW::AC1021) {
            auto malformed = raw;
            malformed.m_data[0] = 2;
            malformed.m_data[1] = 0;
            malformed.m_data[2] = 0;
            malformed.m_data[3] = 0xd8;
            malformed.m_data[4] = 0;
            malformed.m_data[5] = 0;
            if (DRW_decodeDwgSummaryInfo(malformed, input.codePage, result)) return false;
        }
        auto oversized = input;
        oversized.title.assign(65535, 'x');
        if (DRW_encodeDwgSummaryInfo(oversized, raw) || raw.m_data != before) return false;
        oversized = input;
        oversized.properties.resize(65536);
        if (DRW_encodeDwgSummaryInfo(oversized, raw) || raw.m_data != before) return false;
        input.title = std::string(1, '\0');
        if (DRW_encodeDwgSummaryInfo(input, raw) || raw.m_data != before) return false;
        input.title = std::string("\xc0\x80", 2);
        if (DRW_encodeDwgSummaryInfo(input, raw) || raw.m_data != before) return false;
        if (version == DRW::AC1018) {
            input.title = u8"🗺";
            if (DRW_encodeDwgSummaryInfo(input, raw) || raw.m_data != before) return false;
            if (DRW_decodeDwgSummaryInfo(raw, "unknown", result)) return false;
        }
    }
    return true;
}
std::string longTitle() {
    std::string title;
    std::uint32_t state = 12345u;
    for (unsigned i = 0; i < 900u; ++i) {
        state = state * 1664525u + 1013904223u;
        title.push_back(static_cast<char>('!' + ((state >> 16u) % 94u)));
    }
    return title;
}
bool typedEdit(const std::string& source, const std::string& destination,
               bool useLongTitle = false) {
    DRW_RawDwgSection raw, encoded;
    DRW_DwgSummaryInfo info;
    if (!readSummary(source, raw)
        || !DRW_decodeDwgSummaryInfo(raw, "ANSI_1252", info)) return false;
    info.title = useLongTitle ? longTitle()
        : info.version == DRW::AC1018 ? u8"Café" : u8"Café 🗺";
    info.properties.emplace_back("Edited", u8"Åsa");
    return DRW_encodeDwgSummaryInfo(info, encoded) && writeSummary(destination, encoded);
}
bool longSummaryControl(const std::string& source, const std::string& destination,
                        DRW::Version version) {
    DRW_RawDwgSection raw;
    DRW_DwgSummaryInfo info;
    if (!typedEdit(source, destination, true) || !readSummary(destination, raw)
        || !DRW_decodeDwgSummaryInfo(raw, "ANSI_1252", info)
        || info.title != longTitle() || info.properties.size() != 2u
        || info.properties.back() != std::make_pair(std::string("Edited"), std::string(u8"Åsa")))
        return false;
    if (version != DRW::AC1021) return true;
    for (const std::uint64_t capacity : {1951u, 1953u, 2001u, 2008u, 2049u, 2051u, 4097u}) {
        auto section = raw;
        section.m_maxSize = capacity;
        const auto path = destination + "-capacity.dwg";
        DRW_RawDwgSection reread;
        if (!writeSummary(path, section) || !readSummary(path, reread)
            || reread.m_data != raw.m_data) {
            std::cerr << "SummaryInfo capacity failed " << capacity << '\n';
            return false;
        }
    }
    // The file-header address must point to uninterrupted bytes, including
    // across Reed-Solomon blocks.
    std::ifstream file(destination, std::ios::binary);
    unsigned char address[4]{};
    file.seekg(0x20);
    file.read(reinterpret_cast<char*>(address), 4);
    const std::uint32_t offset = std::uint32_t(address[0])
        | (std::uint32_t(address[1]) << 8u) | (std::uint32_t(address[2]) << 16u)
        | (std::uint32_t(address[3]) << 24u);
    std::vector<std::uint8_t> bytes(raw.m_data.size());
    file.seekg(offset);
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return file && bytes == raw.m_data;
}
bool checksumRetry(const std::string& path) {
    std::fstream file(path, std::ios::in | std::ios::out | std::ios::binary);
    unsigned char addressBytes[4]{};
    file.seekg(0x20);
    file.read(reinterpret_cast<char*>(addressBytes), 4);
    const std::uint32_t address = std::uint32_t(addressBytes[0])
        | (std::uint32_t(addressBytes[1]) << 8u) | (std::uint32_t(addressBytes[2]) << 16u)
        | (std::uint32_t(addressBytes[3]) << 24u);
    if (!file || address == 0u) return false;
    file.seekg(address);
    char original = 0;
    file.get(original);
    if (!file) return false;
    file.seekp(address);
    file.put(static_cast<char>(original ^ 1));
    file.close();
    dwgR reader(path.c_str());
    SummaryWriter adapter;
    if (!reader.read(&adapter, false) || adapter.summariesRead != 0u) return false;
    DRW_RawDwgSection result;
    result.m_name = "unchanged";
    if (reader.getRawDwgSummaryInfo(result) || result.m_name != "unchanged") return false;
    file.open(path, std::ios::in | std::ios::out | std::ios::binary);
    file.seekp(address);
    file.put(original);
    file.close();
    return reader.getRawDwgSummaryInfo(result) && result.m_name == "AcDb:SummaryInfo";
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 4 && (std::string(argv[1]) == "--typed-edit"
                      || std::string(argv[1]) == "--typed-long"))
        return typedEdit(argv[2], argv[3], std::string(argv[1]) == "--typed-long") ? 0 : 1;
    if (argc == 4 && std::string(argv[1]) == "--replay") {
        DRW_RawDwgSection section;
        return readSummary(argv[2], section) && writeSummary(argv[3], section) ? 0 : 1;
    }
    if (argc == 4 && std::string(argv[1]) == "--generate") {
        const std::string name(argv[2]);
        const auto version = name == "AC1018" ? DRW::AC1018 : name == "AC1021" ? DRW::AC1021
            : name == "AC1024" ? DRW::AC1024 : name == "AC1027" ? DRW::AC1027
            : name == "AC1032" ? DRW::AC1032 : DRW::UNKNOWNV;
        return version != DRW::UNKNOWNV && writeSummary(argv[3], summary(version)) ? 0 : 1;
    }
    if (argc != 1) return 2;
    if (!typedControls()) return 7;
    std::error_code error;
    const auto dir = libdxfrw_test::reserveTestScratch(std::filesystem::temp_directory_path(), "dwg-summary", error);
    if (error || dir.empty()) return 3;
    struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code e; std::filesystem::remove_all(path, e); } } cleanup{dir};
    for (const auto version : {DRW::AC1018, DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        const auto source = (dir / (std::to_string(version) + ".dwg")).string();
        const auto copy = (dir / (std::to_string(version) + "-copy.dwg")).string();
        auto expected = summary(version);
        DRW_RawDwgSection observed, replay;
        if (!writeSummary(source, expected) || !readSummary(source, observed)
            || observed.m_data != expected.m_data || observed.m_version != version
            || !writeSummary(copy, observed) || !readSummary(copy, replay)
            || replay.m_data != expected.m_data) return 4;
        dwgR reader(copy.c_str());
        SummaryWriter adapter;
        if (!reader.read(&adapter, false) || adapter.summariesRead != 1u) return 5;
        if (!longSummaryControl(source, copy + "-long.dwg", version)) return 8;
        if (version == DRW::AC1018 && !checksumRetry(copy)) return 6;
    }
    return 0;
}
