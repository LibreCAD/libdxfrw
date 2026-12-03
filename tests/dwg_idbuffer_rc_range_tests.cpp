// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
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
std::vector<char> readBytes(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), {}};
}
bool writeSentinel(const std::filesystem::path& path) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream << "unchanged"; return stream.good();
}
}
int main() {
    const auto dir = std::filesystem::temp_directory_path() / ("idbuffer-rc-range-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directories(dir, ec) || ec) return 1;
    struct Cleanup { std::filesystem::path path; ~Cleanup() {std::error_code e; std::filesystem::remove_all(path, e);} } cleanup{dir};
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
