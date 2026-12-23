// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
struct Writer final : LC3CompatCheck {
    explicit Writer(dwgRW& output) : output(output) {}
    void writeEntities() override {
        if (attribute) {
            DRW_Attrib value; value.tag="ORPHAN";
            accepted=output.writeAttrib(&value);
        } else {
            DRW_Attdef value; value.tag="OUT_OF_BLOCK";
            accepted=output.writeAttdef(&value);
        }
        attempted=true;
    }
    dwgRW& output;
    bool attribute=false, attempted=false, accepted=false;
};
}

int main() {
    const auto dir=std::filesystem::temp_directory_path() /
        ("libdxfrw-attribute-ownership-"+std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!std::filesystem::create_directory(dir)) return 2;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path,error); }
    } cleanup{dir};
    for (const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,
                               DRW::AC1024,DRW::AC1027,DRW::AC1032}) {
        for (const bool attribute : {false,true}) {
            const auto path=(dir/"existing.dwg").string();
            { std::ofstream prior(path,std::ios::binary); prior<<"prior destination"; }
            dwgRW output(path.c_str()); Writer writer(output); writer.attribute=attribute;
            if (output.write(&writer,version,false) || !writer.attempted || writer.accepted) {
                std::cerr<<"standalone attribute accepted for "<<static_cast<int>(version)<<std::endl;
                return 1;
            }
            std::ifstream prior(path,std::ios::binary);
            if (std::string(std::istreambuf_iterator<char>(prior),{})!="prior destination") {
                std::cerr<<"failed write replaced destination"<<std::endl;
                return 1;
            }
        }
    }
    return 0;
}
