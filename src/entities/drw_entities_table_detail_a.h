#ifndef DRW_ENTITIES_TABLE_DETAIL_A_H
#define DRW_ENTITIES_TABLE_DETAIL_A_H

/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2022 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <typeinfo>
#include <type_traits>
#include <utility>
#include <vector>
#include "drw_entities.h"
#include "drw_dxf_extrusion.h"
#include "intern/dxfreader.h"
#include "intern/dxf_hex.h"
#include "intern/dxfnumber.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfvalue.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dxftransparency.h"
#include "intern/drw_textcodec.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwg_tablecontent.h"
#include "intern/dwghatchboundary.h"
#include "intern/dwgreader.h"
#include "intern/dwgsafety.h"
#include "intern/dwg_appdata.h"



#include "drw_entities_table_detail_decl.h"

namespace {
std::shared_ptr<DRW_Vertex2D> makeVertex2DNoThrow() noexcept{
    try {
        return std::make_shared<DRW_Vertex2D>();
    } catch (...) {
        return {};
    }
}
}

namespace {
bool validAc1018TableVirtualEdgeLayout(
        const std::vector<DRW_TableRow>& rows) noexcept{
    if (rows.empty() || rows.front().m_cells.empty())
        return false;
    const std::size_t columns = rows.front().m_cells.size();
    constexpr std::array<std::uint32_t, 4> borderColorFlags = {{
        0x00000040u, 0x00000080u, 0x00000100u, 0x00000200u
    }};
    constexpr std::array<std::uint32_t, 4> borderLineweightFlags = {{
        0x00000400u, 0x00000800u, 0x00001000u, 0x00002000u
    }};
    constexpr std::array<std::uint32_t, 4> borderVisibilityFlags = {{
        0x00004000u, 0x00008000u, 0x00010000u, 0x00020000u
    }};
    constexpr std::array<std::size_t, 4> adjacentEdge = {{2u, 3u, 0u, 1u}};

    const auto hasBorderOverride = [&](const DRW_TableCell& cell,
                                       std::size_t edge) {
        return (cell.m_overrideFlags
                & (borderColorFlags[edge] | borderLineweightFlags[edge]
                   | borderVisibilityFlags[edge])) != 0u;
    };
    for (std::size_t row = 0u; row < rows.size(); ++row) {
        if (rows[row].m_cells.size() != columns)
            return false;
        for (std::size_t column = 0u; column < columns; ++column) {
            const DRW_TableCell& cell = rows[row].m_cells[column];
            if (cell.m_edgeFlags < 0 || cell.m_edgeFlags > 15
                || (cell.m_virtualEdgeFlags & ~0x0Fu) != 0u)
                return false;
            std::uint32_t expectedEdgeFlags = cell.m_virtualEdgeFlags;
            for (std::size_t edge = 0u; edge < borderColorFlags.size();
                 ++edge) {
                if (hasBorderOverride(cell, edge))
                    expectedEdgeFlags |= 1u << edge;
                if ((cell.m_virtualEdgeFlags & (1u << edge)) == 0u)
                    continue;
                if (hasBorderOverride(cell, edge))
                    return false;

                std::size_t neighborRow = row;
                std::size_t neighborColumn = column;
                switch (edge) {
                case 0u:
                    if (row == 0u)
                        return false;
                    --neighborRow;
                    break;
                case 1u:
                    if (column + 1u >= columns)
                        return false;
                    ++neighborColumn;
                    break;
                case 2u:
                    if (row + 1u >= rows.size())
                        return false;
                    ++neighborRow;
                    break;
                case 3u:
                    if (column == 0u)
                        return false;
                    --neighborColumn;
                    break;
                default:
                    return false;
                }
                const DRW_TableCell& neighbor =
                    rows[neighborRow].m_cells[neighborColumn];
                const std::size_t opposite = adjacentEdge[edge];
                const std::uint32_t oppositeBit = 1u << opposite;
                if ((neighbor.m_edgeFlags & oppositeBit) == 0u
                    || (neighbor.m_virtualEdgeFlags & oppositeBit) != 0u
                    || !hasBorderOverride(neighbor, opposite))
                    return false;
            }
            if (static_cast<std::uint32_t>(cell.m_edgeFlags)
                != expectedEdgeFlags)
                return false;
        }
    }
    return true;
}
}

namespace {
std::uint64_t tableTextEndBit(const dwgBuffer *bodyBuf,
                              const dwgBuffer *textBuf,
                              const TableDwgBounds& bounds){
    return textBuf == bodyBuf ? bounds.bodyEndBit : bounds.stringEndBit;
}
}

namespace {
bool readBoundedRawShort16(dwgBuffer& buffer, std::uint64_t endBit,
                           std::uint16_t& value){
    if (!proxyEntityHasBits(buffer, endBit, 16))
        return false;
    value = buffer.getRawShort16();
    return buffer.isGood();
}
}

namespace {
bool skipTableBitLong(dwgBuffer& buffer, std::uint64_t endBit){
    std::int32_t value = 0;
    return readBoundedBitLong(buffer, endBit, value);
}
}

namespace {
bool skipTableBitDouble(dwgBuffer& buffer, std::uint64_t endBit){
    double value = 0.0;
    return readBoundedBitDouble(buffer, endBit, value);
}
}

namespace {
[[maybe_unused]] bool skipTableRawChar8(dwgBuffer& buffer, std::uint64_t endBit){
    std::uint8_t value = 0;
    return readBoundedRawChar8(buffer, endBit, value);
}
}

namespace {
bool readDwgHatchBoundaryHandles(
        dwgBuffer& handleBuffer, std::uint64_t handleEndBit,
        std::uint32_t baseHandle,
        const std::vector<std::uint32_t>& counts,
        const std::vector<std::shared_ptr<DRW_HatchLoop>>& loops){
    if (counts.size() != loops.size())
        return false;

    std::uint32_t total = 0;
    std::vector<std::vector<std::uint32_t>> parsedHandles;
    if (!DRW::reserve(parsedHandles, counts.size()))
        return false;
    for (std::size_t i = 0; i != counts.size(); ++i) {
        const std::uint32_t count = counts[i];
        if (count > static_cast<std::uint32_t>(kMaxHatchItems)
            || total > static_cast<std::uint32_t>(kMaxHatchItems) - count
            || !loops[i])
            return false;
        parsedHandles.emplace_back();
        if (!DRW::reserve(parsedHandles.back(), count))
            return false;
        total += count;
    }

    for (std::size_t i = 0; i != counts.size(); ++i) {
        for (std::uint32_t j = 0; j != counts[i]; ++j) {
            std::uint32_t reference = 0;
            if (!readBoundedDwgSoftPointer(handleBuffer, handleEndBit,
                                           baseHandle, reference))
                return false;
            parsedHandles[i].push_back(reference);
        }
    }
    if (!handleBuffer.isGood())
        return false;
    for (std::size_t i = 0; i != loops.size(); ++i)
        loops[i]->m_boundaryHandles = std::move(parsedHandles[i]);
    return true;
}
}

