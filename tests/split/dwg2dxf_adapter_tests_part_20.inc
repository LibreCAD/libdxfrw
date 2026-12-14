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
template <typename Export, typename CheckWire, typename CheckReadback, typename SetColors>
bool verifyTableScalarOverrideRefusals(
    dx_data& data, const std::filesystem::path& output,
    const Export& exportCurrent, const CheckWire& checkWire,
    const CheckReadback& checkReadback, const SetColors& setRowColorProfile) {
    const std::string sentinel = "preserve-existing-destination";
    {
        std::ofstream stream(output, std::ios::binary | std::ios::trunc);
        stream.write(sentinel.data(),
                     static_cast<std::streamsize>(sentinel.size()));
        if (!stream.good())
            return fail("TABLE scalar override sentinel could not be written");
    }
    DRW_Textstyle duplicateStyle;
    duplicateStyle.handle = 0xA904u;
    duplicateStyle.name = "TABLE_TITLE";
    data.textStyles.push_back(duplicateStyle);
    if (exportCurrent())
        return fail("ambiguous TABLE row STYLE name was emitted");
    {
        std::ifstream stream(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(stream)),
                                   std::istreambuf_iterator<char>());
        if (!stream.good() && !stream.eof())
            return fail("TABLE duplicate STYLE sentinel could not be read");
        if (contents != sentinel)
            return fail("ambiguous TABLE row STYLE replaced the destination");
    }
    data.textStyles.pop_back();
    if (!exportCurrent() || !checkWire() || !checkReadback())
        return fail("TABLE duplicate STYLE corrected retry failed");
    {
        std::ofstream stream(output, std::ios::binary | std::ios::trunc);
        stream.write(sentinel.data(),
                     static_cast<std::streamsize>(sentinel.size()));
        if (!stream.good())
            return fail("TABLE unresolved STYLE sentinel could not be written");
    }
    data.tables.front().m_tableRowTextStyleHandles[1] = 0xFFFFu;
    if (exportCurrent())
        return fail("unresolved TABLE row STYLE handle was emitted");
    {
        std::ifstream stream(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(stream)),
                                   std::istreambuf_iterator<char>());
        if (!stream.good() && !stream.eof())
            return fail("TABLE unresolved STYLE sentinel could not be read");
        if (contents != sentinel)
            return fail("unresolved TABLE row STYLE replaced the destination");
    }
    data.tables.front().m_tableRowTextStyleHandles[1] = 0xA902u;
    if (!exportCurrent() || !checkWire() || !checkReadback())
        return fail("TABLE unresolved STYLE corrected retry failed");
    {
        std::ofstream stream(output, std::ios::binary | std::ios::trunc);
        stream.write(sentinel.data(),
                     static_cast<std::streamsize>(sentinel.size()));
        if (!stream.good())
            return fail("TABLE invalid row-height sentinel could not be written");
    }
    data.tables.front().m_tableRowHeightOverrides[0] =
        std::numeric_limits<double>::infinity();
    if (exportCurrent())
        return fail("non-finite TABLE row height was emitted");
    {
        std::ifstream stream(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(stream)),
                                   std::istreambuf_iterator<char>());
        if (!stream.good() && !stream.eof())
            return fail("TABLE invalid row-height sentinel could not be read");
        if (contents != sentinel)
            return fail("non-finite TABLE row height replaced the destination");
    }
    data.tables.front().m_tableRowHeightOverrides[0] = 0.0;
    if (!exportCurrent() || !checkWire() || !checkReadback())
        return fail("TABLE row-height corrected retry failed");
    {
        std::ofstream stream(output, std::ios::binary | std::ios::trunc);
        stream.write(sentinel.data(),
                     static_cast<std::streamsize>(sentinel.size()));
        if (!stream.good())
            return fail("TABLE border override sentinel could not be written");
    }
    data.tables.front().m_borderColorOverrideFlags = 1u;
    if (exportCurrent())
        return fail("unmodeled TABLE border color override mask was emitted");
    {
        std::ifstream stream(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(stream)),
                                   std::istreambuf_iterator<char>());
        if (!stream.good() && !stream.eof())
            return fail("TABLE scalar override sentinel could not be read");
        if (contents != sentinel)
            return fail("unmodeled TABLE border color mask replaced the destination");
    }
    data.tables.front().m_borderColorOverrideFlags = 0u;
    if (!exportCurrent() || !checkWire() || !checkReadback())
        return fail("TABLE scalar override same-adapter corrected retry failed");

    {
        std::ofstream stream(output, std::ios::binary | std::ios::trunc);
        stream.write(sentinel.data(),
                     static_cast<std::streamsize>(sentinel.size()));
        if (!stream.good())
            return fail("TABLE unsupported CMC sentinel could not be written");
    }
    data.tables.front().m_tableRowTextColors[0].method = 0xC2u;
    data.tables.front().m_tableRowTextColors[0].index = 256u;
    data.tables.front().m_tableRowTextColors[0].rgb24 = 0x00123456;
    data.tables.front().m_tableRowTextColors[0].hasRgbColor = true;
    if (exportCurrent())
        return fail("unsupported TABLE true-color CMC was emitted");
    {
        std::ifstream stream(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(stream)),
                                   std::istreambuf_iterator<char>());
        if (!stream.good() && !stream.eof())
            return fail("TABLE unsupported CMC sentinel could not be read");
        if (contents != sentinel)
            return fail("unsupported TABLE CMC replaced the destination");
    }
    setRowColorProfile(data.tables.front());
    if (!exportCurrent() || !checkWire() || !checkReadback())
        return fail("TABLE unsupported CMC corrected retry failed");

    {
        std::ofstream stream(output, std::ios::binary | std::ios::trunc);
        stream.write(sentinel.data(),
                     static_cast<std::streamsize>(sentinel.size()));
        if (!stream.good())
            return fail("TABLE row-height override sentinel could not be written");
    }
    // Force the writer to exercise its fail-closed border metadata guard.
    data.tables.front().m_tableOverrideFlags |= 0x007FC000u;
    data.tables.front().m_tableRowHeightOverrides[0] = 3.5;
    data.tables.front().m_tableRowHeightOverrides[1] = 4.5;
    data.tables.front().m_tableRowHeightOverrides[2] = 5.5;
    data.tables.front().m_tableRowAlignmentOverrides = {{2, 5, 8}};
    data.tables.front().m_tableRowTextStyleHandles = {{0xA900u, 0xAA00u, 0xAB00u}};
    data.tables.front().m_tableRowTextColors[0].method = 0xC0u;
    data.tables.front().m_tableRowTextColors[0].sourceVersion = DRW::AC1021;
    data.tables.front().m_tableRowFillNone = {{true, false, true}};
    data.tables.front().m_tableRowFillColors[2].method = 0xC0u;
    data.tables.front().m_tableRowFillColors[2].sourceVersion = DRW::AC1021;
    data.tables.front().m_borderColorOverrideFlags = 1u;
    data.tables.front().m_tableBorderColors[0].method = 0xC0u;
    data.tables.front().m_tableBorderColors[0].sourceVersion = DRW::AC1021;
    data.tables.front().m_borderLineweightOverrideFlags = 2u;
    data.tables.front().m_tableBorderLineweights[1] = 0;
    data.tables.front().m_hasTableBorderLineweightOverrides[1] = true;
    data.tables.front().m_borderVisibilityOverrideFlags = 4u;
    data.tables.front().m_tableBorderVisibilities[2] = 0;
    data.tables.front().m_hasTableBorderVisibilityOverrides[2] = true;
    data.tables.front().m_semanticContentComplete = true;
    if (exportCurrent())
        return fail("unmapped TABLE row-height/alignment overrides were emitted");
    {
        std::ifstream stream(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(stream)),
                                   std::istreambuf_iterator<char>());
        if (!stream.good() && !stream.eof())
            return fail("TABLE row-height/alignment sentinel could not be read");
        if (contents != sentinel)
            return fail("unmapped TABLE row-height/alignment overrides replaced the destination");
    }
    data.tables.front().m_tableOverrideFlags = 0x0000001Fu;
    data.tables.front().m_borderColorOverrideFlags = 0u;
    data.tables.front().m_borderLineweightOverrideFlags = 0u;
    data.tables.front().m_borderVisibilityOverrideFlags = 0u;
    if (exportCurrent())
        return fail("unflagged TABLE row/border override values were emitted");
    {
        std::ifstream stream(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(stream)),
                                   std::istreambuf_iterator<char>());
        if (!stream.good() && !stream.eof())
            return fail("unflagged TABLE row/border override sentinel could not be read");
        if (contents != sentinel)
            return fail("unflagged TABLE row/border override values replaced the destination");
    }
    data.tables.front().m_tableRowHeightOverrides = {{0.0, 0.0, 0.0}};
    data.tables.front().m_tableOverrideFlags = 0x007FFFFFu;
    data.tables.front().m_tableRowAlignmentOverrides = {{2, 5, 8}};
    data.tables.front().m_tableRowTextStyleHandles = {{0xA901u, 0xA902u, 0xA903u}};
    setRowColorProfile(data.tables.front());
    data.tables.front().m_borderColorOverrideFlags = 0u;
    data.tables.front().m_tableBorderColors.fill(DRW_DwgCmColor{});
    data.tables.front().m_borderLineweightOverrideFlags = 0u;
    data.tables.front().m_tableBorderLineweights.fill(0);
    data.tables.front().m_hasTableBorderLineweightOverrides.fill(false);
    data.tables.front().m_borderVisibilityOverrideFlags = 0u;
    data.tables.front().m_tableBorderVisibilities.fill(0);
    data.tables.front().m_hasTableBorderVisibilityOverrides.fill(false);
    data.tables.front().m_content.m_rows[0].m_cells[0]
        .m_borders[0].m_lineWeight = 26;
    if (exportCurrent())
        return fail("out-of-enum TABLE cell lineweight was emitted");
    {
        std::ifstream stream(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(stream)),
                                   std::istreambuf_iterator<char>());
        if (!stream.good() && !stream.eof())
            return fail("invalid cell lineweight sentinel could not be read");
        if (contents != sentinel)
            return fail("invalid cell lineweight replaced the destination");
    }
    data.tables.front().m_content.m_rows[0].m_cells[0]
        .m_borders[0].m_lineWeight = 13;
    data.tables.front().m_borderLineweightOverrideFlags = 1u;
    data.tables.front().m_tableBorderLineweights[0] = 26;
    data.tables.front().m_hasTableBorderLineweightOverrides[0] = true;
    if (exportCurrent())
        return fail("out-of-enum TABLE border lineweight was emitted");
    {
        std::ifstream stream(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(stream)),
                                   std::istreambuf_iterator<char>());
        if (!stream.good() && !stream.eof())
            return fail("invalid border lineweight sentinel could not be read");
        if (contents != sentinel)
            return fail("invalid border lineweight replaced the destination");
    }
    data.tables.front().m_borderLineweightOverrideFlags = 0u;
    data.tables.front().m_tableBorderLineweights.fill(0);
    data.tables.front().m_hasTableBorderLineweightOverrides.fill(false);
    data.tables.front().m_borderVisibilityOverrideFlags = 2u;
    data.tables.front().m_tableBorderVisibilities[1] = 2;
    data.tables.front().m_hasTableBorderVisibilityOverrides[1] = true;
    if (exportCurrent())
        return fail("invalid TABLE border visibility value was emitted");
    {
        std::ifstream stream(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(stream)),
                                   std::istreambuf_iterator<char>());
        if (!stream.good() && !stream.eof())
            return fail("invalid border visibility sentinel could not be read");
        if (contents != sentinel)
            return fail("invalid border visibility replaced the destination");
    }
    data.tables.front().m_borderVisibilityOverrideFlags = 0u;
    data.tables.front().m_tableBorderVisibilities.fill(0);
    data.tables.front().m_hasTableBorderVisibilityOverrides.fill(false);
    data.tables.front().m_tableRowHeightOverrides = {{0.0, 2.5, 3.5}};
    data.tables.front().m_borderLineweightOverrideFlags = 131201u;
    data.tables.front().m_tableBorderLineweights[0] = 0;
    data.tables.front().m_tableBorderLineweights[7] = 65534;
    data.tables.front().m_tableBorderLineweights[17] = 211;
    data.tables.front().m_hasTableBorderLineweightOverrides[0] = true;
    data.tables.front().m_hasTableBorderLineweightOverrides[7] = true;
    data.tables.front().m_hasTableBorderLineweightOverrides[17] = true;
    data.tables.front().m_borderVisibilityOverrideFlags = 65794u;
    data.tables.front().m_tableBorderVisibilities[1] = 0;
    data.tables.front().m_tableBorderVisibilities[8] = 1;
    data.tables.front().m_tableBorderVisibilities[16] = 0;
    data.tables.front().m_hasTableBorderVisibilityOverrides[1] = true;
    data.tables.front().m_hasTableBorderVisibilityOverrides[8] = true;
    data.tables.front().m_hasTableBorderVisibilityOverrides[16] = true;
    if (!exportCurrent() || !checkWire() || !checkReadback())
        return fail("TABLE row-height/style corrected retry failed");
    return true;
}

