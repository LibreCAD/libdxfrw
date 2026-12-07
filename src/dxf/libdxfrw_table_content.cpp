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
#include "drw_dxf_capabilities.h"
#include <cerrno>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <new>
#include <set>
#include <sstream>
#include <cassert>
#include <chrono>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_set>
#include "handle_allocator.h"
#include "intern/drw_textcodec.h"
#include "intern/sabheader.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfreader.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfnumber.h"
#include "intern/dxf_hex.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/dxfmaterial.h"
#include "intern/dxf_staged_output.h"
#include "intern/dxf_raster_output.h"
#include "intern/dxf_symbol_output.h"
#include "intern/dxftransparency.h"
#include "intern/dxf_ac1027_bound_layer.h"
#include "intern/dxftablecapacity.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxfattdef.h"
#include "intern/dxfcompound.h"
#include "intern/dxftable.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfblock.h"
#include "intern/dxfblockchildren.h"
#include "intern/dxfentitiessource.h"
#include "intern/dxfwholesource.h"
#include "intern/dxfentitiesauth.h"
#include "intern/dxfmleadercolor.h"
#include "intern/dxfidentitysource.h"
#include "intern/dxfobjectphysicalsource.h"
#include "intern/dxfentitiesdelivery.h"
#include "intern/dxfblockdelivery.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_dxf_output_transaction.h"
#include "intern/dwgsafety.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"

#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"