namespace {
bool validAc1018TableRetainedOverrideRanges(
        DRW::Version version, const DRW_Table& table){
    const DRW_TableContent& content = table.m_content;
    const std::uint32_t tableOverrideFlags = table.m_tableOverrideFlags;
    const std::vector<DRW_DwgSubrecordRange>& ranges =
        content.m_subrecordRanges;
    if (ranges.empty())
        return true;
    if (version != DRW::AC1018)
        return false;

    std::size_t cellRangeCount = 0u;
    for (const DRW_TableRow& row : content.m_rows) {
        for (const DRW_TableCell& cell : row.m_cells) {
            if (cell.m_overrideFlags != 0u
                || cell.m_virtualEdgeFlags != 0u
                || (cell.m_contents.size() == 1u
                    && !cell.m_contents.front().m_text.empty()))
                ++cellRangeCount;
        }
    }
    if (ranges.size() != cellRangeCount + 1u)
        return false;

    constexpr std::uint32_t supportedCellMask = 0x0003FFFFu;
    constexpr std::uint32_t cellAlignmentFlag = 0x00000001u;
    constexpr std::uint32_t backgroundFillNoneFlag = 0x00000002u;
    constexpr std::uint32_t backgroundColorFlag = 0x00000004u;
    constexpr std::uint32_t contentColorFlag = 0x00000008u;
    constexpr std::uint32_t cellTextHeightFlag = 0x00000020u;
    constexpr std::array<std::uint32_t, 4> cellBorderColorFlags = {{
        0x00000040u, 0x00000080u, 0x00000100u, 0x00000200u
    }};
    constexpr std::array<std::uint32_t, 4> cellBorderLineweightFlags = {{
        0x00000400u, 0x00000800u, 0x00001000u, 0x00002000u
    }};
    constexpr std::array<std::uint32_t, 4> cellBorderVisibilityFlags = {{
        0x00004000u, 0x00008000u, 0x00010000u, 0x00020000u
    }};

    std::uint64_t previousEndBit = 0u;
    std::size_t rangeIndex = 0u;
    for (const DRW_TableRow& row : content.m_rows) {
        for (const DRW_TableCell& cell : row.m_cells) {
            const bool hasRange = cell.m_overrideFlags != 0u
                || cell.m_virtualEdgeFlags != 0u
                || (cell.m_contents.size() == 1u
                    && !cell.m_contents.front().m_text.empty());
            if (!hasRange)
                continue;
            if ((cell.m_overrideFlags & ~supportedCellMask) != 0u)
                return false;

            dwgBufferW expectedCellRange;
            try {
                expectedCellRange.putBitLong(
                    static_cast<std::int32_t>(cell.m_overrideFlags));
                expectedCellRange.putRawChar8(
                    static_cast<std::uint8_t>(cell.m_virtualEdgeFlags));
                if ((cell.m_overrideFlags & cellAlignmentFlag) != 0u)
                    expectedCellRange.putRawShort16(
                        static_cast<std::uint16_t>(cell.m_textAlignment));
                if ((cell.m_overrideFlags & backgroundFillNoneFlag) != 0u)
                    expectedCellRange.putBit(!cell.m_backgroundEnabled);
                if ((cell.m_overrideFlags & backgroundColorFlag) != 0u)
                    expectedCellRange.putCmColor(version,
                        static_cast<std::uint16_t>(cell.m_fillColorRgb));
                if ((cell.m_overrideFlags & contentColorFlag) != 0u)
                    expectedCellRange.putCmColor(version,
                        static_cast<std::uint16_t>(cell.m_textColorRgb));
                // The text-style H is in the parallel handle stream, not this
                // body-bit range. The typed writer and graph preflight handle
                // its role and target separately.
                if ((cell.m_overrideFlags & cellTextHeightFlag) != 0u)
                    expectedCellRange.putBitDouble(cell.m_textHeight);
                for (std::size_t edge = 0u;
                     edge < cellBorderColorFlags.size(); ++edge) {
                    const DRW_TableBorder& border = cell.m_borders[edge];
                    if ((cell.m_overrideFlags
                         & cellBorderColorFlags[edge]) != 0u)
                        expectedCellRange.putCmColor(version,
                            static_cast<std::uint16_t>(border.m_colorRgb));
                    if ((cell.m_overrideFlags
                         & cellBorderLineweightFlags[edge]) != 0u)
                        expectedCellRange.putBitShort(
                            static_cast<std::uint16_t>(border.m_lineWeight));
                    if ((cell.m_overrideFlags
                         & cellBorderVisibilityFlags[edge]) != 0u)
                        expectedCellRange.putBitShort(
                            border.m_visible ? 1u : 0u);
                }
            } catch (...) {
                return false;
            }

            const DRW_DwgSubrecordRange& range = ranges[rangeIndex++];
            if (range.m_name != "r2007-table-cell-overrides"
                || range.m_version != DRW::AC1018
                || range.m_count != cell.m_overrideFlags
                || range.m_rawHandleCode != 0u
                || !expectedCellRange.isGood()
                || range.m_bitSize != expectedCellRange.bitCount()
                || !range.m_parseComplete
                || range.m_startBit < previousEndBit
                || range.m_bitSize
                    > std::numeric_limits<std::uint64_t>::max()
                        - range.m_startBit)
                return false;
            previousEndBit = range.m_startBit + range.m_bitSize;
        }
    }

    const DRW_DwgSubrecordRange& tableRange = ranges.back();
    constexpr std::uint32_t supportedTableMask =
        0x00004000u | 0x00008000u | 0x00010000u
        | 0x00100000u | 0x00200000u | 0x00400000u;
    const std::uint32_t expectedMaskCount = tableOverrideFlags == 0u ? 0u : 1u;
    dwgBufferW expectedTableRange;
    bool supportedValues =
        (tableOverrideFlags & ~supportedTableMask) == 0u;
    for (std::size_t i = 0u; supportedValues && i < 3u; ++i) {
        const bool hasAlignment =
            (tableOverrideFlags & (0x00004000u << i)) != 0u;
        const int alignment = table.m_tableRowAlignmentOverrides[i];
        const bool hasTextHeight =
            (tableOverrideFlags & (0x00100000u << i)) != 0u;
        const double textHeight = table.m_tableRowHeightOverrides[i];
        supportedValues = (hasAlignment
                ? (alignment >= 1 && alignment <= 9) : alignment == 0)
            && (hasTextHeight ? std::isfinite(textHeight)
                              : textHeight == 0.0);
    }
    if (!supportedValues)
        return false;
    try {
        expectedTableRange.putBit(tableOverrideFlags != 0u);
        if (tableOverrideFlags != 0u) {
            expectedTableRange.putBitLong(
                static_cast<std::int32_t>(tableOverrideFlags));
            for (std::size_t i = 0u; i < 3u; ++i) {
                if ((tableOverrideFlags & (0x00004000u << i)) != 0u)
                    expectedTableRange.putBitShort(static_cast<std::uint16_t>(
                        table.m_tableRowAlignmentOverrides[i]));
            }
            for (std::size_t i = 0u; i < 3u; ++i) {
                if ((tableOverrideFlags & (0x00100000u << i)) != 0u)
                    expectedTableRange.putBitDouble(
                        table.m_tableRowHeightOverrides[i]);
            }
        }
        expectedTableRange.putBit(false);
        expectedTableRange.putBit(false);
        expectedTableRange.putBit(false);
    } catch (...) {
        return false;
    }
    return (tableOverrideFlags & ~supportedTableMask) == 0u
        && tableRange.m_name == "r2007-table-overrides"
        && tableRange.m_version == DRW::AC1018
        && tableRange.m_count == expectedMaskCount
        && tableRange.m_rawHandleCode == 0u
        && expectedTableRange.isGood()
        && tableRange.m_bitSize == expectedTableRange.bitCount()
        && tableRange.m_parseComplete
        && tableRange.m_startBit >= previousEndBit
        && tableRange.m_bitSize
            <= std::numeric_limits<std::uint64_t>::max()
                - tableRange.m_startBit;
}
}

namespace {
void seekTableObjectHandleStream(DRW::Version version, dwgBuffer *buf, std::uint32_t objSize){
    if (version > DRW::AC1018) {
        buf->setPosition(objSize >> 3);
        buf->setBitPos(objSize & 7);
    }
}
}

namespace {
bool readTableObjectCommonHandles(dwgBuffer *buf, std::uint32_t baseHandle,
                                  std::int32_t numReactors, std::uint8_t xDictFlag,
                                  std::uint32_t *parentHandle,
                                  std::vector<std::uint32_t> *reactorHandles,
                                  std::uint32_t *xDictHandle,
                                  std::uint64_t handleEndBit,
                                  const dwgBuffer *bodyBuf,
                                  const dwgBuffer *strBuf){
    if (buf == nullptr || !buf->isGood()
        || !dwgSafety::validReactorCount(numReactors)) {
        if (buf != nullptr)
            buf->invalidate();
        return false;
    }
    const auto readCommonHandle = [&](const char *slot, dwgHandle& handle) {
        const std::uint64_t handleStart = currentDwgBit(buf);
        const bool read = readBoundedDwgHandle(
            *buf, handleEndBit, baseHandle, true, handle);
        traceTableHandleSlot(slot, bodyBuf, strBuf, handleStart, buf,
                             read ? &handle : nullptr, -1, read);
        return read;
    };
    std::vector<std::uint32_t> parsedReactors;
    dwgHandle parentH;
    if (!readCommonHandle("common-owner", parentH))
        return false;
    if (!DRW::reserve(parsedReactors, numReactors))
        return false;
    for (std::int32_t i = 0; i < numReactors; ++i) {
        dwgHandle reactor;
        if (!readCommonHandle("common-reactor", reactor))
            return false;
        parsedReactors.push_back(reactor.ref);
    }

    std::uint32_t parsedXDictHandle = 0;
    if (xDictFlag != 1) {
        dwgHandle xDict;
        if (!readCommonHandle("common-extension-dictionary", xDict))
            return false;
        parsedXDictHandle = xDict.ref;
    }
    if (parentHandle)
        *parentHandle = parentH.ref;
    if (reactorHandles)
        *reactorHandles = std::move(parsedReactors);
    if (xDictHandle)
        *xDictHandle = parsedXDictHandle;
    return true;
}
}

