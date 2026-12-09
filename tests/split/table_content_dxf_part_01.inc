#line 2201 "tests/table_content_dxf_tests.cpp"
namespace {
#include "../table_legacy_merge_controls.h"
#include "../table_value_payload_controls.h"
#include "../table_value_profile_controls.h"
#include "../table_reference_controls.h"
#include "../resource_origin_controls.h"
#include "../symbol_origin_controls.h"
#include "../dependency_controls.h"
#include "../style_font_controls.h"
#include "../plotstyle_source_controls.h"
#include "../effective_ownership_controls.h"
#include "../table_geometry_dependency_controls.h"
#include "../entity_dependency_controls.h"
#include "../layout_dependency_controls.h"
#include "../viewucs_source_controls.h"
#include "../viewport_source_controls.h"
#include "../rendering_input_failure_controls.h"
#include "../rendering_source_controls.h"
#include "../object_physical_controls.h"
#include "../render_preset_source_controls.h"
#include "../render_preset_output_controls.h"
#include "../render_preset_graph_output_controls.h"

DRW_TableContentObject tableContentScalarGrid() {
    DRW_TableContentObject table;
    table.handle = 0x5A0u;
    table.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
    table.m_parseComplete = true;
    table.m_semanticContentComplete = true;
    table.m_content.m_name = "generated-grid";
    table.m_content.m_columns = {{"left", 12.0}, {"right", 18.0}};
    table.m_content.m_rows.resize(2u);
    const std::array<std::array<const char*, 2>, 2> values{{
        {{"", "north-east"}},
        {{"south-west", "south-east"}}
    }};
    for (std::size_t rowIndex = 0u; rowIndex < values.size(); ++rowIndex) {
        DRW_TableRow& row = table.m_content.m_rows[rowIndex];
        row.m_height = 5.0 + static_cast<double>(rowIndex);
        row.m_cells.resize(2u);
        for (std::size_t columnIndex = 0u; columnIndex < 2u; ++columnIndex) {
            if (*values[rowIndex][columnIndex] == '\0')
                continue;
            DRW_TableCellContent content;
            content.m_type = 1;
            content.m_text = values[rowIndex][columnIndex];
            content.m_value.m_dataType = 4;
            content.m_value.m_value = DRW_Variant(
                1, UTF8STRING(values[rowIndex][columnIndex]));
            row.m_cells[columnIndex].m_contents.push_back(content);
        }
    }
    return table;
}

bool tableContentGridWriteTests(const std::filesystem::path& dir) {
    const auto fail = [](const char* why) {
        std::cerr << "TABLECONTENT scalar grid: " << why << '\n';
        return false;
    };
    const auto path = dir / "scalar-grid.dxf";
    const auto expected = [](const dx_data& data) {
        if (data.tableContents.size() != 1u)
            return false;
        const DRW_TableContentObject& table = data.tableContents.front();
        if (table.m_content.m_name != "generated-grid"
            || table.m_content.m_columns.size() != 2u
            || table.m_content.m_rows.size() != 2u)
            return false;
        const std::array<std::array<const char*, 2>, 2> values{{
            {{"", "north-east"}},
            {{"south-west", "south-east"}}
        }};
        for (std::size_t row = 0u; row < 2u; ++row) {
            if (table.m_content.m_rows[row].m_cells.size() != 2u)
                return false;
            for (std::size_t column = 0u; column < 2u; ++column) {
                const auto& cell = table.m_content.m_rows[row].m_cells[column];
                if (*values[row][column] == '\0') {
                    if (!cell.m_contents.empty())
                        return false;
                    continue;
                }
                if (cell.m_contents.size() != 1u
                    || cell.m_contents.front().m_type != 1
                    || cell.m_contents.front().m_text != values[row][column]
                    || cell.m_contents.front().m_value.m_dataType != 4
                    || cell.m_contents.front().m_value.m_value.type()
                        != DRW_Variant::STRING
                    || cell.m_contents.front().m_value.m_value.c_str() == nullptr
                    || std::string(cell.m_contents.front().m_value.m_value.c_str())
                        != cell.m_contents.front().m_text)
                    return false;
            }
        }
        return true;
    };
    for (bool binary : {false, true}) {
        dx_data data;
        dx_iface exporter;
        exporter.cData = &data;
        exporter.currentBlock = data.mBlock;
        exporter.addTableContent(tableContentScalarGrid());
        if (!exporter.fileExport(path.string(), DRW::AC1032, binary,
                                 &data, false))
            return fail("2x2 scalar table export failed");
        const auto wire = attdefWireTags(path, binary);
        const auto countTag = [&wire](int code, const char* value) {
            return std::count_if(wire.begin(), wire.end(),
                [code, value](const AttdefWireTag& tag) {
                    return tag.code == code && tag.text == value;
                });
        };
        if (countTag(0, "TABLECONTENT") != 1
            || countTag(1, "LINKEDTABLEDATACOLUMN_BEGIN") != 2
            || countTag(1, "LINKEDTABLEDATAROW_BEGIN") != 2
            || countTag(1, "LINKEDTABLEDATACELL_BEGIN") != 4
            || countTag(309, "LINKEDTABLEDATACELL_END") != 4)
            return fail("wire grid markers/counts differ");
        dx_iface reader;
        dx_data parsed;
        if (!reader.fileImport(path.string(), &parsed, false)
            || !expected(parsed))
            return fail("ASCII/binary 2x2 readback differs");

        DRW_TableCellContent& damaged = data.tableContents.front()
            .m_content.m_rows[1].m_cells[1].m_contents.front();
        const DRW_TableCellContent original = damaged;
        damaged.m_text.clear();
        damaged.m_value.m_dataType = 2;
        damaged.m_value.m_value = DRW_Variant(
            140, std::numeric_limits<double>::quiet_NaN());
        const std::string sentinel = "PRESERVE_TABLECONTENT_GRID_DESTINATION";
        { std::ofstream out(path, std::ios::binary); out << sentinel; }
        if (exporter.fileExport(path.string(), DRW::AC1032, binary,
                                &data, false))
            return fail("non-finite scalar was accepted");
        if (damaged.m_text.size() != 0u
            || damaged.m_value.m_dataType != 2
            || damaged.m_value.m_value.type() != DRW_Variant::DOUBLE
            || !std::isnan(damaged.m_value.m_value.d_val())
            || data.tableContents.size() != 1u
            || data.tableContents.front().m_content.m_rows.size() != 2u
            || data.tableContents.front().m_content.m_rows[0].m_cells.size()
                != 2u)
            return fail("failed export changed caller table model");
        { std::ifstream in(path, std::ios::binary);
          if (std::string(std::istreambuf_iterator<char>(in), {}) != sentinel)
              return fail("failed export changed destination"); }
        damaged = original;
        if (!exporter.fileExport(path.string(), DRW::AC1032, binary,
                                 &data, false))
            return fail("same-writer corrected retry failed");
        dx_data retried;
        if (!reader.fileImport(path.string(), &retried, false)
            || !expected(retried))
            return fail("corrected retry readback differs");
    }
    return true;
}

bool tableCellAppearanceOverrideWriteTests(
        const std::filesystem::path& dir) {
    const auto fail = [](const std::string& why) {
        std::cerr << "AC1018 TABLE cell appearance: " << why << '\n';
        return false;
    };
    const auto path = dir / "table-cell-appearance-override.dxf";
    const auto addModelSpace = [](dx_data& data) {
        DRW_Block_Record record;
        record.handle = 0x1Fu;
        record.name = "*Model_Space";
        data.blockRecords.push_back(record);
    };
    const auto verify = [&](bool binary, bool fillState,
                            int backgroundColor, int contentColor,
                            bool withTextStyle,
                            bool styleByNameOnly) {
        dx_data data;
        dx_iface exporter;
        tableExportReuseDrawing(exporter, data, 0u, false);
        addModelSpace(data);
        DRW_TableCell& cell = data.tables.front().m_content.m_rows[0]
            .m_cells[0];
        cell.m_overrideFlags = withTextStyle ? 0x1Eu : 0x0Eu;
        cell.m_backgroundEnabled = fillState;
        cell.m_fillColorRgb = backgroundColor;
        cell.m_textColorRgb = contentColor;
        if (withTextStyle) {
            DRW_Textstyle style;
            style.handle = 0xA70u;
            style.name = "CELLOVERRIDESTYLE";
            exporter.addTextStyle(style);
            if (styleByNameOnly)
                cell.m_textStyleName = style.name;
            else
                cell.m_textStyleOverrideHandle = style.handle;
        }
        if (!exporter.fileExport(path.string(), DRW::AC1018, binary,
                                 &data, false)) {
            std::string detail = "selected representable fields were refused";
            detail += " (binary=" + std::to_string(binary)
                + ", fill=" + std::to_string(fillState)
                + ", bg=" + std::to_string(backgroundColor)
                + ", content=" + std::to_string(contentColor)
                + ", style=" + std::to_string(withTextStyle) + ")";
            if (exporter.dxfW != nullptr) {
                const DRW_OperationDiagnostic diagnostic =
                    exporter.dxfW->getLastDiagnostic();
                detail += " (" + diagnostic.code + ": "
                    + diagnostic.message + ")";
            }
            return fail(detail);
        }
        const auto tags = attdefWireTags(path, binary);
        std::vector<int> tableCellCodes;
        bool inTable = false;
        for (const AttdefWireTag& tag : tags) {
            if (tag.code == 0) {
                inTable = tag.text == "ACAD_TABLE";
                continue;
            }
            if (inTable)
                tableCellCodes.push_back(tag.code);
        }
        const auto position = [&tableCellCodes](int code) {
            const auto found = std::find(tableCellCodes.begin(),
                                         tableCellCodes.end(), code);
            return found == tableCellCodes.end()
                ? tableCellCodes.size()
                : static_cast<std::size_t>(found - tableCellCodes.begin());
        };
        if (std::count(tableCellCodes.begin(), tableCellCodes.end(), 283) != 1
            || std::count(tableCellCodes.begin(), tableCellCodes.end(), 63) != 1
            || std::count(tableCellCodes.begin(), tableCellCodes.end(), 64) != 1
            || (withTextStyle
                ? std::count(tableCellCodes.begin(), tableCellCodes.end(), 7) != 1
                : std::find(tableCellCodes.begin(), tableCellCodes.end(), 7)
                    != tableCellCodes.end())
            || !(position(177) < position(64)
                && position(64) < position(63)
                && position(63) < position(283)))
            return fail("selected group-code presence or order differs");

        Probe reader;
        dx_data parsed;
        if (!reader.fileImport(path.string(), &parsed, false)
            || parsed.tables.size() != 1u
            || !parsed.tables.front().m_semanticContentComplete)
            return fail("generated ASCII/Binary readback was incomplete");
        const DRW_TableCell& restored = parsed.tables.front()
            .m_content.m_rows[0].m_cells[0];
        if (restored.m_overrideFlags != cell.m_overrideFlags
            || restored.m_backgroundEnabled != fillState
            || restored.m_fillColorRgb != backgroundColor
            || restored.m_textColorRgb != contentColor
            || restored.m_textStyleName
                != (withTextStyle ? "CELLOVERRIDESTYLE" : "")) {
            return fail("cell appearance typed fields differ after readback: flags="
                + std::to_string(restored.m_overrideFlags)
                + " fillState=" + std::to_string(restored.m_backgroundEnabled)
                + " bg=" + std::to_string(restored.m_fillColorRgb)
                + " content=" + std::to_string(restored.m_textColorRgb)
                + " style=" + restored.m_textStyleName);
        }
        return true;
    };

    for (bool binary : {false, true}) {
        if (!verify(binary, false, 0, 256, false, false)
            || !verify(binary, true, 3, 4, true, false)
            || !verify(binary, true, 5, 6, true, true))
            return false;

        dx_data data;
        dx_iface exporter;
        tableExportReuseDrawing(exporter, data, 0u, false);
        addModelSpace(data);
        DRW_TableCell& cell = data.tables.front().m_content.m_rows[0]
            .m_cells[0];
        cell.m_overrideFlags = 0x06u;
        cell.m_fillColorRgb = 3;
        cell.m_fillColorMethod = 1u;
        const std::string sentinel = "PRESERVE_TABLE_CELL_APPEARANCE";
        { std::ofstream output(path, std::ios::binary); output << sentinel; }
        if (exporter.fileExport(path.string(), DRW::AC1018, binary,
                                &data, false))
            return fail("unsupported cell color method was accepted");
        { std::ifstream input(path, std::ios::binary);
          if (std::string(std::istreambuf_iterator<char>(input), {}) != sentinel)
              return fail("refusal changed destination"); }
        if (cell.m_overrideFlags != 0x06u || cell.m_fillColorRgb != 3
            || cell.m_fillColorMethod != 1u)
            return fail("refusal changed the caller model");
        cell.m_fillColorMethod = 0u;
        if (!exporter.fileExport(path.string(), DRW::AC1018, binary,
                                 &data, false))
            return fail("same-writer correction retry failed");
        Probe retryReader;
        dx_data retried;
        if (!retryReader.fileImport(path.string(), &retried, false)
            || retried.tables.size() != 1u
            || !retried.tables.front().m_semanticContentComplete
            || retried.tables.front().m_content.m_rows[0]
                    .m_cells[0].m_fillColorRgb != 3)
            return fail("corrected retry readback differs");

        dx_data unresolved;
        dx_iface unresolvedWriter;
        tableExportReuseDrawing(unresolvedWriter, unresolved, 0u, false);
        addModelSpace(unresolved);
        DRW_TableCell& unresolvedCell = unresolved.tables.front()
            .m_content.m_rows[0].m_cells[0];
        unresolvedCell.m_overrideFlags = 0x10u;
        unresolvedCell.m_textStyleOverrideHandle = 0xA70u;
        { std::ofstream output(path, std::ios::binary); output << sentinel; }
        if (unresolvedWriter.fileExport(path.string(), DRW::AC1018, binary,
                                        &unresolved, false))
            return fail("unresolved text-style hard pointer was accepted");
        { std::ifstream input(path, std::ios::binary);
          if (std::string(std::istreambuf_iterator<char>(input), {}) != sentinel)
              return fail("unresolved style refusal changed destination"); }
    }
    return true;
}

bool tableContentCellBorderVisibilityEdgesWriteTests(
        const std::filesystem::path& dir) {
    const auto fail = [](const std::string& why) {
        std::cerr << "TABLECONTENT cell border visibility: " << why << '\n';
        return false;
    };
    struct BorderExpectation {
        int edge;
        int propertyFlags;
        int color;
        int invisibility;
        int borderType;
        int lineWeight;
        double doubleLineSpacing;
        std::uint32_t lineTypeHandle;
        std::uint8_t cmcFields;
    };
    constexpr std::uint32_t sourceLineTypeHandle = 0xC102u;
    const std::array<std::vector<BorderExpectation>, 2> borderProfiles{{
        {{1, 0x10, 0, 1, 0, 0, 0.0, 0u, 0u},
         {2, 0x08, 7, 0, 0, 0, 0.0, 0u, 0u},
         {4, 0x18, 3, 1, 0, 0, 0.0, 0u, 0u},
         {8, 0x01, 0, 0, 1, 0, 0.0, 0u, 0u},
         {0x10, 0x02, 0, 0, 0, 25, 0.0, 0u, 0u},
         {0x20, 0x1B, 12, 1, 1, 50, 0.0, 0u, 0u}},
        {{0x03, 0x0A, 7, 0, 0, -2, 0.0, 0u, 0u},
         {0x0C, 0x11, 0, 1, 1, 0, 0.0, 0u, 0u},
         {0x30, 0x3D, 3, 1, 2, 0, 0.5,
          sourceLineTypeHandle, 0u}}
    }};
    constexpr std::array<std::uint8_t, 3> extendedCmcProfiles{{1u, 3u, 7u}};
    constexpr std::size_t basicRuns = 2u;
    constexpr std::size_t runCount = basicRuns + extendedCmcProfiles.size() * 2u;
    for (std::size_t run = 0; run < runCount; ++run) {
        const std::size_t profile = run < basicRuns ? 0u : 1u;
        const bool binary = run < basicRuns ? run != 0u
            : (run - basicRuns) % 2u != 0u;
        std::vector<BorderExpectation> expectedBorders = borderProfiles[profile];
        if (profile == 1u) {
            expectedBorders.back().cmcFields =
                extendedCmcProfiles[(run - basicRuns) / 2u];
        }
        const auto path = dir / (std::string("cell-border-edges-")
            + std::to_string(profile) + "-cmc-"
            + std::to_string(expectedBorders.back().cmcFields)
            + (binary ? "-binary.dxf" : "-ascii.dxf"));
        dx_data data;
        dx_iface exporter;
        exporter.cData = &data;
        exporter.currentBlock = data.mBlock;
        if (profile == 1u) {
            DRW_LType lineType;
            lineType.handle = sourceLineTypeHandle;
            lineType.name = "BorderDash";
            lineType.path = {0.5, -0.25};
            exporter.addLType(lineType);
        }
        DRW_TableContentObject table = tableContentScalarGrid();
        auto metadata = std::make_shared<DRW_TableContentDxfMetadata>();
        metadata->m_columns.resize(table.m_content.m_columns.size());
        for (auto& column : metadata->m_columns)
            column.m_style.m_type = 3;
        metadata->m_rows.resize(table.m_content.m_rows.size());
        for (std::size_t row = 0; row < metadata->m_rows.size(); ++row) {
            auto& detail = metadata->m_rows[row];
            detail.m_scope.m_style.m_type = 2;
            detail.m_cells.resize(table.m_content.m_rows[row].m_cells.size());
            for (auto& cell : detail.m_cells)
                cell.m_scope.m_style.m_type = 1;
            for (std::size_t column = 0;
                 column < detail.m_cells.size(); ++column)
                detail.m_cells[column].m_contentFormats.resize(
                    table.m_content.m_rows[row].m_cells[column]
                        .m_contents.size());
        }
        metadata->m_tableStyle.m_type = 4;
        DRW_TableStyleCellStyle& cellStyle =
            metadata->m_rows[0].m_cells[0].m_scope.m_style;
        cellStyle.m_hasData = true;
        for (const BorderExpectation& expected : expectedBorders) {
            DRW_TableStyleBorder border;
            border.m_edgeFlags = expected.edge;
            border.m_propertyOverrideFlags = expected.propertyFlags;
            border.m_color = expected.color;
            border.m_visible = expected.invisibility;
            border.m_borderType = expected.borderType;
            border.m_lineWeight = expected.lineWeight;
            border.m_doubleLineSpacing = expected.doubleLineSpacing;
            border.m_lineTypeHandle = expected.lineTypeHandle;
            if ((expected.cmcFields & 0x01u) != 0u) {
                border.m_colorCmc.m_rgb = 0x123456;
                border.m_colorCmc.m_method = 0xC2u;
                if ((expected.cmcFields & 0x02u) != 0u) {
                    border.m_colorCmc.m_flags |= 0x01u;
                    border.m_colorCmc.m_name = "Accent Red é";
                }
                if ((expected.cmcFields & 0x04u) != 0u) {
                    border.m_colorCmc.m_flags |= 0x02u;
                    border.m_colorCmc.m_bookName = "Generated Palette Ω";
                }
            }
            cellStyle.m_borders.push_back(border);
        }
        table.m_dxfMetadata = metadata;
        exporter.addTableContent(table);

        if (!exporter.fileExport(path.string(), DRW::AC1027, binary,
                                 &data, false)) {
            std::string diagnosticText = "writer diagnostic unavailable";
            if (exporter.dxfW != nullptr) {
                const DRW_OperationDiagnostic diagnostic =
                    exporter.dxfW->getLastDiagnostic();
                diagnosticText = diagnostic.code + " " + diagnostic.message;
            }
            return fail("selected cell border profile "
                + std::to_string(profile) + " CMC "
                + std::to_string(expectedBorders.back().cmcFields)
                + (binary ? " binary" : " ASCII") + " was refused: "
                + diagnosticText);
        }

        std::uint32_t emittedLineTypeHandle = 0u;
        std::string emittedLineTypeHandleText = "0";
        if (profile == 1u) {
            bool inTableHeader = false;
            bool inLineTypeTable = false;
            bool inLineTypeRecord = false;
            std::uint32_t currentLineTypeHandle = 0u;
            std::string currentLineTypeOwner;
            std::string currentLineTypeHandleText;
            for (const AttdefWireTag& tag : attdefWireTags(path, binary)) {
                if (tag.code == 0) {
                    if (tag.text == "TABLE") {
                        inTableHeader = true;
                        inLineTypeTable = false;
                    } else if (tag.text == "ENDTAB") {
                        inTableHeader = false;
                        inLineTypeTable = false;
                    }
                    inLineTypeRecord = tag.text == "LTYPE"
                        && inLineTypeTable;
                    currentLineTypeHandle = 0u;
                    currentLineTypeOwner.clear();
                    currentLineTypeHandleText.clear();
                } else if (inTableHeader && tag.code == 2) {
                    inLineTypeTable = tag.text == "LTYPE";
                    inTableHeader = false;
                } else if (inLineTypeRecord && tag.code == 5) {
                    currentLineTypeHandle = static_cast<std::uint32_t>(
                        std::stoul(tag.text, nullptr, 16));
                    currentLineTypeHandleText = tag.text;
                } else if (inLineTypeRecord && tag.code == 330) {
                    currentLineTypeOwner = tag.text;
                } else if (inLineTypeRecord && tag.code == 2
                           && tag.text == "BorderDash") {
                    emittedLineTypeHandle = currentLineTypeHandle;
                    emittedLineTypeHandleText = currentLineTypeHandleText;
                    if (currentLineTypeOwner != "5")
                        return fail("custom border LTYPE owner is not LTYPE table");
                }
            }
            if (emittedLineTypeHandle == 0u)
                return fail("custom border LTYPE output identity is missing");
            if (emittedLineTypeHandle == sourceLineTypeHandle)
                return fail("custom border LTYPE handle was not remapped");
            if (emittedLineTypeHandleText.empty())
                return fail("custom border LTYPE identity field is missing");
        }
        const auto emittedLineTypeIsUnique = [emittedLineTypeHandle](
                const dx_data& parsed) {
            const auto matches = std::count_if(
                parsed.lineTypes.begin(), parsed.lineTypes.end(),
                [emittedLineTypeHandle](const DRW_LType& lineType) {
                    return lineType.handle == emittedLineTypeHandle
                        && lineType.name == "BorderDash";
                });
            return emittedLineTypeHandle == 0u
                ? matches == 0 : matches == 1;
        };

        struct BorderWire {
            int edge = 0;
            int propertyFlags = -1;
            int borderType = -1;
            int color = -1;
            int colorRgb = -1;
            std::string colorName;
            std::string colorBookName;
            int lineWeight = -1;
            std::string lineType;
            int invisibility = -1;
            double doubleLineSpacing = -1.0;
        };
        const std::vector<AttdefWireTag> wire = attdefWireTags(path, binary);
        std::vector<BorderWire> borders;
        int cellStyleBorderCount = -1;
        int cellStyleHasData = -1;
        int cellStyleType = -1;
        bool inCellStyle = false;
        bool inGridFormat = false;
        BorderWire current;
        for (std::size_t index = 0; index < wire.size(); ++index) {
            const AttdefWireTag& tag = wire[index];
            if (tag.code == 1 && tag.text == "TABLEFORMAT_BEGIN") {
                inCellStyle = true;
                cellStyleType = -1;
                cellStyleHasData = -1;
                cellStyleBorderCount = -1;
            } else if (inCellStyle && cellStyleType == -1
                       && tag.code == 90) {
                cellStyleType = static_cast<int>(tag.integer);
            } else if (inCellStyle && cellStyleType == 1
                       && cellStyleHasData == -1 && tag.code == 170) {
                cellStyleHasData = static_cast<int>(tag.integer);
            } else if (inCellStyle && cellStyleType == 1 && tag.code == 94) {
                cellStyleBorderCount = static_cast<int>(tag.integer);
            }
            if (tag.code == 1 && tag.text == "GRIDFORMAT_BEGIN") {
                if (!inCellStyle || cellStyleType != 1
                    || cellStyleHasData != 1 || index < 2u
                    || wire[index - 1u].code != 302
                    || wire[index - 1u].text != "GRIDFORMAT"
                    || wire[index - 2u].code != 95)
                    return fail("GRIDFORMAT marker is detached from its cell edge");
                current = BorderWire{};
                current.edge = static_cast<int>(wire[index - 2u].integer);
                inGridFormat = true;
            } else if (inGridFormat) {
                if (tag.code == 90)
                    current.propertyFlags = static_cast<int>(tag.integer);
                else if (tag.code == 91)
                    current.borderType = static_cast<int>(tag.integer);
                else if (tag.code == 62)
                    current.color = static_cast<int>(tag.integer);
                else if (tag.code == 420)
                    current.colorRgb = static_cast<int>(tag.integer);
                else if (tag.code == 430)
                    current.colorName = tag.text;
                else if (tag.code == 431)
                    current.colorBookName = tag.text;
                else if (tag.code == 92)
                    current.lineWeight = static_cast<int>(tag.integer);
                else if (tag.code == 340)
                    current.lineType = tag.text;
                else if (tag.code == 93)
                    current.invisibility = static_cast<int>(tag.integer);
                else if (tag.code == 40)
                    current.doubleLineSpacing = tag.real;
                else if (tag.code == 309 && tag.text == "GRIDFORMAT_END") {
                    if (cellStyleBorderCount
                        != static_cast<int>(expectedBorders.size()))
                        return fail("cell TABLEFORMAT border count differs");
                    borders.push_back(current);
                    inGridFormat = false;
                }
            }
            if (tag.code == 309 && tag.text == "TABLEFORMAT_END")
                inCellStyle = false;
        }
        if (inGridFormat || borders.size() != expectedBorders.size())
            return fail("physical wire border count differs");
        for (std::size_t index = 0; index < expectedBorders.size(); ++index) {
            const BorderWire& border = borders[index];
            const BorderExpectation& expected = expectedBorders[index];
            if (border.edge != expected.edge
                || border.propertyFlags != expected.propertyFlags
                || border.borderType != expected.borderType
                || border.color != expected.color
                || border.colorRgb != ((expected.cmcFields & 0x01u) != 0u
                    ? 0x123456 : -1)
                || border.colorName != ((expected.cmcFields & 0x02u) != 0u
                    ? ((expected.cmcFields & 0x04u) != 0u
                        ? "Generated Palette Ω$Accent Red é"
                        : "Accent Red é") : "")
                || !border.colorBookName.empty()
                || border.lineWeight != expected.lineWeight
                || border.lineType != (expected.lineTypeHandle == 0u
                    ? "0" : emittedLineTypeHandleText)
                || border.invisibility != expected.invisibility
                || border.doubleLineSpacing != expected.doubleLineSpacing)
                return fail("physical border edge fields changed");
        }

        dx_iface reader;
        dx_data parsed;
        if (!reader.fileImport(path.string(), &parsed, false)
            || parsed.tableContents.size() != 1u
            || !parsed.tableContents.front().m_dxfMetadata)
            return fail("fresh table readback is missing");
        if (!emittedLineTypeIsUnique(parsed))
            return fail("fresh readback LTYPE identity is missing or ambiguous");
        const auto& readStyle = parsed.tableContents.front().m_dxfMetadata
            ->m_rows[0].m_cells[0].m_scope.m_style;
        if (readStyle.m_borders.size() != expectedBorders.size())
            return fail("typed readback border count differs");
        for (std::size_t index = 0; index < expectedBorders.size(); ++index) {
            const DRW_TableStyleBorder& border = readStyle.m_borders[index];
            const BorderExpectation& expected = expectedBorders[index];
            if (border.m_edgeFlags != expected.edge
                || border.m_propertyOverrideFlags != expected.propertyFlags
                || border.m_borderType != expected.borderType
                || border.m_color != expected.color
                || border.m_colorCmc.m_rgb != ((expected.cmcFields & 0x01u) != 0u
                    ? 0x123456 : -1)
                || border.m_colorCmc.m_name != ((expected.cmcFields & 0x02u) != 0u
                    ? "Accent Red é" : "")
                || border.m_colorCmc.m_bookName != ((expected.cmcFields & 0x04u) != 0u
                    ? "Generated Palette Ω" : "")
                || border.m_colorCmc.m_method
                    != ((expected.cmcFields & 0x01u) != 0u
                    ? 0xC2u : 0u)
                || border.m_colorCmc.m_flags
                    != static_cast<std::uint8_t>((expected.cmcFields >> 1u) & 0x03u)
                || border.m_lineWeight != expected.lineWeight
                || border.m_lineTypeHandle
                    != (expected.lineTypeHandle == 0u
                        ? 0u : emittedLineTypeHandle)
                || border.m_visible != expected.invisibility
                || border.m_doubleLineSpacing
                    != expected.doubleLineSpacing)
                return fail("typed border edge fields changed");
        }

        auto& styleBorders = metadata->m_rows[0].m_cells[0].m_scope.m_style
            .m_borders;
        const auto lineWeightBorder = std::find_if(
            styleBorders.begin(), styleBorders.end(),
            [](const DRW_TableStyleBorder& border) {
                return (static_cast<std::uint32_t>(
                    border.m_propertyOverrideFlags) & 0x02u) != 0u;
            });
        if (lineWeightBorder == styleBorders.end())
            return fail("test profile has no selected lineweight border");
        const int originalLineWeight = lineWeightBorder->m_lineWeight;
        lineWeightBorder->m_lineWeight = 26;
        const std::string lineWeightSentinel =
            "PRESERVE_TABLECONTENT_LINEWEIGHT_DESTINATION";
        { std::ofstream out(path, std::ios::binary);
          out << lineWeightSentinel; }
        if (exporter.fileExport(path.string(), DRW::AC1027, binary,
                                &data, false))
            return fail("unsupported lineweight value was accepted");
        { std::ifstream in(path, std::ios::binary);
          if (std::string(std::istreambuf_iterator<char>(in), {})
              != lineWeightSentinel)
              return fail("lineweight refusal changed the existing destination"); }
        if (lineWeightBorder->m_lineWeight != 26)
            return fail("lineweight refusal changed the caller model");
        lineWeightBorder->m_lineWeight = originalLineWeight;

        const auto doubleBorder = std::find_if(
            styleBorders.begin(), styleBorders.end(),
            [](const DRW_TableStyleBorder& border) {
                return (static_cast<std::uint32_t>(
                    border.m_propertyOverrideFlags) & 0x20u) != 0u;
            });
        if (profile == 1u && doubleBorder == styleBorders.end())
            return fail("double-spacing profile has no selected border");
        if (doubleBorder != styleBorders.end()) {
            const double originalSpacing = doubleBorder->m_doubleLineSpacing;
            doubleBorder->m_doubleLineSpacing = -0.25;
            const std::string spacingSentinel =
                "PRESERVE_TABLECONTENT_SPACING_DESTINATION";
            { std::ofstream out(path, std::ios::binary);
              out << spacingSentinel; }
            if (exporter.fileExport(path.string(), DRW::AC1027, binary,
                                    &data, false))
                return fail("negative double-line spacing was accepted");
            { std::ifstream in(path, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(in), {})
                  != spacingSentinel)
                  return fail("spacing refusal changed the destination"); }
            if (doubleBorder->m_doubleLineSpacing != -0.25)
                return fail("spacing refusal changed the caller model");
            doubleBorder->m_doubleLineSpacing = originalSpacing;
        }

        const auto lineTypeBorder = std::find_if(
            styleBorders.begin(), styleBorders.end(),
            [](const DRW_TableStyleBorder& border) {
                return (static_cast<std::uint32_t>(
                    border.m_propertyOverrideFlags) & 0x04u) != 0u;
            });
        if (profile == 1u && lineTypeBorder == styleBorders.end())
            return fail("linetype profile has no selected border");
        if (lineTypeBorder != styleBorders.end()) {
            const std::uint32_t originalLineTypeHandle =
                lineTypeBorder->m_lineTypeHandle;
            lineTypeBorder->m_lineTypeHandle = 0xC103u;
            const std::string lineTypeSentinel =
                "PRESERVE_TABLECONTENT_LINETYPE_DESTINATION";
            { std::ofstream out(path, std::ios::binary);
              out << lineTypeSentinel; }
            if (exporter.fileExport(path.string(), DRW::AC1027, binary,
                                    &data, false))
                return fail("unresolved border LTYPE target was accepted");
            { std::ifstream in(path, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(in), {})
                  != lineTypeSentinel)
                  return fail("linetype refusal changed the destination"); }
            if (lineTypeBorder->m_lineTypeHandle != 0xC103u)
                return fail("linetype refusal changed the caller model");
            lineTypeBorder->m_lineTypeHandle = originalLineTypeHandle;
        }

