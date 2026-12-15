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
#include "drw_entities_table_detail.h"





namespace DwgTableContentAc1018Candidate {
bool inspect(const DRW_UnsupportedObject& raw,Result& result) noexcept {
    result=Result{};
    if (raw.m_version!=DRW::AC1018 || raw.m_isEntity || !raw.m_isCustomClass
        || !raw.m_hasClassDefinition || raw.m_hasDataStorage
        || raw.m_recordName!="TABLECONTENT" || raw.m_className!="AcDbTableContent"
        || raw.m_objectType<500 || raw.m_objectType>std::numeric_limits<std::uint16_t>::max()
        || raw.m_handle==0u || raw.m_rawBytes.empty() || raw.m_rawBytes.size()>65536u
        || raw.m_objectSize!=raw.m_rawBytes.size() || raw.m_bodyBitSize!=0u) return false;
    try {
        Result candidate;
        dwgBuffer body(raw.m_rawBytes.data(),raw.m_rawBytes.size(),nullptr);
        const std::uint64_t total=raw.m_rawBytes.size()*8u;
        candidate.classNumber=body.getObjType(DRW::AC1018);
        candidate.dataEndBit=body.getRawLong32();
        const dwgHandle self=body.getHandle();
        if (!body.isGood() || candidate.classNumber!=raw.m_objectType
            || candidate.dataEndBit>total || candidate.dataEndBit<currentDwgBit(&body)
            || self.rawCode!=0u || self.ref64!=raw.m_handle || self.size==0u) return false;
        candidate.handle=raw.m_handle;
        const auto eed=body.getBitShort();
        dwgBuffer reactorTag=body.forkIndependent();
        const auto tag=reactorTag.get2Bits();
        const auto reactors=body.getBitLong();
        const auto xdict=body.getBit();
        if (!body.isGood() || !reactorTag.isGood() || tag==3u || eed!=0u
            || reactors!=0 || xdict!=1u || currentDwgBit(&body)>candidate.dataEndBit)
            return false;
        dwgBuffer handles=body.forkIndependent();
        if (!handles.setPosition(candidate.dataEndBit>>3)) return false;
        handles.setBitPos(candidate.dataEndBit&7u);
        if (!handles.isGood() || currentDwgBit(&handles)!=candidate.dataEndBit) return false;
        const dwgHandle owner=handles.getHandle();
        if (!handles.isGood() || owner.rawCode!=4u || owner.size==0u
            || owner.ref64==0u || owner.ref64>std::numeric_limits<std::uint32_t>::max()
            || owner.ref64==candidate.handle) return false;
        candidate.parentHandle=static_cast<std::uint32_t>(owner.ref64);
        const bool commonValidated=drwDwgCommonLinkEvidenceValidated(raw.m_commonLinkEvidence);
        if (raw.m_commonHandleDataValidated!=commonValidated) return false;
        if (commonValidated && (raw.m_commonLinkEvidence!=DRW_DwgCommonLinkEvidence::Validated
            || raw.m_parentHandle!=candidate.parentHandle || raw.m_numReactors!=0
            || !raw.m_reactorHandles.empty() || raw.m_xDictFlag!=1u
            || raw.m_xDictHandle!=DRW::NoHandle)) return false;
        TableDwgBounds bounds;
        bounds.bodyEndBit=candidate.dataEndBit;
        bounds.stringEndBit=candidate.dataEndBit;
        bounds.handleEndBit=total;
        TableContentCandidateTrace trace{&candidate,0u,0u,true};
        struct TraceScope {
            TableContentCandidateTrace* previous;
            bool previousBodyStringProbe;
            explicit TraceScope(TableContentCandidateTrace& t) noexcept
                :previous(tableContentCandidateTrace),
                 previousBodyStringProbe(tableCadValueBodyStringProbe) {
                tableContentCandidateTrace=&t;
                tableCadValueBodyStringProbe=false;
            }
            ~TraceScope() {
                tableCadValueBodyStringProbe=previousBodyStringProbe;
                tableContentCandidateTrace=previous;
            }
        } scope(trace);
        bool semanticComplete=false;
        if (!parseTableContent(DRW::AC1018,&body,nullptr,&handles,
                candidate.content,semanticComplete,bounds)
            || !trace.valid || !body.isGood() || !handles.isGood()
            || currentDwgBit(&body)!=candidate.dataEndBit
            || candidate.content.m_columns.size()!=3u || candidate.content.m_rows.size()!=3u
            || candidate.textSpans.size()!=45u || candidate.handleSpans.size()!=51u)
            return false;
        for (const auto& row:candidate.content.m_rows) if (row.m_cells.size()!=3u) return false;
        std::size_t textStyles=0u,borders=0u,styles=0u;
        for (const auto& span:candidate.handleSpans) {
            if (span.role!=5u) return false;
            if (span.kind==HandleKind::TableStyle) {
                ++styles;
                if (span.reference==0u || span.reference>std::numeric_limits<std::uint32_t>::max()
                    || span.size==0u || span.reference!=candidate.content.m_tableStyleHandle) return false;
            } else {
                if (span.reference!=0u || span.size!=0u) return false;
                if (span.kind==HandleKind::TextStyle) ++textStyles; else ++borders;
            }
        }
        if (textStyles!=17u || borders!=33u || styles!=1u
            || candidate.handleSpans.back().kind!=HandleKind::TableStyle) return false;
        candidate.handleEndBit=currentDwgBit(&handles);
        if (candidate.handleEndBit>total || total-candidate.handleEndBit>=8u) return false;
        while (currentDwgBit(&handles)<total)
            if (handles.getBit()!=0u || !handles.isGood()) return false;
        candidate.workUnits=trace.workUnits;
        candidate.rawBody=raw.m_rawBytes;
        result=std::move(candidate);
        return true;
    } catch (...) {result=Result{};return false;}
}
}

namespace dwgHatchInternal {
bool readBoundaryHandles(
        dwgBuffer& handleBuffer, std::uint64_t handleEndBit,
        std::uint32_t baseHandle, const std::vector<std::uint32_t>& counts,
        const std::vector<std::shared_ptr<DRW_HatchLoop>>& loops) {
    return readDwgHatchBoundaryHandles(handleBuffer, handleEndBit, baseHandle,
                                       counts, loops);
}
}

void DRW_Insert::resetDwgState() {
    DRW_Point::resetDwgState();
    name.clear();
    m_dxfRetainedNameBytes = 0u;
    xscale = yscale = zscale = 1.0;
    angle = 0.0;
    colcount = rowcount = 1;
    colspace = rowspace = 0.0;
    attlist.clear();
    seqEndEntity.reset();
    blockRecH = dwgHandle{};
    seqendH = dwgHandle{};
    attribHandles.clear();
}

bool DRW_Insert::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    buf = &bodyProbe;
    if (!DRW_Entity::parseDwgCommon(version, buf, bs)
        || !bodyProbe.isGood())
        return fail();

    std::int32_t objCount = 0;
    std::vector<dwgHandle> parsedAttribHandles;
    DRW_DBG("\n************************** parsing insert/minsert *****************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedBasePoint;
    DRW_Coord parsedExtPoint;
    double parsedXScale = 1.0;
    double parsedYScale = 1.0;
    double parsedZScale = 1.0;
    double parsedAngle = 0.0;
    bool hasAttrib = false;

    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedBasePoint))
        return fail();
    DRW_DBG("insertion point: ");
    DRW_DBGPT(parsedBasePoint.x, parsedBasePoint.y, parsedBasePoint.z);
    DRW_DBG("\n");
    if (version < DRW::AC1015) {//14-
        if (!readBoundedBitDouble(*buf, bodyEndBit, parsedXScale)
            || !readBoundedBitDouble(*buf, bodyEndBit, parsedYScale)
            || !readBoundedBitDouble(*buf, bodyEndBit, parsedZScale))
            return fail();
    } else {
        if (!proxyEntityHasBits(*buf, bodyEndBit, 2))
            return fail();
        const std::uint8_t dataFlags = buf->get2Bits();
        if (!buf->isGood())
            return fail();
        if (dataFlags == 3) {
            //none default value 1,1,1
        } else if (dataFlags == 1) { //x default value 1, y & z use DD(1)
            if (!readBoundedDefaultDouble(*buf, bodyEndBit, 1.0,
                                           parsedYScale)
                || !readBoundedDefaultDouble(*buf, bodyEndBit, 1.0,
                                              parsedZScale))
                return fail();
        } else if (dataFlags == 2) {
            if (!readBoundedRawDouble(*buf, bodyEndBit, parsedXScale))
                return fail();
            parsedYScale = parsedZScale = parsedXScale;
        } else { //dataFlags == 0
            if (!readBoundedRawDouble(*buf, bodyEndBit, parsedXScale)
                || !readBoundedDefaultDouble(*buf, bodyEndBit, parsedXScale,
                                              parsedYScale)
                || !readBoundedDefaultDouble(*buf, bodyEndBit, parsedXScale,
                                              parsedZScale))
                return fail();
        }
    }
    if (!readBoundedBitDouble(*buf, bodyEndBit, parsedAngle)
        || !readBoundedExtrusion(*buf, bodyEndBit, false, parsedExtPoint)
        || !readBoundedBit(*buf, bodyEndBit, hasAttrib))
        return fail();
    DRW_DBG("scale : ");
    DRW_DBGPT(parsedXScale, parsedYScale, parsedZScale);
    DRW_DBG(", angle: "); DRW_DBG(parsedAngle);
    DRW_DBG("\nextrusion: ");
    DRW_DBGPT(parsedExtPoint.x, parsedExtPoint.y, parsedExtPoint.z);

    DRW_DBG("   has Attrib: "); DRW_DBG(hasAttrib);

    if (hasAttrib && version > DRW::AC1015) {//2004+
        if (!readBoundedBitLong(*buf, bodyEndBit, objCount)
            || !dwgSafety::validOwnedObjectCount(
                objCount, buf->numRemainingBytes())) {
            DRW_DBG("\nWARNING: Invalid INSERT owned-attribute count\n");
            return fail();
        }
        DRW_DBG("   objCount: "); DRW_DBG(objCount); DRW_DBG("\n");
    }
    int parsedColCount = 1;
    int parsedRowCount = 1;
    double parsedColSpace = 0.0;
    double parsedRowSpace = 0.0;
    if (oType == 8) {//entity are minsert
        std::uint16_t colCount = 0;
        std::uint16_t rowCount = 0;
        if (!readBoundedBitShort(*buf, bodyEndBit, colCount)
            || !readBoundedBitShort(*buf, bodyEndBit, rowCount)
            || !readBoundedBitDouble(*buf, bodyEndBit, parsedColSpace)
            || !readBoundedBitDouble(*buf, bodyEndBit, parsedRowSpace))
            return fail();
        parsedColCount = static_cast<int>(colCount);
        parsedRowCount = static_cast<int>(rowCount);
    }
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!finite(parsedBasePoint) || !finite(parsedExtPoint)
        || !std::isfinite(parsedXScale) || !std::isfinite(parsedYScale)
        || !std::isfinite(parsedZScale) || !std::isfinite(parsedAngle)
        || !std::isfinite(parsedColSpace) || !std::isfinite(parsedRowSpace))
        return fail();
    DRW_DBG("   Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = buf->forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit))
        return fail();
    dwgHandle parsedBlockRecH;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                              parsedBlockRecH))
        return fail();
    dwgHandle parsedSeqendH;
    DRW_DBG("BLOCK HEADER Handle: "); DRW_DBGHL(parsedBlockRecH.code, parsedBlockRecH.size, parsedBlockRecH.ref); DRW_DBG("\n");
    DRW_DBG("   Remaining bytes: "); DRW_DBG(handleProbe.numRemainingBytes()); DRW_DBG("\n");

    /*attribs follows*/
    if (hasAttrib) {
        const std::int32_t expectedCount =
            version < DRW::AC1018 ? 2 : objCount;
        if (!DRW::reserve(parsedAttribHandles, expectedCount))
            return fail();
        if (version < DRW::AC1018) {//2000-
            dwgHandle attH;
            if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                                      attH))
                return fail();
            DRW_DBG("first attrib Handle: "); DRW_DBGHL(attH.code, attH.size, attH.ref); DRW_DBG("\n");
            parsedAttribHandles.push_back(attH);
            if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                                      attH))
                return fail();
            DRW_DBG("second attrib Handle: "); DRW_DBGHL(attH.code, attH.size, attH.ref); DRW_DBG("\n");
            parsedAttribHandles.push_back(attH);
        } else {
            for (std::int32_t i=0; i < objCount; ++i){
                dwgHandle attH;
                if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0,
                                          false, attH))
                    return fail();
                DRW_DBG("attrib Handle #"); DRW_DBG(i); DRW_DBG(": "); DRW_DBGHL(attH.code, attH.size, attH.ref); DRW_DBG("\n");
                parsedAttribHandles.push_back(attH);
            }
        }
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                                  parsedSeqendH))
            return fail();
        DRW_DBG("seqendH Handle: "); DRW_DBGHL(parsedSeqendH.code, parsedSeqendH.size, parsedSeqendH.ref); DRW_DBG("\n");
    }
    DRW_DBG("   Remaining bytes: "); DRW_DBG(handleProbe.numRemainingBytes()); DRW_DBG("\n");

    if (!handleProbe.isGood())
        return fail();
    *sourceBuf = handleProbe;
    basePoint = parsedBasePoint;
    xscale = parsedXScale;
    yscale = parsedYScale;
    zscale = parsedZScale;
    angle = parsedAngle;
    extPoint = parsedExtPoint;
    colcount = parsedColCount;
    rowcount = parsedRowCount;
    colspace = parsedColSpace;
    rowspace = parsedRowSpace;
    blockRecH = parsedBlockRecH;
    seqendH = parsedSeqendH;
    attribHandles = std::move(parsedAttribHandles);
    //    RS crc;   //RS */
    return true;
}