bool tableScalarOverrideOutput(bool binary) {
    const auto nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-table-scalar-overrides-" + std::to_string(nonce)
           + (binary ? "-binary" : "-ascii"));
    std::filesystem::create_directories(directory);
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ec;
            std::filesystem::remove_all(path, ec);
        }
    } cleanup{directory};

    dx_data data;
    dx_iface writer;
    writer.cData = &data;
    writer.currentBlock = data.mBlock;
    DRW_Table table = makeTextTableControl();
    table.m_tableOverrideFlags = 0x007FFFFFu;
    table.m_tableRowAlignmentOverrides = {{2, 5, 8}};
    table.m_tableRowHeightOverrides = {{0.0, 2.5, 3.5}};
    table.m_tableRowTextStyleHandles = {{0xA901u, 0xA902u, 0xA903u}};
    const std::array<std::pair<std::uint32_t, const char*>, 3> rowTextStyles{{
        {0xA901u, "TABLE_TITLE"},
        {0xA902u, "TABLE_HEADER"},
        {0xA903u, "TABLE_DATA"}}};
    for (const auto& style : rowTextStyles) {
        DRW_Textstyle textStyle;
        textStyle.handle = style.first;
        textStyle.name = style.second;
        data.textStyles.push_back(textStyle);
    }
    const auto setRowColorProfile = [](DRW_Table& value) {
        value.m_tableRowTextColors = {{DRW_DwgCmColor{}, DRW_DwgCmColor{},
                                       DRW_DwgCmColor{}}};
        value.m_tableRowTextColors[0].method = 0xC0u;
        value.m_tableRowTextColors[0].index = 256u;
        value.m_tableRowTextColors[1].method = 0xC1u;
        value.m_tableRowTextColors[2].method = 0xC3u;
        value.m_tableRowTextColors[2].index = 7u;
        value.m_tableRowFillNone = {{true, false, true}};
        value.m_tableRowFillColors = {{DRW_DwgCmColor{}, DRW_DwgCmColor{},
                                       DRW_DwgCmColor{}}};
        value.m_tableRowFillColors[0].method = 0xC0u;
        value.m_tableRowFillColors[0].index = 256u;
        value.m_tableRowFillColors[1].method = 0xC1u;
        value.m_tableRowFillColors[2].method = 0xC3u;
        value.m_tableRowFillColors[2].index = 3u;
        for (DRW_DwgCmColor& color : value.m_tableRowTextColors)
            color.sourceVersion = DRW::AC1021;
        for (DRW_DwgCmColor& color : value.m_tableRowFillColors)
            color.sourceVersion = DRW::AC1021;
    };
    setRowColorProfile(table);
    table.m_content.m_rows[0].m_cells[0].m_overrideFlags = 0x0000000Fu;
    table.m_content.m_rows[0].m_cells[0].m_textAlignment = 4;
    table.m_content.m_rows[0].m_cells[0].m_backgroundEnabled = true;
    table.m_content.m_rows[0].m_cells[0].m_fillColorRgb = 3;
    table.m_content.m_rows[0].m_cells[0].m_textColorRgb = 4;
    table.m_content.m_rows[0].m_cells[0].m_borders[0].m_lineWeight = 13;
    table.m_content.m_rows[0].m_cells[0].m_borders[0].m_visible = false;
    table.m_content.m_rows[0].m_cells[0].m_borders[0].m_hasDxfVisibility = true;
    // Exercise selected default values as well as the implicit R2007 header
    // suppression value. The override mask preserves explicit presence.
    table.m_titleSuppressed = false;
    table.m_headerSuppressed = true;
    table.m_flowDirection = 0;
    table.m_horizontalCellMargin = 0.0;
    table.m_verticalCellMargin = 0.0;
    table.m_borderLineweightOverrideFlags = 131201u;
    table.m_tableBorderLineweights[0] = 0;
    table.m_tableBorderLineweights[7] = 65534;
    table.m_tableBorderLineweights[17] = 211;
    table.m_hasTableBorderLineweightOverrides[0] = true;
    table.m_hasTableBorderLineweightOverrides[7] = true;
    table.m_hasTableBorderLineweightOverrides[17] = true;
    table.m_borderVisibilityOverrideFlags = 65794u;
    table.m_tableBorderVisibilities[1] = 0;
    table.m_tableBorderVisibilities[8] = 1;
    table.m_tableBorderVisibilities[16] = 0;
    table.m_hasTableBorderVisibilityOverrides[1] = true;
    table.m_hasTableBorderVisibilityOverrides[8] = true;
    table.m_hasTableBorderVisibilityOverrides[16] = true;
    writer.addTable(table);

    const auto output = directory / "table.dxf";
    const auto exportCurrent = [&]() {
        return writer.fileExport(
            output.string(), DRW::AC1021, binary, &data, false, false,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved);
    };
    const auto checkReadback = [&]() {
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false)
            || readback.tables.size() != 1u)
            return false;
        const DRW_Table& actual = readback.tables.front();
        return actual.m_tableOverrideFlags == 0x007FFFFFu
            && !actual.m_titleSuppressed && actual.m_headerSuppressed
            && actual.m_flowDirection == 0
            && actual.m_horizontalCellMargin == 0.0
            && actual.m_verticalCellMargin == 0.0
            && actual.m_tableRowAlignmentOverrides
                == std::array<int, 3>{{2, 5, 8}}
            && actual.m_tableRowHeightOverrides
                == std::array<double, 3>{{0.0, 2.5, 3.5}}
            && actual.m_tableRowTextStyleNames
                == std::array<UTF8STRING, 3>{{"TABLE_TITLE", "TABLE_HEADER",
                                               "TABLE_DATA"}}
            && actual.m_tableRowFillNone
                == std::array<bool, 3>{{true, false, true}}
            && actual.m_tableRowTextColors[0].method == 0xC0u
            && actual.m_tableRowTextColors[0].index == 256u
            && actual.m_tableRowTextColors[1].method == 0xC1u
            && actual.m_tableRowTextColors[1].index == 0u
            && actual.m_tableRowTextColors[2].method == 0xC3u
            && actual.m_tableRowTextColors[2].index == 7u
            && actual.m_tableRowFillColors[0].method == 0xC0u
            && actual.m_tableRowFillColors[0].index == 256u
            && actual.m_tableRowFillColors[1].method == 0xC1u
            && actual.m_tableRowFillColors[1].index == 0u
            && actual.m_tableRowFillColors[2].method == 0xC3u
            && actual.m_tableRowFillColors[2].index == 3u
            && actual.m_borderLineweightOverrideFlags == 131201u
            && actual.m_tableBorderLineweights[0] == 0
            && actual.m_tableBorderLineweights[7] == 65534
            && actual.m_tableBorderLineweights[17] == 211
            && actual.m_borderVisibilityOverrideFlags == 65794u
            && actual.m_tableBorderVisibilities[1] == 0
            && actual.m_tableBorderVisibilities[8] == 1
            && actual.m_tableBorderVisibilities[16] == 0
            && actual.m_content.m_rows[0].m_cells[0].m_textAlignment == 4
            && actual.m_content.m_rows[0].m_cells[0].m_backgroundEnabled
            && actual.m_content.m_rows[0].m_cells[0].m_fillColorRgb == 3
            && actual.m_content.m_rows[0].m_cells[0].m_textColorRgb == 4
            && actual.m_content.m_rows[0].m_cells[0].m_borders[0].m_lineWeight == 13
            && !actual.m_content.m_rows[0].m_cells[0].m_borders[0].m_visible;
    };
    const auto checkWire = [&]() {
        std::ifstream stream(output, std::ios::binary);
        if (!stream)
            return false;
        if (binary)
            stream.seekg(22);
        std::unique_ptr<dxfReader> dxf = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
        bool inTable = false;
        bool tableFlagsSeen = false;
        std::array<bool, 6> seen{};
        std::vector<int> alignments;
        std::vector<int> fillColors;
        std::vector<int> textColors;
        std::vector<int> fillEnabled;
        std::vector<std::string> rowTextStyles;
        std::vector<double> rowTextHeights;
        std::vector<std::pair<int, int>> borderLineweights;
        std::vector<std::pair<int, int>> borderVisibilities;
        int code = 0;
        while (dxf->readRec(&code)) {
            if (code == 0) {
                const std::string value = dxf->getString();
                if (inTable)
                    break;
                inTable = value == "ACAD_TABLE";
            } else if (inTable) {
                switch (code) {
                case 93: {
                    const int flags = dxf->getInt32();
                    if (!tableFlagsSeen) {
                        seen[0] = flags == 0x7FFFFF;
                        tableFlagsSeen = true;
                    }
                    break;
                }
                case 70:
                    seen[1] = dxf->getInt32() == 0;
                    break;
                case 40:
                    seen[2] = dxf->getDouble() == 0.0;
                    break;
                case 41:
                    seen[3] = dxf->getDouble() == 0.0;
                    break;
                case 280:
                    seen[4] = dxf->getInt32() == 0;
                    break;
                case 281:
                    seen[5] = dxf->getInt32() == 1;
                    break;
                case 170:
                    alignments.push_back(dxf->getInt32());
                    break;
                case 7:
                    rowTextStyles.push_back(dxf->getUtf8String());
                    break;
                case 140:
                    rowTextHeights.push_back(dxf->getDouble());
                    break;
                case 63:
                    fillColors.push_back(dxf->getInt32());
                    break;
                case 64:
                    textColors.push_back(dxf->getInt32());
                    break;
                case 283:
                    fillEnabled.push_back(dxf->getInt32());
                    break;
                case 274: case 275: case 276: case 277: case 278: case 279:
                    borderLineweights.emplace_back(code, dxf->getInt32());
                    break;
                case 284: case 285: case 286: case 287: case 288: case 289:
                    borderVisibilities.emplace_back(code, dxf->getInt32());
                    break;
                default:
                    break;
                }
            }
        }
        return inTable && std::all_of(seen.begin(), seen.end(),
                                      [](bool value) { return value; })
            && alignments == std::vector<int>({4, 2, 5, 8})
            && rowTextStyles == std::vector<std::string>(
                {"TABLE_TITLE", "TABLE_HEADER", "TABLE_DATA"})
            && rowTextHeights == std::vector<double>({0.0, 2.5, 3.5})
            && fillColors == std::vector<int>({3, 256, 0, 3})
            && textColors == std::vector<int>({4, 256, 0, 7})
            && fillEnabled == std::vector<int>({1, 0, 1, 0})
            && borderLineweights == std::vector<std::pair<int, int>>(
                {{279, 13}, {274, 0}, {275, -2}, {279, 211}})
            && borderVisibilities == std::vector<std::pair<int, int>>(
                {{289, 0}, {285, 1}, {286, 0}, {288, 1}});
    };
    if (!exportCurrent())
        return fail("TABLE explicit scalar default override output failed");
    if (!checkWire())
        return fail("TABLE explicit scalar default override wire order failed");
    if (!checkReadback())
        return fail("TABLE explicit scalar default override readback failed");

    return verifyTableScalarOverrideRefusals(
        data, output, exportCurrent, checkWire, checkReadback,
        setRowColorProfile);
}