namespace {
void traceTableBodyStringCandidate(DRW::Version version, dwgBuffer *bodyBuf,
                                   dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                                   const TableDwgBounds& bounds){
    if (!tableContentObjectHandleTraceActive || bodyBuf == nullptr
        || strBuf == nullptr || hdlBuf == nullptr
        || DRW_DBGGL != DRW_dbg::Level::Debug)
        return;
    dwgBuffer candidateBody = bodyBuf->forkIndependent();
    const std::uint64_t payloadStartBit = currentDwgBit(&candidateBody);
    std::vector<std::uint8_t> bytes;
    if (!readTableValueBytes(&candidateBody, bounds.bodyEndBit, bytes,
                             "TABLE string-carrier probe")) {
        DRW_DBG("TABLE CadValue body-string candidate rejected at bodyBit=");
        DRW_DBG(payloadStartBit); DRW_DBG("\n");
        return;
    }
    const std::uint64_t payloadEndBit = currentDwgBit(&candidateBody);
    std::int32_t unit = 0;
    if (!readBoundedBitLong(candidateBody, bounds.bodyEndBit, unit)) {
        DRW_DBG("TABLE CadValue body-string candidate byteCount=");
        DRW_DBG(bytes.size()); DRW_DBG(" bodyBit="); DRW_DBG(payloadStartBit);
        DRW_DBG(".."); DRW_DBG(payloadEndBit);
        DRW_DBG(" rejected: no bounded following unit\n");
        return;
    }
    std::uint32_t attributeCount = 0;
    const bool attributeCountRead = readTableBodyCount(
        version, &candidateBody, bounds.bodyEndBit,
        kMaxTableCellAttributes, 2, attributeCount);
    std::uint16_t contentFormatFlag = 0;
    const bool contentFormatFlagRead = attributeCountRead
        && attributeCount == 0
        && readBoundedBitShort(candidateBody, bounds.bodyEndBit,
                               contentFormatFlag);
    bool contentFormatProbeGood = false;
    bool cellStyleProbeGood = false;
    std::int32_t styleType = 0;
    bool semanticComplete = true;
    std::vector<DRW_DwgSubrecordRange> ranges;
    dwgBuffer candidateHandles = hdlBuf->forkIndependent();
    dwgBuffer candidateStrings = strBuf->forkIndependent();
    const std::uint64_t formatStartBit = currentDwgBit(&candidateStrings);
    const std::uint64_t stringEndBit = tableTextEndBit(
        &candidateBody, &candidateStrings, bounds);
    const UTF8STRING format = readTableText(
        version, &candidateStrings, stringEndBit);
    const std::uint64_t formatEndBit = currentDwgBit(&candidateStrings);
    const UTF8STRING display = readTableText(
        version, &candidateStrings, stringEndBit);
    if (contentFormatFlagRead && contentFormatFlag != 0) {
        contentFormatProbeGood = skipTableContentFormat(
            version, &candidateBody, &candidateStrings, &candidateHandles,
            &ranges, bounds);
        if (contentFormatProbeGood)
            cellStyleProbeGood = skipTableCellStyle(
                version, &candidateBody, &candidateStrings, &candidateHandles,
                styleType, semanticComplete, &ranges, bounds);
    }
    DRW_DBG("TABLE CadValue body-string candidate byteCount=");
    DRW_DBG(bytes.size()); DRW_DBG(" payloadBit=");
    DRW_DBG(payloadStartBit); DRW_DBG(".."); DRW_DBG(payloadEndBit);
    DRW_DBG(" unit="); DRW_DBG(unit); DRW_DBG(" bodyEndBit=");
    DRW_DBG(currentDwgBit(&candidateBody)); DRW_DBG(" attrCount=");
    if (attributeCountRead)
        DRW_DBG(attributeCount);
    else
        DRW_DBG("invalid");
    DRW_DBG(" contentFormatFlag=");
    if (contentFormatFlagRead)
        DRW_DBG(contentFormatFlag);
    else
        DRW_DBG("not-probed");
    DRW_DBG(" nextBodyBit="); DRW_DBG(currentDwgBit(&candidateBody));
    DRW_DBG(" formatBit=");
    DRW_DBG(formatStartBit); DRW_DBG(".."); DRW_DBG(formatEndBit);
    DRW_DBG(" displayEndBit="); DRW_DBG(currentDwgBit(&candidateStrings));
    DRW_DBG(" format="); DRW_DBG(format); DRW_DBG(" display=");
    DRW_DBG(display); DRW_DBG(" contentFormatProbe=");
    DRW_DBG(contentFormatProbeGood ? 1 : 0); DRW_DBG(" styleProbe=");
    DRW_DBG(cellStyleProbeGood ? 1 : 0); DRW_DBG(" styleType=");
    DRW_DBG(styleType); DRW_DBG(" finalBodyBit=");
    DRW_DBG(currentDwgBit(&candidateBody)); DRW_DBG(" finalStringBit=");
    DRW_DBG(currentDwgBit(&candidateStrings)); DRW_DBG(" finalHandleBit=");
    DRW_DBG(currentDwgBit(&candidateHandles)); DRW_DBG("\n");
}
}

