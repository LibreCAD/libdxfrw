// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"
#include "intern/dxfwriter.h"
#include "intern/dxfreader.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>

namespace {
class Reader final : public LC3CompatCheck {
public:
    void addLayerIndex(const DRW_LayerIndex& index) override {
        records.push_back(index);
    }
    std::vector<DRW_LayerIndex> records;
};

struct Exporter final : LC3CompatCheck {
    explicit Exporter(dxfRW& writer) : writer(writer) {}
    void writeObjects() override { written = writer.writeLayerIndex(&index); }
    bool finalizeDxfWrite() override { return written; }
    dxfRW& writer;
    DRW_LayerIndex index;
    bool written = false;
};

enum class Form { Canonical, Legacy, MissingCount, MissingHandle, NegativeCount };

bool writeInput(const std::filesystem::path& path, const char* version,
                bool binary, Form form) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (binary) stream.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> out = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&out](int code, const char* value) {
        return out->writeString(code, value);
    };
    if (!text(0, "SECTION") || !text(2, "HEADER") || !text(9, "$ACADVER")
        || !text(1, version) || !text(0, "ENDSEC") || !text(0, "SECTION")
        || !text(2, "OBJECTS") || !text(0, "LAYER_INDEX") || !text(5, "700")
        || !text(330, "F0") || !text(100, "AcDbIndex")
        || !out->writeDouble(40, 2450000.25) || !text(100, "AcDbLayerIndex"))
        return false;
    for (int i = 0; i < 2; ++i) {
        const int count = i == 0 ? 17 : 29;
        if (form == Form::Legacy && !out->writeInt32(90, count)) return false;
        if (!text(8, i == 0 ? "First" : "Second")) return false;
        if (form != Form::MissingHandle && !text(360, i == 0 ? "A1" : "B2"))
            return false;
        if (form != Form::Legacy && form != Form::MissingCount
            && !out->writeInt32(90, form == Form::NegativeCount ? -1 : count))
            return false;
    }
    return text(0, "ENDSEC") && text(0, "EOF") && stream.good();
}

bool checkWire(const std::filesystem::path& path, bool binary) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return false;
    if (binary) stream.seekg(22);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    std::vector<int> codes;
    bool inIndex = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (inIndex) break;
            inIndex = reader->getString() == "LAYER_INDEX";
        } else if (inIndex) {
            codes.push_back(code);
        }
    }
    return inIndex && codes == std::vector<int>{5, 330, 100, 40, 100,
                                               8, 360, 90, 8, 360, 90};
}

