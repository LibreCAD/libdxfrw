// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"

#include <array>
#include <charconv>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <string_view>

namespace {
constexpr std::array<DRW::Version, 6> versions = {
    DRW::AC1015, DRW::AC1018, DRW::AC1021,
    DRW::AC1024, DRW::AC1027, DRW::AC1032
};

class Author final : public LC3CompatCheck {
public:
    explicit Author(dwgRW& writer) : writer_(writer) {
        index_.handle = 0x700u;
        index_.parentHandle = DRW::DwgModelSpaceBlockRecordHandle;
        index_.timestamp1 = 2450000u;
        index_.timestamp2 = 21600000u;
        index_.entries = {{17, "First", 0x701u}, {29, "Second", 0x702u}};
    }
    void writeDwgClasses() override {
        if (!writer_.registerLayerIndexObjectClass(&index_))
            writer_.markDwgWriteFailure();
    }
    void writeObjects() override {
        if (!writer_.writeLayerIndex(&index_))
            writer_.markDwgWriteFailure();
    }
private:
    dwgRW& writer_;
    DRW_LayerIndex index_;
};

class Reader final : public LC3CompatCheck {
public:
    void addLayerIndex(const DRW_LayerIndex& index) override {
        ++seen;
        valid = index.handle == 0x700u
            && index.parentHandle == DRW::DwgModelSpaceBlockRecordHandle
            && index.timestamp1 == 2450000u && index.timestamp2 == 21600000u
            && index.entries.size() == 2u
            && index.entries[0].indexLong == 17
            && index.entries[0].name == "First" && index.entries[0].entryHandle == 0x701u
            && index.entries[1].indexLong == 29
            && index.entries[1].name == "Second" && index.entries[1].entryHandle == 0x702u;
    }
    unsigned seen = 0u;
    bool valid = false;
};

bool writeAndRead(const std::filesystem::path& path, std::size_t version) {
    if (version >= versions.size()) return false;
    const std::string filename = path.string();
    dwgRW writer(filename.c_str());
    Author author(writer);
    if (!writer.write(&author, versions[version], true)) return false;
    dwgRW reader(filename.c_str());
    Reader sink;
    return reader.read(&sink, false) && sink.seen == 1u && sink.valid;
}
}

int main(int argc, char** argv) {
    if (argc == 4 && std::string_view(argv[1]) == "--emit") {
        unsigned index = 0u;
        const std::string_view value(argv[3]);
        const auto parsed = std::from_chars(value.data(), value.data() + value.size(), index);
        if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size()) return 2;
        return writeAndRead(argv[2], index) ? 0 : 1;
    }
    if (argc != 1) return 2;
    const auto dir = std::filesystem::temp_directory_path() / ("layer-index-dwg-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directories(dir, ec) || ec) return 2;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code e; std::filesystem::remove_all(path, e); }
    } cleanup{dir};
    for (std::size_t i = 0u; i < versions.size(); ++i) {
        if (!writeAndRead(dir / (std::to_string(i) + ".dwg"), i)) {
            std::cerr << "LAYER_INDEX DWG round trip failed at version " << i << '\n';
            return 1;
        }
    }
    return 0;
}
