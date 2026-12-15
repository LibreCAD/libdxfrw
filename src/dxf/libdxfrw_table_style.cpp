/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw.h"
#include "libdxfrw_detail.h"
#include "intern/dxfwriter.h"
#include "intern/dxfcode.h"
#include "intern/drw_dbg.h"
#include "intern/dwgsafety.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <typeinfo>

namespace {
bool validTableStyleDxfColor(int index, const DRW_TableStyleCmcColor& cmc) {
    const std::uint8_t nameFlags = static_cast<std::uint8_t>(
        (cmc.m_name.empty() ? 0u : 0x01u)
        | (cmc.m_bookName.empty() ? 0u : 0x02u));
    constexpr std::size_t maxColorNameBytes = 1024u * 1024u;
    const bool combinedNameFits = cmc.m_bookName.empty()
        || (!cmc.m_name.empty()
            && cmc.m_bookName.size() < maxColorNameBytes
            && cmc.m_name.size() <= maxColorNameBytes
                - cmc.m_bookName.size() - 1u);
    if (index < 0 || index > 256 || cmc.m_rgb < -1
        || cmc.m_rgb > 0xFFFFFF || cmc.m_reservedIndex != 0u
        || !isSafeDxfRecordText(cmc.m_name) || !isSafeDxfRecordText(cmc.m_bookName)
        || cmc.m_name.size() > 1024u * 1024u
        || cmc.m_bookName.size() > 1024u * 1024u
        || cmc.m_name.find('$') != std::string::npos
        || cmc.m_bookName.find('$') != std::string::npos
        || !combinedNameFits
        || (cmc.m_flags != 0u && cmc.m_flags != nameFlags))
        return false;
    switch (cmc.m_method) {
    case 0:
        // DXF has no CMC method byte; RGB output normalizes to C2 on
        // readback. Reject only name/book extensions with no RGB base.
        return cmc.m_rgb >= 0
            || (cmc.m_name.empty() && cmc.m_bookName.empty());
    case 0xC1:
        return cmc.m_rgb < 0 && cmc.m_name.empty()
            && cmc.m_bookName.empty() && index == 0;
    case 0xC2:
        return cmc.m_rgb >= 0;
    case 0xC3:
        return cmc.m_rgb < 0 && cmc.m_name.empty()
            && cmc.m_bookName.empty() && index > 0 && index < 256;
    default:
        return false;
    }
}

bool validTableStyleDxfBackgroundColor(
    int index, const DRW_TableStyleCmcColor& cmc) {
    return validTableStyleDxfColor(index, cmc)
        || (index == 256
            && (cmc.m_rgb < 0 || cmc.hasRawDwgPackedValue())
            && cmc.m_name.empty()
            && cmc.m_bookName.empty() && cmc.m_method == 0xC8u
            && cmc.m_flags == 0u && cmc.m_reservedIndex == 0u);
}
} // namespace