        const auto extendedColorBorder = std::find_if(
            styleBorders.begin(), styleBorders.end(),
            [](const DRW_TableStyleBorder& border) {
                return (static_cast<std::uint32_t>(
                    border.m_propertyOverrideFlags) & 0x08u) != 0u
                    && border.m_colorCmc.m_rgb >= 0;
            });
        if (profile == 1u
            && extendedColorBorder == styleBorders.end())
            return fail("extended-color profile has no RGB border");
        if (extendedColorBorder != styleBorders.end()) {
            const std::uint8_t originalMethod =
                extendedColorBorder->m_colorCmc.m_method;
            extendedColorBorder->m_colorCmc.m_method = 0xFFu;
            const std::string colorSentinel =
                "PRESERVE_TABLECONTENT_COLOR_DESTINATION";
            { std::ofstream out(path, std::ios::binary);
              out << colorSentinel; }
            if (exporter.fileExport(path.string(), DRW::AC1027, binary,
                                    &data, false))
                return fail("unsupported border CMC method was accepted");
            { std::ifstream in(path, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(in), {})
                  != colorSentinel)
                  return fail("CMC refusal changed the destination"); }
            if (extendedColorBorder->m_colorCmc.m_method != 0xFFu)
                return fail("CMC refusal changed the caller model");
            extendedColorBorder->m_colorCmc.m_method = originalMethod;