void DRW_Table::resetDwgState() {
    DRW_Insert::resetDwgState();
    name.clear();
    xscale = yscale = zscale = 1.0;
    angle = 0.0;
    colcount = rowcount = 1;
    colspace = rowspace = 0.0;
    m_valueFlag = 0;
    m_horizontalDirection = DRW_Coord{0.0, 0.0, 0.0};
    m_hasSemanticContent = false;
    m_semanticContentComplete = false;
    m_dataVersion = 0;
    m_ownerBlockRecordHandle = 0;
    m_tableOverrideFlags = 0;
    m_borderColorOverrideFlags = 0;
    m_borderLineweightOverrideFlags = 0;
    m_borderVisibilityOverrideFlags = 0;
    m_flowDirection = 0;
    m_horizontalCellMargin = 0.0;
    m_verticalCellMargin = 0.0;
    m_tableRowHeightOverrides = {{0.0, 0.0, 0.0}};
    m_tableRowAlignmentOverrides = {{0, 0, 0}};
    m_tableRowTextStyleHandles = {{0u, 0u, 0u}};
    m_tableRowTextStyleNames = {{}};
    m_tableRowTextColors = {{DRW_DwgCmColor{}, DRW_DwgCmColor{},
                             DRW_DwgCmColor{}}};
    m_tableRowFillNone = {{false, false, false}};
    m_tableRowFillColors = {{DRW_DwgCmColor{}, DRW_DwgCmColor{},
                             DRW_DwgCmColor{}}};
    m_tableBorderColors.fill(DRW_DwgCmColor{});
    m_tableBorderLineweights.fill(0);
    m_tableBorderVisibilities.fill(0);
    m_hasTableBorderLineweightOverrides.fill(false);
    m_hasTableBorderVisibilityOverrides.fill(false);
    m_titleSuppressed = false;
    m_headerSuppressed = false;
    m_tableStyleHandle = 0;
    m_content = DRW_TableContent{};
    m_dxfSubclass = DxfSubclass::Entity;
    m_dxfRowsExpected = -1;
    m_dxfColumnsExpected = -1;
    m_dxfRowHeightsRead = 0;
    m_dxfColumnWidthsRead = 0;
    m_dxfNextCell = 0;
    m_dxfCurrentCell = -1;
    m_dxfInCellValue = false;
    m_dxfStructuredCellValue = false;
    m_dxfValueFields = 0u;
    m_dxfDataVersionRead = false;
    m_dxfTablePropertiesStarted = false;
    m_dxfCurrentCellAlignmentRead = false;
    m_dxfCurrentCellTextStyleRead = false;
    m_dxfCurrentCellTextHeightRead = false;
    m_dxfCurrentCellOverridesRead = 0u;
    m_dxfTableAlignmentOverridesRead = 0u;
    m_dxfTableRowTextStylesRead = 0u;
    m_dxfTableRowTextHeightsRead = 0u;
    m_dxfTableBorderLineweightReads.fill(0u);
    m_dxfTableBorderVisibilityReads.fill(0u);
    m_dxfTableRowTextColorsRead = 0u;
    m_dxfTableRowFillNoneRead = 0u;
    m_dxfTableRowFillColorsRead = 0u;
    m_dxfUnsupportedData = false;
    m_dxfAttributesExpected = -1;
    m_dxfAttributesRead = 0;
    m_dxfAttributesContentIndex = -1;
}

bool DRW_Table::encodeDwg(DRW::Version version, dwgBufferW *buf,
                          std::uint32_t bs, dwgBufferW *strBuf,
                          dwgBufferW *handleBuf) {
    return encodeDwgWithExtension(version, buf, bs, strBuf, handleBuf, false);
}

