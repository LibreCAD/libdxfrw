#include <cstdlib>
#include "dx_iface.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "intern/dxflayout.h"
#include "intern/dwgbufferw.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgsortentsdiagnostic.h"
#include "intern/drw_textcodec.h"
#include "libdxfrw.h"
#include "libdwgr.h"
#include "../xrecord_test_helpers.h"
#include "../appid_test_helpers.h"
#include "../layer_test_helpers.h"
#include "../material_dwg_test_helpers.h"
#include "intern/dxfmaterial.h"
#include "dx_raster_output.h"
#include "dx_standard_output.h"
#include "dx_symbol_output.h"
#include "dx_ac1024_material_eed_wire.h"
#include "dx_ac1024_byblock_material_wire.h"
#include "dx_ac1024_aerial_tile_wire.h"
#include "dx_ac1024_aerial_fbxasset_wire.h"
#include "dx_ac1024_aerial_advmaterial_wire.h"
#include "../independent_dxf_scalar_walker.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
namespace {
bool typedDwgR24TableStyleDxfRoundTrip(bool binary, std::uint64_t nonce,
                                      bool inheritedCustomMargins = false,
                                      std::int32_t prefixValue1 = 8,
                                      bool lineTypeProfile = false,
                                      int valueDataType = 512,
                                      int valueUnitType = 0,
                                      bool extendedFormatProfile = false,
                                      bool variedMargins = false,
                                      bool variedTextHeights = false,
                                      bool variedMergeFlags = false,
                                      bool variedContentLayouts = false,
                                      bool variedAlignments = false,
                                      bool variedPropertyFlags = false,
                                      bool variedBorderOverrides = false,
                                      bool variedIndexedColors = false,
                                      bool variedBorderDetails = false,
                                      bool variedBorderLineWeights = false,
                                      bool variedCmcColors = false,
                                      bool defaultTableBorders = false) {
    const std::string profileSuffix = inheritedCustomMargins
        ? "-inherited-margins" : "-explicit-margins";
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-typed-r24-dwg-tablestyle-" + std::to_string(nonce)
           + profileSuffix
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    const std::filesystem::path malformedOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-typed-r24-dwg-tablestyle-malformed-"
           + std::to_string(nonce) + profileSuffix
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    const std::string sentinel = "existing R24 TABLESTYLE destination\n";
    dx_data data;
    populateR24DwgTableStyleGraph(
        data, inheritedCustomMargins, prefixValue1,
        valueDataType, valueUnitType, extendedFormatProfile, variedMargins,
        variedTextHeights, variedMergeFlags, variedContentLayouts,
        variedAlignments, variedPropertyFlags, variedBorderOverrides,
        variedIndexedColors, variedBorderDetails,
        variedBorderLineWeights, variedCmcColors);
    if (defaultTableBorders)
        data.tableStyles.front().m_tableCellStyle.m_borders =
            data.tableStyles.front().m_cellStyles.front().m_borders;
    constexpr std::uint32_t kBorderLineTypeHandle = 0x570u;
    if (lineTypeProfile) {
        DRW_LType lineType;
        lineType.handle = kBorderLineTypeHandle;
        lineType.name = "TABLE_BORDER_LTYPE";
        data.lineTypes.push_back(lineType);
        data.tableStyles.front().m_cellStyles.front()
            .m_borders.front().m_lineTypeHandle = kBorderLineTypeHandle;
    }
    dx_iface writer;
    writer.cData = &data;
    writer.currentBlock = data.mBlock;
    DRW_Table table = makeTextTableControl();
    table.handle = 0x510u;
    table.m_tableStyleHandle = 0x520u;
    table.m_content.m_tableStyleHandle = 0x520u;
    for (DRW_TableRow& row : table.m_content.m_rows) {
        for (DRW_TableCell& cell : row.m_cells) {
            if (!cell.m_isMerged) {
                cell.m_mergedWidth = 1;
                cell.m_mergedHeight = 1;
            }
        }
    }
    writer.addTable(table);

    {
        std::ofstream destination(output, std::ios::binary | std::ios::trunc);
        destination << sentinel;
        if (!destination)
            return fail("could not seed the R24 TABLESTYLE destination sentinel");
    }
    data.tableStyles.front().m_r24UnknownValue1 = 9;
    if (writer.fileExport(output.string(), DRW::AC1024, binary,
                          &data, false))
        return fail("R24 TABLESTYLE accepted an unwitnessed prefix value");
    const auto destinationIsSentinel = [&]() {
        std::ifstream input(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(input)),
                                   std::istreambuf_iterator<char>());
        return contents == sentinel;
    };
    if (!destinationIsSentinel())
        return fail("unwitnessed R24 TABLESTYLE prefix replaced the destination");