namespace {
bool readTableCadValue(DRW::Version version, dwgBuffer *buf, dwgBuffer *strBuf,
                       dwgBuffer *hdlBuf, DRW_CadValue& value,
                       const TableDwgBounds& bounds,
                       TableCadValueStringLayout stringLayout){
    if (version > DRW::AC1018) {
        if (!readBoundedBitLong(*buf, bounds.bodyEndBit, value.m_formatFlags))
            return false;
    }

    if (!readBoundedBitLong(*buf, bounds.bodyEndBit, value.m_dataType)) {
        return false;
    }
    // The evidenced AC1018 candidate uses only double-valued custom entries
    // and inline TV-valued cell contents. Other variants can allocate from a
    // declared byte length before the ordinary parser checks remaining body
    // bits, and have no source-qualified interpretation in this observer.
    if (tableContentCandidateTrace && value.m_dataType!=2 && value.m_dataType!=4)
        return false;
    DRW_DBG("TABLE CadValue flags/type/payloadBit="); DRW_DBG(value.m_formatFlags);
    DRW_DBG("/"); DRW_DBG(value.m_dataType); DRW_DBG("/");
    DRW_DBG(currentDwgBit(buf)); DRW_DBG("\n");
    if (value.hasDwgPayload(version)) {
        const std::uint64_t payloadBodyStartBit = currentDwgBit(buf);
        const std::uint64_t payloadStringStartBit =
            strBuf ? currentDwgBit(strBuf) : 0;
        switch (value.m_dataType) {
        case 0:
        case 1: {
            std::int32_t intValue = 0;
            if (!readBoundedBitLong(*buf, bounds.bodyEndBit, intValue))
                return false;
            value.m_value.addInt(91, intValue);
            break;
        }
        case 2: {
            double doubleValue = 0.0;
            if (!readBoundedBitDouble(*buf, bounds.bodyEndBit, doubleValue))
                return false;
            value.m_value.addDouble(140, doubleValue);
            break;
        }
        case 4: {
            if (tableCadValueBodyStringProbe
                || stringLayout == TableCadValueStringLayout::
                    Ac1024ObservedBodyByteCount
                || stringLayout == TableCadValueStringLayout::
                    Ac1032ObservedBodyByteCount) {
                if (!readTableValueBytes(
                        buf, bounds.bodyEndBit, value.m_rawData,
                        "TABLE candidate string byte payload"))
                    return false;
                value.m_dataSize = static_cast<std::uint32_t>(
                    value.m_rawData.size());
                UTF8STRING text;
                if (!value.m_rawData.empty()) {
                    DRW_TextCodec codec;
                    codec.setVersion(version, false);
                    text = codec.toUtf8(std::string_view(
                        reinterpret_cast<const char*>(value.m_rawData.data()),
                        value.m_rawData.size()));
                    while (!text.empty() && text.back() == '\0')
                        text.pop_back();
                }
                value.m_value.addString(1, std::move(text));
                break;
            }
            if (version == DRW::AC1032
                && tableContentObjectHandleTraceActive)
                traceTableBodyStringCandidate(version, buf, strBuf, hdlBuf,
                                               bounds);
            // The traced R21 flags-4/6 producer profile stores a BL byte count
            // and UTF-16LE bytes in the body. Retain that opaque carrier; the
            // unqualified flag bit keeps its typed snapshot incomplete.
            if (version == DRW::AC1021
                && (value.m_formatFlags == 0x04 || value.m_formatFlags == 0x06)) {
                if (!readTableValueBytes(buf, bounds.bodyEndBit, value.m_rawData,
                                         "TABLE native string byte payload"))
                    return false;
                value.m_dataSize = static_cast<std::uint32_t>(value.m_rawData.size());
                if (value.m_rawData.empty() || (value.m_rawData.size() & 1u) != 0u) {
                    value.m_value.addBinary(310, value.m_rawData);
                } else {
                    UTF8STRING text;
                    if (!value.m_rawData.empty()) {
                        DRW_TextCodec codec;
                        codec.setVersion(version, false);
                        text = codec.toUtf8(std::string_view(
                            reinterpret_cast<const char*>(value.m_rawData.data()),
                            value.m_rawData.size()));
                        while (!text.empty() && text.back() == '\0')
                            text.pop_back();
                    }
                    value.m_value.addString(1, std::move(text));
                }
                break;
            }
            // ODA v5.4.1 §20.4.99 defines kString as a TV, not as a
            // length-prefixed binary value. R2007+ TV data lives in the
            // detached string stream; legacy TV data remains in the body.
            dwgBuffer *valueTextBuf = strBuf ? strBuf : buf;
            const std::uint64_t valueTextEndBit =
                tableTextEndBit(buf, valueTextBuf, bounds);
            UTF8STRING text = readTableText(
                version, valueTextBuf, valueTextEndBit);
            if (!valueTextBuf->isGood())
                return false;
            value.m_value.addString(1, text);
            break;
        }
        case 512:
            if (!readTableValueBytes(buf, bounds.bodyEndBit, value.m_rawData,
                                     "TABLE general value byte payload"))
                return false;
            value.m_dataSize = static_cast<std::uint32_t>(value.m_rawData.size());
            value.m_value.addBinary(310, value.m_rawData);
            break;
        case 8: {
            if (!readTableValueBytes(buf, bounds.bodyEndBit, value.m_rawData,
                                     "TABLE value date payload"))
                return false;
            value.m_dataSize = static_cast<std::uint32_t>(value.m_rawData.size());
            value.m_value.addBinary(310, value.m_rawData);
            break;
        }
        case 16:
            if (!readTableValuePoint(buf, bounds.bodyEndBit, value, 2))
                return false;
            break;
        case 32:
            if (!readTableValuePoint(buf, bounds.bodyEndBit, value, 3))
                return false;
            break;
        case 64:
            if (!readTableHandleWithRole(hdlBuf, bounds.handleEndBit,
                                         DRW::DwgSoftPointer,
                                         value.m_handle, "cad-value-object-id",
                                         buf, strBuf))
                return false;
            value.m_value.addInt(330, static_cast<std::uint32_t>(value.m_handle));
            break;
        case 128:
        case 256:
            DRW_DBG("unsupported TABLE CadValue buffer data type: "); DRW_DBG(value.m_dataType); DRW_DBG("\n");
            return false;
        default:
            DRW_DBG("unsupported TABLE CadValue data type: "); DRW_DBG(value.m_dataType); DRW_DBG("\n");
            return false;
        }
        if (tableContentObjectHandleTraceActive) {
            DRW_DBG("TABLE CadValue payload span type=");
            DRW_DBG(value.m_dataType); DRW_DBG(" bodyBit=");
            DRW_DBG(payloadBodyStartBit); DRW_DBG("..");
            DRW_DBG(currentDwgBit(buf)); DRW_DBG(" stringBit=");
            DRW_DBG(payloadStringStartBit); DRW_DBG("..");
            DRW_DBG(strBuf ? currentDwgBit(strBuf) : 0); DRW_DBG("\n");
        }
    }

    if (version > DRW::AC1018) {
        dwgBuffer *textBuf = strBuf ? strBuf : buf;
        if (!readBoundedBitLong(*buf, bounds.bodyEndBit, value.m_unitType))
            return false;
        if (tableContentObjectHandleTraceActive) {
            DRW_DBG("TABLE CadValue unit type="); DRW_DBG(value.m_unitType);
            DRW_DBG(" dataBit="); DRW_DBG(currentDwgBit(buf));
            DRW_DBG(" stringBit="); DRW_DBG(currentDwgBit(textBuf));
            DRW_DBG("\n");
        }
        // ODA §20.4.99 gives this scalar BL a fixed following TV/TV layout.
        // A traced R21 producer uses unit 0x20 (Percentage in Autodesk's
        // AcValue API). Preserve out-of-spec unit scalars without guessing
        // their semantics or dropping the rest of the bounded record.
        // parseTableCell withholds completeness; native writing still only
        // accepts the ODA-documented 0/1/2/4/8 domain.
        if (!hasDocumentedTableCadValueUnits(value)) {
            DRW_DBG("opaque TABLE CadValue unit type retained: ");
            DRW_DBG(value.m_unitType);
            DRW_DBG("\n");
        }
        const std::uint64_t textEndBit = tableTextEndBit(buf, textBuf, bounds);
        const std::uint64_t formatStringStartBit = currentDwgBit(textBuf);
        value.m_formatString = readTableText(version, textBuf, textEndBit);
        if (tableContentObjectHandleTraceActive) {
            DRW_DBG("TABLE CadValue format stringBit=");
            DRW_DBG(formatStringStartBit); DRW_DBG("..");
            DRW_DBG(currentDwgBit(textBuf)); DRW_DBG(" bodyBit=");
            DRW_DBG(currentDwgBit(buf)); DRW_DBG("\n");
        }
        const std::uint64_t valueStringStartBit = currentDwgBit(textBuf);
        value.m_valueString = readTableText(version, textBuf, textEndBit);
        if (tableContentObjectHandleTraceActive) {
            DRW_DBG("TABLE CadValue display stringBit=");
            DRW_DBG(valueStringStartBit); DRW_DBG("..");
            DRW_DBG(currentDwgBit(textBuf)); DRW_DBG(" bodyBit=");
            DRW_DBG(currentDwgBit(buf)); DRW_DBG("\n");
        }
        if (!hasDocumentedTableCadValueUnits(value)) {
            DRW_DBG("TABLE opaque-unit format/display=");
            DRW_DBG(value.m_formatString); DRW_DBG("/");
            DRW_DBG(value.m_valueString);
            if (value.m_value.type() == DRW_Variant::DOUBLE) {
                DRW_DBG(" double="); DRW_DBG(value.m_value.d_val());
            }
            DRW_DBG("\n");
        }
    }

    const bool good = buf->isGood() && (!strBuf || strBuf->isGood()) && (!hdlBuf || hdlBuf->isGood());
    if (!good) {
        DRW_DBG("TABLE CadValue stream failed, flags: "); DRW_DBG(value.m_formatFlags);
        DRW_DBG(" type: "); DRW_DBG(value.m_dataType);
        DRW_DBG(" unit: "); DRW_DBG(value.m_unitType);
        DRW_DBG(" bufGood: "); DRW_DBG(buf->isGood() ? 1 : 0);
        DRW_DBG(" strGood: "); DRW_DBG((!strBuf || strBuf->isGood()) ? 1 : 0);
        DRW_DBG(" hdlGood: "); DRW_DBG((!hdlBuf || hdlBuf->isGood()) ? 1 : 0);
        DRW_DBG(" bufPos: "); DRW_DBG(buf->getPosition());
        DRW_DBG(" strPos: "); if (strBuf) DRW_DBG(strBuf->getPosition()); else DRW_DBG(-1);
        DRW_DBG(" hdlPos: "); if (hdlBuf) DRW_DBG(hdlBuf->getPosition()); else DRW_DBG(-1);
        DRW_DBG("\n");
    }
    return good;
}
}

namespace {
bool parseR2007TableCell(DRW::Version version, bool autoCad2007Profile,
                         dwgBuffer *buf, dwgBuffer *strBuf,
                         dwgBuffer *hdlBuf, DRW_TableCell& cell,
                         bool& semanticComplete,
                         std::vector<DRW_DwgSubrecordRange> *ranges,
    const TableDwgBounds& bounds){
    const std::uint64_t startBit = currentDwgBit(buf);
    dwgBuffer *textBuf = strBuf ? strBuf : buf;
    std::uint16_t type = 0;
    std::uint8_t edgeFlags = 0;
    if (!readBoundedBitShort(*buf, bounds.bodyEndBit, type)
        || !readBoundedRawChar8(*buf, bounds.bodyEndBit, edgeFlags)
        || !readBoundedBit(*buf, bounds.bodyEndBit, cell.m_isMerged)
        || !readBoundedBit(*buf, bounds.bodyEndBit, cell.m_autoFit)
        || !readBoundedBitLong(*buf, bounds.bodyEndBit, cell.m_mergedWidth)
        || !readBoundedBitLong(*buf, bounds.bodyEndBit, cell.m_mergedHeight)
        || !readBoundedBitDouble(*buf, bounds.bodyEndBit, cell.m_rotation))
        return false;
    cell.m_type = type;
    cell.m_edgeFlags = edgeFlags;
    if (!readTableHandleWithRole(hdlBuf, bounds.handleEndBit,
                                 DRW::DwgHardPointer, cell.m_valueHandle,
                                 "cell-value-handle", buf, strBuf))
        return false;

    // R2008 changed table-cell encoding within AC1021, but the available
    // format references do not document the new cell types. Do not interpret
    // an unknown type using the R2007 text/block layout: preserve the
    // anonymous-block fallback and leave semantic content incomplete.
    if (version > DRW::AC1018 && cell.m_type != 1 && cell.m_type != 2) {
        DRW_DBG("Unsupported R2007 TABLE cell type: "); DRW_DBG(cell.m_type); DRW_DBG("\n");
        if (!appendDwgSubrecordRange(
                ranges, "r2007-table-cell", startBit, currentDwgBit(buf),
                version, cell.m_type, false))
            return false;
        return false;
    }

    if (cell.m_type == 1) {
        if (cell.m_valueHandle == 0 && version < DRW::AC1021) {
            DRW_TableCellContent content;
            content.m_type = 1;
            content.m_text = readTableText(
                version, textBuf, tableTextEndBit(buf, textBuf, bounds));
            content.m_value.m_dataType = 4;
            content.m_value.m_value.addString(1, content.m_text);
            cell.m_contents.push_back(content);
        }
    } else if (cell.m_type == 2) {
        cell.m_blockHandle = cell.m_valueHandle;
        if (!readBoundedBitDouble(*buf, bounds.bodyEndBit, cell.m_blockScale))
            return false;
        bool hasAttributes = false;
        if (!readBoundedBit(*buf, bounds.bodyEndBit, hasAttributes))
            return false;
        if (hasAttributes) {
            std::uint16_t numAttributes = 0;
            if (!readBoundedBitShort(*buf, bounds.bodyEndBit,
                                     numAttributes)
                || numAttributes > kMaxTableCellAttributes)
                return false;
            if (!DRW::reserve(cell.m_attributes, numAttributes))
                return false;
            for (std::uint16_t i = 0; i < numAttributes; ++i) {
                DRW_TableCellAttribute attribute;
                if (!readTableHandleWithRole(
                        hdlBuf, bounds.handleEndBit, DRW::DwgSoftPointer,
                        attribute.m_attdefHandle, "cell-attribute-attdef",
                        buf, strBuf))
                    return false;
                std::uint16_t attributeIndex = 0;
                if (!readBoundedBitShort(*buf, bounds.bodyEndBit,
                                         attributeIndex))
                    return false;
                attribute.m_index = attributeIndex;
                attribute.m_text = readTableText(
                    version, textBuf, tableTextEndBit(buf, textBuf, bounds));
                cell.m_attributes.push_back(attribute);
            }
        }

        DRW_TableCellContent content;
        content.m_type = 4;
        content.m_handle = cell.m_blockHandle;
        cell.m_contents.push_back(content);
    }

    bool hasOverrides = false;
    if (!readBoundedBit(*buf, bounds.bodyEndBit, hasOverrides))
        return false;
    if (hasOverrides
        && !parseR2007TableCellOverrides(version, autoCad2007Profile,
                                         buf, strBuf, hdlBuf, cell,
                                         semanticComplete, ranges, bounds))
        return false;

    if (version > DRW::AC1018) {
        if (!skipTableBitLong(*buf, bounds.bodyEndBit))
            return false;
        DRW_TableCellContent content;
        content.m_type = 1;
        if (!readTableCadValue(version, buf, strBuf, hdlBuf, content.m_value,
                               bounds))
            return false;
        if (content.m_value.m_dataType == 0) {
            // ODA §20.4.99 names type 0 kUnknown. Its BL framing is known,
            // but the decoded integer-shaped payload is not known semantics.
            semanticComplete = false;
        }
        if (content.m_value.m_value.type() == DRW_Variant::STRING)
            content.m_text = content.m_value.m_value.c_str();
        else if (!content.m_value.m_valueString.empty())
            content.m_text = content.m_value.m_valueString;
        cell.m_contents.push_back(content);
    }

    return buf->isGood() && (!strBuf || strBuf->isGood()) && (!hdlBuf || hdlBuf->isGood());
}
}