            const std::uint8_t originalFlags =
                extendedColorBorder->m_colorCmc.m_flags;
            extendedColorBorder->m_colorCmc.m_flags ^= 0x01u;
            { std::ofstream out(path, std::ios::binary);
              out << colorSentinel; }
            if (exporter.fileExport(path.string(), DRW::AC1027, binary,
                                    &data, false))
                return fail("inconsistent CMC name flags were accepted");
            { std::ifstream in(path, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(in), {})
                  != colorSentinel)
                  return fail("CMC flags refusal changed the destination"); }
            if (extendedColorBorder->m_colorCmc.m_flags
                != static_cast<std::uint8_t>(originalFlags ^ 0x01u))
                return fail("CMC flags refusal changed the caller model");
            extendedColorBorder->m_colorCmc.m_flags = originalFlags;
        }

        DRW_TableStyleBorder& invalidBorder = styleBorders.front();
        const int originalBorderProperties =
            invalidBorder.m_propertyOverrideFlags;
        invalidBorder.m_propertyOverrideFlags = 0x40;
        const std::string sentinel = "PRESERVE_TABLECONTENT_BORDER_DESTINATION";
        { std::ofstream out(path, std::ios::binary); out << sentinel; }
        if (exporter.fileExport(path.string(), DRW::AC1027, binary,
                                &data, false))
            return fail("unsupported border property override was accepted");
        { std::ifstream in(path, std::ios::binary);
          if (std::string(std::istreambuf_iterator<char>(in), {}) != sentinel)
              return fail("border refusal changed the existing destination"); }
        if (invalidBorder.m_propertyOverrideFlags != 0x40)
            return fail("border refusal changed the caller model");
        invalidBorder.m_propertyOverrideFlags = originalBorderProperties;
        if (!exporter.fileExport(path.string(), DRW::AC1027, binary,
                                 &data, false))
            return fail("same-adapter corrected border retry failed for profile "
                + std::to_string(profile) + (binary ? " binary" : " ASCII"));
        dx_data retried;
        if (!reader.fileImport(path.string(), &retried, false)
            || retried.tableContents.size() != 1u
            || !retried.tableContents.front().m_dxfMetadata
            || retried.tableContents.front().m_dxfMetadata->m_rows[0]
                .m_cells[0].m_scope.m_style.m_borders.size()
                    != expectedBorders.size())
            return fail("corrected border retry readback differs");
        if (!emittedLineTypeIsUnique(retried))
            return fail("corrected retry LTYPE identity is missing or ambiguous");
        const auto& retriedBorders = retried.tableContents.front()
            .m_dxfMetadata->m_rows[0].m_cells[0].m_scope.m_style.m_borders;
        for (std::size_t index = 0; index < expectedBorders.size(); ++index) {
            const DRW_TableStyleBorder& border = retriedBorders[index];
            const BorderExpectation& expected = expectedBorders[index];
            if (border.m_edgeFlags != expected.edge
                || border.m_propertyOverrideFlags != expected.propertyFlags
                || border.m_borderType != expected.borderType
                || border.m_color != expected.color
                || border.m_colorCmc.m_rgb != ((expected.cmcFields & 0x01u) != 0u
                    ? 0x123456 : -1)
                || border.m_colorCmc.m_name != ((expected.cmcFields & 0x02u) != 0u
                    ? "Accent Red é" : "")
                || border.m_colorCmc.m_bookName != ((expected.cmcFields & 0x04u) != 0u
                    ? "Generated Palette Ω" : "")
                || border.m_colorCmc.m_method
                    != ((expected.cmcFields & 0x01u) != 0u
                    ? 0xC2u : 0u)
                || border.m_colorCmc.m_flags
                    != static_cast<std::uint8_t>((expected.cmcFields >> 1u) & 0x03u)
                || border.m_lineWeight != expected.lineWeight
                || border.m_lineTypeHandle
                    != (expected.lineTypeHandle == 0u
                        ? 0u : emittedLineTypeHandle)
                || border.m_visible != expected.invisibility
                || border.m_doubleLineSpacing
                    != expected.doubleLineSpacing)
                return fail("corrected border retry fields differ");
        }
    }
    std::cout << "TABLECONTENT cell border transport: one-hot/grouped edges, "
                 "indexed/extended colors, visibility, single/double type, "
                 "lineweight, linetype and spacing, "
                 "ASCII/binary readback, refusal and retry passed\n";
    return true;
}