bool DRW_Table::encodeDwgWithExtension(DRW::Version version, dwgBufferW *buf,
                          std::uint32_t bs, dwgBufferW *strBuf,
                          dwgBufferW *handleBuf, bool allowExtensionDictionary) {
#if !LIBDXFRW_FULL_COMMON_HEADER
    if (allowExtensionDictionary && xDictHandle != 0u)
        return false;
#endif
    (void)bs;
    const auto zeroPoint = [](const DRW_Coord& point) {
        return point.x == 0.0 && point.y == 0.0 && point.z == 0.0;
    };
    const auto defaultColor = [](const DRW_DwgCmColor& color) {
        return color.method == 0u && color.flags == 0u && color.index == 0u
            && color.rgb24 == -1 && !color.hasRgbColor
            && color.colorName.empty() && color.bookName.empty()
            && color.sourceVersion == DRW::UNKNOWNV;
    };
    const auto equalsAsciiNoCase = [](const UTF8STRING& value,
                                      const char* expected) {
        const std::size_t length = std::strlen(expected);
        if (value.size() != length)
            return false;
        for (std::size_t i = 0u; i < length; ++i) {
            if (std::toupper(static_cast<unsigned char>(value[i]))
                != expected[i])
                return false;
        }
        return true;
    };
    const bool linetypeByLayer = lineType.empty()
        || equalsAsciiNoCase(lineType, "BYLAYER");
    const bool linetypeByBlock = equalsAsciiNoCase(lineType, "BYBLOCK");
    const bool linetypeContinuous = equalsAsciiNoCase(lineType, "CONTINUOUS");
    const bool builtInLinetype = linetypeByLayer || linetypeByBlock
        || linetypeContinuous;
    const bool validTableBlockName = name.size() >= 3u && name[0] == '*'
        && std::toupper(static_cast<unsigned char>(name[1])) == 'T';
    const int lineWeightCode = static_cast<int>(lWeight);
    const bool validLineWeight = lineWeightCode >= 0
        && (lineWeightCode <= 27
            || (lineWeightCode >= 29 && lineWeightCode <= 31));
    const bool hasTitleSuppressed = (m_tableOverrideFlags & 0x00000001u) != 0u;
    const bool hasHeaderSuppressed = (m_tableOverrideFlags & 0x00000002u) != 0u;
    const bool hasFlowDirection = (m_tableOverrideFlags & 0x00000004u) != 0u;
    const bool hasHorizontalCellMargin =
        (m_tableOverrideFlags & 0x00000008u) != 0u;
    const bool hasVerticalCellMargin =
        (m_tableOverrideFlags & 0x00000010u) != 0u;
    constexpr std::array<std::uint32_t, 3> rowAlignmentFlags = {{
        0x00004000u, 0x00008000u, 0x00010000u
    }};
    constexpr std::array<std::uint32_t, 3> rowTextColorFlags = {{
        0x00000020u, 0x00000040u, 0x00000080u
    }};
    constexpr std::array<std::uint32_t, 3> rowFillNoneFlags = {{
        0x00000100u, 0x00000200u, 0x00000400u
    }};
    constexpr std::array<std::uint32_t, 3> rowFillColorFlags = {{
        0x00000800u, 0x00001000u, 0x00002000u
    }};
    constexpr std::array<std::uint32_t, 3> rowTextHeightFlags = {{
        0x00100000u, 0x00200000u, 0x00400000u
    }};
    constexpr std::array<std::uint32_t, 3> rowTextStyleFlags = {{
        0x00020000u, 0x00040000u, 0x00080000u
    }};
    const auto validTableRowOverrides = [&]() {
        for (std::size_t i = 0u; i < rowAlignmentFlags.size(); ++i) {
            const bool hasTextColor =
                (m_tableOverrideFlags & rowTextColorFlags[i]) != 0u;
            const DRW_DwgCmColor& textColor = m_tableRowTextColors[i];
            if (hasTextColor ? !validDwgTableIndexColor(textColor)
                             : !defaultColor(textColor))
                return false;
            const bool hasFillNone =
                (m_tableOverrideFlags & rowFillNoneFlags[i]) != 0u;
            if (!hasFillNone && m_tableRowFillNone[i])
                return false;
            const bool hasFillColor =
                (m_tableOverrideFlags & rowFillColorFlags[i]) != 0u;
            const DRW_DwgCmColor& fillColor = m_tableRowFillColors[i];
            if (hasFillColor ? !validDwgTableIndexColor(fillColor)
                             : !defaultColor(fillColor))
                return false;
            const bool hasAlignment =
                (m_tableOverrideFlags & rowAlignmentFlags[i]) != 0u;
            const int alignment = m_tableRowAlignmentOverrides[i];
            if (hasAlignment ? (alignment < 1 || alignment > 9)
                             : alignment != 0)
                return false;
            const bool hasTextHeight =
                (m_tableOverrideFlags & rowTextHeightFlags[i]) != 0u;
            const double height = m_tableRowHeightOverrides[i];
            if (hasTextHeight ? !std::isfinite(height) : height != 0.0)
                return false;
            const bool hasTextStyle =
                (m_tableOverrideFlags & rowTextStyleFlags[i]) != 0u;
            const std::uint32_t textStyleHandle =
                m_tableRowTextStyleHandles[i];
            if (hasTextStyle
                    ? (textStyleHandle == 0u
                        || textStyleHandle == DRW::NoHandle)
                    : textStyleHandle != 0u)
                return false;
        }
        return true;
    };
    const auto validTableBorderColorOverrides = [&]() {
        for (std::size_t i = 0u; i < m_tableBorderColors.size(); ++i) {
            const bool selected =
                (m_borderColorOverrideFlags & (1u << i)) != 0u;
            const DRW_DwgCmColor& color = m_tableBorderColors[i];
            if (selected ? !validDwgTableIndexColor(color)
                         : !defaultColor(color))
                return false;
        }
        return true;
    };
    const auto validTableBorderOverrides = [&]() {
        for (std::size_t i = 0u; i < m_tableBorderLineweights.size(); ++i) {
            const bool hasLineweight =
                (m_borderLineweightOverrideFlags & (1u << i)) != 0u;
            if (hasLineweight
                    ? (!m_hasTableBorderLineweightOverrides[i]
                        || !validDwgTableLineweight(
                            m_tableBorderLineweights[i]))
                    : (m_hasTableBorderLineweightOverrides[i]
                        || m_tableBorderLineweights[i] != 0))
                return false;
            const bool hasVisibility =
                (m_borderVisibilityOverrideFlags & (1u << i)) != 0u;
            if (hasVisibility
                    ? (!m_hasTableBorderVisibilityOverrides[i]
                        || (m_tableBorderVisibilities[i] != 0
                            && m_tableBorderVisibilities[i] != 1))
                    : (m_hasTableBorderVisibilityOverrides[i]
                        || m_tableBorderVisibilities[i] != 0))
                return false;
        }
        return true;
    };
    const bool validTableScalarOverrides =
        (m_tableOverrideFlags & ~0x007FFFFFu) == 0u
        && validTableRowOverrides()
        && validTableBorderOverrides()
        && (hasTitleSuppressed || !m_titleSuppressed)
        && (m_headerSuppressed == hasHeaderSuppressed)
        && (hasFlowDirection
            ? (m_flowDirection == 0 || m_flowDirection == 1)
            : m_flowDirection == 0)
        && (hasHorizontalCellMargin
            ? (std::isfinite(m_horizontalCellMargin)
                && m_horizontalCellMargin >= 0.0)
            : m_horizontalCellMargin == 0.0)
        && (hasVerticalCellMargin
            ? (std::isfinite(m_verticalCellMargin)
                && m_verticalCellMargin >= 0.0)
            : m_verticalCellMargin == 0.0);
    if (version != DRW::AC1018 || buf == nullptr || strBuf != nullptr
        || eType != DRW::TABLE || oType < 500 || handle == 0
        || blockRecH.ref == 0
        || !validAc1018TableBlockRecordHandle(blockRecH)
        || !validTableBlockName
        || dwgLayerHandle() == 0u
        || ltFlags > 3u
        || (space != DRW::ModelSpace && space != DRW::PaperSpace)
        || (dwgLinetypeHandle() == 0u
            && (ltFlags == 3u || !builtInLinetype))
        || (dwgLinetypeHandle() != 0u && builtInLinetype)
        || (dwgLinetypeHandle() != 0u && ltFlags != 0u && ltFlags != 3u)
        || (ltFlags == 1u && !linetypeByBlock)
        || (ltFlags == 2u && !linetypeContinuous)
        || plotStyle < DRW::DefaultPlotStyle
        || !std::isfinite(ltypeScale) || ltypeScale <= 0.0
        || !validLineWeight
        || hasAcDbColorH != (acDbColorHandle != 0u)
        || color < 0 || color > 256
        || color24 < -1 || color24 > 0x00FFFFFF
        || (hasAcDbColorH && color24 >= 0)
        || (!hasAcDbColorH && !colorName.empty())
        || m_tableStyleHandle == 0 || !attribHandles.empty()
        || !attlist.empty()
        || (xDictHandle != 0u && !allowExtensionDictionary)
        || seqendH.code != 0u || seqendH.size != 0u
        || seqendH.rawCode != 0u || seqendH.ref != DRW::NoHandle
        || seqendH.ref64 != DRW::NoHandle || seqEndEntity != nullptr
        || colcount <= 0
        || static_cast<std::uint32_t>(colcount) > kMaxTableColumns
        || rowcount <= 0
        || static_cast<std::uint32_t>(rowcount) > kMaxTableRows
        || static_cast<std::uint32_t>(rowcount)
            > kMaxTableCells / static_cast<std::uint32_t>(colcount)
        || colspace != 0.0 || rowspace != 0.0 || !extData.empty()
        || !pendingAppIdResolutions.empty()
        || !pendingLayerRefResolutions.empty()
        || !dwgEedAppIdWriteRefs.empty() || !dwgEedLayerWriteRefs.empty()
        || !appData.empty()
        || !validAc1018TableProxyGraphics(*this)
        || reactorHandles.size() != 0u || dwgReactorCount() != 0
        || material != DRW::MaterialByLayer
        || shadow != DRW::CastAndReceieveShadows || shadowHandle != 0u
        || fullVisualStyleHandle != 0u || faceVisualStyleHandle != 0u
        || edgeVisualStyleHandle != 0u || hasDataStorageBinaryData()
        || hasDataStorageRecord || dataStorageHandle != 0u
        || !dataStorageHandleKey.empty() || !dataStorageData.empty()
        || dataStorageSegmentIndex != 0u || dataStorageSchemaIndex != 0u
        || hasDataStoragePayloadMarker
        || dataStoragePayloadMarkerOffset != 0u
        || dataStoragePayloadMarkerLength != 0u
        || !dataStoragePayloadMarkerSection.empty()
        || (m_ownerBlockRecordHandle != 0u
            && m_ownerBlockRecordHandle != blockRecH.ref)
        || m_dxfUnsupportedData || m_dxfInCellValue || m_dxfMergeFieldsInvalid
        || (m_hasSemanticContent && !m_semanticContentComplete)
        || m_dataVersion != 0 || !validLegacyTableValueFlag(m_valueFlag)
        || !validTableScalarOverrides
        || !validTableBorderColorOverrides()
        || std::any_of(m_tableRowTextStyleNames.cbegin(),
                       m_tableRowTextStyleNames.cend(),
                       [](const UTF8STRING& name) { return !name.empty(); })
        || m_content.m_columns.empty()
        || m_content.m_columns.size() > kMaxTableColumns
        || static_cast<std::size_t>(colcount) != m_content.m_columns.size()
        || m_content.m_rows.empty()
        || m_content.m_rows.size() > kMaxTableRows
        || static_cast<std::size_t>(rowcount) != m_content.m_rows.size()
        || !validAc1018TableCellMergeLayout(m_content.m_rows, true)
        || !validAc1018TableVirtualEdgeLayout(m_content.m_rows)
        || !m_content.m_fieldHandles.empty()
        || !m_content.m_mergedRanges.empty()
        || !validAc1018TableRetainedOverrideRanges(version, *this)
        || !m_content.m_name.empty() || !m_content.m_description.empty()
        || m_content.m_overrideStyleType != 4
        || (m_content.m_tableStyleHandle != 0u
            && m_content.m_tableStyleHandle != m_tableStyleHandle)
        || std::any_of(m_content.m_columns.cbegin(), m_content.m_columns.cend(),
            [](const DRW_TableColumn& column) {
                return !column.m_name.empty() || column.m_styleId != 0
                    || column.m_overrideStyleType != 3
                    || !std::isfinite(column.m_width)
                    || column.m_width <= 0.0;
            })
        || std::any_of(m_content.m_rows.cbegin(), m_content.m_rows.cend(),
            [&](const DRW_TableRow& row) {
                return row.m_styleId != 0 || row.m_overrideStyleType != 2
                    || row.m_cells.size() != m_content.m_columns.size();
            }))
        return false;

    constexpr std::uint32_t cellAlignmentFlag = 0x00000001u;
    constexpr std::uint32_t cellTextStyleFlag = 0x00000010u;
    constexpr std::uint32_t backgroundFillNoneFlag = 0x00000002u;
    constexpr std::uint32_t backgroundColorFlag = 0x00000004u;
    constexpr std::uint32_t contentColorFlag = 0x00000008u;
    constexpr std::array<std::uint32_t, 4> cellBorderColorFlags = {{
        0x00000040u, 0x00000080u, 0x00000100u, 0x00000200u
    }};
    constexpr std::array<std::uint32_t, 4> cellBorderLineweightFlags = {{
        0x00000400u, 0x00000800u, 0x00001000u, 0x00002000u
    }};
    constexpr std::array<std::uint32_t, 4> cellBorderVisibilityFlags = {{
        0x00004000u, 0x00008000u, 0x00010000u, 0x00020000u
    }};
    std::uint32_t supportedCellOverrideMask =
        cellAlignmentFlag | backgroundFillNoneFlag | backgroundColorFlag
        | contentColorFlag | cellTextStyleFlag | 0x00000020u;
    for (std::size_t edge = 0u; edge < cellBorderColorFlags.size(); ++edge)
        supportedCellOverrideMask |= cellBorderColorFlags[edge]
            | cellBorderLineweightFlags[edge]
            | cellBorderVisibilityFlags[edge];
    const auto isEncodableCell = [&](const DRW_TableCell& cell) {
        const bool hasCellTextHeightOverride =
            (cell.m_overrideFlags & 0x00000020u) != 0u;
        int expectedCellEdgeFlags = cell.m_virtualEdgeFlags;
        bool validCellBorderOverrides = true;
        for (std::size_t edge = 0u;
             edge < cellBorderColorFlags.size(); ++edge) {
            const DRW_TableBorder& border = cell.m_borders[edge];
            const bool hasColor =
                (cell.m_overrideFlags & cellBorderColorFlags[edge]) != 0u;
            const bool hasLineweight =
                (cell.m_overrideFlags & cellBorderLineweightFlags[edge]) != 0u;
            const bool hasVisibility =
                (cell.m_overrideFlags & cellBorderVisibilityFlags[edge]) != 0u;
            if (hasColor || hasLineweight || hasVisibility)
                expectedCellEdgeFlags |= 1 << edge;
            validCellBorderOverrides = validCellBorderOverrides
                && (hasColor
                    ? (border.m_colorRgb >= 0 && border.m_colorRgb <= 256
                        && border.m_colorMethod == 0u)
                    : (border.m_colorRgb == -1 && border.m_colorMethod == 0u))
                && (hasLineweight
                    ? (border.m_lineWeight >= 0 && border.m_lineWeight <= 211
                        && isValidTableLineWeight(border.m_lineWeight))
                    : border.m_lineWeight == 0)
                && (hasVisibility
                    ? border.m_hasDxfVisibility
                    : (border.m_visible && !border.m_hasDxfVisibility));
        }
        for (std::size_t edge = cellBorderColorFlags.size();
             edge < cell.m_borders.size(); ++edge) {
            const DRW_TableBorder& border = cell.m_borders[edge];
            validCellBorderOverrides = validCellBorderOverrides
                && border.m_lineWeight == 0 && border.m_visible
                && border.m_colorRgb == -1 && border.m_colorMethod == 0u
                && !border.m_hasDxfVisibility;
        }
        const bool validCellOverrides =
            (cell.m_overrideFlags & ~supportedCellOverrideMask) == 0u
            && ((cell.m_overrideFlags & cellAlignmentFlag) != 0u
                ? (cell.m_textAlignment >= 1 && cell.m_textAlignment <= 9)
                : cell.m_textAlignment == 0)
            && (((cell.m_overrideFlags & backgroundFillNoneFlag) != 0u)
                || !cell.m_backgroundEnabled)
            && (((cell.m_overrideFlags & backgroundColorFlag) != 0u)
                ? (cell.m_fillColorRgb >= 0 && cell.m_fillColorRgb <= 256
                    && cell.m_fillColorMethod == 0u)
                : (cell.m_fillColorRgb == -1
                    && cell.m_fillColorMethod == 0u))
            && (((cell.m_overrideFlags & contentColorFlag) != 0u)
                ? (cell.m_textColorRgb >= 0 && cell.m_textColorRgb <= 256
                    && cell.m_textColorMethod == 0u)
                : (cell.m_textColorRgb == -1
                    && cell.m_textColorMethod == 0u))
            && (((cell.m_overrideFlags & cellTextStyleFlag) != 0u)
                ? cell.m_textStyleOverrideHandle != 0u
                : cell.m_textStyleOverrideHandle == 0u)
            && (hasCellTextHeightOverride
                ? (std::isfinite(cell.m_textHeight) && cell.m_textHeight > 0.0)
                : cell.m_textHeight == 0.0)
            && validCellBorderOverrides
            && cell.m_edgeFlags == expectedCellEdgeFlags;
        return cell.m_type == 1 && cell.m_edgeFlags >= 0
            && cell.m_edgeFlags <= 15
            && !cell.m_autoFit
            && std::isfinite(cell.m_rotation) && cell.m_rotation == 0.0
            && cell.m_valueHandle == 0u && cell.m_textStyleHandle == 0u
            && cell.m_styleId == 0
            && cell.m_blockHandle == 0u && cell.m_attributes.empty()
            && cell.m_flags == 0 && cell.m_overrideStyleType == 1
            && cell.m_toolTip.empty() && cell.m_textStyleName.empty()
            && !cell.m_hasLinkedData && cell.m_dataLinkHandle == 0u
            && cell.m_linkedDataRowCount == 0
            && cell.m_linkedDataColumnCount == 0
            && cell.m_linkedDataUnknown == 0 && cell.m_blockScale == 1.0
            && cell.m_width == 0.0 && cell.m_height == 0.0
            && cell.m_geometryFlags == 0u && cell.m_geometryHandle == 0u
            && cell.m_geometryRecordFlags == 0u
            && zeroPoint(cell.m_geometryTopLeft)
            && zeroPoint(cell.m_geometryCenter)
            && cell.m_contentWidth == 0.0 && cell.m_contentHeight == 0.0
            && cell.m_geometryWidth == 0.0 && cell.m_geometryHeight == 0.0
            && validCellOverrides && cell.m_virtualEdgeFlags >= 0
            && cell.m_virtualEdgeFlags <= 15
            && cell.m_contents.size() == 1u
            && cell.m_contents.front().m_type == 1
            && cell.m_contents.front().m_handle == 0u
            && cell.m_contents.front().m_value.m_formatFlags == 0
            && (cell.m_contents.front().m_value.m_dataType == 0
                || cell.m_contents.front().m_value.m_dataType == 4)
            && cell.m_contents.front().m_value.m_dataSize == 0u
            && cell.m_contents.front().m_value.m_unitType == 0
            && cell.m_contents.front().m_value.m_formatString.empty()
            && cell.m_contents.front().m_value.m_valueString.empty()
            && cell.m_contents.front().m_value.m_handle == 0u
            && cell.m_contents.front().m_value.m_rawData.empty()
            && (cell.m_contents.front().m_value.m_value.type()
                    != DRW_Variant::STRING
                || cell.m_contents.front().m_value.m_value.stringEquals(
                    cell.m_contents.front().m_text))
            && (cell.m_contents.front().m_value.m_value.type()
                    == DRW_Variant::INVALID
                || cell.m_contents.front().m_value.m_value.type()
                    == DRW_Variant::STRING)
            && cell.m_contents.front().m_text.size() <= kMaxTableStringBytes;
    };
    if (std::any_of(m_content.m_rows.cbegin(), m_content.m_rows.cend(),
            [&](const DRW_TableRow& row) {
                return !std::isfinite(row.m_height) || row.m_height <= 0.0
                    || std::any_of(row.m_cells.cbegin(), row.m_cells.cend(),
                        [&](const DRW_TableCell& cell) {
                            return !isEncodableCell(cell);
                        });
            })
        || thickness != 0.0 || xAxisAngle != 0.0
        || !std::isfinite(basePoint.x) || !std::isfinite(basePoint.y)
        || !std::isfinite(basePoint.z) || !std::isfinite(xscale)
        || !std::isfinite(yscale) || !std::isfinite(zscale)
        || !std::isfinite(angle) || !std::isfinite(extPoint.x)
        || !std::isfinite(extPoint.y) || !std::isfinite(extPoint.z)
        || !std::isfinite(m_horizontalDirection.x)
        || !std::isfinite(m_horizontalDirection.y)
        || !std::isfinite(m_horizontalDirection.z))
        return false;

    // encodeDwgCommon derives these cached fields as it writes the header.
    // Keep caller-visible TABLE state unchanged if a later body/handle write
    // fails; successful encoding retains the derived values as before.
    struct CommonFlagRollback {
        std::uint8_t& ltFlags;
        std::uint8_t& plotFlags;
        std::uint8_t& materialFlag;
        std::uint8_t& shadowFlag;
        std::uint8_t& hasFullVisualStyle;
        std::uint8_t& hasFaceVisualStyle;
        std::uint8_t& hasEdgeVisualStyle;
        std::uint8_t originalLtFlags;
        std::uint8_t originalPlotFlags;
        std::uint8_t originalMaterialFlag;
        std::uint8_t originalShadowFlag;
        std::uint8_t originalHasFullVisualStyle;
        std::uint8_t originalHasFaceVisualStyle;
        std::uint8_t originalHasEdgeVisualStyle;
        bool committed = false;

        explicit CommonFlagRollback(DRW_Table& table)
            : ltFlags(table.ltFlags), plotFlags(table.plotFlags),
              materialFlag(table.materialFlag), shadowFlag(table.shadowFlag),
              hasFullVisualStyle(table.hasFullVisualStyle),
              hasFaceVisualStyle(table.hasFaceVisualStyle),
              hasEdgeVisualStyle(table.hasEdgeVisualStyle),
              originalLtFlags(table.ltFlags),
              originalPlotFlags(table.plotFlags),
              originalMaterialFlag(table.materialFlag),
              originalShadowFlag(table.shadowFlag),
              originalHasFullVisualStyle(table.hasFullVisualStyle),
              originalHasFaceVisualStyle(table.hasFaceVisualStyle),
              originalHasEdgeVisualStyle(table.hasEdgeVisualStyle) {}

        ~CommonFlagRollback() {
            if (!committed) {
                ltFlags = originalLtFlags;
                plotFlags = originalPlotFlags;
                materialFlag = originalMaterialFlag;
                shadowFlag = originalShadowFlag;
                hasFullVisualStyle = originalHasFullVisualStyle;
                hasFaceVisualStyle = originalHasFaceVisualStyle;
                hasEdgeVisualStyle = originalHasEdgeVisualStyle;
            }
        }
    } commonFlagRollback(*this);

    dwgBufferW stagedBody;
    dwgBufferW stagedHandles;
    dwgBufferW *handles = &stagedBody;
    if (handleBuf != nullptr && handleBuf != buf)
        handles = &stagedHandles;

    try {
        stagedBody = *buf;
        if (handleBuf != nullptr && handleBuf != buf)
            stagedHandles = *handleBuf;

        if (!encodeDwgCommon(version, &stagedBody))
            return false;
        stagedBody.put3BitDouble(basePoint);
        if (sameStoredDouble(xscale, 1.0) && sameStoredDouble(yscale, 1.0)
            && sameStoredDouble(zscale, 1.0)) {
            stagedBody.put2Bits(3);
        } else if (sameStoredDouble(xscale, yscale)
                   && sameStoredDouble(yscale, zscale)) {
            stagedBody.put2Bits(2);
            stagedBody.putRawDouble(xscale);
        } else if (sameStoredDouble(xscale, 1.0)) {
            stagedBody.put2Bits(1);
            stagedBody.putDefaultDouble(1.0, yscale);
            stagedBody.putDefaultDouble(1.0, zscale);
        } else {
            stagedBody.put2Bits(0);
            stagedBody.putRawDouble(xscale);
            stagedBody.putDefaultDouble(xscale, yscale);
            stagedBody.putDefaultDouble(xscale, zscale);
        }
        stagedBody.putBitDouble(angle);
        stagedBody.putExtrusion(extPoint, false);
        stagedBody.putBit(false); // this bounded profile excludes owned ATTRIBs

        stagedBody.putBitShort(static_cast<std::uint16_t>(m_valueFlag));
        stagedBody.put3BitDouble(m_horizontalDirection);
        stagedBody.putBitLong(colcount);
        stagedBody.putBitLong(rowcount);
        for (const DRW_TableColumn& column : m_content.m_columns)
            stagedBody.putBitDouble(column.m_width);
        for (const DRW_TableRow& row : m_content.m_rows)
            stagedBody.putBitDouble(row.m_height);
        for (const DRW_TableRow& row : m_content.m_rows) {
            for (const DRW_TableCell& cell : row.m_cells) {
                const bool hasCellTextHeightOverride =
                    (cell.m_overrideFlags & 0x00000020u) != 0u;
                stagedBody.putBitShort(
                    static_cast<std::uint16_t>(cell.m_type));
                stagedBody.putRawChar8(
                    static_cast<std::uint8_t>(cell.m_edgeFlags));
                stagedBody.putBit(cell.m_isMerged);
                stagedBody.putBit(false); // no auto-fit
                stagedBody.putBitLong(cell.m_mergedWidth);
                stagedBody.putBitLong(cell.m_mergedHeight);
                stagedBody.putBitDouble(cell.m_rotation);
                stagedBody.putVariableText(
                    version, cell.m_contents.front().m_text);
                // The physical ODA AC1018 TABLE peer carries an empty
                // override record on populated text cells: has-overrides=1,
                // flags=0, virtual-edge-flags=0. Blank merged cells omit it.
                // Reproduce that bounded profile while retaining selected
                // nonzero override records on generated models.
                const bool hasOverrideRecord = cell.m_overrideFlags != 0u
                    || cell.m_virtualEdgeFlags != 0u
                    || !cell.m_contents.front().m_text.empty();
                stagedBody.putBit(hasOverrideRecord);
                if (hasOverrideRecord) {
                    stagedBody.putBitLong(
                        static_cast<std::int32_t>(cell.m_overrideFlags));
                    stagedBody.putRawChar8(
                        static_cast<std::uint8_t>(cell.m_virtualEdgeFlags));
                    if ((cell.m_overrideFlags & cellAlignmentFlag) != 0u)
                        stagedBody.putRawShort16(
                            static_cast<std::uint16_t>(cell.m_textAlignment));
                    if ((cell.m_overrideFlags & backgroundFillNoneFlag) != 0u)
                        // ODA §20.4.96.1 calls this DWG value "fill none";
                        // the public model stores DXF's enabled polarity.
                        stagedBody.putBit(!cell.m_backgroundEnabled);
                    if ((cell.m_overrideFlags & backgroundColorFlag) != 0u)
                        stagedBody.putCmColor(
                            version,
                            static_cast<std::uint16_t>(cell.m_fillColorRgb));
                    if ((cell.m_overrideFlags & contentColorFlag) != 0u)
                        stagedBody.putCmColor(
                            version,
                            static_cast<std::uint16_t>(cell.m_textColorRgb));
                    if (hasCellTextHeightOverride)
                        stagedBody.putBitDouble(cell.m_textHeight);
                    for (std::size_t edge = 0u;
                         edge < cellBorderColorFlags.size(); ++edge) {
                        const DRW_TableBorder& border = cell.m_borders[edge];
                        if ((cell.m_overrideFlags
                             & cellBorderColorFlags[edge]) != 0u)
                            stagedBody.putCmColor(
                                version,
                                static_cast<std::uint16_t>(border.m_colorRgb));
                        if ((cell.m_overrideFlags
                             & cellBorderLineweightFlags[edge]) != 0u)
                            stagedBody.putBitShort(
                                static_cast<std::uint16_t>(
                                    border.m_lineWeight));
                        if ((cell.m_overrideFlags
                             & cellBorderVisibilityFlags[edge]) != 0u)
                            stagedBody.putBitShort(
                                border.m_visible ? 1u : 0u);
                    }
                }
            }
        }
        stagedBody.putBit(m_tableOverrideFlags != 0u);
        if (m_tableOverrideFlags != 0u) {
            stagedBody.putBitLong(
                static_cast<std::int32_t>(m_tableOverrideFlags));
            // ODA v5.4.1 §20.4.96.1 defines this pre-R24 scalar prefix.
            if (hasTitleSuppressed)
                stagedBody.putBit(m_titleSuppressed);
            // Header suppression is implicit true when bit 0x02 is set.
            if (hasFlowDirection)
                stagedBody.putBitShort(
                    static_cast<std::uint16_t>(m_flowDirection));
            if (hasHorizontalCellMargin)
                stagedBody.putBitDouble(m_horizontalCellMargin);
            if (hasVerticalCellMargin)
                stagedBody.putBitDouble(m_verticalCellMargin);
            for (std::size_t i = 0u; i < rowTextColorFlags.size(); ++i) {
                if ((m_tableOverrideFlags & rowTextColorFlags[i]) != 0u) {
                    const DRW_DwgCmColor& color = m_tableRowTextColors[i];
                    stagedBody.putCmColor(
                        version, color.method, color.index, color.rgb24,
                        color.colorName, color.bookName, strBuf);
                }
            }
            for (std::size_t i = 0u; i < rowFillNoneFlags.size(); ++i) {
                if ((m_tableOverrideFlags & rowFillNoneFlags[i]) != 0u)
                    stagedBody.putBit(m_tableRowFillNone[i]);
            }
            for (std::size_t i = 0u; i < rowFillColorFlags.size(); ++i) {
                if ((m_tableOverrideFlags & rowFillColorFlags[i]) != 0u) {
                    const DRW_DwgCmColor& color = m_tableRowFillColors[i];
                    stagedBody.putCmColor(
                        version, color.method, color.index, color.rgb24,
                        color.colorName, color.bookName, strBuf);
                }
            }
            // ODA §20.4.96.1: title/header/data alignments precede the
            // corresponding row text heights in the inline body. Text-style
            // references are written in the parallel handle stream below.
            for (std::size_t i = 0u; i < rowAlignmentFlags.size(); ++i) {
                if ((m_tableOverrideFlags & rowAlignmentFlags[i]) != 0u)
                    stagedBody.putBitShort(static_cast<std::uint16_t>(
                        m_tableRowAlignmentOverrides[i]));
            }
            for (std::size_t i = 0u; i < rowTextHeightFlags.size(); ++i) {
                if ((m_tableOverrideFlags & rowTextHeightFlags[i]) != 0u)
                    stagedBody.putBitDouble(m_tableRowHeightOverrides[i]);
            }
        }
        const bool hasBorderColorOverrides = m_borderColorOverrideFlags != 0u;
        stagedBody.putBit(hasBorderColorOverrides);
        if (hasBorderColorOverrides) {
            stagedBody.putBitLong(static_cast<std::int32_t>(
                m_borderColorOverrideFlags));
            for (std::size_t i = 0u; i < m_tableBorderColors.size(); ++i) {
                if ((m_borderColorOverrideFlags & (1u << i)) != 0u) {
                    const DRW_DwgCmColor& color = m_tableBorderColors[i];
                    stagedBody.putCmColor(
                        version, color.method, color.index, color.rgb24,
                        color.colorName, color.bookName, strBuf);
                }
            }
        }
        const bool hasBorderLineweightOverrides =
            m_borderLineweightOverrideFlags != 0u;
        stagedBody.putBit(hasBorderLineweightOverrides);
        if (hasBorderLineweightOverrides) {
            stagedBody.putBitLong(static_cast<std::int32_t>(
                m_borderLineweightOverrideFlags));
            for (std::size_t i = 0u; i < m_tableBorderLineweights.size(); ++i) {
                if ((m_borderLineweightOverrideFlags & (1u << i)) != 0u)
                    stagedBody.putBitShort(static_cast<std::uint16_t>(
                        m_tableBorderLineweights[i]));
            }
        }
        const bool hasBorderVisibilityOverrides =
            m_borderVisibilityOverrideFlags != 0u;
        stagedBody.putBit(hasBorderVisibilityOverrides);
        if (hasBorderVisibilityOverrides) {
            stagedBody.putBitLong(static_cast<std::int32_t>(
                m_borderVisibilityOverrideFlags));
            for (std::size_t i = 0u; i < m_tableBorderVisibilities.size(); ++i) {
                if ((m_borderVisibilityOverrideFlags & (1u << i)) != 0u)
                    stagedBody.putBitShort(static_cast<std::uint16_t>(
                        m_tableBorderVisibilities[i]));
            }
        }

        dwgBufferW *const entityHandles = handleBuf == nullptr
            ? nullptr : handles;
        if (!encodeDwgEntHandle(version, &stagedBody, entityHandles))
            return false;
        putHardPointerHandle(handles, blockRecH.ref);
        putHardPointerHandle(handles, m_tableStyleHandle);
        for (const DRW_TableRow& row : m_content.m_rows) {
            for (const DRW_TableCell& cell : row.m_cells) {
                putDwgReference(handles, 0, 0u); // no text-style/value handle
                if ((cell.m_overrideFlags & cellTextStyleFlag) != 0u)
                    putHardPointerHandle(handles,
                                         cell.m_textStyleOverrideHandle);
            }
        }
        for (std::size_t i = 0u; i < rowTextStyleFlags.size(); ++i) {
            if ((m_tableOverrideFlags & rowTextStyleFlags[i]) != 0u)
                putHardPointerHandle(handles, m_tableRowTextStyleHandles[i]);
        }
        if (!stagedBody.isGood() || !handles->isGood())
            return false;
    } catch (...) {
        return false;
    }

    buf->swap(stagedBody);
    if (handleBuf != nullptr && handleBuf != buf)
        handleBuf->swap(stagedHandles);
    commonFlagRollback.committed = true;
    return true;
}