namespace {
bool skipTableContentFormat(DRW::Version version, dwgBuffer *buf,
                            dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                            std::vector<DRW_DwgSubrecordRange> *ranges,
                            const TableDwgBounds& bounds){
    const std::uint64_t startBit = currentDwgBit(buf);
    dwgBuffer *textBuf = strBuf ? strBuf : buf;
    if (!skipTableBitLong(*buf, bounds.bodyEndBit) // property override flags
        || !skipTableBitLong(*buf, bounds.bodyEndBit) // property flags
        || !skipTableBitLong(*buf, bounds.bodyEndBit) // value data type
        || !skipTableBitLong(*buf, bounds.bodyEndBit)) { // value unit type
        return false;
    }
    readTableText(version, textBuf, tableTextEndBit(buf, textBuf, bounds));
    if (!textBuf->isGood())
        return false;
    if (!skipTableBitDouble(*buf, bounds.bodyEndBit) // rotation
        || !skipTableBitDouble(*buf, bounds.bodyEndBit) // block scale
        || !skipTableBitLong(*buf, bounds.bodyEndBit)) // alignment
        return false;
    std::int32_t rgb = -1;
    UTF8STRING name;
    UTF8STRING book;
    std::uint32_t color = 0;
    std::uint32_t textStyleHandle = 0;
    if (!readBoundedCmColor(*buf, strBuf, bounds.bodyEndBit, version,
                            color, &rgb, nullptr, &name, &book,
                            bounds.stringEndBit)
        // ODA v5.4.1 §20.4.101.3 defines group 340 as a hard pointer.
        || (hdlBuf != nullptr
            && !readTableHandleWithRole(
                hdlBuf, bounds.handleEndBit, DRW::DwgHardPointer,
                textStyleHandle, "content-format-text-style", buf, strBuf))
        || !skipTableBitDouble(*buf, bounds.bodyEndBit)) // text height
        return false;
    const bool good = buf->isGood() && (!strBuf || strBuf->isGood()) && (!hdlBuf || hdlBuf->isGood());
    if (!appendDwgSubrecordRange(
            ranges, "table-content-format", startBit, currentDwgBit(buf),
            version, 1, good))
        return false;
    return good;
}
}

namespace {
bool skipTableCellStyle(DRW::Version version, dwgBuffer *buf,
                        dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                        std::int32_t& styleType,
                        bool& semanticComplete,
                        std::vector<DRW_DwgSubrecordRange> *ranges,
                        const TableDwgBounds& bounds){
    const std::uint64_t startBit = currentDwgBit(buf);
    if (!readBoundedBitLong(*buf, bounds.bodyEndBit, styleType))
        return false;
    // ODA §20.4.101.4 defines kinds 1..5, including no-data styles. Keep an
    // unknown marker readable and retained without claiming typed semantics.
    if (styleType < 1 || styleType > 5)
        semanticComplete = false;
    std::uint16_t dataFlags = 0;
    if (!readBoundedBitShort(*buf, bounds.bodyEndBit, dataFlags))
        return false;
    if (dataFlags > 1u)
        return false;
    const bool hasData = dataFlags != 0;
    DRW_DBG("TABLE style kind/data/dataBit="); DRW_DBG(styleType);
    DRW_DBG("/"); DRW_DBG(dataFlags); DRW_DBG("/");
    DRW_DBG(currentDwgBit(buf)); DRW_DBG("\n");
    if (!hasData) {
        const bool good = buf->isGood();
        if (!appendDwgSubrecordRange(
                ranges, "table-cell-style", startBit, currentDwgBit(buf),
                version, 0, good))
            return false;
        return good;
    }

    // The parser consumes cell-style and content-format properties for
    // alignment, but the typed TABLECONTENT model does not retain the style
    // payload or its CMC colors. Do not expose such a partial snapshot as
    // eligible for complete typed output.
    semanticComplete = false;

    if (!skipTableBitLong(*buf, bounds.bodyEndBit) // property override flags
        || !skipTableBitLong(*buf, bounds.bodyEndBit)) // merge flags
        return false;
    std::int32_t rgb = -1;
    UTF8STRING name;
    UTF8STRING book;
    std::uint32_t color = 0;
    if (!readBoundedCmColor(*buf, strBuf, bounds.bodyEndBit, version,
                            color, &rgb, nullptr, &name, &book,
                            bounds.stringEndBit)
        || !skipTableBitLong(*buf, bounds.bodyEndBit)) // content layout
        return false;
    if (!skipTableContentFormat(version, buf, strBuf, hdlBuf, ranges,
                                bounds))
        return false;

    std::uint16_t marginFlags = 0;
    if (!readBoundedBitShort(*buf, bounds.bodyEndBit, marginFlags))
        return false;
    DRW_DBG("TABLE style margin flags/dataBit="); DRW_DBG(marginFlags);
    DRW_DBG("/"); DRW_DBG(currentDwgBit(buf)); DRW_DBG("\n");
    if (marginFlags != 0) {
        for (int i = 0; i < 6; ++i)
            if (!skipTableBitDouble(*buf, bounds.bodyEndBit))
                return false;
    }

    std::uint32_t borders = 0;
    if (!readTableBodyCount(version, buf, bounds.bodyEndBit, 6, 2,
                            borders)) {
        DRW_DBG("TABLE cell style border count out of range: "); DRW_DBG(borders); DRW_DBG("\n");
        return false;
    }
    DRW_DBG("TABLE style border count/dataBit="); DRW_DBG(borders);
    DRW_DBG("/"); DRW_DBG(currentDwgBit(buf)); DRW_DBG("\n");
    for (std::uint32_t i = 0; i < borders; ++i) {
        std::int32_t edgeFlags = 0;
        if (!readBoundedBitLong(*buf, bounds.bodyEndBit, edgeFlags))
            return false;
        if (edgeFlags == 0)
            continue;
        std::int32_t borderOverrides = 0;
        if (!readBoundedBitLong(*buf, bounds.bodyEndBit, borderOverrides)
            || borderOverrides < 0
            || (static_cast<std::uint32_t>(borderOverrides) & ~0x3Fu) != 0u)
            return false;
        // The selected ODA AC1018 down-save stores every border property
        // after a nonzero edge flag. The ordinary decoder selects the
        // stored properties by the override mask.
        const std::uint32_t storedProperties =
            tableContentCandidateTrace && version == DRW::AC1018
                ? 0x3Fu : static_cast<std::uint32_t>(borderOverrides);
        if ((storedProperties & 0x01u) != 0u
            && !skipTableBitLong(*buf, bounds.bodyEndBit)) // border type
            return false;
        std::uint32_t lineTypeHandle = 0;
        if ((storedProperties & 0x08u) != 0u
            && !readBoundedCmColor(*buf, strBuf, bounds.bodyEndBit, version,
                                   color, &rgb, nullptr, &name, &book,
                                   bounds.stringEndBit))
            return false;
        if ((storedProperties & 0x02u) != 0u
            && !skipTableBitLong(*buf, bounds.bodyEndBit)) // lineweight
            return false;
        if ((storedProperties & 0x04u) != 0u
            && (hdlBuf == nullptr
                // ODA v5.4.1 §20.4.101.4 defines group 340 as a hard pointer.
                || !readTableHandleWithRole(
                    hdlBuf, bounds.handleEndBit, DRW::DwgHardPointer,
                    lineTypeHandle, "cell-style-linetype", buf, strBuf)))
            return false;
        if ((storedProperties & 0x10u) != 0u
            && !skipTableBitLong(*buf, bounds.bodyEndBit)) // invisibility
            return false;
        if ((storedProperties & 0x20u) != 0u
            && !skipTableBitDouble(*buf, bounds.bodyEndBit)) // double spacing
            return false;
    }

    const bool good = buf->isGood() && (!strBuf || strBuf->isGood()) && (!hdlBuf || hdlBuf->isGood());
    if (!appendDwgSubrecordRange(
            ranges, "table-cell-style", startBit, currentDwgBit(buf),
            version, borders, good))
        return false;
    return good;
}
}

