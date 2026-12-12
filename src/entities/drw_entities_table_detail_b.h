#ifndef DRW_ENTITIES_TABLE_DETAIL_B_H
#define DRW_ENTITIES_TABLE_DETAIL_B_H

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
bool validAc1018TableCellMergeLayout(
        const std::vector<DRW_TableRow>& rows,
        bool allowExplicitAnchorSpans) noexcept{
    if (rows.empty() || rows.size() > kMaxTableRows)
        return false;
    const std::size_t columns = rows.front().m_cells.size();
    if (columns == 0u || columns > kMaxTableColumns
        || rows.size() > kMaxTableCells / columns)
        return false;
    for (const DRW_TableRow& row : rows)
        if (row.m_cells.size() != columns)
            return false;

    try {
        std::vector<std::uint8_t> roles(rows.size() * columns, 0u);
        bool hasLegacyAnchor = false;
        bool hasExplicitAnchor = false;
        for (const DRW_TableRow& row : rows) {
            for (const DRW_TableCell& cell : row.m_cells) {
                const bool hasSpan = cell.m_mergedWidth > 1
                    || cell.m_mergedHeight > 1;
                hasLegacyAnchor = hasLegacyAnchor
                    || (!cell.m_isMerged && hasSpan);
                hasExplicitAnchor = hasExplicitAnchor
                    || (cell.m_isMerged && hasSpan);
            }
        }
        if (hasLegacyAnchor && hasExplicitAnchor)
            return false;
        if (hasExplicitAnchor && !allowExplicitAnchorSpans)
            return false;
        const bool explicitAnchorProfile = hasExplicitAnchor;
        for (std::size_t row = 0u; row < rows.size(); ++row) {
            for (std::size_t column = 0u; column < columns; ++column) {
                const DRW_TableCell& cell = rows[row].m_cells[column];
                if (cell.m_isMerged && !explicitAnchorProfile) {
                    if (cell.m_mergedWidth != 1 || cell.m_mergedHeight != 1)
                        return false;
                    continue;
                }
                if (explicitAnchorProfile && cell.m_isMerged
                    && cell.m_mergedWidth == 1 && cell.m_mergedHeight == 1)
                    return false;
                if (explicitAnchorProfile && !cell.m_isMerged
                    && ((cell.m_mergedWidth == 0
                         && cell.m_mergedHeight == 0)
                        || (cell.m_mergedWidth == 1
                            && cell.m_mergedHeight == 1)))
                    continue;
                if (cell.m_mergedWidth <= 0 || cell.m_mergedHeight <= 0
                    || static_cast<std::size_t>(cell.m_mergedWidth)
                        > columns - column
                    || static_cast<std::size_t>(cell.m_mergedHeight)
                        > rows.size() - row)
                    return false;
                if (cell.m_mergedWidth == 1 && cell.m_mergedHeight == 1)
                    continue;

                const std::size_t right = column
                    + static_cast<std::size_t>(cell.m_mergedWidth);
                const std::size_t bottom = row
                    + static_cast<std::size_t>(cell.m_mergedHeight);
                for (std::size_t coveredRow = row; coveredRow < bottom;
                     ++coveredRow) {
                    for (std::size_t coveredColumn = column;
                         coveredColumn < right; ++coveredColumn) {
                        const bool anchor = coveredRow == row
                            && coveredColumn == column;
                        const DRW_TableCell& member =
                            rows[coveredRow].m_cells[coveredColumn];
                        const std::size_t index = coveredRow * columns
                            + coveredColumn;
                        const bool validMember = explicitAnchorProfile
                            ? (anchor ? member.m_isMerged
                                      : (!member.m_isMerged
                                          && ((member.m_mergedWidth == 0
                                               && member.m_mergedHeight == 0)
                                              || (member.m_mergedWidth == 1
                                                  && member.m_mergedHeight == 1))))
                            : (anchor ? !member.m_isMerged
                                      : (member.m_isMerged
                                          && member.m_mergedWidth == 1
                                          && member.m_mergedHeight == 1));
                        if (roles[index] != 0u || !validMember)
                            return false;
                        roles[index] = anchor ? 1u : 2u;
                    }
                }
            }
        }
        for (std::size_t row = 0u; row < rows.size(); ++row) {
            for (std::size_t column = 0u; column < columns; ++column) {
                const DRW_TableCell& cell = rows[row].m_cells[column];
                const std::uint8_t role = roles[row * columns + column];
                if (explicitAnchorProfile
                    ? ((role == 1u && !cell.m_isMerged)
                        || (role == 2u && cell.m_isMerged)
                        || (role == 0u && cell.m_isMerged))
                    : ((role == 1u && cell.m_isMerged)
                        || (role == 2u && !cell.m_isMerged)
                        || (role == 0u
                            && (cell.m_isMerged || cell.m_mergedWidth != 1
                                || cell.m_mergedHeight != 1)))
                    )
                    return false;
            }
        }
    } catch (...) {
        return false;
    }
    return true;
}
}

namespace {
bool readBoundedDwgSoftPointer(dwgBuffer& buffer, std::uint64_t endBit,
                               std::uint32_t baseHandle,
                               std::uint32_t& reference){
    if (!buffer.isGood() || currentDwgBit(&buffer) > endBit)
        return false;

    dwgBuffer rawProbe = buffer.forkIndependent();
    const dwgHandle raw = rawProbe.getHandle();
    if (!rawProbe.isGood() || currentDwgBit(&rawProbe) > endBit
        || !isDwgSoftPointerHandleCode(raw.code))
        return false;

    // Relative forms are resolved against the owning HATCH/MPOLYGON handle.
    // Decode through a separate probe so the raw relation code above remains
    // available for role validation before any value is published.
    dwgBuffer resolvedProbe = buffer.forkIndependent();
    const dwgHandle resolved = resolvedProbe.getOffsetHandle(baseHandle);
    if (!resolvedProbe.isGood() || currentDwgBit(&resolvedProbe) > endBit
        || resolved.ref64 > std::numeric_limits<std::uint32_t>::max())
        return false;

    buffer = resolvedProbe;
    reference = static_cast<std::uint32_t>(resolved.ref64);
    return true;
}
}

namespace {
DRW_DwgSubrecordRange makeDwgSubrecordRange(const char *name, std::uint64_t startBit,
                                            std::uint64_t endBit, DRW::Version version,
                                            std::uint32_t count, bool parseComplete){
    DRW_DwgSubrecordRange range;
    range.m_name = name;
    range.m_startBit = startBit;
    range.m_bitSize = endBit >= startBit ? endBit - startBit : 0;
    range.m_version = version;
    range.m_count = count;
    range.m_parseComplete = parseComplete;
    return range;
}
}

namespace {
bool appendDwgSubrecordRange(
        std::vector<DRW_DwgSubrecordRange> *ranges, const char *name,
        std::uint64_t startBit, std::uint64_t endBit, DRW::Version version,
        std::uint32_t count, bool parseComplete) noexcept{
    if (ranges == nullptr)
        return true;
    try {
        ranges->push_back(makeDwgSubrecordRange(
            name, startBit, endBit, version, count, parseComplete));
    } catch (...) {
        DRW_DBG("TABLE subrecord range allocation failed\n");
        return false;
    }
    return true;
}
}

namespace {
bool validLegacyTableValueFlag(int value){
    // ODA v5.4.1 §20.4.96.1 defines the 0x06 base pair, table direction,
    // and title-suppressed bits. Keep zero as the existing generated legacy
    // profile, but never pass unknown or partial base-bit combinations.
    constexpr std::uint32_t baseFlags = 0x00000006u;
    constexpr std::uint32_t directionFlag = 0x00000010u;
    constexpr std::uint32_t titleSuppressedFlag = 0x00000020u;
    constexpr std::uint32_t knownFlags =
        baseFlags | directionFlag | titleSuppressedFlag;
    if (value == 0)
        return true;
    if (value < 0)
        return false;
    const std::uint32_t flags = static_cast<std::uint32_t>(value);
    return (flags & ~knownFlags) == 0u
        && (flags & baseFlags) == baseFlags;
}
}

