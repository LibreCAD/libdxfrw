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


#include "libdxfrw_preamble.h"
#line 82
#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"
#include "intern/dxftablestylevalidation.h"

namespace {
constexpr std::size_t maxTableCellAttributes = 10000u;
constexpr std::size_t maxTableContents = 10000u;

bool tableTextSupported(const UTF8STRING& text) {
    return text.size() <= 16u * 1024u * 1024u && isSafeDxfRecordText(text);
}

// Scalar and reference payloads use different CAD value representations.
// Both FIELD and BLOCK references require an otherwise empty value.
bool tableReferenceSupported(const DRW_TableCellContent& content, int type) {
    const DRW_CadValue& value = content.m_value;
    return content.m_type == type && content.m_handle != 0u
        && content.m_handle != DRW::NoHandle && content.m_text.empty()
        && value.m_formatFlags == 0 && value.m_dataType == 0
        && value.m_dataSize == 0u && value.m_unitType == 0
        && value.m_value.type() == DRW_Variant::INVALID
        && value.m_formatString.empty() && value.m_valueString.empty()
        && value.m_handle == 0u && value.m_rawData.empty();
}

bool tableColumnSupported(const DRW_TableColumn& column) {
    return tableTextSupported(column.m_name) && column.m_overrideStyleType == 3
        && std::isfinite(column.m_width) && column.m_width >= 0.0;
}

bool tableRowSupported(const DRW_TableRow& row, std::size_t columns) {
    return row.m_cells.size() == columns && row.m_overrideStyleType == 2
        && std::isfinite(row.m_height) && row.m_height >= 0.0;
}

bool tableCellPropertiesSupported(const DRW_TableCell& cell) {
    const auto defaultBorder = [](const DRW_TableBorder& border) {
        return border.m_lineWeight == 0 && border.m_visible
            && border.m_colorRgb == -1 && border.m_colorMethod == 0u;
    };
    return cell.m_type == 0 && cell.m_edgeFlags == 0
        && !cell.m_isMerged && !cell.m_autoFit
        && cell.m_mergedWidth == 0 && cell.m_mergedHeight == 0
        && cell.m_rotation == 0.0 && tableTextSupported(cell.m_toolTip)
        && cell.m_textStyleName.empty()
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
}

// Single-cell and rectangular records share text limits, style semantics and
// scalar payloads. Their allowed compositions and validation order differ.
struct TableContentCheck {
    using Metadata = DRW_TableContentDxfMetadata;
    const dxfRW& output;
    std::size_t valueBytes = 0u;
    std::size_t formatBytes = 0u;

    bool contentFormat(const DRW_TableStyleContentFormat& format) {
        const DRW_TableStyleCmcColor& color = format.m_contentColorCmc;
        const bool validColor = format.m_contentColor >= 0
            && format.m_contentColor <= 256 && color.m_rgb >= -1
            && color.m_rgb <= 0xFFFFFF && color.m_name.empty()
            && color.m_bookName.empty() && color.m_method == 0u
            && color.m_flags == 0u && color.m_reservedIndex == 0u;
        if ((format.m_propertyOverrideFlags & ~std::uint32_t{0x1FFu}) != 0u
            || (format.m_propertyFlags & ~std::uint32_t{0x100u}) != 0u
            || (format.m_propertyFlags & ~format.m_propertyOverrideFlags) != 0u
            || !drw_detail::validTableStyleValueDataType(format.m_valueDataType)
            || !drw_detail::validTableStyleValueUnitType(format.m_valueUnitType)
            || format.m_valueFormatString.size() > 1024u * 1024u
            || !tableTextSupported(format.m_valueFormatString)
            || format.m_valueFormatString.size()
                > DRW::kMaxDxfBinaryPayloadBytes - formatBytes
            || !std::isfinite(format.m_rotation)
            || !std::isfinite(format.m_blockScale)
            || format.m_cellAlignment < 1 || format.m_cellAlignment > 9
            || !validColor
            || !std::isfinite(format.m_textHeight)
            || format.m_textHeight < 0.0)
            return false;
        formatBytes += format.m_valueFormatString.size();
        return true;
    }