bool dxfRW::writeTableContent(DRW_TableContentObject *ent) {
    static constexpr std::size_t maxTableCellAttributes = 10000u;
    const auto safeText = [](const UTF8STRING& text) {
        return text.size() <= 16u * 1024u * 1024u
            && isSafeDxfRecordText(text);
    };
    // IDs 1..3 are the built-in title/header/data styles. ID 4 and custom IDs
    // require a uniquely resolved CELLSTYLEMAP entry for this TABLESTYLE.
    const auto tableContentBaseStyleIdIsSupported = [this](
            int styleId, std::uint32_t tableStyleHandle) {
        if (styleId == 0 || (styleId >= 1 && styleId <= 3))
            return true;
        if (styleId == 4 && version < DRW::AC1024)
            return false;
        if (styleId != 4 && styleId < 101)
            return false;
        return std::find(m_resolvedTableStyleBaseIds.begin(),
                         m_resolvedTableStyleBaseIds.end(),
                         std::make_pair(tableStyleHandle, styleId))
            != m_resolvedTableStyleBaseIds.end();
    };
    std::size_t plainContentTextBytes = 0u;
    std::size_t contentFormatTextBytes = 0u;
    const auto cmcIsDefault = [](const DRW_TableStyleCmcColor& color) {
        return color.m_rgb == -1 && color.m_name.empty()
            && color.m_bookName.empty() && color.m_method == 0u
            && color.m_flags == 0u && color.m_reservedIndex == 0u;
    };
    const auto formatIsDefault = [&cmcIsDefault](
            const DRW_TableStyleContentFormat& format) {
        return format.m_propertyOverrideFlags == 0u
            && format.m_propertyFlags == 0u && format.m_valueDataType == 0
            && format.m_valueUnitType == 0
            && format.m_valueFormatString.empty()
            && format.m_rotation == 0.0 && format.m_blockScale == 1.0
            && format.m_cellAlignment == 0 && format.m_contentColor == 0
            && cmcIsDefault(format.m_contentColorCmc)
            && format.m_textStyleHandle == 0u
            && format.m_textHeight == 0.0;
    };
    const auto contentFormatIsSupported = [&safeText, &contentFormatTextBytes](
            const DRW_TableStyleContentFormat& format) {
        const DRW_TableStyleCmcColor& color = format.m_contentColorCmc;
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
        const bool validColor = format.m_contentColor >= 0
            && format.m_contentColor <= 256 && color.m_rgb >= -1
            && color.m_rgb <= 0xFFFFFF && color.m_name.empty()
            && color.m_bookName.empty() && color.m_method == 0u
            && color.m_flags == 0u && color.m_reservedIndex == 0u;
        if ((format.m_propertyOverrideFlags & ~std::uint32_t{0x1FFu}) != 0u
            || (format.m_propertyFlags & ~std::uint32_t{0x100u}) != 0u
            || (format.m_propertyFlags & ~format.m_propertyOverrideFlags) != 0u
            || !validDataType(format.m_valueDataType)
            || !validUnitType(format.m_valueUnitType)
            || format.m_valueFormatString.size() > 1024u * 1024u
            || !safeText(format.m_valueFormatString)
            || format.m_valueFormatString.size()
                > DRW::kMaxDxfBinaryPayloadBytes - contentFormatTextBytes
            || !std::isfinite(format.m_rotation)
            || !std::isfinite(format.m_blockScale)
            || format.m_cellAlignment < 1 || format.m_cellAlignment > 9
            || !validColor
            || !std::isfinite(format.m_textHeight)
            || format.m_textHeight < 0.0)
            return false;
        contentFormatTextBytes += format.m_valueFormatString.size();
        return true;
    };
    const auto styleIsDefault = [&cmcIsDefault, &formatIsDefault](
            const DRW_TableStyleCellStyle& style, int type) {
        return style.m_type == type && !style.m_hasData
            && style.m_propertyOverrideFlags == 0u
            && style.m_mergeFlags == 0u && style.m_backgroundColor == 0
            && cmcIsDefault(style.m_backgroundColorCmc)
            && style.m_contentLayout == 0u
            && formatIsDefault(style.m_contentFormat)
            && style.m_marginOverrideFlags == 0
            && style.m_verticalMargin == 0.0
            && style.m_horizontalMargin == 0.0
            && style.m_bottomMargin == 0.0 && style.m_rightMargin == 0.0
            && style.m_marginHorizontalSpacing == 0.0
            && style.m_marginVerticalSpacing == 0.0 && style.m_id == 0
            && style.m_styleClass == 0 && style.m_name.empty()
            && style.m_borders.empty();
    };
    const auto styleWithMarginsIsSupported = [this, &styleIsDefault,
            &cmcIsDefault, &formatIsDefault, &contentFormatIsSupported](
            const DRW_TableStyleCellStyle& style, int type,
            bool allowSelectedCellBorder) {
        const auto validMargin = [](double value) {
            return std::isfinite(value) && value >= 0.0;
        };
        const bool marginsSupported = style.m_marginOverrideFlags == 1
            && validMargin(style.m_verticalMargin)
            && validMargin(style.m_horizontalMargin)
            && validMargin(style.m_bottomMargin)
            && validMargin(style.m_rightMargin)
            && validMargin(style.m_marginHorizontalSpacing)
            && validMargin(style.m_marginVerticalSpacing);
        const bool marginsAbsent = style.m_marginOverrideFlags == 0
            && style.m_verticalMargin == 0.0
            && style.m_horizontalMargin == 0.0
            && style.m_bottomMargin == 0.0 && style.m_rightMargin == 0.0
            && style.m_marginHorizontalSpacing == 0.0
            && style.m_marginVerticalSpacing == 0.0;
        const auto selectedBorderColorIsSupported = [](
                int color, const DRW_TableStyleCmcColor& cmc) {
            const auto safeColorName = [](const UTF8STRING& value) {
                return value.size() <= 1024u * 1024u
                    && value.find('$') == UTF8STRING::npos
                    && isSafeDxfRecordText(value);
            };
            const std::uint8_t nameFlags = static_cast<std::uint8_t>(
                (cmc.m_name.empty() ? 0u : 0x01u)
                | (cmc.m_bookName.empty() ? 0u : 0x02u));
            constexpr std::size_t maxColorNameBytes = 1024u * 1024u;
            const bool combinedNameFits = cmc.m_bookName.empty()
                || (!cmc.m_name.empty()
                    && cmc.m_bookName.size() < maxColorNameBytes
                    && cmc.m_name.size() <= maxColorNameBytes
                        - cmc.m_bookName.size() - 1u);
            if (color < 0 || color > 256 || cmc.m_rgb < -1
                || cmc.m_rgb > 0xFFFFFF || cmc.m_flags != nameFlags
                || cmc.m_reservedIndex != 0u
                || !safeColorName(cmc.m_name)
                || !safeColorName(cmc.m_bookName)
                || !combinedNameFits)
                return false;
            switch (cmc.m_method) {
            case 0:
                return cmc.m_rgb < 0 && nameFlags == 0u;
            case 0xC1:
                return cmc.m_rgb < 0 && cmc.m_name.empty()
                    && cmc.m_bookName.empty() && color == 0;
            case 0xC2:
                return cmc.m_rgb >= 0;
            case 0xC3:
                return cmc.m_rgb < 0 && cmc.m_name.empty()
                    && cmc.m_bookName.empty() && color > 0 && color < 256;
            default:
                return false;
            }
        };
        const auto isSelectedCellBorder = [this, &cmcIsDefault,
                &selectedBorderColorIsSupported](
                const DRW_TableStyleBorder& border) {
            static constexpr std::array<int, 27> lineWeights{{
                -3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40,
                50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200,
                211
            }};
            const std::uint32_t edgeFlags =
                static_cast<std::uint32_t>(border.m_edgeFlags);
            const bool supportedEdges = edgeFlags != 0u
                && (edgeFlags & ~std::uint32_t{0x3Fu}) == 0u;
            const std::uint32_t propertyFlags =
                static_cast<std::uint32_t>(border.m_propertyOverrideFlags);
            constexpr std::uint32_t supportedPropertyMask = 0x3Fu;
            const bool supportedProperties = propertyFlags != 0u
                && (propertyFlags & ~supportedPropertyMask) == 0u;
            const bool colorOverride = (propertyFlags & 0x08u) != 0u;
            const bool visibilityOverride = (propertyFlags & 0x10u) != 0u;
            const bool typeOverride = (propertyFlags & 0x01u) != 0u;
            const bool lineWeightOverride = (propertyFlags & 0x02u) != 0u;
            const bool lineTypeOverride = (propertyFlags & 0x04u) != 0u;
            const bool spacingOverride = (propertyFlags & 0x20u) != 0u;
            const bool supportedColor = colorOverride
                ? selectedBorderColorIsSupported(
                    border.m_color, border.m_colorCmc)
                : border.m_color == 0
                    && cmcIsDefault(border.m_colorCmc);
            const bool supportedVisibility = visibilityOverride
                ? (border.m_visible == 0 || border.m_visible == 1)
                : border.m_visible == 0;
            const bool supportedTypeAndSpacing = typeOverride
                ? (border.m_borderType == 1 && !spacingOverride
                    && border.m_doubleLineSpacing == 0.0)
                    || (border.m_borderType == 2 && spacingOverride
                        && std::isfinite(border.m_doubleLineSpacing)
                        && border.m_doubleLineSpacing > 0.0)
                : (border.m_borderType == 0 && !spacingOverride
                    && border.m_doubleLineSpacing == 0.0);
            return supportedEdges && supportedProperties
                && supportedColor && supportedVisibility
                && supportedTypeAndSpacing
                && (lineTypeOverride
                    ? dxfWriteSourceLinetypeTargetHandle(
                        border.m_lineTypeHandle) != 0u
                    : border.m_lineTypeHandle == 0u)
                && (lineWeightOverride
                    ? std::find(lineWeights.begin(), lineWeights.end(),
                                border.m_lineWeight) != lineWeights.end()
                    : border.m_lineWeight == 0);
        };
        const bool noBorders = style.m_borders.empty();
        const bool selectedBorder = [&]() {
            if (style.m_borders.empty() || style.m_borders.size() > 6u)
                return false;
            std::uint32_t seenEdges = 0u;
            for (const DRW_TableStyleBorder& border : style.m_borders) {
                if (!isSelectedCellBorder(border))
                    return false;
                const std::uint32_t edgeFlags =
                    static_cast<std::uint32_t>(border.m_edgeFlags);
                if ((seenEdges & edgeFlags) != 0u)
                    return false;
                seenEdges |= edgeFlags;
            }
            return true;
        }();
        const bool selectedStyleContentFormat =
            !formatIsDefault(style.m_contentFormat)
            && contentFormatIsSupported(style.m_contentFormat);
        return styleIsDefault(style, type)
                || (style.m_type == type && style.m_hasData
                    && style.m_propertyOverrideFlags == 0u
                    && style.m_mergeFlags == 0u
                    && style.m_backgroundColor == 0
                    && cmcIsDefault(style.m_backgroundColorCmc)
                    && style.m_contentLayout == 0u
                    && (formatIsDefault(style.m_contentFormat)
                        || selectedStyleContentFormat)
                    && (marginsSupported || marginsAbsent)
                    && (noBorders
                        || (allowSelectedCellBorder && selectedBorder))
                    && (marginsSupported
                        || (allowSelectedCellBorder && selectedBorder)
                        || selectedStyleContentFormat)
                    && style.m_id == 0 && style.m_styleClass == 0
                    && style.m_name.empty());
    };
    const auto scopeWithMarginsIsSupported = [&styleWithMarginsIsSupported](
            const DRW_TableContentDxfMetadata::Scope& scope, int type,
            bool allowSelectedCellBorder) {
        return scope.m_customData == 0 && scope.m_customItems.empty()
            && styleWithMarginsIsSupported(scope.m_style, type,
                                            allowSelectedCellBorder);
    };
    const auto cellStyleIsSupported = [&scopeWithMarginsIsSupported](
            const DRW_TableContentDxfMetadata::Scope& scope) {
        return scopeWithMarginsIsSupported(scope, 1, true);
    };
    const auto rowStyleIsSupported = [&scopeWithMarginsIsSupported](
            const DRW_TableContentDxfMetadata::Scope& scope) {
        return scopeWithMarginsIsSupported(scope, 2, false);
    };
    const auto columnStyleIsSupported = [&scopeWithMarginsIsSupported](
            const DRW_TableContentDxfMetadata::Scope& scope) {
        return scopeWithMarginsIsSupported(scope, 3, false);
    };
    const auto tableStyleWithMarginsIsSupported =
            [&styleWithMarginsIsSupported](
                const DRW_TableStyleCellStyle& style) {
        return styleWithMarginsIsSupported(style, 4, false);
    };
    if (version < DRW::AC1021 || version > DRW::AC1032
        || !preflightTableEntry(ent) || ent->handle == 0u
        || ent->handle == DRW::NoHandle || !ent->m_parseComplete
        || !safeText(ent->m_content.m_name)
        || !safeText(ent->m_content.m_description)
        || (ent->parentHandle != 0u
            && ent->parentHandle != DRW::NoHandle
            && ent->parentHandle != DRW::DwgNamedObjectsDictionaryHandle)
        || !ent->reactorHandles.empty() || ent->xDictHandle != 0u
        || !ent->appData.empty() || !ent->extData.empty()
        || ent->m_content.m_columns.empty()
        || ent->m_content.m_rows.empty()
        || !ent->m_content.m_fieldHandles.empty()
        || !ent->m_content.m_mergedRanges.empty()
        || !ent->m_content.m_subrecordRanges.empty()
        || (ent->m_content.m_tableStyleHandle != 0u
            && std::find(m_resolvedTableStyleHandles.begin(),
                         m_resolvedTableStyleHandles.end(),
                         ent->m_content.m_tableStyleHandle)
                == m_resolvedTableStyleHandles.end())
        || ent->m_content.m_overrideStyleType != 4) {
        return failDxfWrite();
    }

    bool hasBaseStyleReference = false;
    for (const DRW_TableColumn& candidate : ent->m_content.m_columns) {
        if (!tableContentBaseStyleIdIsSupported(
                candidate.m_styleId,
                ent->m_content.m_tableStyleHandle))
            return failDxfWrite();
        hasBaseStyleReference = hasBaseStyleReference
            || candidate.m_styleId != 0;
    }
    for (const DRW_TableRow& candidate : ent->m_content.m_rows) {
        if (!tableContentBaseStyleIdIsSupported(
                candidate.m_styleId,
                ent->m_content.m_tableStyleHandle))
            return failDxfWrite();
        hasBaseStyleReference = hasBaseStyleReference
            || candidate.m_styleId != 0;
        for (const DRW_TableCell& cell : candidate.m_cells) {
            if (!tableContentBaseStyleIdIsSupported(
                    cell.m_styleId, ent->m_content.m_tableStyleHandle))
                return failDxfWrite();
            hasBaseStyleReference = hasBaseStyleReference
                || cell.m_styleId != 0;
        }
    }
    if (hasBaseStyleReference
        && ent->m_content.m_tableStyleHandle == 0u)
        return failDxfWrite();

    const DRW_TableColumn& column = ent->m_content.m_columns.front();
    const DRW_TableRow& row = ent->m_content.m_rows.front();
    const bool multiCellTable = ent->m_content.m_columns.size() != 1u
        || ent->m_content.m_rows.size() != 1u
        || row.m_cells.size() != 1u;
    if (!safeText(column.m_name)
        || !tableContentBaseStyleIdIsSupported(
            column.m_styleId, ent->m_content.m_tableStyleHandle)
        || column.m_overrideStyleType != 3
        || !std::isfinite(column.m_width) || column.m_width < 0.0
        || row.m_cells.size() != ent->m_content.m_columns.size()
        || !tableContentBaseStyleIdIsSupported(
            row.m_styleId, ent->m_content.m_tableStyleHandle)
        || row.m_overrideStyleType != 2
        || !std::isfinite(row.m_height) || row.m_height < 0.0)
    {
        return failDxfWrite();
    }

    const DRW_TableCell& cell = row.m_cells.front();
    const auto defaultBorder = [](const DRW_TableBorder& border) {
        return border.m_lineWeight == 0 && border.m_visible
            && border.m_colorRgb == -1 && border.m_colorMethod == 0u;
    };
    const auto plainScalarContentIsSupported = [&safeText,
            &plainContentTextBytes](
            const DRW_TableCellContent& content) {
        const DRW_CadValue& value = content.m_value;
        if (content.m_type != 1 || content.m_handle != 0u
            || value.m_formatFlags != 0 || value.m_unitType != 0
            || !value.m_formatString.empty()
            || !value.m_valueString.empty() || value.m_handle != 0u)
            return false;
        switch (value.m_dataType) {
        case 1:
            return content.m_text.empty() && value.m_dataSize == 0u
                && value.m_rawData.empty()
                && value.m_value.type() == DRW_Variant::INTEGER
                && value.m_value.code() == 91;
        case 2:
            return content.m_text.empty() && value.m_dataSize == 0u
                && value.m_rawData.empty()
                && value.m_value.type() == DRW_Variant::DOUBLE
                && value.m_value.code() == 140
                && std::isfinite(value.m_value.d_val());
        case 4:
            if (value.m_dataSize != 0u || !value.m_rawData.empty()
                || content.m_text.size()
                > DRW::kMaxDxfBinaryPayloadBytes - plainContentTextBytes)
                return false;
            plainContentTextBytes += content.m_text.size();
            return value.m_value.type() == DRW_Variant::STRING
                && value.m_value.code() == 1
                && value.m_value.c_str() != nullptr
                && content.m_text == value.m_value.c_str()
                && safeText(content.m_text);
        case 8:
            // ODA §20.4.99 defines Date as a length-prefixed Int64 payload.
            return content.m_text.empty() && value.m_dataSize == 8u
                && value.m_rawData.size() == 8u
                && (value.m_value.type() == DRW_Variant::INVALID
                    || (value.m_value.type() == DRW_Variant::BINARY
                        && value.m_value.code() == 310
                        && value.m_value.binary() != nullptr
                        && *value.m_value.binary() == value.m_rawData));
        case 16:
        case 32: {
            const std::uint32_t expectedSize =
                static_cast<std::uint32_t>(value.m_dataType == 16 ? 16 : 24);
            if (!content.m_text.empty()
                || (value.m_dataSize != 0u
                    && value.m_dataSize != expectedSize)
                || !value.m_rawData.empty()
                || value.m_value.type() != DRW_Variant::COORD
                || value.m_value.code() != 11)
                return false;
            const DRW_Coord* point = value.m_value.coord();
            return point != nullptr && std::isfinite(point->x)
                && std::isfinite(point->y)
                && (value.m_dataType == 16 ? point->z == 0.0
                    : std::isfinite(point->z));
        }
        default:
            return false;
        }
    };
    const auto fieldReferenceContentIsSupported = [](
            const DRW_TableCellContent& content) {
        const DRW_CadValue& value = content.m_value;
        return content.m_type == 2 && content.m_handle != 0u
            && content.m_handle != DRW::NoHandle && content.m_text.empty()
            && value.m_formatFlags == 0 && value.m_dataType == 0
            && value.m_dataSize == 0u && value.m_unitType == 0
            && value.m_value.type() == DRW_Variant::INVALID
            && value.m_formatString.empty() && value.m_valueString.empty()
            && value.m_handle == 0u && value.m_rawData.empty();
    };
    const std::size_t textBytesBeforePlainContents = plainContentTextBytes;
    const bool plainScalarContents = !cell.m_hasLinkedData
        && !cell.m_contents.empty() && cell.m_contents.size() <= 10000u
        && std::all_of(cell.m_contents.begin(), cell.m_contents.end(),
                       plainScalarContentIsSupported);
    std::size_t blockContentIndex = 0u;
    const bool blockContentWithAttributes = [&]() {
        if (cell.m_hasLinkedData || cell.m_contents.empty()
            || cell.m_contents.size() > 2u
            || cell.m_attributes.empty()
            || cell.m_attributes.size() > maxTableCellAttributes)
            return false;
        blockContentIndex = cell.m_contents.size() - 1u;
        if (blockContentIndex != 0u) {
            // The all-scalar probe above may have counted this prefix before
            // rejecting the trailing block content. Recount it once for the
            // selected mixed-content profile.
            plainContentTextBytes = textBytesBeforePlainContents;
            if (!plainScalarContentIsSupported(cell.m_contents.front()))
                return false;
        }
        const DRW_TableCellContent& content =
            cell.m_contents[blockContentIndex];
        const DRW_CadValue& value = content.m_value;
        if (content.m_type != 4 || content.m_handle == 0u
            || content.m_handle == DRW::NoHandle || !content.m_text.empty()
            || value.m_formatFlags != 0 || value.m_dataType != 0
            || value.m_dataSize != 0u || value.m_unitType != 0
            || value.m_value.type() != DRW_Variant::INVALID
            || !value.m_formatString.empty() || !value.m_valueString.empty()
            || value.m_handle != 0u || !value.m_rawData.empty())
            return false;
        std::unordered_set<std::uint32_t> attdefHandles;
        try {
            attdefHandles.reserve(cell.m_attributes.size());
            for (std::size_t index = 0;
                 index < cell.m_attributes.size(); ++index) {
                const DRW_TableCellAttribute& attribute =
                    cell.m_attributes[index];
                if (attribute.m_attdefHandle == 0u
                    || attribute.m_attdefHandle == DRW::NoHandle
                    || attribute.m_contentIndex != blockContentIndex
                    || attribute.m_index != static_cast<int>(index + 1u)
                    || !safeText(attribute.m_text)
                    || plainContentTextBytes
                        > DRW::kMaxDxfBinaryPayloadBytes
                    || attribute.m_text.size()
                        > DRW::kMaxDxfBinaryPayloadBytes
                            - plainContentTextBytes
                    || !attdefHandles.insert(
                        attribute.m_attdefHandle).second)
                    return false;
                plainContentTextBytes += attribute.m_text.size();
            }
        } catch (...) {
            return false;
        }
        return true;
    }();
    const bool fieldContentWithReference = !multiCellTable && [&]() {
        if (cell.m_hasLinkedData || cell.m_contents.empty()
            || cell.m_contents.size() > 10000u
            || !cell.m_attributes.empty())
            return false;
        // The all-scalar probe may have counted strings before encountering a
        // FIELD reference. Revalidate the selected ordered composition once
        // so every supported string shares the normal byte budget.
        plainContentTextBytes = textBytesBeforePlainContents;
        std::size_t fieldReferenceCount = 0u;
        for (const DRW_TableCellContent& content : cell.m_contents) {
            if (content.m_type == 2) {
                if (!fieldReferenceContentIsSupported(content))
                    return false;
                ++fieldReferenceCount;
                continue;
            }
            if (content.m_type != 1
                || !plainScalarContentIsSupported(content)
                || content.m_value.m_dataType != 4)
                return false;
        }
        return fieldReferenceCount != 0u;
    }();
    const bool emptyLinkedCell = cell.m_hasLinkedData
        && cell.m_contents.empty();
    const bool emptyPlainCell = !cell.m_hasLinkedData
        && cell.m_contents.empty() && cell.m_attributes.empty();
    contentFormatTextBytes = plainContentTextBytes;
    // These first-cell checks describe only the legacy 1x1 profile. Rectangular
    // tables are validated in full by the multi-cell path below.
    if (!multiCellTable
        && (cell.m_type != 0 || cell.m_edgeFlags != 0 || cell.m_isMerged
        || cell.m_autoFit || cell.m_mergedWidth != 0
        || cell.m_mergedHeight != 0 || cell.m_rotation != 0.0
        || !safeText(cell.m_toolTip) || !cell.m_textStyleName.empty()
        || !tableContentBaseStyleIdIsSupported(
            cell.m_styleId, ent->m_content.m_tableStyleHandle)
        || cell.m_overrideStyleType != 1
        || cell.m_virtualEdgeFlags != 0 || cell.m_overrideFlags != 0u
        || cell.m_valueHandle != 0u || cell.m_textStyleHandle != 0u
        || cell.m_textStyleOverrideHandle != 0u || cell.m_blockHandle != 0u
        || (!emptyLinkedCell && !emptyPlainCell && !plainScalarContents
            && !blockContentWithAttributes && !fieldContentWithReference)
        || (cell.m_hasLinkedData
            && (cell.m_dataLinkHandle == 0u
                || cell.m_dataLinkHandle == DRW::NoHandle))
        || (!cell.m_hasLinkedData
            && (cell.m_dataLinkHandle != 0u
                || cell.m_linkedDataRowCount != 0
                || cell.m_linkedDataColumnCount != 0
                || cell.m_linkedDataUnknown != 0))
        || cell.m_blockScale != 1.0 || cell.m_width != 0.0
        || cell.m_height != 0.0 || cell.m_geometryFlags != 0u
        || cell.m_geometryHandle != 0u || cell.m_geometryRecordFlags != 0u
        || cell.m_geometryTopLeft.x != 0.0
        || cell.m_geometryTopLeft.y != 0.0
        || cell.m_geometryTopLeft.z != 0.0
        || cell.m_geometryCenter.x != 0.0
        || cell.m_geometryCenter.y != 0.0
        || cell.m_geometryCenter.z != 0.0
        || cell.m_contentWidth != 0.0 || cell.m_contentHeight != 0.0
        || cell.m_geometryWidth != 0.0 || cell.m_geometryHeight != 0.0
        || cell.m_textColorRgb != -1 || cell.m_textColorMethod != 0u
        || cell.m_fillColorRgb != -1 || cell.m_fillColorMethod != 0u
        || cell.m_backgroundEnabled || cell.m_textAlignment != 0
        || cell.m_textHeight != 0.0
        || (!plainScalarContents && !blockContentWithAttributes
            && !fieldContentWithReference
            && (!cell.m_attributes.empty() || !cell.m_contents.empty()))
        || !std::all_of(cell.m_borders.begin(), cell.m_borders.end(),
                        defaultBorder))) {
        return failDxfWrite();
    }

    if (!multiCellTable && ent->m_dxfMetadata) {
        const DRW_TableContentDxfMetadata& metadata = *ent->m_dxfMetadata;
        if (metadata.m_columns.size() != ent->m_content.m_columns.size()
            || metadata.m_rows.size() != ent->m_content.m_rows.size()
            || metadata.m_rows.front().m_cells.size() != row.m_cells.size()
            || !scopeWithMarginsIsSupported(
                metadata.m_columns.front(), 3, false)
            || !scopeWithMarginsIsSupported(
                metadata.m_rows.front().m_scope, 2, false)
            || !cellStyleIsSupported(
                metadata.m_rows.front().m_cells.front().m_scope)
            || metadata.m_rows.front().m_cells.front().m_contentFormats.size()
                != cell.m_contents.size()
            || std::any_of(
                metadata.m_rows.front().m_cells.front().m_contentFormats.begin(),
                metadata.m_rows.front().m_cells.front().m_contentFormats.end(),
                [&contentFormatIsSupported](const auto& format) {
                    return format && !contentFormatIsSupported(*format);
                })
            || !metadata.m_rows.front().m_cells.front().m_geometry.empty()
            || !tableStyleWithMarginsIsSupported(metadata.m_tableStyle))
        {
            return failDxfWrite();
        }
    }

    const std::uint32_t handle = remapObjectHandle(ent->handle);
    const std::uint32_t tableStyleHandle =
        ent->m_content.m_tableStyleHandle == 0u
            ? 0u : remapObjectHandle(ent->m_content.m_tableStyleHandle);
    const std::uint32_t dataLinkHandle = cell.m_hasLinkedData
        ? remapObjectHandle(cell.m_dataLinkHandle) : 0u;
    const std::uint32_t blockContentHandle = blockContentWithAttributes
        ? remapObjectHandle(cell.m_contents[blockContentIndex].m_handle) : 0u;
    bool fieldContentReferenceClosed = !fieldContentWithReference;
    if (fieldContentWithReference) {
        fieldContentReferenceClosed = true;
        for (const DRW_TableCellContent& content : cell.m_contents) {
            if (content.m_type != 2)
                continue;
            const std::uint32_t sourceFieldHandle = content.m_handle;
            const std::uint32_t outputFieldHandle =
                remapObjectHandle(sourceFieldHandle);
            const auto emitted =
                m_writingContext.sourceHandleToWrittenObjectMap.find(
                    sourceFieldHandle);
            if (outputFieldHandle == 0u
                || outputFieldHandle == DRW::NoHandle
                || emitted
                    == m_writingContext.sourceHandleToWrittenObjectMap.end()
                || emitted->second != outputFieldHandle
                || m_writtenDxfFieldSourceHandles.count(
                       sourceFieldHandle) != 1u
                || m_writingContext.ambiguousSourceHandles.count(
                       sourceFieldHandle) != 0u
                || m_writingContext.sourceHandleToMintedMap.count(
                       sourceFieldHandle) != 0u
                || m_writingContext.sourceHandleToWrittenTableMap.count(
                       sourceFieldHandle) != 0u) {
                fieldContentReferenceClosed = false;
                break;
            }
        }
    }
    bool blockContentReferencesClosed = !blockContentWithAttributes;
    if (blockContentWithAttributes) {
        const auto blockRecord = m_sourceBlockRecordHandles.find(
            cell.m_contents[blockContentIndex].m_handle);
        blockContentReferencesClosed =
            blockRecord != m_sourceBlockRecordHandles.end()
            && blockRecord->second == blockContentHandle;
        for (const DRW_TableCellAttribute& attribute : cell.m_attributes) {
            const auto emitted =
                m_writingContext.sourceHandleToMintedMap.find(
                    attribute.m_attdefHandle);
            const std::uint32_t definitionHandle =
                remapObjectHandle(attribute.m_attdefHandle);
            blockContentReferencesClosed = blockContentReferencesClosed
                && emitted != m_writingContext.sourceHandleToMintedMap.end()
                && emitted->second == definitionHandle
                && m_writingContext.ambiguousSourceHandles.count(
                       attribute.m_attdefHandle) == 0u
                && m_writingContext.writtenSourceEntityHandles.count(
                       attribute.m_attdefHandle) == 1u;
        }
    }
    if (handle == 0u || handle == DRW::NoHandle
        || isDxfFixedOutputHandle(handle)
        || (ent->m_content.m_tableStyleHandle != 0u
            && (tableStyleHandle == 0u
                || tableStyleHandle == DRW::NoHandle))
        || (cell.m_hasLinkedData
            && (dataLinkHandle == 0u || dataLinkHandle == DRW::NoHandle))
        || (blockContentWithAttributes
            && (blockContentHandle == 0u
                || blockContentHandle == DRW::NoHandle
                || !blockContentReferencesClosed))
        || (fieldContentWithReference
            && !fieldContentReferenceClosed)
        || !reserveHandle(handle))
    {
        return failDxfWrite();
    }

    const auto writeCustomScope = [this](
            const DRW_TableContentDxfMetadata::Scope* scope) {
        const std::int32_t customData = scope ? scope->m_customData : 0;
        return writer->writeInt32(91, customData)
            && writer->writeString(301, "CUSTOMDATA")
            && writer->writeString(1, "DATAMAP_BEGIN")
            && writer->writeInt32(90, 0)
            && writer->writeString(309, "DATAMAP_END");
    };
    const auto writeContentFormat = [this](
            const DRW_TableStyleContentFormat& format) {
        const std::uint32_t sourceTextStyleHandle =
            format.m_textStyleHandle;
        std::uint32_t textStyleHandle = 0u;
        if (sourceTextStyleHandle != 0u) {
            // A TABLECONTENT text-style pointer is a hard reference to a
            // STYLE table record. Require that exact source STYLE to have
            // been emitted, then use its final handle after remapping.
            const auto sourceStyle =
                m_sourceTextStyleNamesByHandle.find(sourceTextStyleHandle);
            const auto emittedStyle =
                m_writingContext.sourceHandleToWrittenTableMap.find(
                    sourceTextStyleHandle);
            if (sourceStyle == m_sourceTextStyleNamesByHandle.end()
                || emittedStyle
                    == m_writingContext.sourceHandleToWrittenTableMap.end())
                return false;
            textStyleHandle = m_referenceResolver
                ? resolveReference(sourceTextStyleHandle)
                : remapObjectHandle(sourceTextStyleHandle);
            if (textStyleHandle == 0u || textStyleHandle == DRW::NoHandle
                || textStyleHandle != emittedStyle->second)
                return false;
        }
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
            && writer->writeInt16(62,
                static_cast<std::int16_t>(format.m_contentColor))
            && (format.m_contentColorCmc.m_rgb < 0
                || writer->writeInt32(420,
                    format.m_contentColorCmc.m_rgb))
            && writer->writeString(340, toHexStr(textStyleHandle))
            && writer->writeDouble(144, format.m_textHeight)
            && writer->writeString(309, "CONTENTFORMAT_END");
    };
    const auto writeStyle = [this, &writeContentFormat](int type,
            const DRW_TableStyleCellStyle* style) {
        const bool hasData = style != nullptr && style->m_hasData;
        if (!writer->writeString(1, "TABLEFORMAT_BEGIN")
            || !writer->writeInt32(90, type)
            || !writer->writeInt16(170, hasData ? 1 : 0))
            return false;
        if (hasData) {
            if (!writer->writeInt32(91,
                    static_cast<std::int32_t>(style->m_propertyOverrideFlags))
                || !writer->writeInt32(92,
                    static_cast<std::int32_t>(style->m_mergeFlags))
                || !writer->writeInt16(62,
                    static_cast<std::int16_t>(style->m_backgroundColor))
                || (style->m_backgroundColorCmc.m_method != 0xC8u
                    && style->m_backgroundColorCmc.m_rgb >= 0
                    && !writer->writeInt32(420,
                        style->m_backgroundColorCmc.m_rgb))
                || !writer->writeInt32(93,
                    static_cast<std::int32_t>(style->m_contentLayout))
                || !writeContentFormat(style->m_contentFormat)
                || !writer->writeInt16(171,
                    static_cast<std::int16_t>(style->m_marginOverrideFlags)))
                return false;
            if (style->m_marginOverrideFlags != 0
                && (!writer->writeString(301, "MARGIN")
                    || !writer->writeString(1, "CELLMARGIN_BEGIN")
                    || !writer->writeDouble(40, style->m_verticalMargin)
                    || !writer->writeDouble(40, style->m_horizontalMargin)
                    || !writer->writeDouble(40, style->m_bottomMargin)
                    || !writer->writeDouble(40, style->m_rightMargin)
                    || !writer->writeDouble(40,
                        style->m_marginHorizontalSpacing)
                    || !writer->writeDouble(40,
                        style->m_marginVerticalSpacing)
                    || !writer->writeString(309, "CELLMARGIN_END")))
                return false;
            if (!writer->writeInt32(94,
                    static_cast<std::int32_t>(style->m_borders.size())))
                return false;
            for (const DRW_TableStyleBorder& border : style->m_borders) {
                const std::uint32_t lineTypeHandle =
                    border.m_lineTypeHandle == 0u ? 0u
                    : dxfWriteSourceLinetypeTargetHandle(
                        border.m_lineTypeHandle);
                if (border.m_lineTypeHandle != 0u
                    && lineTypeHandle == 0u)
                    return false;
                std::string dxfColorName;
                if (!border.m_colorCmc.m_name.empty()) {
                    try {
                        dxfColorName.reserve(
                            border.m_colorCmc.m_name.size()
                            + (border.m_colorCmc.m_bookName.empty()
                                ? 0u
                                : border.m_colorCmc.m_bookName.size() + 1u));
                        if (!border.m_colorCmc.m_bookName.empty()) {
                            dxfColorName.append(
                                border.m_colorCmc.m_bookName);
                            dxfColorName.push_back('$');
                        }
                        dxfColorName.append(border.m_colorCmc.m_name);
                    } catch (...) {
                        return false;
                    }
                }
                if (!writer->writeInt32(95, border.m_edgeFlags)
                    || !writer->writeString(302, "GRIDFORMAT")
                    || !writer->writeString(1, "GRIDFORMAT_BEGIN")
                    || !writer->writeInt32(90,
                        border.m_propertyOverrideFlags)
                    || !writer->writeInt32(91, border.m_borderType)
                    || !writer->writeInt16(62,
                        static_cast<std::int16_t>(border.m_color))
                    || (border.m_colorCmc.m_method != 0xC8u
                        && border.m_colorCmc.m_rgb >= 0
                        && !writer->writeInt32(420,
                            border.m_colorCmc.m_rgb))
                    || (!dxfColorName.empty()
                        && !writer->writeUtf8String(430, dxfColorName))
                    || !writer->writeInt32(92, border.m_lineWeight)
                    || !writer->writeString(340, toHexStr(lineTypeHandle))
                    || !writer->writeInt32(93, border.m_visible)
                    || !writer->writeDouble(40,
                        border.m_doubleLineSpacing)
                    || !writer->writeString(309, "GRIDFORMAT_END"))
                    return false;
            }
        }
        return writer->writeString(309, "TABLEFORMAT_END");
    };
    const auto writeContent = [this, &writeContentFormat](
            const DRW_TableCellContent& content,
            const DRW_TableStyleContentFormat* contentFormat,
            const std::vector<DRW_TableCellAttribute>& attributes,
            std::size_t contentIndex) {
        const auto remapValueHandle = [this](std::uint32_t source) {
            return remapObjectHandle(source);
        };
        std::size_t attributeCount = 0u;
        for (const DRW_TableCellAttribute& attribute : attributes) {
            if (attribute.m_contentIndex == contentIndex)
                ++attributeCount;
        }
        if (attributeCount > maxTableCellAttributes || (content.m_type != 1
                && !(content.m_type == 2 && attributeCount == 0u)
                && content.m_type != 4))
            return false;
        if (!writer->writeString(302, "CONTENT")
            || !writer->writeString(1, "CELLCONTENT_BEGIN")
            || !writer->writeInt32(90, content.m_type))
            return false;
        bool valueWritten = false;
        if (content.m_type == 1) {
            valueWritten = writer->writeString(300, "VALUE")
                && writeDxfFieldValue(writer.get(), version, content.m_value,
                                      remapValueHandle);
        } else {
            const std::uint32_t blockHandle =
                remapObjectHandle(content.m_handle);
            valueWritten = blockHandle != 0u
                && blockHandle != DRW::NoHandle
                && writer->writeString(340, toHexStr(blockHandle));
        }
        if (!valueWritten || !writer->writeInt32(91,
                static_cast<std::int32_t>(attributeCount)))
            return false;
        for (const DRW_TableCellAttribute& attribute : attributes) {
            if (attribute.m_contentIndex != contentIndex)
                continue;
            const std::uint32_t definitionHandle =
                remapObjectHandle(attribute.m_attdefHandle);
            if (definitionHandle == 0u || definitionHandle == DRW::NoHandle
                || !writer->writeString(330, toHexStr(definitionHandle))
                || !writer->writeUtf8String(301, attribute.m_text)
                || !writer->writeInt32(92, attribute.m_index))
                return false;
        }
        return writer->writeString(309, "CELLCONTENT_END")
            && writer->writeString(1, "FORMATTEDCELLCONTENT_BEGIN")
            && writer->writeInt16(170, contentFormat ? 1 : 0)
            && (!contentFormat || writeContentFormat(*contentFormat))
            && writer->writeString(309, "FORMATTEDCELLCONTENT_END");
    };
    if (multiCellTable) {
        // TABLECONTENT already has a row/column grid in the typed model and
        // decoder. A linked-data cell may also carry its own cached scalar
        // contents; the linked target and content list have separate fields.
        constexpr std::size_t maxWritableCells = 10000u;
        const std::size_t columnCount = ent->m_content.m_columns.size();
        const std::size_t rowCount = ent->m_content.m_rows.size();
        if (columnCount == 0u || columnCount > 1000u || rowCount == 0u
            || rowCount > 10000u || rowCount > maxWritableCells / columnCount
            || (ent->m_dxfMetadata
                && (ent->m_dxfMetadata->m_columns.size() != columnCount
                    || ent->m_dxfMetadata->m_rows.size() != rowCount
                    || ent->m_dxfMetadata->m_linkedDataUnknown92 != 0
                    || !tableStyleWithMarginsIsSupported(
                        ent->m_dxfMetadata->m_tableStyle))))
            return failDxfWrite();

        const auto fieldReferenceIsClosed = [this](std::uint32_t sourceHandle) {
            const std::uint32_t outputHandle = remapObjectHandle(sourceHandle);
            const auto emitted =
                m_writingContext.sourceHandleToWrittenObjectMap.find(
                    sourceHandle);
            return outputHandle != 0u && outputHandle != DRW::NoHandle
                && emitted
                    != m_writingContext.sourceHandleToWrittenObjectMap.end()
                && emitted->second == outputHandle
                && m_writtenDxfFieldSourceHandles.count(sourceHandle) == 1u
                && m_writingContext.ambiguousSourceHandles.count(
                       sourceHandle) == 0u
                && m_writingContext.sourceHandleToMintedMap.count(
                       sourceHandle) == 0u
                && m_writingContext.sourceHandleToWrittenTableMap.count(
                       sourceHandle) == 0u;
        };
        const auto blockContentTargetsAreClosed = [this](
                const DRW_TableCell& cell) {
            for (std::size_t contentIndex = 0u;
                 contentIndex < cell.m_contents.size(); ++contentIndex) {
                const DRW_TableCellContent& content =
                    cell.m_contents[contentIndex];
                if (content.m_type != 4)
                    continue;
                const std::uint32_t outputBlockRecord =
                    remapObjectHandle(content.m_handle);
                const auto blockRecord = m_sourceBlockRecordHandles.find(
                    content.m_handle);
                if (content.m_handle == 0u
                    || content.m_handle == DRW::NoHandle
                    || outputBlockRecord == 0u
                    || outputBlockRecord == DRW::NoHandle
                    || blockRecord == m_sourceBlockRecordHandles.end()
                    || blockRecord->second != outputBlockRecord)
                    return false;
                for (const DRW_TableCellAttribute& attribute :
                     cell.m_attributes) {
                    if (attribute.m_contentIndex != contentIndex)
                        continue;
                    const auto emitted =
                        m_writingContext.sourceHandleToMintedMap.find(
                            attribute.m_attdefHandle);
                    const std::uint32_t definitionHandle =
                        remapObjectHandle(attribute.m_attdefHandle);
                    if (attribute.m_attdefHandle == 0u
                        || attribute.m_attdefHandle == DRW::NoHandle
                        || definitionHandle == 0u
                        || definitionHandle == DRW::NoHandle
                        || emitted
                            == m_writingContext.sourceHandleToMintedMap.end()
                        || emitted->second != definitionHandle
                        || m_writingContext.ambiguousSourceHandles.count(
                               attribute.m_attdefHandle) != 0u
                        || m_writingContext.writtenSourceEntityHandles.count(
                               attribute.m_attdefHandle) != 1u)
                        return false;
                }
            }
            return true;
        };

        const std::uint32_t sourceTableStyleHandle =
            ent->m_content.m_tableStyleHandle;
        const auto cellPropertiesSupported = [&safeText, &defaultBorder,
                &tableContentBaseStyleIdIsSupported, sourceTableStyleHandle](
                const DRW_TableCell& cell) {
            return cell.m_type == 0 && cell.m_edgeFlags == 0
                && !cell.m_isMerged && !cell.m_autoFit
                && cell.m_mergedWidth == 0 && cell.m_mergedHeight == 0
                && cell.m_rotation == 0.0 && safeText(cell.m_toolTip)
                && cell.m_textStyleName.empty()
                && tableContentBaseStyleIdIsSupported(
                    cell.m_styleId, sourceTableStyleHandle)
                && cell.m_overrideStyleType == 1
                && cell.m_virtualEdgeFlags == 0 && cell.m_overrideFlags == 0u
                && cell.m_valueHandle == 0u && cell.m_textStyleHandle == 0u
                && cell.m_textStyleOverrideHandle == 0u
                && cell.m_blockHandle == 0u
                && (cell.m_hasLinkedData
                    ? (cell.m_dataLinkHandle != 0u
                        && cell.m_dataLinkHandle != DRW::NoHandle)
                    : (cell.m_dataLinkHandle == 0u
                        && cell.m_linkedDataRowCount == 0
                        && cell.m_linkedDataColumnCount == 0
                        && cell.m_linkedDataUnknown == 0))
                && cell.m_blockScale == 1.0 && cell.m_width == 0.0
                && cell.m_height == 0.0 && cell.m_geometryFlags == 0u
                && cell.m_geometryHandle == 0u
                && cell.m_geometryRecordFlags == 0u
                && cell.m_geometryTopLeft.x == 0.0
                && cell.m_geometryTopLeft.y == 0.0
                && cell.m_geometryTopLeft.z == 0.0
                && cell.m_geometryCenter.x == 0.0
                && cell.m_geometryCenter.y == 0.0
                && cell.m_geometryCenter.z == 0.0
                && cell.m_contentWidth == 0.0 && cell.m_contentHeight == 0.0
                && cell.m_geometryWidth == 0.0 && cell.m_geometryHeight == 0.0
                && cell.m_textColorRgb == -1 && cell.m_textColorMethod == 0u
                && cell.m_fillColorRgb == -1 && cell.m_fillColorMethod == 0u
                && !cell.m_backgroundEnabled && cell.m_textAlignment == 0
                && cell.m_textHeight == 0.0
                && std::all_of(cell.m_borders.begin(), cell.m_borders.end(),
                               defaultBorder);
        };
        const auto blockContentValueIsSupported = [](
                const DRW_TableCellContent& content) {
            const DRW_CadValue& value = content.m_value;
            return content.m_type == 4 && content.m_handle != 0u
                && content.m_handle != DRW::NoHandle
                && content.m_text.empty() && value.m_formatFlags == 0
                && value.m_dataType == 0 && value.m_dataSize == 0u
                && value.m_unitType == 0
                && value.m_value.type() == DRW_Variant::INVALID
                && value.m_handle == 0u && value.m_rawData.empty()
                && value.m_formatString.empty()
                && value.m_valueString.empty();
        };
        const auto blockCellAttributesAreSupported = [&safeText,
                &plainContentTextBytes](const DRW_TableCell& cell) {
            if (cell.m_contents.empty() || cell.m_contents.size() > 2u
                || cell.m_contents.back().m_type != 4
                || (cell.m_contents.size() == 2u
                    && cell.m_contents.front().m_type != 1))
                return false;
            const std::size_t blockContentIndex =
                cell.m_contents.size() - 1u;
            if (cell.m_attributes.size() > maxTableCellAttributes)
                return false;
            std::unordered_set<std::uint32_t> attdefHandles;
            try {
                attdefHandles.reserve(cell.m_attributes.size());
                for (std::size_t index = 0u;
                     index < cell.m_attributes.size(); ++index) {
                    const DRW_TableCellAttribute& attribute =
                        cell.m_attributes[index];
                    if (attribute.m_contentIndex != blockContentIndex
                        || attribute.m_index
                            != static_cast<int>(index + 1u)
                        || attribute.m_attdefHandle == 0u
                        || attribute.m_attdefHandle == DRW::NoHandle
                        || !safeText(attribute.m_text)
                        || plainContentTextBytes
                            > DRW::kMaxDxfBinaryPayloadBytes
                        || attribute.m_text.size()
                            > DRW::kMaxDxfBinaryPayloadBytes
                                - plainContentTextBytes
                        || !attdefHandles.insert(
                            attribute.m_attdefHandle).second)
                        return false;
                    plainContentTextBytes += attribute.m_text.size();
                }
            } catch (...) {
                return false;
            }
            return true;
        };
        const auto witnessedRepeatedBlockCellIsSupported =
                [&blockContentValueIsSupported](
                    const DRW_TableCell& cell) {
            return !cell.m_hasLinkedData && cell.m_attributes.empty()
                && cell.m_contents.size() == 3u
                && cell.m_contents[0].m_type == 4
                && cell.m_contents[1].m_type == 4
                && cell.m_contents[2].m_type == 1
                && cell.m_contents[0].m_handle
                    == cell.m_contents[1].m_handle
                && blockContentValueIsSupported(cell.m_contents[0])
                && blockContentValueIsSupported(cell.m_contents[1]);
        };

        plainContentTextBytes = 0u;
        std::size_t totalContents = 0u;
        for (std::size_t columnIndex = 0u; columnIndex < columnCount;
             ++columnIndex) {
            const DRW_TableColumn& column =
                ent->m_content.m_columns[columnIndex];
            if (!safeText(column.m_name)
                || !tableContentBaseStyleIdIsSupported(
                    column.m_styleId, ent->m_content.m_tableStyleHandle)
                || column.m_overrideStyleType != 3
                || !std::isfinite(column.m_width) || column.m_width < 0.0
                || (ent->m_dxfMetadata
                    && !columnStyleIsSupported(
                        ent->m_dxfMetadata->m_columns[columnIndex])))
                return failDxfWrite();
        }
        for (std::size_t rowIndex = 0u; rowIndex < rowCount; ++rowIndex) {
            const DRW_TableRow& row = ent->m_content.m_rows[rowIndex];
            if (row.m_cells.size() != columnCount
                || !tableContentBaseStyleIdIsSupported(
                    row.m_styleId, ent->m_content.m_tableStyleHandle)
                || row.m_overrideStyleType != 2
                || !std::isfinite(row.m_height) || row.m_height < 0.0
                || (ent->m_dxfMetadata
                    && (ent->m_dxfMetadata->m_rows[rowIndex].m_cells.size()
                            != columnCount
                        || !rowStyleIsSupported(
                            ent->m_dxfMetadata->m_rows[rowIndex].m_scope))))
                return failDxfWrite();
            for (std::size_t columnIndex = 0u; columnIndex < columnCount;
                 ++columnIndex) {
                const DRW_TableCell& cell = row.m_cells[columnIndex];
                if (!cellPropertiesSupported(cell)
                    || cell.m_contents.size() > 10000u - totalContents)
                    return failDxfWrite();
                totalContents += cell.m_contents.size();
                const bool hasBlockContent = std::any_of(
                    cell.m_contents.begin(), cell.m_contents.end(),
                    [](const DRW_TableCellContent& content) {
                        return content.m_type == 4;
                    });
                const bool witnessedRepeatedBlockCell =
                    witnessedRepeatedBlockCellIsSupported(cell);
                if ((!cell.m_attributes.empty() && !hasBlockContent)
                    || (hasBlockContent
                        && (cell.m_hasLinkedData || cell.m_contents.empty()
                            || !blockContentTargetsAreClosed(cell)
                            || (witnessedRepeatedBlockCell
                                ? false
                                : (cell.m_contents.size() > 2u
                                    || cell.m_contents.back().m_type != 4
                                    || (cell.m_contents.size() == 2u
                                        && cell.m_contents.front().m_type != 1)
                                    || !blockContentValueIsSupported(
                                        cell.m_contents.back())
                                    || !blockCellAttributesAreSupported(
                                        cell))))))
                    return failDxfWrite();
                for (const DRW_TableCellContent& content : cell.m_contents) {
                    if (content.m_type == 1) {
                        if (!plainScalarContentIsSupported(content))
                            return failDxfWrite();
                    } else if (content.m_type == 2) {
                        if (cell.m_hasLinkedData
                            || !fieldReferenceContentIsSupported(content)
                            || !fieldReferenceIsClosed(content.m_handle))
                            return failDxfWrite();
                    } else if (content.m_type == 4) {
                        if (!blockContentValueIsSupported(content))
                            return failDxfWrite();
                    } else {
                        return failDxfWrite();
                    }
                }
                if (ent->m_dxfMetadata) {
                    const auto& detail = ent->m_dxfMetadata->m_rows[rowIndex]
                        .m_cells[columnIndex];
                    if (!cellStyleIsSupported(detail.m_scope)
                        || !detail.m_geometry.empty()
                        || detail.m_contentFormats.size()
                            != cell.m_contents.size())
                        return failDxfWrite();
                }
            }
        }
        contentFormatTextBytes = plainContentTextBytes;
        if (ent->m_dxfMetadata) {
            // Recheck style formats after cell values are counted so both
            // payload classes share the aggregate text budget.
            const auto styleContentFormatIsSupported =
                    [&contentFormatIsSupported, &formatIsDefault](
                        const DRW_TableStyleCellStyle& style) {
                return formatIsDefault(style.m_contentFormat)
                    || contentFormatIsSupported(style.m_contentFormat);
            };
            if (!styleContentFormatIsSupported(
                    ent->m_dxfMetadata->m_tableStyle))
                return failDxfWrite();
            for (const auto& column : ent->m_dxfMetadata->m_columns) {
                if (!styleContentFormatIsSupported(column.m_style))
                    return failDxfWrite();
            }
            for (const auto& row : ent->m_dxfMetadata->m_rows) {
                if (!styleContentFormatIsSupported(
                        row.m_scope.m_style))
                    return failDxfWrite();
                for (const auto& cell : row.m_cells) {
                    if (!styleContentFormatIsSupported(
                            cell.m_scope.m_style))
                        return failDxfWrite();
                    for (const auto& format : cell.m_contentFormats) {
                        if (format && !contentFormatIsSupported(*format))
                            return failDxfWrite();
                    }
                }
            }
        }

        const std::uint32_t handle = remapObjectHandle(ent->handle);
        if (handle == 0u || handle == DRW::NoHandle
            || isDxfFixedOutputHandle(handle) || !reserveHandle(handle))
            return failDxfWrite();

        const auto columnScope = [ent](std::size_t index)
                -> const DRW_TableContentDxfMetadata::Scope* {
            return ent->m_dxfMetadata
                ? &ent->m_dxfMetadata->m_columns[index] : nullptr;
        };
        const auto rowScope = [ent](std::size_t index)
                -> const DRW_TableContentDxfMetadata::Scope* {
            return ent->m_dxfMetadata
                ? &ent->m_dxfMetadata->m_rows[index].m_scope : nullptr;
        };
        const auto cellScope = [ent](std::size_t row, std::size_t column)
                -> const DRW_TableContentDxfMetadata::Cell* {
            return ent->m_dxfMetadata
                ? &ent->m_dxfMetadata->m_rows[row].m_cells[column] : nullptr;
        };

        DxfWriterRecordScope record(*writer);
        RecordStateScope state(*this, ent);
        if (!writer->writeString(0, "TABLECONTENT")
            || !writer->writeString(5, toHexStr(handle))
            || !writeTableEntryAppData(*ent))
            return failDxfWrite();
        writeObjectOwner(ent->parentHandle == DRW::NoHandle
                ? 0u : ent->parentHandle);
        if (writer->hasWriteError()
            || !writer->writeString(100, "AcDbLinkedData")
            || !writer->writeUtf8String(1, ent->m_content.m_name)
            || !writer->writeUtf8String(300, ent->m_content.m_description)
            || !writer->writeString(100, "AcDbLinkedTableData")
            || !writer->writeInt32(90,
                static_cast<std::int32_t>(columnCount)))
            return failDxfWrite();

        for (std::size_t columnIndex = 0u; columnIndex < columnCount;
             ++columnIndex) {
            const DRW_TableColumn& column =
                ent->m_content.m_columns[columnIndex];
            if (!writer->writeString(300, "COLUMN")
                || !writer->writeString(1, "LINKEDTABLEDATACOLUMN_BEGIN")
                || !writer->writeUtf8String(300, column.m_name)
                || !writeCustomScope(columnScope(columnIndex))
                || !writer->writeString(309, "LINKEDTABLEDATACOLUMN_END")
                || !writer->writeString(1,
                    "FORMATTEDTABLEDATACOLUMN_BEGIN")
                || !writer->writeString(300, "COLUMNTABLEFORMAT")
                || !writeStyle(3, columnScope(columnIndex)
                    ? &columnScope(columnIndex)->m_style : nullptr)
                || !writer->writeString(309,
                    "FORMATTEDTABLEDATACOLUMN_END")
                || !writer->writeString(1, "TABLECOLUMN_BEGIN")
                || !writer->writeInt32(90, column.m_styleId)
                || !writer->writeDouble(40, column.m_width)
                || !writer->writeString(309, "TABLECOLUMN_END"))
                return failDxfWrite();
        }
        if (!writer->writeInt32(91, static_cast<std::int32_t>(rowCount)))
            return failDxfWrite();
        for (std::size_t rowIndex = 0u; rowIndex < rowCount; ++rowIndex) {
            const DRW_TableRow& row = ent->m_content.m_rows[rowIndex];
            if (!writer->writeString(301, "ROW")
                || !writer->writeString(1, "LINKEDTABLEDATAROW_BEGIN")
                || !writer->writeInt32(90,
                    static_cast<std::int32_t>(row.m_cells.size())))
                return failDxfWrite();
            for (std::size_t columnIndex = 0u;
                 columnIndex < columnCount; ++columnIndex) {
                const DRW_TableCell& cell = row.m_cells[columnIndex];
                const auto* detail = cellScope(rowIndex, columnIndex);
                const std::uint32_t dataLinkHandle = cell.m_hasLinkedData
                    ? remapObjectHandle(cell.m_dataLinkHandle) : 0u;
                if ((cell.m_hasLinkedData
                        && (dataLinkHandle == 0u
                            || dataLinkHandle == DRW::NoHandle))
                    || !writer->writeString(300, "CELL")
                    || !writer->writeString(1,
                        "LINKEDTABLEDATACELL_BEGIN")
                    || !writer->writeInt32(90, cell.m_flags)
                    || !writer->writeUtf8String(300, cell.m_toolTip)
                    || !writeCustomScope(detail ? &detail->m_scope : nullptr)
                    || !writer->writeInt32(92,
                        cell.m_hasLinkedData ? 1 : 0)
                    || (cell.m_hasLinkedData
                        && (!writer->writeString(340,
                                toHexStr(dataLinkHandle))
                            || !writer->writeInt32(93,
                                cell.m_linkedDataRowCount)
                            || !writer->writeInt32(94,
                                cell.m_linkedDataColumnCount)
                            || !writer->writeInt32(96,
                                cell.m_linkedDataUnknown)))
                    || !writer->writeInt32(95,
                        static_cast<std::int32_t>(cell.m_contents.size())))
                    return failDxfWrite();
                for (std::size_t contentIndex = 0u;
                     contentIndex < cell.m_contents.size(); ++contentIndex) {
                    const DRW_TableStyleContentFormat* contentFormat =
                        detail && detail->m_contentFormats[contentIndex]
                        ? detail->m_contentFormats[contentIndex].get() : nullptr;
                    if (!writeContent(cell.m_contents[contentIndex],
                                      contentFormat, cell.m_attributes,
                                      contentIndex))
                        return failDxfWrite();
                }
                if (!writer->writeString(309,
                        "LINKEDTABLEDATACELL_END")
                    || !writer->writeString(1,
                        "FORMATTEDTABLEDATACELL_BEGIN")
                    || !writer->writeString(300, "CELLTABLEFORMAT")
                    || !writeStyle(1, detail
                        ? &detail->m_scope.m_style : nullptr)
                    || !writer->writeString(309,
                        "FORMATTEDTABLEDATACELL_END")
                    || !writer->writeString(1, "TABLECELL_BEGIN")
                    || !writer->writeInt32(90, cell.m_styleId)
                    || !writer->writeInt32(91,
                        static_cast<int>(cell.m_geometryFlags))
                    || !writer->writeString(309, "TABLECELL_END"))
                    return failDxfWrite();
            }
            const auto* rowDetail = rowScope(rowIndex);
            if (!writeCustomScope(rowScope(rowIndex))
                || !writer->writeString(309, "LINKEDTABLEDATAROW_END")
                || !writer->writeString(1,
                    "FORMATTEDTABLEDATAROW_BEGIN")
                || !writer->writeString(300, "ROWTABLEFORMAT")
                || !writeStyle(2, rowDetail ? &rowDetail->m_style : nullptr)
                || !writer->writeString(309,
                    "FORMATTEDTABLEDATAROW_END")
                || !writer->writeString(1, "TABLEROW_BEGIN")
                || !writer->writeInt32(90, row.m_styleId)
                || !writer->writeDouble(40, row.m_height)
                || !writer->writeString(309, "TABLEROW_END"))
                return failDxfWrite();
        }
        if (!writer->writeInt32(92, ent->m_dxfMetadata
                ? ent->m_dxfMetadata->m_linkedDataUnknown92 : 0)
            || !writer->writeString(100, "AcDbFormattedTableData")
            || !writer->writeString(300, "TABLEFORMAT")
            || !writeStyle(4, ent->m_dxfMetadata
                ? &ent->m_dxfMetadata->m_tableStyle : nullptr)
            || !writer->writeInt32(90, 0)
            || !writer->writeString(100, "AcDbTableContent")
            || !writer->writeString(340, toHexStr(tableStyleHandle))
            || writer->hasWriteError())
            return failDxfWrite();
        if (!preflightDxfWrite())
            return failDxfWrite();
        if (!promoteMintedDxfWriteObjectIdentity(ent->handle, handle)
            || !bindDxfWriteSourceObjectHandle(ent->handle, handle))
            return failDxfWrite();
        if (!record.commit())
            return failDxfWrite();
        state.commit();
        return true;
    }
    const auto* contentFormats = ent->m_dxfMetadata
        ? &ent->m_dxfMetadata->m_rows.front().m_cells.front().m_contentFormats
        : nullptr;
    const auto columnScope = ent->m_dxfMetadata
        ? &ent->m_dxfMetadata->m_columns.front() : nullptr;
    const auto rowScope = ent->m_dxfMetadata
        ? &ent->m_dxfMetadata->m_rows.front().m_scope : nullptr;
    DxfWriterRecordScope record(*writer);
    RecordStateScope state(*this, ent);
    if (!writer->writeString(0, "TABLECONTENT")
        || !writer->writeString(5, toHexStr(handle))
        || !writeTableEntryAppData(*ent))
        return failDxfWrite();
    writeObjectOwner(ent->parentHandle == DRW::NoHandle
            ? 0u : ent->parentHandle);
    if (writer->hasWriteError()
        || !writer->writeString(100, "AcDbLinkedData")
        || !writer->writeUtf8String(1, ent->m_content.m_name)
        || !writer->writeUtf8String(300, ent->m_content.m_description)
        || !writer->writeString(100, "AcDbLinkedTableData")
        || !writer->writeInt32(90, 1)
        || !writer->writeString(300, "COLUMN")
        || !writer->writeString(1, "LINKEDTABLEDATACOLUMN_BEGIN")
        || !writer->writeUtf8String(300, column.m_name)
        || !writeCustomScope(columnScope)
        || !writer->writeString(309, "LINKEDTABLEDATACOLUMN_END")
        || !writer->writeString(1, "FORMATTEDTABLEDATACOLUMN_BEGIN")
        || !writer->writeString(300, "COLUMNTABLEFORMAT")
        || !writeStyle(3, columnScope ? &columnScope->m_style : nullptr)
        || !writer->writeString(309, "FORMATTEDTABLEDATACOLUMN_END")
        || !writer->writeString(1, "TABLECOLUMN_BEGIN")
        || !writer->writeInt32(90, column.m_styleId)
        || !writer->writeDouble(40, column.m_width)
        || !writer->writeString(309, "TABLECOLUMN_END")
        || !writer->writeInt32(91, 1)
        || !writer->writeString(301, "ROW")
        || !writer->writeString(1, "LINKEDTABLEDATAROW_BEGIN")
        || !writer->writeInt32(90, 1)
        || !writer->writeString(300, "CELL")
        || !writer->writeString(1, "LINKEDTABLEDATACELL_BEGIN")
        || !writer->writeInt32(90, cell.m_flags)
        || !writer->writeUtf8String(300, cell.m_toolTip)
        || !writeCustomScope(ent->m_dxfMetadata
                ? &ent->m_dxfMetadata->m_rows.front().m_cells.front().m_scope
                : nullptr)
        || !writer->writeInt32(92, cell.m_hasLinkedData ? 1 : 0)) {
        return failDxfWrite();
    }
    if (cell.m_hasLinkedData
        && (!writer->writeString(340, toHexStr(dataLinkHandle))
            || !writer->writeInt32(93, cell.m_linkedDataRowCount)
            || !writer->writeInt32(94, cell.m_linkedDataColumnCount)
            || !writer->writeInt32(96, cell.m_linkedDataUnknown))) {
        return failDxfWrite();
    }
    if (!writer->writeInt32(95,
                static_cast<std::int32_t>(cell.m_contents.size())))
        return failDxfWrite();
    if (plainScalarContents || blockContentWithAttributes
        || fieldContentWithReference) {
        for (std::size_t index = 0; index < cell.m_contents.size(); ++index) {
            const auto* contentFormat = contentFormats
                ? (*contentFormats)[index].get() : nullptr;
            if (!writeContent(cell.m_contents[index], contentFormat,
                              cell.m_attributes, index))
                return failDxfWrite();
        }
    }
    if (!writer->writeString(309, "LINKEDTABLEDATACELL_END")
        || !writer->writeString(1, "FORMATTEDTABLEDATACELL_BEGIN")
        || !writer->writeString(300, "CELLTABLEFORMAT")
        || !writeStyle(1, ent->m_dxfMetadata
            ? &ent->m_dxfMetadata->m_rows.front().m_cells.front()
                .m_scope.m_style
            : nullptr)
        || !writer->writeString(309, "FORMATTEDTABLEDATACELL_END")
        || !writer->writeString(1, "TABLECELL_BEGIN")
        || !writer->writeInt32(90, cell.m_styleId)
        || !writer->writeInt32(91, static_cast<int>(cell.m_geometryFlags))
        || !writer->writeString(309, "TABLECELL_END")
        || !writeCustomScope(rowScope)
        || !writer->writeString(309, "LINKEDTABLEDATAROW_END")
        || !writer->writeString(1, "FORMATTEDTABLEDATAROW_BEGIN")
        || !writer->writeString(300, "ROWTABLEFORMAT")
        || !writeStyle(2, rowScope ? &rowScope->m_style : nullptr)
        || !writer->writeString(309, "FORMATTEDTABLEDATAROW_END")
        || !writer->writeString(1, "TABLEROW_BEGIN")
        || !writer->writeInt32(90, row.m_styleId)
        || !writer->writeDouble(40, row.m_height)
        || !writer->writeString(309, "TABLEROW_END")
        || !writer->writeInt32(92, ent->m_dxfMetadata
                ? ent->m_dxfMetadata->m_linkedDataUnknown92 : 0)
        || !writer->writeString(100, "AcDbFormattedTableData")
        || !writer->writeString(300, "TABLEFORMAT")
        || !writeStyle(4, ent->m_dxfMetadata
            ? &ent->m_dxfMetadata->m_tableStyle : nullptr)
        || !writer->writeInt32(90, 0)
        || !writer->writeString(100, "AcDbTableContent")
        || !writer->writeString(340, toHexStr(tableStyleHandle))) {
        return failDxfWrite();
    }
    if (writer->hasWriteError() || !preflightDxfWrite()
        || !promoteMintedDxfWriteObjectIdentity(ent->handle, handle)
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit()) {
        return failDxfWrite();
    }
    state.commit();
    return true;
}

