// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"
#include "intern/dxfwriter.h"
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

int main() {
    const auto dir = std::filesystem::temp_directory_path() / ("layer-index-dxf-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directories(dir, ec) || ec) return 1;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code e; std::filesystem::remove_all(path, e); }
    } cleanup{dir};
    if (!check(dir / "input.dxf")) {
        std::cerr << "LAYER_INDEX DXF reference control failed\n";
        return 2;
    }
    return 0;
}