std::string generatedDwgTableProxyGraphic() {
    std::string bytes(8u, '\0');
    const auto appendU32 = [&bytes](std::uint32_t value) {
        for (unsigned shift = 0; shift < 32; shift += 8)
            bytes.push_back(static_cast<char>((value >> shift) & 0xffu));
    };
    const auto appendChunk = [&bytes, &appendU32](
            std::uint32_t opcode, const std::string& payload) {
        appendU32(static_cast<std::uint32_t>(payload.size() + 8u));
        appendU32(opcode);
        bytes.append(payload);
    };
    std::string marker;
    for (unsigned shift = 0; shift < 32; shift += 8)
        marker.push_back(static_cast<char>((0x1234u >> shift) & 0xffu));
    appendChunk(19u, marker);
    std::string circle;
    const auto appendDouble = [&circle](double value) {
        std::array<unsigned char, sizeof(value)> raw{};
        std::memcpy(raw.data(), &value, sizeof(value));
        for (unsigned char byte : raw)
            circle.push_back(static_cast<char>(byte));
    };
    appendDouble(1.0); appendDouble(2.0); appendDouble(3.0);
    appendDouble(4.0);
    appendDouble(0.0); appendDouble(0.0); appendDouble(1.0);
    appendChunk(2u, circle);
    return bytes;
}

