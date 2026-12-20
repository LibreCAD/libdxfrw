// SPDX-License-Identifier: GPL-2.0-or-later
// Generate named VIEW and VPORT records for independent native resave checks.
#include "lc3_compat_check.cpp"

#include <iostream>
#include <string>

namespace {
struct ViewSource final : LC3CompatCheck {
    explicit ViewSource(dwgRW& writer) : writer(writer) {}

    void writeViews() override {
        DRW_View view;
        view.name = "TEST_VIEW";
        view.size = {20, 10, 0};
        view.center = {1, 2, 0};
        view.viewDirectionFromTarget = {0, 0, 1};
        view.targetPoint = {3, 4, 5};
        view.lensLen = 50;
        view.twistAngle = 30;
        view.viewMode = 5;
        accepted = writer.addView(&view) && accepted;
    }

    void writeVports() override {
        DRW_Vport view;
        view.name = "TEST_VPORT";
        view.center = {1, 2, 0};
        view.viewDir = {0, 0, 1};
        view.viewTarget = {3, 4, 5};
        view.height = 10;
        view.ratio = 1.5;
        view.lensHeight = 50;
        view.twistAngle = 30;
        view.viewMode = 5;
        accepted = writer.addVport(&view) && accepted;
    }

    dwgRW& writer;
    bool accepted = true;
};
}

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    const DRW::Version versions[] = {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                    DRW::AC1024, DRW::AC1027, DRW::AC1032};
    const char* names[] = {"AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"};
    for (unsigned i = 0; i < 6; ++i) {
        const std::string path = std::string(argv[1]) + "/" + names[i] + ".dwg";
        dwgRW writer(path.c_str());
        ViewSource source(writer);
        if (!writer.write(&source, versions[i], true) || !source.accepted) {
            std::cerr << "View table write failed: " << names[i] << '\n';
            return 1;
        }
    }
}