bool tableContentRowMarginWriteTests(const std::filesystem::path& dir) {
    const auto fail = [](const char* why) {
        std::cerr << "TABLECONTENT row margin: " << why << '\n';
        return false;
    };
    const auto path = dir / "row-margin.dxf";
    const std::array<double, 6> expectedMargins{{
        0.125, 0.25, 0.375, 0.5, 0.625, 0.75
    }};
    for (bool binary : {false, true}) {
        dx_data data;
        dx_iface exporter;
        exporter.cData = &data;
        exporter.currentBlock = data.mBlock;
        DRW_TableContentObject table = tableContentScalarGrid();
        auto metadata = std::make_shared<DRW_TableContentDxfMetadata>();
        metadata->m_columns.resize(table.m_content.m_columns.size());
        for (auto& column : metadata->m_columns)
            column.m_style.m_type = 3;
        metadata->m_rows.resize(table.m_content.m_rows.size());
        for (std::size_t row = 0; row < metadata->m_rows.size(); ++row) {
            auto& detail = metadata->m_rows[row];
            detail.m_scope.m_style.m_type = 2;
            detail.m_cells.resize(table.m_content.m_rows[row].m_cells.size());
            for (auto& cell : detail.m_cells)
                cell.m_scope.m_style.m_type = 1;
            for (std::size_t column = 0;
                 column < detail.m_cells.size(); ++column)
                detail.m_cells[column].m_contentFormats.resize(
                    table.m_content.m_rows[row].m_cells[column].m_contents.size());
        }
        metadata->m_tableStyle.m_type = 4;
        auto& rowStyle = metadata->m_rows[0].m_scope.m_style;
        rowStyle.m_hasData = true;
        rowStyle.m_marginOverrideFlags = 1;
        rowStyle.m_verticalMargin = expectedMargins[0];
        rowStyle.m_horizontalMargin = expectedMargins[1];
        rowStyle.m_bottomMargin = expectedMargins[2];
        rowStyle.m_rightMargin = expectedMargins[3];
        rowStyle.m_marginHorizontalSpacing = expectedMargins[4];
        rowStyle.m_marginVerticalSpacing = expectedMargins[5];
        table.m_dxfMetadata = metadata;
        exporter.addTableContent(table);

        if (!exporter.fileExport(path.string(), DRW::AC1027, binary,
                                 &data, false))
            return fail("selected row-scope margin export failed");

        const auto wire = attdefWireTags(path, binary);
        std::vector<int> rowStyleTypes;
        std::vector<int> rowHasData;
        std::vector<int> rowMarginFlags;
        std::vector<double> rowMargins;
        bool inFormattedRow = false;
        bool inRowStyle = false;
        bool inRowMargin = false;
        int styleType = -1;
        int hasData = -1;
        int marginFlags = -1;
        for (const AttdefWireTag& tag : wire) {
            if (tag.code == 1
                && tag.text == "FORMATTEDTABLEDATAROW_BEGIN") {
                inFormattedRow = true;
            } else if (inFormattedRow && tag.code == 1
                       && tag.text == "TABLEFORMAT_BEGIN") {
                inRowStyle = true;
                styleType = -1;
                hasData = -1;
                marginFlags = -1;
            } else if (inRowStyle && tag.code == 90 && styleType == -1) {
                styleType = static_cast<int>(tag.integer);
            } else if (inRowStyle && tag.code == 170 && hasData == -1) {
                hasData = static_cast<int>(tag.integer);
            } else if (inRowStyle && tag.code == 171
                       && marginFlags == -1) {
                marginFlags = static_cast<int>(tag.integer);
            } else if (inRowStyle && tag.code == 1
                       && tag.text == "CELLMARGIN_BEGIN") {
                inRowMargin = true;
            } else if (inRowMargin && tag.code == 40) {
                rowMargins.push_back(tag.real);
            } else if (inRowMargin && tag.code == 309
                       && tag.text == "CELLMARGIN_END") {
                inRowMargin = false;
            } else if (inRowStyle && tag.code == 309
                       && tag.text == "TABLEFORMAT_END") {
                rowStyleTypes.push_back(styleType);
                rowHasData.push_back(hasData);
                rowMarginFlags.push_back(marginFlags);
                inRowStyle = false;
            } else if (inFormattedRow && tag.code == 309
                       && tag.text == "FORMATTEDTABLEDATAROW_END") {
                inFormattedRow = false;
            }
        }
        if (rowStyleTypes != std::vector<int>{2, 2}
            || rowHasData != std::vector<int>{1, 0}
            || rowMarginFlags != std::vector<int>{1, -1}
            || rowMargins.size() != expectedMargins.size())
            return fail("row TABLEFORMAT fields or six-value span differ");
        for (std::size_t i = 0; i < expectedMargins.size(); ++i) {
            if (rowMargins[i] != expectedMargins[i])
                return fail("row CELLMARGIN value order differs");
        }

        dx_iface reader;
        dx_data parsed;
        if (!reader.fileImport(path.string(), &parsed, false)
            || parsed.tableContents.size() != 1u
            || !parsed.tableContents.front().m_dxfMetadata)
            return fail("row margin typed metadata readback missing");
        const auto& parsedRows =
            parsed.tableContents.front().m_dxfMetadata->m_rows;
        if (parsedRows.size() != 2u
            || parsedRows[0].m_scope.m_style.m_type != 2
            || !parsedRows[0].m_scope.m_style.m_hasData
            || parsedRows[0].m_scope.m_style.m_marginOverrideFlags != 1
            || parsedRows[0].m_scope.m_style.m_verticalMargin
                != expectedMargins[0]
            || parsedRows[0].m_scope.m_style.m_horizontalMargin
                != expectedMargins[1]
            || parsedRows[0].m_scope.m_style.m_bottomMargin
                != expectedMargins[2]
            || parsedRows[0].m_scope.m_style.m_rightMargin
                != expectedMargins[3]
            || parsedRows[0].m_scope.m_style.m_marginHorizontalSpacing
                != expectedMargins[4]
            || parsedRows[0].m_scope.m_style.m_marginVerticalSpacing
                != expectedMargins[5]
            || parsedRows[1].m_scope.m_style.m_type != 2
            || parsedRows[1].m_scope.m_style.m_hasData)
            return fail("row margin values or default sibling changed on readback");

        const double originalHorizontalMargin = rowStyle.m_horizontalMargin;
        rowStyle.m_horizontalMargin = -0.25;
        const std::string sentinel = "PRESERVE_TABLECONTENT_ROW_MARGIN";
        { std::ofstream out(path, std::ios::binary); out << sentinel; }
        if (exporter.fileExport(path.string(), DRW::AC1027, binary,
                                &data, false))
            return fail("negative row margin was accepted");
        { std::ifstream in(path, std::ios::binary);
          if (std::string(std::istreambuf_iterator<char>(in), {}) != sentinel)
              return fail("invalid row margin export changed destination"); }
        if (data.tableContents.size() != 1u
            || rowStyle.m_horizontalMargin != -0.25)
            return fail("failed row margin export changed caller model");
        rowStyle.m_horizontalMargin = originalHorizontalMargin;
        if (!exporter.fileExport(path.string(), DRW::AC1027, binary,
                                 &data, false))
            return fail("same-adapter corrected row margin retry failed");
        dx_data retried;
        if (!reader.fileImport(path.string(), &retried, false)
            || retried.tableContents.size() != 1u
            || !retried.tableContents.front().m_dxfMetadata
            || retried.tableContents.front().m_dxfMetadata->m_rows[0]
                    .m_scope.m_style.m_horizontalMargin
                != originalHorizontalMargin)
            return fail("corrected row margin retry readback differs");
    }
    return true;
}