namespace {
bool isValidTableCellStyleId(DRW::Version version, std::int32_t styleId){
    if (styleId == 0 || (styleId >= 1 && styleId <= 3)
        || styleId >= 101)
        return true;
    // ODA v5.4.1 §§20.4.101.2, 20.4.101.4, and 20.4.102 introduce
    // built-in style ID 4 only for the R24 (AC1024) TABLESTYLE profile.
    return version >= DRW::AC1024 && styleId == 4;
}
}

namespace {
bool parseTableCell(DRW::Version version, dwgBuffer *buf, dwgBuffer *strBuf,
                    dwgBuffer *hdlBuf, DRW_TableCell& cell,
                    bool& semanticComplete,
                    std::vector<DRW_DwgSubrecordRange> *ranges,
                    const TableDwgBounds& bounds,
                    TableCadValueStringLayout stringLayout){
    dwgBuffer *textBuf = strBuf ? strBuf : buf;
    if (!readBoundedBitLong(*buf, bounds.bodyEndBit, cell.m_flags))
        return false;
    if ((static_cast<std::uint32_t>(cell.m_flags) & ~0x0000007Fu) != 0u) {
        // ODA v5.4.1 §20.4.97 documents cell-state bits 0x01 through 0x40.
        // Retain unknown bits verbatim, but don't advertise the typed cell as
        // semantically complete while their meaning is not represented here.
        DRW_DBG("Unknown TABLE cell-state flags: ");
        DRW_DBGH(cell.m_flags); DRW_DBG("\n");
        semanticComplete = false;
    }
    cell.m_toolTip = readTableText(
        version, textBuf, tableTextEndBit(buf, textBuf, bounds));
    if (!textBuf->isGood()) {
        DRW_DBG("TABLE cell tooltip string read failed\n");
        return false;
    }
    std::int32_t customData = 0;
    if (!readBoundedBitLong(*buf, bounds.bodyEndBit, customData))
        return false;

    std::uint32_t customItems = 0;
    if (!readTableBodyCount(version, buf, bounds.bodyEndBit, kMaxTableItems, 2,
                            customItems)) {
        DRW_DBG("TABLE cell custom item count out of range: "); DRW_DBG(customItems); DRW_DBG("\n");
        return false;
    }
    if (customData != 0 || customItems != 0)
        semanticComplete = false;
    for (std::uint32_t i = 0; i < customItems; ++i) {
        if (!skipTableCustomData(version, buf, strBuf, hdlBuf, bounds,
                                 stringLayout)) {
            DRW_DBG("TABLE cell custom data parse incomplete\n");
            return false;
        }
    }

    std::int32_t hasLinkedData = 0;
    DRW_DBG("TABLE cell flags/tooltipBytes/custom/items/linkFlagStart=");
    DRW_DBG(cell.m_flags); DRW_DBG("/"); DRW_DBG(cell.m_toolTip.size());
    DRW_DBG("/"); DRW_DBG(customData); DRW_DBG("/"); DRW_DBG(customItems);
    DRW_DBG("/"); DRW_DBG(currentDwgBit(buf)); DRW_DBG("\n");
    if (!readBoundedBitLong(*buf, bounds.bodyEndBit, hasLinkedData))
        return false;
    if (hasLinkedData != 0 && hasLinkedData != 1) {
        DRW_DBG("TABLE cell linked-data flag is not Boolean: ");
        DRW_DBG(hasLinkedData); DRW_DBG("\n");
        return false;
    }
    if (hasLinkedData != 0) {
        cell.m_hasLinkedData = true;
        if (!readTableHandleWithRole(hdlBuf, bounds.handleEndBit,
                                     DRW::DwgHardPointer,
                                     cell.m_dataLinkHandle,
                                     "cell-linked-data", buf, strBuf))
            return false;
        if (!readBoundedBitLong(*buf, bounds.bodyEndBit,
                                cell.m_linkedDataRowCount)
            || !readBoundedBitLong(*buf, bounds.bodyEndBit,
                                   cell.m_linkedDataColumnCount)
            || !readBoundedBitLong(*buf, bounds.bodyEndBit,
                                   cell.m_linkedDataUnknown))
            return false;
        // The typed snapshot retains the link metadata, but the DataLink
        // object/owner route is not yet closed by the DXF adapter/writer.
        DRW_DBG("TABLE cell linked data retained; graph output remains incomplete\n");
        semanticComplete = false;
    }

    std::uint32_t contentCount = 0;
    if (!readTableBodyCount(version, buf, bounds.bodyEndBit, kMaxTableItems, 2,
                            contentCount)) {
        DRW_DBG("TABLE cell content count out of range: "); DRW_DBG(contentCount); DRW_DBG("\n");
        return false;
    }
    if (!DRW::reserve(cell.m_contents, static_cast<int>(contentCount)))
        return false;
    if (tableContentObjectHandleTraceActive) {
        DRW_DBG("TABLECONTENT cell content count="); DRW_DBG(contentCount);
        DRW_DBG(" dataBit="); DRW_DBG(currentDwgBit(buf));
        DRW_DBG(" stringBit="); DRW_DBG(strBuf ? currentDwgBit(strBuf) : 0);
        DRW_DBG(" handleBit="); DRW_DBG(hdlBuf ? currentDwgBit(hdlBuf) : 0);
        DRW_DBG("\n");
    }
    for (std::uint32_t i = 0; i < contentCount; ++i) {
        DRW_TableCellContent content;
        if (!readBoundedBitLong(*buf, bounds.bodyEndBit, content.m_type))
            return false;
        if (tableContentObjectHandleTraceActive) {
            DRW_DBG("TABLECONTENT cell content type=");
            DRW_DBG(content.m_type); DRW_DBG(" dataBit=");
            DRW_DBG(currentDwgBit(buf)); DRW_DBG(" stringBit=");
            DRW_DBG(strBuf ? currentDwgBit(strBuf) : 0);
            DRW_DBG(" handleBit=");
            DRW_DBG(hdlBuf ? currentDwgBit(hdlBuf) : 0); DRW_DBG("\n");
        }
        if (content.m_type == 1) {
            if (!readTableCadValue(version, buf, strBuf, hdlBuf,
                                   content.m_value, bounds, stringLayout)) {
                DRW_DBG("TABLE cell value parse incomplete\n");
                return false;
            }
            const int valueType = content.m_value.m_dataType;
            const bool knownValueType = valueType == 1 || valueType == 2
                || valueType == 4 || valueType == 8 || valueType == 16
                || valueType == 32 || valueType == 64 || valueType == 512;
            if (!knownValueType || !hasDocumentedTableCadValueUnits(content.m_value)
                || (valueType == 4 && content.m_value.hasDwgPayload(version)
                    && (!content.m_value.m_rawData.empty()
                        || content.m_value.m_value.type() != DRW_Variant::STRING))
                || (content.m_value.m_formatFlags & ~0x03) != 0) {
                // Preserve the documented BL boundary without claiming that
                // an explicitly unknown CadValue has typed semantics.
                semanticComplete = false;
            }
            if (content.m_value.m_value.type() == DRW_Variant::STRING)
                content.m_text = content.m_value.m_value.c_str();
            else if (!content.m_value.m_valueString.empty())
                content.m_text = content.m_value.m_valueString;
        } else if (content.m_type == 2 || content.m_type == 4) {
            // ODA §20.4.97 defines both AcDbField and block-record content
            // handles as hard pointers. Keep malformed reference roles from
            // being published as a semantically complete typed cell.
            if (!readTableHandleWithRole(hdlBuf, bounds.handleEndBit,
                                         DRW::DwgHardPointer,
                                         content.m_handle,
                                         "cell-content-reference", buf,
                                         strBuf))
                return false;
        } else if (content.m_type == 0) {
            // ODA §20.4.97 names zero as Unknown and defines no value payload
            // for it. Preserve that explicit state, but do not report the
            // containing table as a complete semantic projection.
            semanticComplete = false;
        } else {
            // Content types are an enum (Unknown, Value, Field, Block), not
            // an extensible bit mask. Their payload shape is not known here.
            DRW_DBG("Unknown TABLE cell-content type: ");
            DRW_DBG(content.m_type); DRW_DBG("\n");
            return false;
        }

        std::uint32_t numAttrs = 0;
        if (!readTableBodyCount(version, buf, bounds.bodyEndBit,
                                kMaxTableCellAttributes, 2,
                                numAttrs)) {
            DRW_DBG("TABLE cell attribute count out of range: "); DRW_DBG(numAttrs); DRW_DBG("\n");
            return false;
        }
        if (tableContentObjectHandleTraceActive) {
            DRW_DBG("TABLECONTENT cell attribute count=");
            DRW_DBG(numAttrs); DRW_DBG(" dataBit=");
            DRW_DBG(currentDwgBit(buf)); DRW_DBG(" stringBit=");
            DRW_DBG(strBuf ? currentDwgBit(strBuf) : 0);
            DRW_DBG(" handleBit=");
            DRW_DBG(hdlBuf ? currentDwgBit(hdlBuf) : 0); DRW_DBG("\n");
        }
        if (numAttrs != 0) {
            if (cell.m_attributes.size() > kMaxTableCellAttributes
                || numAttrs
                    > kMaxTableCellAttributes - cell.m_attributes.size()) {
                DRW_DBG("TABLE cell attribute total exceeds limit: ");
                DRW_DBG(numAttrs); DRW_DBG("\n");
                return false;
            }
            const std::size_t attributeTotal = cell.m_attributes.size()
                + static_cast<std::size_t>(numAttrs);
            if (!DRW::reserve(cell.m_attributes,
                              static_cast<int>(attributeTotal)))
                return false;
            DRW_DBG("TABLE cell attributes retained; count/bodyBit/stringBit/handleBit=");
            DRW_DBG(numAttrs); DRW_DBG("/"); DRW_DBG(currentDwgBit(buf));
            DRW_DBG("/"); DRW_DBG(textBuf ? currentDwgBit(textBuf) : 0);
            DRW_DBG("/"); DRW_DBG(hdlBuf ? currentDwgBit(hdlBuf) : 0);
            DRW_DBG("; semantic writer profile remains incomplete\n");
            semanticComplete = false;
        }
        for (std::uint32_t attr = 0; attr < numAttrs; ++attr) {
            DRW_TableCellAttribute attribute;
            if (!readTableHandleWithRole(hdlBuf, bounds.handleEndBit,
                                         DRW::DwgSoftPointer,
                                         attribute.m_attdefHandle,
                                         "cell-attribute-attdef", buf,
                                         strBuf)) {
                dwgHandle observedHandle;
                bool observed = false;
                if (hdlBuf != nullptr) {
                    dwgBuffer probe = hdlBuf->forkIndependent();
                    observed = readBoundedDwgHandle(
                        probe, bounds.handleEndBit, 0, false, observedHandle);
                }
                DRW_DBG("TABLE cell attribute handle role failed at dataBit=");
                DRW_DBG(currentDwgBit(buf)); DRW_DBG(" handleBit=");
                DRW_DBG(hdlBuf == nullptr ? 0 : currentDwgBit(hdlBuf));
                DRW_DBG(" observed="); DRW_DBG(observed);
                if (observed) {
                    DRW_DBG(" code="); DRW_DBG(observedHandle.code);
                    DRW_DBG(" ref="); DRW_DBGH(observedHandle.ref);
                    DRW_DBG(" expected="); DRW_DBG(DRW::DwgSoftPointer);
                }
                DRW_DBG("\n");
                return false;
            }
            attribute.m_text = readTableText(
                version, textBuf, tableTextEndBit(buf, textBuf, bounds));
            std::int32_t attributeIndex = 0;
            if (!textBuf->isGood()) {
                DRW_DBG("TABLE cell attribute text failed at stringBit=");
                DRW_DBG(currentDwgBit(textBuf)); DRW_DBG("\n");
                return false;
            }
            if (!readBoundedBitLong(*buf, bounds.bodyEndBit,
                                    attributeIndex)) {
                DRW_DBG("TABLE cell attribute index failed at dataBit=");
                DRW_DBG(currentDwgBit(buf)); DRW_DBG("\n");
                return false;
            }
            attribute.m_index = attributeIndex;
            attribute.m_contentIndex = i;
            cell.m_attributes.push_back(attribute);
        }

        std::uint16_t contentFormatFlag = 0;
        if (!readBoundedBitShort(*buf, bounds.bodyEndBit, contentFormatFlag))
            return false;
        const bool hasContentFormat = contentFormatFlag != 0;
        if (hasContentFormat
            && !skipTableContentFormat(version, buf, strBuf, hdlBuf, ranges,
                                       bounds)) {
            DRW_DBG("TABLE cell content format parse incomplete\n");
            return false;
        }
        if (hasContentFormat)
            semanticComplete = false;
        cell.m_contents.push_back(content);
    }

    if (!skipTableCellStyle(version, buf, strBuf, hdlBuf,
                            cell.m_overrideStyleType, semanticComplete,
                            ranges, bounds)) {
        DRW_DBG("TABLE cell style override parse incomplete\n");
        return false;
    }

    if (!readBoundedBitLong(*buf, bounds.bodyEndBit, cell.m_styleId))
        return false;
    if (!isValidTableCellStyleId(version, cell.m_styleId)) {
        if (version >= DRW::AC1024)
            return false;
        semanticComplete = false;
    }
    const std::uint64_t geometryStartBit = currentDwgBit(buf);
    std::int32_t hasGeometry = 0;
    if (!readBoundedBitLong(*buf, bounds.bodyEndBit, hasGeometry))
        return false;
    if (hasGeometry != 0) {
        // The unknown marker and handle role are not retained by this model.
        // Keep the bounded read, but prevent a typed writer from dropping them.
        semanticComplete = false;
        std::int32_t geometryFlags = 0;
        if (!skipTableBitLong(*buf, bounds.bodyEndBit) // unknown AC1027+ geometry marker
            || !readBoundedBitDouble(*buf, bounds.bodyEndBit, cell.m_width)
            || !readBoundedBitDouble(*buf, bounds.bodyEndBit, cell.m_height)
            || !readBoundedBitLong(*buf, bounds.bodyEndBit, geometryFlags))
            return false;
        cell.m_geometryFlags = geometryFlags;
        cell.m_geometryHandle = readTableHandle(
            hdlBuf, bounds.handleEndBit, "cell-geometry", buf, strBuf);
        if (cell.m_geometryFlags != 0) {
            std::int32_t geometryRecordFlags = 0;
            if (!readBounded3BitDouble(*buf, bounds.bodyEndBit,
                                       cell.m_geometryTopLeft)
                || !readBounded3BitDouble(*buf, bounds.bodyEndBit,
                                          cell.m_geometryCenter)
                || !readBoundedBitDouble(*buf, bounds.bodyEndBit,
                                         cell.m_contentWidth)
                || !readBoundedBitDouble(*buf, bounds.bodyEndBit,
                                         cell.m_contentHeight)
                || !readBoundedBitDouble(*buf, bounds.bodyEndBit,
                                         cell.m_geometryWidth)
                || !readBoundedBitDouble(*buf, bounds.bodyEndBit,
                                         cell.m_geometryHeight)
                || !readBoundedBitLong(*buf, bounds.bodyEndBit,
                                       geometryRecordFlags))
                return false;
            cell.m_geometryRecordFlags = geometryRecordFlags;
        }
        const bool geometryGood = buf->isGood()
            && (!hdlBuf || hdlBuf->isGood());
        if (!appendDwgSubrecordRange(
                ranges, "table-cell-geometry-tail", geometryStartBit,
                currentDwgBit(buf), version, cell.m_geometryFlags,
                geometryGood))
            return false;
    }

    const bool good = buf->isGood() && (!strBuf || strBuf->isGood()) && (!hdlBuf || hdlBuf->isGood());
    if (!good)
        DRW_DBG("TABLE cell stream ended unexpectedly\n");
    return good;
}
}