bool dxfRW::writeTableStyle(
    DRW_TableStyle *ent, const std::list<DRW_Textstyle>& textStyles) {
    const auto reject = [this](const char *message) {
        DRW_DBG("DXF TABLESTYLE rejected: ");
        DRW_DBG(message);
        DRW_DBG("\n");
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "tablestyle-unsupported-profile", message);
        return failDxfWrite();
    };
    const auto scalarColorIsDxfRepresentable = [](
            int color, const DRW_TableStyleCmcColor& cmc) {
        const std::uint8_t canonical = color == 0 ? 0xC1u
            : color >= 1 && color <= 255 ? 0xC3u : 0u;
        const bool common = cmc.m_name.empty() && cmc.m_bookName.empty()
            && cmc.m_reservedIndex == 0 && cmc.m_flags == 0;
        if (cmc.m_method == 0xC8u)
            return color == 256 && common
                && (cmc.m_rgb < 0 || cmc.hasRawDwgPackedValue());
        return cmc.m_rgb == -1 && common
            && (cmc.m_method == 0 || cmc.m_method == canonical);
    };
    const auto contentFormatColorIsDxfRepresentable =
        [&scalarColorIsDxfRepresentable](
            const DRW_TableStyleContentFormat& format) {
            return scalarColorIsDxfRepresentable(
                format.m_contentColor, format.m_contentColorCmc);
        };
    const auto validValueDataType = [](int value) {
        switch (value) {
        case 0: case 1: case 2: case 4: case 8: case 16:
        case 32: case 64: case 128: case 256: case 512:
            return true;
        default:
            return false;
        }
    };
    const auto validValueUnitType = [](int value) {
        return value == 0 || value == 1 || value == 2
            || value == 4 || value == 8 || value == 0x10
            || value == 0x20 || value == 0x10000;
    };
    const auto validR24ValueUnitType = [](int value) {
        return value == 0 || value == 1 || value == 2
            || value == 4 || value == 8;
    };
    const auto validR24ContentLayout = [](std::uint32_t value) {
        return value == 1u || value == 2u || value == 4u;
    };
    const auto validR24CellAlignment = [](int value) {
        return value >= 1 && value <= 9;
    };
    const auto validR24StyleOverrides = [](std::uint32_t value) {
        return (value & ~std::uint32_t{0x7FFFFu}) == 0u;
    };
    const auto validR24LineWeight = [](int value) {
        static constexpr std::array<int, 27> lineWeights{{
            -3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40,
            50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200,
            211
        }};
        return std::find(lineWeights.begin(), lineWeights.end(), value)
            != lineWeights.end();
    };
    const auto validR24ContentOverrides = [](
            const DRW_TableStyleContentFormat& format) {
        return (format.m_propertyOverrideFlags
                    & ~std::uint32_t{0x1FFu}) == 0u
            && (format.m_propertyFlags & ~std::uint32_t{0x100u}) == 0u
            && (format.m_propertyFlags
                & ~format.m_propertyOverrideFlags) == 0u;
    };
    if (!preflightDxfWrite())
        return reject("TABLESTYLE writer is already in a failed state");
    if (ent == nullptr)
        return reject("TABLESTYLE object is null");
    if (version < DRW::AC1021)
        return reject("TABLESTYLE requires DXF R2007 or later");
    if (ent->handle == 0 || ent->handle == DRW::NoHandle)
        return reject("TABLESTYLE has no writable source handle");
    if (ent->parentHandle == 0 || ent->parentHandle == DRW::NoHandle)
        return reject("TABLESTYLE has no writable parent dictionary handle");
    if (ent->m_name.size() > 255u)
        return reject("TABLESTYLE name exceeds the supported byte length");
    if (!isSafeDxfRecordText(ent->m_name))
        return reject("TABLESTYLE name has unsupported DXF text");

    if (ent->m_r24PrefixPresent) {
        const auto failR24 = [&reject](const char *message) {
            return reject(message);
        };
        const auto r24TextStyleHandleSupported = [this, &textStyles](
                std::uint32_t sourceHandle) {
            if (sourceHandle == 0u)
                return true;
            const DRW_Textstyle *sourceStyle = nullptr;
            std::size_t sourceMatches = 0u;
            for (const DRW_Textstyle& style : textStyles) {
                if (style.handle == sourceHandle) {
                    sourceStyle = &style;
                    ++sourceMatches;
                }
            }
            if (sourceMatches != 1u || sourceStyle == nullptr
                || sourceStyle->name.empty()
                || !isSafeDxfRecordText(sourceStyle->name))
                return false;
            const std::string key = dxfSymbolNameKey(sourceStyle->name);
            const auto emitted = textStyleMap.find(key);
            const std::uint32_t resolved = m_referenceResolver
                ? resolveReference(sourceHandle)
                : remapObjectHandle(sourceHandle);
            return !key.empty() && emitted != textStyleMap.end()
                && emitted->second != 0u && emitted->second == resolved;
        };
        const auto r24BorderLineTypeSupported = [this](
                const DRW_TableStyleBorder& border) {
            return border.m_lineTypeHandle == 0u
                || dxfWriteSourceLinetypeTargetHandle(
                    border.m_lineTypeHandle) != 0u;
        };
        const auto validR24Margins = [](
                const DRW_TableStyleCellStyle& style) {
            const bool unflaggedValuesAreZero =
                style.m_verticalMargin == 0.0
                && style.m_horizontalMargin == 0.0
                && style.m_bottomMargin == 0.0
                && style.m_rightMargin == 0.0
                && style.m_marginHorizontalSpacing == 0.0
                && style.m_marginVerticalSpacing == 0.0;
            if (style.m_marginOverrideFlags == 0)
                return unflaggedValuesAreZero;
            const auto validMargin = [](double value) {
                return std::isfinite(value) && value >= 0.0;
            };
            return style.m_marginOverrideFlags == 1
                && validMargin(style.m_verticalMargin)
                && validMargin(style.m_horizontalMargin)
                && validMargin(style.m_bottomMargin)
                && validMargin(style.m_rightMargin)
                && validMargin(style.m_marginHorizontalSpacing)
                && validMargin(style.m_marginVerticalSpacing);
        };
        const auto validR24Style = [&](
                const DRW_TableStyleCellStyle& style,
                int expectedId, int expectedClass,
                const char *expectedName, std::size_t expectedBorderCount,
                bool hasTextStyle) {
            const DRW_TableStyleContentFormat& format =
                style.m_contentFormat;
            if (style.m_type != 5 || !style.m_hasData
                || !validR24StyleOverrides(style.m_propertyOverrideFlags)
                || (style.m_mergeFlags & ~std::uint32_t{0x18000u}) != 0u
                || !validTableStyleDxfBackgroundColor(style.m_backgroundColor,
                                            style.m_backgroundColorCmc)
                || !validR24ContentLayout(style.m_contentLayout)
                || !validR24ContentOverrides(format)
                || !validValueDataType(format.m_valueDataType)
                || !validR24ValueUnitType(format.m_valueUnitType)
                || format.m_valueFormatString.size() > 1024u * 1024u
                || !isSafeDxfRecordText(format.m_valueFormatString)
                || !std::isfinite(format.m_rotation)
                || !std::isfinite(format.m_blockScale)
                || !validR24CellAlignment(format.m_cellAlignment)
                || !validTableStyleDxfColor(format.m_contentColor,
                                  format.m_contentColorCmc)
                || !r24TextStyleHandleSupported(
                    format.m_textStyleHandle)
                || ((format.m_textStyleHandle != 0u) != hasTextStyle)
                || !std::isfinite(format.m_textHeight)
                || format.m_textHeight < 0.0
                || !validR24Margins(style)
                || style.m_id != expectedId
                || style.m_styleClass != expectedClass
                || style.m_name != expectedName
                || style.m_borders.size() != expectedBorderCount)
                return false;
            for (std::size_t index = 0; index < style.m_borders.size();
                 ++index) {
                const DRW_TableStyleBorder& border = style.m_borders[index];
                if (border.m_edgeFlags != (1 << index)
                    || (border.m_propertyOverrideFlags & ~0x3F) != 0
                    || (border.m_borderType != 1
                        && border.m_borderType != 2)
                    || !validTableStyleDxfColor(border.m_color, border.m_colorCmc)
                    || !validR24LineWeight(border.m_lineWeight)
                    || !r24BorderLineTypeSupported(border)
                    || (border.m_visible != 0 && border.m_visible != 1)
                    || !std::isfinite(border.m_doubleLineSpacing)
                    || border.m_doubleLineSpacing < 0.0)
                    return false;
            }
            return true;
        };
        if (version < DRW::AC1024)
            return failR24("R24 TABLESTYLE requires DXF R2010 or later");
        if (ent->m_r24ClassVersion != 0u
            || (ent->m_r24UnknownValue1 != 0
                && ent->m_r24UnknownValue1 != 8)
            || ent->m_r24UnknownValue2 != 101
            || ent->m_unknownHandle != 0u) {
            DRW_DBG("R24 TABLESTYLE prefix source values: handle=");
            DRW_DBGH(ent->handle);
            DRW_DBG(" class-version=");
            DRW_DBG(static_cast<unsigned>(ent->m_r24ClassVersion));
            DRW_DBG(" value1=");
            DRW_DBG(ent->m_r24UnknownValue1);
            DRW_DBG(" value2=");
            DRW_DBG(ent->m_r24UnknownValue2);
            DRW_DBG(" handle-ref=");
            DRW_DBGH(ent->m_unknownHandle);
            DRW_DBG("\n");
            return failR24("R24 TABLESTYLE prefix is outside the witnessed source profile");
        }
        if (ent->m_flowDirection != 0 || ent->m_flags != 0
            || ent->m_horizontalCellMargin != 0.0
            || ent->m_verticalCellMargin != 0.0
            || ent->m_titleSuppressed || ent->m_headerSuppressed
            || !ent->m_rowStyles.empty() || ent->m_cellStyles.size() != 3u)
            return failR24("R24 TABLESTYLE contains unrepresented legacy fields or style count");
        const auto& tableBorders = ent->m_tableCellStyle.m_borders;
        const bool witnessedTableBorders = tableBorders.empty()
            || (tableBorders.size() == 6u
                && std::all_of(tableBorders.begin(), tableBorders.end(),
                    [](const DRW_TableStyleBorder& border) {
                        return border.m_propertyOverrideFlags == 0
                            && border.m_borderType == 1 && border.m_color == 0
                            && border.m_colorCmc.m_method == 0xC1u
                            && border.m_lineWeight == -2
                            && border.m_lineTypeHandle == 0u
                            && border.m_visible == 0
                            && border.m_doubleLineSpacing == 0.045;
                    }));
        if (!ent->m_tableCellStyle.m_hasData
            || ent->m_tableCellStyle.m_id != 4
            || ent->m_tableCellStyle.m_styleClass != 2
            || ent->m_tableCellStyle.m_name != "Table"
            || !witnessedTableBorders
            || !validR24Style(ent->m_tableCellStyle, 4, 2, "Table",
                              tableBorders.size(), false))
            return failR24("R24 TABLESTYLE default Table cell style is outside the witnessed profile");
        constexpr int kIds[] = {1, 2, 3};
        constexpr int kClasses[] = {1, 1, 2};
        constexpr const char *kNames[] = {"_TITLE", "_HEADER", "_DATA"};
        for (std::size_t index = 0; index < ent->m_cellStyles.size();
             ++index) {
            if (!validR24Style(ent->m_cellStyles[index], kIds[index],
                               kClasses[index], kNames[index],
                               6u, true))
                return failR24("R24 TABLESTYLE cell style is outside the witnessed title/header/data profile");
        }
        for (const DRW_DwgSubrecordRange& range : ent->m_subrecordRanges) {
            if (!range.m_parseComplete)
                return failR24("R24 TABLESTYLE contains an incomplete parsed subrecord");
        }

        const std::uint32_t handle = remapObjectHandle(ent->handle);
        if (handle == 0u || isDxfFixedOutputHandle(handle)
            || !reserveHandle(handle))
            return failR24("R24 TABLESTYLE identity is not uniquely writable");
        RecordStateScope state(*this, ent);
        DxfWriterRecordScope record(*writer);
        bool written = writer->writeString(0, "TABLESTYLE")
            && writer->writeString(5, toHexStr(handle))
            && writeTableEntryAppData(*ent);
        if (!written)
            return failDxfWrite();
        writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
        written = writer->writeString(100, "AcDbTableStyle")
            && writer->writeInt16(70, ent->m_flowDirection)
            && writer->writeUtf8String(3, ent->m_name);
        const auto writeColor = [this](
                int color, const DRW_TableStyleCmcColor& cmc) {
            const int dxfColor = cmc.m_method == 0xC8u ? 257 : color;
            if (!writer->writeInt16(62,
                    static_cast<std::int16_t>(dxfColor))
                || (cmc.m_method != 0xC8u && cmc.m_rgb >= 0
                    && !writer->writeInt32(420, cmc.m_rgb)))
                return false;
            if (cmc.m_name.empty())
                return cmc.m_bookName.empty();
            std::string colorName;
            try {
                if (!cmc.m_bookName.empty()) {
                    colorName.reserve(cmc.m_bookName.size() + 1u
                        + cmc.m_name.size());
                    colorName.append(cmc.m_bookName);
                    colorName.push_back('$');
                }
                colorName.append(cmc.m_name);
            } catch (...) {
                return false;
            }
            return writer->writeUtf8String(430, colorName);
        };
        const auto writeContent = [this, &writeColor](
                const DRW_TableStyleContentFormat& format) {
            const std::uint32_t textStyleHandle =
                format.m_textStyleHandle == 0u ? 0u
                : m_referenceResolver
                    ? resolveReference(format.m_textStyleHandle)
                    : remapObjectHandle(format.m_textStyleHandle);
            if (format.m_textStyleHandle != 0u
                && textStyleHandle == DRW::NoHandle) {
                DRW_DBG("DXF R24 TABLESTYLE unresolved content text style\n");
                return false;
            }
            bool ok = true;
            const auto step = [&ok](const char *field, auto&& emit) {
                if (!ok)
                    return;
                if (!emit()) {
                    DRW_DBG("DXF R24 TABLESTYLE content-format field failed: ");
                    DRW_DBG(field); DRW_DBG("\n");
                    ok = false;
                }
            };
            step("marker", [&]() { return writer->writeString(300, "CONTENTFORMAT"); });
            step("begin", [&]() { return writer->writeString(1, "CONTENTFORMAT_BEGIN"); });
            step("property overrides", [&]() { return writer->writeInt32(90, static_cast<std::int32_t>(format.m_propertyOverrideFlags)); });
            step("property flags", [&]() { return writer->writeInt32(91, static_cast<std::int32_t>(format.m_propertyFlags)); });
            step("data type", [&]() { return writer->writeInt32(92, format.m_valueDataType); });
            step("unit type", [&]() { return writer->writeInt32(93, format.m_valueUnitType); });
            step("format string", [&]() { return writer->writeUtf8String(300, format.m_valueFormatString); });
            step("rotation", [&]() { return writer->writeDouble(40, format.m_rotation); });
            step("block scale", [&]() { return writer->writeDouble(140, format.m_blockScale); });
            step("alignment", [&]() { return writer->writeInt32(94, format.m_cellAlignment); });
            step("content color", [&]() { return writeColor(format.m_contentColor, format.m_contentColorCmc); });
            step("text style handle", [&]() { return writer->writeString(340, toHexStr(textStyleHandle)); });
            step("text height", [&]() { return writer->writeDouble(144, format.m_textHeight); });
            step("end", [&]() { return writer->writeString(309, "CONTENTFORMAT_END"); });
            return ok;
        };
        const auto writeRichCellStyle = [this, &writeColor, &writeContent](
                const DRW_TableStyleCellStyle& style) {
            bool ok = writer->writeString(1, "TABLEFORMAT_BEGIN")
                && writer->writeInt32(90, style.m_type)
                && writer->writeInt16(170, style.m_hasData ? 1 : 0)
                && writer->writeInt32(91,
                    static_cast<std::int32_t>(style.m_propertyOverrideFlags))
                && writer->writeInt32(92,
                    static_cast<std::int32_t>(style.m_mergeFlags))
                && writeColor(style.m_backgroundColor,
                              style.m_backgroundColorCmc)
                && writer->writeInt32(93,
                    static_cast<std::int32_t>(style.m_contentLayout))
                && writeContent(style.m_contentFormat)
                && writer->writeInt16(171,
                    static_cast<std::int16_t>(style.m_marginOverrideFlags));
            if (ok && style.m_marginOverrideFlags != 0) {
                ok = writer->writeString(301, "MARGIN")
                    && writer->writeString(1, "CELLMARGIN_BEGIN")
                    && writer->writeDouble(40, style.m_verticalMargin)
                    && writer->writeDouble(40, style.m_horizontalMargin)
                    && writer->writeDouble(40, style.m_bottomMargin)
                    && writer->writeDouble(40, style.m_rightMargin)
                    && writer->writeDouble(40,
                        style.m_marginHorizontalSpacing)
                    && writer->writeDouble(40,
                        style.m_marginVerticalSpacing)
                    && writer->writeString(309, "CELLMARGIN_END");
            }
            ok = ok && writer->writeInt32(94,
                static_cast<std::int32_t>(style.m_borders.size()));
            for (const DRW_TableStyleBorder& border : style.m_borders) {
                const std::uint32_t lineTypeHandle =
                    border.m_lineTypeHandle == 0u ? 0u
                    : dxfWriteSourceLinetypeTargetHandle(
                        border.m_lineTypeHandle);
                if (border.m_lineTypeHandle != 0u
                    && lineTypeHandle == 0u)
                    return failDxfWrite();
                ok = ok && writer->writeInt32(95, border.m_edgeFlags)
                    && writer->writeString(302, "GRIDFORMAT")
                    && writer->writeString(1, "GRIDFORMAT_BEGIN")
                    && writer->writeInt32(90,
                        border.m_propertyOverrideFlags)
                    && writer->writeInt32(91, border.m_borderType)
                    && writeColor(border.m_color, border.m_colorCmc)
                    && writer->writeInt32(92, border.m_lineWeight)
                    && writer->writeString(340, toHexStr(lineTypeHandle))
                    && writer->writeInt32(93, border.m_visible)
                    && writer->writeDouble(40,
                        border.m_doubleLineSpacing)
                    && writer->writeString(309, "GRIDFORMAT_END");
            }
            ok = ok && writer->writeString(309, "TABLEFORMAT_END")
                && writer->writeString(1, "CELLSTYLE_BEGIN")
                && writer->writeInt32(90, style.m_id)
                && writer->writeInt32(91, style.m_styleClass)
                && writer->writeUtf8String(300, style.m_name)
                && writer->writeString(309, "CELLSTYLE_END");
            if (!ok) {
                DRW_DBG("DXF R24 TABLESTYLE style serialization failed id=");
                DRW_DBG(style.m_id); DRW_DBG("\n");
            }
            return ok;
        };
        written = written && writeRichCellStyle(ent->m_tableCellStyle);
        for (const DRW_TableStyleCellStyle& style : ent->m_cellStyles)
            written = written && writeRichCellStyle(style);
        if (!written) {
            DRW_DBG("DXF R24 TABLESTYLE rich style serialization failed\n");
            return failDxfWrite();
        }
        if (!ent->extData.empty() && !writeExtData(ent->extData)) {
            DRW_DBG("DXF R24 TABLESTYLE XDATA serialization failed\n");
            return failDxfWrite();
        }
        if (writer->hasWriteError() || !preflightDxfWrite()
            || !promoteMintedDxfWriteObjectIdentity(ent->handle, handle)
            || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
            || !record.commit()) {
            DRW_DBG("DXF R24 TABLESTYLE final writer commit failed\n");
            return failDxfWrite();
        }
        state.commit();
        return true;
    }

    if (ent->m_flowDirection < 0 || ent->m_flowDirection > 1)
        return reject("TABLESTYLE flow direction is outside the DXF domain");
    if (ent->m_flags < 0
        || ent->m_flags > std::numeric_limits<std::uint16_t>::max())
        return reject("TABLESTYLE flags are outside the DXF domain");
    if (!std::isfinite(ent->m_horizontalCellMargin)
        || ent->m_horizontalCellMargin < 0.0)
        return reject("TABLESTYLE horizontal cell margin is invalid");
    if (!std::isfinite(ent->m_verticalCellMargin)
        || ent->m_verticalCellMargin < 0.0)
        return reject("TABLESTYLE vertical cell margin is invalid");
    if (ent->m_rowStyles.size() != 3u) {
        DRW_DBG("DXF TABLESTYLE legacyRowStyles/richCellStyles/tableHasData/tableId/tableClass=");
        DRW_DBG(ent->m_rowStyles.size()); DRW_DBG("/");
        DRW_DBG(ent->m_cellStyles.size()); DRW_DBG("/");
        DRW_DBG(ent->m_tableCellStyle.m_hasData ? 1 : 0); DRW_DBG("/");
        DRW_DBG(ent->m_tableCellStyle.m_id); DRW_DBG("/");
        DRW_DBG(ent->m_tableCellStyle.m_styleClass); DRW_DBG("/");
        DRW_DBG("\n");
        return reject("TABLESTYLE does not contain exactly three row styles");
    }
    if (!ent->m_cellStyles.empty())
        return reject("TABLESTYLE contains additional cell styles");
    if (ent->m_tableCellStyle.m_hasData)
        return reject("TABLESTYLE default cell style has represented data");
    if (ent->m_unknownHandle != 0u)
        return reject("TABLESTYLE retains an unresolved object handle");

    const DRW_TableStyleCellStyle& cellStyle = ent->m_tableCellStyle;
    const DRW_TableStyleContentFormat& contentFormat =
        cellStyle.m_contentFormat;
    if (cellStyle.m_type != 0)
        return reject("TABLESTYLE default cell style has a nondefault type");
    if (cellStyle.m_propertyOverrideFlags != 0u)
        return reject("TABLESTYLE default cell style has property overrides");
    if (cellStyle.m_mergeFlags != 0u)
        return reject("TABLESTYLE default cell style has merge flags");
    if (cellStyle.m_backgroundColor != 0)
        return reject("TABLESTYLE default cell style has a background color");
    if (cellStyle.m_contentLayout != 0u)
        return reject("TABLESTYLE default cell style has a content layout");
    if (contentFormat.m_propertyOverrideFlags != 0u)
        return reject("TABLESTYLE content format has property overrides");
    if (contentFormat.m_propertyFlags != 0u)
        return reject("TABLESTYLE content format has property flags");
    if (contentFormat.m_valueDataType != 0)
        return reject("TABLESTYLE content format has a value data type");
    if (contentFormat.m_valueUnitType != 0)
        return reject("TABLESTYLE content format has a value unit type");
    if (!contentFormat.m_valueFormatString.empty())
        return reject("TABLESTYLE content format has a value format string");
    if (contentFormat.m_rotation != 0.0)
        return reject("TABLESTYLE content format has a rotation");
    if (contentFormat.m_blockScale != 1.0)
        return reject("TABLESTYLE content format has a block scale");
    if (contentFormat.m_cellAlignment != 0)
        return reject("TABLESTYLE content format has cell alignment");
    if (contentFormat.m_contentColor != 0
        || !contentFormatColorIsDxfRepresentable(contentFormat))
        return reject("TABLESTYLE content format color is not losslessly representable");
    if (contentFormat.m_textStyleHandle != 0u)
        return reject("TABLESTYLE default content format has a text style handle");
    if (contentFormat.m_textHeight != 0.0)
        return reject("TABLESTYLE default content format has a text height");
    if (cellStyle.m_marginOverrideFlags != 0)
        return reject("TABLESTYLE default cell style has margin overrides");
    if (cellStyle.m_verticalMargin != 0.0
        || cellStyle.m_horizontalMargin != 0.0
        || cellStyle.m_bottomMargin != 0.0
        || cellStyle.m_rightMargin != 0.0
        || cellStyle.m_marginHorizontalSpacing != 0.0
        || cellStyle.m_marginVerticalSpacing != 0.0)
        return reject("TABLESTYLE default cell style has explicit margins");
    if (cellStyle.m_id != 0 || cellStyle.m_styleClass != 0)
        return reject("TABLESTYLE default cell style has an ID or style class");
    if (!cellStyle.m_name.empty())
        return reject("TABLESTYLE default cell style has a name");
    if (!cellStyle.m_borders.empty())
        return reject("TABLESTYLE default cell style has explicit borders");

    std::vector<std::string> textStyleNames;
    try {
        textStyleNames.reserve(ent->m_rowStyles.size());
        for (const DRW_TableStyleRowStyle& row : ent->m_rowStyles) {
            if (!std::isfinite(row.m_textHeight) || row.m_textHeight < 0.0
                || row.m_textAlignment < 0
                || row.m_textAlignment
                    > std::numeric_limits<std::uint16_t>::max()
                || row.m_textColor < 0 || row.m_textColor > 255
                || row.m_fillColor < 0 || row.m_fillColor > 255
                || !scalarColorIsDxfRepresentable(
                    row.m_textColor, row.m_textColorCmc)
                || !scalarColorIsDxfRepresentable(
                    row.m_fillColor, row.m_fillColorCmc)
                || !validValueDataType(row.m_valueDataType)
                || !validValueUnitType(row.m_valueUnitType)
                || !row.m_valueFormatString.empty()
                || row.m_borders.size() != 6u)
                return reject("TABLESTYLE row has unsupported or ambiguous fields");

            if (row.m_textStyleHandle == 0u
                || row.m_textStyleHandle == DRW::NoHandle)
                return reject("TABLESTYLE row has no resolved text style");
            std::size_t sourceTextStyleMatches = 0;
            std::string textStyleName;
            for (const DRW_Textstyle& textStyle : textStyles) {
                if (textStyle.handle != row.m_textStyleHandle)
                    continue;
                textStyleName = textStyle.name;
                ++sourceTextStyleMatches;
            }
            const std::string textStyleKey = dxfSymbolNameKey(textStyleName);
            const std::size_t emittedTextStyleMatches = textStyleKey.empty()
                ? 0u : textStyleMap.count(textStyleKey);
            if (sourceTextStyleMatches != 1u
                || emittedTextStyleMatches != 1u || textStyleName.empty()
                || !isSafeDxfRecordText(textStyleName))
                return reject("TABLESTYLE row text style is not uniquely emitted");
            textStyleNames.push_back(std::move(textStyleName));

            for (std::size_t index = 0; index < row.m_borders.size(); ++index) {
                const DRW_TableStyleBorder& border = row.m_borders[index];
                if (border.m_edgeFlags != (1 << index))
                    return reject("TABLESTYLE legacy border order is not representable");
                if (border.m_propertyOverrideFlags != 0)
                    return reject("TABLESTYLE legacy border has R24 property overrides");
                if (border.m_borderType != 0)
                    return reject("TABLESTYLE legacy border has an R24 border type");
                if (border.m_lineTypeHandle != 0u)
                    return reject("TABLESTYLE legacy border has an R24 linetype handle");
                if (border.m_lineWeight
                        < std::numeric_limits<std::int16_t>::min()
                    || border.m_lineWeight
                        > std::numeric_limits<std::int16_t>::max())
                    return reject("TABLESTYLE border lineweight is outside the DXF domain");
                if (border.m_color < 0 || border.m_color > 255
                    || !scalarColorIsDxfRepresentable(
                        border.m_color, border.m_colorCmc))
                    return reject("TABLESTYLE border color is not losslessly representable");
                if (border.m_visible < 0 || border.m_visible > 1)
                    return reject("TABLESTYLE border visibility is outside the DXF domain");
                if (!std::isfinite(border.m_doubleLineSpacing)
                    || border.m_doubleLineSpacing != 0.0)
                    return reject("TABLESTYLE legacy border has R24 double-line spacing");
            }
        }
    } catch (...) {
        return reject("TABLESTYLE profile validation allocation failed");
    }

    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0 || isDxfFixedOutputHandle(handle) || !reserveHandle(handle))
        return reject("TABLESTYLE identity is not uniquely writable");

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    bool written = writer->writeString(0, "TABLESTYLE")
        && writer->writeString(5, toHexStr(handle))
        && writeTableEntryAppData(*ent);
    if (!written)
        return failDxfWrite();
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    written = writer->writeString(100, "AcDbTableStyle")
        && writer->writeInt16(280, 0)
        && writer->writeUtf8String(3, ent->m_name)
        && writer->writeInt16(70, ent->m_flowDirection)
        && writer->writeInt16(71, ent->m_flags)
        && writer->writeDouble(40, ent->m_horizontalCellMargin)
        && writer->writeDouble(41, ent->m_verticalCellMargin)
        && writer->writeInt16(280, ent->m_titleSuppressed ? 1 : 0)
        && writer->writeInt16(281, ent->m_headerSuppressed ? 1 : 0);

    for (std::size_t index = 0; written && index < ent->m_rowStyles.size(); ++index) {
        const DRW_TableStyleRowStyle& row = ent->m_rowStyles[index];
        written = writer->writeUtf8String(7, textStyleNames[index])
            && writer->writeDouble(140, row.m_textHeight)
            && writer->writeInt16(170, row.m_textAlignment)
            && writer->writeInt16(62, row.m_textColor)
            && writer->writeInt16(63, row.m_fillColor)
            && writer->writeInt16(283, row.m_hasBackgroundColor ? 1 : 0);
        for (int border = 0; written && border < 6; ++border)
            written = writer->writeInt16(
                274 + border,
                row.m_borders[static_cast<std::size_t>(border)].m_lineWeight);
        for (int border = 0; written && border < 6; ++border)
            written = writer->writeInt16(
                284 + border,
                row.m_borders[static_cast<std::size_t>(border)].m_visible);
        for (int border = 0; written && border < 6; ++border)
            written = writer->writeInt16(
                64 + border,
                row.m_borders[static_cast<std::size_t>(border)].m_color);
        written = written
            && writer->writeInt32(90, row.m_valueDataType)
            && writer->writeInt32(91, row.m_valueUnitType);
    }
    if (!written || (!ent->extData.empty() && !writeExtData(ent->extData))
        || writer->hasWriteError() || !preflightDxfWrite()
        || !promoteMintedDxfWriteObjectIdentity(ent->handle, handle)
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writeCellStyleMap(DRW_CellStyleMap *ent) {
    const auto reject = [this](const char *message) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "cellstylemap-unsupported-profile", message);
        return failDxfWrite();
    };
    const auto safeText = [](const std::string& value) {
        return value.size() <= 1024u * 1024u
            && isSafeDxfRecordText(value);
    };
    const auto colorIsDefault = [](
            const DRW_TableStyleCmcColor& color) {
        return color.m_rgb == -1 && color.m_name.empty()
            && color.m_bookName.empty() && color.m_method == 0u
            && color.m_flags == 0u && color.m_reservedIndex == 0u;
    };
    const auto validDataType = [](int value) {
        switch (value) {
        case 0: case 1: case 2: case 4: case 8: case 16:
        case 32: case 64: case 128: case 256: case 512:
            return true;
        default:
            return false;
        }
    };
    const auto validUnitType = [](int value) {
        return value == 0 || value == 1 || value == 2 || value == 4
            || value == 8 || value == 0x10 || value == 0x20
            || value == 0x10000;
    };
    const auto validLineWeight = [](int value) {
        static constexpr std::array<int, 27> lineWeights{{
            -3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40,
            50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200,
            211
        }};
        return std::find(lineWeights.begin(), lineWeights.end(), value)
            != lineWeights.end();
    };
    const auto resolve = [this](std::uint32_t source,
                                std::uint32_t& emitted) {
        // NoHandle is represented by zero in this API. Optional text-style
        // and linetype references therefore serialize as a null handle.
        emitted = source == 0 ? 0
            : m_referenceResolver ? resolveReference(source)
                                  : remapObjectHandle(source);
        return source == 0 || emitted != 0;
    };
    const auto validContent = [&safeText, &validDataType,
                               &validUnitType](
            const DRW_TableStyleContentFormat& format) {
        return (format.m_propertyOverrideFlags & ~std::uint32_t{0x7FFFFu})
                == 0u
            && (format.m_propertyFlags & ~std::uint32_t{0x100u}) == 0u
            // AutoScale's value flag is meaningful only when selected for override.
            && (format.m_propertyFlags
                & ~format.m_propertyOverrideFlags) == 0u
            && validDataType(format.m_valueDataType)
            && validUnitType(format.m_valueUnitType)
            && safeText(format.m_valueFormatString)
            && std::isfinite(format.m_rotation)
            && std::isfinite(format.m_blockScale)
            && format.m_cellAlignment >= 1 && format.m_cellAlignment <= 9
            && validTableStyleDxfColor(format.m_contentColor,
                          format.m_contentColorCmc)
            && format.m_textStyleHandle != DRW::NoHandle
            && std::isfinite(format.m_textHeight);
    };
    const auto invalidStyleReason = [
            &colorIsDefault,
            &validContent, &validLineWeight](
            const DRW_TableStyleCellStyle& style) -> const char* {
        if (style.m_type < 1 || style.m_type > 5)
            return "CELLSTYLEMAP cell-style type is outside 1-5";
        if (!style.m_hasData) {
            const DRW_TableStyleContentFormat& format = style.m_contentFormat;
            const bool noDataIsDefault = style.m_propertyOverrideFlags == 0u
                && style.m_mergeFlags == 0u
                && style.m_backgroundColor == 0
                && colorIsDefault(style.m_backgroundColorCmc)
                && style.m_contentLayout == 0u
                && format.m_propertyOverrideFlags == 0u
                && format.m_propertyFlags == 0u
                && format.m_valueDataType == 0
                && format.m_valueUnitType == 0
                && format.m_valueFormatString.empty()
                && format.m_rotation == 0.0
                && format.m_blockScale == 1.0
                && format.m_cellAlignment == 0
                && format.m_contentColor == 0
                && colorIsDefault(format.m_contentColorCmc)
                && format.m_textStyleHandle == 0u
                && format.m_textHeight == 0.0
                && style.m_marginOverrideFlags == 0
                && style.m_verticalMargin == 0.0
                && style.m_horizontalMargin == 0.0
                && style.m_bottomMargin == 0.0
                && style.m_rightMargin == 0.0
                && style.m_marginHorizontalSpacing == 0.0
                && style.m_marginVerticalSpacing == 0.0
                && style.m_borders.empty();
            return noDataIsDefault ? nullptr
                : "CELLSTYLEMAP absent cell-style data has non-default payload";
        }
        if ((style.m_propertyOverrideFlags & ~std::uint32_t{0x7FFFFu})
                != 0u
            || (style.m_mergeFlags & ~std::uint32_t{0x18000u}) != 0u
            || (style.m_contentLayout & ~std::uint32_t{0x7u}) != 0u
            || !validTableStyleDxfBackgroundColor(style.m_backgroundColor,
                                     style.m_backgroundColorCmc)
            )
            return "CELLSTYLEMAP cell-style flags or background color invalid";
        if (!validContent(style.m_contentFormat))
            return "CELLSTYLEMAP content-format fields are invalid";
        if (style.m_marginOverrideFlags < 0
            || (style.m_marginOverrideFlags & ~0x1) != 0
            || style.m_borders.size() > 6u)
            return "CELLSTYLEMAP margin flags or border count invalid";
        if (style.m_marginOverrideFlags == 0
            && (style.m_verticalMargin != 0.0
                || style.m_horizontalMargin != 0.0
                || style.m_bottomMargin != 0.0
                || style.m_rightMargin != 0.0
                || style.m_marginHorizontalSpacing != 0.0
                || style.m_marginVerticalSpacing != 0.0))
            return "CELLSTYLEMAP unflagged margins contain data";
        const auto finite = [](double value) { return std::isfinite(value); };
        if (!finite(style.m_verticalMargin)
            || !finite(style.m_horizontalMargin)
            || !finite(style.m_bottomMargin) || !finite(style.m_rightMargin)
            || !finite(style.m_marginHorizontalSpacing)
            || !finite(style.m_marginVerticalSpacing))
            return "CELLSTYLEMAP margin contains a non-finite value";
        for (const DRW_TableStyleBorder& border : style.m_borders) {
            if (border.m_edgeFlags < 0 || border.m_edgeFlags > 0x3F
                || (border.m_propertyOverrideFlags & ~0x3F) != 0)
                return "CELLSTYLEMAP border flags are invalid";
            if ((border.m_propertyOverrideFlags & 0x1) != 0
                    ? border.m_borderType < 1 || border.m_borderType > 2
                    : border.m_borderType < 0 || border.m_borderType > 2)
                return "CELLSTYLEMAP border type is invalid";
            if (!validTableStyleDxfColor(border.m_color, border.m_colorCmc))
                return "CELLSTYLEMAP border color is invalid";
            if (!validLineWeight(border.m_lineWeight))
                return "CELLSTYLEMAP border lineweight is invalid";
            if (border.m_visible < 0 || border.m_visible > 1
                || !finite(border.m_doubleLineSpacing))
                return "CELLSTYLEMAP border visibility or spacing is invalid";
            if (border.m_edgeFlags == 0
                && (border.m_propertyOverrideFlags != 0
                    || border.m_borderType != 0 || border.m_color != 0
                    || !colorIsDefault(border.m_colorCmc)
                    || border.m_lineWeight != 0
                    || border.m_lineTypeHandle != 0
                    || border.m_visible != 0
                    || border.m_doubleLineSpacing != 0.0))
                return "CELLSTYLEMAP empty border contains payload";
        }
        return nullptr;
    };

    if (!preflightDxfWrite() || ent == nullptr || version < DRW::AC1021
        || ent->handle == 0 || ent->handle == DRW::NoHandle
        || ent->parentHandle == 0 || ent->parentHandle == DRW::NoHandle
        || ent->m_cellStyles.size() > 100000u
        || ent->m_cellStyles.size()
            > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
        return reject("CELLSTYLEMAP identity or count is not writable");

    std::unordered_set<int> styleIds;
    try {
        styleIds.reserve(ent->m_cellStyles.size());
    } catch (...) {
        return reject("CELLSTYLEMAP identity validation allocation failed");
    }
    for (const DRW_TableStyleCellStyle& style : ent->m_cellStyles) {
        if (const char* reason = invalidStyleReason(style))
            return reject(reason);
        if (style.m_id < 1 || (style.m_id == 4 && version < DRW::AC1024)
            || (style.m_id > 4 && style.m_id < 101)
            || style.m_styleClass < 0 || style.m_styleClass > 2
            || !safeText(style.m_name)
            || !styleIds.insert(style.m_id).second)
            return reject("CELLSTYLEMAP contains an unsupported cell style");
        std::uint32_t ignored = 0;
        if (!resolve(style.m_contentFormat.m_textStyleHandle, ignored))
            return reject("CELLSTYLEMAP content style handle is unresolved");
        for (const DRW_TableStyleBorder& border : style.m_borders) {
            if (!resolve(border.m_lineTypeHandle, ignored))
                return reject("CELLSTYLEMAP border linetype handle is unresolved");
        }
    }

    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0 || isDxfFixedOutputHandle(handle) || !reserveHandle(handle))
        return reject("CELLSTYLEMAP identity is not uniquely writable");

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    bool written = writer->writeString(0, "CELLSTYLEMAP")
        && writer->writeString(5, toHexStr(handle))
        && writeTableEntryAppData(*ent);
    if (!written)
        return failDxfWrite();
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    written = writer->writeString(100, "AcDbCellStyleMap")
        && writer->writeInt32(90,
            static_cast<std::int32_t>(ent->m_cellStyles.size()));

    const auto writeColor = [this](int index,
            const DRW_TableStyleCmcColor& cmc) {
        const int dxfIndex = cmc.m_method == 0xC8u ? 257 : index;
        if (!writer->writeInt16(62, static_cast<std::int16_t>(dxfIndex)))
            return false;
        if (cmc.m_method != 0xC8u && cmc.m_rgb >= 0
            && !writer->writeInt32(420, cmc.m_rgb))
            return false;
        if (cmc.m_name.empty())
            return cmc.m_bookName.empty();
        // DXF represents a color-book CMC as one BOOK$ENTRY group 430 string.
        std::string colorName;
        try {
            if (!cmc.m_bookName.empty()) {
                colorName.reserve(cmc.m_bookName.size() + 1u
                    + cmc.m_name.size());
                colorName.append(cmc.m_bookName);
                colorName.push_back('$');
            }
            colorName.append(cmc.m_name);
        } catch (...) {
            return false;
        }
        return writer->writeUtf8String(430, colorName);
    };
    const auto writeContent = [this, &writeColor, &resolve](
            const DRW_TableStyleContentFormat& format) {
        std::uint32_t textStyleHandle = 0;
        if (!resolve(format.m_textStyleHandle, textStyleHandle))
            return false;
        return writer->writeString(300, "CONTENTFORMAT")
            && writer->writeString(1, "CONTENTFORMAT_BEGIN")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(format.m_propertyOverrideFlags))
            && writer->writeInt32(91,
                static_cast<std::int32_t>(format.m_propertyFlags))
            && writer->writeInt32(92, format.m_valueDataType)
            && writer->writeInt32(93, format.m_valueUnitType)
            && writer->writeUtf8String(300, format.m_valueFormatString)
            && writer->writeDouble(40, format.m_rotation)
            && writer->writeDouble(140, format.m_blockScale)
            && writer->writeInt32(94, format.m_cellAlignment)
            && writeColor(format.m_contentColor,
                          format.m_contentColorCmc)
            && writer->writeString(340, toHexStr(textStyleHandle))
            && writer->writeDouble(144, format.m_textHeight)
            && writer->writeString(309, "CONTENTFORMAT_END");
    };

    for (const DRW_TableStyleCellStyle& style : ent->m_cellStyles) {
        written = written && writer->writeUtf8String(300, "CELLSTYLE")
            && writer->writeString(1, "TABLEFORMAT_BEGIN")
            && writer->writeInt32(90, style.m_type)
            && writer->writeInt16(170, style.m_hasData ? 1 : 0);
        if (style.m_hasData) {
            written = written
                && writer->writeInt32(91,
                    static_cast<std::int32_t>(style.m_propertyOverrideFlags))
                && writer->writeInt32(92,
                    static_cast<std::int32_t>(style.m_mergeFlags))
                && writeColor(style.m_backgroundColor,
                              style.m_backgroundColorCmc)
                && writer->writeInt32(93,
                    static_cast<std::int32_t>(style.m_contentLayout))
                && writeContent(style.m_contentFormat)
                && writer->writeInt16(171,
                    static_cast<std::int16_t>(style.m_marginOverrideFlags));
            if (style.m_marginOverrideFlags != 0) {
                written = written && writer->writeString(301, "MARGIN")
                    && writer->writeString(1, "CELLMARGIN_BEGIN")
                    && writer->writeDouble(40, style.m_verticalMargin)
                    && writer->writeDouble(40, style.m_horizontalMargin)
                    && writer->writeDouble(40, style.m_bottomMargin)
                    && writer->writeDouble(40, style.m_rightMargin)
                    && writer->writeDouble(40,
                        style.m_marginHorizontalSpacing)
                    && writer->writeDouble(40,
                        style.m_marginVerticalSpacing)
                    && writer->writeString(309, "CELLMARGIN_END");
            }
            written = written && writer->writeInt32(94,
                static_cast<std::int32_t>(style.m_borders.size()));
            for (const DRW_TableStyleBorder& border : style.m_borders) {
                if (border.m_edgeFlags == 0) {
                    written = written && writer->writeInt32(95, 0)
                        && writer->writeString(309, "GRIDFORMAT_END");
                    continue;
                }
                std::uint32_t lineTypeHandle = 0;
                if (!resolve(border.m_lineTypeHandle, lineTypeHandle)) {
                    written = false;
                    break;
                }
                written = written && writer->writeInt32(95, border.m_edgeFlags)
                    && writer->writeString(302, "GRIDFORMAT")
                    && writer->writeString(1, "GRIDFORMAT_BEGIN")
                    && writer->writeInt32(90,
                        border.m_propertyOverrideFlags)
                    && writer->writeInt32(91, border.m_borderType)
                    && writeColor(border.m_color, border.m_colorCmc)
                    && writer->writeInt32(92, border.m_lineWeight)
                    && writer->writeString(340, toHexStr(lineTypeHandle))
                    && writer->writeInt32(93, border.m_visible)
                    && writer->writeDouble(40,
                        border.m_doubleLineSpacing)
                    && writer->writeString(309, "GRIDFORMAT_END");
            }
        }
        written = written && writer->writeString(309, "TABLEFORMAT_END")
            && writer->writeString(1, "CELLSTYLE_BEGIN")
            && writer->writeInt32(90, style.m_id)
            && writer->writeInt32(91, style.m_styleClass)
            && writer->writeUtf8String(300, style.m_name)
            && writer->writeString(309, "CELLSTYLE_END");
        if (!written)
            return failDxfWrite();
    }
    if ((!ent->extData.empty() && !writeExtData(ent->extData))
        || writer->hasWriteError() || !preflightDxfWrite())
        return failDxfWrite();
    if (!promoteMintedDxfWriteObjectIdentity(ent->handle, handle))
        return reject("CELLSTYLEMAP minted identity promotion failed");
    if (!bindDxfWriteSourceObjectHandle(ent->handle, handle))
        return reject("CELLSTYLEMAP source identity binding failed");
    if (!record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}