bool tableContentColumnTableMarginWriteTests(
        const std::filesystem::path& dir) {
    const auto fail = [](const char* why) {
        std::cerr << "TABLECONTENT column/table margin: " << why << '\n';
        return false;
    };
    const std::array<double, 6> expectedMargins{{
        0.875, 1.0, 1.125, 1.25, 1.375, 1.5
    }};
    for (int styleType : {3, 4}) {
        for (bool binary : {false, true}) {
            const auto path = dir / (styleType == 3
                ? "column-margin.dxf" : "table-margin.dxf");
            dx_data data;
            dx_iface exporter;
            exporter.cData = &data;
            exporter.currentBlock = data.mBlock;
            DRW_TableContentObject table = tableContentScalarGrid();
            auto metadata = std::make_shared<DRW_TableContentDxfMetadata>();
            metadata->m_columns.resize(table.m_content.m_columns.size());
            for (auto& column : metadata->m_columns)
                column.m_style.m_type = 3;
            metadata->m_rows.resize(table.m_content.m_rows.size());
            for (std::size_t row = 0; row < metadata->m_rows.size(); ++row) {
                auto& detail = metadata->m_rows[row];
                detail.m_scope.m_style.m_type = 2;
                detail.m_cells.resize(table.m_content.m_rows[row].m_cells.size());
                for (auto& cell : detail.m_cells)
                    cell.m_scope.m_style.m_type = 1;
                for (std::size_t column = 0;
                     column < detail.m_cells.size(); ++column)
                    detail.m_cells[column].m_contentFormats.resize(
                        table.m_content.m_rows[row].m_cells[column]
                            .m_contents.size());
            }
            metadata->m_tableStyle.m_type = 4;
            DRW_TableStyleCellStyle& selectedStyle = styleType == 3
                ? metadata->m_columns[0].m_style : metadata->m_tableStyle;
            selectedStyle.m_hasData = true;
            selectedStyle.m_marginOverrideFlags = 1;
            selectedStyle.m_verticalMargin = expectedMargins[0];
            selectedStyle.m_horizontalMargin = expectedMargins[1];
            selectedStyle.m_bottomMargin = expectedMargins[2];
            selectedStyle.m_rightMargin = expectedMargins[3];
            selectedStyle.m_marginHorizontalSpacing = expectedMargins[4];
            selectedStyle.m_marginVerticalSpacing = expectedMargins[5];
            table.m_dxfMetadata = metadata;
            exporter.addTableContent(table);

            if (!exporter.fileExport(path.string(), DRW::AC1027, binary,
                                     &data, false))
                return fail("selected column/table margin export failed");

            struct StyleWire {
                int hasData = -1;
                int marginFlags = -1;
                std::vector<double> margins;
            };
            std::vector<StyleWire> targetStyles;
            bool inStyle = false;
            bool inMargin = false;
            int wireStyleType = -1;
            StyleWire wireStyle;
            for (const AttdefWireTag& tag : attdefWireTags(path, binary)) {
                if (tag.code == 1 && tag.text == "TABLEFORMAT_BEGIN") {
                    inStyle = true;
                    inMargin = false;
                    wireStyleType = -1;
                    wireStyle = StyleWire{};
                } else if (inStyle && tag.code == 90
                           && wireStyleType == -1) {
                    wireStyleType = static_cast<int>(tag.integer);
                } else if (inStyle && tag.code == 170
                           && wireStyle.hasData == -1) {
                    wireStyle.hasData = static_cast<int>(tag.integer);
                } else if (inStyle && tag.code == 171
                           && wireStyle.marginFlags == -1) {
                    wireStyle.marginFlags = static_cast<int>(tag.integer);
                } else if (inStyle && tag.code == 1
                           && tag.text == "CELLMARGIN_BEGIN") {
                    inMargin = true;
                } else if (inMargin && tag.code == 40) {
                    wireStyle.margins.push_back(tag.real);
                } else if (inMargin && tag.code == 309
                           && tag.text == "CELLMARGIN_END") {
                    inMargin = false;
                } else if (inStyle && tag.code == 309
                           && tag.text == "TABLEFORMAT_END") {
                    if (wireStyleType == styleType)
                        targetStyles.push_back(wireStyle);
                    inStyle = false;
                }
            }
            const std::vector<int> expectedHasData = styleType == 3
                ? std::vector<int>{1, 0} : std::vector<int>{1};
            if (targetStyles.size() != expectedHasData.size())
                return fail("selected TABLEFORMAT scope count differs");
            for (std::size_t i = 0; i < targetStyles.size(); ++i) {
                const bool selected = i == 0u;
                if (targetStyles[i].hasData != expectedHasData[i]
                    || (selected
                        ? (targetStyles[i].marginFlags != 1
                            || targetStyles[i].margins.size()
                                != expectedMargins.size())
                        : (targetStyles[i].marginFlags != -1
                            || !targetStyles[i].margins.empty())))
                    return fail("column/table TABLEFORMAT fields differ");
                if (selected) {
                    for (std::size_t j = 0; j < expectedMargins.size(); ++j) {
                        if (targetStyles[i].margins[j] != expectedMargins[j])
                            return fail("column/table CELLMARGIN value order differs");
                    }
                }
            }

            dx_iface reader;
            dx_data parsed;
            if (!reader.fileImport(path.string(), &parsed, false)
                || parsed.tableContents.size() != 1u
                || !parsed.tableContents.front().m_dxfMetadata)
                return fail("column/table margin typed metadata missing");
            const auto parsedStyle = [&]() -> const DRW_TableStyleCellStyle* {
                const auto& readMetadata =
                    *parsed.tableContents.front().m_dxfMetadata;
                if (styleType == 3)
                    return readMetadata.m_columns.empty() ? nullptr
                        : &readMetadata.m_columns[0].m_style;
                return &readMetadata.m_tableStyle;
            };
            const auto* readStyle = parsedStyle();
            if (readStyle == nullptr || readStyle->m_type != styleType
                || !readStyle->m_hasData
                || readStyle->m_marginOverrideFlags != 1
                || readStyle->m_verticalMargin != expectedMargins[0]
                || readStyle->m_horizontalMargin != expectedMargins[1]
                || readStyle->m_bottomMargin != expectedMargins[2]
                || readStyle->m_rightMargin != expectedMargins[3]
                || readStyle->m_marginHorizontalSpacing != expectedMargins[4]
                || readStyle->m_marginVerticalSpacing != expectedMargins[5])
                return fail("column/table typed margin readback differs");

            const double originalHorizontalMargin =
                selectedStyle.m_horizontalMargin;
            selectedStyle.m_horizontalMargin = -0.25;
            const std::string sentinel = "PRESERVE_TABLECONTENT_SCOPE_MARGIN";
            { std::ofstream out(path, std::ios::binary); out << sentinel; }
            if (exporter.fileExport(path.string(), DRW::AC1027, binary,
                                    &data, false))
                return fail("negative column/table margin was accepted");
            { std::ifstream in(path, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(in), {})
                  != sentinel)
                  return fail("invalid scope margin export changed destination"); }
            if (data.tableContents.size() != 1u
                || selectedStyle.m_horizontalMargin != -0.25)
                return fail("failed scope margin export changed caller model");
            selectedStyle.m_horizontalMargin = originalHorizontalMargin;
            if (!exporter.fileExport(path.string(), DRW::AC1027, binary,
                                     &data, false))
                return fail("same-adapter corrected scope margin retry failed");
            dx_data retried;
            if (!reader.fileImport(path.string(), &retried, false)
                || retried.tableContents.size() != 1u
                || !retried.tableContents.front().m_dxfMetadata)
                return fail("corrected scope margin retry readback missing");
            const auto& retriedMetadata =
                *retried.tableContents.front().m_dxfMetadata;
            const DRW_TableStyleCellStyle* retriedStyle = styleType == 3
                ? (retriedMetadata.m_columns.empty() ? nullptr
                    : &retriedMetadata.m_columns[0].m_style)
                : &retriedMetadata.m_tableStyle;
            if (retriedStyle == nullptr
                || retriedStyle->m_horizontalMargin != originalHorizontalMargin)
                return fail("corrected scope margin retry value differs");
        }
    }
    return true;
}

bool tableContentSingleCellStyleMarginWriteTests(
        const std::filesystem::path& dir) {
    const auto fail = [](const std::string& why) {
        std::cerr << "TABLECONTENT single-cell style margin: " << why << '\n';
        return false;
    };
    const std::array<double, 6> expectedMargins{{
        0.375, 0.5, 0.625, 0.75, 0.875, 1.0
    }};
    for (int styleType : {2, 3, 4}) {
        for (bool binary : {false, true}) {
            const auto path = dir / ("single-cell-margin-"
                + std::to_string(styleType) + ".dxf");
            dx_data data;
            dx_iface exporter;
            exporter.cData = &data;
            exporter.currentBlock = data.mBlock;
            DRW_TableContentObject table = tableContentScalarGrid();
            const DRW_TableCell selectedCell =
                table.m_content.m_rows[0].m_cells[1];
            table.m_content.m_columns.resize(1u);
            table.m_content.m_rows.resize(1u);
            table.m_content.m_rows[0].m_cells.assign(1u, selectedCell);

            auto metadata = std::make_shared<DRW_TableContentDxfMetadata>();
            metadata->m_columns.resize(1u);
            metadata->m_columns[0].m_style.m_type = 3;
            metadata->m_rows.resize(1u);
            metadata->m_rows[0].m_scope.m_style.m_type = 2;
            metadata->m_rows[0].m_cells.resize(1u);
            auto& cellDetail = metadata->m_rows[0].m_cells[0];
            cellDetail.m_scope.m_style.m_type = 1;
            cellDetail.m_contentFormats.resize(1u);
            metadata->m_tableStyle.m_type = 4;
            DRW_TableStyleCellStyle* selectedStyle = nullptr;
            if (styleType == 2)
                selectedStyle = &metadata->m_rows[0].m_scope.m_style;
            else if (styleType == 3)
                selectedStyle = &metadata->m_columns[0].m_style;
            else
                selectedStyle = &metadata->m_tableStyle;
            selectedStyle->m_hasData = true;
            selectedStyle->m_marginOverrideFlags = 1;
            selectedStyle->m_verticalMargin = expectedMargins[0];
            selectedStyle->m_horizontalMargin = expectedMargins[1];
            selectedStyle->m_bottomMargin = expectedMargins[2];
            selectedStyle->m_rightMargin = expectedMargins[3];
            selectedStyle->m_marginHorizontalSpacing = expectedMargins[4];
            selectedStyle->m_marginVerticalSpacing = expectedMargins[5];
            table.m_dxfMetadata = metadata;
            exporter.addTableContent(table);

            if (!exporter.fileExport(path.string(), DRW::AC1027, binary,
                                     &data, false))
                return fail("selected type-" + std::to_string(styleType)
                    + " 1x1 margin export failed");

            int selectedStyleCount = 0;
            int hasData = -1;
            int marginFlags = -1;
            int wireStyleType = -1;
            bool inStyle = false;
            bool inMargin = false;
            std::vector<double> wireMargins;
            for (const AttdefWireTag& tag : attdefWireTags(path, binary)) {
                if (tag.code == 1 && tag.text == "TABLEFORMAT_BEGIN") {
                    inStyle = true;
                    inMargin = false;
                    wireStyleType = -1;
                    hasData = -1;
                    marginFlags = -1;
                    wireMargins.clear();
                } else if (inStyle && wireStyleType == -1
                           && tag.code == 90) {
                    wireStyleType = static_cast<int>(tag.integer);
                } else if (inStyle && wireStyleType == styleType
                           && tag.code == 170) {
                    hasData = static_cast<int>(tag.integer);
                } else if (inStyle && wireStyleType == styleType
                           && tag.code == 171) {
                    marginFlags = static_cast<int>(tag.integer);
                } else if (inStyle && wireStyleType == styleType
                           && tag.code == 1
                           && tag.text == "CELLMARGIN_BEGIN") {
                    inMargin = true;
                } else if (inMargin && tag.code == 40) {
                    wireMargins.push_back(tag.real);
                } else if (inMargin && tag.code == 309
                           && tag.text == "CELLMARGIN_END") {
                    inMargin = false;
                } else if (inStyle && tag.code == 309
                           && tag.text == "TABLEFORMAT_END") {
                    if (wireStyleType == styleType) {
                        ++selectedStyleCount;
                        if (hasData != 1 || marginFlags != 1
                            || wireMargins.size() != expectedMargins.size())
                            return fail("type-" + std::to_string(styleType)
                                + " 1x1 margin wire fields differ");
                        for (std::size_t i = 0; i < expectedMargins.size(); ++i) {
                            if (wireMargins[i] != expectedMargins[i])
                                return fail("1x1 margin wire value order differs");
                        }
                    }
                    inStyle = false;
                }
            }
            if (selectedStyleCount != 1)
                return fail("selected 1x1 TABLEFORMAT count differs");

            dx_iface reader;
            dx_data parsed;
            if (!reader.fileImport(path.string(), &parsed, false)
                || parsed.tableContents.size() != 1u
                || !parsed.tableContents.front().m_dxfMetadata)
                return fail("1x1 margin typed readback missing");
            const auto& readMetadata =
                *parsed.tableContents.front().m_dxfMetadata;
            const DRW_TableStyleCellStyle* readStyle = nullptr;
            if (styleType == 2)
                readStyle = &readMetadata.m_rows[0].m_scope.m_style;
            else if (styleType == 3)
                readStyle = &readMetadata.m_columns[0].m_style;
            else
                readStyle = &readMetadata.m_tableStyle;
            if (readStyle->m_type != styleType || !readStyle->m_hasData
                || readStyle->m_marginOverrideFlags != 1
                || readStyle->m_verticalMargin != expectedMargins[0]
                || readStyle->m_horizontalMargin != expectedMargins[1]
                || readStyle->m_bottomMargin != expectedMargins[2]
                || readStyle->m_rightMargin != expectedMargins[3]
                || readStyle->m_marginHorizontalSpacing != expectedMargins[4]
                || readStyle->m_marginVerticalSpacing != expectedMargins[5])
                return fail("1x1 margin typed values differ");

            selectedStyle->m_horizontalMargin = -0.25;
            const std::string sentinel = "PRESERVE_SINGLE_CELL_MARGIN";
            { std::ofstream out(path, std::ios::binary); out << sentinel; }
            if (exporter.fileExport(path.string(), DRW::AC1027, binary,
                                    &data, false))
                return fail("negative 1x1 margin was accepted");
            { std::ifstream in(path, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(in), {})
                  != sentinel)
                  return fail("invalid 1x1 margin changed destination"); }
            if (data.tableContents.size() != 1u
                || selectedStyle->m_horizontalMargin != -0.25)
                return fail("failed 1x1 margin changed caller style");
            selectedStyle->m_horizontalMargin = expectedMargins[1];
            if (!exporter.fileExport(path.string(), DRW::AC1027, binary,
                                     &data, false))
                return fail("same-adapter 1x1 margin retry failed");
            dx_data retried;
            if (!reader.fileImport(path.string(), &retried, false)
                || retried.tableContents.size() != 1u
                || !retried.tableContents.front().m_dxfMetadata)
                return fail("corrected 1x1 margin retry readback missing");
            const auto& retryMetadata =
                *retried.tableContents.front().m_dxfMetadata;
            const DRW_TableStyleCellStyle* retryStyle = nullptr;
            if (styleType == 2)
                retryStyle = &retryMetadata.m_rows[0].m_scope.m_style;
            else if (styleType == 3)
                retryStyle = &retryMetadata.m_columns[0].m_style;
            else
                retryStyle = &retryMetadata.m_tableStyle;
            if (retryStyle->m_horizontalMargin != expectedMargins[1])
                return fail("corrected 1x1 margin retry differs");
        }
    }
    return true;
}

bool tableContentTableStyleFormatTextStyleWriteTests(
        const std::filesystem::path& dir);

