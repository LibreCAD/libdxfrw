// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"

#include <array>
#include <iomanip>
#include <iostream>
#include <string>

namespace {
constexpr std::array<const char*, 4> keys{{"DIMFXL", "DIMJOGANG", "DIMALTMZF", "DIMMZF"}};
constexpr std::array<DRW::Version, 3> versions{{DRW::AC1024, DRW::AC1027, DRW::AC1032}};
constexpr std::array<const char*, 3> names{{"AC1024", "AC1027", "AC1032"}};
constexpr double values[][4] = {
    {1.25, 0.375, 2.5, 3.75},
    {4.5, 0.875, 1.25, 2.25},
    {0.0, 0.0, 1.0, 1.0}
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
    void addHeader(const DRW_Header* header) override {
        for (const char* key : keys) {
            auto it = header->vars.find(key);
            if (it == header->vars.end())
                it = header->vars.find(std::string("$") + key);
            if (it == header->vars.end() || !it->second
                || it->second->type() != DRW_Variant::DOUBLE) {
                valid = false;
                return;
            }
            std::cout << key << "=" << std::setprecision(17) << it->second->d_val() << "\n";
        }
        received = true;
    }
    bool valid{true}, received{false};
};
}

int main(int argc, char** argv) {
    if (argc != 3)
        return 2;
    if (std::string(argv[1]) == "--read") {
        dwgRW input(argv[2]);
        Reader reader;
        return input.read(&reader, true) && reader.valid && reader.received ? 0 : 1;
    }
    if (std::string(argv[1]) != "--write")
        return 2;
    for (std::size_t i = 0; i < versions.size(); ++i) {
        for (std::size_t j = 0; j < sizeof(values) / sizeof(values[0]); ++j) {
            const auto path = std::string(argv[2]) + "/" + names[i] + "-" + std::to_string(j) + ".dwg";
            dwgRW output(path.c_str());
            Source source(values[j]);
            if (!output.write(&source, versions[i], true))
                return 1;
        }
    }
    return 0;
}