bool checkWriter(const std::filesystem::path& path, const std::filesystem::path& emit) {
    unsigned versionIndex = 0;
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            dxfRW codec(path.string().c_str());
            Exporter output(codec);
            auto& index = output.index;
            index.handle = 0x700u;
            index.parentHandle = 0xf0u;
            index.timestamp1 = 2450000u;
            index.timestamp2 = 21600000u;
            index.entries = {{17, "First", 0xa1u}, {29, "Second", 0xb2u}};
            DRW_Class cls;
            if (!dxfRW::dxfClassForRecordName("LAYER_INDEX", cls)) return false;
            cls.instanceCount = 1;
            codec.setDxfClasses({cls});
            if (!codec.write(&output, version, binary) || !output.written
                || !checkWire(path, binary)) return false;
            if (!emit.empty()) {
                const auto outputPath = emit / (std::to_string(versionIndex)
                    + (binary ? "-binary.dxf" : "-ascii.dxf"));
                std::error_code copyError;
                if (!std::filesystem::copy_file(path, outputPath,
                        std::filesystem::copy_options::overwrite_existing, copyError)
                    || copyError) return false;
            }
            Reader input;
            if (!codec.read(&input, false) || input.records.size() != 1u) return false;
            const auto& actual = input.records[0];
            if (actual.handle != index.handle || actual.parentHandle != index.parentHandle
                || actual.timestamp1 != index.timestamp1 || actual.timestamp2 != index.timestamp2
                || actual.entries.size() != index.entries.size()) return false;
            for (std::size_t i = 0; i < index.entries.size(); ++i) {
                const auto& a = actual.entries[i];
                const auto& b = index.entries[i];
                if (a.name != b.name || a.indexLong != b.indexLong
                    || a.entryHandle != b.entryHandle) return false;
            }
            for (unsigned invalid = 0; invalid < 5; ++invalid) {
                if (invalid == 0) index.timestamp2 = 86400000u;
                if (invalid == 1) { index.timestamp2 = 21600000u; index.entries[0].indexLong = -1; }
                if (invalid == 2) { index.entries[0].indexLong = 17; index.entries[0].name = "bad\nname"; }
                if (invalid == 3) { index.entries[0].name = "First"; index.entries[0].entryHandle = 0u; }
                if (invalid == 4) { index.entries[0].entryHandle = 0xa1u; index.parentHandle = 0u; }
                if (codec.write(&output, version, binary)) return false;
            }
            index.parentHandle = 0xf0u;
            if (!codec.write(&output, version, binary)) return false;
            for (const std::uint32_t millis : {0u, 1u, 12345678u, 86399999u}) {
                index.timestamp2 = millis;
                if (!codec.write(&output, version, binary)) return false;
                Reader time;
                if (!codec.read(&time, false) || time.records.size() != 1u
                    || time.records[0].timestamp2 != millis) return false;
            }
            codec.setReferenceResolver([](std::uint32_t handle) {
                return handle == 0xa1u || handle == 0xb2u || handle == 0xf0u
                    ? handle + 0x100u : handle;
            });
            if (!codec.write(&output, version, binary)) return false;
            Reader remapped;
            if (!codec.read(&remapped, false) || remapped.records.size() != 1u
                || remapped.records[0].parentHandle != 0x1f0u
                || remapped.records[0].entries[0].entryHandle != 0x1a1u
                || remapped.records[0].entries[1].entryHandle != 0x1b2u) return false;
        }
        ++versionIndex;
    }
    return true;
}

bool check(const std::filesystem::path& path) {
    for (const char* version : {"AC1015", "AC1018", "AC1021",
                                "AC1024", "AC1027", "AC1032"}) {
        for (bool binary : {false, true}) {
            dxfRW reader(path.string().c_str());
            for (Form form : {Form::Canonical, Form::Legacy}) {
                if (!writeInput(path, version, binary, form)) return false;
                Reader sink;
                if (!reader.read(&sink, false) || sink.records.size() != 1u)
                    return false;
                const auto& index = sink.records[0];
                if (index.handle != 0x700u || index.parentHandle != 0xf0u
                    || index.entries.size() != 2u
                    || index.entries[0].name != "First"
                    || index.entries[0].entryHandle != 0xa1u
                    || index.entries[0].indexLong != 17
                    || index.entries[1].name != "Second"
                    || index.entries[1].entryHandle != 0xb2u
                    || index.entries[1].indexLong != 29)
                    return false;
            }
            for (Form form : {Form::MissingCount, Form::MissingHandle,
                              Form::NegativeCount}) {
                if (!writeInput(path, version, binary, form)) return false;
                Reader sink;
                if (reader.read(&sink, false) || !sink.records.empty()) return false;
            }
            if (!writeInput(path, version, binary, Form::Canonical)) return false;
            Reader retry;
            if (!reader.read(&retry, false) || retry.records.size() != 1u)
                return false;
        }
    }
    return true;
}
}

int main(int argc, char** argv) {
    const auto dir = std::filesystem::temp_directory_path() / ("layer-index-dxf-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directories(dir, ec) || ec) return 1;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code e; std::filesystem::remove_all(path, e); }
    } cleanup{dir};
    if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--emit")) return 2;
    const std::filesystem::path emit = argc == 3 ? argv[2] : "";
    if (!check(dir / "input.dxf") || !checkWriter(dir / "output.dxf", emit)) {
        std::cerr << "LAYER_INDEX DXF reference control failed\n";
        return 2;
    }
    return 0;
}