bool DRW_Table::parseDwg(DRW::Version version, dwgBuffer *buf,
                         std::uint32_t bs) {
    // Keep the direct codec entry point available for explicit legacy-layout
    // vectors. The file reader uses parseDwgWithR21Profile after classifying
    // source metadata, and is the only path that can select an unknown profile.
    return parseDwgWithR21Profile(version, buf, bs, true, true);
}

bool DRW_Table::parseDwgWithR21Profile(DRW::Version version, dwgBuffer *buf,
                                       std::uint32_t bs,
                                       bool autoCad2007Profile,
                                       bool legacyGridRequested) {
    resetDwgState();
    auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        resetDwgState();
        return false;
    };
    if (buf == nullptr || version < DRW::AC1012)
        return fail();

    dwgBuffer *sourceBuf = buf;
    dwgBuffer bodyProbe = buf->forkIndependent();
    buf = &bodyProbe;
    auto commit = [&]() {
        *sourceBuf = bodyProbe;
        return true;
    };

    dwgBuffer sBuff = bodyProbe.forkIndependent();
    dwgBuffer *sBuf = &sBuff;
    bool ret = DRW_Entity::parseDwg(version, buf, sBuf, bs);
    if (!ret)
        return fail();

    DRW_DBG("\n************************** parsing table *****************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedBasePoint;
    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedBasePoint))
        return fail();

    double parsedXScale = 1.0;
    double parsedYScale = 1.0;
    double parsedZScale = 1.0;
    std::uint8_t dataFlags = 0;
    if (version < DRW::AC1015) {
        // ODA v5.4.1 §20.4.96.1: R13/R14 use three BD scale fields,
        // not the R2000+ two-bit scale selector and DD payload.
        if (!readBoundedBitDouble(*buf, bodyEndBit, parsedXScale)
            || !readBoundedBitDouble(*buf, bodyEndBit, parsedYScale)
            || !readBoundedBitDouble(*buf, bodyEndBit, parsedZScale))
            return fail();
    } else {
        if (!proxyEntityHasBits(*buf, bodyEndBit, 2))
            return fail();
        dataFlags = buf->get2Bits();
        if (!buf->isGood())
            return fail();
        if (dataFlags == 3) {
            // default scale 1,1,1
        } else if (dataFlags == 1) {
            if (!readBoundedDefaultDouble(*buf, bodyEndBit, parsedXScale,
                                          parsedYScale)
                || !readBoundedDefaultDouble(*buf, bodyEndBit, parsedXScale,
                                             parsedZScale))
                return fail();
        } else if (dataFlags == 2) {
            if (!readBoundedRawDouble(*buf, bodyEndBit, parsedXScale))
                return fail();
            parsedYScale = parsedZScale = parsedXScale;
        } else {
            if (!readBoundedRawDouble(*buf, bodyEndBit, parsedXScale)
                || !readBoundedDefaultDouble(*buf, bodyEndBit, parsedXScale,
                                              parsedYScale)
                || !readBoundedDefaultDouble(*buf, bodyEndBit, parsedXScale,
                                             parsedZScale))
                return fail();
        }
    }

    double parsedAngle = 0.0;
    DRW_Coord parsedExtPoint;
    if (!readBoundedBitDouble(*buf, bodyEndBit, parsedAngle)
        || !readBoundedExtrusion(*buf, bodyEndBit, false, parsedExtPoint))
        return fail();

    if (!sBuf->isGood())
        return fail();

    std::int32_t objCount = 0;
    bool hasAttrib = false;
    if (!readBoundedBit(*buf, bodyEndBit, hasAttrib))
        return fail();
    if (hasAttrib && version > DRW::AC1015) {
        if (!readBoundedBitLong(*buf, bodyEndBit, objCount)
            || !dwgSafety::validOwnedObjectCount(
                objCount, buf->numRemainingBytes())) {
            DRW_DBG("\nWARNING: Invalid TABLE owned-attribute count\n");
            return fail();
        }
    }

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer hBuff = buf->forkIndependent();
    if (version <= DRW::AC1018) {
        // R2000/R2004: parseDwgEntHandle only re-seeks to the handle stream
        // for version > AC1018 (2007+ string area).  For the legacy versions
        // seek the snapshot to the handle-stream start (objSize is the
        // bit offset of the handle stream, RL field read in
        // DRW_Entity::parseDwg) or every handle below reads mid-DATA garbage.
        if (!hBuff.setPosition(objSize >> 3))
            return fail();
        hBuff.setBitPos(objSize & 7);
    }
    ret = DRW_Entity::parseDwgEntHandle(version, &hBuff, true,
                                        handleEndBit);
    if (!ret)
        return fail();
    dwgHandle parsedBlockRecH;
    const std::uint32_t blockRecordHandleBase =
        version < DRW::AC1015 ? handle : 0u;
    if (!readBoundedDwgHandleWithRole(
            hBuff, handleEndBit, blockRecordHandleBase,
            DwgHandleReferenceRole::HardPointer, parsedBlockRecH))
        return fail();

    std::vector<dwgHandle> parsedAttribHandles;
    dwgHandle parsedSeqendH;

    if (hasAttrib) {
        const bool legacyEndpoints = version <= DRW::AC1015;
        const std::int32_t attributeCount = legacyEndpoints ? 2 : objCount;
        if (!DRW::reserve(parsedAttribHandles, attributeCount))
            return fail();
        for (std::int32_t i = 0; i < attributeCount; ++i) {
            dwgHandle attribHandle;
            if (legacyEndpoints
                    ? !readBoundedDwgHandleWithRole(
                          hBuff, handleEndBit, handle,
                          DwgHandleReferenceRole::SoftPointer, attribHandle)
                    : !readBoundedDwgHandle(hBuff, handleEndBit, 0, false,
                                            attribHandle))
                return fail();
            parsedAttribHandles.push_back(attribHandle);
        }
        if (legacyEndpoints
                && ((parsedAttribHandles[0].ref == DRW::NoHandle)
                    != (parsedAttribHandles[1].ref == DRW::NoHandle)))
            return fail();
        if (legacyEndpoints
                ? !readBoundedDwgHandleWithRole(
                      hBuff, handleEndBit, handle,
                      DwgHandleReferenceRole::HardOwner, parsedSeqendH)
                : !readBoundedDwgHandle(hBuff, handleEndBit, 0, false,
                                        parsedSeqendH))
            return fail();
        if (legacyEndpoints && parsedSeqendH.ref == DRW::NoHandle)
            return fail();
    }

    if (!hBuff.isGood())
        return fail();

    blockRecH = parsedBlockRecH;
    seqendH = parsedSeqendH;
    attribHandles = std::move(parsedAttribHandles);
    basePoint = parsedBasePoint;
    xscale = parsedXScale;
    yscale = parsedYScale;
    zscale = parsedZScale;
    angle = parsedAngle;
    extPoint = parsedExtPoint;

    if (version < DRW::AC1015) {
        // Preserve the INSERT-like prefix if an optional grid field is
        // unknown. Only a complete, bounded grid is published; cell data
        // remains unqualified and is retained in the raw source peer.
        m_hasSemanticContent = true;
        m_semanticContentComplete = false;
        if (!legacyGridRequested)
            return commit();
        dwgBuffer gridBody = buf->forkIndependent();
        dwgBuffer gridHandles = hBuff.forkIndependent();
        LegacyTableGrid grid;
        if (readLegacyTableGrid(gridBody, gridHandles, bodyEndBit,
                                handleEndBit, version, handle, grid)) {
            m_valueFlag = grid.valueFlag;
            m_horizontalDirection = grid.horizontalDirection;
            // These inherited fields describe MINSERT repetition, not grid
            // dimensions. Leave them at one for the 2D INSERT fallback.
            m_tableStyleHandle = grid.content.m_tableStyleHandle;
            m_content = std::move(grid.content);
            *buf = gridBody;
        }
        return commit();
    }

    if (version == DRW::AC1021 && !autoCad2007Profile) {
        // AC1021 also covers AutoCAD 2008/2009, whose changed cell schema is
        // unresolved in ODA §20.4.96.1. Keep the INSERT geometry and common
        // links for 2D consumers; leave the TABLE body on its raw fallback.
        m_hasSemanticContent = true;
        m_semanticContentComplete = false;
        return commit();
    }

    if (version >= DRW::AC1024) {
        // ODA v5.4.1 §20.4.96.2 documents these R2010+ fields as unknown
        // and gives their defaults. Do not project a non-default prefix as
        // complete TABLE semantics until its meaning is established.
        std::uint8_t unknownTablePrefix = 0;
        if (!readBoundedRawChar8(*buf, bodyEndBit, unknownTablePrefix))
            return fail();
        std::uint32_t unknownSoftPointerRef = 0u;
        if (!readBoundedDwgSoftPointer(
                hBuff, handleEndBit, handle, unknownSoftPointerRef))
            return fail();
        std::int32_t unknownContentFlag = 0;
        if (!readBoundedBitLong(*buf, bodyEndBit, unknownContentFlag))
            return fail();
        bool unknownR2010Flag = true;
        std::int32_t unknownR2013Flag = 0;
        if (version >= DRW::AC1027) {
            if (!readBoundedBitLong(*buf, bodyEndBit, unknownR2013Flag))
                return fail();
        } else {
            if (!readBoundedBit(*buf, bodyEndBit, unknownR2010Flag))
                return fail();
        }

        if (!buf->isGood() || !hBuff.isGood())
            return fail();

        m_hasSemanticContent = true;
        if (unknownTablePrefix != 0u || unknownSoftPointerRef != 0u
            || unknownContentFlag != 0 || !unknownR2010Flag
            || unknownR2013Flag != 0) {
            m_semanticContentComplete = false;
            return commit();
        }
        // TABLECONTENT is an optional semantic tail. Decode it on independent
        // cursors so a newer/partially supported cell variant cannot poison the
        // already validated entity prefix and common handle stream.
        dwgBuffer contentBuf = buf->forkIndependent();
        dwgBuffer contentStringBuf = sBuf->forkIndependent();
        dwgBuffer contentHandleBuf = hBuff.forkIndependent();
        TableDwgBounds tableBounds;
        tableBounds.bodyEndBit = tableBodyEndBit(version, sBuf, objSize);
        if (version > DRW::AC1021) {
            std::uint64_t stringStartBit = 0;
            if (!contentStringBuf.getR2007StringStreamBounds(
                    objSize, stringStartBit, tableBounds.stringEndBit))
                return fail();
        } else {
            tableBounds.stringEndBit = proxyEntityEndBit(contentStringBuf, 0);
        }
        tableBounds.handleEndBit = handleEndBit;
        DRW_TableContent parsedContent;
        bool parsedSemanticComplete = false;
        bool usedObservedAc1032Layout = false;
        bool usedObservedAc1024RawOnlyLayout = false;
        const bool traceAc1032TableContent = version == DRW::AC1032
            && DRW_DBGGL == DRW_dbg::Level::Debug;
        bool parsedContentComplete = false;
        {
            TableContentObjectHandleTraceScope traceScope(
                traceAc1032TableContent);
            parsedContentComplete = parseTableContentWithObservedAc1032Fallback(
                version, &contentBuf, &contentStringBuf, &contentHandleBuf,
                parsedContent, parsedSemanticComplete, tableBounds,
                &usedObservedAc1032Layout);
        }
        if (!parsedContentComplete && version == DRW::AC1024) {
            dwgBuffer observedBody = contentBuf;
            dwgBuffer observedStrings = contentStringBuf;
            dwgBuffer observedHandles = contentHandleBuf;
            if (parseObservedAc1024TableContentForRawRetention(
                    version, &contentBuf, &contentStringBuf,
                    &contentHandleBuf, tableBounds, observedBody,
                    observedStrings, observedHandles)) {
                contentBuf = observedBody;
                contentStringBuf = observedStrings;
                contentHandleBuf = observedHandles;
                parsedContent = DRW_TableContent{};
                parsedSemanticComplete = false;
                usedObservedAc1024RawOnlyLayout = true;
                parsedContentComplete = true;
                DRW_DBG("Accepted bounded AC1024 TABLECONTENT body-string "
                        "profile for raw retention; semantic output remains "
                        "incomplete\n");
            }
        }
        if (!parsedContentComplete || !contentBuf.isGood()
            || !contentStringBuf.isGood() || !contentHandleBuf.isGood()) {
            // The frame, entity prefix, and common handles remain valid. Keep
            // the typed table shell and allow the raw DWG frame to preserve
            // content that this reader does not yet model.
            m_semanticContentComplete = false;
            return commit();
        }
        if (!parsedSemanticComplete && !usedObservedAc1032Layout
            && !usedObservedAc1024RawOnlyLayout) {
            // The TABLECONTENT parser can bound and retain a partial model,
            // but the AC1024 inline entity callback must not publish that
            // model as typed TABLE data. Keep the already validated entity
            // prefix and leave all three optional-tail cursors untouched so
            // the source frame remains available to raw preservation.
            m_semanticContentComplete = false;
            DRW_DBG("TABLECONTENT semantic projection incomplete; optional tail rolled back\n");
            return commit();
        }
        *buf = contentBuf;
        *sBuf = contentStringBuf;
        hBuff = contentHandleBuf;
        m_content = std::move(parsedContent);
        m_tableStyleHandle = m_content.m_tableStyleHandle;
        m_semanticContentComplete = parsedSemanticComplete
            && !usedObservedAc1032Layout
            && !usedObservedAc1024RawOnlyLayout;
        if (!buf->isGood() || !sBuf->isGood() || !hBuff.isGood())
            return fail();
        if (!m_semanticContentComplete && !usedObservedAc1032Layout
            && !usedObservedAc1024RawOnlyLayout) {
            DRW_DBG("TABLECONTENT parse incomplete; anonymous block insert kept\n");
            return commit();
        }

        std::uint16_t ignoredTableFlags = 0;
        DRW_Coord parsedHorizontalDirection;
        if (!readBoundedBitShort(*buf, bodyEndBit, ignoredTableFlags)
            || !readBoundedBitCoord(*buf, bodyEndBit,
                                    parsedHorizontalDirection))
            return fail();
        m_horizontalDirection = parsedHorizontalDirection;

        const std::uint64_t breakStartBit = currentDwgBit(buf);
        const auto markBreakTailIncomplete = [this, &commit, &fail, buf,
                                              breakStartBit, version]() {
            m_semanticContentComplete = false;
            if (!appendDwgSubrecordRange(
                    &m_content.m_subrecordRanges, "table-break-data",
                    breakStartBit, currentDwgBit(buf), version, 0u, false))
                return fail();
            return commit();
        };
        std::int32_t breakDataFlag = 0;
        if (!readBoundedBitLong(*buf, bodyEndBit, breakDataFlag))
            return fail();
        if (breakDataFlag != 0 && breakDataFlag != 1) {
            // ODA v5.4.1 §20.4.96.2 defines this as a Boolean, not a generic
            // nonzero flag. Keep the already-validated TABLECONTENT snapshot
            // but mark its optional postamble incomplete and leave the source
            // entity frame available for opaque preservation.
            return markBreakTailIncomplete();
        }
        const bool hasBreakData = breakDataFlag == 1;
        if (hasBreakData) {
            std::int32_t breakOptionFlags = 0;
            std::int32_t breakFlowDirection = 0;
            double ignoredBreakDistance = 0.0;
            std::int32_t manualPositionCount = 0;
            std::int32_t ignoredBreakFlags = 0;
            if (!readBoundedBitLong(*buf, bodyEndBit, breakOptionFlags))
                return fail();
            // ODA §20.4.96.2 defines only the five listed option bits.
            if (breakOptionFlags < 0
                || (breakOptionFlags & ~0x1F) != 0)
                return markBreakTailIncomplete();
            if (!readBoundedBitLong(*buf, bodyEndBit, breakFlowDirection))
                return fail();
            // Flow direction is an enumeration, not a combinable flag mask.
            if (breakFlowDirection != 1 && breakFlowDirection != 2
                && breakFlowDirection != 4)
                return markBreakTailIncomplete();
            if (!readBoundedBitDouble(*buf, bodyEndBit,
                                      ignoredBreakDistance)
                || !readBoundedBitLong(*buf, bodyEndBit, ignoredBreakFlags)
                || !readBoundedBitLong(*buf, bodyEndBit, ignoredBreakFlags)
                || !readBoundedBitLong(*buf, bodyEndBit,
                                       manualPositionCount))
                return fail();
            if (manualPositionCount < 0
                || static_cast<std::uint32_t>(manualPositionCount)
                       > kMaxTableItems) {
                if (!appendDwgSubrecordRange(
                        &m_content.m_subrecordRanges, "table-break-data",
                        breakStartBit, currentDwgBit(buf), version,
                        manualPositionCount > 0
                            ? static_cast<std::uint32_t>(manualPositionCount)
                            : 0u,
                        false))
                    return fail();
                m_semanticContentComplete = false;
                return commit();
            }
            for (std::int32_t i = 0; i < manualPositionCount; ++i) {
                DRW_Coord ignoredPosition;
                double ignoredRotation = 0.0;
                std::int32_t ignoredPositionType = 0;
                if (!readBoundedBitCoord(*buf, bodyEndBit,
                                         ignoredPosition)
                    || !readBoundedBitDouble(*buf, bodyEndBit,
                                             ignoredRotation)
                    || !readBoundedBitLong(*buf, bodyEndBit,
                                           ignoredPositionType))
                    return fail();
            }
            if (!appendDwgSubrecordRange(
                    &m_content.m_subrecordRanges, "table-break-data",
                    breakStartBit, currentDwgBit(buf), version,
                    static_cast<std::uint32_t>(manualPositionCount),
                    buf->isGood()))
                return fail();
        }

        const std::uint64_t rowRangeStartBit = currentDwgBit(buf);
        std::int32_t rowRangeCount = 0;
        if (!readBoundedBitLong(*buf, bodyEndBit, rowRangeCount))
            return fail();
        if (rowRangeCount <= 0
            || static_cast<std::uint32_t>(rowRangeCount) > kMaxTableItems) {
            if (!appendDwgSubrecordRange(
                    &m_content.m_subrecordRanges, "table-row-ranges",
                    rowRangeStartBit, currentDwgBit(buf), version,
                    rowRangeCount > 0
                        ? static_cast<std::uint32_t>(rowRangeCount) : 0u,
                    false))
                return fail();
            // ODA §20.4.96.2 states that there is always at least one row
            // range. Preserve the complete TABLECONTENT while reporting this
            // optional postamble as incomplete.
            m_semanticContentComplete = false;
            return commit();
        }
        for (std::int32_t i = 0; i < rowRangeCount; ++i) {
            DRW_Coord ignoredRangePoint;
            std::int32_t ignoredRangeValue = 0;
            if (!readBoundedBitCoord(*buf, bodyEndBit, ignoredRangePoint)
                || !readBoundedBitLong(*buf, bodyEndBit, ignoredRangeValue)
                || !readBoundedBitLong(*buf, bodyEndBit, ignoredRangeValue))
                return fail();
        }
        if (!appendDwgSubrecordRange(
                &m_content.m_subrecordRanges, "table-row-ranges",
                rowRangeStartBit, currentDwgBit(buf), version,
                static_cast<std::uint32_t>(rowRangeCount), buf->isGood()))
            return fail();

        if (!buf->isGood() || !sBuf->isGood() || !hBuff.isGood())
            return fail();
        return commit();
    }

    LegacyTableGrid grid;
    if (!readLegacyTableGrid(*buf, hBuff, bodyEndBit, handleEndBit,
                             version, handle, grid))
        return fail();
    const std::uint16_t parsedValueFlag = grid.valueFlag;
    const DRW_Coord parsedHorizontalDirection = grid.horizontalDirection;
    const std::int32_t parsedColumnCount = grid.columnCount;
    const std::int32_t parsedRowCount = grid.rowCount;
    const auto columns = static_cast<std::uint32_t>(parsedColumnCount);
    const auto rows = static_cast<std::uint32_t>(parsedRowCount);
    m_content = std::move(grid.content);
    m_tableStyleHandle = m_content.m_tableStyleHandle;
    m_hasSemanticContent = true;
    m_semanticContentComplete = validLegacyTableValueFlag(parsedValueFlag);
    // For <=AC1018 (R2000/R2004) there is no separate R2007+ string stream:
    // DRW_Entity::parseDwg only seeks sBuf when version > AC1018 (see the
    // `strBuf != NULL && version > DRW::AC1018` guard there), so legacy cell
    // text is inline in `buf`.  Passing the stale sBuf copy here would read
    // text from the wrong position and desync `buf`.  Pass nullptr so the
    // cell readers' `textBuf = strBuf ? strBuf : buf` falls back to the
    // inline `buf`.  R2007 (AC1021) keeps the separate sBuf stream.
    dwgBuffer *cellStrBuf = (version > DRW::AC1018) ? sBuf : nullptr;
    TableDwgBounds tableBounds;
    tableBounds.bodyEndBit = bodyEndBit;
    tableBounds.stringEndBit = cellStrBuf == nullptr
        ? bodyEndBit : proxyEntityEndBit(*cellStrBuf, 0);
    tableBounds.handleEndBit = handleEndBit;
    bool cellsParseComplete = true;
    for (std::uint32_t row = 0; row < rows && cellsParseComplete; ++row) {
        for (std::uint32_t column = 0; column < columns; ++column) {
            if (!parseR2007TableCell(
                    version, autoCad2007Profile, buf, cellStrBuf, &hBuff,
                    m_content.m_rows[row].m_cells[column],
                    m_semanticContentComplete, &m_content.m_subrecordRanges,
                    tableBounds)) {
                cellsParseComplete = false;
                m_semanticContentComplete = false;
                break;
            }
        }
    }
    if (cellsParseComplete) {
        const bool tableOverridesParsed = skipR2007TableOverrides(
            version, buf, cellStrBuf, &hBuff, *this,
            m_semanticContentComplete,
            &m_content.m_subrecordRanges, tableBounds);
        if (!tableOverridesParsed)
            m_semanticContentComplete = false;
    }
    if (version == DRW::AC1018 && cellsParseComplete
        && m_semanticContentComplete
        && (!validAc1018TableCellMergeLayout(m_content.m_rows, true)
            || !validAc1018TableVirtualEdgeLayout(m_content.m_rows))) {
        // Keep the source frame and decoded cells, but do not report complete
        // legacy TABLE semantics for an orphaned, overlapping, or out-of-range
        // merge descriptor or an invalid shared-edge override role.
        m_semanticContentComplete = false;
    }
    if (!cellsParseComplete || !m_semanticContentComplete)
        DRW_DBG("R2007 TABLE cell parse incomplete; anonymous block insert kept\n");

    if (!buf->isGood() || !sBuf->isGood() || !hBuff.isGood())
        return fail();
    m_valueFlag = parsedValueFlag;
    m_horizontalDirection = parsedHorizontalDirection;
    colcount = parsedColumnCount;
    rowcount = parsedRowCount;
    return commit();
}

