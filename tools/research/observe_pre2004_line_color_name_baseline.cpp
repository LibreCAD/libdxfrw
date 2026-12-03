// SPDX-License-Identifier: GPL-2.0-or-later
// Run only against the pinned pre-fix source; generated LINEs, not a producer.
#include "../../tests/lc3_compat_check.cpp"
#include <filesystem>
#include <iostream>

class Fixture final : public LC3CompatCheck {
public:
    explicit Fixture(dxfRW& output) : writer(output) {
        line.colorName = "Palette$Blue";
        line.basePoint = DRW_Coord(1, 2, 3);
        line.secPoint = DRW_Coord(4, 5, 6);
    }
    void writeEntities() override { emitted = writer.writeLine(&line); }
    bool finalizeDxfWrite() override { return emitted; }
    dxfRW& writer;
    DRW_Line line;
    bool emitted = false;
};

int main(int argc, char** argv) {
    if (argc != 2 || !std::filesystem::is_directory(argv[1])) return 2;
    const auto root = std::filesystem::path(argv[1]);
    for (const auto version : {DRW::AC1009, DRW::AC1014, DRW::AC1015, DRW::AC1018}) {
        for (const bool binary : {false, true}) {
            for (const bool lossless : {false, true}) {
                const auto name = std::to_string(static_cast<int>(version))
                    + (binary ? "-binary" : "-ascii")
                    + (lossless ? "-lossless.dxf" : "-compatible.dxf");
                dxfRW writer((root / name).string().c_str());
                if (lossless) writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
                Fixture source(writer);
                const bool ok = writer.write(&source, version, binary);
                if (!ok || !source.emitted || source.line.colorName != "Palette$Blue") return 1;
                std::cout << name << ": accepted; source name retained\n";
            }
        }
    }
}
