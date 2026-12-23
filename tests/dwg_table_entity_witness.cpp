// SPDX-License-Identifier: GPL-2.0-or-later
// Capture bounded AC1021 TABLE projections for comparison with LibreDWG.
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <iomanip>
#include <iostream>
#include <string_view>
#include <unordered_set>

namespace {
void hexBytes(const unsigned char* data, std::size_t size) {
    constexpr char digits[] = "0123456789abcdef";
    std::cout << '"';
    for (std::size_t i = 0; i < size; ++i)
        std::cout << digits[data[i] >> 4] << digits[data[i] & 15];
    std::cout << '"';
}

void hexText(std::string_view text) {
    hexBytes(reinterpret_cast<const unsigned char*>(text.data()), text.size());
}

class TableProbe final : public LC3CompatCheck {
public:
    std::unordered_set<std::uint32_t> handles;
    bool duplicate = false;

    void addTable(const DRW_Table& table) override {
        if (!handles.insert(table.handle).second) {
            duplicate = true;
            return;
        }
        std::cout << "{\"handle\":" << table.handle
                  << ",\"complete\":" << table.m_semanticContentComplete
                  << ",\"block\":" << table.blockRecH.ref
                  << ",\"style\":" << table.m_tableStyleHandle
                  << ",\"flag\":" << table.m_valueFlag
                  << ",\"direction\":[" << table.m_horizontalDirection.x << ","
                  << table.m_horizontalDirection.y << "," << table.m_horizontalDirection.z
                  << "],\"columns\":[";
        bool first = true;
        for (const auto& column : table.m_content.m_columns) {
            if (!first) std::cout << ',';
            first = false;
            std::cout << column.m_width;
        }
        std::cout << "],\"rows\":[";
        first = true;
        for (const auto& row : table.m_content.m_rows) {
            if (!first) std::cout << ',';
            first = false;
            std::cout << "[" << row.m_height << ",[";
            bool firstCell = true;
            for (const auto& cell : row.m_cells) {
                if (!firstCell) std::cout << ',';
                firstCell = false;
                std::cout << "[" << cell.m_type << "," << cell.m_edgeFlags << "," << cell.m_isMerged << ","
                          << cell.m_autoFit << "," << cell.m_mergedWidth << ","
                          << cell.m_mergedHeight << "," << cell.m_rotation << ","
                          << cell.m_valueHandle << ",[";
                bool firstValue = true;
                for (const auto& content : cell.m_contents) {
                    if (!firstValue) std::cout << ',';
                    firstValue = false;
                    const auto& value = content.m_value;
                    std::cout << "[" << content.m_type << ",";
                    hexText(content.m_text);
                    std::cout << "," << value.m_formatFlags << "," << value.m_dataType
                              << "," << value.m_dataSize << "," << value.m_unitType << ",";
                    hexBytes(value.m_rawData.data(), value.m_rawData.size());
                    std::cout << "]";
                }
                std::cout << "]]";
            }
            std::cout << "]]";
        }
        std::cout << "]}\n";
    }
};
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    TableProbe probe;
    dwgR reader(argv[1]);
    std::cout << std::setprecision(17);
    return reader.read(&probe, false) && !probe.duplicate && std::cout ? 0 : 1;
}
