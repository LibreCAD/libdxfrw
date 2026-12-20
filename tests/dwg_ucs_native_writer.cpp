// SPDX-License-Identifier: GPL-2.0-or-later
// Generate isolated UCS table records for independent native resave checks.
#include "lc3_compat_check.cpp"

#include <iostream>
#include <string>

namespace {
struct UcsSource final : LC3CompatCheck {
    explicit UcsSource(dwgRW& writer) : writer(writer) {}

    void writeUCSs() override {
        DRW_UCS base;
        base.name = "BASE_UCS";
        base.origin = {-1, -2, -3};
        base.xAxisDirection = {1, 0, 0};
        base.yAxisDirection = {0, 1, 0};
        accepted = writer.addUCS(&base);

        DRW_UCS named;
        named.name = "NAMED_UCS";
        named.origin = {4, 5, 6};
        named.xAxisDirection = {1, 0, 0};
        named.yAxisDirection = {0, 1, 0};
        accepted = writer.addUCS(&named) && accepted;

        DRW_UCS test;
        test.name = "TEST_UCS";
        test.origin = {1, 2, 3};
        test.xAxisDirection = {0, 1, 0};
        test.yAxisDirection = {0, 0, 1};
        test.elevation = 4.5;
        test.orthoType = 2;
        test.orthographicOptions.push_back({1, {7, 8, 9}});
        test.orthographicOptions.push_back({3, {10, 11, 12}});
        test.baseUcsHandle.ref = base.handle;
        test.namedUcsHandle.ref = named.handle;
        accepted = writer.addUCS(&test) && accepted;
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
        UcsSource source(writer);
        if (!writer.write(&source, versions[i], true) || !source.accepted) {
            std::cerr << "UCS write failed: " << names[i] << '\n';
            return 1;
        }
    }
}