bool DRW_TableContentObject::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr || version <= DRW::AC1018)
        return fail();

    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = &sBuff;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n************************** parsing table content object ************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuff = *buf;
    dwgBuffer *bodyBuf = &bodyBuff;

    dwgBuffer hBuff = *buf;
    seekTableObjectHandleStream(version, &hBuff, objSize);
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!readTableObjectCommonHandles(&hBuff, handle, numReactors, xDictFlag,
                                      &parsedParentHandle, &parsedReactors,
                                      &parsedXDictHandle, handleEndBit,
                                      bodyBuf, sBuf))
        return fail();

    DRW_TableContent parsedContent;
    TableDwgBounds tableBounds;
    tableBounds.bodyEndBit = tableBodyEndBit(version, sBuf, objSize);
    tableBounds.stringEndBit = proxyEntityEndBit(*sBuf, 0);
    tableBounds.handleEndBit = handleEndBit;
    bool semanticContentComplete = false;
    const bool runBodyStringProbe = version == DRW::AC1032
        && DRW_DBGGL == DRW_dbg::Level::Debug;
    TableContentObjectHandleTraceScope traceScope(runBodyStringProbe);
    dwgBuffer candidateBody = *bodyBuf;
    dwgBuffer candidateStrings = *sBuf;
    dwgBuffer candidateHandles = hBuff;
    bool usedObservedAc1032Layout = false;
    const bool parseComplete = parseTableContentWithObservedAc1032Fallback(
        version, bodyBuf, sBuf, &hBuff, parsedContent,
        semanticContentComplete, tableBounds,
        &usedObservedAc1032Layout);
    if (!parseComplete && runBodyStringProbe) {
        DRW_TableContent candidateContent;
        bool candidateSemanticComplete = false;
        bool candidateParseComplete = false;
        {
            TableCadValueBodyStringProbeScope probeScope;
            candidateParseComplete = parseTableContent(
                version, &candidateBody, &candidateStrings, &candidateHandles,
                candidateContent, candidateSemanticComplete, tableBounds);
        }
        const std::uint64_t candidateBodyBit = currentDwgBit(&candidateBody);
        const std::uint64_t candidateStringBit =
            currentDwgBit(&candidateStrings);
        const std::uint64_t candidateHandleBit =
            currentDwgBit(&candidateHandles);
        std::uint64_t sourceStringStartBit = 0;
        std::uint64_t sourceStringEndBit = 0;
        const bool sourceStringBoundsRead =
            candidateStrings.getR2007StringStreamBounds(
                objSize, sourceStringStartBit, sourceStringEndBit);
        std::uint16_t sourceStringLowSize = 0;
        std::uint16_t sourceStringHighSize = 0;
        bool sourceStringPresent = false;
        bool sourceStringFooterRead = false;
        if (objSize >= 17u) {
            dwgBuffer footerProbe = candidateStrings.forkIndependent();
            const std::uint64_t footerBit = objSize - 17u;
            if (footerProbe.setPosition(footerBit >> 3)) {
                footerProbe.setBitPos(
                    static_cast<std::uint8_t>(footerBit & 7u));
                sourceStringLowSize = footerProbe.getRawShort16();
                sourceStringPresent = footerProbe.getBit() != 0;
                sourceStringFooterRead = footerProbe.isGood();
            }
            if (sourceStringFooterRead
                && (sourceStringLowSize & 0x8000u) != 0u
                && objSize >= 33u) {
                dwgBuffer highSizeProbe = candidateStrings.forkIndependent();
                const std::uint64_t highSizeBit = objSize - 33u;
                if (highSizeProbe.setPosition(highSizeBit >> 3)) {
                    highSizeProbe.setBitPos(
                        static_cast<std::uint8_t>(highSizeBit & 7u));
                    sourceStringHighSize = highSizeProbe.getRawShort16();
                    sourceStringFooterRead = highSizeProbe.isGood();
                }
            }
        }
        dwgBuffer trailingStringProbe = candidateStrings.forkIndependent();
        const std::uint64_t trailingStringStartBit = candidateStringBit;
        const UTF8STRING trailingString = readTableText(
            version, &trailingStringProbe,
            sourceStringBoundsRead ? sourceStringEndBit : objSize);
        const bool trailingStringRead = trailingStringProbe.isGood()
            && currentDwgBit(&trailingStringProbe)
                <= (sourceStringBoundsRead ? sourceStringEndBit : objSize);
        std::string trailingStringBits;
        dwgBuffer trailingStringBitProbe = candidateStrings.forkIndependent();
        const std::uint64_t stringDataEndBit = sourceStringBoundsRead
            ? sourceStringEndBit : objSize;
        const std::uint64_t trailingStringGapBits =
            candidateStringBit <= stringDataEndBit
                ? stringDataEndBit - candidateStringBit : 0;
        if (trailingStringGapBits <= 64u) {
            for (std::uint64_t i = 0; i < trailingStringGapBits; ++i) {
                bool bit = false;
                if (!readBoundedBit(trailingStringBitProbe,
                                    stringDataEndBit, bit))
                    break;
                trailingStringBits.push_back(bit ? '1' : '0');
            }
        }
        dwgBuffer trailingHandleProbe = candidateHandles.forkIndependent();
        bool trailingHandleBitValue = false;
        const bool trailingHandleBitRead = readBoundedBit(
            trailingHandleProbe, handleEndBit, trailingHandleBitValue);
        const std::uint64_t terminalHandleBits =
            candidateHandleBit <= handleEndBit
                ? handleEndBit - candidateHandleBit : 0;
        const std::uint64_t expectedBytePaddingBits =
            (8u - (candidateHandleBit & 7u)) & 7u;
        const bool terminalBytePaddingMatches =
            candidateHandleBit <= handleEndBit
            && terminalHandleBits == expectedBytePaddingBits
            && (handleEndBit & 7u) == 0u;
        DRW_DBG("TABLECONTENT body-string alternate parse complete=");
        DRW_DBG(candidateParseComplete ? 1 : 0);
        DRW_DBG(" semanticComplete=");
        DRW_DBG(candidateSemanticComplete ? 1 : 0);
        DRW_DBG(" bodyBit="); DRW_DBG(candidateBodyBit); DRW_DBG("/");
        DRW_DBG(tableBounds.bodyEndBit); DRW_DBG(" stringBit=");
        DRW_DBG(candidateStringBit); DRW_DBG("/");
        DRW_DBG(tableBounds.stringEndBit); DRW_DBG(" handleBit=");
        DRW_DBG(candidateHandleBit); DRW_DBG("/");
        DRW_DBG(tableBounds.handleEndBit); DRW_DBG(" handleStreamStartBit=");
        DRW_DBG(objSize); DRW_DBG(" trailingString=");
        DRW_DBG(trailingStringRead ? 1 : 0); DRW_DBG(" stringBit=");
        DRW_DBG(trailingStringStartBit); DRW_DBG("..");
        DRW_DBG(currentDwgBit(&trailingStringProbe));
        DRW_DBG(" value="); DRW_DBG(trailingString);
        DRW_DBG(" gapBits="); DRW_DBG(trailingStringBits);
        DRW_DBG(" exactStringBounds=");
        DRW_DBG(sourceStringBoundsRead ? 1 : 0); DRW_DBG(":");
        DRW_DBG(sourceStringStartBit); DRW_DBG("..");
        DRW_DBG(sourceStringEndBit); DRW_DBG(" footerRead=");
        DRW_DBG(sourceStringFooterRead ? 1 : 0); DRW_DBG(" lowSize=");
        DRW_DBG(sourceStringLowSize); DRW_DBG(" highSize=");
        DRW_DBG(sourceStringHighSize); DRW_DBG(" present=");
        DRW_DBG(sourceStringPresent ? 1 : 0);
        DRW_DBG(" terminalHandleBits=");
        DRW_DBG(terminalHandleBits); DRW_DBG(" expectedBytePadding=");
        DRW_DBG(expectedBytePaddingBits); DRW_DBG(" paddingMatches=");
        DRW_DBG(terminalBytePaddingMatches ? 1 : 0);
        DRW_DBG(" trailingHandleBit=");
        DRW_DBG(trailingHandleBitRead ? 1 : 0);
        if (trailingHandleBitRead) {
            DRW_DBG(" value="); DRW_DBG(trailingHandleBitValue ? 1 : 0);
            DRW_DBG(" at="); DRW_DBG(currentDwgBit(&trailingHandleProbe));
        }
        DRW_DBG("\n");
    }
    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!parseComplete || !bodyBuf->isGood() || !sBuf->isGood()
        || !hBuff.isGood() || bodyBitOffset > objSize)
        return fail();

    m_content = std::move(parsedContent);
    m_parseComplete = true;
    m_semanticContentComplete = semanticContentComplete
        && !usedObservedAc1032Layout;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
}

