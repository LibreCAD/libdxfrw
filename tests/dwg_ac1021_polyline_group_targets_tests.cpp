// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

#include "support/dwg_polyline_group_controls.h"

int main(int argc, char** argv) {
    const auto dir = argc == 2 ? std::filesystem::path(argv[1])
        : std::filesystem::temp_directory_path() / ("ac1021-group-vertex-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir);
    struct Cleanup { std::filesystem::path path; bool active; ~Cleanup() { if (active) {std::error_code e; std::filesystem::remove_all(path, e);} } } cleanup{dir, argc != 2};
    for (const bool threeD : {false, true}) {
        const auto path = dir / (threeD ? "vertex3d.dwg" : "vertex2d.dwg");
        dwgRW output(path.string().c_str()); Author author(output); author.threeD = threeD;
        const auto success = [&](Mode mode) {
            author.mode = mode; author.wroteGroup = author.wrotePolyline = author.rollbackOk = false;
            if (!output.write(&author, DRW::AC1021, true) || !author.registered || !author.wrotePolyline || !author.wroteGroup)
                return false;
            dwgRW input(path.string().c_str()); Reader reader;
            reader.expected = mode == Mode::Parent ? 0x451u : 0x501u;
            return input.read(&reader, false) && reader.groupSeen && reader.vertexSeen;
        };
        for (const auto mode : {Mode::Vertex, Mode::LateRemove, Mode::Parent}) {
            if (!success(mode)) { std::cerr << "positive GROUP mode=" << static_cast<int>(mode) << " 3D=" << threeD << '\n'; return 1; }
        }
        for (const auto mode : {Mode::Missing, Mode::Wrong, Mode::Duplicate, Mode::Additional, Mode::LateAdd,
                                 Mode::SeqEnd, Mode::Paper, Mode::Named, Mode::FailedCompound,
                                 Mode::RolledBackCompound, Mode::ChildCollision,
                                 Mode::GroupMissingReactor, Mode::GroupWrongReactor,
                                 Mode::GroupXdict, Mode::GroupDescription,
                                 Mode::GroupExtraMember, Mode::GroupUnnamed,
                                 Mode::GroupNotSelectable, Mode::GroupFlags,
                                 Mode::OuterRollback, Mode::EarlyException, Mode::LateException}) {
            { std::ofstream prior(path, std::ios::binary | std::ios::trunc); prior << "group destination"; }
            author.mode = mode; author.wroteGroup = author.wrotePolyline = author.rollbackOk = author.exceptionSeen = false;
            if (output.write(&author, DRW::AC1021, true) || author.wroteGroup) {
                std::cerr << "accepted GROUP mode=" << static_cast<int>(mode) << '\n'; return 1;
            }
            std::ifstream prior(path, std::ios::binary);
            if (std::string(std::istreambuf_iterator<char>(prior), {}) != "group destination") return 1;
            prior.close();
            if ((mode == Mode::RolledBackCompound || mode == Mode::OuterRollback) && !author.rollbackOk) return 1;
            if ((mode == Mode::EarlyException || mode == Mode::LateException) && !author.exceptionSeen) return 1;
            if (!success(Mode::Vertex)) {std::cerr << "GROUP retry failed mode=" << static_cast<int>(mode) << '\n'; return 1;}
        }
        if (!success(Mode::Vertex)) return 1;
    }
    return 0;
}