namespace {
bool tableStreamHasOnlyZeroPadding(const dwgBuffer& stream,
                                   std::uint64_t endBit,
                                   std::uint64_t maxPaddingBits){
    dwgBuffer tail = stream.forkIndependent();
    const std::uint64_t startBit = currentDwgBit(&tail);
    if (!tail.isGood() || startBit > endBit
        || endBit - startBit > maxPaddingBits)
        return false;
    while (currentDwgBit(&tail) < endBit) {
        const std::uint64_t bitPosition = currentDwgBit(&tail);
        if (tail.getBit() != 0u) {
            DRW_DBG("TABLE stream tail has a nonzero bit at ");
            DRW_DBG(bitPosition); DRW_DBG(" of "); DRW_DBG(endBit);
            DRW_DBG("\n");
            return false;
        }
    }
    return tail.isGood() && currentDwgBit(&tail) == endBit;
}
}

namespace {
bool tableStreamHasBoundedOpaqueTail(const dwgBuffer& stream,
                                     std::uint64_t endBit,
                                     std::uint64_t maxTailBits){
    const std::uint64_t startBit = currentDwgBit(&stream);
    return stream.isGood() && startBit <= endBit
        && endBit - startBit <= maxTailBits;
}
}

namespace {
bool tableHasWellFormedObservedBodyString(
        const DRW_TableContent& content){
    bool foundString = false;
    for (const DRW_TableRow& row : content.m_rows) {
        for (const DRW_TableCell& cell : row.m_cells) {
            for (const DRW_TableCellContent& cellContent : cell.m_contents) {
                const DRW_CadValue& value = cellContent.m_value;
                DRW_DBG("AC1024 TABLE candidate cell-content type/data=" );
                DRW_DBG(cellContent.m_type); DRW_DBG("/");
                DRW_DBG(value.m_dataType); DRW_DBG(" raw bytes=");
                DRW_DBG(value.m_rawData.size()); DRW_DBG("\n");
                if (cellContent.m_type != 1 || value.m_dataType != 4)
                    continue;
                const std::vector<std::uint8_t>& bytes = value.m_rawData;
                if (bytes.size() < 4u || (bytes.size() & 1u) != 0u
                    || bytes[bytes.size() - 2u] != 0u
                    || bytes.back() != 0u)
                    return false;

                bool hasText = false;
                for (std::size_t i = 0u; i + 2u < bytes.size(); i += 2u) {
                    const std::uint16_t unit = static_cast<std::uint16_t>(
                        bytes[i] | (static_cast<std::uint16_t>(bytes[i + 1u])
                                   << 8u));
                    if (unit == 0u)
                        return false;
                    if (unit >= 0xD800u && unit <= 0xDBFFu) {
                        if (i + 5u >= bytes.size())
                            return false;
                        const std::uint16_t low = static_cast<std::uint16_t>(
                            bytes[i + 2u]
                            | (static_cast<std::uint16_t>(bytes[i + 3u])
                               << 8u));
                        if (low < 0xDC00u || low > 0xDFFFu)
                            return false;
                        i += 2u;
                    } else if (unit >= 0xDC00u && unit <= 0xDFFFu) {
                        return false;
                    }
                    hasText = true;
                }
                if (!hasText)
                    return false;
                foundString = true;
            }
        }
    }
    return foundString;
}
}