bool tableContentTableStyleFormatWriteTests(
        const std::filesystem::path& dir) {
    const auto fail = [](const std::string& why) {
        std::cerr << "TABLECONTENT style-scope format: " << why << '\n';
        return false;
    };
    const std::array<int, 12> expectedCodes{{
        90, 91, 92, 93, 300, 40, 140, 94, 62, 340, 144, 309
    }};
    const std::array<AttdefWireTag::Kind, 12> expectedKinds{{
        AttdefWireTag::Integer, AttdefWireTag::Integer,
        AttdefWireTag::Integer, AttdefWireTag::Integer,
        AttdefWireTag::String, AttdefWireTag::Real,
        AttdefWireTag::Real, AttdefWireTag::Integer,
        AttdefWireTag::Integer, AttdefWireTag::String,
        AttdefWireTag::Real, AttdefWireTag::String
    }};
    for (bool multiCell : {false, true}) {
      for (int styleType : {1, 2, 3, 4}) {
        for (bool binary : {false, true}) {
            const auto path = dir / ("table-content-format-"
                + std::to_string(styleType)
                + (multiCell ? "-grid.dxf" : "-single.dxf"));
            dx_data data;
            dx_iface exporter;
            exporter.cData = &data;
            exporter.currentBlock = data.mBlock;
            DRW_TableContentObject table = tableContentScalarGrid();
            if (!multiCell) {
                const DRW_TableCell selectedCell =
                    table.m_content.m_rows[0].m_cells[1];
                table.m_content.m_columns.resize(1u);
                table.m_content.m_rows.resize(1u);
                table.m_content.m_rows[0].m_cells.assign(1u, selectedCell);
            }
            auto metadata = std::make_shared<DRW_TableContentDxfMetadata>();
            metadata->m_columns.resize(table.m_content.m_columns.size());
            for (auto& column : metadata->m_columns)
                column.m_style.m_type = 3;
            metadata->m_rows.resize(table.m_content.m_rows.size());
            for (std::size_t row = 0; row < metadata->m_rows.size(); ++row) {
                auto& detail = metadata->m_rows[row];
                detail.m_scope.m_style.m_type = 2;
                detail.m_cells.resize(
                    table.m_content.m_rows[row].m_cells.size());
                for (std::size_t column = 0;
                     column < detail.m_cells.size(); ++column) {
                    auto& cell = detail.m_cells[column];
                    cell.m_scope.m_style.m_type = 1;
                    cell.m_contentFormats.resize(
                        table.m_content.m_rows[row].m_cells[column]
                            .m_contents.size());
                }
            }
            metadata->m_tableStyle.m_type = 4;
            DRW_TableStyleCellStyle* selectedStyle = nullptr;
            if (styleType == 1) {
                selectedStyle = &metadata->m_rows[0].m_cells[0]
                    .m_scope.m_style;
            } else if (styleType == 2) {
                selectedStyle = &metadata->m_rows[0].m_scope.m_style;
            } else if (styleType == 3) {
                selectedStyle = &metadata->m_columns[0].m_style;
            } else {
                selectedStyle = &metadata->m_tableStyle;
            }
            selectedStyle->m_hasData = true;
            auto& format = selectedStyle->m_contentFormat;
            format.m_propertyOverrideFlags = 0x1BFu;
            format.m_propertyFlags = 0x100u;
            format.m_valueDataType = 2;
            format.m_valueUnitType = 1;
            format.m_valueFormatString = "0.000";
            format.m_rotation = 0.125;
            format.m_blockScale = 2.0;
            format.m_cellAlignment = 5;
            format.m_contentColor = 7;
            format.m_textHeight = 3.25;
            table.m_dxfMetadata = metadata;
            exporter.addTableContent(table);

            if (!exporter.fileExport(path.string(), DRW::AC1027, binary,
                                     &data, false))
                return fail("selected type-" + std::to_string(styleType)
                    + " CONTENTFORMAT export failed");

            std::vector<AttdefWireTag> actualFormatTags;
            bool inTableStyle = false;
            bool inContentFormat = false;
            int tableStyleType = -1;
            int targetMarginFlags = -1;
            std::size_t matchingFormats = 0u;
            for (const AttdefWireTag& tag : attdefWireTags(path, binary)) {
                if (tag.code == 1 && tag.text == "TABLEFORMAT_BEGIN") {
                    inTableStyle = true;
                    inContentFormat = false;
                    tableStyleType = -1;
                } else if (inTableStyle && tableStyleType == -1
                           && tag.code == 90) {
                    tableStyleType = static_cast<int>(tag.integer);
                } else if (inTableStyle && !inContentFormat
                           && tableStyleType == styleType && tag.code == 171) {
                    targetMarginFlags = static_cast<int>(tag.integer);
                } else if (inTableStyle && tableStyleType == styleType
                           && tag.code == 1
                           && tag.text == "CONTENTFORMAT_BEGIN") {
                    ++matchingFormats;
                    inContentFormat = true;
                    actualFormatTags.clear();
                } else if (inContentFormat) {
                    actualFormatTags.push_back(tag);
                    if (tag.code == 309 && tag.text == "CONTENTFORMAT_END")
                        inContentFormat = false;
                } else if (inTableStyle && tag.code == 309
                           && tag.text == "TABLEFORMAT_END") {
                    inTableStyle = false;
                }
            }
            if (matchingFormats != 1u
                || actualFormatTags.size() != expectedCodes.size())
                return fail("type-" + std::to_string(styleType)
                    + " CONTENTFORMAT span count differs");
            if (targetMarginFlags != 0)
                return fail("type-" + std::to_string(styleType)
                    + " format unexpectedly requires margins");
            for (std::size_t i = 0; i < expectedCodes.size(); ++i) {
                if (actualFormatTags[i].code != expectedCodes[i]
                    || actualFormatTags[i].kind != expectedKinds[i])
                    return fail("type-" + std::to_string(styleType)
                        + " CONTENTFORMAT field order/type differs");
            }
            if (actualFormatTags[0].integer != 0x1BF
                || actualFormatTags[1].integer != 0x100
                || actualFormatTags[2].integer != 2
                || actualFormatTags[3].integer != 1
                || actualFormatTags[4].text != "0.000"
                || actualFormatTags[5].real != 0.125
                || actualFormatTags[6].real != 2.0
                || actualFormatTags[7].integer != 5
                || actualFormatTags[8].integer != 7
                || actualFormatTags[9].text != "0"
                || actualFormatTags[10].real != 3.25
                || actualFormatTags[11].text != "CONTENTFORMAT_END")
                return fail("type-" + std::to_string(styleType)
                    + " CONTENTFORMAT wire values differ");

            dx_iface reader;
            dx_data parsed;
            if (!reader.fileImport(path.string(), &parsed, false)
                || parsed.tableContents.size() != 1u
                || !parsed.tableContents.front().m_dxfMetadata)
                return fail("type-" + std::to_string(styleType)
                    + " CONTENTFORMAT typed metadata missing");
            const auto& parsedContent = parsed.tableContents.front().m_content;
            if (parsedContent.m_columns.size() != (multiCell ? 2u : 1u)
                || parsedContent.m_rows.size() != (multiCell ? 2u : 1u)
                || parsedContent.m_rows[0].m_cells.size()
                    != (multiCell ? 2u : 1u))
                return fail("style format roundtrip changed table dimensions");
            const DRW_TableCell& parsedValueCell = multiCell
                ? parsedContent.m_rows[0].m_cells[1]
                : parsedContent.m_rows[0].m_cells[0];
            if (parsedValueCell.m_contents.size() != 1u
                || parsedValueCell.m_contents.front().m_text != "north-east")
                return fail("style format roundtrip changed scalar table values");
            const auto& parsedMetadata =
                *parsed.tableContents.front().m_dxfMetadata;
            const DRW_TableStyleCellStyle* parsedStyle = nullptr;
            if (styleType == 1) {
                parsedStyle = &parsedMetadata.m_rows[0].m_cells[0]
                    .m_scope.m_style;
            } else if (styleType == 2) {
                parsedStyle = &parsedMetadata.m_rows[0].m_scope.m_style;
            } else if (styleType == 3) {
                parsedStyle = &parsedMetadata.m_columns[0].m_style;
            } else {
                parsedStyle = &parsedMetadata.m_tableStyle;
            }
            const auto& parsedFormat = parsedStyle->m_contentFormat;
            if (parsedStyle->m_type != styleType || !parsedStyle->m_hasData
                || parsedStyle->m_marginOverrideFlags != 0
                || parsedFormat.m_propertyOverrideFlags != 0x1BFu
                || parsedFormat.m_propertyFlags != 0x100u
                || parsedFormat.m_valueDataType != 2
                || parsedFormat.m_valueUnitType != 1
                || parsedFormat.m_valueFormatString != "0.000"
                || parsedFormat.m_rotation != 0.125
                || parsedFormat.m_blockScale != 2.0
                || parsedFormat.m_cellAlignment != 5
                || parsedFormat.m_contentColor != 7
                || parsedFormat.m_textHeight != 3.25)
                return fail("type-" + std::to_string(styleType)
                    + " CONTENTFORMAT typed readback differs");

            const int originalUnitType = format.m_valueUnitType;
            format.m_valueUnitType = 3;
            const std::string sentinel = "PRESERVE_TABLECONTENT_STYLE_FORMAT";
            { std::ofstream out(path, std::ios::binary); out << sentinel; }
            if (exporter.fileExport(path.string(), DRW::AC1027, binary,
                                    &data, false))
                return fail("invalid type-" + std::to_string(styleType)
                    + " format unit was accepted");
            { std::ifstream in(path, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(in), {})
                  != sentinel)
                  return fail("invalid style format changed destination"); }
            if (data.tableContents.size() != 1u || format.m_valueUnitType != 3)
                return fail("failed style format export changed caller model");
            const auto& callerContent = data.tableContents.front().m_content;
            if (callerContent.m_columns.size() != (multiCell ? 2u : 1u)
                || callerContent.m_rows.size() != (multiCell ? 2u : 1u)
                || callerContent.m_rows[0].m_cells.size()
                    != (multiCell ? 2u : 1u))
                return fail("failed style format export changed table dimensions");
            const DRW_TableCell& callerValueCell = multiCell
                ? callerContent.m_rows[0].m_cells[1]
                : callerContent.m_rows[0].m_cells[0];
            if (callerValueCell.m_contents.size() != 1u
                || callerValueCell.m_contents.front().m_text != "north-east")
                return fail("failed style format export changed scalar contents");
            format.m_valueUnitType = originalUnitType;
            if (!exporter.fileExport(path.string(), DRW::AC1027, binary,
                                     &data, false))
                return fail("same-adapter type-" + std::to_string(styleType)
                    + " format retry failed");
            dx_data retried;
            if (!reader.fileImport(path.string(), &retried, false)
                || retried.tableContents.size() != 1u
                || !retried.tableContents.front().m_dxfMetadata)
                return fail("corrected style format retry readback missing");
            const auto& retryMetadata =
                *retried.tableContents.front().m_dxfMetadata;
            const DRW_TableStyleCellStyle* retryStyle = nullptr;
            if (styleType == 1) {
                retryStyle = &retryMetadata.m_rows[0].m_cells[0]
                    .m_scope.m_style;
            } else if (styleType == 2) {
                retryStyle = &retryMetadata.m_rows[0].m_scope.m_style;
            } else if (styleType == 3) {
                retryStyle = &retryMetadata.m_columns[0].m_style;
            } else {
                retryStyle = &retryMetadata.m_tableStyle;
            }
            if (retryStyle->m_contentFormat.m_valueUnitType != originalUnitType)
                return fail("corrected type-" + std::to_string(styleType)
                    + " format retry value differs");
        }
      }
    }

    return tableContentTableStyleFormatTextStyleWriteTests(dir);
}

