/******************************************************************************
**  dwg2dxf - Program to convert dwg/dxf to dxf(ascii & binary)              **
**                                                                           **
**  Copyright (C) 2015 José F. Soriano, rallazz@gmail.com                    **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include <iostream>
#include <algorithm>
#include <charconv>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include "../dx_iface.h"
#include "../dx_partial_dwg_integrity.h"
#include "intern/dwgreader.h"
#include "intern/dwg_table_model.h"
#include "../dwg_table_projection_ac1018_candidate.h"
#include "../dx_ac1024_byblock_material_wire.h"
#include "../dx_ac1024_material_eed_wire.h"
#include "../dx_ac1024_aerial_appid_wire.h"
#include "../dx_ac1024_aerial_tile_wire.h"
#include "../dx_ac1024_mechanical_tile_wire.h"
#include "../dx_ac1024_aerial_fbxasset_wire.h"
#include "../dx_ac1024_aerial_advmaterial_wire.h"
#include "../dx_ac1014_dictionaryvar_wire.h"
#include "../dx_legacy_mlinestyle_wire.h"
#include "../dx_ac1021_dictionaryvar_wire.h"
#include "../dx_ac1024_dictionaryvar_wire.h"
#include "../dx_current_tablestyle_reference.h"
#include "../dx_ac1024_mentalray_wire.h"
#include "../dx_ac1024_mleaderstyle_wire.h"
#include "../dx_ac1024_mlinestyle_wire.h"
#include "../dx_ac1024_renderglobal_wire.h"
#include "../dx_ac1024_tablestyle_wire.h"
#include "../dx_ac1024_visualstyle_wire.h"
#include "../dx_ac1027_plotstyle_wire.h"
#include "../dx_ac1027_material_wire.h"
#include "../dx_ac1027_layer_wire.h"
#include "../dx_wide_dictionary_source.h"
#include "../dx_raster_dwg_wire.h"
#include "../dx_layerstates_dwg_wire.h"
#include "../dx_mline_dictionary_source_live.h"
#include "../dx_sunstudy_dxf_profile.h"
#include "../dx_mline_layer_source_live.h"
#include "intern/dwg_ac1024_oda_line_source.h"
#include "../dx_mline_ltype_source_live.h"
#include "../dx_legacy_blockref_source_relation.h"
#include "../dx_layout_associations.h"
#include "../dx_legacy_layout_wire.h"
#include "../dx_legacy_block_record_wire.h"
#include "../dx_standard_output.h"
#include "../dx_material_body.h"
#include "../dx_legacy_identity_join.h"
#include "../dx_legacy_attribute_compound_join.h"
#include "../dx_raster_output.h"
#include "../dx_symbol_output.h"
#include "../dx_symbol_name_key.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/drw_dbg.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/sabheader.h"
#include "intern/dwgreader.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfmleadercolor.h"
namespace {
bool validatePlotSettingsOutputFieldSpan(
        std::string_view body, const dxfRW::DxfObjectsWriteView& view,
        std::uint32_t expectedHandle, std::uint32_t expectedOwner) {
    dx_standard_output::RecordCursor cursor(body, view);
    dx_standard_output::RecordCursor::Token token;
    unsigned selves = 0u, owners = 0u, subclasses = 0u;
    unsigned appDepth = 0u;
    bool bodyStarted = false, xdataStarted = false;
    std::uint32_t self = 0u, owner = 0u;
    std::set<int> fields;
    while (!cursor.done()) {
        if (!cursor.next(token))
            return false;
        if (token.code == 102) {
            if (bodyStarted || xdataStarted)
                return false;
            if (token.text.size() > 1u && token.text.front() == '{') {
                if (++appDepth > DRW::kMaxDxfApplicationGroupNesting)
                    return false;
            } else if (token.text == "}" && appDepth != 0u) {
                --appDepth;
            } else {
                return false;
            }
            continue;
        }
        if (appDepth != 0u)
            continue;
        if (!bodyStarted) {
            if (token.code == 5) {
                if (++selves != 1u
                    || !parsePlotSettingsHexHandle(token.text, self))
                    return false;
            } else if (token.code == 330) {
                if (++owners != 1u
                    || !parsePlotSettingsHexHandle(token.text, owner))
                    return false;
            } else if (token.code == 100) {
                if (++subclasses != 1u
                    || token.text != "AcDbPlotSettings")
                    return false;
                bodyStarted = true;
            } else {
                return false;
            }
            continue;
        }
        if (token.code >= 1000) {
            if (!isSupportedPlotSettingsXdataCode(token.code))
                return false;
            xdataStarted = true;
            continue;
        }
        if (xdataStarted || !isPlotSettingsFieldCode(token.code, view.version)
            || !fields.insert(token.code).second)
            return false;
    }
    if (appDepth != 0u || selves != 1u || owners != 1u || subclasses != 1u
        || !bodyStarted || self != expectedHandle || owner != expectedOwner)
        return false;
    const std::array<int, 27> baseCodes{{
        1, 2, 4, 6, 7, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49,
        140, 141, 142, 143, 147, 148, 149, 70, 72, 73, 74, 75}};
    for (const int code : baseCodes)
        if (fields.count(code) != 1u)
            return false;
    if (view.version > DRW::AC1015) {
        for (const int code : {76, 77, 78})
            if (fields.count(code) != 1u)
                return false;
    } else if (fields.count(76) != 0u || fields.count(77) != 0u
               || fields.count(78) != 0u) {
        return false;
    }
    return fields.size() == (view.version > DRW::AC1015 ? 30u : 27u);
}

bool estimateDataStorageSectionBytes(
        const DRW_DataStorageSection& section,
        std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_DataStorageSection);
    const auto addMapSlots = [&estimate](std::size_t count,
                                          std::size_t buckets,
                                          std::size_t valueSize) {
        return addAssociativeSlotBytes(
                   count, valueSize + 3u * sizeof(void*), estimate)
            && addAssociativeSlotBytes(buckets, sizeof(void*), estimate);
    };

    if (!addStringPayloadBytes(section.m_name, estimate)
        || !addVectorPayloadBytes(section.segments, estimate)
        || !addVectorPayloadBytes(section.dataIndexEntries, estimate)
        || !addVectorPayloadBytes(section.schemaIndexEntries, estimate)
        || !addVectorPayloadBytes(section.schemaPropertyEntries, estimate)
        || !addVectorPayloadBytes(section.schemaUnknownProperties, estimate)
        || !addVectorPayloadBytes(section.schemas, estimate)
        || !addStringVectorPayloadBytes(section.schemaPropertyNames, estimate)
        || !addVectorPayloadBytes(section.records, estimate)
        || !addVectorPayloadBytes(section.duplicateRecordHandleKeys, estimate)
        || !addVectorPayloadBytes(section.diagnostics, estimate))
        return false;

    for (const DRW_DataStorageSegment& segment : section.segments) {
        if (!addStringPayloadBytes(segment.name, estimate))
            return false;
    }
    for (const DRW_DataStorageSchema& schema : section.schemas) {
        if (!addVectorPayloadBytes(schema.indexes, estimate)
            || !addVectorPayloadBytes(schema.properties, estimate))
            return false;
        for (const DRW_DataStorageSchemaProperty& property : schema.properties) {
            if (!addStringPayloadBytes(property.name, estimate)
                || !addNestedVectorPayloadBytes(property.values, estimate))
                return false;
        }
    }
    for (const DRW_DataStorageRecord& record : section.records) {
        if (!addStringPayloadBytes(record.handleKey, estimate)
            || !addVectorPayloadBytes(record.blobPages, estimate)
            || !addVectorPayloadBytes(record.payload, estimate)
            || !addStringPayloadBytes(record.payloadMarkerSection, estimate))
            return false;
    }
    for (const DRW_DataStorageDiagnostic& diagnostic : section.diagnostics) {
        if (!addStringPayloadBytes(diagnostic.code, estimate)
            || !addStringPayloadBytes(diagnostic.message, estimate))
            return false;
    }

    if (!addMapSlots(section.recordIndexByHandle.size(),
                     section.recordIndexByHandle.bucket_count(),
                     sizeof(std::pair<const std::uint64_t, std::size_t>))
        || !addMapSlots(section.recordIndexByHandleKey.size(),
                        section.recordIndexByHandleKey.bucket_count(),
                        sizeof(std::pair<const UTF8STRING, std::size_t>))
        || !addMapSlots(section.recordIndexesByHandle.size(),
                        section.recordIndexesByHandle.bucket_count(),
                        sizeof(std::pair<const std::uint64_t,
                                         std::vector<std::size_t>>))
        || !addMapSlots(section.recordIndexesByHandleKey.size(),
                        section.recordIndexesByHandleKey.bucket_count(),
                        sizeof(std::pair<const UTF8STRING,
                                         std::vector<std::size_t>>)))
        return false;
    for (const auto& item : section.recordIndexByHandleKey) {
        if (!addStringPayloadBytes(item.first, estimate))
            return false;
    }
    for (const auto& item : section.recordIndexesByHandle) {
        if (!addVectorPayloadBytes(item.second, estimate))
            return false;
    }
    for (const auto& item : section.recordIndexesByHandleKey) {
        if (!addStringPayloadBytes(item.first, estimate)
            || !addVectorPayloadBytes(item.second, estimate))
            return false;
    }
    for (const UTF8STRING& key : section.duplicateRecordHandleKeys) {
        if (!addStringPayloadBytes(key, estimate))
            return false;
    }
    return estimate <= dx_iface::DataStorageCaptureMaxRetainedBytes;
}

bool estimateBlockRecordTypedBytes(
        const DRW_Block_Record& blockRecord, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_Block_Record);
    itemCount = 0u;
    const auto addItems = [&itemCount](std::size_t count) {
        if (itemCount > kMaxAdapterBasicTableItems
            || count > kMaxAdapterBasicTableItems - itemCount)
            return false;
        itemCount += count;
        return true;
    };
    return addTableEntryRetainedBytes(blockRecord, estimate)
        && addStringPayloadBytes(blockRecord.xrefPath, estimate)
        && addStringPayloadBytes(blockRecord.description, estimate)
        && addVectorPayloadBytes(blockRecord.previewData, estimate)
        && addItems(blockRecord.previewData.size())
        && addVectorPayloadBytes(blockRecord.insertHandles, estimate)
        && addItems(blockRecord.insertHandles.size())
        && addAssociativeSlotBytes(blockRecord.entityMapCount(),
                sizeof(std::uint32_t), estimate)
        && addItems(blockRecord.entityMapCount())
        && estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateDimStyleTypedBytes(
        const DRW_Dimstyle& dimStyle, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_Dimstyle);
    itemCount = dimStyle.vars.size();
    if (itemCount > kMaxAdapterBasicTableItems
        || !addTableEntryRetainedBytes(dimStyle, estimate)
        || !addStringPayloadBytes(dimStyle.dimpost, estimate)
        || !addStringPayloadBytes(dimStyle.dimapost, estimate)
        || !addStringPayloadBytes(dimStyle.dimblk, estimate)
        || !addStringPayloadBytes(dimStyle.dimblk1, estimate)
        || !addStringPayloadBytes(dimStyle.dimblk2, estimate)
        || !addStringPayloadBytes(dimStyle.dimtxsty, estimate)
        || !addStringPayloadBytes(dimStyle.dimldrblk, estimate)
        || !addStringPayloadBytes(dimStyle.dimaltmzs, estimate)
        || !addStringPayloadBytes(dimStyle.dimmzs, estimate)
        || !addAssociativeSlotBytes(dimStyle.vars.size(),
                sizeof(std::pair<const std::string, DRW_Variant*>)
                    + 3u * sizeof(void*), estimate))
        return false;

    for (const auto& entry : dimStyle.vars) {
        if (!addStringPayloadBytes(entry.first, estimate)
            || !estimateTableEntryVariantBytes(entry.second, estimate))
            return false;
    }
    return estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateUcsTypedBytes(
        const DRW_UCS& ucs, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_UCS);
    itemCount = ucs.orthographicOptions.size();
    return itemCount <= DRW_UCS::kMaxOrthographicOptions
        && addTableEntryRetainedBytes(ucs, estimate)
        && addVectorPayloadBytes(ucs.orthographicOptions, estimate)
        && estimate <= kMaxAdapterBasicTableRetainedBytes;
}

template <typename Container, typename Value, typename Estimator>
void retainBasicTableTyped(dx_data* data, Container& destination,
        const Value& value, Estimator estimateValue) {
    constexpr std::size_t listNodeLinkBytes = 2u * sizeof(void*);
    if (data == nullptr || data->basicTableCaptureFailed)
        return;
    if (data->basicTableRetainedRecords >= kMaxAdapterBasicTableRecords) {
        data->basicTableCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    std::size_t itemCount = 0u;
    if (!estimateValue(value, estimatedBytes, itemCount)
        || estimatedBytes > kMaxAdapterBasicTableRetainedBytes
            - listNodeLinkBytes
        || data->basicTableRetainedItems > kMaxAdapterBasicTableItems
        || itemCount > kMaxAdapterBasicTableItems
                            - data->basicTableRetainedItems
        || data->basicTableRetainedBytes
            > kMaxAdapterBasicTableRetainedBytes
        || estimatedBytes + listNodeLinkBytes
            > kMaxAdapterBasicTableRetainedBytes
                                - data->basicTableRetainedBytes) {
        data->basicTableCaptureFailed = true;
        return;
    }
    estimatedBytes += listNodeLinkBytes;

    try {
        destination.push_back(value);
        ++data->basicTableRetainedRecords;
        data->basicTableRetainedItems += itemCount;
        data->basicTableRetainedBytes += estimatedBytes;
    } catch (...) {
        data->basicTableCaptureFailed = true;
    }
}

bool estimateRawDxfObjectBytes(
        const DRW_RawDxfObject& raw, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_RawDxfObject);
    if (!addAssociativeRetainedBytes(raw.name.size() + 1u, estimate)
        || !addAssociativeSlotBytes(raw.groups.size(), sizeof(DRW_Variant),
                                    estimate)
        || !addAssociativeSlotBytes(raw.rawValues.size(), sizeof(UTF8STRING),
                                    estimate))
        return false;
    for (const DRW_Variant& value : raw.groups) {
        if (value.type() == DRW_Variant::STRING) {
            // Copying a Variant string retains bytes after an embedded NUL,
            // even when later wire validation refuses that lexeme. Budget the
            // actual owned allocation before making any replay snapshot.
            const auto* text = value.content.s;
            const std::size_t length = text == nullptr ? 0u : text->size();
            if (!addAssociativeRetainedBytes(
                    length + (text == nullptr ? 0u : 1u), estimate))
                return false;
        } else if (value.type() == DRW_Variant::BINARY) {
            const auto* bytes = value.binary();
            if (bytes != nullptr
                && !addAssociativeRetainedBytes(bytes->size(), estimate))
                return false;
        }
    }
    for (const UTF8STRING& rawValue : raw.rawValues) {
        if (!addAssociativeRetainedBytes(rawValue.size() + 1u, estimate))
            return false;
    }
    return true;
}

bool estimateRawDxfObjectListNodeBytes(
        const DRW_RawDxfObject& raw, std::size_t& estimate) noexcept {
    return estimateRawDxfObjectBytes(raw, estimate)
        && addAssociativeSlotBytes(2u, sizeof(void*), estimate);
}

bool estimateRawDxfSectionBytes(
        const DRW_RawDxfSection& section, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_RawDxfSection);
    if (!addAssociativeRetainedBytes(section.m_name.size() + 1u, estimate)
        || !addAssociativeSlotBytes(section.m_groups.size(),
                                    sizeof(DRW_Variant), estimate)
        || !addAssociativeSlotBytes(section.m_rawValues.size(),
                                    sizeof(UTF8STRING), estimate))
        return false;
    for (const DRW_Variant& value : section.m_groups) {
        if (value.type() == DRW_Variant::STRING) {
            const char* text = value.c_str();
            const std::size_t length = text == nullptr ? 0u
                : std::char_traits<char>::length(text);
            if (!addAssociativeRetainedBytes(
                    length + (text == nullptr ? 0u : 1u), estimate))
                return false;
        } else if (value.type() == DRW_Variant::BINARY) {
            const auto* bytes = value.binary();
            if (bytes != nullptr
                && !addAssociativeRetainedBytes(bytes->size(), estimate))
                return false;
        }
    }
    for (const UTF8STRING& rawValue : section.m_rawValues) {
        if (!addAssociativeRetainedBytes(rawValue.size() + 1u, estimate))
            return false;
    }
    return true;
}

bool estimateRenderSettingsTypedBytes(
        const DRW_RenderSettings& settings, std::size_t& estimate,
        std::size_t& valueCount) noexcept {
    estimate = sizeof(DRW_RenderSettings);
    valueCount = 0;
    const auto addValues = [&valueCount](std::size_t count) {
        if (valueCount > kMaxAdapterRenderSettingsValues
            || count > kMaxAdapterRenderSettingsValues - valueCount)
            return false;
        valueCount += count;
        return true;
    };
    if (!addTableEntryRetainedBytes(settings, estimate)
        || !addStringPayloadBytes(settings.m_name, estimate)
        || !addStringPayloadBytes(settings.m_environmentImageFilename,
                                  estimate)
        || !addStringPayloadBytes(settings.m_description, estimate)
        || !addStringVectorPayloadBytes(settings.m_strings, estimate)
        || !addVectorPayloadBytes(settings.m_longs, estimate)
        || !addVectorPayloadBytes(settings.m_bools, estimate)
        || !addVectorPayloadBytes(settings.m_shorts, estimate)
        || !addVectorPayloadBytes(settings.m_bytes, estimate)
        || !addVectorPayloadBytes(settings.m_doubles, estimate)
        || !addVectorPayloadBytes(settings.dwgRawData(), estimate)
        || !addValues(settings.m_strings.size())
        || !addValues(settings.m_longs.size())
        || !addValues(settings.m_bools.size())
        || !addValues(settings.m_shorts.size())
        || !addValues(settings.m_bytes.size())
        || !addValues(settings.m_doubles.size())
        || !addAssociativeRetainedBytes(2u * sizeof(void*), estimate))
        return false;
    return true;
}

bool estimateSortEntsTypedBytes(
        const DRW_SortEntsTable& table, std::size_t& estimate,
        std::size_t& entryCount) noexcept {
    estimate = sizeof(DRW_SortEntsTable);
    entryCount = table.m_sortHandles.size();
    if (entryCount > kMaxAdapterSortEntsEntries
        || table.m_entityHandles.size()
            > kMaxAdapterSortEntsEntries - entryCount)
        return false;
    entryCount += table.m_entityHandles.size();
    return addTableEntryRetainedBytes(table, estimate)
        && addVectorPayloadBytes(table.m_sortHandles, estimate)
        && addVectorPayloadBytes(table.m_entityHandles, estimate)
        && addAssociativeRetainedBytes(2u * sizeof(void*), estimate);
}

bool estimateDwgSortEntsMembershipBytes(
        const DRW_DwgSortEntsMembership& receipt, std::size_t& estimate,
        std::size_t& entryCount) noexcept {
    estimate = sizeof(DRW_DwgSortEntsMembership);
    entryCount = receipt.m_entries.size();
    return entryCount <= kMaxAdapterDwgSortEntsReceiptEntries
        && addStringPayloadBytes(receipt.m_recordName, estimate)
        && addStringPayloadBytes(receipt.m_className, estimate)
        && addVectorPayloadBytes(receipt.m_entries, estimate)
        && addAssociativeRetainedBytes(2u * sizeof(void*), estimate);
}

bool estimateGroupTypedBytes(
        const DRW_Group& group, std::size_t& estimate,
        std::size_t& memberCount) noexcept {
    estimate = sizeof(DRW_Group);
    memberCount = group.m_entityHandles.size();
    return memberCount <= kMaxAdapterGroupMembers
        && addTableEntryRetainedBytes(group, estimate)
        && addStringPayloadBytes(group.m_description, estimate)
        && addVectorPayloadBytes(group.m_entityHandles, estimate)
        && addAssociativeRetainedBytes(2u * sizeof(void*), estimate);
}

bool estimateTableStyleTypedBytes(
        const DRW_TableStyle& style, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_TableStyle);
    itemCount = 0;
    const auto addItems = [&itemCount](std::size_t count) {
        if (itemCount > kMaxAdapterTableStyleItems
            || count > kMaxAdapterTableStyleItems - itemCount)
            return false;
        itemCount += count;
        return true;
    };
    const auto addColor = [&estimate](const DRW_TableStyleCmcColor& color) {
        return addStringPayloadBytes(color.m_name, estimate)
            && addStringPayloadBytes(color.m_bookName, estimate);
    };
    const auto addCell = [&estimate, &addItems, &addColor](
            const DRW_TableStyleCellStyle& cell) {
        if (!addVectorPayloadBytes(cell.m_borders, estimate)
            || !addStringPayloadBytes(
                cell.m_contentFormat.m_valueFormatString, estimate)
            || !addColor(cell.m_backgroundColorCmc)
            || !addColor(cell.m_contentFormat.m_contentColorCmc)
            || !addStringPayloadBytes(cell.m_name, estimate)
            || !addItems(cell.m_borders.size()))
            return false;
        for (const DRW_TableStyleBorder& border : cell.m_borders) {
            if (!addColor(border.m_colorCmc))
                return false;
        }
        return true;
    };
    if (!addTableEntryRetainedBytes(style, estimate)
        || !addStringPayloadBytes(style.m_name, estimate)
        || (style.hasDxfDescriptionBaseline()
            && (!addStringPayloadBytes(style.dxfOriginalDescription(),estimate)
                || !addStringPayloadBytes(style.dxfOriginalDescriptionRaw(),estimate)))
        || !addVectorPayloadBytes(style.m_rowStyles, estimate)
        || !addVectorPayloadBytes(style.m_cellStyles, estimate)
        || !addVectorPayloadBytes(style.m_subrecordRanges, estimate)
        || !addCell(style.m_tableCellStyle)
        || !addItems(style.m_rowStyles.size())
        || !addItems(style.m_cellStyles.size())
        || !addItems(style.m_subrecordRanges.size()))
        return false;
    for (const DRW_TableStyleRowStyle& row : style.m_rowStyles) {
        if (!addVectorPayloadBytes(row.m_borders, estimate)
            || !addStringPayloadBytes(row.m_textStyleName, estimate)
            || !addStringPayloadBytes(row.m_valueFormatString, estimate)
            || !addColor(row.m_textColorCmc)
            || !addColor(row.m_fillColorCmc)
            || !addItems(row.m_borders.size()))
            return false;
        for (const DRW_TableStyleBorder& border : row.m_borders) {
            if (!addColor(border.m_colorCmc))
                return false;
        }
    }
    for (const DRW_TableStyleCellStyle& cell : style.m_cellStyles) {
        if (!addCell(cell))
            return false;
    }
    for (const DRW_DwgSubrecordRange& range : style.m_subrecordRanges) {
        if (!addStringPayloadBytes(range.m_name, estimate))
            return false;
    }
    return addAssociativeRetainedBytes(2u * sizeof(void*), estimate);
}

bool estimateCellStyleMapTypedBytes(
        const DRW_CellStyleMap& styleMap, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_CellStyleMap);
    itemCount = 0u;
    const auto addItems = [&itemCount](std::size_t count) {
        if (itemCount > kMaxAdapterCellStyleMapItems
            || count > kMaxAdapterCellStyleMapItems - itemCount)
            return false;
        itemCount += count;
        return true;
    };
    const auto addColor = [&estimate](const DRW_TableStyleCmcColor& color) {
        return addStringPayloadBytes(color.m_name, estimate)
            && addStringPayloadBytes(color.m_bookName, estimate);
    };
    const auto addCell = [&estimate, &addItems, &addColor](
            const DRW_TableStyleCellStyle& cell) {
        if (!addVectorPayloadBytes(cell.m_borders, estimate)
            || !addStringPayloadBytes(
                cell.m_contentFormat.m_valueFormatString, estimate)
            || !addColor(cell.m_backgroundColorCmc)
            || !addColor(cell.m_contentFormat.m_contentColorCmc)
            || !addStringPayloadBytes(cell.m_name, estimate)
            || !addItems(cell.m_borders.size()))
            return false;
        for (const DRW_TableStyleBorder& border : cell.m_borders) {
            if (!addColor(border.m_colorCmc))
                return false;
        }
        return true;
    };

    if (!addTableEntryRetainedBytes(styleMap, estimate)
        || !addVectorPayloadBytes(styleMap.m_cellStyles, estimate)
        || !addVectorPayloadBytes(styleMap.m_subrecordRanges, estimate)
        || !addItems(styleMap.m_cellStyles.size())
        || !addItems(styleMap.m_subrecordRanges.size()))
        return false;
    for (const DRW_TableStyleCellStyle& cell : styleMap.m_cellStyles) {
        if (!addCell(cell))
            return false;
    }
    for (const DRW_DwgSubrecordRange& range : styleMap.m_subrecordRanges) {
        if (!addStringPayloadBytes(range.m_name, estimate))
            return false;
    }
    return addAssociativeRetainedBytes(2u * sizeof(void*), estimate);
}

bool estimateModelDocViewStyleTypedBytes(
        const DRW_DetailViewStyle& style, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_DetailViewStyle);
    itemCount = 0u;
    return addTableEntryRetainedBytes(style, estimate)
        && addStringPayloadBytes(style.m_modelDoc.m_description, estimate)
        && addStringPayloadBytes(style.m_modelDoc.m_displayName, estimate)
        && addStringPayloadBytes(style.m_identifierExcludeCharacters, estimate)
        && addStringPayloadBytes(style.m_viewLabelPattern, estimate);
}

bool estimateModelDocViewStyleTypedBytes(
        const DRW_SectionViewStyle& style, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_SectionViewStyle);
    itemCount = style.m_hatchAngles.size();
    return itemCount <= DRW_SectionViewStyle::kMaxHatchAngles
        && itemCount <= kMaxAdapterModelDocViewStyleTypedItems
        && addTableEntryRetainedBytes(style, estimate)
        && addStringPayloadBytes(style.m_modelDoc.m_description, estimate)
        && addStringPayloadBytes(style.m_modelDoc.m_displayName, estimate)
        && addStringPayloadBytes(style.m_identifierExcludeCharacters, estimate)
        && addStringPayloadBytes(style.m_viewLabelPattern, estimate)
        && addStringPayloadBytes(style.m_hatchPattern, estimate)
        && addVectorPayloadBytes(style.m_hatchAngles, estimate);
}

void failModelDocViewStyleTypedCapture(
        dx_data& data, bool resourceLimit) noexcept {
    if (resourceLimit)
        data.modelDocViewStyleTypedResourceLimitExceeded = true;
    else
        data.modelDocViewStyleTypedCaptureFailed = true;
    dx_modelDocViewStyleImportReceipt& receipt =
        data.modelDocViewStyleImport;
    if (receipt.generation == data.importGeneration) {
        if (resourceLimit)
            receipt.typedResourceLimitExceeded = true;
        else
            receipt.typedCaptureFailed = true;
    }
}

template <typename Record, typename Estimate>
void retainModelDocViewStyleTyped(
        dx_data* data, std::list<Record>& destination,
        const Record& record, Estimate estimate) {
    if (data == nullptr || data->modelDocViewStyleTypedCaptureFailed
        || data->modelDocViewStyleTypedResourceLimitExceeded)
        return;
    if (data->sourceFormat == dx_source_format::DXF
        && data->importGeneration != 0u
        && data->modelDocViewStyleImport.generation
            != data->importGeneration) {
        failModelDocViewStyleTypedCapture(*data, false);
        return;
    }
    std::size_t retainedBytes = 0u;
    std::size_t itemCount = 0u;
    if (!estimate(record, retainedBytes, itemCount)
        || !addAssociativeSlotBytes(2u, sizeof(void*), retainedBytes)) {
        failModelDocViewStyleTypedCapture(*data, true);
        return;
    }
    if (data->modelDocViewStyleTypedRetainedRecords
            >= kMaxAdapterModelDocViewStyleRecords
        || data->modelDocViewStyleTypedRetainedItems
            > kMaxAdapterModelDocViewStyleTypedItems
        || itemCount > kMaxAdapterModelDocViewStyleTypedItems
            - data->modelDocViewStyleTypedRetainedItems
        || data->modelDocViewStyleTypedRetainedBytes
            > kMaxAdapterModelDocViewStyleRetainedBytes
        || retainedBytes > kMaxAdapterModelDocViewStyleRetainedBytes
            - data->modelDocViewStyleTypedRetainedBytes) {
        failModelDocViewStyleTypedCapture(*data, true);
        return;
    }
    try {
        destination.push_back(record);
    } catch (...) {
        failModelDocViewStyleTypedCapture(*data, false);
        return;
    }
    ++data->modelDocViewStyleTypedRetainedRecords;
    data->modelDocViewStyleTypedRetainedItems += itemCount;
    data->modelDocViewStyleTypedRetainedBytes += retainedBytes;
}

bool estimateFieldCadValueBytes(
        const DRW_CadValue& value, std::size_t& estimate) noexcept {
    return estimateTableEntryVariantBytes(&value.m_value, estimate)
        && addStringPayloadBytes(value.m_formatString, estimate)
        && addStringPayloadBytes(value.m_valueString, estimate)
        && addVectorPayloadBytes(value.m_rawData, estimate);
}

bool estimateFieldTypedBytes(
        const DRW_Field& field, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_Field);
    itemCount = 0u;
    if (field.m_childHandles.size() > DRW_Field::kMaxItems
        || field.m_objectHandles.size() > DRW_Field::kMaxItems
        || field.m_childValues.size() > DRW_Field::kMaxItems)
        return false;
    const auto addItems = [&itemCount](std::size_t count) {
        if (itemCount > kMaxAdapterFieldTypedItems
            || count > kMaxAdapterFieldTypedItems - itemCount)
            return false;
        itemCount += count;
        return true;
    };
    if (!addTableEntryRetainedBytes(field, estimate)
        || !addStringPayloadBytes(field.m_evaluatorId, estimate)
        || !addStringPayloadBytes(field.m_fieldCode, estimate)
        || !addStringPayloadBytes(field.m_formatString, estimate)
        || !addStringPayloadBytes(field.m_evaluationErrorMessage, estimate)
        || !addStringPayloadBytes(field.m_valueString, estimate)
        || !addVectorPayloadBytes(field.m_childHandles, estimate)
        || !addVectorPayloadBytes(field.m_objectHandles, estimate)
        || !addVectorPayloadBytes(field.m_childValues, estimate)
        || !estimateFieldCadValueBytes(field.m_value, estimate)
        || !addItems(field.m_childHandles.size())
        || !addItems(field.m_objectHandles.size())
        || !addItems(field.m_childValues.size()))
        return false;
    for (const DRW_Field::ChildValue& child : field.m_childValues) {
        if (!addStringPayloadBytes(child.m_key, estimate)
            || !estimateFieldCadValueBytes(child.m_value, estimate))
            return false;
    }
    return true;
}

bool estimateFieldListTypedBytes(
        const DRW_FieldList& fieldList, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_FieldList);
    itemCount = fieldList.m_fieldHandles.size();
    return itemCount <= DRW_Field::kMaxItems
        && addTableEntryRetainedBytes(fieldList, estimate)
        && addVectorPayloadBytes(fieldList.m_fieldHandles, estimate);
}

bool estimateDataLinkTypedBytes(
        const DRW_DataLink& dataLink,
        std::size_t& estimate, std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_DataLink);
    itemCount = dataLink.m_customData.size();
    if (itemCount > kMaxAdapterDataLinkItems
        || !addTableEntryRetainedBytes(dataLink, estimate)
        || !addStringPayloadBytes(dataLink.m_dataAdapter, estimate)
        || !addStringPayloadBytes(dataLink.m_description, estimate)
        || !addStringPayloadBytes(dataLink.m_tooltip, estimate)
        || !addStringPayloadBytes(dataLink.m_connectionString, estimate)
        || !addStringPayloadBytes(dataLink.m_updateStatus, estimate)
        || !addAssociativeSlotBytes(dataLink.m_customData.size(),
                sizeof(DRW_DataLinkCustomData), estimate))
        return false;

    for (const DRW_DataLinkCustomData& customData : dataLink.m_customData) {
        if (!addStringPayloadBytes(customData.m_text, estimate))
            return false;
    }
    return estimate <= kMaxAdapterDataLinkRetainedBytes;
}

bool estimatePointCloudDefinitionBytes(
        const DRW_PointCloudDef& value, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    const int kind = static_cast<int>(value.m_kind);
    estimate = sizeof(DRW_PointCloudDef);
    itemCount = value.reactorHandles.size();
    if (kind < static_cast<int>(DRW_PointCloudDef::Definition)
        || kind > static_cast<int>(DRW_PointCloudDef::ReactorEx)
        || value.tType != DRW::POINTCLOUDDEF
        || value.m_classVersion < 0
        || value.m_classVersion > DRW_PointCloudDef::kMaxClassVersion
        || itemCount > kMaxAdapterPointCloudObjectItems
        || !addTableEntryRetainedBytes(value, estimate))
        return false;
    const auto addItems = [&itemCount](std::size_t count) noexcept {
        if (itemCount > kMaxAdapterPointCloudObjectItems
            || count > kMaxAdapterPointCloudObjectItems - itemCount)
            return false;
        itemCount += count;
        return true;
    };
    if (!addItems(value.extData.size()) || !addItems(value.appData.size()))
        return false;
    for (const auto& group : value.appData) {
        if (!addItems(group.size()))
            return false;
    }
    if (!addStringPayloadBytes(value.m_sourceFilename, estimate))
        return false;
    return estimate <= kMaxAdapterPointCloudObjectRetainedBytes;
}

bool normalizePointCloudDefinitionReactors(DRW_PointCloudDef& value) noexcept {
    if (value.appData.empty())
        return true;
    if (value.appData.size() != 1u)
        return false;
    const auto& group = value.appData.front();
    if (group.size() < 2u || group.front().code() != 102
        || group.front().type() != DRW_Variant::STRING
        || group.front().content.s == nullptr
        || *group.front().content.s != "ACAD_REACTORS"
        || group.back().code() != 102
        || group.back().type() != DRW_Variant::STRING
        || group.back().content.s == nullptr
        || *group.back().content.s != "}")
        return false;

    std::vector<std::uint32_t> reactors;
    try {
        reactors.reserve(group.size() - 2u);
        for (auto item = std::next(group.begin());
             item != std::prev(group.end()); ++item) {
            if (item->code() != 330 || item->type() != DRW_Variant::STRING
                || item->content.s == nullptr || item->content.s->empty())
                return false;
            std::uint32_t handle = 0u;
            const std::string& text = *item->content.s;
            const auto parsed = std::from_chars(
                text.data(), text.data() + text.size(), handle, 16);
            if (parsed.ec != std::errc{}
                || parsed.ptr != text.data() + text.size()
                || handle == 0u || handle == DRW::NoHandle)
                return false;
            reactors.push_back(handle);
        }
    } catch (...) {
        return false;
    }
    if (reactors.size()
            > static_cast<std::size_t>(
                (std::numeric_limits<std::int32_t>::max)())
        || reactors != value.reactorHandles)
        return false;
    value.setDwgCommonObjectState(
        static_cast<std::int32_t>(reactors.size()),
        value.extensionDictionaryFlag(), value.hasDataStorageBinaryData());
    value.appData.clear();
    return true;
}

bool pointCloudDefinitionModelEqual(const DRW_PointCloudDef& left,
                                    const DRW_PointCloudDef& right,
                                    DRW::Version version) noexcept {
    const auto sameCoord = [](const DRW_Coord& a, const DRW_Coord& b) {
        return std::memcmp(&a.x, &b.x, sizeof(a.x)) == 0
            && std::memcmp(&a.y, &b.y, sizeof(a.y)) == 0
            && std::memcmp(&a.z, &b.z, sizeof(a.z)) == 0;
    };
    return standardDwgCommonEqual(left, right, version, true)
        && left.m_kind == right.m_kind
        && left.m_classVersion == right.m_classVersion
        && left.m_sourceFilename == right.m_sourceFilename
        && left.m_isLoaded == right.m_isLoaded
        && left.m_pointCount == right.m_pointCount
        && sameCoord(left.m_extentsMin, right.m_extentsMin)
        && sameCoord(left.m_extentsMax, right.m_extentsMax);
}

bool pointCloudRawDxfObjectMatchesPhysical(
        const DRW_RawDxfObject& raw,
        const DRW_DxfObjectPhysicalSource& physical) noexcept {
    if (physical.status != DRW_DxfObjectPhysicalSource::Status::Complete
        || physical.name != raw.name || physical.version != raw.m_version
        || raw.hasRawValues == physical.binary
        || physical.marker.endOffset <= physical.marker.beginOffset
        || physical.endMarker.endOffset <= physical.endMarker.beginOffset
        || physical.endMarker.beginOffset < physical.marker.endOffset)
        return false;
    std::size_t groupIndex = 0u;
    std::size_t previousOrdinal = physical.marker.ordinal;
    std::size_t previousOffset = physical.marker.endOffset;
    for (const DRW_DxfObjectPhysicalSource::Field& field : physical.fields) {
        const DRW_DxfPhysicalRecordSpan& span = field.span;
        if (span.beginOffset < previousOffset || span.endOffset <= span.beginOffset
            || span.ordinal <= previousOrdinal)
            return false;
        previousOrdinal = span.ordinal;
        previousOffset = span.endOffset;
        if (span.ignoredComment)
            continue;
        if (groupIndex >= raw.groups.size()
            || raw.groups[groupIndex].code() != field.code)
            return false;
        ++groupIndex;
    }
    return groupIndex == raw.groups.size()
        && physical.endMarker.ordinal > previousOrdinal
        && physical.endMarker.beginOffset >= previousOffset;
}

bool pointCloudDefinitionRawProjectsToModel(
        const DRW_RawDxfObject& raw, const DRW_PointCloudDef& definition,
        DRW::Version version) noexcept {
    if (version < DRW::AC1027 || version > DRW::AC1032
        || raw.m_version != version
        || raw.groups.size() != raw.rawValues.size()
        || definition.handle == 0u || definition.handle == DRW::NoHandle
        || definition.parentHandle == 0u
        || definition.parentHandle == DRW::NoHandle
        || definition.m_classVersion < 0
        || definition.m_classVersion
            > DRW_PointCloudDef::kMaxClassVersion)
        return false;

    const bool classicDefinition =
        definition.m_kind == DRW_PointCloudDef::Definition
        && (dx_block_membership::equal(raw.name, "POINTCLOUDDEFINITION")
            || dx_block_membership::equal(raw.name,
                                           "ACDBPOINTCLOUDDEFINITION"));
    const bool extendedDefinition =
        definition.m_kind == DRW_PointCloudDef::DefinitionEx
        && (dx_block_membership::equal(
                raw.name, "POINTCLOUDDEFINITIONEX")
            || dx_block_membership::equal(raw.name,
                                           "ACDBPOINTCLOUDDEFEX"));
    const bool classicReactor =
        definition.m_kind == DRW_PointCloudDef::Reactor
        && (dx_block_membership::equal(raw.name, "POINTCLOUDDEFREACTOR")
            || dx_block_membership::equal(
                raw.name, "ACDBPOINTCLOUDDEFREACTOR"));
    const bool extendedReactor =
        definition.m_kind == DRW_PointCloudDef::ReactorEx
        && (dx_block_membership::equal(raw.name,
                                       "POINTCLOUDDEFREACTOREX")
            || dx_block_membership::equal(
                raw.name, "ACDBPOINTCLOUDDEFREACTOREX"));
    const bool isDefinition = classicDefinition || extendedDefinition;
    const char* subclassName = isDefinition
        ? (classicDefinition ? "AcDbPointCloudDef" : "AcDbPointCloudDefEx")
        : classicReactor ? "AcDbPointCloudDefReactor"
        : extendedReactor ? "AcDbPointCloudDefReactorEx" : nullptr;
    if (subclassName == nullptr) {
        return false;
    }
    if (isDefinition
        && (definition.m_sourceFilename.empty()
            || definition.m_pointCount > DRW_PointCloudDef::kMaxPointCount
            || !std::isfinite(definition.m_extentsMin.x)
            || !std::isfinite(definition.m_extentsMin.y)
            || !std::isfinite(definition.m_extentsMin.z)
            || !std::isfinite(definition.m_extentsMax.x)
            || !std::isfinite(definition.m_extentsMax.y)
            || !std::isfinite(definition.m_extentsMax.z)))
        return false;
    const auto isText = [](const DRW_Variant& field) {
        return field.type() == DRW_Variant::STRING
            && field.content.s != nullptr;
    };
    const auto parseHandle = [](const DRW_Variant& field,
                                std::uint32_t expected) {
        if (field.type() != DRW_Variant::STRING
            || field.content.s == nullptr || field.content.s->empty()
            || expected == 0u || expected == DRW::NoHandle)
            return false;
        const std::string& text = *field.content.s;
        std::uint64_t actual = 0u;
        const auto parsed = std::from_chars(
            text.data(), text.data() + text.size(), actual, 16);
        return parsed.ec == std::errc{}
            && parsed.ptr == text.data() + text.size()
            && actual == expected;
    };
    const auto sameReal = [](double left, double right) {
        return std::memcmp(&left, &right, sizeof(left)) == 0;
    };
    const auto at = [&raw](std::size_t index, int code) {
        return index < raw.groups.size()
            && raw.groups[index].code() == code;
    };

    std::size_t index = 0u;
    if (!at(index, 5)
        || !parseHandle(raw.groups[index], definition.handle))
        return false;
    ++index;

    std::size_t reactorCount = 0u;
    if (at(index, 102)) {
        if (!isText(raw.groups[index])
            || *raw.groups[index].content.s != "{ACAD_REACTORS"
            || !isDefinition
            || definition.reactorHandles.empty()
            || definition.reactorCount()
                != static_cast<std::int32_t>(definition.reactorHandles.size()))
            return false;
        ++index;
        while (at(index, 330)) {
            if (reactorCount >= definition.reactorHandles.size()
                || !parseHandle(raw.groups[index],
                                definition.reactorHandles[reactorCount]))
                return false;
            ++reactorCount;
            ++index;
        }
        if (!at(index, 102) || !isText(raw.groups[index])
            || *raw.groups[index].content.s != "}")
            return false;
        ++index;
    }
    if (reactorCount != definition.reactorHandles.size()
        || !at(index, 330)
        || !parseHandle(raw.groups[index], definition.parentHandle))
        return false;
    ++index;
    if (!at(index, 100) || !isText(raw.groups[index])
        || *raw.groups[index].content.s != subclassName)
        return false;
    ++index;
    if (!at(index, 90)
        || raw.groups[index].type() != DRW_Variant::INTEGER
        || raw.groups[index].i_val() != definition.m_classVersion)
        return false;
    ++index;

    if (isDefinition) {
        if (!at(index, 1) || !isText(raw.groups[index])
            || *raw.groups[index].content.s != definition.m_sourceFilename)
            return false;
        ++index;
        if (!at(index, 280)
            || raw.groups[index].type() != DRW_Variant::INTEGER
            || (raw.groups[index].i_val() != 0
                && raw.groups[index].i_val() != 1)
            || definition.m_isLoaded
                != (raw.groups[index].i_val() != 0))
            return false;
        ++index;
        if (!at(index, 160)
            || raw.groups[index].type() != DRW_Variant::INTEGER64
            || raw.groups[index].i64_val() < 0
            || static_cast<std::uint64_t>(raw.groups[index].i64_val())
                != definition.m_pointCount)
            return false;
        ++index;
        const std::array<std::pair<int, double>, 6u> coordinates{{
            {10, definition.m_extentsMin.x},
            {20, definition.m_extentsMin.y},
            {30, definition.m_extentsMin.z},
            {11, definition.m_extentsMax.x},
            {21, definition.m_extentsMax.y},
            {31, definition.m_extentsMax.z}}};
        for (const auto& coordinate : coordinates) {
            if (!at(index, coordinate.first)
                || raw.groups[index].type() != DRW_Variant::DOUBLE
                || !std::isfinite(raw.groups[index].content.d)
                || !sameReal(raw.groups[index].content.d,
                             coordinate.second))
                return false;
            ++index;
        }
    }
    return index == raw.groups.size();
}

bool pointCloudExModelEqual(const DRW_PointCloudEx& left,
                            const DRW_PointCloudEx& right,
                            DRW::Version version) noexcept {
    const auto equalVariant = [version](const DRW_Variant& a,
                                        const DRW_Variant& b) {
        return standardDwgVariantEqual(a, b, version);
    };
    const auto sameReal = [](double a, double b) {
        return std::memcmp(&a, &b, sizeof(a)) == 0;
    };
    const auto sameCoord = [&sameReal](const DRW_Coord& a,
                                       const DRW_Coord& b) {
        return sameReal(a.x, b.x) && sameReal(a.y, b.y)
            && sameReal(a.z, b.z);
    };
    if (!dxfAttdef::Decoder::sameEntityModel(left, right, equalVariant)
        || std::tie(left.classVersion, left.isLocked, left.definitionHandle,
                    left.reactorHandle, left.name, left.showIntensity,
                    left.showCropping, left.croppingCount, left.unknownInt0,
                    left.unknownInt1, left.stylizationType,
                    left.intensityColorScheme, left.currentColorScheme,
                    left.classificationColorScheme, left.intensityMin,
                    left.intensityMax, left.intensityOutOfRangeBehavior,
                    left.elevationOutOfRangeBehavior,
                    left.elevationApplyToFixedRange,
                    left.intensityAsGradient, left.elevationAsGradient)
            != std::tie(right.classVersion, right.isLocked,
                        right.definitionHandle, right.reactorHandle,
                        right.name, right.showIntensity, right.showCropping,
                        right.croppingCount, right.unknownInt0,
                        right.unknownInt1, right.stylizationType,
                        right.intensityColorScheme, right.currentColorScheme,
                        right.classificationColorScheme, right.intensityMin,
                        right.intensityMax,
                        right.intensityOutOfRangeBehavior,
                        right.elevationOutOfRangeBehavior,
                        right.elevationApplyToFixedRange,
                        right.intensityAsGradient, right.elevationAsGradient)
        || left.croppings.size() != right.croppings.size()
        || !sameCoord(left.extentsMin, right.extentsMin)
        || !sameCoord(left.extentsMax, right.extentsMax)
        || !sameCoord(left.ucsOrigin, right.ucsOrigin)
        || !sameCoord(left.ucsXDirection, right.ucsXDirection)
        || !sameCoord(left.ucsYDirection, right.ucsYDirection)
        || !sameCoord(left.ucsZDirection, right.ucsZDirection)
        || !sameReal(left.elevationMin, right.elevationMin)
        || !sameReal(left.elevationMax, right.elevationMax)
        || !sameReal(left.intensityMin, right.intensityMin)
        || !sameReal(left.intensityMax, right.intensityMax))
        return false;
    for (std::size_t i = 0u; i < left.croppings.size(); ++i) {
        const DRW_PointCloudExCropping& a = left.croppings[i];
        const DRW_PointCloudExCropping& b = right.croppings[i];
        if (std::tie(a.type, a.isInside, a.isInverted, a.pointCount)
                != std::tie(b.type, b.isInside, b.isInverted, b.pointCount)
            || a.points.size() != b.points.size()
            || !sameCoord(a.cropPlane, b.cropPlane)
            || !sameCoord(a.cropXDirection, b.cropXDirection)
            || !sameCoord(a.cropYDirection, b.cropYDirection))
            return false;
        for (std::size_t point = 0u; point < a.points.size(); ++point) {
            if (!sameCoord(a.points[point], b.points[point]))
                return false;
        }
    }
    return true;
}

bool pointCloudPhysicalRecordValid(
        const DRW_DxfPhysicalEntitySource& record, const char* entityName,
        DRW::Version version, bool binary) noexcept {
    if (entityName == nullptr
        || !dx_block_membership::equal(record.name, entityName)
        || record.marker.ignoredComment
        || record.marker.beginOffset >= record.marker.endOffset
        || record.marker.ordinal >= record.endOrdinal
        || record.endOffset < record.marker.endOffset
        || record.groups.size() != record.rawValues.size()
        || record.groups.size() != record.spans.size())
        return false;
    std::size_t ordinal = record.marker.ordinal;
    std::size_t offset = record.marker.endOffset;
    for (std::size_t i = 0u; i < record.groups.size(); ++i) {
        const DRW_Variant& field = record.groups[i];
        const DRW_DxfPhysicalRecordSpan& span = record.spans[i];
        if (ordinal == (std::numeric_limits<std::size_t>::max)()
            || span.ordinal != ordinal + 1u
            || span.beginOffset < offset || span.beginOffset >= span.endOffset
            || (span.ignoredComment && field.code() != 999)
            || field.code() == 0
            || (binary && !record.rawValues[i].empty()))
            return false;
        if (field.type() == DRW_Variant::STRING) {
            if (!field.content.s)
                return false;
        } else if (field.type() != DRW_Variant::INTEGER
                   && field.type() != DRW_Variant::INTEGER64
                   && field.type() != DRW_Variant::DOUBLE) {
            return false;
        }
        ordinal = span.ordinal;
        offset = span.endOffset;
    }
    return ordinal != (std::numeric_limits<std::size_t>::max)()
        && ordinal + 1u == record.endOrdinal
        && offset <= record.endOffset
        && version >= DRW::AC1021 && version <= DRW::AC1032;
}

bool pointCloudExPhysicalRecordValid(
        const DRW_DxfPhysicalEntitySource& record,
        DRW::Version version, bool binary) noexcept {
    return pointCloudPhysicalRecordValid(
        record, "POINTCLOUDEX", version, binary);
}

bool pointCloudModelEqual(const DRW_PointCloud& left,
                          const DRW_PointCloud& right,
                          DRW::Version version) noexcept {
    const auto equalVariant = [version](const DRW_Variant& a,
                                        const DRW_Variant& b) {
        return standardDwgVariantEqual(a, b, version);
    };
    const auto sameReal = [](double a, double b) {
        return std::memcmp(&a, &b, sizeof(a)) == 0;
    };
    const auto sameCoord = [&sameReal](const DRW_Coord& a,
                                       const DRW_Coord& b) {
        return sameReal(a.x, b.x) && sameReal(a.y, b.y)
            && sameReal(a.z, b.z);
    };
    if (!dxfAttdef::Decoder::sameEntityModel(left, right, equalVariant)
        || std::tie(left.classVersion, left.savedFilename,
                    left.sourceFileCount, left.sourceFiles, left.pointCount,
                    left.ucsName, left.definitionHandle, left.reactorHandle,
                    left.showIntensity, left.intensityScheme,
                    left.showClipping, left.clippingCount)
            != std::tie(right.classVersion, right.savedFilename,
                        right.sourceFileCount, right.sourceFiles,
                        right.pointCount, right.ucsName,
                        right.definitionHandle, right.reactorHandle,
                        right.showIntensity, right.intensityScheme,
                        right.showClipping, right.clippingCount)
        || left.clippings.size() != right.clippings.size()
        || !sameCoord(left.origin, right.origin)
        || !sameCoord(left.extentsMin, right.extentsMin)
        || !sameCoord(left.extentsMax, right.extentsMax)
        || !sameCoord(left.ucsOrigin, right.ucsOrigin)
        || !sameCoord(left.ucsXDirection, right.ucsXDirection)
        || !sameCoord(left.ucsYDirection, right.ucsYDirection)
        || !sameCoord(left.ucsZDirection, right.ucsZDirection)
        || !sameReal(left.intensityStyle.minIntensity,
                     right.intensityStyle.minIntensity)
        || !sameReal(left.intensityStyle.maxIntensity,
                     right.intensityStyle.maxIntensity)
        || !sameReal(left.intensityStyle.lowThreshold,
                     right.intensityStyle.lowThreshold)
        || !sameReal(left.intensityStyle.highThreshold,
                     right.intensityStyle.highThreshold))
        return false;
    for (std::size_t i = 0u; i < left.clippings.size(); ++i) {
        const DRW_PointCloudClipping& a = left.clippings[i];
        const DRW_PointCloudClipping& b = right.clippings[i];
        if (std::tie(a.isInverted, a.type, a.vertexCount)
                != std::tie(b.isInverted, b.type, b.vertexCount)
            || a.vertices.size() != b.vertices.size()
            || !sameReal(a.zMin, b.zMin) || !sameReal(a.zMax, b.zMax))
            return false;
        for (std::size_t vertex = 0u; vertex < a.vertices.size(); ++vertex) {
            if (!sameCoord(a.vertices[vertex], b.vertices[vertex]))
                return false;
        }
    }
    return true;
}
}