namespace {
bool parseObservedAc1024TableContentForRawRetention(
        DRW::Version version, dwgBuffer *buf, dwgBuffer *strBuf,
        dwgBuffer *hdlBuf, const TableDwgBounds& bounds,
        dwgBuffer& parsedBody, dwgBuffer& parsedStrings,
        dwgBuffer& parsedHandles){
    if (version != DRW::AC1024 || buf == nullptr || strBuf == nullptr
        || hdlBuf == nullptr)
        return false;

    dwgBuffer candidateBody = buf->forkIndependent();
    dwgBuffer candidateStrings = strBuf->forkIndependent();
    dwgBuffer candidateHandles = hdlBuf->forkIndependent();
    DRW_TableContent candidateContent;
    bool candidateSemanticComplete = false;
    const bool candidateParsed = parseTableContent(
        version, &candidateBody, &candidateStrings, &candidateHandles,
        candidateContent, candidateSemanticComplete, bounds,
        TableCadValueStringLayout::Ac1024ObservedBodyByteCount);
    const bool candidateBounded = candidateParsed && candidateBody.isGood()
        && candidateStrings.isGood() && candidateHandles.isGood()
        && currentDwgBit(&candidateBody) <= bounds.bodyEndBit
        && currentDwgBit(&candidateStrings) <= bounds.stringEndBit
        && currentDwgBit(&candidateHandles) <= bounds.handleEndBit
        && !candidateContent.m_columns.empty()
        && !candidateContent.m_rows.empty()
        && tableHasWellFormedObservedBodyString(candidateContent);
    DRW_DBG("AC1024 TABLE body-string candidate parsed/bounded/dims=" );
    DRW_DBG(candidateParsed ? 1 : 0); DRW_DBG("/");
    DRW_DBG(candidateBounded ? 1 : 0); DRW_DBG("/");
    DRW_DBG(candidateContent.m_columns.size()); DRW_DBG("/");
    DRW_DBG(candidateContent.m_rows.size()); DRW_DBG("\n");
    if (!candidateBounded) {
        DRW_DBG("AC1024 TABLE body-string candidate content rejected at body/string/handle bits ");
        DRW_DBG(currentDwgBit(&candidateBody)); DRW_DBG("/");
        DRW_DBG(currentDwgBit(&candidateStrings)); DRW_DBG("/");
        DRW_DBG(currentDwgBit(&candidateHandles)); DRW_DBG("\n");
        return false;
    }
    // The detached string stream may end with up to seven footer padding bits
    // plus up to seven bits used to align its byte payload.
    const bool stringTailValid = tableStreamHasOnlyZeroPadding(
        candidateStrings, bounds.stringEndBit, 14u);
    // The source-bound AC1024 samples leave up to seven opaque handle-stream
    // bits after the final TABLECONTENT handle. Keep them untyped inside the
    // retained source frame; do not call them padding or publish semantics.
    const bool handleTailValid = tableStreamHasBoundedOpaqueTail(
        candidateHandles, bounds.handleEndBit, 7u);
    if (!stringTailValid || !handleTailValid) {
        DRW_DBG("AC1024 TABLE body-string candidate stream tails valid/string/handle ");
        DRW_DBG(stringTailValid ? 1 : 0); DRW_DBG("/");
        DRW_DBG(handleTailValid ? 1 : 0); DRW_DBG(" positions=");
        DRW_DBG(currentDwgBit(&candidateStrings)); DRW_DBG("..");
        DRW_DBG(bounds.stringEndBit); DRW_DBG("/");
        DRW_DBG(currentDwgBit(&candidateHandles)); DRW_DBG("..");
        DRW_DBG(bounds.handleEndBit); DRW_DBG("\n");
        return false;
    }

    dwgBuffer postamble = candidateBody.forkIndependent();
    if (!tableHasBoundedNoBreakR2010Postamble(postamble,
                                              bounds.bodyEndBit)) {
        DRW_DBG("AC1024 TABLE body-string candidate rejected by its R2010 postamble\n");
        return false;
    }

    // ODA v5.4.1 §20.4.99 defines kString as TV. This observed candidate
    // conflicts with that layout, so use its cursors only to establish a
    // bounded no-break frame. Do not publish its cell values as typed data.
    parsedBody = candidateBody;
    parsedStrings = candidateStrings;
    parsedHandles = candidateHandles;
    return true;
}
}

namespace {
bool readLegacyTableGrid(dwgBuffer& body, dwgBuffer& handles,
                         std::uint64_t bodyEnd, std::uint64_t handleEnd,
                         DRW::Version version, std::uint32_t owner,
                         LegacyTableGrid& result){
    LegacyTableGrid staged;
    if (!readBoundedBitShort(body, bodyEnd, staged.valueFlag)
        || !readBoundedBitCoord(body, bodyEnd, staged.horizontalDirection)
        || !readBoundedBitLong(body, bodyEnd, staged.columnCount)
        || !readBoundedBitLong(body, bodyEnd, staged.rowCount)
        || staged.columnCount < 0 || staged.rowCount < 0)
        return false;
    const auto columns = static_cast<std::uint32_t>(staged.columnCount);
    const auto rows = static_cast<std::uint32_t>(staged.rowCount);
    if (columns > kMaxTableColumns || rows > kMaxTableRows
        || (columns != 0 && rows > kMaxTableCells / columns)
        || (version < DRW::AC1015
            && (columns == 0u || rows == 0u
                || !validLegacyTableValueFlag(staged.valueFlag)))
        || currentDwgBit(&body) > bodyEnd
        || static_cast<std::uint64_t>(columns) + rows
            > (bodyEnd - currentDwgBit(&body)) / 2u)
        return false;
    dwgHandle style;
    const std::uint32_t handleBase = version < DRW::AC1015 ? owner : 0u;
    if (!readBoundedDwgHandleWithRole(
            handles, handleEnd, handleBase,
            DwgHandleReferenceRole::HardPointer, style))
        return false;
    if (!DRW::reserve(staged.content.m_columns, staged.columnCount)
        || !DRW::reserve(staged.content.m_rows, staged.rowCount))
        return false;
    for (std::uint32_t i = 0; i < columns; ++i) {
        DRW_TableColumn column;
        if (!readBoundedBitDouble(body, bodyEnd, column.m_width)) return false;
        staged.content.m_columns.push_back(std::move(column));
    }
    for (std::uint32_t i = 0; i < rows; ++i) {
        DRW_TableRow row;
        if (!readBoundedBitDouble(body, bodyEnd, row.m_height)
            || !DRW::reserve(row.m_cells, staged.columnCount)
            || !DRW::resize(row.m_cells, staged.columnCount)) return false;
        staged.content.m_rows.push_back(std::move(row));
    }
    staged.content.m_tableStyleHandle = style.ref;
    result = std::move(staged);
    return true;
}
}

#endif // DRW_ENTITIES_TABLE_DETAIL_A_H
