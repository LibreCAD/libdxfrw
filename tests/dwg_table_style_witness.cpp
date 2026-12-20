// SPDX-License-Identifier: GPL-2.0-or-later
// Dump the TABLESTYLE fields covered by the independent witness.
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "libdxfrw.h"
#include <iomanip>
#include <iostream>
namespace {
void printColor(const DRW_TableStyleCmcColor& c, int index) {
    const int payload = c.m_method == 0xC2 || c.m_method == 0xC8 ? c.m_rgb
        : c.m_method == 0xC3 ? index : -1;
    std::cout << "[" << unsigned(c.m_method) << "," << payload << "]";
}
void printStyle(const DRW_TableStyleCellStyle& c) {
    const auto& f = c.m_contentFormat;
    std::cout << "[" << c.m_id << "," << c.m_type << "," << c.m_styleClass
              << "," << std::quoted(c.m_name) << "," << c.m_hasData
              << "," << c.m_propertyOverrideFlags << "," << c.m_mergeFlags
              << "," << c.m_contentLayout << "," << f.m_propertyOverrideFlags
              << "," << f.m_propertyFlags << "," << f.m_valueDataType
              << "," << f.m_valueUnitType << "," << std::quoted(f.m_valueFormatString)
              << "," << f.m_rotation << "," << f.m_blockScale << "," << f.m_cellAlignment
              << "," << f.m_textStyleHandle << "," << f.m_textHeight
              << "," << c.m_marginOverrideFlags << "," << c.m_verticalMargin
              << "," << c.m_horizontalMargin << "," << c.m_bottomMargin
              << "," << c.m_rightMargin << "," << c.m_marginHorizontalSpacing
              << "," << c.m_marginVerticalSpacing << ",[";
    bool first = true;
    for (const auto& b : c.m_borders) {
        if (!first) std::cout << ",";
        first = false;
        std::cout << "[" << b.m_edgeFlags << "," << b.m_propertyOverrideFlags
                  << "," << b.m_borderType << "," << b.m_lineWeight
                  << "," << b.m_lineTypeHandle << "," << b.m_visible
                  << "," << b.m_doubleLineSpacing << ",";
        printColor(b.m_colorCmc, b.m_color); std::cout << "]";
    }
    std::cout << "],"; printColor(c.m_backgroundColorCmc, c.m_backgroundColor);
    std::cout << ","; printColor(f.m_contentColorCmc, f.m_contentColor); std::cout << "]";
}

void printRow(const DRW_TableStyleRowStyle& r) {
    std::cout << "[" << r.m_textStyleHandle << "," << r.m_textHeight
              << "," << r.m_textAlignment << "," << r.m_hasBackgroundColor
              << "," << r.m_valueDataType << "," << r.m_valueUnitType
              << "," << std::quoted(r.m_valueFormatString) << ",";
    printColor(r.m_textColorCmc, r.m_textColor); std::cout << ",";
    printColor(r.m_fillColorCmc, r.m_fillColor); std::cout << ",[";
    bool first = true;
    for (const auto& b : r.m_borders) {
        if (!first) std::cout << ",";
        first = false;
        std::cout << "[" << b.m_edgeFlags << "," << b.m_lineWeight
                  << "," << b.m_visible << ",";
        printColor(b.m_colorCmc, b.m_color); std::cout << "]";
    }
    std::cout << "]]";
}
}
class TableStyleProbe final : public LC3CompatCheck {
public:
    void addTableStyle(const DRW_TableStyle& t) override {
        std::cout << "{\"handle\":" << t.handle << ",\"name\":" << std::quoted(t.m_name)
                  << ",\"owner\":" << t.parentHandle << ",\"flow\":" << t.m_flowDirection
                  << ",\"flags\":" << t.m_flags << ",\"horizontal\":" << t.m_horizontalCellMargin
                  << ",\"vertical\":" << t.m_verticalCellMargin
                  << ",\"r24\":" << t.m_r24PrefixPresent
                  << ",\"class_version\":" << unsigned(t.m_r24ClassVersion)
                  << ",\"unknown1\":" << t.m_r24UnknownValue1
                  << ",\"unknown2\":" << t.m_r24UnknownValue2
                  << ",\"title\":" << t.m_titleSuppressed << ",\"header\":" << t.m_headerSuppressed
                  << ",\"row_count\":" << t.m_rowStyles.size()
                  << ",\"cell_count\":" << t.m_cellStyles.size()
                  << ",\"details\":[";
        if (t.m_r24PrefixPresent) {
            printStyle(t.m_tableCellStyle);
            std::cout << ",[";
            bool first = true;
            for (const auto& c : t.m_cellStyles) {
                if (!first) std::cout << ",";
                first = false;
                printStyle(c);
            }
            std::cout << "],[]";
        } else {
            std::cout << "null,[],[";
            bool first = true;
            for (const auto& r : t.m_rowStyles) {
                if (!first) std::cout << ",";
                first = false;
                printRow(r);
            }
            std::cout << "]";
        }
        std::cout << "]}\n";
    }
};
int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    std::cout << std::setprecision(17);
    TableStyleProbe p;
    dwgR reader(argv[1]);
    return reader.read(&p, false) ? 0 : 1;
}