    bool borderSupported(const DRW_TableStyleBorder& border) const {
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
            ? drw_detail::validTableStyleDxfColor(
                border.m_color, border.m_colorCmc)
                && border.m_colorCmc.m_flags ==
                    ((border.m_colorCmc.m_name.empty() ? 0u : 1u)
                     | (border.m_colorCmc.m_bookName.empty() ? 0u : 2u))
                && (border.m_colorCmc.m_method != 0u
                    || border.m_colorCmc.m_rgb < 0)
            : border.m_color == 0
                && drw_detail::tableStyleCmcIsDefault(border.m_colorCmc);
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
                ? output.dxfWriteSourceLinetypeTargetHandle(
                    border.m_lineTypeHandle) != 0u
                : border.m_lineTypeHandle == 0u)
            && (lineWeightOverride
                ? drw_detail::validTableStyleLineWeight(border.m_lineWeight)
                : border.m_lineWeight == 0);
    }

    bool styleSupported(const DRW_TableStyleCellStyle& style, int type) {
        if (style.m_type != type || style.m_propertyOverrideFlags || style.m_mergeFlags
            || style.m_backgroundColor || !drw_detail::tableStyleCmcIsDefault(style.m_backgroundColorCmc)
            || style.m_contentLayout || !drw_detail::tableStyleMarginsAreValid(style)
            || style.m_id || style.m_styleClass || !style.m_name.empty())
            return false;
        const bool borders = !style.m_borders.empty();
        if (borders && (type != 1 || style.m_borders.size() > 6u))
            return false;
        std::uint32_t edges = 0u;
        for (const auto& border : style.m_borders) {
            const auto bits = static_cast<std::uint32_t>(border.m_edgeFlags);
            if (!borderSupported(border) || (edges & bits))
                return false;
            edges |= bits;
        }
        const bool format = !drw_detail::tableStyleContentFormatIsDefault(style.m_contentFormat);
        if (format && !contentFormat(style.m_contentFormat))
            return false;
        return style.m_hasData == (style.m_marginOverrideFlags == 1 || borders || format);
    }

    bool scopeSupported(const Metadata::Scope& scope, int type) {
        return !scope.m_customData && scope.m_customItems.empty() && styleSupported(scope.m_style, type);
    }

    bool cellFormats(const Metadata::Cell& cell) {
        for (const auto& format : cell.m_contentFormats) {
            if (format && !contentFormat(*format))
                return false;
        }
        return true;
    }

    bool singleMetadata(const Metadata& metadata, const DRW_TableCell& cell) {
        if (metadata.m_columns.size() != 1u || metadata.m_rows.size() != 1u
            || metadata.m_rows.front().m_cells.size() != 1u)
            return false;
        const auto& row = metadata.m_rows.front();
        const auto& detail = row.m_cells.front();
        return scopeSupported(metadata.m_columns.front(), 3) && scopeSupported(row.m_scope, 2)
            && scopeSupported(detail.m_scope, 1) && detail.m_contentFormats.size() == cell.m_contents.size()
            && cellFormats(detail) && detail.m_geometry.empty() && styleSupported(metadata.m_tableStyle, 4);
    }

    bool gridFormats(const Metadata& metadata) {
        // Recheck style formats against the aggregate budget after counting
        // every scalar and block attribute in the grid.
        formatBytes = valueBytes;
        const auto styleFormat = [this](const DRW_TableStyleCellStyle& style) {
            return drw_detail::tableStyleContentFormatIsDefault(style.m_contentFormat)
                || contentFormat(style.m_contentFormat);
        };
        if (!styleFormat(metadata.m_tableStyle))
            return false;
        for (const auto& column : metadata.m_columns) {
            if (!styleFormat(column.m_style))
                return false;
        }
        for (const auto& row : metadata.m_rows) {
            if (!styleFormat(row.m_scope.m_style))
                return false;
            for (const auto& cell : row.m_cells) {
                if (!styleFormat(cell.m_scope.m_style) || !cellFormats(cell))
                    return false;
            }
        }
        return true;
    }