bool DRW_DxfGeometry::lwPolylineVerticesToWcs(
        const DRW_LWPolyline& input, std::vector<DRW_Coord>& output) noexcept {
    const DRW_Coord& n = input.extPoint;
    if (input.eType != DRW::LWPOLYLINE || !std::isfinite(input.elevation)
        || !std::isfinite(n.x) || !std::isfinite(n.y) || !std::isfinite(n.z)
        || (n.x == 0.0 && n.y == 0.0 && n.z == 0.0))
        return false;
    try {
        DRW_Coord axisX, axisY, axisZ;
        if (!calculateStableOcsAxes(n, axisX, axisY, axisZ)) return false;
        std::vector<DRW_Coord> converted;
        converted.reserve(input.vertlist.size());
        for (const auto& vertex : input.vertlist) {
            if (!vertex || !std::isfinite(vertex->x) || !std::isfinite(vertex->y))
                return false;
            const DRW_Coord point = transformOcsCoordinate(
                n, DRW_Coord(vertex->x, vertex->y, input.elevation));
            if (!std::isfinite(point.x) || !std::isfinite(point.y)
                || !std::isfinite(point.z))
                return false;
            converted.push_back(point);
        }
        output.swap(converted);
        return true;
    } catch (...) {
        return false;
    }
}

void DRW_LWPolyline::applyExtrusion(){
    if (haveExtrusion) {
        calculateAxis(extPoint);
        for (unsigned int i=0; i<vertlist.size(); i++) {
			auto& vert = vertlist.at(i);
            DRW_Coord v(vert->x, vert->y, elevation);
            extrudePoint(extPoint, &v);
            vert->x = v.x;
            vert->y = v.y;
        }
    }
}