bool tableContentTableStyleFormatTextStyleWriteTests(
        const std::filesystem::path& dir) {
    const auto fail = [](const std::string& why) {
        std::cerr << "TABLECONTENT style-scope format: " << why << '\n';
        return false;
    };
    constexpr std::uint32_t sourceTextStyleHandle = 0xA714u;
    for (bool multiCell : {false, true}) {
        for (int styleType : {1, 2, 3, 4}) {
            for (bool binary : {false, true}) {
                const auto path = dir / ("table-content-format-text-style-"
                    + std::to_string(styleType)
                    + (multiCell ? "-grid" : "-single")
                    + (binary ? ".bin.dxf" : ".dxf"));
                dx_data data;
                dx_iface exporter;
                exporter.cData = &data;
                exporter.currentBlock = data.mBlock;
                DRW_Textstyle textStyle;
                textStyle.handle = sourceTextStyleHandle;
                textStyle.name = "TABLE_CONTENT_HANDLE_STYLE";
                exporter.addTextStyle(textStyle);

                DRW_TableContentObject table = tableContentScalarGrid();
                if (!multiCell) {
                    const DRW_TableCell selectedCell =
                        table.m_content.m_rows[0].m_cells[1];
                    table.m_content.m_columns.resize(1u);
                    table.m_content.m_rows.resize(1u);
                    table.m_content.m_rows[0].m_cells.assign(1u,
                                                              selectedCell);
                }
                auto metadata = std::make_shared<DRW_TableContentDxfMetadata>();
                metadata->m_columns.resize(table.m_content.m_columns.size());
                for (auto& column : metadata->m_columns)
                    column.m_style.m_type = 3;
                metadata->m_rows.resize(table.m_content.m_rows.size());
                for (std::size_t row = 0; row < metadata->m_rows.size(); ++row) {
                    auto& detail = metadata->m_rows[row];
                    detail.m_scope.m_style.m_type = 2;
                    detail.m_cells.resize(
                        table.m_content.m_rows[row].m_cells.size());
                    for (std::size_t column = 0;
                         column < detail.m_cells.size(); ++column) {
                        detail.m_cells[column].m_scope.m_style.m_type = 1;
                        detail.m_cells[column].m_contentFormats.resize(
                            table.m_content.m_rows[row].m_cells[column]
                                .m_contents.size());
                    }
                }
                metadata->m_tableStyle.m_type = 4;
                DRW_TableStyleCellStyle* selectedStyle = nullptr;
                if (styleType == 1) {
                    selectedStyle = &metadata->m_rows[0].m_cells[0]
                        .m_scope.m_style;
                } else if (styleType == 2) {
                    selectedStyle = &metadata->m_rows[0].m_scope.m_style;
                } else if (styleType == 3) {
                    selectedStyle = &metadata->m_columns[0].m_style;
                } else {
                    selectedStyle = &metadata->m_tableStyle;
                }
                selectedStyle->m_hasData = true;
                selectedStyle->m_contentFormat.m_propertyOverrideFlags = 0x1FFu;
                selectedStyle->m_contentFormat.m_propertyFlags = 0x100u;
                selectedStyle->m_contentFormat.m_valueDataType = 2;
                selectedStyle->m_contentFormat.m_valueUnitType = 1;
                selectedStyle->m_contentFormat.m_valueFormatString = "0.000";
                selectedStyle->m_contentFormat.m_cellAlignment = 5;
                selectedStyle->m_contentFormat.m_contentColor = 7;
                selectedStyle->m_contentFormat.m_textStyleHandle =
                    sourceTextStyleHandle;
                selectedStyle->m_contentFormat.m_textHeight = 3.25;
                const std::size_t valueColumn = multiCell ? 1u : 0u;
                auto perContentFormat =
                    std::make_shared<DRW_TableStyleContentFormat>(
                        selectedStyle->m_contentFormat);
                metadata->m_rows[0].m_cells[valueColumn]
                    .m_contentFormats[0] = std::move(perContentFormat);
                table.m_dxfMetadata = metadata;
                exporter.addTableContent(table);

                if (!exporter.fileExport(path.string(), DRW::AC1027, binary,
                                         &data, false)) {
                    return fail("non-null text-style handle export failed");
                }

                bool inContentFormat = false;
                std::size_t matchedTextStyleHandles = 0u;
                std::uint32_t emittedContentTextStyleHandle = 0u;
                for (const AttdefWireTag& tag : attdefWireTags(path, binary)) {
                    if (tag.code == 1 && tag.text == "CONTENTFORMAT_BEGIN") {
                        inContentFormat = true;
                    } else if (inContentFormat && tag.code == 309
                               && tag.text == "CONTENTFORMAT_END") {
                        inContentFormat = false;
                    } else if (inContentFormat && tag.code == 340) {
                        if (tag.text.empty())
                            return fail("text-style group 340 is empty");
                        try {
                            const auto parsedHandle = static_cast<std::uint32_t>(
                                std::stoul(tag.text, nullptr, 16));
                            if (parsedHandle == 0u
                                || parsedHandle == DRW::NoHandle)
                                return fail("text-style group 340 is null");
                            if (matchedTextStyleHandles != 0u
                                && parsedHandle
                                    != emittedContentTextStyleHandle)
                                return fail("CONTENTFORMAT text-style targets disagree");
                            emittedContentTextStyleHandle = parsedHandle;
                        } catch (...) {
                            return fail("text-style group 340 is not a handle");
                        }
                        ++matchedTextStyleHandles;
                    }
                }
                if (matchedTextStyleHandles != 2u)
                    return fail("CONTENTFORMAT text-style handle span missing");

                dx_iface reader;
                dx_data parsed;
                if (!reader.fileImport(path.string(), &parsed, false)
                    || parsed.tableContents.size() != 1u
                    || !parsed.tableContents.front().m_dxfMetadata)
                    return fail("fresh import lost remapped text-style provider");
                const auto parsedTextStyle = std::find_if(
                    parsed.textStyles.begin(), parsed.textStyles.end(),
                    [](const DRW_Textstyle& candidate) {
                        return candidate.name == "TABLE_CONTENT_HANDLE_STYLE";
                    });
                if (parsedTextStyle == parsed.textStyles.end()
                    || parsedTextStyle->handle == 0u
                    || parsedTextStyle->handle == DRW::NoHandle)
                    return fail("fresh import lost emitted STYLE record");
                const auto& parsedMetadata =
                    *parsed.tableContents.front().m_dxfMetadata;
                const DRW_TableStyleCellStyle* parsedStyle = nullptr;
                if (styleType == 1) {
                    parsedStyle = &parsedMetadata.m_rows[0].m_cells[0]
                        .m_scope.m_style;
                } else if (styleType == 2) {
                    parsedStyle = &parsedMetadata.m_rows[0].m_scope.m_style;
                } else if (styleType == 3) {
                    parsedStyle = &parsedMetadata.m_columns[0].m_style;
                } else {
                    parsedStyle = &parsedMetadata.m_tableStyle;
                }
                if (!parsedStyle->m_hasData
                    || emittedContentTextStyleHandle
                        != parsedTextStyle->handle
                    || parsedStyle->m_contentFormat.m_textStyleHandle
                        != parsedTextStyle->handle)
                    return fail("fresh import lost CONTENTFORMAT text-style role");
                const auto& parsedPerContentFormats =
                    parsedMetadata.m_rows[0].m_cells[valueColumn]
                        .m_contentFormats;
                if (parsedPerContentFormats.size() != 1u
                    || !parsedPerContentFormats.front()
                    || parsedPerContentFormats.front()->m_textStyleHandle
                        != parsedTextStyle->handle)
                    return fail("fresh import lost per-content text-style reference");

                if (!multiCell && styleType == 1 && !binary) {
                    const std::string sentinel =
                        "PRESERVE_TABLECONTENT_TEXT_STYLE_TARGET";
                    { std::ofstream out(path, std::ios::binary);
                      out << sentinel; }
                    data.textStyles.clear();
                    if (exporter.fileExport(path.string(), DRW::AC1027, binary,
                                            &data, false))
                        return fail("unresolved text-style target was accepted");
                    { std::ifstream in(path, std::ios::binary);
                      if (std::string(std::istreambuf_iterator<char>(in), {})
                          != sentinel)
                          return fail("unresolved target changed destination"); }
                    if (data.tableContents.size() != 1u
                        || data.tableContents.front().m_dxfMetadata
                            != metadata
                        || selectedStyle->m_contentFormat.m_textStyleHandle
                            != sourceTextStyleHandle)
                        return fail("failed export changed caller text-style state");
                    data.textStyles.push_back(textStyle);
                    if (!exporter.fileExport(path.string(), DRW::AC1027,
                                             binary, &data, false))
                        return fail("corrected text-style target retry failed");
                    dx_data retried;
                    if (!reader.fileImport(path.string(), &retried, false)
                        || retried.tableContents.size() != 1u
                        || !retried.tableContents.front().m_dxfMetadata
                        || retried.textStyles.empty()
                        || retried.tableContents.front().m_dxfMetadata
                            ->m_rows[0].m_cells[0].m_scope.m_style
                            .m_contentFormat.m_textStyleHandle
                                != retried.textStyles.front().handle)
                        return fail("corrected text-style target retry readback differs");
                }
            }
        }
    }
    return true;
}