    bool scalar(const DRW_TableCellContent& content) {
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
                > DRW::kMaxDxfBinaryPayloadBytes - valueBytes)
                return false;
            valueBytes += content.m_text.size();
            return value.m_value.type() == DRW_Variant::STRING
                && value.m_value.code() == 1
                && value.m_value.c_str() != nullptr
                && content.m_text == value.m_value.c_str()
                && tableTextSupported(content.m_text);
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
    }

    bool blockAttributes(const DRW_TableCell& cell) {
        if (cell.m_attributes.size() > maxTableCellAttributes)
            return false;
        std::unordered_set<std::uint32_t> definitions;
        try {
            definitions.reserve(cell.m_attributes.size());
            for (std::size_t i = 0; i < cell.m_attributes.size(); ++i) {
                const auto& attribute = cell.m_attributes[i];
                if (!attribute.m_attdefHandle || attribute.m_attdefHandle == DRW::NoHandle
                    || attribute.m_contentIndex != cell.m_contents.size() - 1u
                    || attribute.m_index != static_cast<int>(i + 1u)
                    || !tableTextSupported(attribute.m_text)
                    || valueBytes > DRW::kMaxDxfBinaryPayloadBytes
                    || attribute.m_text.size() > DRW::kMaxDxfBinaryPayloadBytes - valueBytes
                    || !definitions.insert(attribute.m_attdefHandle).second)
                    return false;
                valueBytes += attribute.m_text.size();
            }
        } catch (...) {
            return false;
        }
        return true;
    }

    bool attributedBlock(const DRW_TableCell& cell) {
        if (cell.m_hasLinkedData || cell.m_contents.empty() || cell.m_contents.size() > 2u
            || cell.m_attributes.empty() || cell.m_attributes.size() > maxTableCellAttributes)
            return false;
        if (cell.m_contents.size() == 2u) {
            // Recount the optional scalar prefix once under the block profile.
            valueBytes = 0u;
            if (!scalar(cell.m_contents.front()))
                return false;
        }
        return tableReferenceSupported(cell.m_contents.back(), 4) && blockAttributes(cell);
    }

    bool singleFieldContents(const DRW_TableCell& cell) {
        if (cell.m_hasLinkedData || cell.m_contents.empty() || cell.m_contents.size() > maxTableContents
            || !cell.m_attributes.empty())
            return false;
        // The one-cell FIELD profile permits only strings interleaved with
        // references. Restart the text count after the all-scalar probe.
        valueBytes = 0u;
        bool found = false;
        for (const auto& item : cell.m_contents) {
            if (item.m_type == 2) {
                if (!tableReferenceSupported(item, 2))
                    return false;
                found = true;
            } else if (item.m_type != 1 || !scalar(item) || item.m_value.m_dataType != 4) {
                return false;
            }
        }
        return found;
    }

    template<typename FieldClosed, typename BlocksClosed>
    bool gridCell(const DRW_TableCell& cell, const FieldClosed& fieldClosed,
                  const BlocksClosed& blocksClosed) {
        const auto& items = cell.m_contents;
        const bool hasBlock = std::any_of(items.begin(), items.end(),
            [](const DRW_TableCellContent& item) { return item.m_type == 4; });
        if (hasBlock) {
            if (cell.m_hasLinkedData || !blocksClosed(cell, true))
                return false;
            // The only supported repeated block form is two references to
            // the same block followed by a scalar, without attributes.
            const bool repeated = cell.m_attributes.empty() && items.size() == 3u
                && items[0].m_type == 4 && items[1].m_type == 4 && items[2].m_type == 1
                && items[0].m_handle == items[1].m_handle;
            if (!repeated && (items.size() > 2u || !tableReferenceSupported(items.back(), 4)
                || (items.size() == 2u && items.front().m_type != 1) || !blockAttributes(cell)))
                return false;
        } else if (!cell.m_attributes.empty()) {
            return false;
        }
        // A linked grid cell may retain cached scalar values.
        for (const auto& item : items) {
            if (item.m_type == 1) {
                if (!scalar(item))
                    return false;
            } else if (item.m_type == 2) {
                if (cell.m_hasLinkedData || !tableReferenceSupported(item, 2) || !fieldClosed(item.m_handle))
                    return false;
            } else if (!tableReferenceSupported(item, 4)) {
                return false;
            }
        }
        return true;
    }

    template<typename FieldClosed, typename BlocksClosed>
    bool grid(const DRW_TableContentObject& table, const FieldClosed& fieldClosed,
              const BlocksClosed& blocksClosed) {
        const auto& content = table.m_content;
        const auto& metadata = table.m_dxfMetadata;
        const auto columns = content.m_columns.size(), rows = content.m_rows.size();
        constexpr std::size_t maxCells = 10000u;
        if (!columns || columns > 1000u || !rows || rows > maxCells / columns
            || (metadata && (metadata->m_columns.size() != columns || metadata->m_rows.size() != rows
                || metadata->m_linkedDataUnknown92 != 0 || !styleSupported(metadata->m_tableStyle, 4))))
            return false;
        valueBytes = 0u;
        std::size_t total = 0u;
        for (std::size_t c = 0; c < columns; ++c) {
            if (!tableColumnSupported(content.m_columns[c])
                || (metadata && !scopeSupported(metadata->m_columns[c], 3)))
                return false;
        }
        for (std::size_t r = 0; r < rows; ++r) {
            const auto& row = content.m_rows[r];
            const auto* detail = metadata ? &metadata->m_rows[r] : nullptr;
            if (!tableRowSupported(row, columns) || (detail && (detail->m_cells.size() != columns
                || !scopeSupported(detail->m_scope, 2))))
                return false;
            for (std::size_t c = 0; c < columns; ++c) {
                const auto& cell = row.m_cells[c];
                if (!tableCellPropertiesSupported(cell) || cell.m_contents.size() > maxTableContents - total
                    || !gridCell(cell, fieldClosed, blocksClosed))
                    return false;
                total += cell.m_contents.size();
                if (detail) {
                    const auto& extra = detail->m_cells[c];
                    if (!scopeSupported(extra.m_scope, 1) || !extra.m_geometry.empty()
                        || extra.m_contentFormats.size() != cell.m_contents.size())
                        return false;
                }
            }
        }
        return !metadata || gridFormats(*metadata);
    }
};
} // namespace