namespace {
bool validDwgTableLineweight(int value) noexcept{
    // ODA §20.4.96.1 stores AcDb::LineWeight values in the border masks.
    // Keep exact enum members only; in particular, don't accept values that
    // DRW_LW_Conv would round to a nearby DXF lineweight.
    switch (value) {
    case -3: case -2: case -1:
    case 0: case 5: case 9: case 13: case 15: case 18: case 20:
    case 25: case 30: case 35: case 40: case 50: case 53: case 60:
    case 70: case 80: case 90: case 100: case 106: case 120: case 140:
    case 158: case 200: case 211:
        return true;
    default:
        return false;
    }
}
}

namespace {
bool validDwgTableIndexColor(const DRW_DwgCmColor& value) noexcept{
    return !value.hasRgbColor && value.flags == 0u && value.rgb24 == -1
        && value.colorName.empty() && value.bookName.empty()
        && ((value.method == 0xC0u && value.index == 256u)
            || (value.method == 0xC1u && value.index == 0u)
            || (value.method == 0xC3u && value.index >= 1u
                && value.index <= 255u));
}
}

namespace {
bool validAc1018TableBlockRecordHandle(const dwgHandle& blockRecord){
    const bool normalized = blockRecord.code == DRW::DwgNullReference
        && blockRecord.size == 0u && blockRecord.rawCode == 0u
        && blockRecord.ref64 == 0u;
    if (normalized)
        return true;
    if (blockRecord.code != DRW::DwgHardPointer
        || blockRecord.rawCode != DRW::DwgHardPointer
        || blockRecord.ref == 0u || blockRecord.ref64 != blockRecord.ref
        || blockRecord.size == 0u || blockRecord.size > sizeof(blockRecord.ref))
        return false;

    std::uint32_t remaining = blockRecord.ref;
    std::uint8_t minimalSize = 1u;
    while (remaining > 0xFFu) {
        remaining >>= 8u;
        ++minimalSize;
    }
    return blockRecord.size == minimalSize;
}
}

namespace {
bool validAc1018TableProxyGraphics(const DRW_Table& table){
    const DRW_ProxyGraphicsProvenance& provenance =
        table.proxyGraphicsProvenance();
    if (table.proxyGraphics.empty() && table.numProxyGraph == 0) {
        return provenance.origin == DRW_ProxyGraphicsOrigin::Unspecified
            && provenance.declaredByteCount == 0u
            && !provenance.replayAuthorized;
    }
    return provenance.origin == DRW_ProxyGraphicsOrigin::ParsedDwg
        && provenance.encoding == DRW_ProxyGraphicsEncoding::DwgBitStream
        && provenance.sourceVersion == DRW::AC1018
        && provenance.sourceCodePage.empty()
        && provenance.countCode == 0
        && provenance.declaredByteCount == table.proxyGraphics.size()
        && provenance.replayAuthorized
        && !provenance.resourceIndicesRemappedForDxf
        && table.numProxyGraph > 0
        && table.proxyGraphics.size()
            == static_cast<std::size_t>(table.numProxyGraph);
}
}

namespace {
void traceTableHandleSlot(const char *slot, const dwgBuffer *bodyBuf,
                          const dwgBuffer *strBuf, std::uint64_t handleStart,
                          const dwgBuffer *hdlBuf, const dwgHandle *handle,
                          int expectedRole, bool accepted){
    if (tableContentCandidateTrace && slot && accepted && handle && hdlBuf) {
        auto& trace=*tableContentCandidateTrace;
        using Kind=DwgTableContentAc1018Candidate::HandleKind;
        Kind kind=Kind::TableStyle;
        if (std::strcmp(slot,"content-format-text-style")==0) kind=Kind::TextStyle;
        else if (std::strcmp(slot,"cell-style-linetype")==0) kind=Kind::BorderLinetype;
        else if (std::strcmp(slot,"table-style")!=0) trace.valid=false;
        if (!trace.result || trace.result->handleSpans.size()>=51u) trace.valid=false;
        if (trace.valid) {
            DwgTableContentAc1018Candidate::HandleSpan span;
            span.kind=kind; span.startBit=handleStart; span.endBit=currentDwgBit(hdlBuf);
            span.role=handle->rawCode; span.size=handle->size; span.reference=handle->ref64;
            trace.result->handleSpans.push_back(span);
        }
    }
    if (!tableContentObjectHandleTraceActive || slot == nullptr
        || DRW_DBGGL != DRW_dbg::Level::Debug)
        return;
    DRW_DBG("TABLECONTENT handle slot="); DRW_DBG(slot);
    DRW_DBG(" bodyBit="); DRW_DBG(bodyBuf ? currentDwgBit(bodyBuf) : 0);
    DRW_DBG(" stringBit="); DRW_DBG(strBuf ? currentDwgBit(strBuf) : 0);
    DRW_DBG(" handleBit="); DRW_DBG(handleStart);
    DRW_DBG("..="); DRW_DBG(hdlBuf ? currentDwgBit(hdlBuf) : handleStart);
    DRW_DBG(" accepted="); DRW_DBG(accepted ? 1 : 0);
    if (expectedRole >= 0) {
        DRW_DBG(" expected="); DRW_DBG(expectedRole);
    }
    if (handle != nullptr) {
        DRW_DBG(" code="); DRW_DBG(handle->code);
        DRW_DBG(" ref="); DRW_DBGH(handle->ref);
    }
    DRW_DBG("\n");
}
}

namespace {
std::uint32_t readTableHandle(
    dwgBuffer *hdlBuf,
    std::uint64_t endBit,
    const char *slot, const dwgBuffer *bodyBuf,
    const dwgBuffer *strBuf){
    if (hdlBuf == nullptr || !hdlBuf->isGood())
        return 0;
    const std::uint64_t handleStart = currentDwgBit(hdlBuf);
    dwgBuffer probe = hdlBuf->forkIndependent();
    dwgHandle h;
    if (!readBoundedDwgHandle(probe, endBit, 0, false, h)) {
        traceTableHandleSlot(slot, bodyBuf, strBuf, handleStart, hdlBuf,
                             nullptr, -1, false);
        hdlBuf->invalidate();
        return 0;
    }
    *hdlBuf = probe;
    traceTableHandleSlot(slot, bodyBuf, strBuf, handleStart, hdlBuf,
                         &h, -1, true);
    if (tableContentCandidateTrace && !tableContentCandidateTrace->valid) {
        hdlBuf->invalidate(); return 0;
    }
    return h.ref;
}
}

namespace {
bool readTableHandleWithRole(dwgBuffer *hdlBuf, std::uint64_t endBit,
                             std::uint8_t expectedRole,
                             std::uint32_t& reference,
                             const char *slot,
                             const dwgBuffer *bodyBuf,
                             const dwgBuffer *strBuf){
    if (hdlBuf == nullptr || !hdlBuf->isGood())
        return false;
    const std::uint64_t handleStart = currentDwgBit(hdlBuf);
    dwgBuffer probe = hdlBuf->forkIndependent();
    dwgHandle handle;
    const bool decoded = readBoundedDwgHandle(
        probe, endBit, 0, false, handle);
    // A null handle has no target and may be encoded with the null relation
    // code instead of the field's usual pointer role. Accept that canonical
    // null while continuing to require the exact documented role for every
    // non-null reference.
    const bool nullReference = decoded && handle.ref64 == 0u
        && handle.size == 0u
        && (handle.code == DRW::DwgNullReference
            || (handle.code >= DRW::DwgSoftOwnership
                && handle.code <= DRW::DwgHardPointer));
    const bool accepted = decoded
        && (handle.code == expectedRole || nullReference);
    traceTableHandleSlot(slot, bodyBuf, strBuf, handleStart,
                         decoded ? &probe : hdlBuf,
                         decoded ? &handle : nullptr, expectedRole, accepted);
    if (tableContentCandidateTrace && !tableContentCandidateTrace->valid) return false;
    if (!accepted)
        return false;
    *hdlBuf = probe;
    reference = handle.ref;
    return true;
}
}