bool DRW_LWPolyline::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // Store parser-only mode bits in unused high bits of the existing X-count
    // slot, keeping DRW_LWPolyline's public layout unchanged. Ordinary DXF
    // vertex records bind optional fields to the most recent group 10. Retain
    // the historical ordinal-array route for grouped coordinates detected
    // before any optional vertex field has been seen.
    auto& xState = m_dxfVertexFieldCounts[0];
    const auto xCount = [&]() { return xState & lwpolylineCountMask; };
    const auto yCount = m_dxfVertexFieldCounts[1];
    const bool groupedCoordinates = (code == 10 && xCount() > yCount)
        || (code == 20 && yCount >= xCount());
    if ((xState & lwpolylineSawOptional) == 0u) {
        if (groupedCoordinates)
            xState |= lwpolylineGrouped;
        if ((code == 40 || code == 41 || code == 42 || code == 91)
            && xCount() == 0u)
            xState |= lwpolylineGrouped;
    } else if ((xState & lwpolylineGrouped) == 0u && groupedCoordinates) {
        // The stream has already committed to interleaved vertex values;
        // a later grouped coordinate sequence has no unambiguous binding.
        return false;
    }
    const auto vertexForField = [this](std::size_t field)
            -> std::shared_ptr<DRW_Vertex2D> {
        if (field >= m_dxfVertexFieldCounts.size())
            return nullptr;
        std::uint32_t& state = m_dxfVertexFieldCounts[field];
        const std::uint32_t occurrence = field == 0u
            ? state & lwpolylineCountMask : state;
        if (occurrence >= static_cast<std::uint32_t>(kMaxLWPolylineVertices)
            || (m_dxfVertexCountSeen
                && occurrence >= static_cast<std::uint32_t>(vertexnum)))
            return nullptr;
        const bool parserHasNoVertexFields = std::all_of(
            m_dxfVertexFieldCounts.cbegin(), m_dxfVertexFieldCounts.cend(),
            [](std::uint32_t count) { return count == 0; });
        if (field == 0u && occurrence == 0u && parserHasNoVertexFields
            && vertlist.size()
                >= static_cast<std::size_t>(kMaxLWPolylineVertices))
            return nullptr;
        const std::uint32_t xCount = m_dxfVertexFieldCounts[0]
            & lwpolylineCountMask;
        const bool ordinal = (m_dxfVertexFieldCounts[0]
            & lwpolylineGrouped) != 0u;
        if (field >= 2u && !ordinal && xCount != 0u && state == xCount)
            return nullptr; // Duplicate optional field on this vertex.
        const std::size_t index = field >= 2u && !ordinal && xCount != 0u
            ? xCount - 1u : occurrence;
        if (m_dxfVertexCountSeen && index >= static_cast<std::size_t>(vertexnum))
            return nullptr;
        if (index >= vertlist.size()) {
            const std::size_t required = index + 1u;
            if (!DRW::reserve(vertlist, required))
                return nullptr;
            while (vertlist.size() < required) {
                auto parsedVertex = makeVertex2DNoThrow();
                if (!parsedVertex)
                    return nullptr;
                vertlist.push_back(std::move(parsedVertex));
            }
        }
        if (field == 0u)
            state = (state & ~lwpolylineCountMask) | (occurrence + 1u);
        else if (field >= 2u && !ordinal && xCount != 0u)
            state = xCount; // One-based index of the last bound vertex.
        else
            ++state;
        if (field >= 2u)
            m_dxfVertexFieldCounts[0] |= lwpolylineSawOptional;
        vertex = vertlist[index];
        return vertex;
    };
    switch (code) {
    case 10: {
        const auto current = vertexForField(0u);
        if (!current)
            return false;
        current->x = reader->getDouble();
        break; }
    case 20: {
        const auto current = vertexForField(1u);
        if (!current)
            return false;
        current->y = reader->getDouble();
        break; }
    case 40: {
        const auto current = vertexForField(2u);
        if (!current)
            return false;
        current->stawidth = reader->getDouble();
        break; }
    case 41: {
        const auto current = vertexForField(3u);
        if (!current)
            return false;
        current->endwidth = reader->getDouble();
        break; }
    case 42: {
        const auto current = vertexForField(4u);
        if (!current)
            return false;
        current->bulge = reader->getDouble();
        break; }
    case 91: {
        const auto current = vertexForField(5u);
        if (!current)
            return false;
        current->identifier = reader->getInt32();
        break; }
    case 38:
        elevation = reader->getDouble();
        break;
    case 39:
        thickness = reader->getDouble();
        break;
    case 43:
        width = reader->getDouble();
        break;
    case 70:
        flags = reader->getInt32();
        break;
    case 90:
        if (m_dxfVertexCountSeen)
            return false;
        vertexnum = reader->getInt32();
        if (!isValidCount(vertexnum, kMaxLWPolylineVertices))
            return false;
        if (vertlist.size() > static_cast<std::size_t>(vertexnum)
            || std::any_of(m_dxfVertexFieldCounts.cbegin(),
                           m_dxfVertexFieldCounts.cend(),
                           [this](std::uint32_t count) {
                               return (count & lwpolylineCountMask)
                                   > static_cast<std::uint32_t>(vertexnum);
                           }))
            return false;
        m_dxfVertexCountSeen = true;
        return DRW::reserve(vertlist, vertexnum);
    case 210:
        haveExtrusion = true;
        extPoint.x = reader->getDouble();
        break;
    case 220:
        extPoint.y = reader->getDouble();
        break;
    case 230:
        extPoint.z = reader->getDouble();
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }

    return true;
}

bool DRW_LWPolyline::validateDxf() const {
    constexpr std::uint32_t countMask = 0x3FFFFFFFu;
    constexpr std::uint32_t grouped = 0x80000000u;
    const std::uint32_t xCount = m_dxfVertexFieldCounts[0] & countMask;
    // A grouped stream supplies no per-vertex delimiter for optional fields;
    // a partially populated field array cannot be mapped without guessing.
    if ((m_dxfVertexFieldCounts[0] & grouped) != 0u
        && std::any_of(m_dxfVertexFieldCounts.cbegin() + 2,
                       m_dxfVertexFieldCounts.cend(),
                       [xCount](std::uint32_t count) {
                           return count != 0u && count != xCount;
                       }))
        return false;
    const bool parsedVertexFields = std::any_of(
        m_dxfVertexFieldCounts.cbegin(), m_dxfVertexFieldCounts.cend(),
        [](std::uint32_t count) { return count != 0; });
    return (!parsedVertexFields
            || (xCount == vertlist.size()
                && m_dxfVertexFieldCounts[1] == xCount))
        && (!m_dxfVertexCountSeen
            || (vertlist.size() == static_cast<std::size_t>(vertexnum)
                && xCount == static_cast<std::uint32_t>(vertexnum)))
        && validatePayloadFields();
}

bool DRW_LWPolyline::validatePayloadFields() const {
    const auto finite = [](double value) { return std::isfinite(value); };
    const auto finiteVertex = [&finite](const auto& vertex) {
        return vertex != nullptr && finite(vertex->x) && finite(vertex->y)
            && finite(vertex->stawidth) && finite(vertex->endwidth)
            && finite(vertex->bulge)
            && vertex->identifier >= std::numeric_limits<std::int32_t>::min()
            && vertex->identifier <= std::numeric_limits<std::int32_t>::max();
    };

    // LWPOLYLINE group 70 has only the closed and linetype-generation bits.
    return flags >= 0 && (flags & ~0x81) == 0
        && finite(width) && finite(elevation) && finite(thickness)
        && finite(extPoint.x) && finite(extPoint.y) && finite(extPoint.z)
        && vertlist.size() <= static_cast<std::size_t>(kMaxLWPolylineVertices)
        && vertlist.size()
               <= static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())
        && std::all_of(vertlist.cbegin(), vertlist.cend(), finiteVertex);
}

bool DRW_LWPolyline::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto resetState = [this]() {
        DRW_Entity::reset();
        vertexnum = 0;
        flags = 0;
        width = 0.0;
        elevation = 0.0;
        thickness = 0.0;
        extPoint = DRW_Coord{0.0, 0.0, 1.0};
        vertlist.clear();
        vertex.reset();
        m_dxfVertexCountSeen = false;
        m_dxfVertexFieldCounts.fill(0);
    };
    resetState();
    dwgBuffer *sourceBuf = buf;
    const auto fail = [sourceBuf, resetState]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        resetState();
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    buf = &bodyProbe;
    bool ret = DRW_Entity::parseDwgCommon(version, buf, bs);
    if (!ret || !buf->isGood())
        return fail();
    DRW_DBG("\n***************************** parsing LWPolyline *******************************************\n");

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint16_t rawFlagsValue = 0;
    if (!readBoundedBitShort(*buf, bodyEndBit, rawFlagsValue))
        return fail();
    const int rawFlags = static_cast<int>(rawFlagsValue);
    double parsedWidth = 0.0;
    double parsedElevation = 0.0;
    double parsedThickness = 0.0;
    DRW_Coord parsedExtPoint{0.0, 0.0, 1.0};
    if ((rawFlags & 4)
        && !readBoundedBitDouble(*buf, bodyEndBit, parsedWidth))
        return fail();
    if ((rawFlags & 8)
        && !readBoundedBitDouble(*buf, bodyEndBit, parsedElevation))
        return fail();
    if ((rawFlags & 2)
        && !readBoundedBitDouble(*buf, bodyEndBit, parsedThickness))
        return fail();
    if ((rawFlags & 1)
        && !readBoundedExtrusion(*buf, bodyEndBit, false, parsedExtPoint))
        return fail();
    DRW_DBG("flags value: "); DRW_DBG(rawFlags);

    const std::uint32_t minimumVertexBits = version < DRW::AC1015 ? 128u : 4u;
    std::uint32_t parsedVertexCount = 0;
    if (!readTableBodyCount(version, buf, objSize,
                            kMaxLWPolylineVertices, minimumVertexBits,
                            parsedVertexCount)) {
        return fail();
    }

    std::uint64_t vertexBits = 0;
    if (parsedVertexCount > 0) {
        if (version < DRW::AC1015) {
            if (!dwgSafety::multiply(parsedVertexCount, 128, vertexBits))
                return fail();
        } else {
            std::uint64_t deltaBits = 0;
            if (!dwgSafety::multiply(parsedVertexCount - 1, 4, deltaBits)
                || !dwgSafety::add(128, deltaBits, vertexBits))
                return fail();
        }
    }
    if (!proxyEntityHasBits(*buf, bodyEndBit, vertexBits))
        return fail();

    std::vector<std::shared_ptr<DRW_Vertex2D>> parsedVertices;
    if (!DRW::reserve(parsedVertices, parsedVertexCount))
        return fail();

    std::uint32_t bulgesnum = 0;
    if (rawFlags & 16) {
        if (!readTableBodyCount(version, buf, objSize,
                                kMaxLWPolylineVertices, 2,
                                bulgesnum))
            return fail();
    }
    std::uint32_t vertexIdCount = 0;
    if (version > DRW::AC1021) {//2010+
        if (rawFlags & 1024) {
            if (!readTableBodyCount(version, buf, objSize,
                                    kMaxLWPolylineVertices, 2,
                                    vertexIdCount))
                return fail();
        }
    }
    std::uint32_t widthsnum = 0;
    if (rawFlags & 32) {
        if (!readTableBodyCount(version, buf, objSize,
                                kMaxLWPolylineVertices, 4,
                                widthsnum))
            return fail();
    }
    std::uint64_t bulgeBits = 0;
    std::uint64_t vertexIdBits = 0;
    std::uint64_t widthBits = 0;
    std::uint64_t optionalBits = 0;
    if (!dwgSafety::multiply(bulgesnum, 2, bulgeBits)
        || !dwgSafety::multiply(vertexIdCount, 2, vertexIdBits)
        || !dwgSafety::multiply(widthsnum, 4, widthBits)
        || !dwgSafety::add(bulgeBits, vertexIdBits, optionalBits)
        || !dwgSafety::add(optionalBits, widthBits, optionalBits)) {
        return fail();
    }
    if (!proxyEntityHasBits(*buf, bodyEndBit, optionalBits))
        return fail();
    DRW_DBG("\nvertex num: "); DRW_DBG(parsedVertexCount); DRW_DBG(" bulges num: "); DRW_DBG(bulgesnum);
    DRW_DBG(" vertexIdCount: "); DRW_DBG(vertexIdCount); DRW_DBG(" widths num: "); DRW_DBG(widthsnum);

    if (parsedVertexCount > 0) { //verify if is lwpol without vertex (empty)
        // add vertexes
		auto parsedVertex = makeVertex2DNoThrow();
		if (!parsedVertex)
			return fail();
		if (!readBoundedRawDouble(*buf, bodyEndBit, parsedVertex->x)
		    || !readBoundedRawDouble(*buf, bodyEndBit, parsedVertex->y))
		    return fail();
		parsedVertices.push_back(parsedVertex);
		auto pv = parsedVertex;
		for (std::uint32_t i = 1; i < parsedVertexCount; ++i){
            parsedVertex = makeVertex2DNoThrow();
			if (!parsedVertex)
				return fail();
			if (version < DRW::AC1015) {//14-
                if (!readBoundedRawDouble(*buf, bodyEndBit, parsedVertex->x)
                    || !readBoundedRawDouble(*buf, bodyEndBit, parsedVertex->y))
                    return fail();
            } else {
                if (!readBoundedDefaultDouble(*buf, bodyEndBit, pv->x,
                                               parsedVertex->x)
                    || !readBoundedDefaultDouble(*buf, bodyEndBit, pv->y,
                                                  parsedVertex->y))
                    return fail();
            }
			pv = parsedVertex;
			parsedVertices.push_back(parsedVertex);
        }
    }
    // The optional vectors are independent DWG fields, not per-point
    // conditionals. Consume them even when num_points is zero so the handle
    // stream remains aligned; values without a corresponding vertex are
    // intentionally discarded by the existing model.
    for (std::uint32_t i = 0; i < bulgesnum; i++){
		double bulge = 0.0;
		if (!readBoundedBitDouble(*buf, bodyEndBit, bulge))
		    return fail();
        if (i < parsedVertices.size())
            parsedVertices.at(i)->bulge = bulge;
    }
    //add vertexId
    if (version > DRW::AC1021) {//2010+
        for (std::uint32_t i = 0; i < vertexIdCount; i++){
			std::int32_t vertexId = 0;
			if (!readBoundedBitLong(*buf, bodyEndBit, vertexId))
			    return fail();
            if (i < parsedVertices.size())
                parsedVertices.at(i)->identifier = vertexId;
        }
    }
    //add widths
    for (std::uint32_t i = 0; i < widthsnum; i++){
		double staW = 0.0;
		double endW = 0.0;
		if (!readBoundedBitDouble(*buf, bodyEndBit, staW)
		    || !readBoundedBitDouble(*buf, bodyEndBit, endW))
		    return fail();
        if (i < parsedVertices.size()) {
            parsedVertices.at(i)->stawidth = staW;
            parsedVertices.at(i)->endwidth = endW;
        }
    }
    if (DRW_DBGGL == DRW_dbg::Level::Debug){
        DRW_DBG("\nVertex list: ");
        for (auto& pv: parsedVertices) {
            DRW_DBG("\n   x: "); DRW_DBG(pv->x); DRW_DBG(" y: "); DRW_DBG(pv->y); DRW_DBG(" bulge: "); DRW_DBG(pv->bulge);
            DRW_DBG(" stawidth: "); DRW_DBG(pv->stawidth); DRW_DBG(" endwidth: "); DRW_DBG(pv->endwidth);
            DRW_DBG(" identifier: "); DRW_DBG(pv->identifier);
        }
    }

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!finite(parsedExtPoint) || !std::isfinite(parsedWidth)
        || !std::isfinite(parsedElevation) || !std::isfinite(parsedThickness)
        || !std::all_of(parsedVertices.begin(), parsedVertices.end(),
                         [](const std::shared_ptr<DRW_Vertex2D>& point) {
                             return point != nullptr
                                 && std::isfinite(point->x)
                                 && std::isfinite(point->y)
                                 && std::isfinite(point->bulge)
                                 && std::isfinite(point->stawidth)
                                 && std::isfinite(point->endwidth);
                         }))
        return fail();

    DRW_DBG("\n");
    /* Common Entity Handle Data */
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = buf->forkIndependent();
    ret = DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                        handleEndBit);
    if (!ret || !handleProbe.isGood())
        return fail();

    // Translate DWG LWPLINE flag bits to DXF group 70 bits.
    int dxfFlags = 0;
    if (rawFlags & 512)
        dxfFlags |= 1;
    if (rawFlags & 256)
        dxfFlags |= 128;
    vertexnum = static_cast<std::int32_t>(parsedVertexCount);
    flags = dxfFlags;
    width = parsedWidth;
    elevation = parsedElevation;
    thickness = parsedThickness;
    extPoint = parsedExtPoint;
    vertlist = std::move(parsedVertices);
    *sourceBuf = handleProbe;
    DRW_DBG("end flags value: "); DRW_DBG(flags);
    /* CRC X --- */
    return true;
}