bool dxfRW::writeTableGeometry(DRW_TableGeometry *ent) {
    const auto fail = [this]() {
        m_writeError = true;
        return false;
    };
    if (version < DRW::AC1021 || version > DRW::AC1032
        || !preflightTableEntry(ent) || ent == nullptr
        || ent->handle == 0u
        || ent->parentHandle == DRW::NoHandle
        || ent->m_rowCount < 0
        || ent->m_rowCount > DRW_TableGeometry::kMaxRows
        || ent->m_columnCount < 0
        || ent->m_columnCount > DRW_TableGeometry::kMaxColumns
        || ent->m_cellCount < 0
        || ent->m_cellCount > DRW_TableGeometry::kMaxCells
        || ent->m_cells.size() != static_cast<std::size_t>(ent->m_cellCount)
        || static_cast<std::int64_t>(ent->m_rowCount)
                * ent->m_columnCount != ent->m_cellCount
        // The current typed/raw reader profile does not yet model these
        // common-object fields for TABLEGEOMETRY. Preserve them by refusal.
        || !ent->reactorHandles.empty() || ent->xDictHandle != 0u
        || !ent->appData.empty() || !ent->extData.empty())
        return fail();

    std::size_t totalContents = 0u;
    for (const DRW_TableGeometryCell& cell : ent->m_cells) {
        // Independent AC1021/24/27 sources cover flag values 3, 4 and 7,
        // null references, planar coordinates, and zero in the unknown
        // content field. ODA §20.4.103 labels the reference as an unknown
        // soft pointer, so non-null targets remain unqualified.
        if ((cell.m_flags != 3 && cell.m_flags != 4 && cell.m_flags != 7)
            || cell.m_unknownHandle != 0u
            || cell.m_contents.size()
                > static_cast<std::size_t>(DRW_TableGeometry::kMaxContentGeometry)
                    - totalContents)
            return fail();
        totalContents += cell.m_contents.size();
        if (!std::isfinite(cell.m_widthWithGap)
            || !std::isfinite(cell.m_heightWithGap)
            || cell.m_widthWithGap < 0.0 || cell.m_heightWithGap < 0.0)
            return fail();
        for (const DRW_TableGeometryContent& content : cell.m_contents) {
            if (!std::isfinite(content.m_topLeft.x)
                || !std::isfinite(content.m_topLeft.y)
                || !std::isfinite(content.m_topLeft.z)
                || !std::isfinite(content.m_center.x)
                || !std::isfinite(content.m_center.y)
                || !std::isfinite(content.m_center.z)
                || !std::isfinite(content.m_contentWidth)
                || !std::isfinite(content.m_contentHeight)
                || !std::isfinite(content.m_width)
                || !std::isfinite(content.m_height)
                || (content.m_hasDwgUnknownValue
                    && (!std::isfinite(content.m_dwgUnknownValue)
                        || content.m_dwgUnknownValue
                            != static_cast<double>(content.m_unknown)))
                || content.m_topLeft.z != 0.0
                || content.m_center.z != 0.0
                || content.m_contentWidth < 0.0
                || content.m_contentHeight < 0.0
                || content.m_width < 0.0 || content.m_height < 0.0
                || content.m_unknown != 0)
                return fail();
        }
    }

    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0u || handle == DRW::NoHandle
        || isDxfFixedOutputHandle(handle) || !reserveHandle(handle))
        return fail();

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (!writer->writeString(0, "TABLEGEOMETRY")
        || !writer->writeString(5, toHexStr(handle))
        || !writeTableEntryAppData(*ent))
        return fail();
    writeObjectOwner(ent->parentHandle);
    if (writer->hasWriteError()
        || !writer->writeString(100, "AcDbTableGeometry")
        || !writer->writeInt32(90, ent->m_rowCount)
        || !writer->writeInt32(91, ent->m_columnCount)
        || !writer->writeInt32(92, ent->m_cellCount))
        return fail();

    for (const DRW_TableGeometryCell& cell : ent->m_cells) {
        if (!writer->writeInt32(93, cell.m_flags)
            || !writer->writeDouble(40, cell.m_widthWithGap)
            || !writer->writeDouble(41, cell.m_heightWithGap)
            || !writer->writeString(330, "0")
            || !writer->writeInt32(94,
                static_cast<std::int32_t>(cell.m_contents.size())))
            return fail();
        for (const DRW_TableGeometryContent& content : cell.m_contents) {
            if (!writer->writeDouble(10, content.m_topLeft.x)
                || !writer->writeDouble(20, content.m_topLeft.y)
                || !writer->writeDouble(30, content.m_topLeft.z)
                || !writer->writeDouble(11, content.m_center.x)
                || !writer->writeDouble(21, content.m_center.y)
                || !writer->writeDouble(31, content.m_center.z)
                || !writer->writeDouble(43, content.m_contentWidth)
                || !writer->writeDouble(44, content.m_contentHeight)
                || !writer->writeDouble(45, content.m_width)
                || !writer->writeDouble(46, content.m_height)
                || !writer->writeInt32(95, content.m_unknown))
                return fail();
        }
    }

    if (writer->hasWriteError() || !preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit())
        return fail();
    state.commit();
    return true;
}