bool dxfRW::writeTableContent(DRW_TableContentObject *ent) {
    if (version < DRW::AC1021 || version > DRW::AC1032 || !preflightTableEntry(ent)
        || !ent->handle || ent->handle == DRW::NoHandle || !ent->m_parseComplete)
        return failDxfWrite();
    const auto& content = ent->m_content;
    const auto style = content.m_tableStyleHandle;
    if (!tableTextSupported(content.m_name) || !tableTextSupported(content.m_description)
        || (ent->parentHandle && ent->parentHandle != DRW::NoHandle
            && ent->parentHandle != DRW::DwgNamedObjectsDictionaryHandle)
        || !ent->reactorHandles.empty() || ent->xDictHandle || !ent->appData.empty() || !ent->extData.empty()
        || content.m_columns.empty() || content.m_rows.empty() || !content.m_fieldHandles.empty()
        || !content.m_mergedRanges.empty() || !content.m_subrecordRanges.empty()
        || (style && std::find(m_resolvedTableStyleHandles.begin(), m_resolvedTableStyleHandles.end(),
                              style) == m_resolvedTableStyleHandles.end())
        || content.m_overrideStyleType != 4)
        return failDxfWrite();

    // Check every base ID before reserving the output handle. IDs 1..3 are
    // built in. ID 4 and custom IDs require a resolved CELLSTYLEMAP entry.
    const auto baseStyle = [&](std::int32_t id) {
        if (!id)
            return true;
        if (!style || id < 0)
            return false;
        if (id <= 3)
            return true;
        if (id == 4 ? version < DRW::AC1024 : id < 101)
            return false;
        return std::find(m_resolvedTableStyleBaseIds.begin(), m_resolvedTableStyleBaseIds.end(),
                         std::make_pair(style, id)) != m_resolvedTableStyleBaseIds.end();
    };
    for (const auto& column : content.m_columns) {
        if (!baseStyle(column.m_styleId))
            return failDxfWrite();
    }
    for (const auto& row : content.m_rows) {
        if (!baseStyle(row.m_styleId))
            return failDxfWrite();
        for (const auto& cell : row.m_cells) {
            if (!baseStyle(cell.m_styleId))
                return failDxfWrite();
        }
    }

    const auto& row = content.m_rows.front();
    if (!tableColumnSupported(content.m_columns.front()) || !tableRowSupported(row, content.m_columns.size()))
        return failDxfWrite();
    const auto& first = row.m_cells.front();
    const bool grid = content.m_columns.size() != 1u || content.m_rows.size() != 1u;
    TableContentCheck check{*this};
    const bool scalars = !first.m_hasLinkedData && !first.m_contents.empty()
        && first.m_contents.size() <= maxTableContents
        && std::all_of(first.m_contents.begin(), first.m_contents.end(),
                       [&](const auto& item) { return check.scalar(item); });
    const bool block = check.attributedBlock(first);
    const bool fields = !grid && check.singleFieldContents(first);
    check.formatBytes = check.valueBytes;
    if (!grid) {
        const bool empty = first.m_contents.empty() && first.m_attributes.empty();
        if (!tableCellPropertiesSupported(first) || !(empty || scalars || block || fields)
            || (ent->m_dxfMetadata && !check.singleMetadata(*ent->m_dxfMetadata, first)))
            return failDxfWrite();
    }

    const auto validHandle = [](std::uint32_t handle) { return handle && handle != DRW::NoHandle; };
    const auto& context = m_writingContext;
    const auto fieldClosed = [&](std::uint32_t source) {
        const auto target = remapObjectHandle(source);
        const auto emitted = context.sourceHandleToWrittenObjectMap.find(source);
        return validHandle(target) && emitted != context.sourceHandleToWrittenObjectMap.end()
            && emitted->second == target && m_writtenDxfFieldSourceHandles.count(source) == 1u
            && !context.ambiguousSourceHandles.count(source) && !context.sourceHandleToMintedMap.count(source)
            && !context.sourceHandleToWrittenTableMap.count(source);
    };
    const auto blocksClosed = [&](const DRW_TableCell& cell, bool checkMappedDefinitions) {
        for (std::size_t i = 0; i < cell.m_contents.size(); ++i) {
            const auto& item = cell.m_contents[i];
            if (item.m_type != 4)
                continue;
            const auto target = remapObjectHandle(item.m_handle);
            const auto record = m_sourceBlockRecordHandles.find(item.m_handle);
            if (!validHandle(item.m_handle) || !validHandle(target)
                || record == m_sourceBlockRecordHandles.end() || record->second != target)
                return false;
            for (const auto& attribute : cell.m_attributes) {
                if (attribute.m_contentIndex != i)
                    continue;
                const auto source = attribute.m_attdefHandle;
                const auto emitted = context.sourceHandleToMintedMap.find(source);
                const auto definition = remapObjectHandle(source);
                if ((checkMappedDefinitions && (!validHandle(source) || !validHandle(definition)))
                    || emitted == context.sourceHandleToMintedMap.end() || emitted->second != definition
                    || context.ambiguousSourceHandles.count(source)
                    || context.writtenSourceEntityHandles.count(source) != 1u)
                    return false;
            }
        }
        return true;
    };

    const auto handle = remapObjectHandle(ent->handle);
    const auto tableStyleHandle = style ? remapObjectHandle(style) : 0u;
    if (fields) {
        for (const auto& item : first.m_contents) {
            if (item.m_type == 2 && !fieldClosed(item.m_handle))
                return failDxfWrite();
        }
    }
    if (!validHandle(handle) || isDxfFixedOutputHandle(handle) || (style && !validHandle(tableStyleHandle))
        || (first.m_hasLinkedData && !validHandle(remapObjectHandle(first.m_dataLinkHandle)))
        || (block && !blocksClosed(first, false)) || !reserveHandle(handle))
        return failDxfWrite();
    // The grid path also confirms the reservation after validating all rows.
    if (grid && (!check.grid(*ent, fieldClosed, blocksClosed) || !reserveHandle(handle)))
        return failDxfWrite();
    return emitValidatedTableContentGrid(ent, handle, tableStyleHandle);
}

