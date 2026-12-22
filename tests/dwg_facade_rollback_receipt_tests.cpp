// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <chrono>
#include <filesystem>
#include <iostream>

namespace {
struct Writer final : LC3CompatCheck {
    explicit Writer(dwgRW& output) : output(output) {}
    void writeEntities() override {
        DRW_Line line;
        line.basePoint={1,2,0}; line.secPoint={3,4,0};
        const auto token=output.beginDwgWriteTransaction(false,true,true);
        if (!token || !output.writeLine(&line)) return;
        DRW::DwgObjectFrameReceipt frame;
        if (!output.getLastDwgObjectFrame(frame) || !frame.valid
            || frame.objectHandle!=line.handle) return;
        if (!output.rollbackDwgWriteTransaction(token)) return;
        frame={};
        if (output.getLastDwgObjectFrame(frame) || frame.valid
            || frame.objectHandle!=0 || line.handle!=0) return;
        if (!output.writeLine(&line) || !output.getLastDwgObjectFrame(frame)
            || !frame.valid || frame.objectHandle!=line.handle) return;
        valid=true;
    }
    dwgRW& output;
    bool valid=false;
};

struct Reader final : LC3CompatCheck {
    void addLine(const DRW_Line& line) override {
        if (line.basePoint.x==1 && line.basePoint.y==2
            && line.secPoint.x==3 && line.secPoint.y==4) ++count;
    }
    unsigned count=0;
};
}

int main() {
    const auto dir=std::filesystem::temp_directory_path() /
        ("libdxfrw-rollback-receipt-"+std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!std::filesystem::create_directory(dir)) return 2;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path,error); }
    } cleanup{dir};
    for (const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,
                               DRW::AC1024,DRW::AC1027,DRW::AC1032}) {
        const auto path=(dir/(std::to_string(static_cast<int>(version))+".dwg")).string();
        dwgRW output(path.c_str()); Writer writer(output);
        if (!output.write(&writer,version,false) || !writer.valid) {
            std::cerr<<"rollback receipt failed for "<<static_cast<int>(version)<<std::endl;
            return 1;
        }
        dwgRW input(path.c_str()); Reader reader;
        if (!input.read(&reader,false) || reader.count!=1) {
            std::cerr<<"rollback readback failed for "<<static_cast<int>(version)<<std::endl;
            return 1;
        }
    }
    return 0;
}
