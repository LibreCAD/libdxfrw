// SPDX-License-Identifier: GPL-2.0-or-later
// Differential control for LINE-derived routes with explicit lineweight through the POINT entry point.
#include "../../tests/lc3_compat_check.cpp"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {
class Author final : public LC3CompatCheck {
public:
    Author(dxfRW& out, unsigned selected) : writer(out), mode(selected) {
        for (DRW_Line* line : {static_cast<DRW_Line*>(&ray), static_cast<DRW_Line*>(&xline),
             static_cast<DRW_Line*>(&line3d), static_cast<DRW_Line*>(&ellipse),
             static_cast<DRW_Line*>(&trace), static_cast<DRW_Line*>(&text),
             static_cast<DRW_Line*>(&wipeout)}) {
            line->basePoint = DRW_Coord(1, 2, 0); line->secPoint = DRW_Coord(2, 0, 0);
            line->lWeight = DRW_LW_Conv::width09; line->color24 = -1;
        }
        ellipse.ratio = 0.5; ellipse.staparam = 0.; ellipse.endparam = 6.283185307179586;
        trace.thirdPoint = DRW_Coord(3, 3, 0); trace.fourPoint = DRW_Coord(2, 3, 0);
        text.text = "subtype"; text.height = 1.;
    }
    void writeEntities() override {
        DRW_Line* line = mode == 0u ? static_cast<DRW_Line*>(&ray)
            : mode == 1u ? static_cast<DRW_Line*>(&xline)
            : mode == 2u ? static_cast<DRW_Line*>(&line3d)
            : mode == 3u ? static_cast<DRW_Line*>(&ellipse)
            : mode == 4u ? static_cast<DRW_Line*>(&trace)
            : mode == 5u ? static_cast<DRW_Line*>(&text)
                         : static_cast<DRW_Line*>(&wipeout);
        emitted = writer.writePoint(line);
    }
    bool finalizeDxfWrite() override { return emitted; }
    dxfRW& writer; unsigned mode; bool emitted = false;
    DRW_Ray ray; DRW_Xline xline; DRW_3DLine line3d; DRW_Ellipse ellipse;
    DRW_Trace trace; DRW_Text text; DRW_Wipeout wipeout;
};
} // namespace
int main(int argc, char** argv) {
    if (argc != 2 || !std::filesystem::is_directory(argv[1])) return 2;
    const auto root = std::filesystem::path(argv[1]);
    for (unsigned mode = 0; mode < 7u; ++mode)
        for (const auto version : {DRW::AC1009, DRW::AC1014, DRW::AC1015})
            for (const bool binary : {false, true}) for (const bool lossless : {false, true}) {
                const auto name = std::to_string(mode) + "-" + std::to_string(static_cast<int>(version))
                    + "-" + std::to_string(binary) + "-" + std::to_string(lossless) + ".dxf";
                const auto path = root / name;
                { std::ofstream f(path, std::ios::binary | std::ios::trunc); f << "SENTINEL"; if (!f) return 1; }
                dxfRW writer(path.string().c_str());
                if (lossless) writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
                Author source(writer, mode);
                const bool ok = writer.write(&source, version, binary);
                const auto diagnostic = writer.getLastDiagnostic();
                std::cout << name << ' ' << ok << ' ' << source.emitted << ' ' << diagnostic.code << '\n';
            }
}