bool tableDwgProxyGraphicsRoundTrip(bool binary, std::uint64_t nonce) {
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-table-dwg-proxy-" + std::to_string(nonce)
           + (binary ? "-binary" : "-ascii"));
    std::filesystem::create_directories(directory);
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ec;
            std::filesystem::remove_all(path, ec);
        }
    } cleanup{directory};

    const std::string expected = generatedDwgTableProxyGraphic();
    const DRW_ProxyGraphicDecodeResult inspection =
        DRW_ProxyGraphicDecoder::inspect(expected);
    if (!inspection.completed()
        || inspection.consumedByteCount != expected.size())
        return fail("generated DWG TABLE proxy stream framing is incomplete");

    dx_data data;
    dx_iface writer;
    writer.cData = &data;
    writer.currentBlock = data.mBlock;
    DRW_Table table;
    table.handle = 0x530u;
    table.parentHandle = 0x1Fu;
    table.name = "*T530";
    table.basePoint = DRW_Coord(4.0, 5.0, 0.0);
    table.m_horizontalDirection = DRW_Coord(1.0, 0.0, 0.0);
    table.m_hasSemanticContent = true;
    table.m_semanticContentComplete = true;
    table.m_content.m_columns = {DRW_TableColumn{"", 3.0}};
    table.m_content.m_rows.resize(1u);
    table.m_content.m_rows.front().m_height = 1.0;
    DRW_TableCell cell;
    cell.m_type = 1;
    DRW_TableCellContent content;
    content.m_type = 1;
    content.m_text = "generated";
    cell.m_contents.push_back(content);
    table.m_content.m_rows.front().m_cells.push_back(cell);
    table.proxyGraphics = expected;
    table.numProxyGraph = static_cast<int>(expected.size());
    DrwEntityEncodeTestAccess::setParsedDwgProxy(table, DRW::AC1021);
    if (!table.authorizeParsedDwgProxyGraphicsReplay())
        return fail("generated TABLE cache could not be authorized as DWG data");
    writer.addTable(table);
    if (data.tables.size() != 1u
        || !data.tables.front().proxyGraphicsProvenance().replayAuthorized
        || data.mBlock->ent.empty()
        || !data.mBlock->ent.back()->proxyGraphics.empty())
        return fail("TABLE proxy was not retained once on the typed record");

    dx_data importedTableData;
    dx_iface importedTableWriter;
    importedTableWriter.cData = &importedTableData;
    importedTableWriter.currentBlock = importedTableData.mBlock;
    DRW_Table incompleteImportedTable = table;
    incompleteImportedTable.handle = 0x531u;
    incompleteImportedTable.m_semanticContentComplete = false;
    DrwEntityEncodeTestAccess::setParsedDwgProxy(
        incompleteImportedTable, DRW::AC1021);
    if (incompleteImportedTable.proxyGraphicsProvenance().replayAuthorized)
        return fail("generated incomplete TABLE cache unexpectedly starts authorized");
    importedTableWriter.addTable(incompleteImportedTable);
    const auto importedFallback = std::find_if(
        importedTableData.mBlock->ent.cbegin(),
        importedTableData.mBlock->ent.cend(),
        [](const DRW_Entity* entity) {
            return dynamic_cast<const DRW_Insert*>(entity) != nullptr;
        });
    if (importedFallback == importedTableData.mBlock->ent.cend()
        || (*importedFallback)->proxyGraphics != expected
        || !(*importedFallback)->proxyGraphicsProvenance().replayAuthorized
        || importedTableData.tables.size() != 1u
        || !importedTableData.tables.front().proxyGraphicsProvenance()
                .replayAuthorized)
        return fail("same-version imported TABLE cache was not authorized on its INSERT fallback copy");

    const auto output = directory / "same-version.dxf";
    const auto exportCurrent = [&]() {
        return writer.fileExport(
            output.string(), DRW::AC1021, binary, &data, false, false,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved);
    };
    if (!exportCurrent())
        return fail("same-version AC1021 TABLE proxy export failed");
    const auto exactReadback = [&]() {
        dx_data readback;
        dx_iface reader;
        return reader.fileImport(output.string(), &readback, false)
            && readback.tables.size() == 1u
            && readback.tables.front().proxyGraphics == expected
            && readback.tables.front().numProxyGraph
                == static_cast<int>(expected.size());
    };
    if (!exactReadback())
        return fail("AC1021 TABLE proxy bytes changed after DXF readback");

    const auto rejected = directory / "wrong-version.dxf";
    const std::string sentinel = "prior TABLE proxy output";
    {
        std::ofstream stream(rejected, std::ios::binary | std::ios::trunc);
        stream << sentinel;
    }
    if (writer.fileExport(
            rejected.string(), DRW::AC1024, binary, &data, false, false,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved))
        return fail("TABLE proxy was accepted for a different output revision");
    std::ifstream preserved(rejected, std::ios::binary);
    if (std::string(std::istreambuf_iterator<char>(preserved), {}) != sentinel)
        return fail("wrong-version TABLE proxy refusal changed the destination");
    if (!exportCurrent() || !exactReadback())
        return fail("same-adapter TABLE proxy retry/readback failed");
    return true;
}