bool dxfRW::emitValidatedTableContentGrid(DRW_TableContentObject *ent,
        std::uint32_t handle, std::uint32_t tableStyleHandle) {
    const std::size_t columnCount = ent->m_content.m_columns.size();
    const std::size_t rowCount = ent->m_content.m_rows.size();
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

namespace {
// The archival DXF CIVIC3D block and DWG CIVIL tail are different field maps.
bool geoCivilHasValues(const DRW_GeoDataLegacyCivil& civil) {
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
}

bool geoLegacyHasValues(const DRW_GeoDataLegacy& legacy) {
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
        || geoCivilHasValues(legacy.m_civil);
}

bool geoCivilTailHasValues(const DRW_GeoCivilTail& tail) {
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
}

bool validLegacyGeoData(const DRW_GeoData& geo, dxfWriter& writer, bool binary,
                        std::string_view definition, bool multiline) {
    const auto& legacy = geo.m_legacy;
    const auto& civil = legacy.m_civil;
    const auto finiteArray = [](const auto& values) {
        return std::all_of(values.begin(), values.end(), [](double x) { return std::isfinite(x); });
    };
    const auto representable = [&](std::string_view text, bool coordinateSystem = false) {
        const bool hasLf = coordinateSystem && multiline;
        if (binary && hasLf) {
            if (text.find('\0') != std::string_view::npos || text.find('\r') != std::string_view::npos)
                return false;
        } else if (!isSafeDxfRecordText(text)) {
            return false;
        }
        if (binary && writer.usesCompatibleModernDxfUtf8())
            return text.size() <= 255u;
        const auto bytes = writer.fromUtf8String(text).size();
        // The ASCII validation view spells LF as ^J. The generic encoder
        // quotes that caret, while the dedicated writer emits only ^J.
        const auto& raw = geo.m_coordinateSystemDefinition;
        const auto quoted = hasLf && !binary
            ? static_cast<std::size_t>(std::count(raw.begin(), raw.end(), '\n')) : 0u;
        return bytes >= quoted && bytes - quoted <= 255u;
    };

    // A legacy record cannot represent nondefault modern fields.
    return legacy.m_controlFlags >= std::numeric_limits<std::int16_t>::min()
        && legacy.m_controlFlags <= std::numeric_limits<std::int16_t>::max()
        && isFiniteDxfCoord(legacy.m_secondWcsPoint)
        && finiteArray(legacy.m_geolocation) && finiteArray(legacy.m_drawingScales)
        && std::isfinite(legacy.m_northDirectionAngle) && std::isfinite(legacy.m_mapUnits)
        && finiteArray(civil.m_localReferencePoint) && finiteArray(civil.m_gridReferencePoint)
        && finiteArray(civil.m_localRotationPoint) && finiteArray(civil.m_gridRotationPoint)
        && std::isfinite(civil.m_rotationAngle) && std::isfinite(civil.m_gridAzimuth)
        && std::isfinite(civil.m_ambiguous141Value) && std::isfinite(civil.m_seaLevelElevation)
        && std::isfinite(civil.m_coordinateProjectionRadius)
        && representable(definition, true) && representable(geo.m_geoRssTag)
        && representable(legacy.m_coordinateSystemDescription)
        && representable(legacy.m_coordinateSystemDatum)
        && representable(geo.m_observationFromTag) && representable(geo.m_observationToTag)
        && representable(geo.m_observationCoverageTag)
        && (civil.m_present || !geoCivilHasValues(civil))
        && geo.m_coordinatesType == 0
        && geo.m_referencePoint.x == 0.0 && geo.m_referencePoint.y == 0.0 && geo.m_referencePoint.z == 0.0
        && geo.m_northDirection.x == 0.0 && geo.m_northDirection.y == 1.0 && geo.m_northDirection.z == 0.0
        && geo.m_horizontalUnitScale == 1.0 && geo.m_verticalUnitScale == 1.0
        && geo.m_horizontalUnits == 0 && geo.m_verticalUnits == 0
        && geo.m_scaleEstimationMethod == 1 && geo.m_userSpecifiedScaleFactor == 1.0
        && !geo.m_enableSeaLevelCorrection && geo.m_seaLevelElevation == 0.0
        && geo.m_coordinateProjectionRadius == 0.0;
}

bool validModernGeoData(const DRW_GeoData& geo, std::string_view definition, bool binaryLf) {
    const bool safeDefinition = binaryLf
        ? definition.find('\0') == std::string_view::npos && definition.find('\r') == std::string_view::npos
        : isSafeDxfRecordText(definition);
    return safeDefinition && isSafeDxfRecordText(geo.m_geoRssTag)
        && isSafeDxfRecordText(geo.m_observationFromTag) && isSafeDxfRecordText(geo.m_observationToTag)
        && isSafeDxfRecordText(geo.m_observationCoverageTag) && isFiniteDxfCoord(geo.m_referencePoint)
        // The modern north vector has only groups 12 and 22.
        && isFiniteDxfCoord(geo.m_northDirection) && geo.m_northDirection.z == 0.0
        && std::isfinite(geo.m_horizontalUnitScale) && std::isfinite(geo.m_verticalUnitScale)
        && std::isfinite(geo.m_userSpecifiedScaleFactor) && std::isfinite(geo.m_seaLevelElevation)
        && std::isfinite(geo.m_coordinateProjectionRadius)
        // The exact default comparisons also reject nonfinite legacy values.
        && !geoLegacyHasValues(geo.m_legacy);
}

void writeGeoMesh(dxfWriter& writer, const DRW_GeoData& geo, bool legacy) {
    const auto faces = [&]() {
        writer.writeInt32(96, static_cast<int>(geo.m_faces.size()));
        for (const auto& face : geo.m_faces) {
            writer.writeInt32(97, face.m_index1);
            writer.writeInt32(98, face.m_index2);
            writer.writeInt32(99, face.m_index3);
        }
    };
    // Version 1 places the faces before the point list and starts points at
    // group 12. Versions 2 and 3 put faces last and start points at group 13.
    writer.writeInt32(legacy ? 92 : 93, static_cast<int>(geo.m_points.size()));
    if (legacy)
        faces();
    const int code = legacy ? 12 : 13;
    for (const auto& point : geo.m_points) {
        writer.writeDouble(code, point.m_source.x);
        writer.writeDouble(code + 10, point.m_source.y);
        writer.writeDouble(code + 1, point.m_destination.x);
        writer.writeDouble(code + 11, point.m_destination.y);
    }
    if (!legacy)
        faces();
}

void writeGeoCivil(dxfWriter& writer, const DRW_GeoDataLegacyCivil& civil) {
    writer.writeString(3, "CIVIC3D_DATA_BEGIN");
    writer.writeBool(292, civil.m_transformLocalToGrid);
    writer.writeDouble(14, civil.m_localReferencePoint[0]);
    writer.writeDouble(24, civil.m_localReferencePoint[1]);
    writer.writeDouble(15, civil.m_gridReferencePoint[0]);
    writer.writeDouble(25, civil.m_gridReferencePoint[1]);
    writer.writeInt32(93, civil.m_localReferencePointNumber);
    writer.writeInt32(94, civil.m_gridReferencePointNumber);
    writer.writeBool(293, civil.m_useRotationPoints);
    writer.writeDouble(16, civil.m_localRotationPoint[0]);
    writer.writeDouble(26, civil.m_localRotationPoint[1]);
    writer.writeDouble(17, civil.m_gridRotationPoint[0]);
    writer.writeDouble(27, civil.m_gridRotationPoint[1]);
    writer.writeDouble(54, civil.m_rotationAngle);
    writer.writeDouble(140, civil.m_gridAzimuth);
    writer.writeInt32(95, civil.m_scaleEstimationMethod);
    writer.writeDouble(141, civil.m_ambiguous141Value);
    writer.writeBool(294, civil.m_enableSeaLevelCorrection);
    writer.writeDouble(142, civil.m_seaLevelElevation);
    writer.writeDouble(143, civil.m_coordinateProjectionRadius);
    writer.writeString(4, "CIVIC3D_DATA_END");
}

bool writeGeoFields(dxfWriter& writer, const DRW_GeoData& geo, bool legacy,
                    std::string_view definition, bool multiline, bool binaryLf) {
    const auto point = [&](int code, const DRW_Coord& value) {
        writer.writeDouble(code, value.x);
        writer.writeDouble(code + 10, value.y);
        writer.writeDouble(code + 20, value.z);
    };
    const auto& old = geo.m_legacy;
    writer.writeInt16(70, legacy ? old.m_controlFlags : geo.m_coordinatesType);
    point(10, geo.m_designPoint);
    point(11, legacy ? old.m_secondWcsPoint : geo.m_referencePoint);
    if (legacy) {
        for (int i = 0; i != 3; ++i)
            writer.writeDouble(40 + i, old.m_geolocation[i]);
        for (int i = 0; i != 3; ++i)
            writer.writeDouble(43 + i, old.m_drawingScales[i]);
        writer.writeDouble(46, old.m_mapUnits);
        writer.writeDouble(52, old.m_northDirectionAngle);
    } else {
        writer.writeDouble(40, geo.m_horizontalUnitScale);
        writer.writeDouble(41, geo.m_verticalUnitScale);
        writer.writeInt32(91, geo.m_horizontalUnits);
        writer.writeInt32(92, geo.m_verticalUnits);
    }
    point(210, geo.m_upDirection);
    if (legacy) {
        if (binaryLf)
            writer.writeUtf8StringBounded(301, definition, 255u);
        else if (multiline)
            writer.writeUtf8StringPreservingCaretJ(301, geo.m_coordinateSystemDefinition);
        else
            writer.writeUtf8String(301, definition);
    } else {
        writer.writeDouble(12, geo.m_northDirection.x);
        writer.writeDouble(22, geo.m_northDirection.y);
        writer.writeInt32(95, geo.m_scaleEstimationMethod);
        writer.writeDouble(141, geo.m_userSpecifiedScaleFactor);
        writer.writeBool(294, geo.m_enableSeaLevelCorrection);
        writer.writeDouble(142, geo.m_seaLevelElevation);
        writer.writeDouble(143, geo.m_coordinateProjectionRadius);
        if (multiline && !binaryLf) {
            if (!writer.writeUtf8ChunksPreservingCaretJ(geo.m_coordinateSystemDefinition, 303, 301, 255u))
                return false;
        } else if (binaryLf || writer.requiresLosslessText()) {
            if (!writer.writeUtf8Chunks(definition, 303, 301, 255u))
                return false;
        } else {
            while (definition.size() > 255u) {
                writer.writeUtf8String(303, definition.substr(0u, 255u));
                definition.remove_prefix(255u);
            }
            writer.writeUtf8String(301, definition);
        }
    }
    writer.writeUtf8String(302, geo.m_geoRssTag);
    if (legacy) {
        writer.writeUtf8String(303, old.m_coordinateSystemDescription);
        writer.writeUtf8String(304, old.m_coordinateSystemDatum);
    }
    writer.writeUtf8String(305, geo.m_observationFromTag);
    writer.writeUtf8String(306, geo.m_observationToTag);
    writer.writeUtf8String(307, geo.m_observationCoverageTag);
    if (legacy)
        writer.writeInt32(91, old.m_dwgUnits);
    writeGeoMesh(writer, geo, legacy);
    if (legacy && old.m_civil.m_present)
        writeGeoCivil(writer, old.m_civil);
    return true;
}
} // namespace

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

    // Both published meshes are 2D. Validate before reserving a handle
    // so a corrected record can be retried after a refusal.
    const auto planar = [](const DRW_GeoMeshPoint& point) {
        return isFiniteDxfCoord(point.m_source) && point.m_source.z == 0.0
            && isFiniteDxfCoord(point.m_destination) && point.m_destination.z == 0.0;
    };
    const bool legacy = objectVersion == 1;
    if (ent->m_points.size() > 100000u || ent->m_faces.size() > 100000u
        || !std::all_of(ent->m_points.begin(), ent->m_points.end(), planar)
        || !isFiniteDxfCoord(ent->m_designPoint) || !isFiniteDxfCoord(ent->m_upDirection)
        || geoCivilTailHasValues(ent->m_civilTail)
        || !(legacy ? validLegacyGeoData(*ent, *writer, binFile, definition, hasDefinitionLineBreak)
                     : validModernGeoData(*ent, definition, binaryLineBreak)))
        return false;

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

    if (!writeGeoFields(*writer, *ent, legacy, definition, hasDefinitionLineBreak, binaryLineBreak))
        return false;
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
