// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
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

// Literal DXF wire values, checked independently against native binary DXF
// samples and ezdxf. Record type does not change the width of group 280.
bool checkBinaryIntegerWidths() {
    std::ostringstream output(std::ios::binary);
    dxfWriterBinary writer(&output);
    if (!writer.writeString(0, "DICTIONARY") || !writer.writeInt16(280, 0)
        || !writer.writeInt16(281, 1) || !writer.writeString(0, "XRECORD")
        || !writer.writeInt16(280, 1) || !writer.writeInt16(289, 255)
        || !writer.writeString(1, "end")) return false;
    std::string expected;
    expected.append("\x00\x00", 2).append("DICTIONARY", 10).push_back('\0');
    expected.append("\x18\x01\x00\x00\x19\x01\x01\x00", 8);
    expected.append("\x00\x00", 2).append("XRECORD", 7).push_back('\0');
    expected.append("\x18\x01\x01\x00\x21\x01\xff\x00", 8);
    expected.append("\x01\x00", 2).append("end", 3).push_back('\0');
    if (output.str() != expected) return false;
    std::istringstream input(expected, std::ios::binary);
    dxfReaderBinary reader(&input);
    int code = -1;
    for (const int wanted : {0, 280, 281, 0, 280, 289, 1}) {
        if (!reader.readRec(&code) || code != wanted) return false;
        if (wanted == 281 && reader.getInt32() != 1) return false;
        if (wanted == 289 && reader.getInt32() != 255) return false;
    }
    return reader.getString() == "end";
}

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

bool check(const std::filesystem::path& path, const std::filesystem::path& emit = {}) {
    unsigned versionIndex = 0;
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
            if (!emit.empty()) {
                const auto output = emit / (std::to_string(versionIndex)
                    + (binary ? "-binary.dxf" : "-ascii.dxf"));
                std::error_code error;
                std::filesystem::copy_file(path, output,
                    std::filesystem::copy_options::overwrite_existing, error);
                if (error) return false;
            }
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
        ++versionIndex;
    }
    return true;
}
}

int main(int argc, char** argv) {
    const auto dir = std::filesystem::temp_directory_path() / ("idbuffer-dxf-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directories(dir, ec) || ec) return 1;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code e; std::filesystem::remove_all(path, e); }
    } cleanup{dir};
    if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--emit")) return 2;
    const std::filesystem::path emit = argc == 3 ? argv[2] : "";
    if (!checkBinaryIntegerWidths() || !check(dir / "output.dxf", emit)) {
        std::cerr << "IDBUFFER DXF reference control failed\n";
        return 1;
    }
    return 0;
}
