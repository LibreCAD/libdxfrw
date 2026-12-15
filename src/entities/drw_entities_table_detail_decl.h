#ifndef DRW_ENTITIES_TABLE_DETAIL_DECL_H
#define DRW_ENTITIES_TABLE_DETAIL_DECL_H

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



#include "drw_entities_detail.h"

namespace {

constexpr std::uint32_t lwpolylineCountMask = 0x3FFFFFFFu;

constexpr std::uint32_t lwpolylineGrouped = 0x80000000u;

constexpr std::uint32_t lwpolylineSawOptional = 0x40000000u;

struct TableDwgBounds {
    std::uint64_t bodyEndBit = std::numeric_limits<std::uint64_t>::max();
    std::uint64_t stringEndBit = std::numeric_limits<std::uint64_t>::max();
    std::uint64_t handleEndBit = std::numeric_limits<std::uint64_t>::max();
};

enum class TableCadValueStringLayout {
    SpecificationTv,
    Ac1024ObservedBodyByteCount,
    Ac1032ObservedBodyByteCount
};

thread_local bool tableCadValueBodyStringProbe = false;

thread_local bool tableContentObjectHandleTraceActive = false;

class TableContentObjectHandleTraceScope {
public:
    explicit TableContentObjectHandleTraceScope(bool enable) noexcept
        : previous_(tableContentObjectHandleTraceActive) {
        tableContentObjectHandleTraceActive = enable;
    }
    ~TableContentObjectHandleTraceScope() {
        tableContentObjectHandleTraceActive = previous_;
    }
private:
    bool previous_;
};

class TableCadValueBodyStringProbeScope {
public:
    TableCadValueBodyStringProbeScope() noexcept
        : previous_(tableCadValueBodyStringProbe) {
        tableCadValueBodyStringProbe = true;
    }
    ~TableCadValueBodyStringProbeScope() {
        tableCadValueBodyStringProbe = previous_;
    }
private:
    bool previous_;
};

struct LegacyTableGrid {
    std::uint16_t valueFlag{0};
    DRW_Coord horizontalDirection;
    std::int32_t columnCount{0}, rowCount{0};
    DRW_TableContent content;
};

std::shared_ptr<DRW_Vertex2D> makeVertex2DNoThrow() noexcept;

bool validAc1018TableCellMergeLayout(
        const std::vector<DRW_TableRow>& rows,
        bool allowExplicitAnchorSpans = false) noexcept;

bool validAc1018TableVirtualEdgeLayout(
        const std::vector<DRW_TableRow>& rows) noexcept;

std::uint64_t tableTextEndBit(const dwgBuffer *bodyBuf,
                              const dwgBuffer *textBuf,
                              const TableDwgBounds& bounds);

bool readBoundedRawShort16(dwgBuffer& buffer, std::uint64_t endBit,
                           std::uint16_t& value);

bool skipTableBitLong(dwgBuffer& buffer, std::uint64_t endBit);

bool skipTableBitDouble(dwgBuffer& buffer, std::uint64_t endBit);

[[maybe_unused]] bool skipTableRawChar8(dwgBuffer& buffer, std::uint64_t endBit);

bool readBoundedDwgSoftPointer(dwgBuffer& buffer, std::uint64_t endBit,
                               std::uint32_t baseHandle,
                               std::uint32_t& reference);

bool readDwgHatchBoundaryHandles(
        dwgBuffer& handleBuffer, std::uint64_t handleEndBit,
        std::uint32_t baseHandle,
        const std::vector<std::uint32_t>& counts,
        const std::vector<std::shared_ptr<DRW_HatchLoop>>& loops);

DRW_DwgSubrecordRange makeDwgSubrecordRange(const char *name, std::uint64_t startBit,
                                            std::uint64_t endBit, DRW::Version version,
                                            std::uint32_t count, bool parseComplete);

bool appendDwgSubrecordRange(
        std::vector<DRW_DwgSubrecordRange> *ranges, const char *name,
        std::uint64_t startBit, std::uint64_t endBit, DRW::Version version,
        std::uint32_t count, bool parseComplete) noexcept;

bool validAc1018TableRetainedOverrideRanges(
        DRW::Version version, const DRW_Table& table);

bool validLegacyTableValueFlag(int value);

bool validDwgTableLineweight(int value) noexcept;

bool validDwgTableIndexColor(const DRW_DwgCmColor& value) noexcept;

bool validAc1018TableBlockRecordHandle(const dwgHandle& blockRecord);

bool validAc1018TableProxyGraphics(const DRW_Table& table);

void traceTableHandleSlot(const char *slot, const dwgBuffer *bodyBuf,
                          const dwgBuffer *strBuf, std::uint64_t handleStart,
                          const dwgBuffer *hdlBuf, const dwgHandle *handle,
                          int expectedRole, bool accepted);

std::uint32_t readTableHandle(
    dwgBuffer *hdlBuf,
    std::uint64_t endBit = std::numeric_limits<std::uint64_t>::max(),
    const char *slot = nullptr, const dwgBuffer *bodyBuf = nullptr,
    const dwgBuffer *strBuf = nullptr);

bool readTableHandleWithRole(dwgBuffer *hdlBuf, std::uint64_t endBit,
                             std::uint8_t expectedRole,
                             std::uint32_t& reference,
                             const char *slot = nullptr,
                             const dwgBuffer *bodyBuf = nullptr,
                             const dwgBuffer *strBuf = nullptr);

void seekTableObjectHandleStream(DRW::Version version, dwgBuffer *buf, std::uint32_t objSize);

bool readTableObjectCommonHandles(dwgBuffer *buf, std::uint32_t baseHandle,
                                  std::int32_t numReactors, std::uint8_t xDictFlag,
                                  std::uint32_t *parentHandle,
                                  std::vector<std::uint32_t> *reactorHandles,
                                  std::uint32_t *xDictHandle,
                                  std::uint64_t handleEndBit =
                                      std::numeric_limits<std::uint64_t>::max(),
                                  const dwgBuffer *bodyBuf = nullptr,
                                  const dwgBuffer *strBuf = nullptr);

bool readTableValueBytes(dwgBuffer *buf, std::uint64_t bodyEndBit,
                         std::vector<std::uint8_t>& raw, const char *label);

UTF8STRING readTableText(DRW::Version version, dwgBuffer *buf,
                         std::uint64_t endBit);

void traceTableBodyStringCandidate(DRW::Version version, dwgBuffer *bodyBuf,
                                   dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                                   const TableDwgBounds& bounds);

bool readTableValuePoint(dwgBuffer *buf, std::uint64_t bodyEndBit,
                         DRW_CadValue& value, int dimensions);

bool readTableCadValue(DRW::Version version, dwgBuffer *buf, dwgBuffer *strBuf,
                       dwgBuffer *hdlBuf, DRW_CadValue& value,
                       const TableDwgBounds& bounds,
                       TableCadValueStringLayout stringLayout =
                           TableCadValueStringLayout::SpecificationTv);

bool skipTableCustomData(DRW::Version version, dwgBuffer *buf,
                         dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                         const TableDwgBounds& bounds,
                         TableCadValueStringLayout stringLayout =
                             TableCadValueStringLayout::SpecificationTv);

bool readTableCmColor(DRW::Version version, dwgBuffer *buf,
                      dwgBuffer *strBuf, const TableDwgBounds& bounds,
                      DRW_DwgCmColor *color = nullptr);

bool parseR2007TableCellOverrides(DRW::Version version,
                                  bool autoCad2007Profile, dwgBuffer *buf,
                                  dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                                  DRW_TableCell& cell,
                                  bool& semanticComplete,
                                  std::vector<DRW_DwgSubrecordRange> *ranges,
                                  const TableDwgBounds& bounds);

bool parseR2007TableCell(DRW::Version version, bool autoCad2007Profile,
                         dwgBuffer *buf, dwgBuffer *strBuf,
                         dwgBuffer *hdlBuf, DRW_TableCell& cell,
                         bool& semanticComplete,
                         std::vector<DRW_DwgSubrecordRange> *ranges,
    const TableDwgBounds& bounds);

bool skipR2007TableOverrides(DRW::Version version, dwgBuffer *buf,
                             dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                             DRW_Table& table,
                             bool& semanticComplete,
                             std::vector<DRW_DwgSubrecordRange> *ranges,
                             const TableDwgBounds& bounds);

bool skipTableContentFormat(DRW::Version version, dwgBuffer *buf,
                            dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                            std::vector<DRW_DwgSubrecordRange> *ranges,
                            const TableDwgBounds& bounds);

bool skipTableCellStyle(DRW::Version version, dwgBuffer *buf,
                        dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                        std::int32_t& styleType,
                        bool& semanticComplete,
                        std::vector<DRW_DwgSubrecordRange> *ranges,
                        const TableDwgBounds& bounds);

bool isValidTableCellStyleId(DRW::Version version, std::int32_t styleId);

bool parseTableCell(DRW::Version version, dwgBuffer *buf, dwgBuffer *strBuf,
                    dwgBuffer *hdlBuf, DRW_TableCell& cell,
                    bool& semanticComplete,
                    std::vector<DRW_DwgSubrecordRange> *ranges,
                    const TableDwgBounds& bounds,
                    TableCadValueStringLayout stringLayout =
                        TableCadValueStringLayout::SpecificationTv);

bool projectTableMergedRanges(DRW_TableContent& content);

bool parseTableContent(DRW::Version version, dwgBuffer *buf, dwgBuffer *strBuf,
                       dwgBuffer *hdlBuf, DRW_TableContent& content,
                       bool& semanticComplete,
                       const TableDwgBounds& bounds,
                       TableCadValueStringLayout stringLayout =
                           TableCadValueStringLayout::SpecificationTv);

bool tableStreamHasOnlyZeroPadding(const dwgBuffer& stream,
                                   std::uint64_t endBit,
                                   std::uint64_t maxPaddingBits);

bool tableStreamHasBoundedOpaqueTail(const dwgBuffer& stream,
                                     std::uint64_t endBit,
                                     std::uint64_t maxTailBits);

bool tableHasWellFormedObservedBodyString(
        const DRW_TableContent& content);

bool tableHasBoundedNoBreakR2010Postamble(dwgBuffer& body,
                                          std::uint64_t bodyEndBit);

bool parseObservedAc1024TableContentForRawRetention(
        DRW::Version version, dwgBuffer *buf, dwgBuffer *strBuf,
        dwgBuffer *hdlBuf, const TableDwgBounds& bounds,
        dwgBuffer& parsedBody, dwgBuffer& parsedStrings,
        dwgBuffer& parsedHandles);

bool parseTableContentWithObservedAc1032Fallback(
        DRW::Version version, dwgBuffer *buf, dwgBuffer *strBuf,
        dwgBuffer *hdlBuf, DRW_TableContent& content,
        bool& semanticComplete, const TableDwgBounds& bounds,
        bool *usedObservedLayout = nullptr);

bool readLegacyTableGrid(dwgBuffer& body, dwgBuffer& handles,
                         std::uint64_t bodyEnd, std::uint64_t handleEnd,
                         DRW::Version version, std::uint32_t owner,
                         LegacyTableGrid& result);

} // namespace

#endif // DRW_ENTITIES_TABLE_DETAIL_DECL_H