std::size_t countDxfRecord(const std::filesystem::path& path, bool binary,
                           const std::string& recordName) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return 0u;
    if (binary)
        stream.seekg(22);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    std::size_t count = 0;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0 && reader->getString() == recordName)
            ++count;
    }
    return count;
}

bool readDxfObjectsRecordOrder(
        const std::filesystem::path& path, bool binary,
        std::vector<std::pair<std::string, std::string>>& records) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    bool sectionNamePending = false;
    bool inObjects = false;
    bool sawObjects = false;
    std::pair<std::string, std::string>* current = nullptr;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string value = reader->getString();
            if (value == "SECTION") {
                sectionNamePending = true;
                inObjects = false;
                current = nullptr;
            } else if (value == "ENDSEC") {
                if (inObjects)
                    return !stream.bad();
                inObjects = false;
                current = nullptr;
            } else if (inObjects) {
                records.emplace_back(value, std::string{});
                current = &records.back();
            }
            continue;
        }
        if (sectionNamePending && code == 2) {
            sectionNamePending = false;
            inObjects = reader->getString() == "OBJECTS";
            sawObjects = sawObjects || inObjects;
            current = nullptr;
        } else if (inObjects && current != nullptr && code == 5) {
            current->second = std::to_string(reader->getHandleString());
        }
    }
    return sawObjects && !inObjects && !stream.bad();
}

bool readDictionaryEntryReferenceCodes(const std::filesystem::path& path,
                                       bool binary,
                                       const std::string& entryName,
                                       std::vector<int>& codes) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    bool inDictionary = false;
    std::string pendingKey;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            inDictionary = reader->getString() == "DICTIONARY";
            pendingKey.clear();
            continue;
        }
        if (!inDictionary)
            continue;
        if (code == 3) {
            pendingKey = reader->getUtf8String();
        } else if (code == 350 || code == 360) {
            if (pendingKey == entryName)
                codes.push_back(code);
            pendingKey.clear();
            (void)reader->getHandleString();
        }
    }
    return !stream.bad();
}

bool readTableMergeWireGroups(
    const std::filesystem::path& path, bool binary,
    std::vector<std::pair<int, int>>& groups) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    bool inTable = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            inTable = reader->getString() == "ACAD_TABLE";
            continue;
        }
        if (!inTable || (code != 173 && code != 175 && code != 176))
            continue;
        groups.emplace_back(code, reader->getInt32());
    }
    return !stream.bad();
}

bool readDxfEvaluationGraphWireGroups(
        const std::filesystem::path& path, bool binary,
        std::vector<std::pair<int, std::string>>& groups) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    reader->setAllowWideHandleLexemes(true);
    reader->setVisualStyleUnsignedColorValues(true);
    bool inGraph = false;
    bool inGraphBody = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (inGraph)
                return inGraphBody && !groups.empty() && !stream.bad();
            inGraph = reader->getString() == "ACAD_EVALUATION_GRAPH";
            continue;
        }
        if (!inGraph)
            continue;
        if (code == 100) {
            if (reader->getString() == "AcDbEvalGraph") {
                if (inGraphBody)
                    return false;
                inGraphBody = true;
            }
            continue;
        }
        if (!inGraphBody)
            continue;
        if (code == 360) {
            groups.emplace_back(code,
                std::to_string(reader->getHandleString()));
        } else if (code == 96 || code == 97 || code == 91 || code == 92
                   || code == 93 || code == 94 || code == 95) {
            groups.emplace_back(code, std::to_string(reader->getInt32()));
        } else if (code == 290) {
            (void)reader->getInt32();
        } else {
            return false;
        }
    }
    return inGraph && inGraphBody && !groups.empty() && !stream.bad();
}

bool readDxfDynamicBlockPurgeWireGroups(
        const std::filesystem::path& path, bool binary,
        std::vector<std::pair<int, std::string>>& groups) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    reader->setAllowWideHandleLexemes(true);
    reader->setVisualStyleUnsignedColorValues(true);
    bool inObject = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (inObject)
                return !groups.empty() && !stream.bad();
            const std::string recordName = reader->getString();
            inObject = recordName
                == "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION";
            continue;
        }
        if (!inObject)
            continue;
        if (code == 5 || code == 330) {
            groups.emplace_back(code,
                std::to_string(reader->getHandleString()));
        } else if (code == 70) {
            groups.emplace_back(code, std::to_string(reader->getInt32()));
        } else if (code == 100 || code == 102) {
            groups.emplace_back(code, reader->getString());
        } else {
            return false;
        }
    }
    return inObject && !groups.empty() && !stream.bad();
}

bool readDxfDynamicBlockGripWireGroups(
        const std::filesystem::path& path, bool binary,
        std::vector<std::pair<int, std::string>>& groups) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    bool inObject = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (inObject)
                return !groups.empty() && !stream.bad();
            inObject = reader->getString()
                == "BLOCKGRIPLOCATIONCOMPONENT";
            continue;
        }
        if (!inObject || code == 5 || code == 330)
            continue;
        switch (code) {
        case 100:
        case 1:
        case 300:
            groups.emplace_back(code, reader->getString());
            break;
        case 90:
        case 98:
        case 99:
        case 70:
        case 91:
            groups.emplace_back(code, std::to_string(reader->getInt32()));
            break;
        case 40:
            groups.emplace_back(code, std::to_string(reader->getDouble()));
            break;
        default:
            return false;
        }
    }
    return inObject && !groups.empty() && !stream.bad();
}

bool seqEndTableRoundTrip() {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-seqend-table-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        dx_data data;
        dx_iface writer;
        writer.cData = &data;
        writer.currentBlock = data.mBlock;
        DRW_Table table = makeTextTableControl();
        auto attribute = std::make_shared<DRW_Attrib>();
        attribute->handle = 0x501u;
        attribute->tag = "TABLE_FOOTER_TAG";
        attribute->text = "TABLE_FOOTER_ATTRIBUTE";
        attribute->height = 1.0;
        attribute->basePoint = {1.0, 2.0, 0.0};
        table.attlist.push_back(attribute);
        table.seqEndEntity = std::make_shared<DRW_SeqEnd>();
        table.seqEndEntity->handle = 0x502u;
        table.seqEndEntity->parentHandle = table.handle;
        table.seqEndEntity->space = DRW::PaperSpace;
        table.seqEndEntity->layer = "TABLE_FOOTER_LAYER";
        table.seqEndEntity->color = 5;
        table.seqEndEntity->appData.push_back({
            DRW_Variant(102, std::string("TABLE_FOOTER_APP")),
            DRW_Variant(1, std::string("TABLE_FOOTER_META")),
            DRW_Variant(102, std::string("}"))});
        writer.addTable(table);

        dx_data readback;
        dx_iface reader;
        const bool roundTrip = writer.fileExport(
                output.string(), DRW::AC1021, binary, &data, false)
            && reader.fileImport(output.string(), &readback, false);
        const std::size_t sequenceEndCount =
            countDxfRecord(output, binary, "SEQEND");
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        if (!roundTrip || sequenceEndCount != 1u
            || readback.tables.size() != 1u)
            return fail("TABLE attributes and SEQEND footer failed DXF round-trip");
        const DRW_Table& parsed = readback.tables.front();
        const DRW_SeqEnd* footer = parsed.seqEndEntity.get();
        if (parsed.attlist.size() != 1u || parsed.attlist.front() == nullptr
            || parsed.attlist.front()->tag != "TABLE_FOOTER_TAG"
            || parsed.attlist.front()->text != "TABLE_FOOTER_ATTRIBUTE"
            || footer == nullptr || footer->parentHandle != parsed.handle
            || footer->space != DRW::PaperSpace
            || footer->layer != "TABLE_FOOTER_LAYER" || footer->color != 5
            || footer->appData.size() != 1u)
            return fail("TABLE readback lost its ATTRIB chain or owned SEQEND metadata");
        const std::filesystem::path secondOutput =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-seqend-table-second-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        dx_iface secondWriter;
        dx_data thirdReadback;
        dx_iface thirdReader;
        const bool thirdRead = secondWriter.fileExport(
                secondOutput.string(), DRW::AC1021, binary, &readback, false)
            && thirdReader.fileImport(secondOutput.string(), &thirdReadback,
                                      false);
        const std::size_t thirdSequenceEndCount =
            countDxfRecord(secondOutput, binary, "SEQEND");
        std::error_code secondCleanupError;
        std::filesystem::remove(secondOutput, secondCleanupError);
        if (!thirdRead || thirdSequenceEndCount != 1u
            || thirdReadback.tables.size() != 1u
            || thirdReadback.tables.front().seqEndEntity == nullptr
            || thirdReadback.tables.front().seqEndEntity->parentHandle
                != thirdReadback.tables.front().handle
            || thirdReadback.tables.front().attlist.size() != 1u)
            return fail("TABLE attributes and SEQEND footer failed repeated readback");
        DRW_Table copied(parsed);
        copied.seqEndEntity->layer = "TABLE_COPY_LAYER";
        if (copied.seqEndEntity.get() == footer
            || copied.seqEndEntity->layer != "TABLE_COPY_LAYER"
            || footer->layer != "TABLE_FOOTER_LAYER")
            return fail("TABLE copy aliases its mutable SEQEND carrier");
    }
    return true;
}

