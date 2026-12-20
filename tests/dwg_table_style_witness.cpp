// SPDX-License-Identifier: GPL-2.0-or-later
// Dump the TABLESTYLE fields covered by the independent witness.
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "libdxfrw.h"
#include <iomanip>
#include <iostream>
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
                  << ",\"table_type\":" << t.m_tableCellStyle.m_type
                  << ",\"table_vertical\":" << t.m_tableCellStyle.m_verticalMargin
                  << ",\"table_horizontal\":" << t.m_tableCellStyle.m_horizontalMargin
                  << ",\"title\":" << t.m_titleSuppressed << ",\"header\":" << t.m_headerSuppressed
                  << ",\"rows\":[";
        bool firstRow = true;
        for (const auto& r : t.m_rowStyles) {
            if (!firstRow)
                std::cout << ",";
            firstRow = false;
            std::cout << "[" << r.m_textStyleHandle << "," << r.m_textHeight << ","
                      << r.m_textAlignment << "," << r.m_hasBackgroundColor
                      << "," << r.m_borders.size() << "]";
        }
        std::cout << "],\"cells\":[";
        bool first = true;
        for (const auto& c : t.m_cellStyles) {
            if (!first)
                std::cout << ",";
            first = false;
            std::cout << "[" << c.m_id << "," << c.m_type << "," << c.m_styleClass
                      << "," << std::quoted(c.m_name) << "," << c.m_verticalMargin
                      << "," << c.m_horizontalMargin << "," << c.m_borders.size()
                      << "," << c.m_contentLayout << "," << c.m_mergeFlags
                      << "," << c.m_propertyOverrideFlags << "," << c.m_contentFormat.m_valueDataType
                      << "," << c.m_contentFormat.m_cellAlignment << "," << c.m_contentFormat.m_textHeight << "]";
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