DRW_TableCellContent* DRW_Table::dxfValueContent() noexcept {
    if(m_dxfCurrentCell<0||m_content.m_columns.empty())return nullptr;
    const auto index=static_cast<std::size_t>(m_dxfCurrentCell),columns=m_content.m_columns.size();
    const auto row=index/columns,column=index%columns;
    if(row>=m_content.m_rows.size()||column>=m_content.m_rows[row].m_cells.size())return nullptr;
    auto& contents=m_content.m_rows[row].m_cells[column].m_contents;
    return contents.empty()?nullptr:&contents.back();
}

bool DRW_Table::parseDxfCellValue(int code,const std::unique_ptr<dxfReader>& reader) {
    auto* content=dxfValueContent();if(!content||!reader)return false;
    auto& value=content->m_value;const auto budget=reader->retainedByteBudget();
    const auto incomplete=[this]() {m_dxfUnsupportedData=true;m_semanticContentComplete=false;};
    const auto once=[&](unsigned field) {if(m_dxfValueFields&field){incomplete();return false;}m_dxfValueFields|=field;return true;};
    const auto payload=[&]() {
        if(!(m_dxfValueFields&ValueType)||(value.m_formatFlags&1)
            ||(m_dxfValueFields&(ValueUnits|ValueFormat|ValueCache))){incomplete();return false;}
        return true;
    };
    const auto node=[&]() {return value.m_value.type()!=DRW_Variant::INVALID||reader->chargeTypedVariantNode();};
    const auto replaceText=[&](UTF8STRING& target) {
        auto decoded=reader->getUtf8String();if(decoded.size()>kMaxTableStringBytes)return false;
        const auto previous=budget?target.size():0u;std::size_t owned=previous;
        if(previous>content->m_dxfRetainedTextBytes)return false;
        if(!replaceDxfRetainedStringField(reader,owned,target,std::move(decoded)))return false;
        content->m_dxfRetainedTextBytes=content->m_dxfRetainedTextBytes-previous+owned;return true;
    };
    switch(code) {
    case 93: {
        int flags=0;if(!readDxfIntInRange(reader,0,std::numeric_limits<int>::max(),flags))return false;
        if(!m_dxfStructuredCellValue&&m_dxfValueFields==0u) {
            if(!releaseDxfRetainedStringBytes(content->m_dxfRetainedTextBytes))return false;
            content->m_text.clear();value=DRW_CadValue{};
        }
        if(m_dxfValueFields&ValueType)incomplete();
        m_dxfStructuredCellValue=true;
        if(once(ValueFlags))value.m_formatFlags=flags;
        break;
    }
    case 90:
        if(once(ValueType))value.m_dataType=reader->getInt32();
        break;
    case 91:
        if(payload()&&(value.m_dataType==0||value.m_dataType==1)&&once(ValuePayload)) {
            if (!node())
                return false;
            value.m_value.addInt(91, reader->getInt32());
        }else incomplete();
        break;
    case 140:
        if(payload()&&value.m_dataType==2&&once(ValuePayload)) {
            const auto number=reader->getDouble();if(!std::isfinite(number)||!node())return false;
            value.m_value.addDouble(140,number);
        }else incomplete();
        break;
    case 1:case 2: {
        if(!payload()||value.m_dataType!=4){incomplete();break;}
        auto decoded=reader->getUtf8String();
        const auto prior=value.m_value.type()==DRW_Variant::STRING?value.m_value.content.s->size():0u;
        if(prior>kMaxTableStringBytes||decoded.size()>kMaxTableStringBytes-prior||!node())return false;
        DxfReadRetainedLeaseCheckpoint checkpoint(m_dxfRetainedStringLease);
        const auto bytes=decoded.size();
        if(!retainDxfReadBytes(m_dxfRetainedStringLease,budget,bytes))return false;
        value.m_value.appendString(1,std::move(decoded));
        if(budget)content->m_dxfRetainedTextBytes+=bytes;
        checkpoint.commit();m_dxfValueFields|=ValuePayload;break;
    }
    case 92: {
        int size=0;
        if(!readDxfIntInRange(reader,0,static_cast<int>(DRW::kMaxDxfBinaryPayloadBytes),size))return false;
        if(!payload()||(value.m_dataType!=8&&value.m_dataType!=16&&value.m_dataType!=32&&value.m_dataType!=512)){incomplete();break;}
        if(once(ValueSize))value.m_dataSize=static_cast<std::uint32_t>(size);
        break;
    }
    case 11:case 21:case 31: {
        if(!payload()||(value.m_dataType!=16&&value.m_dataType!=32)){incomplete();break;}
        const auto coordinate=reader->getDouble();if(!std::isfinite(coordinate))return false;
        if(code==11&&once(ValueX)) {
            if (!node())
                return false;
            value.m_value.addCoord(11, DRW_Coord(coordinate, 0.0, 0.0));
        }else if(code==21&&(m_dxfValueFields&ValueX)&&once(ValueY))value.m_value.setCoordY(coordinate);
        else if(code==31&&value.m_dataType==32&&(m_dxfValueFields&ValueY)&&once(ValueZ))value.m_value.setCoordZ(coordinate);
        else incomplete();
        m_dxfValueFields|=ValuePayload;break;
    }
    case 330:
        if(payload()&&value.m_dataType==64&&once(ValuePayload)) {
            const auto handle=reader->getHandleString();
            if(handle>std::numeric_limits<std::uint32_t>::max()||!node())return false;
            value.m_handle=static_cast<std::uint32_t>(handle);
            value.m_value.addInt(330,static_cast<std::int32_t>(value.m_handle));
        }else incomplete();
        break;
    case 310: {
        if(!payload()||(value.m_dataType!=8&&value.m_dataType!=512)||!(m_dxfValueFields&ValueSize)){incomplete();break;}
        const auto text=reader->getStringView();
        if(text.size()>254u||!dxfValue::validHexChunk(text,value.m_rawData.size(),value.m_dataSize))return false;
        DxfReadRetainedLeaseCheckpoint checkpoint(m_dxfRetainedStringLease);
        const auto bytes=text.size()/2u;
        if(!retainDxfReadBytes(m_dxfRetainedStringLease,budget,bytes)
            ||!dxfValue::appendHexChunk(text,value.m_rawData,value.m_dataSize))return false;
        if(budget)content->m_dxfRetainedTextBytes+=bytes;
        checkpoint.commit();m_dxfValueFields|=ValuePayload;break;
    }
    case 94: {
        int units=0;if(!readDxfIntInRange(reader,0,std::numeric_limits<int>::max(),units))return false;
        if(!(m_dxfValueFields&ValueType)||(m_dxfValueFields&(ValueFormat|ValueCache)))incomplete();
        if(once(ValueUnits))value.m_unitType=units;
        break;
    }
    case 300:
        if(!(m_dxfValueFields&ValueUnits))incomplete();
        if(once(ValueFormat)&&!replaceText(value.m_formatString))return false;
        break;
    case 302:
        if(!(m_dxfValueFields&ValueFormat))incomplete();
        if(once(ValueCache)&&!replaceText(value.m_valueString))return false;
        break;
    case 304:
        if(reader->getStringView()!="ACVALUE_END")incomplete();
        return finishDxfCellValue(reader);
    default:incomplete();break;
    }
    return true;
}

bool DRW_Table::finishDxfCellValue(const std::unique_ptr<dxfReader>& reader) {
    auto* content=dxfValueContent();if(!content||!reader)return false;
    auto& value=content->m_value;const auto budget=reader->retainedByteBudget();
    const auto required=ValueFlags|ValueType|ValueUnits|ValueFormat|ValueCache;
    // Pinned DXF producer envelopes use4/5/6/7 as well as the older0..3.
    // Only bit0 suppresses their payload; preserve the other witnessed bits
    // without interpreting them or inferring a native DWG flag profile.
    // DXF also witnesses currency16/percentage32. Keep that extension local;
    // the native DWG unit whitelist is a separately qualified profile.
    bool complete=(m_dxfValueFields&required)==required
        &&(value.m_formatFlags&~7)==0&&(hasDocumentedTableCadValueUnits(value)
            ||value.m_unitType==16||value.m_unitType==32);
    const bool binary=!(value.m_formatFlags&1)&&(value.m_dataType==8||value.m_dataType==512)
        &&(m_dxfValueFields&ValueSize);
    if(value.m_formatFlags&1) {
        complete=complete&&!(m_dxfValueFields&(ValuePayload|ValueSize|ValueX|ValueY|ValueZ));
        // Payload suppression cannot qualify an unknown declared kind.
        switch(value.m_dataType) {
        case 0:case 1:case 2:case 4:case 8:case 16:case 32:case 64:break;
        default:complete=false;break;
        }
    }else switch(value.m_dataType) {
    case 0:case 1:complete=complete&&value.m_value.type()==DRW_Variant::INTEGER;break;
    case 2:complete=complete&&value.m_value.type()==DRW_Variant::DOUBLE;break;
    case 4:complete=complete&&value.m_value.type()==DRW_Variant::STRING;break;
    case 8:case 512:
        complete=complete&&binary&&value.m_dataSize==value.m_rawData.size()
            &&value.m_dataType==8&&(value.m_dataSize==8u||value.m_dataSize==16u);
        break;
    case 16:case 32: {
        const auto coordinates=ValueX|ValueY|(value.m_dataType==32?ValueZ:0u);
        // Observed DXF points omit the native byte-count field. Do not invent a
        // count; validate an explicitly supplied count separately from absence.
        complete=complete&&(m_dxfValueFields&coordinates)==coordinates
            &&value.m_value.type()==DRW_Variant::COORD&&(!(m_dxfValueFields&ValueSize)
                ||value.m_dataSize==(value.m_dataType==16?16u:24u));
        break;
    }
    case 64:complete=complete&&(m_dxfValueFields&ValuePayload)&&value.m_value.type()==DRW_Variant::INTEGER;break;
    default:complete=false;break;
    }
    // A suppressed Unknown is an observed empty envelope, not an unknown
    // payload. Unsuppressed Unknown/General still lack qualified semantics.
    // Date bytes remain opaque:8/16-byte carriers do not establish an epoch.
    if((value.m_dataType==0&&!(value.m_formatFlags&1))||value.m_dataType==512)complete=false;
    const auto display=!binary&&value.m_value.type()==DRW_Variant::STRING
        ?std::string_view(*value.m_value.content.s):std::string_view(value.m_valueString);
    if(display.size()>kMaxTableStringBytes)return false;
    const auto bytes=binary?value.m_rawData.size():0u;
    const auto oldDisplay=budget?content->m_text.size():0u;
    const auto oldValue=budget&&binary?(value.m_value.type()==DRW_Variant::STRING?value.m_value.content.s->size()
        :value.m_value.type()==DRW_Variant::BINARY?value.m_value.binary()->size():0u):0u;
    if(oldDisplay+oldValue>content->m_dxfRetainedTextBytes)return false;
    // Admit and construct both destinations before publishing either. A close
    // failure must not leave a binary mirror without its display/owner charge.
    if(binary&&value.m_value.type()==DRW_Variant::INVALID&&!reader->chargeTypedVariantNode())return false;
    DxfReadRetainedLeaseCheckpoint checkpoint(m_dxfRetainedStringLease);
    if(!retainDxfReadBytes(m_dxfRetainedStringLease,budget,bytes+display.size()))return false;
    DRW_Variant payload;if(binary)payload.addBinary(310,value.m_rawData);
    UTF8STRING text(display);
    std::size_t replaced=oldDisplay+oldValue;
    if(!releaseDxfRetainedStringBytes(replaced))return false;
    if(binary)value.m_value=std::move(payload);
    content->m_text=std::move(text);
    if(budget)content->m_dxfRetainedTextBytes=content->m_dxfRetainedTextBytes-oldDisplay-oldValue+bytes+display.size();
    checkpoint.commit();
    if(!complete){m_dxfUnsupportedData=true;m_semanticContentComplete=false;}
    m_dxfInCellValue=false;return true;
}