void populateTableStyleGraph(dx_data& data) {
    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 0xCu;
    data.namedObjectDictionary.name = "NOD";
    data.namedObjectDictionary.m_entries.push_back(
        {"ACAD_TABLESTYLE", 0x700u});

    DRW_Dictionary styles;
    styles.handle = 0x700u;
    styles.parentHandle = data.namedObjectDictionary.handle;
    styles.m_entries.push_back({"STANDARD", 0x520u});
    data.dictionaries.push_back(styles);

    DRW_Textstyle textStyle;
    textStyle.handle = 0x560u;
    textStyle.name = "TABLE_FONT";
    data.textStyles.push_back(textStyle);

    DRW_TableStyle style;
    style.handle = 0x520u;
    style.parentHandle = styles.handle;
    style.m_name = "Generated table style description";
    data.tableStyles.push_back(style);

    DRW_RawDxfObject rawStyle;
    rawStyle.name = "TABLESTYLE";
    rawStyle.handle = style.handle;
    rawStyle.parentHandle = style.parentHandle;
    rawStyle.m_version = DRW::AC1027;
    rawStyle.groups = {
        DRW_Variant(5, std::string("520")),
        DRW_Variant(330, std::string("700")),
        DRW_Variant(100, std::string("AcDbTableStyle")),
        DRW_Variant(3, std::string("Generated table style description")),
        DRW_Variant(7, std::string("TABLE_FONT")),
        DRW_Variant(70, std::int32_t(0))};
    data.rawTableStyles.push_back(std::move(rawStyle));
}

void populateTypedDwgTableStyleGraph(dx_data& data,
                                    bool titleSuppressed = true,
                                    bool headerSuppressed = false) {
    data.sourceFormat = dx_source_format::DWG;
    data.sourceVersion = DRW::AC1021;
    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 0xCu;
    data.namedObjectDictionary.name = "NOD";
    data.namedObjectDictionary.m_entries.push_back(
        {"ACAD_TABLESTYLE", 0x700u});

    DRW_Dictionary styles;
    styles.handle = 0x700u;
    styles.parentHandle = data.namedObjectDictionary.handle;
    styles.m_entries.push_back({"STANDARD", 0x520u});
    data.dictionaries.push_back(styles);

    DRW_Textstyle textStyle;
    textStyle.handle = 0x560u;
    textStyle.name = "TABLE_FONT";
    data.textStyles.push_back(textStyle);

    DRW_TableStyle style;
    style.handle = 0x520u;
    style.parentHandle = styles.handle;
    style.m_name = "Typed DWG table style description";
    style.m_flowDirection = 1;
    style.m_flags = 3;
    style.m_horizontalCellMargin = 0.12;
    style.m_verticalCellMargin = 0.13;
    style.m_titleSuppressed = titleSuppressed;
    style.m_headerSuppressed = headerSuppressed;
    const int valueDataTypes[] = {4, 8, 512};
    const int valueUnitTypes[] = {0x10, 0x20, 0x10000};
    for (int rowIndex = 0; rowIndex < 3; ++rowIndex) {
        DRW_TableStyleRowStyle row;
        row.m_textStyleHandle = textStyle.handle;
        row.m_textHeight = 1.25 + rowIndex;
        row.m_textAlignment = rowIndex;
        row.m_textColor = 10 + rowIndex;
        row.m_fillColor = 20 + rowIndex;
        row.m_hasBackgroundColor = rowIndex == 1;
        row.m_valueDataType = valueDataTypes[rowIndex];
        row.m_valueUnitType = valueUnitTypes[rowIndex];
        for (int borderIndex = 0; borderIndex < 6; ++borderIndex) {
            DRW_TableStyleBorder border;
            border.m_edgeFlags = 1 << borderIndex;
            border.m_lineWeight = 13 + rowIndex * 10 + borderIndex;
            border.m_color = 7 + rowIndex * 6 + borderIndex;
            border.m_visible = (rowIndex + borderIndex) % 2;
            row.m_borders.push_back(border);
        }
        style.m_rowStyles.push_back(std::move(row));
    }
    data.tableStyles.push_back(std::move(style));
}