bool tableContentLinkedGridWriteTests(const std::filesystem::path& dir) {
    const auto fail = [](const char* why) {
        std::cerr << "TABLECONTENT linked grid: " << why << '\n';
        return false;
    };
    class RemappedWriter final : public dx_iface {
    public:
        void writeHeader(DRW_Header& header) override {
            dx_iface::writeHeader(header);
            dxfW->setHandleRemap({{0x5A0u, 0x15A0u},
                                  {0x710u, 0x1710u},
                                  {0x711u, 0x1711u},
                                  {0x712u, 0x1712u}});
        }
    };
    const auto path = dir / "linked-grid.dxf";
    for (bool binary : {false, true}) {
        dx_data data;
        RemappedWriter exporter;
        exporter.cData = &data;
        exporter.currentBlock = data.mBlock;
        DRW_DataLink link;
        link.handle = 0x710u;
        link.m_dataAdapter = "EXCEL";
        link.m_description = "generated linked grid target";
        link.m_connectionString = "inert://generated-grid.xlsx";
        exporter.addDataLink(link);
        DRW_DataLink secondLink;
        secondLink.handle = 0x711u;
        secondLink.m_dataAdapter = "EXCEL";
        secondLink.m_description = "second generated linked grid target";
        secondLink.m_connectionString = "inert://generated-grid-second.xlsx";
        exporter.addDataLink(secondLink);
        DRW_DataLink thirdLink;
        thirdLink.handle = 0x712u;
        thirdLink.m_dataAdapter = "EXCEL";
        thirdLink.m_description = "third generated linked grid target";
        thirdLink.m_connectionString = "inert://generated-grid-third.xlsx";
        exporter.addDataLink(thirdLink);

        DRW_TableContentObject table = tableContentScalarGrid();
        DRW_TableCell& linked = table.m_content.m_rows[0].m_cells[0];
        linked.m_hasLinkedData = true;
        linked.m_dataLinkHandle = 0x710u;
        linked.m_linkedDataRowCount = 2;
        linked.m_linkedDataColumnCount = 3;
        linked.m_linkedDataUnknown = -5;
        DRW_TableCellContent cachedText;
        cachedText.m_type = 1;
        cachedText.m_text = "cached-north-west";
        cachedText.m_value.m_dataType = 4;
        cachedText.m_value.m_value = DRW_Variant(
            1, UTF8STRING(cachedText.m_text));
        linked.m_contents.push_back(cachedText);
        DRW_TableCellContent cachedInteger;
        cachedInteger.m_type = 1;
        cachedInteger.m_value.m_dataType = 1;
        cachedInteger.m_value.m_value = DRW_Variant(91, 42);
        linked.m_contents.push_back(cachedInteger);
        DRW_TableCell& thirdLinked = table.m_content.m_rows[0].m_cells[1];
        thirdLinked.m_hasLinkedData = true;
        thirdLinked.m_dataLinkHandle = 0x712u;
        thirdLinked.m_linkedDataRowCount = 1;
        thirdLinked.m_linkedDataColumnCount = 2;
        thirdLinked.m_linkedDataUnknown = -11;
        DRW_TableCell& secondLinked =
            table.m_content.m_rows[1].m_cells[1];
        secondLinked.m_contents.clear();
        secondLinked.m_hasLinkedData = true;
        secondLinked.m_dataLinkHandle = 0x711u;
        secondLinked.m_linkedDataRowCount = 4;
        secondLinked.m_linkedDataColumnCount = 5;
        secondLinked.m_linkedDataUnknown = 7;
        exporter.addTableContent(table);

        if (!exporter.fileExport(path.string(), DRW::AC1032, binary,
                                 &data, false)) {
            return fail("2x2 table with three linked cells failed");
        }
        const auto wire = attdefWireTags(path, binary);
        std::set<std::string> emittedDataLinks;
        bool inDataLink = false;
        bool inLinkedCell = false;
        int cellLinkedFlag = -1;
        std::vector<int> cellLinkedFlags;
        std::vector<std::string> cellLinkedTargets;
        std::vector<std::array<int, 3>> cellLinkedFields;
        std::string linkedTarget;
        int linkedRows = 0;
        int linkedColumns = 0;
        int linkedUnknown = 0;
        int linkedContentCount = -1;
        std::vector<int> cellContentCounts;
        bool inCellContent = false;
        bool sawCachedContentType = false;
        bool sawCachedValueMarker = false;
        bool sawCachedString = false;
        bool sawCachedInteger = false;
        bool sawThirdLinkedCachedString = false;
        for (const AttdefWireTag& tag : wire) {
            if (tag.code == 0) {
                inDataLink = tag.text == "DATALINK";
            } else if (inDataLink && tag.code == 5) {
                emittedDataLinks.insert(tag.text);
                inDataLink = false;
            }
            if (tag.code == 1
                && tag.text == "LINKEDTABLEDATACELL_BEGIN") {
                inLinkedCell = true;
                cellLinkedFlag = -1;
                linkedTarget.clear();
                linkedRows = 0;
                linkedColumns = 0;
                linkedUnknown = 0;
                linkedContentCount = -1;
                inCellContent = false;
                sawCachedContentType = false;
                sawCachedValueMarker = false;
                sawCachedString = false;
                sawCachedInteger = false;
                sawThirdLinkedCachedString = false;
            } else if (inLinkedCell && tag.code == 92) {
                cellLinkedFlag = static_cast<int>(tag.integer);
            } else if (inLinkedCell && tag.code == 340
                       && linkedContentCount == -1) {
                linkedTarget = tag.text;
            } else if (inLinkedCell && linkedContentCount == -1
                       && tag.code == 93) {
                linkedRows = static_cast<int>(tag.integer);
            } else if (inLinkedCell && linkedContentCount == -1
                       && tag.code == 94) {
                linkedColumns = static_cast<int>(tag.integer);
            } else if (inLinkedCell && linkedContentCount == -1
                       && tag.code == 96) {
                linkedUnknown = static_cast<int>(tag.integer);
            } else if (inLinkedCell && tag.code == 95) {
                linkedContentCount = static_cast<int>(tag.integer);
                cellContentCounts.push_back(linkedContentCount);
            } else if (inLinkedCell && tag.code == 1
                       && tag.text == "CELLCONTENT_BEGIN") {
                inCellContent = true;
            } else if (inLinkedCell && inCellContent && tag.code == 90) {
                sawCachedContentType = sawCachedContentType
                    || tag.integer == 1;
            } else if (inLinkedCell && inCellContent && tag.code == 300
                       && tag.text == "VALUE") {
                sawCachedValueMarker = true;
            } else if (inLinkedCell && inCellContent && tag.code == 1
                       && tag.text == "cached-north-west") {
                sawCachedString = true;
            } else if (inLinkedCell && inCellContent && tag.code == 91
                       && tag.integer == 42) {
                sawCachedInteger = true;
            } else if (inLinkedCell && inCellContent && tag.code == 1
                       && tag.text == "north-east") {
                sawThirdLinkedCachedString = true;
            } else if (inLinkedCell && tag.code == 309
                       && tag.text == "CELLCONTENT_END") {
                inCellContent = false;
            } else if (inLinkedCell && tag.code == 309
                       && tag.text == "LINKEDTABLEDATACELL_END") {
                if (cellLinkedFlag == -1)
                    return fail("cell output omitted linked-data flag");
                cellLinkedFlags.push_back(cellLinkedFlag);
                cellLinkedTargets.push_back(linkedTarget);
                cellLinkedFields.push_back({linkedRows, linkedColumns,
                                             linkedUnknown});
                if (cellLinkedFlag == 1 && linkedTarget == "1710"
                    && (linkedRows != 2 || linkedColumns != 3
                        || linkedUnknown != -5 || linkedContentCount != 2))
                    return fail("linked cell output fields differ");
                if (cellLinkedFlag == 1 && linkedTarget == "1710"
                    && (!sawCachedContentType || !sawCachedValueMarker
                        || !sawCachedString || !sawCachedInteger))
                    return fail("cached linked-cell value wire fields differ");
                if (cellLinkedFlag == 1 && linkedTarget == "1711"
                    && (linkedRows != 4 || linkedColumns != 5
                        || linkedUnknown != 7 || linkedContentCount != 0))
                    return fail("second linked cell output fields differ");
                if (cellLinkedFlag == 1 && linkedTarget == "1712"
                    && (linkedRows != 1 || linkedColumns != 2
                        || linkedUnknown != -11 || linkedContentCount != 1
                        || !sawThirdLinkedCachedString))
                    return fail("third linked cell cached-value fields differ");
                inLinkedCell = false;
            }
        }
        if (emittedDataLinks
                != std::set<std::string>{"1710", "1711", "1712"}
            || cellLinkedFlags != std::vector<int>{1, 1, 0, 1}
            || cellLinkedTargets != std::vector<std::string>{
                "1710", "1712", "", "1711"}
            || cellLinkedFields != std::vector<std::array<int, 3>>{
                {2, 3, -5}, {1, 2, -11}, {0, 0, 0}, {4, 5, 7}}
            || cellContentCounts != std::vector<int>{2, 1, 1, 0})
            return fail("remapped DATALINK output/reference differs");

        dx_iface reader;
        dx_data parsed;
        if (!reader.fileImport(path.string(), &parsed, false)
            || parsed.dataLinks.size() != 3u
            || parsed.dataLinks[0].handle != 0x1710u
            || parsed.dataLinks[1].handle != 0x1711u
            || parsed.dataLinks[2].handle != 0x1712u
            || parsed.tableContents.size() != 1u)
            return fail("ASCII/binary readback omitted the linked graph");
        const DRW_TableContentObject& readback =
            parsed.tableContents.front();
        if (readback.handle != 0x15A0u
            || readback.m_content.m_rows.size() != 2u
            || readback.m_content.m_rows[0].m_cells.size() != 2u)
            return fail("linked grid dimensions or remapped identity differ");
        const DRW_TableCell& linkedReadback =
            readback.m_content.m_rows[0].m_cells[0];
        const DRW_TableCell& thirdLinkedReadback =
            readback.m_content.m_rows[0].m_cells[1];
        const DRW_TableCell& lowerLeft =
            readback.m_content.m_rows[1].m_cells[0];
        const DRW_TableCell& lowerRight =
            readback.m_content.m_rows[1].m_cells[1];
        if (!linkedReadback.m_hasLinkedData
            || linkedReadback.m_dataLinkHandle != 0x1710u
            || linkedReadback.m_linkedDataRowCount != 2
            || linkedReadback.m_linkedDataColumnCount != 3
            || linkedReadback.m_linkedDataUnknown != -5
            || linkedReadback.m_contents.size() != 2u
            || linkedReadback.m_contents[0].m_text != "cached-north-west"
            || linkedReadback.m_contents[0].m_value.m_dataType != 4
            || linkedReadback.m_contents[1].m_value.m_dataType != 1
            || linkedReadback.m_contents[1].m_value.m_value.type()
                != DRW_Variant::INTEGER
            || linkedReadback.m_contents[1].m_value.m_value.i_val() != 42
            || !thirdLinkedReadback.m_hasLinkedData
            || thirdLinkedReadback.m_dataLinkHandle != 0x1712u
            || thirdLinkedReadback.m_linkedDataRowCount != 1
            || thirdLinkedReadback.m_linkedDataColumnCount != 2
            || thirdLinkedReadback.m_linkedDataUnknown != -11
            || thirdLinkedReadback.m_contents.size() != 1u
            || thirdLinkedReadback.m_contents.front().m_text != "north-east"
            || !lowerRight.m_hasLinkedData
            || lowerRight.m_dataLinkHandle != 0x1711u
            || lowerRight.m_linkedDataRowCount != 4
            || lowerRight.m_linkedDataColumnCount != 5
            || lowerRight.m_linkedDataUnknown != 7
            || !lowerRight.m_contents.empty()
            || lowerLeft.m_contents.size() != 1u
            || lowerLeft.m_contents.front().m_text != "south-west")
            return fail("typed linked/cached/scalar cell readback differs");

        const std::string sentinel = "PRESERVE_TABLECONTENT_LINKED_GRID";
        const std::array<std::pair<std::size_t, std::size_t>, 3u>
            linkedCellPositions{{{0u, 0u}, {0u, 1u}, {1u, 1u}}};
        for (std::size_t index = 0u;
             index < linkedCellPositions.size(); ++index) {
            const auto damagedPosition = linkedCellPositions[index];
            const auto unaffectedPosition = linkedCellPositions[
                (index + 1u) % linkedCellPositions.size()];
            DRW_TableCell& damaged = data.tableContents.front()
                .m_content.m_rows[damagedPosition.first]
                    .m_cells[damagedPosition.second];
            const DRW_TableCell& unaffected = data.tableContents.front()
                .m_content.m_rows[unaffectedPosition.first]
                    .m_cells[unaffectedPosition.second];
            const std::uint32_t originalHandle = damaged.m_dataLinkHandle;
            const std::uint32_t unaffectedHandle =
                unaffected.m_dataLinkHandle;
            damaged.m_dataLinkHandle = 0x799u;
            { std::ofstream out(path, std::ios::binary); out << sentinel; }
            if (exporter.fileExport(path.string(), DRW::AC1032, binary,
                                    &data, false))
                return fail("missing DATALINK target was accepted");
            { std::ifstream in(path, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(in), {}) != sentinel)
                  return fail("failed linked-grid export changed destination"); }
            if (damaged.m_dataLinkHandle != 0x799u
                || unaffected.m_dataLinkHandle != unaffectedHandle
                || data.tableContents.size() != 1u)
                return fail("failed linked-grid export changed caller model");
            damaged.m_dataLinkHandle = originalHandle;
            if (!exporter.fileExport(path.string(), DRW::AC1032, binary,
                                     &data, false))
                return fail("same-adapter corrected linked-grid retry failed");
            dx_data retried;
            if (!reader.fileImport(path.string(), &retried, false)
                || retried.dataLinks.size() != 3u
                || retried.tableContents.size() != 1u
                || retried.tableContents.front().m_content.m_rows[0]
                        .m_cells[0].m_dataLinkHandle != 0x1710u
                || retried.tableContents.front().m_content.m_rows[0]
                        .m_cells[0].m_contents.size() != 2u
                || retried.tableContents.front().m_content.m_rows[0]
                        .m_cells[1].m_dataLinkHandle != 0x1712u
                || retried.tableContents.front().m_content.m_rows[1]
                        .m_cells[1].m_dataLinkHandle != 0x1711u)
                return fail("corrected linked-grid retry readback differs");
        }
    }
    return true;
}

// Authored locally from scratch. Exercise the witnessed rich map shape without
// copying either external drawing's payload, names or numeric style values.
Tags richMapSource(const std::string& version) {
    auto tags=bindingSource(version);
    const auto begin=slot(tags,5,"C120")-1u;
    auto end=begin+1u;while(tags[end].code!=0)++end;
    Tags map{{0,"CELLSTYLEMAP"},{5,"C120"},{102,"{ACAD_REACTORS"},{330,"C110"},{102,"}"},
        {330,"C110"},{100,"AcDbCellStyleMap"},{90,"3"}};
    for(int id:{1,2,101}) {
        map.push_back({300,"CELLSTYLE"});
        const auto start=map.size();style(map,5,true);
        // Make every rich map carry all six explicit edge slots.
        const auto tail=map.size()-1u;
        for(std::size_t i=start;i<tail;++i) {
            if(map[i].code==94 && map[i].value=="1")map[i].value="6";
            if(map[i].code==92 && map[i].value=="4")map[i].value="512";
        }
        Tags extra;
        for(int edge:{2,4,8,16,32})extra.insert(extra.end(),{
            {95,std::to_string(edge)},{302,"GRIDFORMAT"},{1,"GRIDFORMAT_BEGIN"},
            {90,"63"},{91,"2"},{62,"7"},{92,"17"},{340,"C102"},{93,"1"},{40,"0.25"},{309,"GRIDFORMAT_END"}});
        map.insert(map.begin()+static_cast<std::ptrdiff_t>(tail),extra.begin(),extra.end());
        const auto rgb=std::find_if(map.begin()+static_cast<std::ptrdiff_t>(start),
            map.end(),[](const auto& tag){return tag.code==420;});
        if(rgb==map.end())throw std::runtime_error("map content CMC witness missing");
        const auto colorName="legacy-color-"+std::to_string(id);
        map.insert(rgb+1,{{430,colorName},{431,"legacy-book"}});
        map.insert(map.end(),{{1,"CELLSTYLE_BEGIN"},{90,std::to_string(id)},{91,"1"},
            {300,"generated-rich-"+std::to_string(id)},{309,"CELLSTYLE_END"}});
    }
    tags.erase(tags.begin()+static_cast<std::ptrdiff_t>(begin),tags.begin()+static_cast<std::ptrdiff_t>(end));
    tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(begin),map.begin(),map.end());
    return tags;
}
}
