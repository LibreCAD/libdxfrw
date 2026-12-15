// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"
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
    void addIDBuffer(const DRW_IDBuffer& value) override { records.push_back(value); }
    std::vector<DRW_IDBuffer> records;
};

class Exporter final : public LC3CompatCheck {
public:
    explicit Exporter(dxfRW& writer) : writer(writer) {}
    void writeObjects() override { written = writer.writeIDBuffer(&value); }
    bool finalizeDxfWrite() override { return written; }
    dxfRW& writer;
    DRW_IDBuffer value;
    bool written = false;
};

bool checkWire(const std::filesystem::path& path, bool binary) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return false;
    if (binary) stream.seekg(22);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    std::vector<int> codes;
    bool inside = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (inside) break;
            inside = reader->getString() == "IDBUFFER";
        } else if (inside) {
            codes.push_back(code);
        }
    }
    return inside && codes == std::vector<int>{5, 330, 100, 330, 330, 330};
}

bool check(const std::filesystem::path& path) {
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            dxfRW codec(path.string().c_str());
            Exporter output(codec);
            auto& value = output.value;
            value.handle = 0x700u;
            value.parentHandle = 0xf0u;
            value.objIds = {0xa1u, 0xb2u, 0xa1u};
            DRW_Class cls;
            if (!dxfRW::dxfClassForRecordName("IDBUFFER", cls)) return false;
            cls.instanceCount = 1;
            codec.setDxfClasses({cls});
            codec.setReferenceResolver([](std::uint32_t handle) {
                return handle == 0xf0u || handle == 0xa1u || handle == 0xb2u
                    ? handle + 0x100u : handle;
            });
            if (!codec.write(&output, version, binary) || !output.written
                || !checkWire(path, binary)) return false;
            Reader reader;
            if (!codec.read(&reader, false) || reader.records.size() != 1u)
                return false;
            const auto& result = reader.records.front();
            if (result.handle != value.handle || result.parentHandle != 0x1f0u
                || result.classVersion != 0
                || result.objIds != std::vector<std::uint32_t>{0x1a1u, 0x1b2u, 0x1a1u})
                return false;
            value.classVersion = 1;
            if (codec.write(&output, version, binary)) return false;
            value.classVersion = 0;
            value.objIds.push_back(0u);
            if (codec.write(&output, version, binary)) return false;
            value.objIds.pop_back();
            value.parentHandle = 0u;
            if (codec.write(&output, version, binary)) return false;
            value.parentHandle = 0xf0u;
            if (!codec.write(&output, version, binary)) return false;
            value.objIds.clear();
            if (!codec.write(&output, version, binary)) return false;
            Reader empty;
            if (!codec.read(&empty, false) || empty.records.size() != 1u
                || !empty.records.front().objIds.empty()) return false;
        }
    }
    return true;
}
}

int main() {
    const auto dir = std::filesystem::temp_directory_path() / ("idbuffer-dxf-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directories(dir, ec) || ec) return 1;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code e; std::filesystem::remove_all(path, e); }
    } cleanup{dir};
    if (!check(dir / "output.dxf")) {
        std::cerr << "IDBUFFER DXF reference control failed\n";
        return 1;
    }
    return 0;
}