namespace {
bool readTableValueBytes(dwgBuffer *buf, std::uint64_t bodyEndBit,
                         std::vector<std::uint8_t>& raw, const char *label){
    std::int32_t parsedByteCount = 0;
    if (buf == nullptr
        || !readBoundedBitLong(*buf, bodyEndBit, parsedByteCount)
        || parsedByteCount < 0
        || static_cast<std::uint32_t>(parsedByteCount) > kMaxTableStringBytes) {
        if (buf != nullptr)
            buf->invalidate();
        return false;
    }
    const std::uint32_t byteCount = static_cast<std::uint32_t>(parsedByteCount);
    if (byteCount > kMaxTableStringBytes) {
        DRW_DBG(label); DRW_DBG(" too large: "); DRW_DBG(byteCount); DRW_DBG("\n");
        return false;
    }
    if (!DRW::resize(raw, static_cast<int>(byteCount)))
        return false;
    const bool good = readBoundedBytes(*buf, bodyEndBit, raw.data(), raw.size());
    if (!good) {
        DRW_DBG(label); DRW_DBG(" byte payload read failed, size: "); DRW_DBG(byteCount);
        DRW_DBG(" remaining: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
    }
    return good;
}
}

namespace {
UTF8STRING readTableText(DRW::Version version, dwgBuffer *buf,
                         std::uint64_t endBit){
    if (!buf)
        return UTF8STRING();
    DwgTableContentAc1018Candidate::TextSpan candidateText;
    if (tableContentCandidateTrace) {
        auto& trace=*tableContentCandidateTrace;
        if (version!=DRW::AC1018 || !trace.result
            || trace.result->textSpans.size()>=45u || !takeTableCandidateWork()) {
            trace.valid=false; buf->invalidate(); return UTF8STRING();
        }
        candidateText.startBit=currentDwgBit(buf);
        dwgBuffer probe=buf->forkIndependent();
        const auto length=probe.getBitShort();
        const auto start=currentDwgBit(&probe);
        if (!probe.isGood() || start>endBit || length>4096u
            || static_cast<std::uint64_t>(length)*8u>endBit-start
            || trace.textBytes>65536u || length>65536u-trace.textBytes
            || !takeTableCandidateWork(length)) {
            trace.valid=false; buf->invalidate(); return UTF8STRING();
        }
        candidateText.bytes.reserve(length);
        for (std::uint16_t i=0;i<length;++i) {
            const auto byte=probe.getRawChar8();
            // The pinned producer witness has ASCII with at most one final
            // NUL. Other encodings need separate evidence and stay refused.
            if (!probe.isGood() || byte>127u || (byte==0u && i+1u!=length)) {
                trace.valid=false; buf->invalidate(); return UTF8STRING();
            }
            candidateText.bytes.push_back(byte);
        }
        candidateText.endBit=currentDwgBit(&probe);
    }
    // ODA §2 defines TV as TU from R2007: the BS length counts UTF-16
    // code units, not bytes. The same rule applies to §20.4.97 TABLECONTENT.
    UTF8STRING text;
    if (!readBoundedVariableText(*buf, endBit, version, text)) {
        buf->invalidate();
        return UTF8STRING();
    }
    if (tableContentCandidateTrace) {
        auto& trace=*tableContentCandidateTrace;
        if (currentDwgBit(buf)!=candidateText.endBit) {
            trace.valid=false; buf->invalidate(); return UTF8STRING();
        }
        trace.textBytes+=candidateText.bytes.size();
        trace.result->textSpans.push_back(std::move(candidateText));
    }
    if (version > DRW::AC1018 && buf->decoder == nullptr) {
        // Direct bounded codec callers may omit a file codec. Their modern
        // text still has the specified UTF-16LE encoding.
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        text = codec.toUtf8(text);
    }
    while (!text.empty() && text.back() == '\0')
        text.pop_back();
    return text;
}
}

namespace {
bool readTableValuePoint(dwgBuffer *buf, std::uint64_t bodyEndBit,
                         DRW_CadValue& value, int dimensions){
    std::int32_t parsedDataSize = 0;
    if (buf == nullptr
        || !readBoundedBitLong(*buf, bodyEndBit, parsedDataSize)
        || parsedDataSize < 0) {
        if (buf != nullptr)
            buf->invalidate();
        return false;
    }
    value.m_dataSize = static_cast<std::uint32_t>(parsedDataSize);
    const std::uint32_t expectedSize = static_cast<std::uint32_t>(dimensions) * 8;
    if (value.m_dataSize > kMaxTableStringBytes)
        return false;
    if (value.m_dataSize < expectedSize) {
        if (!DRW::resize(value.m_rawData,
                         static_cast<int>(value.m_dataSize)))
            return false;
        if (!readBoundedBytes(*buf, bodyEndBit, value.m_rawData.data(),
                              value.m_rawData.size()))
            return false;
        value.m_value.addBinary(310, value.m_rawData);
        return true;
    }

    DRW_Coord c;
    if (!readBoundedRawDouble(*buf, bodyEndBit, c.x)
        || !readBoundedRawDouble(*buf, bodyEndBit, c.y)
        || (dimensions == 3
            && !readBoundedRawDouble(*buf, bodyEndBit, c.z)))
        return false;
    if (dimensions != 3)
        c.z = 0.0;
    value.m_value.addCoord(11, c);

    const std::uint32_t extraBytes = value.m_dataSize - expectedSize;
    if (!DRW::resize(value.m_rawData, static_cast<int>(extraBytes)))
        return false;
    return readBoundedBytes(*buf, bodyEndBit, value.m_rawData.data(),
                            value.m_rawData.size());
}
}

namespace {
bool skipTableCustomData(DRW::Version version, dwgBuffer *buf,
                         dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                         const TableDwgBounds& bounds,
                         TableCadValueStringLayout stringLayout){
    dwgBuffer *textBuf = strBuf ? strBuf : buf;
    UTF8STRING key = readTableText(
        version, textBuf, tableTextEndBit(buf, textBuf, bounds));
    if (!textBuf->isGood()) {
        DRW_DBG("TABLE custom data key string read failed\n");
        return false;
    }
    DRW_CadValue value;
    const bool good = readTableCadValue(version, buf, strBuf, hdlBuf, value,
                                        bounds, stringLayout);
    if (!good) {
        DRW_DBG("TABLE custom data key failed: "); DRW_DBG(key.c_str()); DRW_DBG("\n");
    }
    return good;
}
}

namespace {
bool readTableCmColor(DRW::Version version, dwgBuffer *buf,
                      dwgBuffer *strBuf, const TableDwgBounds& bounds,
                      DRW_DwgCmColor *color){
    dwgBuffer *textBuf = strBuf ? strBuf : buf;
    if (version < DRW::AC1018) {
        std::uint16_t parsedColor = 0;
        if (!readBoundedBitShort(*buf, bounds.bodyEndBit, parsedColor))
            return false;
        if (color != nullptr) {
            color->index = parsedColor;
            color->sourceVersion = version;
        }
        return true;
    }

    std::uint32_t packedColor = 0;
    std::int32_t rgb24 = -1;
    bool hasRgbColor = false;
    UTF8STRING colorName;
    UTF8STRING bookName;
    std::uint8_t method = 0;
    std::uint8_t flags = 0;
    std::uint16_t index = 0;
    if (!readBoundedCmColor(*buf, textBuf, bounds.bodyEndBit, version,
                            packedColor, &rgb24, &hasRgbColor,
                            &colorName, &bookName, bounds.stringEndBit,
                            &method, &flags, &index))
        return false;
    if (color != nullptr) {
        color->method = method;
        color->flags = flags;
        // The leading R2004+ BS is reserved and normally zero; retain the
        // normalized color index from the CMC payload in the public model.
        // C0/C1/C3 return their ACI/ByLayer/ByBlock index here, while C2
        // keeps its ByLayer fallback alongside the explicit RGB value.
        color->index = version < DRW::AC1018 ? index
            : static_cast<std::uint16_t>(packedColor);
        color->rgb24 = rgb24;
        color->hasRgbColor = hasRgbColor;
        color->colorName = std::move(colorName);
        color->bookName = std::move(bookName);
        color->sourceVersion = version;
    }
    return true;
}
}

namespace {
bool parseR2007TableCellOverrides(DRW::Version version,
                                  bool autoCad2007Profile, dwgBuffer *buf,
                                  dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                                  DRW_TableCell& cell,
                                  bool& semanticComplete,
                                  std::vector<DRW_DwgSubrecordRange> *ranges,
                                  const TableDwgBounds& bounds){
    const std::uint64_t startBit = currentDwgBit(buf);
    std::int32_t overrideFlags = 0;
    std::uint8_t virtualEdgeFlags = 0;
    if (!readBoundedBitLong(*buf, bounds.bodyEndBit, overrideFlags)
        || !readBoundedRawChar8(*buf, bounds.bodyEndBit, virtualEdgeFlags))
        return false;
    cell.m_overrideFlags = static_cast<std::uint32_t>(overrideFlags);
    cell.m_virtualEdgeFlags = virtualEdgeFlags;
    if ((cell.m_overrideFlags & ~0x0003FFFFu) != 0u) {
        DRW_DBG("Unknown R2007 TABLE cell override flags: ");
        DRW_DBGH(cell.m_overrideFlags); DRW_DBG("\n");
        semanticComplete = false;
        if (!appendDwgSubrecordRange(
                ranges, "r2007-table-cell-overrides-unknown-flags",
                startBit, currentDwgBit(buf), version,
                cell.m_overrideFlags, false))
            return false;
        return false;
    }
    // ODA §20.4.96.1 specifies this cell override field order. Retain typed
    // overrides for AC1018 and for the exact classified AutoCAD 2007 profile;
    // later or unknown AC1021 producers remain semantically gated.
    constexpr std::array<std::uint32_t, 4> borderColorFlags = {{
        0x00000040u, 0x00000080u, 0x00000100u, 0x00000200u
    }};
    constexpr std::array<std::uint32_t, 4> borderLineweightFlags = {{
        0x00000400u, 0x00000800u, 0x00001000u, 0x00002000u
    }};
    constexpr std::array<std::uint32_t, 4> borderVisibilityFlags = {{
        0x00004000u, 0x00008000u, 0x00010000u, 0x00020000u
    }};
    constexpr std::uint32_t cellAlignmentFlag = 0x00000001u;
    constexpr std::uint32_t backgroundFillNoneFlag = 0x00000002u;
    constexpr std::uint32_t backgroundColorFlag = 0x00000004u;
    constexpr std::uint32_t contentColorFlag = 0x00000008u;
    constexpr std::uint32_t textStyleFlag = 0x00000010u;
    constexpr std::uint32_t textHeightFlag = 0x00000020u;
    std::uint32_t representableOverrideFlags =
        cellAlignmentFlag | backgroundFillNoneFlag | backgroundColorFlag
        | contentColorFlag | textStyleFlag | textHeightFlag;
    for (std::size_t edge = 0u; edge < borderColorFlags.size(); ++edge)
        representableOverrideFlags |= borderColorFlags[edge]
            | borderLineweightFlags[edge] | borderVisibilityFlags[edge];
    const bool legacyAc1018CellOverrideProfile = version == DRW::AC1018
        && cell.m_type == 1 && cell.m_overrideFlags != 0u
        && (cell.m_overrideFlags & ~representableOverrideFlags) == 0u;
    const bool autoCad2007CellOverrideProfile = version == DRW::AC1021
        && autoCad2007Profile && cell.m_type == 1u
        && cell.m_overrideFlags != 0u
        && (cell.m_overrideFlags & ~representableOverrideFlags) == 0u;
    const bool ac1021TextAlignmentProfile = autoCad2007CellOverrideProfile
        && cell.m_overrideFlags == cellAlignmentFlag;
    const bool retainKnownCellOverrides = legacyAc1018CellOverrideProfile
        || autoCad2007CellOverrideProfile;
    if (cell.m_overrideFlags != 0u && !retainKnownCellOverrides)
        semanticComplete = false;

    if (cell.m_overrideFlags & cellAlignmentFlag) {
        std::uint16_t alignment = 0;
        if (autoCad2007CellOverrideProfile) {
            // ODA §20.4.96.1 lists RS, but the exact classified AutoCAD 2007
            // source profile encodes this alignment as BS. Independent
            // ACadSharp source tracing bound both values to 10-bit spans in
            // the source object body and parsed the following cell strings
            // and object frames. Keep this producer-specific exception narrow.
            if (!readBoundedBitShort(*buf, bounds.bodyEndBit, alignment))
                return false;
        } else if (!readBoundedRawShort16(*buf, bounds.bodyEndBit,
                                          alignment)) {
            return false;
        }
        if (retainKnownCellOverrides) {
            cell.m_textAlignment = static_cast<int>(alignment);
            if (alignment < 1u || alignment > 9u)
                semanticComplete = false;
        }
    }
    if (cell.m_overrideFlags & backgroundFillNoneFlag) {
        bool fillNone = false;
        if (!readBoundedBit(*buf, bounds.bodyEndBit, fillNone))
            return false;
        // ODA §20.4.96.1 stores "background fill none" in DWG, while
        // DRW_TableCell::m_backgroundEnabled follows DXF group 283's
        // background-enabled polarity. Translate between the two meanings.
        if (retainKnownCellOverrides)
            cell.m_backgroundEnabled = !fillNone;
    }
    const auto readIndexedCellColor = [&](int& destination) {
        std::uint32_t color = 0;
        std::int32_t rgb24 = -1;
        bool hasRgbColor = false;
        UTF8STRING colorName;
        UTF8STRING bookName;
        std::uint8_t method = 0;
        std::uint8_t colorFlags = 0;
        std::uint16_t index = 0;
        if (!readBoundedCmColor(*buf, strBuf, bounds.bodyEndBit, version,
                                color, &rgb24, &hasRgbColor, &colorName,
                                &bookName, bounds.stringEndBit, &method,
                                &colorFlags, &index))
            return false;
        if (retainKnownCellOverrides) {
            const bool indexedColor = colorFlags == 0u && index == 0u
                && rgb24 == -1 && !hasRgbColor && colorName.empty()
                && bookName.empty()
                && ((method == dwgColor::BYLAYER && color == 256u)
                    || (method == dwgColor::BYBLOCK && color == 0u)
                    || (method == dwgColor::ACI && color >= 1u
                        && color <= 255u));
            if (indexedColor)
                destination = static_cast<int>(color);
            else
                semanticComplete = false;
        }
        return true;
    };
    if ((cell.m_overrideFlags & backgroundColorFlag) != 0u
        && !readIndexedCellColor(cell.m_fillColorRgb))
        return false;
    if ((cell.m_overrideFlags & contentColorFlag) != 0u
        && !readIndexedCellColor(cell.m_textColorRgb))
        return false;
    if (cell.m_overrideFlags & textStyleFlag) {
        std::uint32_t textStyleHandle = 0u;
        if (!readTableHandleWithRole(
                hdlBuf, bounds.handleEndBit, DRW::DwgHardPointer,
                textStyleHandle, "cell-text-style-override", buf, strBuf))
            return false;
        if (retainKnownCellOverrides)
            cell.m_textStyleOverrideHandle = textStyleHandle;
    }
    if (cell.m_overrideFlags & 0x00020) {
        double textHeight = 0.0;
        if (!readBoundedBitDouble(*buf, bounds.bodyEndBit, textHeight))
            return false;
        if (retainKnownCellOverrides) {
            cell.m_textHeight = textHeight;
            if (!std::isfinite(textHeight) || textHeight <= 0.0)
                semanticComplete = false;
        }
    }
    const auto parseBorderColor = [&](std::size_t edge) {
        if (retainKnownCellOverrides) {
            std::uint32_t color = 0;
            std::int32_t rgb24 = -1;
            bool hasRgbColor = false;
            std::uint8_t method = 0;
            std::uint8_t colorFlags = 0;
            std::uint16_t colorIndex = 0;
            UTF8STRING colorName;
            UTF8STRING colorBookName;
            if (!readBoundedCmColor(*buf, strBuf, bounds.bodyEndBit,
                                    version, color, &rgb24, &hasRgbColor,
                                    &colorName, &colorBookName,
                                    bounds.stringEndBit, &method,
                                    &colorFlags, &colorIndex))
                return false;
            const bool indexedColor = colorFlags == 0u && colorIndex == 0u
                && rgb24 == -1 && !hasRgbColor && colorName.empty()
                && colorBookName.empty()
                && ((method == dwgColor::BYLAYER && color == 256u)
                    || (method == dwgColor::BYBLOCK && color == 0u)
                    || (method == dwgColor::ACI && color >= 1u
                        && color <= 255u));
            if (indexedColor) {
                cell.m_borders[edge].m_colorRgb = static_cast<int>(color);
                // The legacy DXF TABLE group stores the indexed fallback;
                // retain no separate true-color/DWG-method side channel.
                cell.m_borders[edge].m_colorMethod = 0u;
            } else {
                semanticComplete = false;
            }
            return true;
        }
        return readTableCmColor(version, buf, strBuf, bounds);
    };
    const auto parseBorderLineweight = [&](std::size_t edge) {
        std::uint16_t lineWeight = 0;
        if (!readBoundedBitShort(*buf, bounds.bodyEndBit, lineWeight))
            return false;
        if (retainKnownCellOverrides) {
            cell.m_borders[edge].m_lineWeight = static_cast<int>(lineWeight);
            if (lineWeight > 32767u)
                semanticComplete = false;
        }
        return true;
    };
    const auto parseBorderVisibility = [&](std::size_t edge) {
        std::uint16_t visibility = 0;
        if (!readBoundedBitShort(*buf, bounds.bodyEndBit, visibility))
            return false;
        if (retainKnownCellOverrides) {
            if (visibility <= 1u) {
                cell.m_borders[edge].m_visible = visibility == 1u;
                cell.m_borders[edge].m_hasDxfVisibility = true;
            } else {
                semanticComplete = false;
            }
        }
        return true;
    };
    for (std::size_t edge = 0u; edge < borderColorFlags.size(); ++edge) {
        if ((cell.m_overrideFlags & borderColorFlags[edge]) != 0u
            && !parseBorderColor(edge))
            return false;
        if ((cell.m_overrideFlags & borderLineweightFlags[edge]) != 0u
            && !parseBorderLineweight(edge))
            return false;
        if ((cell.m_overrideFlags & borderVisibilityFlags[edge]) != 0u
            && !parseBorderVisibility(edge))
            return false;
    }

    if (retainKnownCellOverrides) {
        int expectedEdgeFlags = 0;
        for (std::size_t edge = 0u; edge < borderColorFlags.size(); ++edge) {
            if ((cell.m_overrideFlags & (borderColorFlags[edge]
                    | borderLineweightFlags[edge]
                    | borderVisibilityFlags[edge])) != 0u)
                expectedEdgeFlags |= 1 << edge;
        }
        expectedEdgeFlags |= cell.m_virtualEdgeFlags;
        if (cell.m_edgeFlags != expectedEdgeFlags)
            semanticComplete = false;
    }
    if (ac1021TextAlignmentProfile
        && (cell.m_edgeFlags != 0u || cell.m_virtualEdgeFlags != 0u))
        semanticComplete = false;

    const bool good = buf->isGood() && (!strBuf || strBuf->isGood()) && (!hdlBuf || hdlBuf->isGood());
    if (!appendDwgSubrecordRange(
            ranges, "r2007-table-cell-overrides", startBit,
            currentDwgBit(buf), version, cell.m_overrideFlags, good))
        return false;
    return good;
}
}

namespace {
bool skipR2007TableOverrides(DRW::Version version, dwgBuffer *buf,
                             dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                             DRW_Table& table,
                             bool& semanticComplete,
                             std::vector<DRW_DwgSubrecordRange> *ranges,
                             const TableDwgBounds& bounds){
    const std::uint64_t startBit = currentDwgBit(buf);
    std::uint32_t maskCount = 0;
    auto readFlags = [&](std::uint32_t& flags) {
        std::int32_t parsed = 0;
        if (!readBoundedBitLong(*buf, bounds.bodyEndBit, parsed))
            return false;
        flags = static_cast<std::uint32_t>(parsed);
        return true;
    };
    bool hasMask = false;
    if (!readBoundedBit(*buf, bounds.bodyEndBit, hasMask))
        return false;
    if (hasMask) {
        std::uint32_t flags = 0;
        if (!readFlags(flags))
            return false;
        if ((flags & ~0x007FFFFFu) != 0u)
            return false;
        table.m_tableOverrideFlags = flags;
        // The complete ODA R21 override mask has typed TABLE fields. Output
        // still applies stricter per-field reference and border guards.
        constexpr std::uint32_t retainedFlags = 0x007FFFFFu;
        if ((flags & ~retainedFlags) != 0u)
            semanticComplete = false;
        ++maskCount;
        if (flags & 0x000001u) {
            if (!readBoundedBit(*buf, bounds.bodyEndBit,
                                table.m_titleSuppressed))
                return false;
        }
        if (flags & 0x000002u)
            table.m_headerSuppressed = true;
        if (flags & 0x000004u) {
            std::uint16_t flowDirection = 0;
            if (!readBoundedBitShort(*buf, bounds.bodyEndBit, flowDirection))
                return false;
            table.m_flowDirection = static_cast<int>(flowDirection);
            if (flowDirection > 1u)
                semanticComplete = false;
        }
        if (flags & 0x000008u) {
            if (!readBoundedBitDouble(*buf, bounds.bodyEndBit,
                                      table.m_horizontalCellMargin))
                return false;
            if (!std::isfinite(table.m_horizontalCellMargin)
                || table.m_horizontalCellMargin < 0.0)
                semanticComplete = false;
        }
        if (flags & 0x000010u) {
            if (!readBoundedBitDouble(*buf, bounds.bodyEndBit,
                                      table.m_verticalCellMargin))
                return false;
            if (!std::isfinite(table.m_verticalCellMargin)
                || table.m_verticalCellMargin < 0.0)
                semanticComplete = false;
        }
        if ((flags & 0x000020)
            && !readTableCmColor(version, buf, strBuf, bounds,
                                 &table.m_tableRowTextColors[0]))
            return false;
        if ((flags & 0x000040)
            && !readTableCmColor(version, buf, strBuf, bounds,
                                 &table.m_tableRowTextColors[1]))
            return false;
        if ((flags & 0x000080)
            && !readTableCmColor(version, buf, strBuf, bounds,
                                 &table.m_tableRowTextColors[2]))
            return false;
        if (flags & 0x000100)
            if (!readBoundedBit(*buf, bounds.bodyEndBit,
                                table.m_tableRowFillNone[0]))
                return false;
        if (flags & 0x000200)
            if (!readBoundedBit(*buf, bounds.bodyEndBit,
                                table.m_tableRowFillNone[1]))
                return false;
        if (flags & 0x000400)
            if (!readBoundedBit(*buf, bounds.bodyEndBit,
                                table.m_tableRowFillNone[2]))
                return false;
        if ((flags & 0x000800)
            && !readTableCmColor(version, buf, strBuf, bounds,
                                 &table.m_tableRowFillColors[0]))
            return false;
        if ((flags & 0x001000)
            && !readTableCmColor(version, buf, strBuf, bounds,
                                 &table.m_tableRowFillColors[1]))
            return false;
        if ((flags & 0x002000)
            && !readTableCmColor(version, buf, strBuf, bounds,
                                 &table.m_tableRowFillColors[2]))
            return false;
        if (flags & 0x004000) {
            std::uint16_t alignment = 0;
            if (!readBoundedBitShort(*buf, bounds.bodyEndBit, alignment))
                return false;
            table.m_tableRowAlignmentOverrides[0] = alignment;
            if (alignment < 1u || alignment > 9u)
                semanticComplete = false;
        }
        if (flags & 0x008000) {
            std::uint16_t alignment = 0;
            if (!readBoundedBitShort(*buf, bounds.bodyEndBit, alignment))
                return false;
            table.m_tableRowAlignmentOverrides[1] = alignment;
            if (alignment < 1u || alignment > 9u)
                semanticComplete = false;
        }
        if (flags & 0x010000) {
            std::uint16_t alignment = 0;
            if (!readBoundedBitShort(*buf, bounds.bodyEndBit, alignment))
                return false;
            table.m_tableRowAlignmentOverrides[2] = alignment;
            if (alignment < 1u || alignment > 9u)
                semanticComplete = false;
        }
        if (flags & 0x020000)
            if (!readTableHandleWithRole(
                    hdlBuf, bounds.handleEndBit, DRW::DwgHardPointer,
                    table.m_tableRowTextStyleHandles[0],
                    "title-row-text-style", buf, strBuf))
                return false;
        if (flags & 0x040000)
            if (!readTableHandleWithRole(
                    hdlBuf, bounds.handleEndBit, DRW::DwgHardPointer,
                    table.m_tableRowTextStyleHandles[1],
                    "header-row-text-style", buf, strBuf))
                return false;
        if (flags & 0x080000)
            if (!readTableHandleWithRole(
                    hdlBuf, bounds.handleEndBit, DRW::DwgHardPointer,
                    table.m_tableRowTextStyleHandles[2],
                    "data-row-text-style", buf, strBuf))
                return false;
        if (flags & 0x100000)
            if (!readBoundedBitDouble(
                    *buf, bounds.bodyEndBit,
                    table.m_tableRowHeightOverrides[0]))
                return false;
        if (flags & 0x200000)
            if (!readBoundedBitDouble(
                    *buf, bounds.bodyEndBit,
                    table.m_tableRowHeightOverrides[1]))
                return false;
        if (flags & 0x400000)
            if (!readBoundedBitDouble(
                    *buf, bounds.bodyEndBit,
                    table.m_tableRowHeightOverrides[2]))
                return false;
    }

    if (!readBoundedBit(*buf, bounds.bodyEndBit, hasMask))
        return false;
    if (hasMask) {
        std::uint32_t flags = 0;
        if (!readFlags(flags))
            return false;
        if ((flags & ~0x0003FFFFu) != 0u)
            return false;
        table.m_borderColorOverrideFlags = flags;
        ++maskCount;
        for (std::size_t i = 0; i < table.m_tableBorderColors.size(); ++i) {
            if ((flags & (1u << i)) != 0u) {
                if (!readTableCmColor(version, buf, strBuf, bounds,
                                      &table.m_tableBorderColors[i]))
                    return false;
                if (!validDwgTableIndexColor(table.m_tableBorderColors[i]))
                    semanticComplete = false;
            }
        }
    }

    if (!readBoundedBit(*buf, bounds.bodyEndBit, hasMask))
        return false;
    if (hasMask) {
        std::uint32_t flags = 0;
        if (!readFlags(flags))
            return false;
        if ((flags & ~0x0003FFFFu) != 0u)
            return false;
        table.m_borderLineweightOverrideFlags = flags;
        ++maskCount;
        for (std::size_t i = 0; i < table.m_tableBorderLineweights.size(); ++i) {
            if ((flags & (1u << i)) != 0u) {
                std::uint16_t lineweight = 0;
                if (!readBoundedBitShort(*buf, bounds.bodyEndBit, lineweight))
                    return false;
                const int decodedLineweight = static_cast<std::int16_t>(lineweight);
                table.m_tableBorderLineweights[i] = decodedLineweight;
                table.m_hasTableBorderLineweightOverrides[i] = true;
                if (!validDwgTableLineweight(decodedLineweight))
                    semanticComplete = false;
            }
        }
    }

    if (!readBoundedBit(*buf, bounds.bodyEndBit, hasMask))
        return false;
    if (hasMask) {
        std::uint32_t flags = 0;
        if (!readFlags(flags))
            return false;
        if ((flags & ~0x0003FFFFu) != 0u)
            return false;
        table.m_borderVisibilityOverrideFlags = flags;
        ++maskCount;
        for (std::size_t i = 0; i < table.m_tableBorderVisibilities.size(); ++i) {
            if ((flags & (1u << i)) != 0u) {
                std::uint16_t visibility = 0;
                if (!readBoundedBitShort(*buf, bounds.bodyEndBit, visibility))
                    return false;
                table.m_tableBorderVisibilities[i] = visibility;
                table.m_hasTableBorderVisibilityOverrides[i] = true;
                if (visibility > 1u)
                    semanticComplete = false;
            }
        }
    }

    const bool good = buf->isGood() && (!strBuf || strBuf->isGood()) && (!hdlBuf || hdlBuf->isGood());
    if (maskCount != 0 || currentDwgBit(buf) != startBit) {
        if (!appendDwgSubrecordRange(
                ranges, "r2007-table-overrides", startBit,
                currentDwgBit(buf), version, maskCount, good))
            return false;
    }
    return good;
}
}

namespace {
bool projectTableMergedRanges(DRW_TableContent& content){
    if (content.m_mergedRanges.empty())
        return true;

    const std::size_t rowCount = content.m_rows.size();
    const std::size_t columnCount = content.m_columns.size();
    if (rowCount == 0u || columnCount == 0u
        || columnCount > kMaxTableCells
        || rowCount > kMaxTableCells / columnCount
        || content.m_mergedRanges.size() > kMaxTableItems) {
        return false;
    }
    for (const DRW_TableRow& row : content.m_rows) {
        if (row.m_cells.size() != columnCount)
            return false;
    }

    const std::uint64_t differenceRows = rowCount + 1u;
    const std::uint64_t differenceColumns = columnCount + 1u;
    std::uint64_t differenceCellCount = 0;
    const std::uint64_t differenceCellLimit =
        static_cast<std::uint64_t>(kMaxTableCells) + kMaxTableRows
        + kMaxTableColumns + 1u;
    if (!dwgSafety::multiply(differenceRows, differenceColumns,
                             differenceCellCount)
        || differenceCellCount > differenceCellLimit) {
        return false;
    }

    const std::size_t stride = columnCount + 1u;
    std::vector<std::int32_t> difference;
    if (!DRW::resize(difference,
                     static_cast<int>(differenceCellCount)))
        return false;
    const auto addDifference = [&difference](std::size_t index, int delta) {
        const std::int64_t value =
            static_cast<std::int64_t>(difference[index]) + delta;
        if (value < std::numeric_limits<std::int32_t>::min()
            || value > std::numeric_limits<std::int32_t>::max()) {
            return false;
        }
        difference[index] = static_cast<std::int32_t>(value);
        return true;
    };

    for (const DRW_TableMergedRange& range : content.m_mergedRanges) {
        if (range.m_topRow < 0 || range.m_leftColumn < 0
            || range.m_bottomRow < range.m_topRow
            || range.m_rightColumn < range.m_leftColumn
            || static_cast<std::size_t>(range.m_bottomRow) >= rowCount
            || static_cast<std::size_t>(range.m_rightColumn) >= columnCount) {
            return false;
        }
        const std::size_t top = static_cast<std::size_t>(range.m_topRow);
        const std::size_t left = static_cast<std::size_t>(range.m_leftColumn);
        const std::size_t bottom = static_cast<std::size_t>(range.m_bottomRow);
        const std::size_t right = static_cast<std::size_t>(range.m_rightColumn);
        if (!addDifference(top * stride + left, 1)
            || !addDifference((bottom + 1u) * stride + left, -1)
            || !addDifference(top * stride + right + 1u, -1)
            || !addDifference((bottom + 1u) * stride + right + 1u, 1)) {
            return false;
        }
    }

    for (std::size_t row = 0; row < rowCount; ++row) {
        for (std::size_t column = 0; column < columnCount; ++column) {
            const std::size_t index = row * stride + column;
            std::int64_t coverage = difference[index];
            if (row != 0u)
                coverage += difference[index - stride];
            if (column != 0u)
                coverage += difference[index - 1u];
            if (row != 0u && column != 0u)
                coverage -= difference[index - stride - 1u];
            if (coverage < 0
                || coverage > static_cast<std::int64_t>(
                                  content.m_mergedRanges.size())) {
                return false;
            }
            difference[index] = static_cast<std::int32_t>(coverage);
            if (coverage > 1)
                return false;
        }
    }

    for (const DRW_TableMergedRange& range : content.m_mergedRanges) {
        DRW_TableCell& anchor = content.m_rows[
            static_cast<std::size_t>(range.m_topRow)].m_cells[
                static_cast<std::size_t>(range.m_leftColumn)];
        const int width = range.m_rightColumn - range.m_leftColumn + 1;
        const int height = range.m_bottomRow - range.m_topRow + 1;
        if (anchor.m_isMerged
            || anchor.m_mergedWidth != 0 || anchor.m_mergedHeight != 0) {
            return false;
        }
        anchor.m_isMerged = true;
        anchor.m_mergedWidth = width;
        anchor.m_mergedHeight = height;
    }
    return true;
}
}

namespace {
bool parseTableContent(DRW::Version version, dwgBuffer *buf, dwgBuffer *strBuf,
                       dwgBuffer *hdlBuf, DRW_TableContent& content,
                       bool& semanticComplete,
                       const TableDwgBounds& bounds,
                       TableCadValueStringLayout stringLayout){
    semanticComplete = true;
    dwgBuffer *textBuf = strBuf ? strBuf : buf;
    const std::uint64_t textEndBit = tableTextEndBit(buf, textBuf, bounds);
    content.m_name = readTableText(version, textBuf, textEndBit);
    content.m_description = readTableText(version, textBuf, textEndBit);
    if (!textBuf->isGood())
        return false;

    std::uint32_t columns = 0;
    if (!readTableBodyCount(version, buf, bounds.bodyEndBit,
                            kMaxTableColumns, 2,
                            columns)) {
        DRW_DBG("TABLECONTENT column count out of range: "); DRW_DBG(columns); DRW_DBG("\n");
        return false;
    }
    if (tableContentCandidateTrace && columns!=3u) return false;
    content.m_columns.clear();
    DRW_DBG("TABLECONTENT columns/dataBit/stringBit="); DRW_DBG(columns);
    DRW_DBG("/"); DRW_DBG(currentDwgBit(buf)); DRW_DBG("/");
    DRW_DBG(currentDwgBit(textBuf)); DRW_DBG("\n");
    if (!DRW::reserve(content.m_columns, static_cast<int>(columns)))
        return false;
    for (std::uint32_t col = 0; col < columns; ++col) {
        DRW_TableColumn column;
        column.m_name = readTableText(version, textBuf, textEndBit);
        std::int32_t customData = 0;
        if (!textBuf->isGood()
            || !readBoundedBitLong(*buf, bounds.bodyEndBit, customData))
            return false;
        std::uint32_t customItems = 0;
        if (!readTableBodyCount(version, buf, bounds.bodyEndBit,
                                kMaxTableItems, 2,
                                customItems)) {
            DRW_DBG("TABLECONTENT column custom item count out of range: "); DRW_DBG(customItems); DRW_DBG("\n");
            return false;
        }
        if (customData != 0 || customItems != 0)
            semanticComplete = false;
        for (std::uint32_t i = 0; i < customItems; ++i) {
            if (!skipTableCustomData(version, buf, strBuf, hdlBuf, bounds,
                                     stringLayout)) {
                DRW_DBG("TABLECONTENT column custom data parse incomplete\n");
                return false;
            }
        }
        if (!skipTableCellStyle(version, buf, strBuf, hdlBuf,
                                column.m_overrideStyleType,
                                semanticComplete,
                                &content.m_subrecordRanges, bounds)) {
            DRW_DBG("TABLECONTENT column cell style parse incomplete\n");
            return false;
        }
        if (!readBoundedBitLong(*buf, bounds.bodyEndBit, column.m_styleId)
            || !readBoundedBitDouble(*buf, bounds.bodyEndBit,
                                     column.m_width))
            return false;
        if (!isValidTableCellStyleId(version, column.m_styleId)) {
            if (version >= DRW::AC1024)
                return false;
            semanticComplete = false;
        }
        DRW_DBG("TABLECONTENT column/custom/items/kind/id/width/dataBit=");
        DRW_DBG(col); DRW_DBG("/"); DRW_DBG(customData); DRW_DBG("/");
        DRW_DBG(customItems); DRW_DBG("/"); DRW_DBG(column.m_overrideStyleType);
        DRW_DBG("/"); DRW_DBG(column.m_styleId); DRW_DBG("/");
        DRW_DBG(column.m_width); DRW_DBG("/"); DRW_DBG(currentDwgBit(buf)); DRW_DBG("\n");
        content.m_columns.push_back(column);
    }

    std::uint32_t rows = 0;
    if (!readTableBodyCount(version, buf, bounds.bodyEndBit,
                            kMaxTableRows, 2,
                            rows)
        || (columns != 0 && rows > kMaxTableCells / columns)) {
        DRW_DBG("TABLECONTENT row count out of range: "); DRW_DBG(rows); DRW_DBG("\n");
        return false;
    }
    if (tableContentCandidateTrace && rows!=3u) return false;
    content.m_rows.clear();
    DRW_DBG("TABLECONTENT rows/dataBit="); DRW_DBG(rows);
    DRW_DBG("/"); DRW_DBG(currentDwgBit(buf)); DRW_DBG("\n");
    if (!DRW::reserve(content.m_rows, static_cast<int>(rows)))
        return false;
    for (std::uint32_t rowIndex = 0; rowIndex < rows; ++rowIndex) {
        DRW_TableRow row;
        std::uint32_t cells = 0;
        if (!readTableBodyCount(version, buf, bounds.bodyEndBit,
                                kMaxTableColumns, 2,
                                cells)
            || cells > kMaxTableItems) {
            DRW_DBG("TABLECONTENT row cell count out of range: "); DRW_DBG(cells); DRW_DBG("\n");
            return false;
        }
        if (tableContentCandidateTrace && cells!=3u) return false;
        if (!DRW::reserve(row.m_cells, static_cast<int>(cells)))
            return false;
        DRW_DBG("TABLECONTENT row/cells/dataBit="); DRW_DBG(rowIndex);
        DRW_DBG("/"); DRW_DBG(cells); DRW_DBG("/");
        DRW_DBG(currentDwgBit(buf)); DRW_DBG("\n");
        for (std::uint32_t cellIndex = 0; cellIndex < cells; ++cellIndex) {
            DRW_TableCell cell;
            if (!parseTableCell(version, buf, strBuf, hdlBuf, cell,
                                semanticComplete,
                                &content.m_subrecordRanges, bounds,
                                stringLayout)) {
                DRW_DBG("TABLECONTENT cell parse incomplete at row "); DRW_DBG(rowIndex);
                DRW_DBG(" cell "); DRW_DBG(cellIndex); DRW_DBG("\n");
                return false;
            }
            row.m_cells.push_back(cell);
        }

        std::int32_t customData = 0;
        if (!readBoundedBitLong(*buf, bounds.bodyEndBit, customData))
            return false;
        std::uint32_t customItems = 0;
        if (!readTableBodyCount(version, buf, bounds.bodyEndBit,
                                kMaxTableItems, 2,
                                customItems)) {
            DRW_DBG("TABLECONTENT row custom item count out of range: "); DRW_DBG(customItems); DRW_DBG("\n");
            return false;
        }
        if (customData != 0 || customItems != 0)
            semanticComplete = false;
        for (std::uint32_t i = 0; i < customItems; ++i) {
            if (!skipTableCustomData(version, buf, strBuf, hdlBuf, bounds,
                                     stringLayout)) {
                DRW_DBG("TABLECONTENT row custom data parse incomplete\n");
                return false;
            }
        }
        if (!skipTableCellStyle(version, buf, strBuf, hdlBuf,
                                row.m_overrideStyleType,
                                semanticComplete,
                                &content.m_subrecordRanges, bounds)) {
            DRW_DBG("TABLECONTENT row cell style parse incomplete\n");
            return false;
        }
        if (!readBoundedBitLong(*buf, bounds.bodyEndBit, row.m_styleId)
            || !readBoundedBitDouble(*buf, bounds.bodyEndBit, row.m_height))
            return false;
        if (!isValidTableCellStyleId(version, row.m_styleId)) {
            if (version >= DRW::AC1024)
                return false;
            semanticComplete = false;
        }
        content.m_rows.push_back(row);
    }

    std::uint32_t fieldRefs = 0;
    if (!readTableBodyCount(version, buf, bounds.bodyEndBit,
                            kMaxTableItems, 0,
                            fieldRefs)) {
        DRW_DBG("TABLECONTENT field reference count out of range: "); DRW_DBG(fieldRefs); DRW_DBG("\n");
        return false;
    }
    std::uint64_t minimumFieldReferenceBits = 0;
    if (fieldRefs != 0u
        && (hdlBuf == nullptr || !hdlBuf->isGood()
            || !dwgSafety::multiply(fieldRefs, 8u,
                                    minimumFieldReferenceBits)
            || !proxyEntityHasBits(*hdlBuf, bounds.handleEndBit,
                                   minimumFieldReferenceBits))) {
        DRW_DBG("TABLECONTENT field reference count exceeds the remaining handle stream\n");
        return false;
    }
    content.m_fieldHandles.clear();
    if (!DRW::reserve(content.m_fieldHandles, static_cast<int>(fieldRefs)))
        return false;
    for (std::uint32_t i = 0; i < fieldRefs; ++i) {
        std::uint32_t ref = 0;
        if (!readTableHandleWithRole(hdlBuf, bounds.handleEndBit,
                                     DRW::DwgHardOwnership, ref,
                                     "field-reference", buf, strBuf))
            return false;
        if (ref != 0)
            content.m_fieldHandles.push_back(ref);
    }

    if (!skipTableCellStyle(version, buf, strBuf, hdlBuf,
                            content.m_overrideStyleType, semanticComplete,
                            &content.m_subrecordRanges, bounds)) {
        DRW_DBG("TABLECONTENT table cell style parse incomplete\n");
        return false;
    }

    std::uint32_t mergedRanges = 0;
    if (!readTableBodyCount(version, buf, bounds.bodyEndBit,
                            kMaxTableItems, 8,
                            mergedRanges)) {
        DRW_DBG("TABLECONTENT merged range count out of range: "); DRW_DBG(mergedRanges); DRW_DBG("\n");
        return false;
    }
    content.m_mergedRanges.clear();
    if (!DRW::reserve(content.m_mergedRanges,
                      static_cast<int>(mergedRanges)))
        return false;
    for (std::uint32_t i = 0; i < mergedRanges; ++i) {
        DRW_TableMergedRange range;
        if (!readBoundedBitLong(*buf, bounds.bodyEndBit, range.m_topRow)
            || !readBoundedBitLong(*buf, bounds.bodyEndBit,
                                   range.m_leftColumn)
            || !readBoundedBitLong(*buf, bounds.bodyEndBit,
                                   range.m_bottomRow)
            || !readBoundedBitLong(*buf, bounds.bodyEndBit,
                                   range.m_rightColumn))
            return false;
        content.m_mergedRanges.push_back(range);
    }

    // ODA v5.4.1 §20.4.97 defines the final TABLECONTENT style reference as
    // group 340, a hard pointer. Keep the decoded target even when null.
    if (!readTableHandleWithRole(
            hdlBuf, bounds.handleEndBit, DRW::DwgHardPointer,
            content.m_tableStyleHandle, "table-style", buf, strBuf))
        return false;
    const bool good = buf->isGood() && (!strBuf || strBuf->isGood()) && (!hdlBuf || hdlBuf->isGood());
    if (!good)
        DRW_DBG("TABLECONTENT stream ended unexpectedly\n");
    if (good && version >= DRW::AC1024
        && !projectTableMergedRanges(content)) {
        DRW_DBG("TABLECONTENT merged ranges cannot be projected safely\n");
        semanticComplete = false;
    }
    return good;
}
}

namespace {
bool tableHasBoundedNoBreakR2010Postamble(dwgBuffer& body,
                                          std::uint64_t bodyEndBit){
    std::uint16_t tableFlags = 0;
    DRW_Coord horizontalDirection;
    std::int32_t breakDataFlag = 0;
    if (!readBoundedBitShort(body, bodyEndBit, tableFlags)
        || !readBoundedBitCoord(body, bodyEndBit, horizontalDirection)
        || !readBoundedBitLong(body, bodyEndBit, breakDataFlag)
        || breakDataFlag != 0)
        return false;

    std::int32_t rowRangeCount = 0;
    if (!readBoundedBitLong(body, bodyEndBit, rowRangeCount)
        || rowRangeCount <= 0
        || static_cast<std::uint32_t>(rowRangeCount) > kMaxTableItems)
        return false;
    for (std::int32_t i = 0; i < rowRangeCount; ++i) {
        DRW_Coord position;
        std::int32_t ignoredRowIndex = 0;
        if (!readBoundedBitCoord(body, bodyEndBit, position)
            || !readBoundedBitLong(body, bodyEndBit, ignoredRowIndex)
            || !readBoundedBitLong(body, bodyEndBit, ignoredRowIndex))
            return false;
    }
    return body.isGood() && currentDwgBit(&body) <= bodyEndBit;
}
}

namespace {
bool parseTableContentWithObservedAc1032Fallback(
        DRW::Version version, dwgBuffer *buf, dwgBuffer *strBuf,
        dwgBuffer *hdlBuf, DRW_TableContent& content,
        bool& semanticComplete, const TableDwgBounds& bounds,
        bool *usedObservedLayout){
    if (usedObservedLayout != nullptr)
        *usedObservedLayout = false;
    if (buf == nullptr || strBuf == nullptr || hdlBuf == nullptr)
        return false;

    dwgBuffer tvBody = buf->forkIndependent();
    dwgBuffer tvStrings = strBuf->forkIndependent();
    dwgBuffer tvHandles = hdlBuf->forkIndependent();
    DRW_TableContent tvContent;
    bool tvSemanticComplete = false;
    const bool tvParsed = parseTableContent(
        version, &tvBody, &tvStrings, &tvHandles, tvContent,
        tvSemanticComplete, bounds,
        TableCadValueStringLayout::SpecificationTv);
    const bool tvBounded = tvParsed && tvBody.isGood() && tvStrings.isGood()
        && tvHandles.isGood()
        && currentDwgBit(&tvBody) <= bounds.bodyEndBit
        && currentDwgBit(&tvStrings) <= bounds.stringEndBit
        && currentDwgBit(&tvHandles) <= bounds.handleEndBit;
    if (tvBounded) {
        *buf = tvBody;
        *strBuf = tvStrings;
        *hdlBuf = tvHandles;
        content = std::move(tvContent);
        semanticComplete = tvSemanticComplete;
        return true;
    }

    // ODA v5.4.1 §20.4.99 specifies kString as TV. ACadSharp 3.6.15
    // independently decodes one hash-bound ODA AC1032 TABLE source with a
    // body BL byte count followed by bytes instead. Keep this compatibility
    // path restricted to AC1032 and only use it when the specified layout
    // cannot parse. Its semantics remain incomplete until a matching
    // producer/version profile is qualified against strict output/readback.
    if (version != DRW::AC1032)
        return false;

    dwgBuffer bodyBytes = buf->forkIndependent();
    dwgBuffer bodyStrings = strBuf->forkIndependent();
    dwgBuffer bodyHandles = hdlBuf->forkIndependent();
    DRW_TableContent bodyContent;
    bool bodySemanticComplete = false;
    const bool bodyParsed = parseTableContent(
        version, &bodyBytes, &bodyStrings, &bodyHandles, bodyContent,
        bodySemanticComplete, bounds,
        TableCadValueStringLayout::Ac1032ObservedBodyByteCount);
    const bool bodyBounded = bodyParsed && bodyBytes.isGood()
        && bodyStrings.isGood() && bodyHandles.isGood()
        && currentDwgBit(&bodyBytes) <= bounds.bodyEndBit
        && currentDwgBit(&bodyStrings) <= bounds.stringEndBit
        && currentDwgBit(&bodyHandles) <= bounds.handleEndBit;
    if (!bodyBounded)
        return false;

    *buf = bodyBytes;
    *strBuf = bodyStrings;
    *hdlBuf = bodyHandles;
    content = std::move(bodyContent);
    semanticComplete = false;
    if (usedObservedLayout != nullptr)
        *usedObservedLayout = true;
    DRW_DBG("Accepted bounded AC1032 TABLECONTENT body-string parse; semantic output remains incomplete\n");
    return true;
}
}

#endif // DRW_ENTITIES_TABLE_DETAIL_B_H