    data.tableStyles.front().m_r24UnknownValue1 = prefixValue1;
    if (defaultTableBorders) {
        auto& borders = data.tableStyles.front().m_tableCellStyle.m_borders;
        borders.front().m_edgeFlags = borders.back().m_edgeFlags;
        if (writer.fileExport(output.string(), DRW::AC1024, binary, &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted a duplicate default border edge");
        borders.front().m_edgeFlags = 1;
        borders.front().m_lineTypeHandle = 0x999u;
        if (writer.fileExport(output.string(), DRW::AC1024, binary, &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an unqualified default border reference");
        borders.front().m_lineTypeHandle = 0u;
    }
    data.tableStyles.front().m_cellStyles.front()
        .m_contentFormat.m_textStyleHandle = 0x999u;
    if (writer.fileExport(output.string(), DRW::AC1024, binary,
                          &data, false))
        return fail("R24 TABLESTYLE accepted an unresolved source text-style handle");
    if (!destinationIsSentinel())
        return fail("unresolved R24 TABLESTYLE text style replaced the destination");

    data.tableStyles.front().m_cellStyles.front()
        .m_contentFormat.m_textStyleHandle = 0x560u;
    if (lineTypeProfile) {
        auto& borderLineType = data.tableStyles.front().m_cellStyles.front()
            .m_borders.front().m_lineTypeHandle;
        borderLineType = 0x571u;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an unresolved border linetype or replaced the destination");
        borderLineType = 0x560u;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted a text-style handle as a border linetype or replaced the destination");
        borderLineType = kBorderLineTypeHandle;
    }
    DRW_TableStyleContentFormat& firstContentFormat =
        data.tableStyles.front().m_cellStyles.front().m_contentFormat;
    firstContentFormat.m_valueDataType = 3;
    if (writer.fileExport(output.string(), DRW::AC1024, binary,
                          &data, false)
        || !destinationIsSentinel())
        return fail("R24 TABLESTYLE accepted an undocumented value data type or replaced the destination");
    firstContentFormat.m_valueDataType = valueDataType;
    firstContentFormat.m_valueUnitType = 0x10;
    if (writer.fileExport(output.string(), DRW::AC1024, binary,
                          &data, false)
        || !destinationIsSentinel())
        return fail("R24 TABLESTYLE accepted an undocumented value unit type or replaced the destination");
    firstContentFormat.m_valueUnitType = valueUnitType;
    if (variedTextHeights) {
        firstContentFormat.m_textHeight = -0.01;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted a negative text height or replaced the destination");
        firstContentFormat.m_textHeight = 0.31;
        firstContentFormat.m_textHeight =
            std::numeric_limits<double>::infinity();
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted a non-finite text height or replaced the destination");
        firstContentFormat.m_textHeight = 0.31;
    }
    if (extendedFormatProfile) {
        firstContentFormat.m_valueFormatString = "invalid\nformat";
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted unsafe format text or replaced the destination");
        firstContentFormat.m_valueFormatString.assign(
            1024u * 1024u + 1u, 'x');
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an over-bound format string or replaced the destination");
        firstContentFormat.m_valueFormatString = "0.00";
        firstContentFormat.m_rotation =
            std::numeric_limits<double>::infinity();
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted a non-finite format rotation or replaced the destination");
        firstContentFormat.m_rotation = 0.5;
        firstContentFormat.m_blockScale =
            std::numeric_limits<double>::quiet_NaN();
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted a non-finite block scale or replaced the destination");
        firstContentFormat.m_blockScale = 1.25;
    }
    DRW_TableStyleCellStyle& firstCustomStyle =
        data.tableStyles.front().m_cellStyles.front();
    const double savedTitleVerticalMargin = firstCustomStyle.m_verticalMargin;
    firstCustomStyle.m_verticalMargin = -0.01;
    if (writer.fileExport(output.string(), DRW::AC1024, binary,
                          &data, false))
        return fail("R24 TABLESTYLE accepted a negative cell margin");
    if (!destinationIsSentinel())
        return fail("negative R24 TABLESTYLE margin replaced the destination");
    firstCustomStyle.m_verticalMargin = savedTitleVerticalMargin;
    firstCustomStyle.m_horizontalMargin =
        std::numeric_limits<double>::infinity();
    if (writer.fileExport(output.string(), DRW::AC1024, binary,
                          &data, false)
        || !destinationIsSentinel())
        return fail("R24 TABLESTYLE accepted a non-finite cell margin or replaced the destination");
    firstCustomStyle.m_horizontalMargin = variedMargins ? 0.19
        : inheritedCustomMargins ? 0.0 : 0.06;
    const int savedMarginOverrideFlags =
        firstCustomStyle.m_marginOverrideFlags;
    firstCustomStyle.m_marginOverrideFlags = 2;
    if (writer.fileExport(output.string(), DRW::AC1024, binary,
                          &data, false)
        || !destinationIsSentinel())
        return fail("R24 TABLESTYLE accepted an unsupported margin override flag or replaced the destination");
    firstCustomStyle.m_marginOverrideFlags = savedMarginOverrideFlags;
    if (variedMargins) {
        DRW_TableStyleCellStyle& inheritedStyle =
            data.tableStyles.front().m_cellStyles[1];
        inheritedStyle.m_verticalMargin = 0.1;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted margin payload without its override flag or replaced the destination");
        inheritedStyle.m_verticalMargin = 0.0;
    }
    if (variedMergeFlags) {
        const std::uint32_t savedMergeFlags = firstCustomStyle.m_mergeFlags;
        firstCustomStyle.m_mergeFlags = 1u;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an undocumented merge flag or replaced the destination");
        firstCustomStyle.m_mergeFlags = savedMergeFlags;
    }
    if (variedContentLayouts) {
        const std::uint32_t savedContentLayout =
            firstCustomStyle.m_contentLayout;
        firstCustomStyle.m_contentLayout = 8u;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an undocumented content layout or replaced the destination");
        firstCustomStyle.m_contentLayout = savedContentLayout;
    }
    if (variedAlignments) {
        const int savedAlignment =
            firstCustomStyle.m_contentFormat.m_cellAlignment;
        firstCustomStyle.m_contentFormat.m_cellAlignment = 10;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an undocumented cell alignment or replaced the destination");
        firstCustomStyle.m_contentFormat.m_cellAlignment = savedAlignment;
    }
    if (variedPropertyFlags) {
        const std::uint32_t savedStyleOverrides =
            firstCustomStyle.m_propertyOverrideFlags;
        firstCustomStyle.m_propertyOverrideFlags = 0x80000u;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an undocumented style override flag or replaced the destination");
        firstCustomStyle.m_propertyOverrideFlags = savedStyleOverrides;
        DRW_TableStyleContentFormat& format =
            firstCustomStyle.m_contentFormat;
        const std::uint32_t savedOverrides = format.m_propertyOverrideFlags;
        const std::uint32_t savedFlags = format.m_propertyFlags;
        format.m_propertyOverrideFlags = 0x21u;
        format.m_propertyFlags = 0x100u;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted AutoScale without its override or replaced the destination");
        format.m_propertyOverrideFlags = savedOverrides;
        format.m_propertyFlags = savedFlags;
    }
    if (variedBorderOverrides) {
        DRW_TableStyleBorder& border = firstCustomStyle.m_borders.front();
        const int savedBorderOverrides = border.m_propertyOverrideFlags;
        border.m_propertyOverrideFlags = 0x40;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an undocumented border override flag or replaced the destination");
        border.m_propertyOverrideFlags = savedBorderOverrides;
    }
    if (variedIndexedColors) {
        DRW_TableStyleContentFormat& format =
            firstCustomStyle.m_contentFormat;
        const int savedColor = format.m_contentColor;
        const DRW_TableStyleCmcColor savedCmc =
            format.m_contentColorCmc;
        format.m_contentColor = 300;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an out-of-range indexed color or replaced the destination");
        format.m_contentColor = savedColor;
        format.m_contentColorCmc = savedCmc;
    }
    if (variedBorderDetails) {
        DRW_TableStyleBorder& border = firstCustomStyle.m_borders.front();
        border.m_borderType = 3;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an unknown border type or replaced the destination");
        border.m_borderType = 2;
        border.m_visible = 2;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an unknown border invisibility value or replaced the destination");
        border.m_visible = 1;
        border.m_doubleLineSpacing = -0.09;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted negative double-line spacing or replaced the destination");
        border.m_doubleLineSpacing = 0.09;
    }
    if (variedBorderLineWeights) {
        DRW_TableStyleBorder& border = firstCustomStyle.m_borders.front();
        border.m_lineWeight = 1;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an undefined lineweight or replaced the destination");
        border.m_lineWeight = -3;
    }
    if (!r24TableStyleCmcColorAndExportControl(
            writer, data, binary, output, sentinel,
            variedCmcColors))
        return false;

    dx_data readback;
    dx_iface reader;
    const bool imported = reader.fileImport(output.string(), &readback, false);
    std::uint32_t emittedBorderLineType = 0u;
    std::size_t emittedBorderLineTypeCount = 0u;
    for (const DRW_LType& lineType : readback.lineTypes) {
        if (lineType.name == "TABLE_BORDER_LTYPE") {
            emittedBorderLineType = lineType.handle;
            ++emittedBorderLineTypeCount;
        }
    }
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    if (!imported || readback.tables.size() != 1u
        || readback.rawTableStyles.size() != 1u
        || readback.tables.front().m_tableStyleHandle
            != readback.rawTableStyles.front().handle
        || readback.tableStyles.size() != 1u
        || readback.tableStyles.front().handle
            != readback.rawTableStyles.front().handle
        || emittedBorderLineTypeCount != (lineTypeProfile ? 1u : 0u)) {
        return fail("R24 TABLESTYLE output failed fresh typed/raw readback: imported="
            + std::to_string(imported) + " tables="
            + std::to_string(readback.tables.size()) + " typed="
            + std::to_string(readback.tableStyles.size()) + " raw="
            + std::to_string(readback.rawTableStyles.size())
            + (readback.tables.empty() || readback.rawTableStyles.empty()
                ? std::string{} : " tableStyle="
                    + std::to_string(readback.tables.front().m_tableStyleHandle)
                    + " recordHandle="
                    + std::to_string(readback.rawTableStyles.front().handle)));
    }

    const DRW_TableStyle& typedStyle = readback.tableStyles.front();
    if (typedStyle.m_cellStyles.size() != 3u)
        return fail("R24 TABLESTYLE typed custom style count changed");
    const DRW_TableStyleCellStyle& tableCellStyle =
        typedStyle.m_tableCellStyle;
    const DRW_TableStyleCellStyle& titleStyle =
        typedStyle.m_cellStyles.front();
    const DRW_TableStyleBorder& sourceTitleFirstBorder =
        data.tableStyles.front().m_cellStyles.front().m_borders.front();
    const auto sameMargins = [](const DRW_TableStyleCellStyle& lhs,
                                const DRW_TableStyleCellStyle& rhs) {
        return lhs.m_marginOverrideFlags == rhs.m_marginOverrideFlags
            && lhs.m_verticalMargin == rhs.m_verticalMargin
            && lhs.m_horizontalMargin == rhs.m_horizontalMargin
            && lhs.m_bottomMargin == rhs.m_bottomMargin
            && lhs.m_rightMargin == rhs.m_rightMargin
            && lhs.m_marginHorizontalSpacing
                == rhs.m_marginHorizontalSpacing
            && lhs.m_marginVerticalSpacing == rhs.m_marginVerticalSpacing;
    };
    const auto sameCmcColor = [](const DRW_TableStyleCmcColor& lhs,
                                 const DRW_TableStyleCmcColor& rhs) {
        return lhs.m_rgb == rhs.m_rgb && lhs.m_name == rhs.m_name
            && lhs.m_bookName == rhs.m_bookName
            && lhs.m_method == rhs.m_method && lhs.m_flags == rhs.m_flags
            && lhs.m_reservedIndex == rhs.m_reservedIndex;
    };
    if (variedCmcColors) {
        if (!sameCmcColor(titleStyle.m_backgroundColorCmc,
                data.tableStyles.front().m_cellStyles.front()
                    .m_backgroundColorCmc))
            return fail("R24 TABLESTYLE truecolor background CMC changed on typed readback");
        if (!sameCmcColor(titleStyle.m_contentFormat.m_contentColorCmc,
                data.tableStyles.front().m_cellStyles.front()
                    .m_contentFormat.m_contentColorCmc))
            return fail("R24 TABLESTYLE truecolor content CMC changed on typed readback");
        if (!sameCmcColor(titleStyle.m_borders.front().m_colorCmc,
                data.tableStyles.front().m_cellStyles.front()
                    .m_borders.front().m_colorCmc))
            return fail("R24 TABLESTYLE truecolor border CMC changed on typed readback");
    }
    if (tableCellStyle.m_id != 4 || tableCellStyle.m_styleClass != 2
        || tableCellStyle.m_name != "Table"
        || tableCellStyle.m_contentLayout
            != data.tableStyles.front().m_tableCellStyle.m_contentLayout
        || tableCellStyle.m_mergeFlags
            != data.tableStyles.front().m_tableCellStyle.m_mergeFlags
        || tableCellStyle.m_contentFormat.m_cellAlignment
            != data.tableStyles.front().m_tableCellStyle
                .m_contentFormat.m_cellAlignment
        || tableCellStyle.m_propertyOverrideFlags
            != data.tableStyles.front().m_tableCellStyle
                .m_propertyOverrideFlags
        || tableCellStyle.m_contentFormat.m_propertyOverrideFlags
            != data.tableStyles.front().m_tableCellStyle
                .m_contentFormat.m_propertyOverrideFlags
        || tableCellStyle.m_contentFormat.m_propertyFlags
            != data.tableStyles.front().m_tableCellStyle
                .m_contentFormat.m_propertyFlags
        || tableCellStyle.m_backgroundColor
            != data.tableStyles.front().m_tableCellStyle.m_backgroundColor
        || tableCellStyle.m_contentFormat.m_contentColor
            != data.tableStyles.front().m_tableCellStyle
                .m_contentFormat.m_contentColor
        || tableCellStyle.m_contentFormat.m_textHeight
            != data.tableStyles.front().m_tableCellStyle
                .m_contentFormat.m_textHeight
        || tableCellStyle.m_borders.size() != (defaultTableBorders ? 6u : 0u)
        || !sameMargins(tableCellStyle,
            data.tableStyles.front().m_tableCellStyle)
        || titleStyle.m_id != 1 || titleStyle.m_styleClass != 1
        || titleStyle.m_name != "_TITLE"
        || titleStyle.m_contentLayout
            != data.tableStyles.front().m_cellStyles.front().m_contentLayout
        || titleStyle.m_mergeFlags
            != data.tableStyles.front().m_cellStyles.front().m_mergeFlags
        || titleStyle.m_contentFormat.m_cellAlignment
            != data.tableStyles.front().m_cellStyles.front()
                .m_contentFormat.m_cellAlignment
        || titleStyle.m_propertyOverrideFlags
            != data.tableStyles.front().m_cellStyles.front()
                .m_propertyOverrideFlags
        || titleStyle.m_contentFormat.m_propertyOverrideFlags
            != data.tableStyles.front().m_cellStyles.front()
                .m_contentFormat.m_propertyOverrideFlags
        || titleStyle.m_contentFormat.m_propertyFlags
            != data.tableStyles.front().m_cellStyles.front()
                .m_contentFormat.m_propertyFlags
        || titleStyle.m_backgroundColor
            != data.tableStyles.front().m_cellStyles.front().m_backgroundColor
        || titleStyle.m_contentFormat.m_contentColor
            != data.tableStyles.front().m_cellStyles.front()
                .m_contentFormat.m_contentColor
        || titleStyle.m_contentFormat.m_valueDataType != valueDataType
        || titleStyle.m_contentFormat.m_valueUnitType != valueUnitType
        || titleStyle.m_contentFormat.m_valueFormatString
            != (extendedFormatProfile ? "0.00" : "")
        || titleStyle.m_contentFormat.m_rotation
            != (extendedFormatProfile ? 0.5 : 0.0)
        || titleStyle.m_contentFormat.m_blockScale
            != (extendedFormatProfile ? 1.25 : 1.0)
        || titleStyle.m_contentFormat.m_textHeight
            != data.tableStyles.front().m_cellStyles.front()
                .m_contentFormat.m_textHeight
        || !sameMargins(titleStyle,
            data.tableStyles.front().m_cellStyles.front())
        || !sameMargins(typedStyle.m_cellStyles[1],
            data.tableStyles.front().m_cellStyles[1])
        || !sameMargins(typedStyle.m_cellStyles[2],
            data.tableStyles.front().m_cellStyles[2])
        || titleStyle.m_contentFormat.m_textStyleHandle == 0u
        || titleStyle.m_borders.size() != 6u
        || titleStyle.m_borders[0].m_edgeFlags
            != sourceTitleFirstBorder.m_edgeFlags
        || titleStyle.m_borders[0].m_borderType
            != sourceTitleFirstBorder.m_borderType
        || titleStyle.m_borders[0].m_lineWeight
            != sourceTitleFirstBorder.m_lineWeight
        || titleStyle.m_borders[0].m_lineTypeHandle
            != (lineTypeProfile ? emittedBorderLineType : 0u)
        || titleStyle.m_borders[0].m_doubleLineSpacing
            != sourceTitleFirstBorder.m_doubleLineSpacing)
        return fail("R24 TABLESTYLE nested cell styles were not projected into typed state");
    for (std::size_t index = 0; index < tableCellStyle.m_borders.size(); ++index) {
        const auto& actual = tableCellStyle.m_borders[index];
        const auto& expected = data.tableStyles.front().m_tableCellStyle.m_borders[index];
        if (actual.m_edgeFlags != expected.m_edgeFlags
            || actual.m_propertyOverrideFlags != expected.m_propertyOverrideFlags
            || actual.m_borderType != expected.m_borderType || actual.m_color != expected.m_color
            || actual.m_lineWeight != expected.m_lineWeight
            || actual.m_lineTypeHandle != expected.m_lineTypeHandle
            || actual.m_visible != expected.m_visible
            || actual.m_doubleLineSpacing != expected.m_doubleLineSpacing)
            return fail("R24 TABLESTYLE default border changed on readback");
    }
    for (std::size_t index = 0; index < typedStyle.m_cellStyles.size();
         ++index) {
        if (typedStyle.m_cellStyles[index].m_contentFormat.m_textHeight
            != data.tableStyles.front().m_cellStyles[index]
                .m_contentFormat.m_textHeight
            || typedStyle.m_cellStyles[index].m_contentFormat.m_cellAlignment
                != data.tableStyles.front().m_cellStyles[index]
                    .m_contentFormat.m_cellAlignment
            || typedStyle.m_cellStyles[index].m_propertyOverrideFlags
                != data.tableStyles.front().m_cellStyles[index]
                    .m_propertyOverrideFlags
            || typedStyle.m_cellStyles[index].m_contentFormat
                    .m_propertyOverrideFlags
                != data.tableStyles.front().m_cellStyles[index]
                    .m_contentFormat.m_propertyOverrideFlags
            || typedStyle.m_cellStyles[index].m_contentFormat
                    .m_propertyFlags
                != data.tableStyles.front().m_cellStyles[index]
                    .m_contentFormat.m_propertyFlags
            || typedStyle.m_cellStyles[index].m_backgroundColor
                != data.tableStyles.front().m_cellStyles[index]
                    .m_backgroundColor
            || typedStyle.m_cellStyles[index].m_contentFormat.m_contentColor
                != data.tableStyles.front().m_cellStyles[index]
                    .m_contentFormat.m_contentColor
            || typedStyle.m_cellStyles[index].m_mergeFlags
                != data.tableStyles.front().m_cellStyles[index].m_mergeFlags
            || typedStyle.m_cellStyles[index].m_contentLayout
                != data.tableStyles.front().m_cellStyles[index].m_contentLayout)
            return fail("R24 TABLESTYLE per-style text height, merge flags, or content layout changed on typed readback");
        for (std::size_t borderIndex = 0;
             borderIndex < typedStyle.m_cellStyles[index].m_borders.size();
             ++borderIndex) {
            if (typedStyle.m_cellStyles[index].m_borders[borderIndex]
                    .m_propertyOverrideFlags
                != data.tableStyles.front().m_cellStyles[index]
                    .m_borders[borderIndex].m_propertyOverrideFlags)
                return fail("R24 TABLESTYLE border override flags changed on typed readback");
            if (typedStyle.m_cellStyles[index].m_borders[borderIndex]
                    .m_color
                != data.tableStyles.front().m_cellStyles[index]
                    .m_borders[borderIndex].m_color)
                return fail("R24 TABLESTYLE border color changed on typed readback");
            const DRW_TableStyleBorder& typedBorder =
                typedStyle.m_cellStyles[index].m_borders[borderIndex];
            const DRW_TableStyleBorder& sourceBorder =
                data.tableStyles.front().m_cellStyles[index]
                    .m_borders[borderIndex];
            if (typedBorder.m_borderType != sourceBorder.m_borderType
                || typedBorder.m_lineWeight != sourceBorder.m_lineWeight
                || typedBorder.m_visible != sourceBorder.m_visible
                || typedBorder.m_doubleLineSpacing
                    != sourceBorder.m_doubleLineSpacing)
                return fail("R24 TABLESTYLE border type, invisibility, or spacing changed on typed readback");
        }
    }

    const DRW_RawDxfObject& raw = readback.rawTableStyles.front();
    const auto countString = [&raw](int code, const char *value) {
        return static_cast<std::size_t>(std::count_if(
            raw.groups.begin(), raw.groups.end(), [code, value](
                    const DRW_Variant& group) {
                return group.code() == code
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr
                    && std::string(group.c_str()) == value;
            }));
    };
    const auto integerValues = [&raw](int code) {
        std::vector<int> values;
        for (const DRW_Variant& group : raw.groups) {
            if (group.code() == code
                && group.type() == DRW_Variant::INTEGER)
                values.push_back(group.i_val());
        }
        return values;
    };
    const auto doubleValues = [&raw](int code) {
        std::vector<double> values;
        for (const DRW_Variant& group : raw.groups) {
            if (group.code() == code
                && group.type() == DRW_Variant::DOUBLE)
                values.push_back(group.d_val());
        }
        return values;
    };
    const auto stringValues = [&raw](int code) {
        std::vector<std::string> values;
        for (const DRW_Variant& group : raw.groups) {
            if (group.code() == code
                && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr)
                values.emplace_back(group.c_str());
        }
        return values;
    };
    const std::vector<int> rawColorTrueColors = integerValues(420);
    const std::vector<std::string> rawColorBookNames = stringValues(430);
    std::vector<std::tuple<std::string, double, double>> contentFormatScalars;
    std::vector<int> rawCellAlignments;
    std::vector<std::uint32_t> rawContentOverrideFlags;
    std::vector<std::uint32_t> rawContentPropertyFlags;
    std::vector<int> rawContentColors;
    for (std::size_t index = 0; index + 9u < raw.groups.size(); ++index) {
        const DRW_Variant& marker = raw.groups[index];
        if (marker.code() != 1 || marker.type() != DRW_Variant::STRING
            || marker.c_str() == nullptr
            || std::string(marker.c_str()) != "CONTENTFORMAT_BEGIN")
            continue;
        const DRW_Variant& propertyOverrides = raw.groups[index + 1u];
        const DRW_Variant& propertyFlags = raw.groups[index + 2u];
        const DRW_Variant& formatString = raw.groups[index + 5u];
        const DRW_Variant& rotation = raw.groups[index + 6u];
        const DRW_Variant& blockScale = raw.groups[index + 7u];
        const DRW_Variant& alignment = raw.groups[index + 8u];
        const DRW_Variant& contentColor = raw.groups[index + 9u];
        if (formatString.code() != 300
            || formatString.type() != DRW_Variant::STRING
            || formatString.c_str() == nullptr || rotation.code() != 40
            || rotation.type() != DRW_Variant::DOUBLE
            || blockScale.code() != 140
            || blockScale.type() != DRW_Variant::DOUBLE
            || alignment.code() != 94
            || alignment.type() != DRW_Variant::INTEGER
            || propertyOverrides.code() != 90
            || propertyOverrides.type() != DRW_Variant::INTEGER
            || propertyOverrides.i_val() < 0
            || propertyFlags.code() != 91
            || propertyFlags.type() != DRW_Variant::INTEGER
            || propertyFlags.i_val() < 0
            || contentColor.code() != 62
            || contentColor.type() != DRW_Variant::INTEGER)
            return fail("R24 TABLESTYLE content-format scalar field order is malformed");
        contentFormatScalars.emplace_back(
            formatString.c_str(), rotation.d_val(), blockScale.d_val());
        rawCellAlignments.push_back(alignment.i_val());
        rawContentOverrideFlags.push_back(
            static_cast<std::uint32_t>(propertyOverrides.i_val()));
        rawContentPropertyFlags.push_back(
            static_cast<std::uint32_t>(propertyFlags.i_val()));
        rawContentColors.push_back(contentColor.i_val());
    }
    std::vector<std::tuple<int, int, std::string>> identities;
    std::vector<std::uint32_t> rawMergeFlags;
    std::vector<std::uint32_t> rawContentLayouts;
    std::vector<std::uint32_t> rawStyleOverrideFlags;
    std::vector<int> rawBorderOverrideFlags;
    std::vector<int> rawBackgroundColors;
    std::vector<int> rawBorderColors;
    std::vector<int> rawBorderTypes;
    std::vector<int> rawBorderLineWeights;
    std::vector<int> rawBorderInvisibility;
    std::vector<double> rawBorderSpacing;
    for (std::size_t index = 0; index + 4u < raw.groups.size(); ++index) {
        const DRW_Variant& marker = raw.groups[index];
        if (marker.code() != 1 || marker.type() != DRW_Variant::STRING
            || marker.c_str() == nullptr
            || std::string(marker.c_str()) != "TABLEFORMAT_BEGIN")
            continue;
        const DRW_Variant& mergeFlags = raw.groups[index + 4u];
        const DRW_Variant& propertyOverrides = raw.groups[index + 3u];
        const DRW_Variant& backgroundColor = raw.groups[index + 5u];
        if (mergeFlags.code() != 92
            || mergeFlags.type() != DRW_Variant::INTEGER
            || mergeFlags.i_val() < 0
            || propertyOverrides.code() != 91
            || propertyOverrides.type() != DRW_Variant::INTEGER
            || propertyOverrides.i_val() < 0
            || backgroundColor.code() != 62
            || backgroundColor.type() != DRW_Variant::INTEGER)
            return fail("R24 TABLESTYLE merge flag field order is malformed");
        rawMergeFlags.push_back(
            static_cast<std::uint32_t>(mergeFlags.i_val()));
        rawStyleOverrideFlags.push_back(
            static_cast<std::uint32_t>(propertyOverrides.i_val()));
        rawBackgroundColors.push_back(backgroundColor.i_val());
        std::size_t contentLayoutIndex = index + 6u;
        if (contentLayoutIndex < raw.groups.size()
            && raw.groups[contentLayoutIndex].code() == 420)
            ++contentLayoutIndex;
        if (contentLayoutIndex < raw.groups.size()
            && raw.groups[contentLayoutIndex].code() == 430)
            ++contentLayoutIndex;
        if (contentLayoutIndex >= raw.groups.size())
            return fail("R24 TABLESTYLE content-layout field is truncated");
        const DRW_Variant& contentLayout = raw.groups[contentLayoutIndex];
        if (contentLayout.code() != 93
            || contentLayout.type() != DRW_Variant::INTEGER
            || contentLayout.i_val() < 0)
            return fail("R24 TABLESTYLE content-layout field order is malformed");
        rawContentLayouts.push_back(
            static_cast<std::uint32_t>(contentLayout.i_val()));
    }
    for (std::size_t index = 0; index + 4u < raw.groups.size(); ++index) {
        const DRW_Variant& marker = raw.groups[index];
        if (marker.code() != 1 || marker.type() != DRW_Variant::STRING
            || marker.c_str() == nullptr
            || std::string(marker.c_str()) != "CELLSTYLE_BEGIN")
            continue;
        const DRW_Variant& id = raw.groups[index + 1u];
        const DRW_Variant& styleClass = raw.groups[index + 2u];
        const DRW_Variant& name = raw.groups[index + 3u];
        const DRW_Variant& end = raw.groups[index + 4u];
        if (id.code() != 90 || id.type() != DRW_Variant::INTEGER
            || styleClass.code() != 91
            || styleClass.type() != DRW_Variant::INTEGER
            || name.code() != 300 || name.type() != DRW_Variant::STRING
            || name.c_str() == nullptr || end.code() != 309
            || end.type() != DRW_Variant::STRING || end.c_str() == nullptr
            || std::string(end.c_str()) != "CELLSTYLE_END")
            return fail("R24 TABLESTYLE cell-style identity span is malformed");
        identities.emplace_back(id.i_val(), styleClass.i_val(), name.c_str());
    }
    for (std::size_t index = 0; index + 3u < raw.groups.size(); ++index) {
        const DRW_Variant& marker = raw.groups[index];
        if (marker.code() != 1 || marker.type() != DRW_Variant::STRING
            || marker.c_str() == nullptr
            || std::string(marker.c_str()) != "GRIDFORMAT_BEGIN")
            continue;
        const DRW_Variant& overrideFlags = raw.groups[index + 1u];
        const DRW_Variant& borderType = raw.groups[index + 2u];
        const DRW_Variant& borderColor = raw.groups[index + 3u];
        if (overrideFlags.code() != 90
            || overrideFlags.type() != DRW_Variant::INTEGER
            || borderType.code() != 91
            || borderType.type() != DRW_Variant::INTEGER
            || borderColor.code() != 62
            || borderColor.type() != DRW_Variant::INTEGER)
            return fail("R24 TABLESTYLE border field order is malformed");
        std::size_t borderTail = index + 4u;
        if (borderTail >= raw.groups.size())
            return fail("R24 TABLESTYLE border tail is truncated");
        if (raw.groups[borderTail].code() == 420)
            ++borderTail;
        if (borderTail < raw.groups.size()
            && raw.groups[borderTail].code() == 430)
            ++borderTail;
        if (borderTail + 3u >= raw.groups.size())
            return fail("R24 TABLESTYLE border tail is truncated");
        const DRW_Variant& lineWeight = raw.groups[borderTail];
        const DRW_Variant& invisibility = raw.groups[borderTail + 2u];
        const DRW_Variant& spacing = raw.groups[borderTail + 3u];
        if (lineWeight.code() != 92
            || lineWeight.type() != DRW_Variant::INTEGER
            || invisibility.code() != 93
            || invisibility.type() != DRW_Variant::INTEGER
            || spacing.code() != 40
            || spacing.type() != DRW_Variant::DOUBLE)
            return fail("R24 TABLESTYLE border override field order is malformed");
        rawBorderOverrideFlags.push_back(overrideFlags.i_val());
        rawBorderColors.push_back(borderColor.i_val());
        rawBorderTypes.push_back(borderType.i_val());
        rawBorderLineWeights.push_back(lineWeight.i_val());
        rawBorderInvisibility.push_back(invisibility.i_val());
        rawBorderSpacing.push_back(spacing.d_val());
    }
    const DRW_TableStyle& sourceTableStyle = data.tableStyles.front();
    const std::vector<std::tuple<int, int, std::string>> expectedIdentities {
        {4, 2, "Table"}, {1, 1, "_TITLE"},
        {2, 1, "_HEADER"}, {3, 2, "_DATA"}};
    std::vector<std::uint32_t> expectedMergeFlags{
        sourceTableStyle.m_tableCellStyle.m_mergeFlags};
    std::vector<std::uint32_t> expectedStyleOverrideFlags{
        sourceTableStyle.m_tableCellStyle.m_propertyOverrideFlags};
    std::vector<std::uint32_t> expectedContentOverrideFlags{
        sourceTableStyle.m_tableCellStyle.m_contentFormat
            .m_propertyOverrideFlags};
    std::vector<std::uint32_t> expectedContentPropertyFlags{
        sourceTableStyle.m_tableCellStyle.m_contentFormat.m_propertyFlags};
    for (const DRW_TableStyleCellStyle& cellStyle :
         sourceTableStyle.m_cellStyles) {
        expectedMergeFlags.push_back(cellStyle.m_mergeFlags);
        expectedStyleOverrideFlags.push_back(
            cellStyle.m_propertyOverrideFlags);
        expectedContentOverrideFlags.push_back(
            cellStyle.m_contentFormat.m_propertyOverrideFlags);
        expectedContentPropertyFlags.push_back(
            cellStyle.m_contentFormat.m_propertyFlags);
    }
    std::vector<std::uint32_t> expectedContentLayouts{
        sourceTableStyle.m_tableCellStyle.m_contentLayout};
    std::vector<int> expectedCellAlignments{
        sourceTableStyle.m_tableCellStyle.m_contentFormat.m_cellAlignment};
    std::vector<int> expectedBackgroundColors;
    std::vector<int> expectedContentColors;
    std::vector<int> expectedBorderColors;
    std::vector<int> expectedBorderTypes;
    std::vector<int> expectedBorderLineWeights;
    std::vector<int> expectedBorderInvisibility;
    std::vector<double> expectedBorderSpacing;
    std::vector<int> expectedColorTrueColors;
    std::vector<std::string> expectedColorBookNames;
    std::vector<int> expectedAllColors;
    const auto emittedColor = [](int color,
                                 const DRW_TableStyleCmcColor& cmc) {
        return cmc.m_method == 0xC8u ? 257 : color;
    };
    const auto appendColors = [&expectedBackgroundColors,
            &expectedContentColors, &expectedBorderColors,
            &expectedAllColors, &expectedBorderTypes,
            &expectedBorderLineWeights, &expectedBorderInvisibility,
            &expectedBorderSpacing, &expectedColorTrueColors,
            &expectedColorBookNames, &emittedColor](
            const DRW_TableStyleCellStyle& style) {
        const auto appendCmc = [&expectedColorTrueColors,
                &expectedColorBookNames](
                const DRW_TableStyleCmcColor& cmc) {
            if (cmc.m_method != 0xC8u && cmc.m_rgb >= 0)
                expectedColorTrueColors.push_back(cmc.m_rgb);
            if (!cmc.m_name.empty()) {
                expectedColorBookNames.push_back(cmc.m_bookName.empty()
                    ? cmc.m_name : cmc.m_bookName + "$" + cmc.m_name);
            }
        };
        const int background = emittedColor(
            style.m_backgroundColor, style.m_backgroundColorCmc);
        const int content = emittedColor(
            style.m_contentFormat.m_contentColor,
            style.m_contentFormat.m_contentColorCmc);
        expectedBackgroundColors.push_back(background);
        expectedContentColors.push_back(content);
        appendCmc(style.m_backgroundColorCmc);
        appendCmc(style.m_contentFormat.m_contentColorCmc);
        expectedAllColors.push_back(background);
        expectedAllColors.push_back(content);
        for (const DRW_TableStyleBorder& border : style.m_borders) {
            const int color = emittedColor(border.m_color,
                                            border.m_colorCmc);
            expectedBorderColors.push_back(color);
            expectedBorderTypes.push_back(border.m_borderType);
            expectedBorderLineWeights.push_back(border.m_lineWeight);
            expectedBorderInvisibility.push_back(border.m_visible);
            expectedBorderSpacing.push_back(border.m_doubleLineSpacing);
            appendCmc(border.m_colorCmc);
            expectedAllColors.push_back(color);
        }
    };
    appendColors(sourceTableStyle.m_tableCellStyle);
    for (const DRW_TableStyleCellStyle& cellStyle :
         sourceTableStyle.m_cellStyles) {
        expectedContentLayouts.push_back(cellStyle.m_contentLayout);
        expectedCellAlignments.push_back(
            cellStyle.m_contentFormat.m_cellAlignment);
        appendColors(cellStyle);
    }
    const std::vector<int> colors = integerValues(62);
    std::vector<int> expectedGridMasks {
        1, 2, 4, 8, 16, 32, 1, 2, 4, 8, 16, 32,
        1, 2, 4, 8, 16, 32};
    std::vector<int> expectedBorderOverrideFlags(18u, 0);
    if (defaultTableBorders) {
        expectedGridMasks.insert(expectedGridMasks.begin(), {1, 2, 4, 8, 16, 32});
        expectedBorderOverrideFlags.insert(expectedBorderOverrideFlags.begin(), 6u, 0);
    }
    if (variedBorderOverrides) {
        for (int index = 0; index < 6; ++index)
            expectedBorderOverrideFlags[static_cast<std::size_t>(index)] =
                1 << index;
    }
    if (variedIndexedColors) {
        for (int index = 0; index < 6; ++index)
            expectedBorderOverrideFlags[static_cast<std::size_t>(index)] |= 8;
    }
    if (variedBorderDetails) {
        expectedBorderOverrideFlags[0] |= 1;
        expectedBorderOverrideFlags[1] |= 0x10;
    }
    if (variedBorderLineWeights) {
        for (int index = 0; index < 6; ++index)
            expectedBorderOverrideFlags[static_cast<std::size_t>(index)] |= 2;
    }
    std::vector<double> expectedGroup40;
    std::vector<int> expectedMarginFlags;
    std::size_t expectedMarginBeginCount = 0u;
    const auto appendFormatAndMargins = [&expectedGroup40,
            &expectedMarginFlags, &expectedMarginBeginCount](
            const DRW_TableStyleCellStyle& style) {
        expectedGroup40.push_back(style.m_contentFormat.m_rotation);
        expectedMarginFlags.push_back(style.m_marginOverrideFlags);
        if (style.m_marginOverrideFlags != 0) {
            ++expectedMarginBeginCount;
            expectedGroup40.insert(expectedGroup40.end(), {
                style.m_verticalMargin, style.m_horizontalMargin,
                style.m_bottomMargin, style.m_rightMargin,
                style.m_marginHorizontalSpacing,
                style.m_marginVerticalSpacing});
        }
    };
    appendFormatAndMargins(sourceTableStyle.m_tableCellStyle);
    for (const auto& border : sourceTableStyle.m_tableCellStyle.m_borders)
        expectedGroup40.push_back(border.m_doubleLineSpacing);
    for (const DRW_TableStyleCellStyle& cellStyle :
         sourceTableStyle.m_cellStyles) {
        appendFormatAndMargins(cellStyle);
        for (const DRW_TableStyleBorder& border : cellStyle.m_borders)
            expectedGroup40.push_back(border.m_doubleLineSpacing);
    }
    std::vector<double> expectedGroup140{1.0};
    expectedGroup140.insert(expectedGroup140.end(), 3u,
        extendedFormatProfile ? 1.25 : 1.0);
    std::vector<std::tuple<std::string, double, double>>
        expectedContentFormatScalars{{"", 0.0, 1.0}};
    for (int index = 0; index < 3; ++index)
        expectedContentFormatScalars.emplace_back(
            extendedFormatProfile ? "0.00" : "",
            extendedFormatProfile ? 0.5 : 0.0,
            extendedFormatProfile ? 1.25 : 1.0);
    std::vector<double> expectedGroup144{
        sourceTableStyle.m_tableCellStyle.m_contentFormat.m_textHeight};
    for (const DRW_TableStyleCellStyle& cellStyle :
         sourceTableStyle.m_cellStyles)
        expectedGroup144.push_back(
            cellStyle.m_contentFormat.m_textHeight);
    const std::vector<int> margins = integerValues(171);
    if (identities != expectedIdentities
        || rawMergeFlags != expectedMergeFlags
        || rawContentLayouts != expectedContentLayouts
        || rawCellAlignments != expectedCellAlignments
        || rawStyleOverrideFlags != expectedStyleOverrideFlags
        || rawContentOverrideFlags != expectedContentOverrideFlags
        || rawContentPropertyFlags != expectedContentPropertyFlags
        || rawBorderOverrideFlags != expectedBorderOverrideFlags
        || rawBackgroundColors != expectedBackgroundColors
        || rawContentColors != expectedContentColors
        || rawBorderColors != expectedBorderColors
        || rawBorderTypes != expectedBorderTypes
        || rawBorderLineWeights != expectedBorderLineWeights
        || rawBorderInvisibility != expectedBorderInvisibility
        || rawBorderSpacing != expectedBorderSpacing
        || rawColorTrueColors != expectedColorTrueColors
        || rawColorBookNames != expectedColorBookNames
        || countString(1, "TABLEFORMAT_BEGIN") != 4u
        || countString(1, "CONTENTFORMAT_BEGIN") != 4u
        || countString(1, "CELLMARGIN_BEGIN")
            != expectedMarginBeginCount
        || countString(1, "GRIDFORMAT_BEGIN") != (defaultTableBorders ? 24u : 18u)
        || countString(1, "CELLSTYLE_BEGIN") != 4u
        || countString(309, "TABLEFORMAT_END") != 4u
        || integerValues(95) != expectedGridMasks
        || margins != expectedMarginFlags
        || doubleValues(40) != expectedGroup40
        || doubleValues(140) != expectedGroup140
        || contentFormatScalars != expectedContentFormatScalars
        || doubleValues(144) != expectedGroup144
        || colors != expectedAllColors
        || stringValues(3)
            != std::vector<std::string>{"Standard"})
        return fail("R24 TABLESTYLE output fields or rich marker order changed");

    std::size_t emittedFontMatches = 0u;
    std::uint32_t emittedFontHandle = 0u;
    for (const DRW_Textstyle& style : readback.textStyles) {
        if (style.name == "TABLE_FONT") {
            ++emittedFontMatches;
            emittedFontHandle = style.handle;
        }
    }
    std::vector<std::uint32_t> contentFontHandles;
    for (const DRW_Variant& group : raw.groups) {
        if (group.code() != 340 || group.type() != DRW_Variant::STRING
            || group.c_str() == nullptr)
            continue;
        std::size_t parsed = 0u;
        const unsigned long value = std::stoul(group.c_str(), &parsed, 16);
        if (parsed != std::string(group.c_str()).size()
            || value > std::numeric_limits<std::uint32_t>::max())
            return fail("R24 TABLESTYLE emitted malformed group-340 handle");
        if (value != 0u)
            contentFontHandles.push_back(static_cast<std::uint32_t>(value));
    }
    std::vector<std::uint32_t> expectedNonNullHandleValues(
        3u, emittedFontHandle);
    if (lineTypeProfile)
        expectedNonNullHandleValues.insert(
            expectedNonNullHandleValues.begin() + 1,
            emittedBorderLineType);
    if (emittedFontMatches != 1u || emittedFontHandle == 0u
        || contentFontHandles != expectedNonNullHandleValues)
        return fail("R24 TABLESTYLE text-style references lost emitted identity");

    return r24TableStyleMalformedMarkerControl(
        malformedOutput, writer, data, binary);
}

bool typedDwgTableStyleDxfRoundTrip(
    bool binary, std::uint64_t nonce, bool titleSuppressed = true,
    bool headerSuppressed = false) {
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-typed-dwg-tablestyle-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    dx_data data;
    populateTypedDwgTableStyleGraph(data, titleSuppressed,
                                    headerSuppressed);
    dx_iface writer;
    writer.cData = &data;
    writer.currentBlock = data.mBlock;
    DRW_Table table = makeTextTableControl();
    table.handle = 0x510u;
    table.m_tableStyleHandle = 0x520u;
    table.m_content.m_tableStyleHandle = 0x520u;
    writer.addTable(table);
    if (std::filesystem::exists(output)
        || !writer.fileExport(output.string(), DRW::AC1021, binary,
                              &data, true)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("typed DWG-origin TABLESTYLE export failed");
    }

    dx_data readback;
    dx_iface reader;
    const bool imported = reader.fileImport(output.string(), &readback, false);
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    if (!imported || readback.tables.size() != 1u
        || readback.rawTableStyles.size() != 1u
        || readback.tableStyles.size() != 1u
        || readback.tableStyles.front().m_flowDirection != 1
        || readback.tableStyles.front().m_flags != 3
        || readback.tableStyles.front().m_horizontalCellMargin != 0.12
        || readback.tableStyles.front().m_verticalCellMargin != 0.13
        || readback.tableStyles.front().m_titleSuppressed
            != titleSuppressed
        || readback.tableStyles.front().m_headerSuppressed
            != headerSuppressed)
        return fail("typed DWG-origin TABLESTYLE header changed on DXF readback");

    const DRW_RawDxfObject& raw = readback.rawTableStyles.front();
    const auto integerValues = [&raw](int code) {
        std::vector<int> values;
        for (const DRW_Variant& group : raw.groups) {
            if (group.code() == code
                && group.type() == DRW_Variant::INTEGER)
                values.push_back(group.i_val());
        }
        return values;
    };
    const auto doubleValues = [&raw](int code) {
        std::vector<double> values;
        for (const DRW_Variant& group : raw.groups) {
            if (group.code() == code
                && group.type() == DRW_Variant::DOUBLE)
                values.push_back(group.d_val());
        }
        return values;
    };
    const auto stringValues = [&raw](int code) {
        std::vector<std::string> values;
        for (const DRW_Variant& group : raw.groups) {
            if (group.code() == code
                && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr)
                values.emplace_back(group.c_str());
        }
        return values;
    };
    const int expectedValueDataTypes[] = {4, 8, 512};
    const int expectedValueUnitTypes[] = {0x10, 0x20, 0x10000};
    if (raw.handle != readback.tableStyles.front().handle
        || raw.parentHandle == 0u
        || stringValues(3)
            != std::vector<std::string>{"Typed DWG table style description"}
        || stringValues(7)
            != std::vector<std::string>(3u, "TABLE_FONT")
        || integerValues(280)
            != std::vector<int>({0, titleSuppressed ? 1 : 0})
        || integerValues(281)
            != std::vector<int>({headerSuppressed ? 1 : 0})
        || integerValues(70) != std::vector<int>({1})
        || integerValues(71) != std::vector<int>({3})
        || integerValues(170) != std::vector<int>({0, 1, 2})
        || integerValues(62) != std::vector<int>({10, 11, 12})
        || integerValues(63) != std::vector<int>({20, 21, 22})
        || integerValues(283) != std::vector<int>({0, 1, 0})
        || integerValues(90) != std::vector<int>({4, 8, 512})
        || integerValues(91)
            != std::vector<int>({0x10, 0x20, 0x10000})
        || doubleValues(140) != std::vector<double>({1.25, 2.25, 3.25}))
        return fail("typed DWG-origin TABLESTYLE emitted wrong field groups");

    // Pin the complete legacy writer sequence. The value-set assertions above
    // do not detect reordered or interleaved row groups.
    std::vector<DRW_Variant> expectedOrder;
    const auto expectInteger = [&expectedOrder](int code, int value) {
        expectedOrder.emplace_back(code, static_cast<std::int32_t>(value));
    };
    const auto expectDouble = [&expectedOrder](int code, double value) {
        expectedOrder.emplace_back(code, value);
    };
    const auto expectString = [&expectedOrder](int code,
                                               const std::string& value) {
        expectedOrder.emplace_back(code, value);
    };
    const DRW_TableStyle& sourceStyle = data.tableStyles.front();
    expectString(100, "AcDbTableStyle");
    expectInteger(280, 0);
    expectString(3, sourceStyle.m_name);
    expectInteger(70, sourceStyle.m_flowDirection);
    expectInteger(71, sourceStyle.m_flags);
    expectDouble(40, sourceStyle.m_horizontalCellMargin);
    expectDouble(41, sourceStyle.m_verticalCellMargin);
    expectInteger(280, sourceStyle.m_titleSuppressed ? 1 : 0);
    expectInteger(281, sourceStyle.m_headerSuppressed ? 1 : 0);
    for (const DRW_TableStyleRowStyle& row : sourceStyle.m_rowStyles) {
        expectString(7, "TABLE_FONT");
        expectDouble(140, row.m_textHeight);
        expectInteger(170, row.m_textAlignment);
        expectInteger(62, row.m_textColor);
        expectInteger(63, row.m_fillColor);
        expectInteger(283, row.m_hasBackgroundColor ? 1 : 0);
        for (int border = 0; border < 6; ++border)
            expectInteger(274 + border,
                row.m_borders[static_cast<std::size_t>(border)].m_lineWeight);
        for (int border = 0; border < 6; ++border)
            expectInteger(284 + border,
                row.m_borders[static_cast<std::size_t>(border)].m_visible);
        for (int border = 0; border < 6; ++border)
            expectInteger(64 + border,
                row.m_borders[static_cast<std::size_t>(border)].m_color);
        expectInteger(90, row.m_valueDataType);
        expectInteger(91, row.m_valueUnitType);
    }
    const auto styleMarker = std::find_if(
        raw.groups.begin(), raw.groups.end(), [](const DRW_Variant& group) {
            return group.code() == 100
                && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr
                && std::string(group.c_str()) == "AcDbTableStyle";
        });
    if (styleMarker == raw.groups.end()
        || static_cast<std::size_t>(raw.groups.end() - styleMarker)
            < expectedOrder.size())
        return fail("typed DWG-origin TABLESTYLE ordered record is truncated");
    for (std::size_t index = 0u; index < expectedOrder.size(); ++index) {
        const DRW_Variant& actual = *(styleMarker
            + static_cast<std::ptrdiff_t>(index));
        const DRW_Variant& expected = expectedOrder[index];
        bool equal = actual.code() == expected.code()
            && actual.type() == expected.type();
        if (equal) {
            switch (expected.type()) {
            case DRW_Variant::INTEGER:
                equal = actual.i_val() == expected.i_val();
                break;
            case DRW_Variant::DOUBLE:
                equal = actual.d_val() == expected.d_val();
                break;
            case DRW_Variant::STRING:
                equal = actual.c_str() != nullptr
                    && expected.c_str() != nullptr
                    && std::string(actual.c_str()) == expected.c_str();
                break;
            default:
                equal = false;
                break;
            }
        }
        if (!equal)
            return fail("typed DWG-origin TABLESTYLE group order or value changed at index "
                + std::to_string(index));
    }
    for (std::size_t index = 0; index < 3u; ++index) {
        if (readback.tableStyles.front().m_rowStyles[index].m_valueDataType
                != expectedValueDataTypes[index]
            || readback.tableStyles.front().m_rowStyles[index].m_valueUnitType
                != expectedValueUnitTypes[index])
            return fail("typed DWG-origin TABLESTYLE lost value type/unit fields");
    }
    for (int borderIndex = 0; borderIndex < 6; ++borderIndex) {
        const std::vector<int> expectedLineWeights {
            13 + borderIndex, 23 + borderIndex, 33 + borderIndex};
        const std::vector<int> expectedVisibility {
            borderIndex % 2, (borderIndex + 1) % 2, borderIndex % 2};
        const std::vector<int> expectedColors {
            7 + borderIndex, 13 + borderIndex, 19 + borderIndex};
        if (integerValues(274 + borderIndex) != expectedLineWeights
            || integerValues(284 + borderIndex) != expectedVisibility
            || integerValues(64 + borderIndex) != expectedColors)
            return fail("TABLESTYLE per-edge border values changed");
    }
    for (std::size_t rowIndex = 0; rowIndex < 3u; ++rowIndex) {
        const DRW_TableStyleRowStyle& row =
            readback.tableStyles.front().m_rowStyles[rowIndex];
        for (std::size_t borderIndex = 0; borderIndex < 6u; ++borderIndex) {
            const DRW_TableStyleBorder& border = row.m_borders[borderIndex];
            if (border.m_lineWeight
                    != 13 + static_cast<int>(rowIndex) * 10
                        + static_cast<int>(borderIndex)
                || border.m_color
                    != 7 + static_cast<int>(rowIndex) * 6
                        + static_cast<int>(borderIndex)
                || border.m_visible
                    != static_cast<int>((rowIndex + borderIndex) % 2u))
                return fail("TABLESTYLE typed per-edge border projection changed");
        }
    }

    const std::filesystem::path rejectedOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-typed-dwg-tablestyle-reject-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    const std::string sentinel = "existing table-style destination\n";
    {
        std::ofstream destination(rejectedOutput,
                                  std::ios::binary | std::ios::trunc);
        destination << sentinel;
    }
    dx_data invalidData;
    populateTypedDwgTableStyleGraph(invalidData);
    invalidData.tableStyles.front().m_rowStyles.front().m_textColor = 256;
    dx_iface invalidWriter;
    invalidWriter.cData = &invalidData;
    invalidWriter.currentBlock = invalidData.mBlock;
    DRW_Table invalidTable = makeTextTableControl();
    invalidTable.handle = 0x511u;
    invalidTable.m_tableStyleHandle = 0x520u;
    invalidTable.m_content.m_tableStyleHandle = 0x520u;
    invalidWriter.addTable(invalidTable);
    const bool invalidRejected = !invalidWriter.fileExport(
        rejectedOutput.string(), DRW::AC1021, binary, &invalidData, false);
    std::ifstream preservedInput(rejectedOutput, std::ios::binary);
    const std::string preserved((std::istreambuf_iterator<char>(preservedInput)),
                                std::istreambuf_iterator<char>());
    std::filesystem::remove(rejectedOutput, ignored);
    if (!invalidRejected || preserved != sentinel)
        return fail("unsupported TABLESTYLE overwrote an existing DXF destination");
    return true;
}

bool typedDwgTableStyleIdentityCollision(bool binary) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-tablestyle-identity-collision-"
           + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    dx_data data;
    populateTypedDwgTableStyleGraph(data);
    // The highest pre-existing graph handle is the style dictionary at 0x700.
    // Text STYLE therefore receives 0x701. Give TABLESTYLE that same source
    // handle to require a source-to-output binding before record emission.
    constexpr std::uint32_t collidingSourceHandle = 0x701u;
    data.dictionaries.front().m_entries.front().m_handle =
        collidingSourceHandle;
    data.tableStyles.front().handle = collidingSourceHandle;
    dx_iface writer;
    writer.cData = &data;
    writer.currentBlock = data.mBlock;
    DRW_Table table = makeTextTableControl();
    table.handle = 0x510u;
    table.m_tableStyleHandle = collidingSourceHandle;
    table.m_content.m_tableStyleHandle = collidingSourceHandle;
    for (DRW_TableRow& row : table.m_content.m_rows) {
        for (DRW_TableCell& cell : row.m_cells) {
            if (cell.m_isMerged)
                continue;
            cell.m_mergedWidth = 1;
            cell.m_mergedHeight = 1;
        }
    }
    writer.addTable(table);
    if (std::filesystem::exists(output)
        || !writer.fileExport(output.string(), DRW::AC1021, binary,
                              &data, true)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("TABLESTYLE source/output identity collision was not resolved");
    }

    dx_data readback;
    dx_iface reader;
    const bool imported = reader.fileImport(output.string(), &readback, false);
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    std::vector<std::string> textStyleNames;
    if (!readback.rawTableStyles.empty()) {
        for (const DRW_Variant& group : readback.rawTableStyles.front().groups) {
            if (group.code() == 7 && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr)
                textStyleNames.emplace_back(group.c_str());
        }
    }
    const bool tableStyleHandleAliasesTextStyle = !readback.rawTableStyles.empty()
        && std::any_of(readback.textStyles.begin(), readback.textStyles.end(),
            [&readback](const DRW_Textstyle& style) {
                return style.handle == 0u
                    || style.handle == readback.rawTableStyles.front().handle;
            });
    if (!imported || readback.rawTableStyles.size() != 1u
        || readback.textStyles.size() != 2u
        || readback.rawTableStyles.front().handle == 0u
        || tableStyleHandleAliasesTextStyle
        || readback.tableStyles.size() != 1u
        || readback.tableStyles.front().m_rowStyles.size() != 3u
        || textStyleNames != std::vector<std::string>(3u, "TABLE_FONT"))
        return fail("TABLESTYLE and STYLE output identities/references collided on readback");
    return true;
}

bool tableWriterVersionRoundTrip(
    DRW::Version version, bool binary, std::uint64_t nonce,
    bool titleSuppressed = true, bool headerSuppressed = false) {
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-version-" + std::to_string(nonce) + "-"
           + std::to_string(static_cast<int>(version))
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    dx_data data;
    dx_iface writer;
    writer.cData = &data;
    writer.currentBlock = data.mBlock;
    DRW_Table table = makeTextTableControl();
    table.handle = 0x530u;
    if (version >= DRW::AC1021) {
        DRW_TableCell& modernCell = table.m_content.m_rows[1].m_cells[1];
        modernCell.m_overrideFlags = 1u;
        modernCell.m_virtualEdgeFlags = 2;
        modernCell.m_textHeight = 1.75;
        modernCell.m_textAlignment = 4;
        modernCell.m_textColorRgb = 456;
    }
    if (version >= DRW::AC1024) {
        table.m_dataVersion = 7;
        table.m_titleSuppressed = titleSuppressed;
        table.m_headerSuppressed = headerSuppressed;
    }
    writer.addTable(table);
    if (std::filesystem::exists(output)
        || !writer.fileExport(output.string(), version, binary, &data, false)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("version-bounded TABLE export failed for "
            + std::to_string(static_cast<int>(version)));
    }
    dx_data readback;
    dx_iface reader;
    const bool imported = reader.fileImport(output.string(), &readback, false);
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    if (!imported || readback.tables.size() != 1u
        || !readback.tables.front().m_semanticContentComplete
        || readback.tables.front().m_content.m_rows.size() != 2u
        || readback.tables.front().m_dataVersion
            != (version >= DRW::AC1024 ? 7 : 0)
        || readback.tables.front().m_titleSuppressed
            != (version >= DRW::AC1024 && titleSuppressed)
        || readback.tables.front().m_headerSuppressed
            != (version >= DRW::AC1024 && headerSuppressed))
        return fail("version-bounded TABLE readback changed for "
            + std::to_string(static_cast<int>(version)) + " suppress="
            + std::to_string(titleSuppressed) + ","
            + std::to_string(headerSuppressed));
    if (version >= DRW::AC1021) {
        const DRW_TableCell& modernCell =
            readback.tables.front().m_content.m_rows[1].m_cells[1];
        if (modernCell.m_overrideFlags != 1u
            || modernCell.m_virtualEdgeFlags != 2
            || modernCell.m_textHeight != 1.75
            || modernCell.m_textAlignment != 4
            || modernCell.m_textColorRgb != 456)
            return fail("modern TABLE cell fields changed for "
                + std::to_string(static_cast<int>(version)));
    }
    return true;
}

bool tableBaseStyleIdDxfRefusal() {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        for (const std::string axis : {"column", "row", "cell",
                                      "column-kind", "row-kind", "cell-kind", "table-kind"}) {
            dx_data data;
            populateTypedDwgTableStyleGraph(data);
            dx_iface writer;
            writer.cData = &data;
            writer.currentBlock = data.mBlock;
            DRW_Table table = makeTextTableControl();
            table.handle = 0x580u;
            table.m_tableStyleHandle = 0x520u;
            table.m_content.m_tableStyleHandle = 0x520u;
            if (axis == "column")
                table.m_content.m_columns.front().m_styleId = 1;
            else if (axis == "row")
                table.m_content.m_rows.front().m_styleId = 1;
            else if (axis == "cell")
                table.m_content.m_rows.front().m_cells.front().m_styleId = 1;
            else if (axis == "column-kind")
                table.m_content.m_columns.front().m_overrideStyleType = 1;
            else if (axis == "row-kind")
                table.m_content.m_rows.front().m_overrideStyleType = 1;
            else if (axis == "cell-kind")
                table.m_content.m_rows.front().m_cells.front().m_overrideStyleType = 2;
            else
                table.m_content.m_overrideStyleType = 5;
            writer.addTable(table);

            const std::filesystem::path output =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-table-style-id-refusal-"
                   + std::to_string(nonce) + "-" + axis
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            const std::string sentinel = "existing TABLE destination\n";
            {
                std::ofstream original(output,
                    std::ios::binary | std::ios::trunc);
                if (!original)
                    return fail("could not create TABLE style-ID sentinel");
                original << sentinel;
            }
            const bool rejected = !writer.fileExport(
                output.string(), DRW::AC1021, binary, &data, true);
            std::ifstream input(output, std::ios::binary);
            const std::string retained(
                (std::istreambuf_iterator<char>(input)),
                std::istreambuf_iterator<char>());
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            if (!rejected || retained != sentinel)
                return fail("unrepresentable TABLE " + axis
                    + " state was silently discarded or overwrote output");
        }
    }
    return true;
}

bool tableBlockCellWriterRoundTrip(bool binary, std::uint64_t nonce) {
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-block-cell-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    const auto populateBlockGraph = [](dx_data& target) {
        DRW_Block_Record blockRecord;
        blockRecord.handle = 0x601u;
        blockRecord.name = "TABLE_CELL_BLOCK";
        target.blockRecords.push_back(blockRecord);
        auto* block = new dx_ifaceBlock();
        block->name = blockRecord.name;
        block->parentHandle = blockRecord.handle;
        DRW_Line blockLine;
        blockLine.handle = 0x602u;
        blockLine.basePoint = DRW_Coord(1.0, 2.0, 0.0);
        blockLine.secPoint = DRW_Coord(3.0, 4.0, 0.0);
        block->ent.push_back(new DRW_Line(blockLine));
        DRW_Attdef firstDefinition;
        firstDefinition.handle = 0x603u;
        firstDefinition.parentHandle = blockRecord.handle;
        firstDefinition.tag = "FIRST_TAG";
        firstDefinition.text = "FIRST_DEFAULT";
        block->ent.push_back(new DRW_Attdef(firstDefinition));
        DRW_Attdef secondDefinition;
        secondDefinition.handle = 0x604u;
        secondDefinition.parentHandle = blockRecord.handle;
        secondDefinition.tag = "SECOND_TAG";
        secondDefinition.text = "SECOND_DEFAULT";
        block->ent.push_back(new DRW_Attdef(secondDefinition));
        target.blocks.push_back(block);

        DRW_Block_Record foreignRecord;
        foreignRecord.handle = 0x611u;
        foreignRecord.name = "OTHER_TABLE_CELL_BLOCK";
        target.blockRecords.push_back(foreignRecord);
        auto* foreignBlock = new dx_ifaceBlock();
        foreignBlock->name = foreignRecord.name;
        foreignBlock->parentHandle = foreignRecord.handle;
        DRW_Attdef foreignDefinition;
        foreignDefinition.handle = 0x612u;
        foreignDefinition.parentHandle = foreignRecord.handle;
        foreignDefinition.tag = "FOREIGN_TAG";
        foreignDefinition.text = "FOREIGN_DEFAULT";
        foreignBlock->ent.push_back(new DRW_Attdef(foreignDefinition));
        target.blocks.push_back(foreignBlock);
    };
    dx_data data;
    populateBlockGraph(data);

    DRW_Table table;
    table.handle = 0x610u;
    table.parentHandle = 0x1Fu;
    table.name = "*T_BLOCK_CELL";
    table.m_hasSemanticContent = true;
    table.m_semanticContentComplete = true;
    table.m_horizontalDirection = DRW_Coord(1.0, 0.0, 0.0);
    table.m_content.m_columns.push_back({"", 4.0});
    table.m_content.m_rows.resize(1u);
    table.m_content.m_rows.front().m_height = 2.0;
    DRW_TableCell cell;
    cell.m_type = 2;
    cell.m_blockHandle = 0x601u;
    cell.m_blockScale = 1.5;
    DRW_TableCellContent content;
    content.m_type = 4;
    content.m_handle = 0x601u;
    cell.m_contents.push_back(content);
    DRW_TableCellAttribute firstAttribute;
    firstAttribute.m_attdefHandle = 0x603u;
    firstAttribute.m_index = 0;
    firstAttribute.m_text = "FIRST_VALUE";
    firstAttribute.m_contentIndex = 0u;
    cell.m_attributes.push_back(std::move(firstAttribute));
    DRW_TableCellAttribute secondAttribute;
    secondAttribute.m_attdefHandle = 0x604u;
    secondAttribute.m_index = 1;
    secondAttribute.m_text = "SECOND_VALUE";
    secondAttribute.m_contentIndex = 0u;
    cell.m_attributes.push_back(std::move(secondAttribute));
    table.m_content.m_rows.front().m_cells.push_back(cell);

    dx_iface writer;
    writer.cData = &data;
    writer.currentBlock = data.mBlock;
    writer.addTable(table);
    if (std::filesystem::exists(output)
        || !writer.fileExport(output.string(), DRW::AC1027, binary,
                              &data, false)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("TABLE block-cell export failed");
    }
    dx_data readback;
    dx_iface reader;
    const bool imported = reader.fileImport(output.string(), &readback, false);
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    const auto parsedBlockRecord = std::find_if(
        readback.blockRecords.begin(), readback.blockRecords.end(),
        [](const DRW_Block_Record& record) {
            return record.name == "TABLE_CELL_BLOCK";
        });
    const auto parsedBlock = std::find_if(
        readback.blocks.begin(), readback.blocks.end(),
        [](const dx_ifaceBlock* item) {
            return item != nullptr && item->name == "TABLE_CELL_BLOCK";
        });
    if (!imported || readback.tables.size() != 1u
        || readback.tables.front().m_content.m_rows.size() != 1u
        || readback.tables.front().m_content.m_rows.front().m_cells.size() != 1u
        || parsedBlockRecord == readback.blockRecords.end()
        || parsedBlock == readback.blocks.end())
        return fail("TABLE block-cell output lost its table or block definition");
    const DRW_TableCell& parsedCell =
        readback.tables.front().m_content.m_rows.front().m_cells.front();
    if (parsedCell.m_type != 2 || parsedCell.m_blockHandle == 0u
        || parsedCell.m_blockHandle == 0x601u
        || parsedCell.m_blockHandle != parsedBlockRecord->handle
        || parsedCell.m_blockScale != 1.5
        || parsedCell.m_contents.size() != 1u
        || parsedCell.m_contents.front().m_type != 4
        || parsedCell.m_contents.front().m_handle != parsedCell.m_blockHandle
        || parsedCell.m_attributes.size() != 2u)
        return fail("TABLE group-340 block-cell reference did not follow remapping");
    const auto findAttributeDefinition = [parsedBlock](std::uint32_t handle) {
        return std::find_if((*parsedBlock)->ent.begin(), (*parsedBlock)->ent.end(),
            [handle](const DRW_Entity* entity) {
                return entity != nullptr && entity->eType == DRW::ATTDEF
                    && entity->handle == handle;
            });
    };
    for (std::size_t index = 0; index < parsedCell.m_attributes.size(); ++index) {
        const DRW_TableCellAttribute& attribute = parsedCell.m_attributes[index];
        if (attribute.m_index != static_cast<int>(index)
            || attribute.m_contentIndex != 0u
            || attribute.m_attdefHandle == 0u
            || attribute.m_attdefHandle == (index == 0u ? 0x603u : 0x604u)
            || attribute.m_text != (index == 0u ? "FIRST_VALUE" : "SECOND_VALUE")
            || findAttributeDefinition(attribute.m_attdefHandle)
                == (*parsedBlock)->ent.end())
            return fail("TABLE block-cell attribute values/references did not follow remapping: index="
                + std::to_string(index) + " handle="
                + std::to_string(attribute.m_attdefHandle) + " value="
                + attribute.m_text + " found="
                + std::to_string(findAttributeDefinition(
                    attribute.m_attdefHandle) != (*parsedBlock)->ent.end()));
    }

    const std::filesystem::path rejectedOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-block-cell-reject-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    dx_data unresolvedData;
    populateBlockGraph(unresolvedData);
    dx_iface unresolvedWriter;
    unresolvedWriter.cData = &unresolvedData;
    unresolvedWriter.currentBlock = unresolvedData.mBlock;
    DRW_Table unresolvedTable = table;
    unresolvedTable.handle = 0x620u;
    unresolvedTable.m_content.m_rows.front().m_cells.front()
        .m_attributes.front().m_attdefHandle = 0x607u;
    unresolvedWriter.addTable(unresolvedTable);
    if (std::filesystem::exists(rejectedOutput)
        || unresolvedWriter.fileExport(rejectedOutput.string(), DRW::AC1027,
                                       binary, &unresolvedData, false)
        || std::filesystem::exists(rejectedOutput)) {
        std::filesystem::remove(rejectedOutput, ignored);
        return fail("TABLE writer published a block cell with an unresolved ATTDEF");
    }

    const std::filesystem::path wrongOwnerOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-block-cell-wrong-owner-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    dx_data wrongOwnerData;
    populateBlockGraph(wrongOwnerData);
    dx_iface wrongOwnerWriter;
    wrongOwnerWriter.cData = &wrongOwnerData;
    wrongOwnerWriter.currentBlock = wrongOwnerData.mBlock;
    DRW_Table wrongOwnerTable = table;
    wrongOwnerTable.handle = 0x621u;
    wrongOwnerTable.m_content.m_rows.front().m_cells.front()
        .m_attributes.front().m_attdefHandle = 0x612u;
    wrongOwnerWriter.addTable(wrongOwnerTable);
    if (std::filesystem::exists(wrongOwnerOutput)
        || wrongOwnerWriter.fileExport(wrongOwnerOutput.string(),
                                       DRW::AC1027, binary,
                                       &wrongOwnerData, false)
        || std::filesystem::exists(wrongOwnerOutput)) {
        std::filesystem::remove(wrongOwnerOutput, ignored);
        return fail("TABLE writer published a block-cell attribute from another block");
    }

    const std::filesystem::path wrongContentOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-block-cell-wrong-content-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    dx_data wrongContentData;
    populateBlockGraph(wrongContentData);
    dx_iface wrongContentWriter;
    wrongContentWriter.cData = &wrongContentData;
    wrongContentWriter.currentBlock = wrongContentData.mBlock;
    DRW_Table wrongContentTable = table;
    wrongContentTable.handle = 0x622u;
    wrongContentTable.m_content.m_rows.front().m_cells.front()
        .m_attributes.front().m_contentIndex = 1u;
    wrongContentWriter.addTable(wrongContentTable);
    if (std::filesystem::exists(wrongContentOutput)
        || wrongContentWriter.fileExport(wrongContentOutput.string(),
                                         DRW::AC1027, binary,
                                         &wrongContentData, false)
        || std::filesystem::exists(wrongContentOutput)) {
        std::filesystem::remove(wrongContentOutput, ignored);
        return fail("TABLE writer published a single-content block attribute with an invalid content index");
    }
    return true;
}

void populateMalformedTableStyleGraph(dx_data& malformed) {
    populateTableStyleGraph(malformed);
    malformed.tableStyles.front().m_horizontalCellMargin = 0.06;
    malformed.tableStyles.front().m_verticalCellMargin = 0.06;
    malformed.dictionaries.front().m_entries.push_back(
        {"DUPLICATE_TEXT_CMC_NAME", 0x521u});
    malformed.dictionaries.front().m_entries.push_back(
        {"DUPLICATE_FILL_CMC_BOOK", 0x522u});
    malformed.dictionaries.front().m_entries.push_back(
        {"FOLLOWING_SENTINEL", 0x523u});
    malformed.dictionaries.front().m_entries.push_back(
        {"DUPLICATE_FLOW_DIRECTION", 0x524u});
    malformed.dictionaries.front().m_entries.push_back(
        {"INVALID_HEADER_SUPPRESSION", 0x525u});
    malformed.dictionaries.front().m_entries.push_back(
        {"INVALID_FLOW_DIRECTION", 0x526u});
    malformed.dictionaries.front().m_entries.push_back(
        {"DUPLICATE_CLASS_VERSION", 0x528u});
    malformed.dictionaries.front().m_entries.push_back(
        {"INVALID_DATA_TYPE", 0x52Au});
    malformed.dictionaries.front().m_entries.push_back(
        {"INVALID_UNIT_TYPE", 0x52Bu});
    malformed.dictionaries.front().m_entries.push_back(
        {"CORE_FIELDS_SENTINEL", 0x529u});
    DRW_TableStyle duplicateTextNameStyle;
    duplicateTextNameStyle.handle = 0x521u;
    duplicateTextNameStyle.parentHandle = 0x700u;
    duplicateTextNameStyle.m_name = "Generated duplicate text CMC name";
    duplicateTextNameStyle.m_horizontalCellMargin = 0.06;
    duplicateTextNameStyle.m_verticalCellMargin = 0.06;
    malformed.tableStyles.push_back(duplicateTextNameStyle);
    DRW_TableStyle duplicateFillBookStyle;
    duplicateFillBookStyle.handle = 0x522u;
    duplicateFillBookStyle.parentHandle = 0x700u;
    duplicateFillBookStyle.m_name = "Generated duplicate fill CMC book";
    duplicateFillBookStyle.m_horizontalCellMargin = 0.06;
    duplicateFillBookStyle.m_verticalCellMargin = 0.06;
    malformed.tableStyles.push_back(duplicateFillBookStyle);
    DRW_TableStyle malformedSentinel;
    malformedSentinel.handle = 0x523u;
    malformedSentinel.parentHandle = 0x700u;
    malformedSentinel.m_name = "Following table style sentinel";
    malformed.tableStyles.push_back(malformedSentinel);
    DRW_TableStyle duplicateFlowStyle;
    duplicateFlowStyle.handle = 0x524u;
    duplicateFlowStyle.parentHandle = 0x700u;
    duplicateFlowStyle.m_name = "Duplicate flow direction";
    duplicateFlowStyle.m_flowDirection = 1;
    duplicateFlowStyle.m_horizontalCellMargin = 0.06;
    duplicateFlowStyle.m_verticalCellMargin = 0.06;
    malformed.tableStyles.push_back(duplicateFlowStyle);
    DRW_TableStyle invalidHeaderSuppressionStyle;
    invalidHeaderSuppressionStyle.handle = 0x525u;
    invalidHeaderSuppressionStyle.parentHandle = 0x700u;
    invalidHeaderSuppressionStyle.m_name = "Invalid header suppression";
    invalidHeaderSuppressionStyle.m_headerSuppressed = true;
    invalidHeaderSuppressionStyle.m_horizontalCellMargin = 0.06;
    invalidHeaderSuppressionStyle.m_verticalCellMargin = 0.06;
    malformed.tableStyles.push_back(invalidHeaderSuppressionStyle);
    DRW_TableStyle invalidFlowDirectionStyle;
    invalidFlowDirectionStyle.handle = 0x526u;
    invalidFlowDirectionStyle.parentHandle = 0x700u;
    invalidFlowDirectionStyle.m_name = "Invalid flow direction";
    invalidFlowDirectionStyle.m_flowDirection = 2;
    invalidFlowDirectionStyle.m_horizontalCellMargin = 0.06;
    invalidFlowDirectionStyle.m_verticalCellMargin = 0.06;
    malformed.tableStyles.push_back(invalidFlowDirectionStyle);
    DRW_TableStyle duplicateClassVersionStyle;
    duplicateClassVersionStyle.handle = 0x528u;
    duplicateClassVersionStyle.parentHandle = 0x700u;
    duplicateClassVersionStyle.m_name = "Duplicate class version";
    duplicateClassVersionStyle.m_horizontalCellMargin = 0.06;
    duplicateClassVersionStyle.m_verticalCellMargin = 0.06;
    malformed.tableStyles.push_back(duplicateClassVersionStyle);
    DRW_TableStyle invalidDataTypeStyle;
    invalidDataTypeStyle.handle = 0x52Au;
    invalidDataTypeStyle.parentHandle = 0x700u;
    invalidDataTypeStyle.m_name = "Invalid data type";
    invalidDataTypeStyle.m_horizontalCellMargin = 0.06;
    invalidDataTypeStyle.m_verticalCellMargin = 0.06;
    malformed.tableStyles.push_back(invalidDataTypeStyle);
    DRW_TableStyle invalidUnitTypeStyle;
    invalidUnitTypeStyle.handle = 0x52Bu;
    invalidUnitTypeStyle.parentHandle = 0x700u;
    invalidUnitTypeStyle.m_name = "Invalid unit type";
    invalidUnitTypeStyle.m_horizontalCellMargin = 0.06;
    invalidUnitTypeStyle.m_verticalCellMargin = 0.06;
    malformed.tableStyles.push_back(invalidUnitTypeStyle);
    DRW_TableStyle coreFieldsSentinel;
    coreFieldsSentinel.handle = 0x529u;
    coreFieldsSentinel.parentHandle = 0x700u;
    coreFieldsSentinel.m_name = "Core fields following sentinel";
    malformed.tableStyles.push_back(coreFieldsSentinel);
    DRW_RawDxfObject& malformedRaw = malformed.rawTableStyles.front();
    malformedRaw.groups.clear();
    malformedRaw.rawValues.clear();
    const auto malformedString = [&malformedRaw](int code,
                                                  const char* value) {
        malformedRaw.groups.emplace_back(code, std::string(value));
        malformedRaw.rawValues.emplace_back(value);
    };
    const auto malformedInteger = [&malformedRaw](int code,
                                                   std::int32_t value) {
        malformedRaw.groups.emplace_back(code, value);
        malformedRaw.rawValues.emplace_back(std::to_string(value));
    };
    const auto malformedDouble = [&malformedRaw](int code, double value) {
        malformedRaw.groups.emplace_back(code, value);
        malformedRaw.rawValues.emplace_back(std::to_string(value));
    };
    malformedString(5, "520");
    malformedString(330, "700");
    malformedString(100, "AcDbTableStyle");
    malformedInteger(280, 0);
    malformedString(3, "Generated table style description");
    malformedInteger(70, 0);
    malformedInteger(71, 0);
    malformedDouble(40, 0.06);
    malformedDouble(41, 0.06);
    malformedInteger(280, 0);
    malformedInteger(281, 0);
    // An incomplete first row must remain raw-only, without preventing the
    // following well-formed TABLESTYLE object from reaching its callback.
    malformedString(7, "TABLE_FONT");
    malformedDouble(140, 2.0);
    malformedRaw.hasRawValues = true;

    DRW_RawDxfObject duplicateTextNameRaw;
    duplicateTextNameRaw.name = "TABLESTYLE";
    duplicateTextNameRaw.handle = duplicateTextNameStyle.handle;
    duplicateTextNameRaw.parentHandle = duplicateTextNameStyle.parentHandle;
    duplicateTextNameRaw.m_version = DRW::AC1027;
    duplicateTextNameRaw.groups = {
        DRW_Variant(5, std::string("521")),
        DRW_Variant(330, std::string("700")),
        DRW_Variant(100, std::string("AcDbTableStyle")),
        DRW_Variant(280, std::int32_t(0)),
        DRW_Variant(3, duplicateTextNameStyle.m_name),
        DRW_Variant(70, std::int32_t(0)),
        DRW_Variant(71, std::int32_t(0)),
        DRW_Variant(40, 0.06),
        DRW_Variant(41, 0.06),
        DRW_Variant(280, std::int32_t(0)),
        DRW_Variant(281, std::int32_t(0)),
        DRW_Variant(7, std::string("TABLE_FONT")),
        DRW_Variant(140, 2.0),
        DRW_Variant(170, std::int32_t(2)),
        DRW_Variant(62, std::int32_t(17)),
        DRW_Variant(430, std::string("First text color name")),
        DRW_Variant(430, std::string("Duplicate text color name")),
        DRW_Variant(63, std::int32_t(23)),
        DRW_Variant(283, std::int32_t(1))};
    duplicateTextNameRaw.rawValues = {
        "521", "700", "AcDbTableStyle", "0",
        duplicateTextNameStyle.m_name, "0", "0", "0.06", "0.06", "0",
        "0", "TABLE_FONT", "2", "2", "17", "First text color name",
        "Duplicate text color name", "23", "1"};
    duplicateTextNameRaw.hasRawValues = true;
    malformed.rawTableStyles.push_back(std::move(duplicateTextNameRaw));

    DRW_RawDxfObject duplicateFillBookRaw;
    duplicateFillBookRaw.name = "TABLESTYLE";
    duplicateFillBookRaw.handle = duplicateFillBookStyle.handle;
    duplicateFillBookRaw.parentHandle = duplicateFillBookStyle.parentHandle;
    duplicateFillBookRaw.m_version = DRW::AC1027;
    duplicateFillBookRaw.groups = {
        DRW_Variant(5, std::string("522")),
        DRW_Variant(330, std::string("700")),
        DRW_Variant(100, std::string("AcDbTableStyle")),
        DRW_Variant(280, std::int32_t(0)),
        DRW_Variant(3, duplicateFillBookStyle.m_name),
        DRW_Variant(70, std::int32_t(0)),
        DRW_Variant(71, std::int32_t(0)),
        DRW_Variant(40, 0.06),
        DRW_Variant(41, 0.06),
        DRW_Variant(280, std::int32_t(0)),
        DRW_Variant(281, std::int32_t(0)),
        DRW_Variant(7, std::string("TABLE_FONT")),
        DRW_Variant(140, 2.0),
        DRW_Variant(170, std::int32_t(3)),
        DRW_Variant(62, std::int32_t(19)),
        DRW_Variant(63, std::int32_t(22)),
        DRW_Variant(430, std::string("Fill color name")),
        DRW_Variant(431, std::string("First color book")),
        DRW_Variant(431, std::string("Duplicate color book")),
        DRW_Variant(283, std::int32_t(0))};
    duplicateFillBookRaw.rawValues = {
        "522", "700", "AcDbTableStyle", "0",
        duplicateFillBookStyle.m_name, "0", "0", "0.06", "0.06", "0",
        "0", "TABLE_FONT", "2", "3", "19", "22", "Fill color name",
        "First color book", "Duplicate color book", "0"};
    duplicateFillBookRaw.hasRawValues = true;
    malformed.rawTableStyles.push_back(std::move(duplicateFillBookRaw));

    DRW_RawDxfObject malformedSentinelRaw;
    malformedSentinelRaw.name = "TABLESTYLE";
    malformedSentinelRaw.handle = malformedSentinel.handle;
    malformedSentinelRaw.parentHandle = malformedSentinel.parentHandle;
    malformedSentinelRaw.m_version = DRW::AC1027;
    malformedSentinelRaw.groups = {
        DRW_Variant(5, std::string("523")),
        DRW_Variant(330, std::string("700")),
        DRW_Variant(100, std::string("AcDbTableStyle")),
        DRW_Variant(3, malformedSentinel.m_name)};
    malformedSentinelRaw.rawValues = {
        "523", "700", "AcDbTableStyle", malformedSentinel.m_name};
    malformedSentinelRaw.hasRawValues = true;
    malformed.rawTableStyles.push_back(std::move(malformedSentinelRaw));

    const auto makeInvalidCoreRaw = [](
            const std::string& handle, std::uint32_t handleValue,
            const std::string& name, int flowDirection,
            bool duplicateFlowDirection,
            int headerSuppressed) {
        DRW_RawDxfObject rawStyle;
        rawStyle.name = "TABLESTYLE";
        rawStyle.handle = handleValue;
        rawStyle.parentHandle = 0x700u;
        rawStyle.m_version = DRW::AC1027;
        rawStyle.groups = {
            DRW_Variant(5, handle),
            DRW_Variant(330, std::string("700")),
            DRW_Variant(100, std::string("AcDbTableStyle")),
            DRW_Variant(280, std::int32_t(0)),
            DRW_Variant(3, name),
            DRW_Variant(70, std::int32_t(flowDirection))};
        rawStyle.rawValues = {
            handle, "700", "AcDbTableStyle", "0", name,
            std::to_string(flowDirection)};
        if (duplicateFlowDirection) {
            rawStyle.groups.emplace_back(70, std::int32_t(1));
            rawStyle.rawValues.emplace_back("1");
        }
        rawStyle.groups.emplace_back(71, std::int32_t(0));
        rawStyle.groups.emplace_back(40, 0.06);
        rawStyle.groups.emplace_back(41, 0.06);
        rawStyle.groups.emplace_back(280, std::int32_t(0));
        rawStyle.groups.emplace_back(281, std::int32_t(headerSuppressed));
        rawStyle.rawValues.emplace_back("0");
        rawStyle.rawValues.emplace_back("0.06");
        rawStyle.rawValues.emplace_back("0.06");
        rawStyle.rawValues.emplace_back("0");
        rawStyle.rawValues.emplace_back(std::to_string(headerSuppressed));
        rawStyle.hasRawValues = true;
        return rawStyle;
    };
    malformed.rawTableStyles.push_back(makeInvalidCoreRaw(
        "524", duplicateFlowStyle.handle, duplicateFlowStyle.m_name,
        0, true, 0));
    malformed.rawTableStyles.push_back(makeInvalidCoreRaw(
        "525", invalidHeaderSuppressionStyle.handle,
        invalidHeaderSuppressionStyle.m_name, 0, false, 2));
    malformed.rawTableStyles.push_back(makeInvalidCoreRaw(
        "526", invalidFlowDirectionStyle.handle,
        invalidFlowDirectionStyle.m_name, 2, false, 0));
    DRW_RawDxfObject duplicateClassVersionRaw;
    duplicateClassVersionRaw.name = "TABLESTYLE";
    duplicateClassVersionRaw.handle = duplicateClassVersionStyle.handle;
    duplicateClassVersionRaw.parentHandle =
        duplicateClassVersionStyle.parentHandle;
    duplicateClassVersionRaw.m_version = DRW::AC1027;
    duplicateClassVersionRaw.groups = {
        DRW_Variant(5, std::string("528")),
        DRW_Variant(330, std::string("700")),
        DRW_Variant(100, std::string("AcDbTableStyle")),
        DRW_Variant(280, std::int32_t(0)),
        DRW_Variant(280, std::int32_t(0)),
        DRW_Variant(3, duplicateClassVersionStyle.m_name),
        DRW_Variant(70, std::int32_t(0)),
        DRW_Variant(71, std::int32_t(0)),
        DRW_Variant(40, 0.06),
        DRW_Variant(41, 0.06),
        DRW_Variant(280, std::int32_t(0)),
        DRW_Variant(281, std::int32_t(0))};
    duplicateClassVersionRaw.rawValues = {
        "528", "700", "AcDbTableStyle", "0", "0",
        duplicateClassVersionStyle.m_name, "0", "0", "0.06", "0.06",
        "0", "0"};
    duplicateClassVersionRaw.hasRawValues = true;
    malformed.rawTableStyles.push_back(std::move(duplicateClassVersionRaw));
    DRW_RawDxfObject invalidDataTypeRaw;
    invalidDataTypeRaw.name = "TABLESTYLE";
    invalidDataTypeRaw.handle = invalidDataTypeStyle.handle;
    invalidDataTypeRaw.parentHandle = invalidDataTypeStyle.parentHandle;
    invalidDataTypeRaw.m_version = DRW::AC1027;
    invalidDataTypeRaw.groups = {
        DRW_Variant(5, std::string("52A")),
        DRW_Variant(330, std::string("700")),
        DRW_Variant(100, std::string("AcDbTableStyle")),
        DRW_Variant(280, std::int32_t(0)),
        DRW_Variant(3, invalidDataTypeStyle.m_name),
        DRW_Variant(70, std::int32_t(0)),
        DRW_Variant(71, std::int32_t(0)),
        DRW_Variant(40, 0.06),
        DRW_Variant(41, 0.06),
        DRW_Variant(280, std::int32_t(0)),
        DRW_Variant(281, std::int32_t(0)),
        DRW_Variant(7, std::string("TABLE_FONT")),
        DRW_Variant(140, 2.0),
        DRW_Variant(170, std::int32_t(2)),
        DRW_Variant(62, std::int32_t(17)),
        DRW_Variant(63, std::int32_t(23)),
        DRW_Variant(283, std::int32_t(0)),
        DRW_Variant(90, std::int32_t(3)),
        DRW_Variant(91, std::int32_t(0))};
    invalidDataTypeRaw.rawValues = {
        "52A", "700", "AcDbTableStyle", "0", invalidDataTypeStyle.m_name,
        "0", "0", "0.06", "0.06", "0", "0", "TABLE_FONT", "2",
        "2", "17", "23", "0", "3", "0"};
    invalidDataTypeRaw.hasRawValues = true;
    malformed.rawTableStyles.push_back(std::move(invalidDataTypeRaw));
    DRW_RawDxfObject invalidUnitTypeRaw =
        malformed.rawTableStyles.back();
    invalidUnitTypeRaw.handle = invalidUnitTypeStyle.handle;
    invalidUnitTypeRaw.groups[0] =
        DRW_Variant(5, std::string("52B"));
    invalidUnitTypeRaw.groups[4] =
        DRW_Variant(3, invalidUnitTypeStyle.m_name);
    invalidUnitTypeRaw.groups[17] = DRW_Variant(90, std::int32_t(4));
    invalidUnitTypeRaw.groups[18] = DRW_Variant(91, std::int32_t(3));
    invalidUnitTypeRaw.rawValues[0] = "52B";
    invalidUnitTypeRaw.rawValues[4] = invalidUnitTypeStyle.m_name;
    invalidUnitTypeRaw.rawValues[17] = "4";
    invalidUnitTypeRaw.rawValues[18] = "3";
    malformed.rawTableStyles.push_back(std::move(invalidUnitTypeRaw));
    DRW_RawDxfObject coreFieldsSentinelRaw;
    coreFieldsSentinelRaw.name = "TABLESTYLE";
    coreFieldsSentinelRaw.handle = coreFieldsSentinel.handle;
    coreFieldsSentinelRaw.parentHandle = coreFieldsSentinel.parentHandle;
    coreFieldsSentinelRaw.m_version = DRW::AC1027;
    coreFieldsSentinelRaw.groups = {
        DRW_Variant(5, std::string("529")),
        DRW_Variant(330, std::string("700")),
        DRW_Variant(100, std::string("AcDbTableStyle")),
        DRW_Variant(3, coreFieldsSentinel.m_name)};
    coreFieldsSentinelRaw.rawValues = {
        "529", "700", "AcDbTableStyle", coreFieldsSentinel.m_name};
    coreFieldsSentinelRaw.hasRawValues = true;
    malformed.rawTableStyles.push_back(std::move(coreFieldsSentinelRaw));

}

bool tableStyleMalformedRawAndDivergentControls(
        bool binary, const std::filesystem::path& malformedOutput,
        const std::filesystem::path& divergentOutput,
        const std::filesystem::path& rejectedOutput, dx_data& readback) {
    std::error_code ignored;
    dx_data malformed;
    populateMalformedTableStyleGraph(malformed);

    DRW_Table malformedTable = makeTextTableControl();
    malformedTable.handle = 0x511u;
    malformedTable.m_tableStyleHandle = 0x520u;
    malformedTable.m_content.m_tableStyleHandle = 0x520u;
    dx_iface malformedWriter;
    malformedWriter.cData = &malformed;
    malformedWriter.currentBlock = malformed.mBlock;
    malformedWriter.addTable(malformedTable);
    if (std::filesystem::exists(malformedOutput)
        || !malformedWriter.fileExport(malformedOutput.string(),
                                       DRW::AC1027, binary,
                                       &malformed, false)) {
        std::filesystem::remove(malformedOutput, ignored);
        return fail("malformed TABLESTYLE row control export failed");
    }
    dx_data malformedReadback;
    dx_iface malformedReader;
    std::vector<std::pair<std::string, std::string>> malformedOrder;
    const bool malformedImported = malformedReader.fileImport(
        malformedOutput.string(), &malformedReadback, false);
    const bool malformedOrderRead = readDxfObjectsRecordOrder(
        malformedOutput, binary, malformedOrder);
    std::filesystem::remove(malformedOutput, ignored);
    std::vector<std::uint32_t> emittedMalformedStyleHandles;
    emittedMalformedStyleHandles.reserve(
        malformedReadback.rawTableStyles.size());
    std::unordered_set<std::uint32_t> uniqueMalformedStyleHandles;
    for (const DRW_RawDxfObject& raw : malformedReadback.rawTableStyles) {
        if (raw.handle == 0u || raw.handle == DRW::NoHandle
            || !uniqueMalformedStyleHandles.insert(raw.handle).second)
            return fail("TABLESTYLE output identities are missing or duplicated");
        emittedMalformedStyleHandles.push_back(raw.handle);
    }
    const auto emittedMalformedHandle = [&emittedMalformedStyleHandles](
            std::size_t sourceIndex) {
        return sourceIndex < emittedMalformedStyleHandles.size()
            ? emittedMalformedStyleHandles[sourceIndex] : 0u;
    };
    const auto malformedStyleIndex = [&malformedOrder](
            const std::string& handle) {
        const auto found = std::find_if(
            malformedOrder.begin(), malformedOrder.end(),
            [handle](const auto& item) {
                return item.first == "TABLESTYLE" && item.second == handle;
            });
        return found == malformedOrder.end() ? malformedOrder.size()
            : static_cast<std::size_t>(std::distance(
                  malformedOrder.begin(), found));
    };
    const std::size_t malformedFirstIndex = malformedStyleIndex(
        std::to_string(emittedMalformedHandle(0u)));
    const std::size_t duplicateTextNameIndex = malformedStyleIndex(
        std::to_string(emittedMalformedHandle(1u)));
    const std::size_t duplicateFillBookIndex = malformedStyleIndex(
        std::to_string(emittedMalformedHandle(2u)));
    const std::size_t malformedSentinelIndex = malformedStyleIndex(
        std::to_string(emittedMalformedHandle(3u)));
    const std::size_t duplicateFlowIndex = malformedStyleIndex(
        std::to_string(emittedMalformedHandle(4u)));
    const std::size_t invalidHeaderSuppressionIndex = malformedStyleIndex(
        std::to_string(emittedMalformedHandle(5u)));
    const std::size_t invalidFlowDirectionIndex = malformedStyleIndex(
        std::to_string(emittedMalformedHandle(6u)));
    const std::size_t duplicateClassVersionIndex = malformedStyleIndex(
        std::to_string(emittedMalformedHandle(7u)));
    const std::size_t invalidDataTypeIndex = malformedStyleIndex(
        std::to_string(emittedMalformedHandle(8u)));
    const std::size_t invalidUnitTypeIndex = malformedStyleIndex(
        std::to_string(emittedMalformedHandle(9u)));
    const std::size_t coreFieldsSentinelIndex = malformedStyleIndex(
        std::to_string(emittedMalformedHandle(10u)));
    if (!malformedImported || !malformedOrderRead
        || malformedReadback.rawTableStyles.size() != 11u
        || malformedReadback.tableStyles.size() != 2u
        || malformedReadback.tableStyles.front().handle
            != emittedMalformedHandle(3u)
        || malformedReadback.tableStyles.back().handle
            != emittedMalformedHandle(10u)
        || malformedFirstIndex == malformedOrder.size()
        || duplicateTextNameIndex == malformedOrder.size()
        || duplicateFillBookIndex == malformedOrder.size()
        || malformedSentinelIndex == malformedOrder.size()
        || duplicateFlowIndex == malformedOrder.size()
        || invalidHeaderSuppressionIndex == malformedOrder.size()
        || invalidFlowDirectionIndex == malformedOrder.size()
        || duplicateClassVersionIndex == malformedOrder.size()
        || invalidDataTypeIndex == malformedOrder.size()
        || invalidUnitTypeIndex == malformedOrder.size()
        || coreFieldsSentinelIndex == malformedOrder.size()
        || duplicateTextNameIndex <= malformedFirstIndex
        || duplicateFillBookIndex <= duplicateTextNameIndex
        || malformedSentinelIndex <= duplicateFillBookIndex
        || duplicateFlowIndex <= malformedSentinelIndex
        || invalidHeaderSuppressionIndex <= duplicateFlowIndex
        || invalidFlowDirectionIndex <= invalidHeaderSuppressionIndex
        || duplicateClassVersionIndex <= invalidFlowDirectionIndex
        || invalidDataTypeIndex <= duplicateClassVersionIndex
        || invalidUnitTypeIndex <= invalidDataTypeIndex
        || coreFieldsSentinelIndex <= invalidUnitTypeIndex)
        return fail("incomplete TABLESTYLE callback/sentinel mismatch: imported="
            + std::to_string(malformedImported)
            + " order=" + std::to_string(malformedOrderRead)
            + " raw=" + std::to_string(malformedReadback.rawTableStyles.size())
            + " typed=" + std::to_string(malformedReadback.tableStyles.size())
            + " orderCount=" + std::to_string(malformedOrder.size())
            + " firstIndex=" + std::to_string(malformedFirstIndex)
            + " duplicateTextNameIndex="
            + std::to_string(duplicateTextNameIndex)
            + " duplicateFillBookIndex="
            + std::to_string(duplicateFillBookIndex)
            + " duplicateFlowIndex=" + std::to_string(duplicateFlowIndex)
            + " invalidHeaderSuppressionIndex="
            + std::to_string(invalidHeaderSuppressionIndex)
            + " invalidFlowDirectionIndex="
            + std::to_string(invalidFlowDirectionIndex)
            + " duplicateClassVersionIndex="
            + std::to_string(duplicateClassVersionIndex)
            + " coreFieldsSentinelIndex="
            + std::to_string(coreFieldsSentinelIndex)
            + " sentinelIndex=" + std::to_string(malformedSentinelIndex)
            + " order0=" + (malformedOrder.empty()
                ? std::string("none")
                : malformedOrder[0].first + ":" + malformedOrder[0].second)
            + " order1=" + (malformedOrder.size() < 2u
                ? std::string("none")
                : malformedOrder[1].first + ":" + malformedOrder[1].second)
            + " order2=" + (malformedOrder.size() < 3u
                ? std::string("none")
                : malformedOrder[2].first + ":" + malformedOrder[2].second)
            + " order3=" + (malformedOrder.size() < 4u
                ? std::string("none")
                : malformedOrder[3].first + ":" + malformedOrder[3].second)
            + " order4=" + (malformedOrder.size() < 5u
                ? std::string("none")
                : malformedOrder[4].first + ":" + malformedOrder[4].second)
            + " firstTyped=" + (malformedReadback.tableStyles.empty()
                ? std::string("none")
                : std::to_string(malformedReadback.tableStyles.front().handle))
            + " firstRaw=" + (malformedReadback.rawTableStyles.empty()
                ? std::string("none")
                : std::to_string(malformedReadback.rawTableStyles.front().handle))
            + " lastRaw=" + (malformedReadback.rawTableStyles.empty()
                ? std::string("none")
                : std::to_string(malformedReadback.rawTableStyles.back().handle)));

    if (std::filesystem::exists(divergentOutput))
        return fail("TABLESTYLE typed-divergence scratch path already exists");
    // Finite height edits are already supported and tested above. CMC source
    // flags have no qualified raw overlay and must still refuse atomically.
    readback.tableStyles.front().m_rowStyles.front().m_textColorCmc.m_flags = 1;
    {
        std::ofstream existing(divergentOutput,
                               std::ios::binary | std::ios::trunc);
        existing << "existing typed-divergence destination\n";
    }
    dx_iface divergentWriter;
    divergentWriter.cData = &readback;
    divergentWriter.currentBlock = readback.mBlock;
    const bool divergentExported = divergentWriter.fileExport(
        divergentOutput.string(), DRW::AC1027, binary, &readback, false);
    std::ifstream divergentInput(divergentOutput, std::ios::binary);
    const std::string divergentContents(
        (std::istreambuf_iterator<char>(divergentInput)),
        std::istreambuf_iterator<char>());
    std::filesystem::remove(divergentOutput, ignored);
    if (divergentExported
        || divergentContents != "existing typed-divergence destination\n")
        return fail("DXF-origin TABLESTYLE raw write ignored unsupported typed CMC state");

    dx_data invalid;
    populateTableStyleGraph(invalid);
    DRW_Table invalidTable = makeTextTableControl();
    invalidTable.handle = 0x511u;
    invalidTable.m_tableStyleHandle = 0x520u;
    invalidTable.m_content.m_tableStyleHandle = 0x520u;
    dx_iface invalidWriter;
    invalidWriter.cData = &invalid;
    invalidWriter.currentBlock = invalid.mBlock;
    invalidWriter.addTable(invalidTable);
    DRW_RawDxfObject& invalidRaw = invalid.rawTableStyles.front();
    invalidRaw.groups.emplace_back(340, std::string("999"));
    invalidRaw.rawValues.emplace_back("999");
    {
        std::ofstream existing(rejectedOutput,
                               std::ios::binary | std::ios::trunc);
        existing << "existing TABLESTYLE destination\n";
    }
    if (invalidWriter.fileExport(rejectedOutput.string(), DRW::AC1027,
                                 binary, &invalid, false)) {
        std::filesystem::remove(rejectedOutput, ignored);
        return fail("unresolved nested TABLESTYLE handle group was accepted");
    }
    std::ifstream preservedInput(rejectedOutput, std::ios::binary);
    const std::string preserved((std::istreambuf_iterator<char>(preservedInput)),
                                std::istreambuf_iterator<char>());
    std::filesystem::remove(rejectedOutput, ignored);
    if (preserved != "existing TABLESTYLE destination\n")
        return fail("nested TABLESTYLE raw-net refusal replaced the destination");
    return true;
}
}