void populateR24DwgTableStyleGraph(dx_data& data,
                                  bool inheritedCustomMargins = false,
                                  std::int32_t prefixValue1 = 8,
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
                                  bool variedCmcColors = false) {
    data.sourceFormat = dx_source_format::DWG;
    data.sourceVersion = DRW::AC1024;
    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 0xCu;
    data.namedObjectDictionary.name = "NOD";
    data.namedObjectDictionary.m_entries.push_back(
        {"ACAD_TABLESTYLE", 0x700u});

    DRW_Dictionary styles;
    styles.handle = 0x700u;
    styles.parentHandle = data.namedObjectDictionary.handle;
    styles.m_entries.push_back({"STANDARD", 0x520u});
    data.dictionaries.push_back(styles);

    DRW_Textstyle textStyle;
    textStyle.handle = 0x560u;
    textStyle.name = "TABLE_FONT";
    data.textStyles.push_back(textStyle);

    const auto noneColor = [] {
        DRW_TableStyleCmcColor color;
        color.m_method = 0xC8u;
        return color;
    };
    const auto byBlockColor = [] {
        DRW_TableStyleCmcColor color;
        color.m_method = 0xC1u;
        return color;
    };
    const auto makeStyle = [&noneColor, &byBlockColor,
                            valueDataType, valueUnitType](
            int id, int styleClass, const char *name, int alignment,
            double textHeight, int mergeFlags, std::uint32_t textStyleHandle) {
        DRW_TableStyleCellStyle style;
        style.m_type = 5;
        style.m_hasData = true;
        style.m_mergeFlags = static_cast<std::uint32_t>(mergeFlags);
        style.m_backgroundColor = 256;
        style.m_backgroundColorCmc = noneColor();
        style.m_contentLayout = 1u;
        style.m_contentFormat.m_valueDataType = valueDataType;
        style.m_contentFormat.m_valueUnitType = valueUnitType;
        style.m_contentFormat.m_cellAlignment = alignment;
        style.m_contentFormat.m_contentColor = 0;
        style.m_contentFormat.m_contentColorCmc = byBlockColor();
        style.m_contentFormat.m_textStyleHandle = textStyleHandle;
        style.m_contentFormat.m_textHeight = textHeight;
        style.m_marginOverrideFlags = 1;
        style.m_verticalMargin = 0.06;
        style.m_horizontalMargin = 0.06;
        style.m_bottomMargin = 0.06;
        style.m_rightMargin = 0.06;
        style.m_marginHorizontalSpacing = 0.18;
        style.m_marginVerticalSpacing = 0.18;
        style.m_id = id;
        style.m_styleClass = styleClass;
        style.m_name = name;
        for (int index = 0; index < 6; ++index) {
            DRW_TableStyleBorder border;
            border.m_edgeFlags = 1 << index;
            border.m_borderType = 1;
            border.m_color = 0;
            border.m_colorCmc = byBlockColor();
            border.m_lineWeight = -2;
            border.m_visible = 0;
            border.m_doubleLineSpacing = 0.045;
            style.m_borders.push_back(border);
        }
        return style;
    };

    DRW_TableStyle style;
    style.handle = 0x520u;
    style.parentHandle = styles.handle;
    style.m_name = "Standard";
    style.m_r24PrefixPresent = true;
    style.m_r24ClassVersion = 0u;
    style.m_r24UnknownValue1 = prefixValue1;
    style.m_r24UnknownValue2 = 101;
    style.m_tableCellStyle = makeStyle(4, 2, "Table", 1, 0.18, 0, 0u);
    style.m_tableCellStyle.m_borders.clear();
    style.m_cellStyles.push_back(makeStyle(
        1, 1, "_TITLE", 5, 0.25, 0x8000, textStyle.handle));
    style.m_cellStyles.push_back(makeStyle(
        2, 1, "_HEADER", 5, 0.18, 0, textStyle.handle));
    style.m_cellStyles.push_back(makeStyle(
        3, 2, "_DATA", 2, 0.18, 0, textStyle.handle));
    if (variedTextHeights) {
        style.m_cellStyles[0].m_contentFormat.m_textHeight = 0.31;
        style.m_cellStyles[1].m_contentFormat.m_textHeight = 0.42;
        style.m_cellStyles[2].m_contentFormat.m_textHeight = 0.53;
    }
    if (variedMergeFlags) {
        style.m_cellStyles[0].m_mergeFlags = 0x10000u;
        style.m_cellStyles[1].m_mergeFlags = 0x8000u;
        style.m_cellStyles[2].m_mergeFlags = 0x18000u;
    }
    if (variedContentLayouts) {
        style.m_cellStyles[0].m_contentLayout = 2u;
        style.m_cellStyles[1].m_contentLayout = 4u;
        style.m_cellStyles[2].m_contentLayout = 1u;
    }
    if (variedAlignments) {
        style.m_cellStyles[0].m_contentFormat.m_cellAlignment = 1;
        style.m_cellStyles[1].m_contentFormat.m_cellAlignment = 9;
        style.m_cellStyles[2].m_contentFormat.m_cellAlignment = 4;
    }
    if (variedPropertyFlags) {
        style.m_cellStyles[0].m_propertyOverrideFlags = 0x420u;
        style.m_cellStyles[1].m_propertyOverrideFlags = 0x10000u;
        style.m_cellStyles[2].m_propertyOverrideFlags = 0x8000u;
        style.m_cellStyles[0].m_contentFormat.m_propertyOverrideFlags =
            0x121u;
        style.m_cellStyles[0].m_contentFormat.m_propertyFlags = 0x100u;
        style.m_cellStyles[1].m_contentFormat.m_propertyOverrideFlags =
            0x012u;
        style.m_cellStyles[2].m_contentFormat.m_propertyOverrideFlags =
            0x080u;
    }
    if (variedBorderOverrides) {
        for (std::size_t index = 0;
             index < style.m_cellStyles[0].m_borders.size(); ++index)
            style.m_cellStyles[0].m_borders[index]
                .m_propertyOverrideFlags = 1 << index;
    }
    if (variedIndexedColors) {
        const auto setColor = [](int value,
                                 DRW_TableStyleCmcColor& cmc,
                                 int& color) {
            color = value;
            cmc.m_method = 0xC3u;
        };
        setColor(3, style.m_cellStyles[0].m_backgroundColorCmc,
                 style.m_cellStyles[0].m_backgroundColor);
        setColor(5,
            style.m_cellStyles[0].m_contentFormat.m_contentColorCmc,
            style.m_cellStyles[0].m_contentFormat.m_contentColor);
        setColor(7,
            style.m_cellStyles[1].m_contentFormat.m_contentColorCmc,
            style.m_cellStyles[1].m_contentFormat.m_contentColor);
        for (DRW_TableStyleBorder& border :
             style.m_cellStyles[0].m_borders)
        {
            setColor(6, border.m_colorCmc, border.m_color);
            border.m_propertyOverrideFlags |= 0x8;
        }
        style.m_cellStyles[0].m_propertyOverrideFlags |= 0x200u;
        style.m_cellStyles[0].m_contentFormat.m_propertyOverrideFlags |=
            0x20u;
    }
    if (variedBorderDetails) {
        style.m_cellStyles[0].m_borders[0].m_borderType = 2;
        style.m_cellStyles[0].m_borders[0].m_visible = 1;
        style.m_cellStyles[0].m_borders[0].m_doubleLineSpacing = 0.09;
        style.m_cellStyles[0].m_borders[1].m_visible = 1;
        style.m_cellStyles[0].m_borders[0].m_propertyOverrideFlags |= 1;
        style.m_cellStyles[0].m_borders[1].m_propertyOverrideFlags |= 0x10;
    }
    if (variedBorderLineWeights) {
        static constexpr int lineWeights[] = {-3, -2, -1, 0, 5, 211};
        for (std::size_t index = 0; index < 6u; ++index) {
            style.m_cellStyles[0].m_borders[index].m_lineWeight =
                lineWeights[index];
            style.m_cellStyles[0].m_borders[index]
                .m_propertyOverrideFlags |= 0x2;
        }
    }
    if (variedCmcColors) {
        const auto setCmcColor = [](int index, int rgb,
                const char *name, const char *book,
                DRW_TableStyleCmcColor& cmc, int& color) {
            color = index;
            cmc.m_rgb = rgb;
            cmc.m_name = name;
            cmc.m_bookName = book;
            cmc.m_method = 0xC2u;
            cmc.m_flags = 0x3u;
        };
        setCmcColor(256, 0xAABBCC, "Sky Blue", "Palette",
            style.m_cellStyles[0].m_backgroundColorCmc,
            style.m_cellStyles[0].m_backgroundColor);
        setCmcColor(256, 0x123456, "Text", "Brand",
            style.m_cellStyles[0].m_contentFormat.m_contentColorCmc,
            style.m_cellStyles[0].m_contentFormat.m_contentColor);
        setCmcColor(256, 0xABCDEF, "Outline", "Palette",
            style.m_cellStyles[0].m_borders[0].m_colorCmc,
            style.m_cellStyles[0].m_borders[0].m_color);
    }
    if (extendedFormatProfile) {
        for (DRW_TableStyleCellStyle& cellStyle : style.m_cellStyles) {
            cellStyle.m_contentFormat.m_valueFormatString = "0.00";
            cellStyle.m_contentFormat.m_rotation = 0.5;
            cellStyle.m_contentFormat.m_blockScale = 1.25;
        }
    }
    if (variedMargins) {
        DRW_TableStyleCellStyle& title = style.m_cellStyles[0];
        title.m_verticalMargin = 0.17;
        title.m_horizontalMargin = 0.19;
        title.m_bottomMargin = 0.21;
        title.m_rightMargin = 0.23;
        title.m_marginHorizontalSpacing = 0.27;
        title.m_marginVerticalSpacing = 0.29;
        DRW_TableStyleCellStyle& header = style.m_cellStyles[1];
        header.m_marginOverrideFlags = 0;
        header.m_verticalMargin = 0.0;
        header.m_horizontalMargin = 0.0;
        header.m_bottomMargin = 0.0;
        header.m_rightMargin = 0.0;
        header.m_marginHorizontalSpacing = 0.0;
        header.m_marginVerticalSpacing = 0.0;
        DRW_TableStyleCellStyle& dataStyle = style.m_cellStyles[2];
        dataStyle.m_verticalMargin = 0.31;
        dataStyle.m_horizontalMargin = 0.33;
        dataStyle.m_bottomMargin = 0.35;
        dataStyle.m_rightMargin = 0.37;
        dataStyle.m_marginHorizontalSpacing = 0.39;
        dataStyle.m_marginVerticalSpacing = 0.41;
    } else if (inheritedCustomMargins) {
        for (DRW_TableStyleCellStyle& cellStyle : style.m_cellStyles) {
            cellStyle.m_marginOverrideFlags = 0;
            cellStyle.m_verticalMargin = 0.0;
            cellStyle.m_horizontalMargin = 0.0;
            cellStyle.m_bottomMargin = 0.0;
            cellStyle.m_rightMargin = 0.0;
            cellStyle.m_marginHorizontalSpacing = 0.0;
            cellStyle.m_marginVerticalSpacing = 0.0;
        }
    }
    data.tableStyles.push_back(std::move(style));
}

