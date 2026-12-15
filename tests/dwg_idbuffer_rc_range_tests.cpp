// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "libdxfrw.h"
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <vector>

namespace {
class Author final : public LC3CompatCheck {
public:
    explicit Author(dwgRW& writer) : writer_(writer) {
        object.handle = 0x700u;
        object.parentHandle = DRW::DwgModelSpaceBlockRecordHandle;
    }
    void writeDwgClasses() override {
        if (!writer_.registerIDBufferObjectClass(&object)) writer_.markDwgWriteFailure();
    }
    void writeObjects() override {
        accepted = writer_.writeIDBuffer(&object);
        if (!accepted) writer_.markDwgWriteFailure();
    }
    DRW_IDBuffer object;
    bool accepted = false;
private:
    dwgRW& writer_;
};
class Reader final : public LC3CompatCheck {
public:
    void addIDBuffer(const DRW_IDBuffer& object) override { versions.push_back(object.classVersion); }
    std::vector<int> versions;
};
class DxfReader final : public LC3CompatCheck {
public:
    void addIDBuffer(const DRW_IDBuffer& object) override {
        records.push_back(object);
    }
    std::vector<DRW_IDBuffer> records;
};

bool writeIdBufferDxf(const std::filesystem::path& path, const char* version,
                      bool binary, const char* lastHandle) {
    const std::pair<int, const char*> tags[] = {
        {0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,version},{0,"ENDSEC"},
        {0,"SECTION"},{2,"OBJECTS"},{0,"IDBUFFER"},{5,"700"},{330,"F0"},
        {100,"AcDbIdBuffer"},{330,"A1"},{330,"B2"},{330,lastHandle},
        {0,"ENDSEC"},{0,"EOF"}
    };
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (binary) out.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    for (const auto& tag : tags) {
        if (binary) {
            out.put(static_cast<char>(tag.first & 0xff));
            out.put(static_cast<char>((tag.first >> 8) & 0xff));
            out << tag.second;
            out.put('\0');
        } else {
            out << tag.first << '\n' << tag.second << '\n';
        }
    }
    return out.good();
}

bool dxfReferences(const std::filesystem::path& path) {
    for (const char* version : {"AC1015", "AC1018", "AC1021",
                                "AC1024", "AC1027", "AC1032"}) {
        for (bool binary : {false, true}) {
            if (!writeIdBufferDxf(path, version, binary, "A1")) return false;
            dxfRW reader(path.string().c_str());
            DxfReader valid;
            if (!reader.read(&valid, false) || valid.records.size() != 1u
                || valid.records[0].handle != 0x700u
                || valid.records[0].parentHandle != 0xf0u
                || valid.records[0].objIds != std::vector<std::uint32_t>{0xa1u,0xb2u,0xa1u})
                return false;
            if (!writeIdBufferDxf(path, version, binary, "FFFFFFFF")) return false;
            DxfReader maximum;
            if (!reader.read(&maximum, false) || maximum.records.size() != 1u
                || maximum.records[0].objIds.size() != 3u
                || maximum.records[0].objIds.back() != 0xffffffffu)
                return false;
            for (const char* invalid : {"0", "100000001", "10000000000000000", "G1"}) {
                if (!writeIdBufferDxf(path, version, binary, invalid)) return false;
                DxfReader rejected;
                if (reader.read(&rejected, false) || !rejected.records.empty())
                    return false;
            }
            if (!writeIdBufferDxf(path, version, binary, "A1")) return false;
            DxfReader retry;
            if (!reader.read(&retry, false) || retry.records.size() != 1u
                || retry.records[0].objIds != valid.records[0].objIds)
                return false;
        }
    }
    return true;
}
std::vector<char> readBytes(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), {}};
}
bool writeSentinel(const std::filesystem::path& path) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream << "unchanged"; return stream.good();
}
}
int main(int argc, char** argv) {
    const auto dir = std::filesystem::temp_directory_path() / ("idbuffer-rc-range-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directories(dir, ec) || ec) return 1;
    struct Cleanup { std::filesystem::path path; ~Cleanup() {std::error_code e; std::filesystem::remove_all(path, e);} } cleanup{dir};
    if (argc == 2 && std::string(argv[1]) == "--dxf")
        return dxfReferences(dir / "input.dxf") ? 0 : 6;
    if (argc != 1) return 2;
    const auto output = dir / "output.dwg";
    const std::vector<char> sentinel{'u','n','c','h','a','n','g','e','d'};
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        dwgRW writer(output.string().c_str()); Author author(writer);
        for (const int invalid : {-1, 256, std::numeric_limits<int>::min(),
                                  std::numeric_limits<int>::max()}) {
            author.object.classVersion = invalid; author.accepted = true;
            if (!writeSentinel(output) || writer.write(&author, version, true)
                || author.accepted || readBytes(output) != sentinel
                || author.object.classVersion != invalid) return 2;
            author.object.classVersion = 0; author.accepted = false;
            if (!writer.write(&author, version, true) || !author.accepted) return 3;
        }
        for (const int value : {0, 128, 255}) {
            author.object.classVersion = value; author.accepted = false;
            if (!writer.write(&author, version, true) || !author.accepted) return 4;
            dwgRW reader(output.string().c_str()); Reader sink;
            if (!reader.read(&sink, false) || sink.versions != std::vector<int>{value}) return 5;
        }
    }
    std::cout << "IDBUFFER RC domain and transactional retries passed\n";
}
