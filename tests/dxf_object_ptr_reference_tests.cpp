// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <vector>

namespace {
class Exporter final : public LC3CompatCheck {
public:
    explicit Exporter(dxfRW& writer) : writer(writer) {}
    void writeObjects() override { written = writer.writeObjectPtr(&value); }
    bool finalizeDxfWrite() override { return written; }
    dxfRW& writer;
    DRW_ObjectPtr value;
    bool written = false;
};

class Reader final : public LC3CompatCheck {
public:
    void addObjectPtr(const DRW_ObjectPtr& value) override { records.push_back(value); }
    std::vector<DRW_ObjectPtr> records;
};

bool check(const std::filesystem::path& directory) {
    unsigned index = 0;
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            const auto path = directory / (std::to_string(index)
                + (binary ? "-binary.dxf" : "-ascii.dxf"));
            dxfRW codec(path.string().c_str());
            Exporter output(codec);
            output.value.handle = 0x700u;
            output.value.parentHandle = 0xf0u;
            output.value.reactorHandles = {0xa1u, 0xb2u};
            DRW_Class cls;
            if (!dxfRW::dxfClassForRecordName("OBJECT_PTR", cls))
                return false;
            cls.instanceCount = 1;
            codec.setDxfClasses({cls});
            if (!codec.write(&output, version, binary) || !output.written)
                return false;
            Reader input;
            if (!codec.read(&input, false) || input.records.size() != 1u
                || input.records.front().handle != 0x700u
                || input.records.front().parentHandle != 0xf0u)
                return false;
        }
        ++index;
    }
    return true;
}
}

int main(int argc, char** argv) {
    if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--emit"))
        return 2;
    const bool emit = argc == 3;
    const auto directory = emit ? std::filesystem::path(argv[2])
        : std::filesystem::temp_directory_path() / ("object-ptr-dxf-"
            + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directories(directory, error) && (!emit || error))
        return 1;
    const bool passed = check(directory);
    if (!emit)
        std::filesystem::remove_all(directory, error);
    if (!passed)
        std::cerr << "OBJECT_PTR DXF reference control failed\n";
    return passed ? 0 : 1;
}
