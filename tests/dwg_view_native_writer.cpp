// SPDX-License-Identifier: GPL-2.0-or-later
// Generate named VIEW and VPORT records for independent native resave checks.
#include "lc3_compat_check.cpp"

#include <iostream>
#include <string>

namespace {
struct ViewSource final : LC3CompatCheck {
    explicit ViewSource(dwgRW& writer) : writer(writer) {}

    void writeViews() override {
        DRW_UCS baseUcs;
        baseUcs.name = "BASE_UCS";
        baseUcs.origin = {-1, -2, -3};
        baseUcs.xAxisDirection = {1, 0, 0};
        baseUcs.yAxisDirection = {0, 1, 0};
        accepted = writer.addUCS(&baseUcs) && accepted;
        base = baseUcs.handle;
        DRW_UCS namedUcs;
        namedUcs.name = "NAMED_UCS";
        namedUcs.origin = {4, 5, 6};
        namedUcs.xAxisDirection = {1, 0, 0};
        namedUcs.yAxisDirection = {0, 1, 0};
        accepted = writer.addUCS(&namedUcs) && accepted;
        named = namedUcs.handle;
        DRW_View view;
        view.name = "TEST_VIEW";
        view.size = {20, 10, 0};
        view.center = {1, 2, 0};
        view.viewDirectionFromTarget = {0, 0, 1};
        view.targetPoint = {3, 4, 5};
        view.lensLen = 50;
        view.twistAngle = 30;
        view.viewMode = 5;
        view.hasUCS = true;
        view.ucsOrigin = {7, 8, 9};
        view.ucsXAxis = {1, 0, 0};
        view.ucsYAxis = {0, 1, 0};
        view.ucsElevation = 2.5;
        view.ucsOrthoType = 3;
        view.baseUCS_ID = base;
        view.namedUCS_ID = named;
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
        view.ucsOrigin = {7, 8, 9};
        view.ucsXAxis = {1, 0, 0};
        view.ucsYAxis = {0, 1, 0};
        view.ucsElevation = 2.5;
        view.ucsOrthoType = 3;
        view.ucsPerVP = true;
        view.baseUcsHandle = base;
        view.namedUcsHandle = named;
        accepted = writer.addVport(&view) && accepted;

        // A caller-supplied active viewport uses the same typed nulls.
        view.name = "*ACTIVE";
        view.handle = 0;
        view.setDwgCommonObjectState(0, 0, false);
        accepted = writer.addVport(&view) && accepted;
    }

    dwgRW& writer;
    bool accepted = true;
    std::uint32_t base = 0, named = 0;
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