bool r24TableStyleMalformedMarkerControl(
        const std::filesystem::path& malformedOutput,
        dx_iface& writer, dx_data& data, bool binary) {
    if (std::filesystem::exists(malformedOutput))
        return fail("R24 TABLESTYLE malformed-control path already exists");
    if (!writer.fileExport(malformedOutput.string(), DRW::AC1024,
                           binary, &data, false)) {
        std::error_code ignored;
        std::filesystem::remove(malformedOutput, ignored);
        return fail("R24 TABLESTYLE malformed-control source export failed");
    }
    std::string malformedBytes;
    {
        std::ifstream input(malformedOutput, std::ios::binary);
        malformedBytes.assign(std::istreambuf_iterator<char>(input),
                              std::istreambuf_iterator<char>());
    }
    const std::string expectedMarker = "CONTENTFORMAT_BEGIN";
    const std::string malformedMarker = "CONTENTFORMAT_BEG1N";
    const std::size_t markerOffset = malformedBytes.find(expectedMarker);
    if (markerOffset == std::string::npos
        || malformedBytes.find(expectedMarker,
                               markerOffset + expectedMarker.size())
            == std::string::npos) {
        std::error_code ignored;
        std::filesystem::remove(malformedOutput, ignored);
        return fail("R24 TABLESTYLE malformed-control marker was not found");
    }
    malformedBytes.replace(markerOffset, expectedMarker.size(),
                           malformedMarker);
    {
        std::ofstream outputStream(malformedOutput,
                                   std::ios::binary | std::ios::trunc);
        outputStream.write(malformedBytes.data(),
                           static_cast<std::streamsize>(malformedBytes.size()));
        if (!outputStream) {
            std::error_code ignored;
            std::filesystem::remove(malformedOutput, ignored);
            return fail("R24 TABLESTYLE malformed-control write failed");
        }
    }
    dx_data malformedReadback;
    dx_iface malformedReader;
    const bool malformedImported = malformedReader.fileImport(
        malformedOutput.string(), &malformedReadback, false);
    {
        std::error_code ignored;
        std::filesystem::remove(malformedOutput, ignored);
    }
    const bool rawMalformedMarkerRetained =
        malformedReadback.rawTableStyles.size() == 1u
        && std::any_of(malformedReadback.rawTableStyles.front().groups.begin(),
                       malformedReadback.rawTableStyles.front().groups.end(),
            [&malformedMarker](const DRW_Variant& group) {
                return group.code() == 1
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr
                    && std::string(group.c_str()) == malformedMarker;
            });
    if (!malformedImported || malformedReadback.tables.size() != 1u
        || !malformedReadback.tableStyles.empty()
        || !rawMalformedMarkerRetained)
        return fail("R24 TABLESTYLE malformed nested markers were not retained raw-only");
    return true;
}

bool r24TableStyleCmcColorAndExportControl(
        dx_iface& writer, dx_data& data, bool binary,
        const std::filesystem::path& output,
        const std::string& sentinel, bool variedCmcColors) {
    const auto destinationIsSentinel = [&]() {
        std::ifstream input(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(input)),
                                   std::istreambuf_iterator<char>());
        return contents == sentinel;
    };
    DRW_TableStyleCellStyle& firstCustomStyle =
        data.tableStyles.front().m_cellStyles.front();
    if (variedCmcColors) {
        DRW_TableStyleContentFormat& format =
            firstCustomStyle.m_contentFormat;
        const std::uint8_t savedMethod = format.m_contentColorCmc.m_method;
        format.m_contentColorCmc.m_method = 0u;
        if (!writer.fileExport(output.string(), DRW::AC1024, binary,
                               &data, false))
            return fail("R24 TABLESTYLE rejected method-zero RGB that DXF can normalize to C2");
        dx_data normalizedColorReadback;
        dx_iface normalizedColorReader;
        if (!normalizedColorReader.fileImport(output.string(),
                &normalizedColorReadback, false)
            || normalizedColorReadback.tableStyles.size() != 1u
            || normalizedColorReadback.tableStyles.front().m_cellStyles.empty())
            return fail("R24 TABLESTYLE method-zero RGB normalization did not read back");
        const DRW_TableStyleContentFormat& normalizedContent =
            normalizedColorReadback.tableStyles.front().m_cellStyles.front()
                .m_contentFormat;
        if (normalizedContent.m_contentColorCmc.m_rgb
                != format.m_contentColorCmc.m_rgb
            || normalizedContent.m_contentColorCmc.m_name
                != format.m_contentColorCmc.m_name
            || normalizedContent.m_contentColorCmc.m_bookName
                != format.m_contentColorCmc.m_bookName
            || normalizedContent.m_contentColorCmc.m_method != 0xC2u)
            return fail("R24 TABLESTYLE method-zero RGB did not normalize to typed C2 with the same color data");

        const int savedRgbForBook = format.m_contentColorCmc.m_rgb;
        if (!destinationIsSentinel()) {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            if (!prior || !(prior << sentinel))
                return fail("could not seed TABLESTYLE book-only refusal destination");
        }
        format.m_contentColorCmc.m_method = 0u;
        format.m_contentColorCmc.m_rgb = -1;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted a color-book name without its truecolor base or replaced the destination");
        format.m_contentColorCmc.m_rgb = savedRgbForBook;
        format.m_contentColorCmc.m_method = savedMethod;

        const int savedRgb = format.m_contentColorCmc.m_rgb;
        format.m_contentColorCmc.m_rgb = 0x1000000;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &data, false)
            || !destinationIsSentinel())
            return fail("R24 TABLESTYLE accepted an out-of-range CMC RGB value or replaced the destination");
        format.m_contentColorCmc.m_rgb = savedRgb;
    }
    if (!writer.fileExport(output.string(), DRW::AC1024, binary,
                           &data, false)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("corrected R24 TABLESTYLE retry failed: "
            + writer.extensionGraphFailureDetail());
    }

    return true;
}
}