bool dxfRW::writeDictionaryVar(DRW_DictionaryVar *ent) {
    if (version < DRW::AC1014 || !preflightTableEntry(ent)
        || ent->handle == 0) {
        m_writeError = true;
        return false;
    }
    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0 || isDxfFixedOutputHandle(handle)
        || !reserveHandle(handle)) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (!writer->writeString(0, "DICTIONARYVAR")
        || !writer->writeString(5, toHexStr(handle)))
        return false;
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    //DICTIONARYVAR uses the literal subclass marker "DictionaryVariables"
    //(NOT "AcDbDictionaryVar"); confirmed against ezdxf 1.4.4.
    writer->writeString(100, "DictionaryVariables");
    writer->writeInt16(280, static_cast<int>(ent->m_schema));
    writer->writeUtf8String(1, ent->m_value);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (writer->hasWriteError()) {
        m_writeError = true;
        return false;
    }
    if (!preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeRasterVariables(DRW_RasterVariables *ent) {
    if (ent == nullptr || writer == nullptr || ent->m_classVersion != 0
        || (ent->m_imageFrame != 0 && ent->m_imageFrame != 1)
        || (ent->m_imageQuality != 0 && ent->m_imageQuality != 1)
        || ent->m_units < 0 || ent->m_units > 8)
        return false;
    if (!preflightTableEntry(ent))
        return false;
    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (sourceHandle != 0u
        && (emittedHandle == 0u || emittedHandle == DRW::NoHandle
            || isDxfFixedOutputHandle(emittedHandle)))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (sourceHandle == 0u) {
        if (!allocateDxfHandle(emittedHandle))
            return false;
    } else if (!reserveHandle(emittedHandle)) {
        return failDxfWrite();
    }
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "RASTERVARIABLES");
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbRasterVariables");
    writer->writeInt32(90, ent->m_classVersion);
    writer->writeInt16(70, ent->m_imageFrame);
    writer->writeInt16(71, ent->m_imageQuality);
    writer->writeInt16(72, ent->m_units);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (writer->hasWriteError()) {
        m_writeError = true;
        return false;
    }
    if (!preflightDxfWrite()
        || (sourceHandle != 0u
            && !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writeGeoData(DRW_GeoData *ent) {
    if (ent == nullptr || writer == nullptr)
        return false;

    const std::int32_t objectVersion = ent->m_version != 0
        ? ent->m_version : 2;
    // ODA §20.4.78 identifies version 3 for R2013 and its fields as the
    // version-2 layout; an ODA R2013 DXF witness emits version 3 as well.
    // Autodesk's published DXF table lists only object versions 1 and 2.
    if (objectVersion < 1 || objectVersion > 3
        || (objectVersion == 3 && version < DRW::AC1027))
        return false;
    // Autodesk's modern GEODATA DXF group-70 domain is 0..3. Version 1 uses
    // group 70 for legacy control flags and is validated by its separate map.
    if (objectVersion >= 2
        && (ent->m_coordinatesType < 0 || ent->m_coordinatesType > 3))
        return false;
    // Autodesk's GEODATA DXF definition uses AcDb::UnitsValue for groups
    // 91/92: Undefined through US Survey Mile are values 0..24.
    if (objectVersion >= 2
        && (ent->m_horizontalUnits < 0 || ent->m_horizontalUnits > 24
            || ent->m_verticalUnits < 0 || ent->m_verticalUnits > 24))
        return false;
    // Autodesk's modern GEODATA DXF group-95 scale method is 1 (none),
    // 2 (user factor), 3 (grid scale at reference point), or 4 (prismoidal).
    if (objectVersion >= 2
        && (ent->m_scaleEstimationMethod < 1
            || ent->m_scaleEstimationMethod > 4))
        return false;

    std::string normalizedDefinition;
    std::string_view definition = ent->m_coordinateSystemDefinition;
    const bool hasDefinitionLineBreak =
        definition.find('\n') != std::string_view::npos;
    const bool binaryLineBreak = binFile && hasDefinitionLineBreak;
    if (hasDefinitionLineBreak && !binaryLineBreak) {
        normalizedDefinition.assign(definition);
        for (std::string::size_type pos = normalizedDefinition.find('\n');
             pos != std::string::npos;
             pos = normalizedDefinition.find('\n', pos + 2)) {
            normalizedDefinition.replace(pos, 1, "^J");
        }
        definition = normalizedDefinition;
    }

    const auto finite = [](double value) { return std::isfinite(value); };
    const auto finitePoint = [&finite](const DRW_Coord& point) {
        return finite(point.x) && finite(point.y) && finite(point.z);
    };
    const auto civilHasValues = [](const DRW_GeoDataLegacyCivil& civil) {
        return civil.m_present || civil.m_transformLocalToGrid
            || civil.m_localReferencePoint != std::array<double, 2>{{0.0, 0.0}}
            || civil.m_gridReferencePoint != std::array<double, 2>{{0.0, 0.0}}
            || civil.m_localReferencePointNumber != 0
            || civil.m_gridReferencePointNumber != 0
            || civil.m_useRotationPoints
            || civil.m_localRotationPoint != std::array<double, 2>{{0.0, 0.0}}
            || civil.m_gridRotationPoint != std::array<double, 2>{{0.0, 0.0}}
            || civil.m_rotationAngle != 0.0 || civil.m_gridAzimuth != 0.0
            || civil.m_scaleEstimationMethod != 0
            || civil.m_ambiguous141Value != 0.0
            || civil.m_enableSeaLevelCorrection
            || civil.m_seaLevelElevation != 0.0
            || civil.m_coordinateProjectionRadius != 0.0;
    };
    const auto legacyHasValues = [&civilHasValues](const DRW_GeoDataLegacy& legacy) {
        return legacy.m_controlFlags != 0
            || legacy.m_geolocation != std::array<double, 3>{{0.0, 0.0, 0.0}}
            || legacy.m_secondWcsPoint.x != 0.0
            || legacy.m_secondWcsPoint.y != 0.0
            || legacy.m_secondWcsPoint.z != 0.0
            || legacy.m_northDirectionAngle != 0.0
            || legacy.m_drawingScales != std::array<double, 3>{{1.0, 1.0, 1.0}}
            || legacy.m_mapUnits != 0.0 || legacy.m_dwgUnits != 0
            || !legacy.m_coordinateSystemDescription.empty()
            || !legacy.m_coordinateSystemDatum.empty()
            || civilHasValues(legacy.m_civil);
    };
    const auto civilTailHasValues = [](const DRW_GeoCivilTail& tail) {
        return tail.m_present || !tail.m_hasCivilData || tail.m_reservedFlag1
            || tail.m_referenceCoordinates
                != std::array<double, 4>{{0.0, 0.0, 0.0, 0.0}}
            || tail.m_reservedLongs != std::array<std::int32_t, 2>{{0, 0}}
            || tail.m_reservedCoordinates
                != std::array<double, 4>{{0.0, 0.0, 0.0, 0.0}}
            || tail.m_reservedFlag2 || tail.m_northDirectionDegrees != 0.0
            || tail.m_northDirectionRadians != 0.0
            || tail.m_scaleEstimationMethod != 1
            || tail.m_userSpecifiedScaleFactor != 1.0
            || tail.m_enableSeaLevelCorrection
            || tail.m_seaLevelElevation != 0.0
            || tail.m_coordinateProjectionRadius != 0.0;
    };
    const auto finiteMesh = [&finite](const DRW_GeoMeshPoint& point) {
        return finite(point.m_source.x) && finite(point.m_source.y)
            && point.m_source.z == 0.0
            && finite(point.m_destination.x) && finite(point.m_destination.y)
            && point.m_destination.z == 0.0;
    };

    // The DXF Geo-Mesh is 2D in both published field maps. Reject coordinates
    // this writer cannot represent instead of silently discarding Z.
    if (ent->m_points.size() > 100000u || ent->m_faces.size() > 100000u
        || !std::all_of(ent->m_points.begin(), ent->m_points.end(), finiteMesh))
        return false;

    if (objectVersion == 1) {
        const DRW_GeoDataLegacyCivil& civil = ent->m_legacy.m_civil;
        const auto finiteArray = [&finite](const auto& values) {
            return std::all_of(values.begin(), values.end(), finite);
        };
        const auto representableText = [this](std::string_view value) {
            return isSafeDxfRecordText(value)
                && (writer->usesCompatibleModernDxfUtf8() && binFile
                        ? value.size() <= 255u
                        : writer->fromUtf8String(value).size() <= 255u);
        };
        const auto representableDefinition = [&]() {
            if (binaryLineBreak)
                return definition.find('\0') == std::string_view::npos
                    && definition.find('\r') == std::string_view::npos
                    && (writer->usesCompatibleModernDxfUtf8()
                            ? definition.size() <= 255u
                            : writer->fromUtf8String(definition).size() <= 255u);
            if (!hasDefinitionLineBreak)
                return representableText(definition);
            if (!isSafeDxfRecordText(definition))
                return false;
            const std::size_t encodedBytes = writer->fromUtf8String(definition).size();
            // The validation view maps each LF to ^J. Generic ASCII text
            // encoding quotes that caret, while the dedicated writer emits
            // only the two-byte LF escape; subtract that extra byte per LF.
            const std::size_t newlineCount = hasDefinitionLineBreak
                ? static_cast<std::size_t>(std::count(
                    ent->m_coordinateSystemDefinition.begin(),
                    ent->m_coordinateSystemDefinition.end(), '\n')) : 0u;
            return encodedBytes >= newlineCount && encodedBytes - newlineCount <= 255u;
        };

        // Reject rather than silently discard values that belong to the
        // modern field map, the distinct DWG CIVIL tail, or an unsupported
        // legacy string width. This validation is intentionally before any
        // record or writer state mutation so a corrected call can be retried.
        if (ent->m_legacy.m_controlFlags < std::numeric_limits<std::int16_t>::min()
            || ent->m_legacy.m_controlFlags > std::numeric_limits<std::int16_t>::max()
            || !finitePoint(ent->m_designPoint)
            || !finitePoint(ent->m_legacy.m_secondWcsPoint)
            || !finitePoint(ent->m_upDirection)
            || !finiteArray(ent->m_legacy.m_geolocation)
            || !finiteArray(ent->m_legacy.m_drawingScales)
            || !finite(ent->m_legacy.m_northDirectionAngle)
            || !finite(ent->m_legacy.m_mapUnits)
            || !finiteArray(civil.m_localReferencePoint)
            || !finiteArray(civil.m_gridReferencePoint)
            || !finiteArray(civil.m_localRotationPoint)
            || !finiteArray(civil.m_gridRotationPoint)
            || !finite(civil.m_rotationAngle) || !finite(civil.m_gridAzimuth)
            || !finite(civil.m_ambiguous141Value)
            || !finite(civil.m_seaLevelElevation)
            || !finite(civil.m_coordinateProjectionRadius)
            || !representableDefinition()
            || !representableText(ent->m_geoRssTag)
            || !representableText(ent->m_legacy.m_coordinateSystemDescription)
            || !representableText(ent->m_legacy.m_coordinateSystemDatum)
            || !representableText(ent->m_observationFromTag)
            || !representableText(ent->m_observationToTag)
            || !representableText(ent->m_observationCoverageTag)
            || (!civil.m_present && civilHasValues(civil))
            || civilTailHasValues(ent->m_civilTail)
            || ent->m_coordinatesType != 0
            || ent->m_referencePoint.x != 0.0 || ent->m_referencePoint.y != 0.0
            || ent->m_referencePoint.z != 0.0
            || ent->m_northDirection.x != 0.0 || ent->m_northDirection.y != 1.0
            || ent->m_northDirection.z != 0.0
            || ent->m_horizontalUnitScale != 1.0
            || ent->m_verticalUnitScale != 1.0
            || ent->m_horizontalUnits != 0 || ent->m_verticalUnits != 0
            || ent->m_scaleEstimationMethod != 1
            || ent->m_userSpecifiedScaleFactor != 1.0
            || ent->m_enableSeaLevelCorrection
            || ent->m_seaLevelElevation != 0.0
            || ent->m_coordinateProjectionRadius != 0.0) {
            return false;
        }
    } else {
        const DRW_GeoDataLegacy& legacy = ent->m_legacy;
        const auto finiteArray = [&finite](const auto& values) {
            return std::all_of(values.begin(), values.end(), finite);
        };
        const auto safeText = [](std::string_view value) {
            return isSafeDxfRecordText(value);
        };
        const bool safeDefinition = binaryLineBreak
            ? definition.find('\0') == std::string_view::npos
                && definition.find('\r') == std::string_view::npos
            : safeText(definition);
        if (!safeDefinition || !safeText(ent->m_geoRssTag)
            || !safeText(ent->m_observationFromTag)
            || !safeText(ent->m_observationToTag)
            || !safeText(ent->m_observationCoverageTag)
            || !finitePoint(ent->m_designPoint)
            || !finitePoint(ent->m_referencePoint)
            || !finitePoint(ent->m_upDirection)
            || !finitePoint(ent->m_northDirection)
            // Modern GEODATA DXF has only groups 12 and 22 for north;
            // a nonzero Z cannot be represented by this record.
            || ent->m_northDirection.z != 0.0
            || !finite(ent->m_horizontalUnitScale)
            || !finite(ent->m_verticalUnitScale)
            || !finite(ent->m_userSpecifiedScaleFactor)
            || !finite(ent->m_seaLevelElevation)
            || !finite(ent->m_coordinateProjectionRadius)
            || !finiteArray(legacy.m_geolocation)
            || !finitePoint(legacy.m_secondWcsPoint)
            || !finite(legacy.m_northDirectionAngle)
            || !finiteArray(legacy.m_drawingScales)
            || !finite(legacy.m_mapUnits)
            || !finiteArray(legacy.m_civil.m_localReferencePoint)
            || !finiteArray(legacy.m_civil.m_gridReferencePoint)
            || !finiteArray(legacy.m_civil.m_localRotationPoint)
            || !finiteArray(legacy.m_civil.m_gridRotationPoint)
            || !finite(legacy.m_civil.m_rotationAngle)
            || !finite(legacy.m_civil.m_gridAzimuth)
            || !finite(legacy.m_civil.m_ambiguous141Value)
            || !finite(legacy.m_civil.m_seaLevelElevation)
            || !finite(legacy.m_civil.m_coordinateProjectionRadius)
            || legacyHasValues(legacy)
            || civilTailHasValues(ent->m_civilTail))
            return false;
    }

    std::uint32_t hostBlockHandle = 0u;
    if (ent->m_hostBlockHandle != 0u) {
        if (ent->m_hostBlockHandle == DRW::NoHandle)
            return false;
        hostBlockHandle = remapObjectHandle(ent->m_hostBlockHandle);
        if (hostBlockHandle == 0u || hostBlockHandle == DRW::NoHandle)
            return false;
    }

    if (!preflightTableEntry(ent))
        return false;

    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (sourceHandle != 0u
        && (emittedHandle == 0u || emittedHandle == DRW::NoHandle
            || isDxfFixedOutputHandle(emittedHandle)))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (sourceHandle == 0u) {
        if (!allocateDxfHandle(emittedHandle))
            return false;
    } else if (!reserveHandle(emittedHandle)) {
        return failDxfWrite();
    }
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "GEODATA");
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbGeoData");
    writer->writeInt32(90, objectVersion);
    if (hostBlockHandle != 0u)
        writer->writeString(330, toHexStr(hostBlockHandle));

    if (objectVersion == 1) {
        const DRW_GeoDataLegacy& legacy = ent->m_legacy;
        const DRW_GeoDataLegacyCivil& civil = legacy.m_civil;
        writer->writeInt16(70, legacy.m_controlFlags);
        writer->writeDouble(10, ent->m_designPoint.x);
        writer->writeDouble(20, ent->m_designPoint.y);
        writer->writeDouble(30, ent->m_designPoint.z);
        writer->writeDouble(11, legacy.m_secondWcsPoint.x);
        writer->writeDouble(21, legacy.m_secondWcsPoint.y);
        writer->writeDouble(31, legacy.m_secondWcsPoint.z);
        writer->writeDouble(40, legacy.m_geolocation[0]);
        writer->writeDouble(41, legacy.m_geolocation[1]);
        writer->writeDouble(42, legacy.m_geolocation[2]);
        writer->writeDouble(43, legacy.m_drawingScales[0]);
        writer->writeDouble(44, legacy.m_drawingScales[1]);
        writer->writeDouble(45, legacy.m_drawingScales[2]);
        writer->writeDouble(46, legacy.m_mapUnits);
        writer->writeDouble(52, legacy.m_northDirectionAngle);
        writer->writeDouble(210, ent->m_upDirection.x);
        writer->writeDouble(220, ent->m_upDirection.y);
        writer->writeDouble(230, ent->m_upDirection.z);
        if (binaryLineBreak)
            writer->writeUtf8StringBounded(301, definition, 255u);
        else if (hasDefinitionLineBreak)
            writer->writeUtf8StringPreservingCaretJ(301, ent->m_coordinateSystemDefinition);
        else
            writer->writeUtf8String(301, definition);
        writer->writeUtf8String(302, ent->m_geoRssTag);
        writer->writeUtf8String(303, legacy.m_coordinateSystemDescription);
        writer->writeUtf8String(304, legacy.m_coordinateSystemDatum);
        writer->writeUtf8String(305, ent->m_observationFromTag);
        writer->writeUtf8String(306, ent->m_observationToTag);
        writer->writeUtf8String(307, ent->m_observationCoverageTag);
        writer->writeInt32(91, legacy.m_dwgUnits);
        writer->writeInt32(92, static_cast<int>(ent->m_points.size()));
        writer->writeInt32(96, static_cast<int>(ent->m_faces.size()));
        for (const DRW_GeoMeshFace& face : ent->m_faces) {
            writer->writeInt32(97, face.m_index1);
            writer->writeInt32(98, face.m_index2);
            writer->writeInt32(99, face.m_index3);
        }
        for (const DRW_GeoMeshPoint& point : ent->m_points) {
            writer->writeDouble(12, point.m_source.x);
            writer->writeDouble(22, point.m_source.y);
            writer->writeDouble(13, point.m_destination.x);
            writer->writeDouble(23, point.m_destination.y);
        }
        if (civil.m_present) {
            writer->writeString(3, "CIVIC3D_DATA_BEGIN");
            writer->writeBool(292, civil.m_transformLocalToGrid);
            writer->writeDouble(14, civil.m_localReferencePoint[0]);
            writer->writeDouble(24, civil.m_localReferencePoint[1]);
            writer->writeDouble(15, civil.m_gridReferencePoint[0]);
            writer->writeDouble(25, civil.m_gridReferencePoint[1]);
            writer->writeInt32(93, civil.m_localReferencePointNumber);
            writer->writeInt32(94, civil.m_gridReferencePointNumber);
            writer->writeBool(293, civil.m_useRotationPoints);
            writer->writeDouble(16, civil.m_localRotationPoint[0]);
            writer->writeDouble(26, civil.m_localRotationPoint[1]);
            writer->writeDouble(17, civil.m_gridRotationPoint[0]);
            writer->writeDouble(27, civil.m_gridRotationPoint[1]);
            writer->writeDouble(54, civil.m_rotationAngle);
            writer->writeDouble(140, civil.m_gridAzimuth);
            writer->writeInt32(95, civil.m_scaleEstimationMethod);
            writer->writeDouble(141, civil.m_ambiguous141Value);
            writer->writeBool(294, civil.m_enableSeaLevelCorrection);
            writer->writeDouble(142, civil.m_seaLevelElevation);
            writer->writeDouble(143, civil.m_coordinateProjectionRadius);
            writer->writeString(4, "CIVIC3D_DATA_END");
        }
    } else {
        writer->writeInt16(70, ent->m_coordinatesType);
        writer->writeDouble(10, ent->m_designPoint.x);
        writer->writeDouble(20, ent->m_designPoint.y);
        writer->writeDouble(30, ent->m_designPoint.z);
        writer->writeDouble(11, ent->m_referencePoint.x);
        writer->writeDouble(21, ent->m_referencePoint.y);
        writer->writeDouble(31, ent->m_referencePoint.z);
        writer->writeDouble(40, ent->m_horizontalUnitScale);
        writer->writeDouble(41, ent->m_verticalUnitScale);
        writer->writeInt32(91, ent->m_horizontalUnits);
        writer->writeInt32(92, ent->m_verticalUnits);
        writer->writeDouble(210, ent->m_upDirection.x);
        writer->writeDouble(220, ent->m_upDirection.y);
        writer->writeDouble(230, ent->m_upDirection.z);
        writer->writeDouble(12, ent->m_northDirection.x);
        writer->writeDouble(22, ent->m_northDirection.y);
        writer->writeInt32(95, ent->m_scaleEstimationMethod);
        writer->writeDouble(141, ent->m_userSpecifiedScaleFactor);
        writer->writeBool(294, ent->m_enableSeaLevelCorrection);
        writer->writeDouble(142, ent->m_seaLevelElevation);
        writer->writeDouble(143, ent->m_coordinateProjectionRadius);
    }

    const std::string_view definitionView(definition);
    std::string::size_type offset = 0;
    if (objectVersion != 1) {
        if (binaryLineBreak) {
            if (!writer->writeUtf8Chunks(definition, 303, 301, 255u))
                return false;
        } else if (hasDefinitionLineBreak) {
            if (!writer->writeUtf8ChunksPreservingCaretJ(
                    ent->m_coordinateSystemDefinition, 303, 301, 255u))
                return false;
        } else if (writer->requiresLosslessText()) {
            if (!writer->writeUtf8Chunks(definition, 303, 301, 255u)) return false;
        } else {
            while (definition.size() - offset > 255) {
                writer->writeUtf8String(303,
                                        definitionView.substr(offset, 255));
                offset += 255;
            }
            writer->writeUtf8String(301, definitionView.substr(offset));
        }
        writer->writeUtf8String(302, ent->m_geoRssTag);
        writer->writeUtf8String(305, ent->m_observationFromTag);
        writer->writeUtf8String(306, ent->m_observationToTag);
        writer->writeUtf8String(307, ent->m_observationCoverageTag);

        writer->writeInt32(93, static_cast<int>(ent->m_points.size()));
        for (const DRW_GeoMeshPoint &point : ent->m_points) {
            writer->writeDouble(13, point.m_source.x);
            writer->writeDouble(23, point.m_source.y);
            writer->writeDouble(14, point.m_destination.x);
            writer->writeDouble(24, point.m_destination.y);
        }
        writer->writeInt32(96, static_cast<int>(ent->m_faces.size()));
        for (const DRW_GeoMeshFace &face : ent->m_faces) {
            writer->writeInt32(97, face.m_index1);
            writer->writeInt32(98, face.m_index2);
            writer->writeInt32(99, face.m_index3);
        }
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (!preflightDxfWrite() || writer->hasWriteError()
        || (sourceHandle != 0u
            && !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writeSpatialFilter(DRW_SpatialFilter *ent) {
    if (version < DRW::AC1015 || !preflightTableEntry(ent)
        || ent->handle == 0 || ent->handle == DRW::NoHandle
        || ent->parentHandle == 0 || ent->parentHandle == DRW::NoHandle
        || ent->parentHandle > std::numeric_limits<std::uint32_t>::max()
        || !ent->hasValidDxfFields()) {
        m_writeError = true;
        return false;
    }
    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0 || isDxfFixedOutputHandle(handle)
        || !reserveHandle(handle)) {
        m_writeError = true;
        return false;
    }

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    const auto writeString = [this](int code, const std::string& value) {
        if (!writer->writeString(code, value)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    const auto writeInt16 = [this](int code, int value) {
        if (!writer->writeInt16(code, value)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    const auto writeDouble = [this](int code, double value) {
        if (!writer->writeDouble(code, value)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    if (!writeString(0, "SPATIAL_FILTER")
        || !writeString(5, toHexStr(handle))
        || !writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (!writeString(100, "AcDbFilter")
        || !writeString(100, "AcDbSpatialFilter")
        || !writeInt16(70, static_cast<int>(ent->m_boundaryPoints.size())))
        return false;
    for (const DRW_Coord &point : ent->m_boundaryPoints) {
        if (!writeDouble(10, point.x) || !writeDouble(20, point.y))
            return false;
    }
    if (!writeDouble(210, ent->m_normal.x)
        || !writeDouble(220, ent->m_normal.y)
        || !writeDouble(230, ent->m_normal.z)
        || !writeDouble(11, ent->m_origin.x)
        || !writeDouble(21, ent->m_origin.y)
        || !writeDouble(31, ent->m_origin.z)
        || !writeInt16(71, ent->m_displayBoundary ? 1 : 0)
        || !writeInt16(72, ent->m_clipFrontPlane ? 1 : 0))
        return false;
    if (ent->m_clipFrontPlane
        && !writeDouble(40, ent->m_frontDistance))
        return false;
    if (!writeInt16(73, ent->m_clipBackPlane ? 1 : 0)
        || (ent->m_clipBackPlane
            && !writeDouble(41, ent->m_backDistance)))
        return false;

    const auto writeMatrix12 = [&writeDouble](
            const std::vector<double>& matrix) {
        for (const double value : matrix) {
            if (!writeDouble(40, value))
                return false;
        }
        return true;
    };
    if (!writeMatrix12(ent->m_inverseInsertTransform)
        || !writeMatrix12(ent->m_insertTransform)
        || (!ent->extData.empty() && !writeExtData(ent->extData)))
        return false;
    if (!preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}
