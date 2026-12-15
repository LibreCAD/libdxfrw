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
constexpr std::int32_t kMaxLeaderVertices = 5000;
}

static void putDimHandles(dwgBufferW *buf, const dwgHandle& dimStyleH, const dwgHandle& blockH,
                          dwgBufferW *hBuf = nullptr);

bool DRW_Dimension::parseDwgDimensionHandles(DRW::Version version,
                                             dwgBuffer *buf,
                                             std::uint64_t handleEndBit) {
    if (buf == nullptr)
        return false;
    dwgBuffer probe = buf->forkIndependent();
    if (!parseDwgEntHandle(version, &probe, true, handleEndBit))
        return false;
    dwgHandle parsedDimStyle;
    dwgHandle parsedBlock;
    if (!readBoundedDwgHandle(probe, handleEndBit, 0, false, parsedDimStyle)
        || !readBoundedDwgHandle(probe, handleEndBit, 0, false, parsedBlock))
        return false;
    dimStyleH = parsedDimStyle;
    blockH = parsedBlock;
    *buf = probe;
    return true;
}

bool DRW_DimAligned::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    DRW_Dimension::resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        DRW_Dimension::resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer probe = sourceBuf->forkIndependent();
    if (!DRW_Dimension::parseDwg(version, &probe, nullptr, bs))
        return fail();
    buf = &probe;

    if (oType == 0x15)
        DRW_DBG("\n***************************** parsing dim linear *********************************************\n");
    else
        DRW_DBG("\n***************************** parsing dim aligned *********************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedDef1;
    DRW_Coord parsedDef2;
    DRW_Coord parsedDimPoint;
    double parsedOblique = 0.0;
    double parsedAngle = 0.0;
    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedDef1)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedDef2)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedDimPoint)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedOblique))
        return fail();
    if (oType == 0x15
        && !readBoundedBitDouble(*buf, bodyEndBit, parsedAngle))
        return fail();
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!std::isfinite(parsedOblique) || !std::isfinite(parsedAngle)
        || !finite(parsedDef1) || !finite(parsedDef2)
        || !finite(parsedDimPoint)) {
        return fail();
    }
    setPt3(parsedDef1); //def1
    setPt4(parsedDef2);
    setDefPoint(parsedDimPoint);
    setOb52(parsedOblique * ARAD);  // radians → degrees
    if (oType == 0x15)
        setAn50(parsedAngle * ARAD);
    else
        type |= 1;
    DRW_DBG("\n  type (70) final: "); DRW_DBG(type); DRW_DBG("\n");

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs, handleEndBit)
        || !parseDwgDimensionHandles(version, buf, handleEndBit)) {
        DRW_DBG("Failed: parseDwgEntHandle() in DRW_DimAligned::parseDwg()\n");
        return fail();
    }
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");

    //    RS crc;   //RS */
    if (!buf->isGood())
        return fail();
    *sourceBuf = probe;
    return true;
 }

bool DRW_DimRadial::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    DRW_Dimension::resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        DRW_Dimension::resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer probe = sourceBuf->forkIndependent();
    if (!DRW_Dimension::parseDwg(version, &probe, nullptr, bs))
        return fail();
    buf = &probe;

    DRW_DBG("\n***************************** parsing dim radial *********************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedDefPoint;
    DRW_Coord parsedCenter;
    double parsedLength = 0.0;
    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedDefPoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedCenter)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedLength)
        || !std::isfinite(parsedDefPoint.x)
        || !std::isfinite(parsedDefPoint.y)
        || !std::isfinite(parsedDefPoint.z)
        || !std::isfinite(parsedCenter.x)
        || !std::isfinite(parsedCenter.y)
        || !std::isfinite(parsedCenter.z)
        || !std::isfinite(parsedLength))
        return fail();
    setDefPoint(parsedDefPoint); //code 10
    DRW_DBG("defPoint: "); DRW_DBGPT(parsedDefPoint.x, parsedDefPoint.y,
                                      parsedDefPoint.z);
    setPt5(parsedCenter); //center pt  code 15
    DRW_DBG("\ncenter point: "); DRW_DBGPT(parsedCenter.x, parsedCenter.y,
                                           parsedCenter.z);
    setRa40(parsedLength); //leader length code 40
    DRW_DBG("\nleader length: "); DRW_DBG(getRa40());
    type |= 4;
    DRW_DBG("\n  type (70) final: "); DRW_DBG(type); DRW_DBG("\n");
    if (!buf->isGood())
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs, handleEndBit)
        || !parseDwgDimensionHandles(version, buf, handleEndBit)) {
        DRW_DBG("Failed: parseDwgEntHandle() in DRW_DimRadial::parseDwg()\n");
        return fail();
    }
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");

    //    RS crc;   //RS */
    if (!buf->isGood())
        return fail();
    *sourceBuf = probe;
    return true;
}

DRW_DimLargeRadial::DRW_DimLargeRadial(const DRW_DimLargeRadial& o)
    : DRW_DimRadial(o), overrideCenterPoint(o.overrideCenterPoint),
      jogPoint(o.jogPoint), jogAngle(o.jogAngle),
      m_largeRadialSubclassSeen(false) {
    eType = DRW::DIMRADIAL;
}

DRW_DimLargeRadial& DRW_DimLargeRadial::operator=(
    const DRW_DimLargeRadial& o) {
    if (this != &o) {
        DRW_DimRadial::operator=(o);
        overrideCenterPoint = o.overrideCenterPoint;
        jogPoint = o.jogPoint;
        jogAngle = o.jogAngle;
        m_largeRadialSubclassSeen = false;
        eType = DRW::DIMRADIAL;
    }
    return *this;
}

DRW_DimLargeRadial::DRW_DimLargeRadial(DRW_DimLargeRadial&& o) noexcept
    : DRW_DimRadial(o), overrideCenterPoint(o.overrideCenterPoint),
      jogPoint(o.jogPoint), jogAngle(o.jogAngle),
      m_largeRadialSubclassSeen(false) {
    eType = DRW::DIMRADIAL;
}

DRW_DimLargeRadial& DRW_DimLargeRadial::operator=(
    DRW_DimLargeRadial&& o) noexcept {
    if (this != &o) {
        DRW_DimRadial::operator=(o);
        overrideCenterPoint = o.overrideCenterPoint;
        jogPoint = o.jogPoint;
        jogAngle = o.jogAngle;
        m_largeRadialSubclassSeen = false;
        eType = DRW::DIMRADIAL;
    }
    return *this;
}

bool DRW_DimLargeRadial::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    if (code == 100) {
        const std::string_view s = reader->getStringView();
        if (s == "AcDbRadialDimensionLarge") {
            m_largeRadialSubclassSeen = true;
            return true;
        }
        return DRW_Dimension::parseCode(code, reader);
    }
    if (m_largeRadialSubclassSeen) {
        DRW_Coord chord;
        switch (code) {
        case 13: chord = getPt5(); chord.x = reader->getDouble(); setPt5(chord); return true;
        case 23: chord = getPt5(); chord.y = reader->getDouble(); setPt5(chord); return true;
        case 33: chord = getPt5(); chord.z = reader->getDouble(); setPt5(chord); return true;
        case 14: overrideCenterPoint.x = reader->getDouble(); return true;
        case 24: overrideCenterPoint.y = reader->getDouble(); return true;
        case 34: overrideCenterPoint.z = reader->getDouble(); return true;
        case 15: jogPoint.x = reader->getDouble(); return true;
        case 25: jogPoint.y = reader->getDouble(); return true;
        case 35: jogPoint.z = reader->getDouble(); return true;
        case 40: jogAngle = reader->getDouble(); return true;
        default: break;
        }
    }
    return DRW_Dimension::parseCode(code, reader);
}

bool DRW_DimLargeRadial::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    DRW_Dimension::resetDwgState();
    overrideCenterPoint = DRW_Coord{0.0, 0.0, 0.0};
    jogPoint = DRW_Coord{0.0, 0.0, 0.0};
    jogAngle = 0.0;
    m_largeRadialSubclassSeen = false;
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        DRW_Dimension::resetDwgState();
        overrideCenterPoint = DRW_Coord{0.0, 0.0, 0.0};
        jogPoint = DRW_Coord{0.0, 0.0, 0.0};
        jogAngle = 0.0;
        m_largeRadialSubclassSeen = false;
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer probe = sourceBuf->forkIndependent();
    if (!DRW_Dimension::parseDwg(version, &probe, nullptr, bs))
        return fail();
    buf = &probe;
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedDefPoint;
    DRW_Coord parsedJogPoint;
    DRW_Coord parsedChordPoint;
    DRW_Coord parsedOverrideCenter;
    double parsedJogAngle = 0.0;
    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedDefPoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedJogPoint)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedJogAngle)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedChordPoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedOverrideCenter)
        || !std::isfinite(parsedDefPoint.x)
        || !std::isfinite(parsedDefPoint.y)
        || !std::isfinite(parsedDefPoint.z)
        || !std::isfinite(parsedJogPoint.x)
        || !std::isfinite(parsedJogPoint.y)
        || !std::isfinite(parsedJogPoint.z)
        || !std::isfinite(parsedChordPoint.x)
        || !std::isfinite(parsedChordPoint.y)
        || !std::isfinite(parsedChordPoint.z)
        || !std::isfinite(parsedOverrideCenter.x)
        || !std::isfinite(parsedOverrideCenter.y)
        || !std::isfinite(parsedOverrideCenter.z)
        || !std::isfinite(parsedJogAngle))
        return fail();
    setDefPoint(parsedDefPoint);          // definition point (code 10)
    jogPoint = parsedJogPoint;            // jog vertex (code 15)
    jogAngle = parsedJogAngle;            // jog transverse angle (code 40)
    setPt5(parsedChordPoint);             // chord point (code 13)
    overrideCenterPoint = parsedOverrideCenter; // overridden center (code 14)
    type |= 4;                                  // radial dimension type bit
    if (!buf->isGood())
        return fail();
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs, handleEndBit)
        || !parseDwgDimensionHandles(version, buf, handleEndBit)) {
        return fail();
    }
    *sourceBuf = probe;
    return true;
}

bool DRW_DimDiametric::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    DRW_Dimension::resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        DRW_Dimension::resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer probe = sourceBuf->forkIndependent();
    if (!DRW_Dimension::parseDwg(version, &probe, nullptr, bs))
        return fail();
    buf = &probe;

    DRW_DBG("\n***************************** parsing dim diametric *********************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedCenter;
    DRW_Coord parsedDefPoint;
    double parsedLength = 0.0;
    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedCenter)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedDefPoint)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedLength)
        || !std::isfinite(parsedCenter.x)
        || !std::isfinite(parsedCenter.y)
        || !std::isfinite(parsedCenter.z)
        || !std::isfinite(parsedDefPoint.x)
        || !std::isfinite(parsedDefPoint.y)
        || !std::isfinite(parsedDefPoint.z)
        || !std::isfinite(parsedLength))
        return fail();
    setPt5(parsedCenter); //center pt  code 15
    DRW_DBG("center point: "); DRW_DBGPT(parsedCenter.x, parsedCenter.y,
                                          parsedCenter.z);
    setDefPoint(parsedDefPoint); //code 10
    DRW_DBG("\ndefPoint: "); DRW_DBGPT(parsedDefPoint.x, parsedDefPoint.y,
                                       parsedDefPoint.z);
    setRa40(parsedLength); //leader length code 40
    DRW_DBG("\nleader length: "); DRW_DBG(getRa40());
    type |= 3;
    DRW_DBG("\n  type (70) final: "); DRW_DBG(type); DRW_DBG("\n");
    if (!buf->isGood())
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs, handleEndBit)
        || !parseDwgDimensionHandles(version, buf, handleEndBit)) {
        DRW_DBG("Failed: parseDwgEntHandle() in DRW_DimDiametric::parseDwg()\n");
        return fail();
    }
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");

    //    RS crc;   //RS */
    if (!buf->isGood())
        return fail();
    *sourceBuf = probe;
    return true;
}

bool DRW_DimAngular::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    DRW_Dimension::resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        DRW_Dimension::resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer probe = sourceBuf->forkIndependent();
    if (!DRW_Dimension::parseDwg(version, &probe, nullptr, bs))
        return fail();
    buf = &probe;

    DRW_DBG("\n***************************** parsing dim angular *********************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedArcPoint;
    DRW_Coord parsedDef1;
    DRW_Coord parsedDef2;
    DRW_Coord parsedCenter;
    DRW_Coord parsedDefPoint;
    if (!readBoundedRawDouble(*buf, bodyEndBit, parsedArcPoint.x)
        || !readBoundedRawDouble(*buf, bodyEndBit, parsedArcPoint.y)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedDef1)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedDef2)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedCenter)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedDefPoint))
        return fail();
    parsedArcPoint.z = 0.0;
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!finite(parsedArcPoint) || !finite(parsedDef1) || !finite(parsedDef2)
        || !finite(parsedCenter) || !finite(parsedDefPoint))
        return fail();
    setPt6(parsedArcPoint); //code 16
    DRW_DBG("arc Point: "); DRW_DBGPT(parsedArcPoint.x, parsedArcPoint.y,
                                       parsedArcPoint.z);
    setPt3(parsedDef1); //def1  code 13
    DRW_DBG("\ndef1: "); DRW_DBGPT(parsedDef1.x, parsedDef1.y, parsedDef1.z);
    setPt4(parsedDef2); //def2  code 14
    DRW_DBG("\ndef2: "); DRW_DBGPT(parsedDef2.x, parsedDef2.y, parsedDef2.z);
    setPt5(parsedCenter); //center pt  code 15
    DRW_DBG("\ncenter point: "); DRW_DBGPT(parsedCenter.x, parsedCenter.y,
                                          parsedCenter.z);
    setDefPoint(parsedDefPoint); //code 10
    DRW_DBG("\ndefPoint: "); DRW_DBGPT(parsedDefPoint.x, parsedDefPoint.y,
                                       parsedDefPoint.z);
    type |= 0x02;
    DRW_DBG("\n  type (70) final: "); DRW_DBG(type); DRW_DBG("\n");
    if (!buf->isGood())
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs, handleEndBit)
        || !parseDwgDimensionHandles(version, buf, handleEndBit)) {
        DRW_DBG("Failed: parseDwgEntHandle() in DRW_DimAngular::parseDwg()\n");
        return fail();
    }
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");

    //    RS crc;   //RS */
    if (!buf->isGood())
        return fail();
    *sourceBuf = probe;
    return true;
}

bool DRW_DimAngular3p::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    DRW_Dimension::resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        DRW_Dimension::resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer probe = sourceBuf->forkIndependent();
    if (!DRW_Dimension::parseDwg(version, &probe, nullptr, bs))
        return fail();
    buf = &probe;

    DRW_DBG("\n***************************** parsing dim angular3p *********************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedDefPoint;
    DRW_Coord parsedDef1;
    DRW_Coord parsedDef2;
    DRW_Coord parsedCenter;
    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedDefPoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedDef1)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedDef2)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedCenter))
        return fail();
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!finite(parsedDefPoint) || !finite(parsedDef1) || !finite(parsedDef2)
        || !finite(parsedCenter))
        return fail();
    setDefPoint(parsedDefPoint); //code 10
    DRW_DBG("defPoint: "); DRW_DBGPT(parsedDefPoint.x, parsedDefPoint.y,
                                     parsedDefPoint.z);
    setPt3(parsedDef1); //def1  code 13
    DRW_DBG("\ndef1: "); DRW_DBGPT(parsedDef1.x, parsedDef1.y, parsedDef1.z);
    setPt4(parsedDef2); //def2  code 14
    DRW_DBG("\ndef2: "); DRW_DBGPT(parsedDef2.x, parsedDef2.y, parsedDef2.z);
    setPt5(parsedCenter); //center pt  code 15
    DRW_DBG("\ncenter point: "); DRW_DBGPT(parsedCenter.x, parsedCenter.y,
                                          parsedCenter.z);
    type |= 0x05;
    DRW_DBG("\n  type (70) final: "); DRW_DBG(type); DRW_DBG("\n");
    if (!buf->isGood())
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs, handleEndBit)
        || !parseDwgDimensionHandles(version, buf, handleEndBit)) {
        DRW_DBG("Failed: parseDwgEntHandle() in DRW_DimAngular3p::parseDwg()\n");
        return fail();
    }
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");

    //    RS crc;   //RS */
    if (!buf->isGood())
        return fail();
    *sourceBuf = probe;
    return true;
}

bool DRW_DimOrdinate::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    DRW_Dimension::resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        DRW_Dimension::resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer probe = sourceBuf->forkIndependent();
    if (!DRW_Dimension::parseDwg(version, &probe, nullptr, bs))
        return fail();
    buf = &probe;

    DRW_DBG("\n***************************** parsing dim ordinate *********************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedDefPoint;
    DRW_Coord parsedDef1;
    DRW_Coord parsedDef2;
    std::uint8_t type2 = 0;
    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedDefPoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedDef1)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedDef2)
        || !readBoundedRawChar8(*buf, bodyEndBit, type2))
        return fail();
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!finite(parsedDefPoint) || !finite(parsedDef1) || !finite(parsedDef2))
        return fail();
    setDefPoint(parsedDefPoint);
    DRW_DBG("defPoint: "); DRW_DBGPT(parsedDefPoint.x, parsedDefPoint.y,
                                     parsedDefPoint.z);
    setPt3(parsedDef1); //def1
    DRW_DBG("\ndef1: "); DRW_DBGPT(parsedDef1.x, parsedDef1.y, parsedDef1.z);
    setPt4(parsedDef2);
    DRW_DBG("\ndef2: "); DRW_DBGPT(parsedDef2.x, parsedDef2.y, parsedDef2.z);
    DRW_DBG("type2 (70) read: "); DRW_DBG(type2);
    // 0B.1: x-vs-y ordinate flag is DXF group-70 bit 6 (0x40), matching the
    // filter (rs_filterdxfrw.cpp `type & 64`) and the DWG parseCode path.
    // (Previously set bit 7/0x80, which the filter never checks.) The clear
    // mask 0xBF already clears 0x40. The DIMENSION base type byte (bit 7) is
    // a separate field — see :6141/:6409/:6660, NOT touched here.
    int parsedType = type;
    parsedType = (type2 & 1) ? parsedType | 0x40 : parsedType & 0xBF;
    DRW_DBG(" type (70) set: "); DRW_DBG(parsedType);
    parsedType |= 6;
    DRW_DBG("\n  type (70) final: "); DRW_DBG(parsedType); DRW_DBG("\n");

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs, handleEndBit)
        || !parseDwgDimensionHandles(version, buf, handleEndBit)) {
        DRW_DBG("Failed: parseDwgEntHandle() in DRW_DimAligned::parseDwg()\n");
        return fail();
    }
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");

    //    RS crc;   //RS */
    if (!buf->isGood())
        return fail();
    type = parsedType;
    *sourceBuf = probe;
    return true;
}

bool DRW_Dimension::encodeDwgDimBase(DRW::Version version, dwgBufferW *buf,
                                     dwgBufferW *strBuf) const {
    if (!std::isfinite(anonymousBlockScale.x)
        || !std::isfinite(anonymousBlockScale.y)
        || !std::isfinite(anonymousBlockScale.z)
        || !std::isfinite(anonymousBlockRotation))
        return false;
    // ODA §20.4.22: version RC present for R2010+ (mirrors parseDwg read at version > AC1021)
    if (version > DRW::AC1021)
        buf->putRawChar8(0);
    // R2007+: the dim text below is routed to strBuf (the separate string
    // stream) via the (strBuf ? strBuf : buf) selector in putVariableText.
    buf->put3BitDouble(extPoint);        // 3BD per ODA §20.4.22 (NOT BE, NO padding bits)
    const DRW_Coord dxfTextPoint = getDxfTextPoint();
    buf->putRawDouble(dxfTextPoint.x);
    buf->putRawDouble(dxfTextPoint.y);
    buf->putBitDouble(dxfTextPoint.z);
    // Reverse the parseDwg type-byte transformation:
    //   parseDwg bit0=0 → type bit7 set;  bit0=1 → type bit7 clear
    //   parseDwg bit1=1 → type bit5 set;  bit1=0 → type bit5 clear
    std::uint8_t rawByte = static_cast<std::uint8_t>(
        ((type & 0x80) ? 0 : 1) | ((type & 0x20) ? 2 : 0));
    buf->putRawChar8(rawByte);
    (strBuf ? strBuf : buf)->putVariableText(version, text);
    buf->putBitDouble(rot);
    buf->putBitDouble(hdir);
    // ODA §20.4.22: anonymous picture-block insertion scale and rotation are
    // distinct from the clone offset, line-spacing factor, and measurement.
    buf->put3BitDouble(anonymousBlockScale);
    buf->putBitDouble(anonymousBlockRotation);
    // R2000 (version > AC1014): alignment, spacing, line factor, measure
    buf->putBitShort(static_cast<std::uint16_t>(align));
    buf->putBitShort(static_cast<std::uint16_t>(linesty));
    buf->putBitDouble(linefactor);
    buf->putBitDouble(measureValue);
    if (version > DRW::AC1018) {
        buf->putBit(0); // unknown R2007+ bit
        buf->putBit(flipArrow1 ? 1 : 0);
        buf->putBit(flipArrow2 ? 1 : 0);
    }
    const DRW_Coord dxfClonePoint = getDxfClonePoint();
    buf->putRawDouble(dxfClonePoint.x);
    buf->putRawDouble(dxfClonePoint.y);
    return true;
}

static void putDimHandles(dwgBufferW *buf, const dwgHandle& dimStyleH, const dwgHandle& blockH,
                          dwgBufferW *hBuf){
    dwgBufferW *hb = hBuf ? hBuf : buf;
    dwgHandle dsH;
    dsH.code = 5;
    dsH.ref  = (dimStyleH.ref == 0) ? 0x15 : dimStyleH.ref;
    dsH.size = 0;
    if (dsH.ref != 0) { std::uint32_t t = dsH.ref; while (t != 0) { t >>= 8; ++dsH.size; } }
    hb->putHandle(dsH);

    dwgHandle bhH;
    bhH.code = (blockH.ref == 0) ? 0 : 5;
    bhH.ref  = blockH.ref;
    bhH.size = 0;
    if (bhH.ref != 0) { std::uint32_t t = bhH.ref; while (t != 0) { t >>= 8; ++bhH.size; } }
    hb->putHandle(bhH);
}

bool DRW_DimAligned::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs, dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            oType = 22;
            if (!encodeDwgCommon(version, body)
                || !encodeDwgDimBase(version, body, strings))
                return false;
            body->put3BitDouble(getPt3());      // def1
            body->put3BitDouble(getPt4());      // def2
            body->put3BitDouble(getDefPoint()); // defPoint
            body->putBitDouble(getOb52() / ARAD); // oblique: degrees → radians
            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            putDimHandles(body, dimStyleH, blockH, handles);
            return body->isGood() && (strings == nullptr || strings->isGood())
                && (handles == nullptr || handles->isGood());
        });
}

bool DRW_DimLinear::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs, dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            oType = 21;
            if (!encodeDwgCommon(version, body)
                || !encodeDwgDimBase(version, body, strings))
                return false;
            body->put3BitDouble(getPt3());      // def1
            body->put3BitDouble(getPt4());      // def2
            body->put3BitDouble(getDefPoint()); // defPoint
            body->putBitDouble(getOb52() / ARAD); // oblique: degrees → radians
            body->putBitDouble(getAn50() / ARAD); // rotation: degrees → radians
            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            putDimHandles(body, dimStyleH, blockH, handles);
            return body->isGood() && (strings == nullptr || strings->isGood())
                && (handles == nullptr || handles->isGood());
        });
}

bool DRW_DimRadial::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs, dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            oType = 25;
            if (!encodeDwgCommon(version, body)
                || !encodeDwgDimBase(version, body, strings))
                return false;
            body->put3BitDouble(getDefPoint()); // center point (code 10)
            body->put3BitDouble(getPt5());      // diameter point (code 15)
            body->putBitDouble(getRa40());      // leader length (code 40)
            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            putDimHandles(body, dimStyleH, blockH, handles);
            return body->isGood() && (strings == nullptr || strings->isGood())
                && (handles == nullptr || handles->isGood());
        });
}

bool DRW_DimLargeRadial::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                   std::uint32_t bs, dwgBufferW *strBuf,
                                   dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            oType = kDwgClassNum;
            if (!encodeDwgCommon(version, body)
                || !encodeDwgDimBase(version, body, strings))
                return false;
            body->put3BitDouble(getCenterPoint());    // definition point (10)
            body->put3BitDouble(jogPoint);            // jog vertex (15)
            body->putBitDouble(jogAngle);             // transverse angle (40)
            body->put3BitDouble(getChordPoint());     // chord point (13)
            body->put3BitDouble(overrideCenterPoint); // overridden center (14)
            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            putDimHandles(body, dimStyleH, blockH, handles);
            return body->isGood() && (strings == nullptr || strings->isGood())
                && (handles == nullptr || handles->isGood());
        });
}

bool DRW_DimDiametric::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs, dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            oType = 26;
            if (!encodeDwgCommon(version, body)
                || !encodeDwgDimBase(version, body, strings))
                return false;
            body->put3BitDouble(getPt5());      // first diameter point (15)
            body->put3BitDouble(getDefPoint()); // opposite point (10)
            body->putBitDouble(getRa40());     // leader length (40)
            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            putDimHandles(body, dimStyleH, blockH, handles);
            return body->isGood() && (strings == nullptr || strings->isGood())
                && (handles == nullptr || handles->isGood());
        });
}

bool DRW_DimAngular::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs, dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            oType = 24;
            if (!encodeDwgCommon(version, body)
                || !encodeDwgDimBase(version, body, strings))
                return false;
            // arcPoint is 2RD (not 3BD) in parseDwg — only x and y
            const DRW_Coord dxfArcPoint = getDxfArcPoint();
            body->putRawDouble(dxfArcPoint.x);
            body->putRawDouble(dxfArcPoint.y);
            body->put3BitDouble(getPt3());      // def1 (line 1 start)
            body->put3BitDouble(getPt4());      // def2 (line 1 end)
            body->put3BitDouble(getPt5());      // circlePoint (center)
            body->put3BitDouble(getDefPoint()); // defPoint
            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            putDimHandles(body, dimStyleH, blockH, handles);
            return body->isGood() && (strings == nullptr || strings->isGood())
                && (handles == nullptr || handles->isGood());
        });
}

bool DRW_DimAngular3p::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs, dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            oType = 23;
            if (!encodeDwgCommon(version, body)
                || !encodeDwgDimBase(version, body, strings))
                return false;
            body->put3BitDouble(getDefPoint()); // defPoint (code 10)
            body->put3BitDouble(getPt3());      // def1 (code 13)
            body->put3BitDouble(getPt4());      // def2 (code 14)
            body->put3BitDouble(getPt5());      // center / vertex (code 15)
            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            putDimHandles(body, dimStyleH, blockH, handles);
            return body->isGood() && (strings == nullptr || strings->isGood())
                && (handles == nullptr || handles->isGood());
        });
}

DRW_DimArc::DRW_DimArc(const DRW_DimArc& o)
    : DRW_Dimension(o), leaderPt2(o.leaderPt2),
      arcStartAngle(o.arcStartAngle), arcEndAngle(o.arcEndAngle),
      arcSymbol(o.arcSymbol), isPartial(o.isPartial), hasLeader(o.hasLeader),
      m_arcSubclassSeen(false) {
    eType = DRW::DIMARC;
}

DRW_DimArc& DRW_DimArc::operator=(const DRW_DimArc& o) {
    if (this != &o) {
        DRW_Dimension::operator=(o);
        leaderPt2 = o.leaderPt2;
        arcStartAngle = o.arcStartAngle;
        arcEndAngle = o.arcEndAngle;
        arcSymbol = o.arcSymbol;
        isPartial = o.isPartial;
        hasLeader = o.hasLeader;
        m_arcSubclassSeen = false;
        eType = DRW::DIMARC;
    }
    return *this;
}

DRW_DimArc::DRW_DimArc(DRW_DimArc&& o) noexcept
    : DRW_Dimension(o), leaderPt2(o.leaderPt2),
      arcStartAngle(o.arcStartAngle), arcEndAngle(o.arcEndAngle),
      arcSymbol(o.arcSymbol), isPartial(o.isPartial), hasLeader(o.hasLeader),
      m_arcSubclassSeen(false) {
    eType = DRW::DIMARC;
}

DRW_DimArc& DRW_DimArc::operator=(DRW_DimArc&& o) noexcept {
    if (this != &o) {
        DRW_Dimension::operator=(o);
        leaderPt2 = o.leaderPt2;
        arcStartAngle = o.arcStartAngle;
        arcEndAngle = o.arcEndAngle;
        arcSymbol = o.arcSymbol;
        isPartial = o.isPartial;
        hasLeader = o.hasLeader;
        m_arcSubclassSeen = false;
        eType = DRW::DIMARC;
    }
    return *this;
}

bool DRW_DimArc::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 100) {
        const std::string_view s = reader->getStringView();
        if (s == "AcDbArcDimension") {
            m_arcSubclassSeen = true;
            return true;
        }
        // Fall through for AcDbEntity / AcDbDimension so base classes see them
        return DRW_Dimension::parseCode(code, reader);
    }
    if (m_arcSubclassSeen) {
        switch (code) {
        case 40: arcStartAngle = reader->getDouble();         return true;
        case 41: arcEndAngle   = reader->getDouble();         return true;
        case 70: isPartial     = reader->getInt32() != 0;    return true;
        case 71: hasLeader     = reader->getInt32() != 0;    return true;
        }
    }
    switch (code) {
    case 17: leaderPt2.x = reader->getDouble(); return true;
    case 27: leaderPt2.y = reader->getDouble(); return true;
    case 37: leaderPt2.z = reader->getDouble(); return true;
    }
    return DRW_Dimension::parseCode(code, reader);
}

bool DRW_DimArc::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    DRW_Dimension::resetDwgState();
    leaderPt2 = DRW_Coord{0.0, 0.0, 0.0};
    arcStartAngle = 0.0;
    arcEndAngle = 0.0;
    arcSymbol = 0;
    isPartial = false;
    hasLeader = false;
    m_arcSubclassSeen = false;
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        DRW_Dimension::resetDwgState();
        leaderPt2 = DRW_Coord{0.0, 0.0, 0.0};
        arcStartAngle = 0.0;
        arcEndAngle = 0.0;
        arcSymbol = 0;
        isPartial = false;
        hasLeader = false;
        m_arcSubclassSeen = false;
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer probe = sourceBuf->forkIndependent();
    if (!DRW_Dimension::parseDwg(version, &probe, nullptr, bs))
        return fail();
    buf = &probe;
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedDefPoint;
    DRW_Coord parsedDef1;
    DRW_Coord parsedDef2;
    DRW_Coord parsedCenter;
    DRW_Coord parsedLeaderPoint1;
    DRW_Coord parsedLeaderPoint2;
    bool parsedPartial = false;
    double parsedStartAngle = 0.0;
    double parsedEndAngle = 0.0;
    bool parsedHasLeader = false;
    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedDefPoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedDef1)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedDef2)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedCenter)
        || !readBoundedBit(*buf, bodyEndBit, parsedPartial)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedStartAngle)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedEndAngle)
        || !readBoundedBit(*buf, bodyEndBit, parsedHasLeader)
        // ODA §20.4.19: leader points are unconditional in the stream.
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedLeaderPoint1)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedLeaderPoint2))
        return fail();
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!finite(parsedDefPoint) || !finite(parsedDef1) || !finite(parsedDef2)
        || !finite(parsedCenter) || !finite(parsedLeaderPoint1)
        || !finite(parsedLeaderPoint2) || !std::isfinite(parsedStartAngle)
        || !std::isfinite(parsedEndAngle))
        return fail();
    setDefPoint(parsedDefPoint);
    setPt3(parsedDef1);
    setPt4(parsedDef2);
    setPt5(parsedCenter);
    setPt6(parsedLeaderPoint1);
    leaderPt2 = parsedLeaderPoint2;
    isPartial = parsedPartial;
    arcStartAngle = parsedStartAngle;
    arcEndAngle = parsedEndAngle;
    hasLeader = parsedHasLeader;
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs, handleEndBit)
        || !parseDwgDimensionHandles(version, buf, handleEndBit))
        return fail();
    *sourceBuf = probe;
    return true;
}

bool DRW_DimArc::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                             dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            oType = DRW_DimArc::kDwgClassNum;
            if (!encodeDwgCommon(version, body)
                || !encodeDwgDimBase(version, body, strings))
                return false;
            body->put3BitDouble(getDefPoint()); // arc dim-line point (10)
            body->put3BitDouble(getPt3());      // extension line 1 (13)
            body->put3BitDouble(getPt4());      // extension line 2 (14)
            body->put3BitDouble(getPt5());      // arc center (15)
            body->putBit(isPartial ? 1 : 0);
            body->putBitDouble(arcStartAngle);
            body->putBitDouble(arcEndAngle);
            body->putBit(hasLeader ? 1 : 0);
            // ODA §20.4.19: leader points are unconditional.
            const DRW_Coord lp1 = hasLeader ? getDxfArcPoint() : getPt3();
            const DRW_Coord lp2 = hasLeader ? leaderPt2 : getPt4();
            body->put3BitDouble(lp1);
            body->put3BitDouble(lp2);
            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            putDimHandles(body, dimStyleH, blockH, handles);
            return body->isGood() && (strings == nullptr || strings->isGood())
                && (handles == nullptr || handles->isGood());
        });
}

bool DRW_DimOrdinate::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs, dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            oType = 20;
            if (!encodeDwgCommon(version, body)
                || !encodeDwgDimBase(version, body, strings))
                return false;
            body->put3BitDouble(getDefPoint()); // origin/definition point (10)
            body->put3BitDouble(getPt3());      // feature location point (13)
            body->put3BitDouble(getPt4());      // leader end point (14)
            // type2 carries the x-vs-y ordinate flag (bit 6 / 0x40).
            const std::uint8_t type2byte = (type & 0x40) ? 1 : 0;
            body->putRawChar8(type2byte);
            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            putDimHandles(body, dimStyleH, blockH, handles);
            return body->isGood() && (strings == nullptr || strings->isGood())
                && (handles == nullptr || handles->isGood());
        });
}

bool DRW_Leader::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    const auto vertexForField = [this](std::size_t component)
            -> std::shared_ptr<DRW_Coord> {
        if (component >= m_dxfVertexFieldCounts.size())
            return nullptr;
        std::uint32_t& occurrence = m_dxfVertexFieldCounts[component];
        if (occurrence >= static_cast<std::uint32_t>(kMaxLeaderVertices))
            return nullptr;
        const bool parserHasNoVertexFields = std::all_of(
            m_dxfVertexFieldCounts.cbegin(), m_dxfVertexFieldCounts.cend(),
            [](std::uint32_t count) { return count == 0; });
        if (component == 0u && occurrence == 0u && parserHasNoVertexFields
            && vertexlist.size()
                >= static_cast<std::size_t>(kMaxLeaderVertices))
            return nullptr;
        const std::size_t index = occurrence;
        if (index >= vertexlist.size()) {
            const std::size_t required = index + 1u;
            std::vector<std::shared_ptr<DRW_Coord>> additions;
            const std::size_t missing = required - vertexlist.size();
            if (!DRW::reserve(additions, static_cast<int>(missing)))
                return nullptr;
            for (std::size_t i = 0; i < missing; ++i) {
                std::shared_ptr<DRW_Coord> point = makeCoordNoThrow();
                if (!point)
                    return nullptr;
                additions.push_back(std::move(point));
            }
            if (!DRW::reserve(vertexlist, static_cast<int>(required)))
                return nullptr;
            for (std::shared_ptr<DRW_Coord>& point : additions)
                vertexlist.push_back(std::move(point));
        }
        if (!vertexlist[index])
            return nullptr;
        vertexpoint = vertexlist[index];
        ++occurrence;
        return vertexpoint;
    };
    switch (code) {
    case 3:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedStyleBytes, style,
                reader->getUtf8String()))
            return false;
        break;
    case 71:
        arrow = reader->getInt32();
        break;
    case 72:
        leadertype = reader->getInt32();
        break;
    case 73:
        flag = reader->getInt32();
        break;
    case 74:
        hookline = reader->getInt32();
        break;
    case 75:
        hookflag = reader->getInt32();
        break;
    case 76:
        vertnum = reader->getInt32();
        hasVertexCount = true;
        break;
    case 77:
        coloruse = reader->getInt32();
        break;
    case 40:
        textheight = reader->getDouble();
        break;
    case 41:
        textwidth = reader->getDouble();
        break;
    case 10: {
        const auto point = vertexForField(0u);
        if (!point)
            return false;
        point->x = reader->getDouble();
        break; }
    case 20: {
        const auto point = vertexForField(1u);
        if (!point)
            return false;
        point->y = reader->getDouble();
        break; }
    case 30: {
        const auto point = vertexForField(2u);
        if (!point)
            return false;
        point->z = reader->getDouble();
        break; }
    case 340:
        annotHandle = reader->getHandleString();
        break;
    case 210:
        extrusionPoint.x = reader->getDouble();
        break;
    case 220:
        extrusionPoint.y = reader->getDouble();
        break;
    case 230:
        extrusionPoint.z = reader->getDouble();
        break;
    case 211:
        horizdir.x = reader->getDouble();
        break;
    case 221:
        horizdir.y = reader->getDouble();
        break;
    case 231:
        horizdir.z = reader->getDouble();
        break;
    case 212:
        offsetblock.x = reader->getDouble();
        break;
    case 222:
        offsetblock.y = reader->getDouble();
        break;
    case 232:
        offsetblock.z = reader->getDouble();
        break;
    case 213:
        offsettext.x = reader->getDouble();
        break;
    case 223:
        offsettext.y = reader->getDouble();
        break;
    case 233:
        offsettext.z = reader->getDouble();
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }

    return true;
}

bool DRW_Leader::validatePayloadFields() const {
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if ((arrow != 0 && arrow != 1) || (hookline != 0 && hookline != 1)
        || (hookflag != 0 && hookflag != 1) || leadertype < 0
        || leadertype > 1 || flag < 0 || flag > 3
        || coloruse < 0
        || coloruse > static_cast<int>(std::numeric_limits<std::uint16_t>::max())
        || vertexlist.size() > static_cast<std::size_t>(kMaxLeaderVertices)
        || !std::isfinite(textheight) || !std::isfinite(textwidth)
        || !finite(origin) || !finite(extrusionPoint) || !finite(horizdir)
        || !finite(offsetblock) || !finite(offsettext)) {
        return false;
    }
    return std::all_of(vertexlist.begin(), vertexlist.end(),
                       [&finite](const std::shared_ptr<DRW_Coord>& point) {
                           return point != nullptr && finite(*point);
                       });
}

bool DRW_Leader::validateDxf() const {
    if (!validatePayloadFields())
        return false;
    const bool parsedVertexFields = std::any_of(
        m_dxfVertexFieldCounts.cbegin(), m_dxfVertexFieldCounts.cend(),
        [](std::uint32_t count) { return count != 0; });
    if (parsedVertexFields
        && m_dxfVertexFieldCounts[0] != vertexlist.size())
        return false;
    // Autodesk specifies group76 as ignored for OPEN. Keep its source value
    // and presence for compatibility, but actual bounded vertices determine
    // the geometry. The writer already emits the canonical actual count.
    if (hasVertexCount && (vertnum < 0
        || static_cast<std::size_t>(vertnum) != vertexlist.size()))
        DRW_DBG("Ignoring advisory DXF LEADER vertex count\n");
    return true;
}

void DRW_Leader::resetDwgState() {
    DRW_Entity::reset();
    style.clear();
    m_dxfRetainedStyleBytes = 0u;
    arrow = 1;
    leadertype = 0;
    flag = 3;
    hookline = 1;
    hookflag = 1;
    textheight = 1.0;
    textwidth = 1.0;
    vertnum = 0;
    coloruse = 7;
    annotHandle = 0;
    origin = DRW_Coord{0.0, 0.0, 0.0};
    extrusionPoint = DRW_Coord{0.0, 0.0, 1.0};
    horizdir = DRW_Coord{1.0, 0.0, 0.0};
    offsetblock = DRW_Coord{0.0, 0.0, 0.0};
    offsettext = DRW_Coord{0.0, 0.0, 0.0};
    vertexlist.clear();
    vertexpoint.reset();
    m_dxfVertexFieldCounts.fill(0);
    hasVertexCount = false;
    dimStyleH = dwgHandle{};
    AnnotH = dwgHandle{};
}

bool DRW_Leader::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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

    dwgBuffer sBuff = buf->forkIndependent();
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {//2007+
        sBuf = &sBuff; //separate buffer for strings
    }
    bool ret = DRW_Entity::parseDwg(version, buf, sBuf, bs);
    if (!ret || !buf->isGood() || !sBuf->isGood())
        return fail();
    DRW_DBG("\n***************************** parsing leader *********************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    bool ignoredBit = false;
    std::uint16_t ignoredShort = 0;
    std::uint16_t parsedAnnotationType = 0;
    std::uint16_t parsedLeaderType = 0;
    if (!readBoundedBit(*buf, bodyEndBit, ignoredBit)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedAnnotationType)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedLeaderType))
        return fail();
    if (parsedAnnotationType > 3 || parsedLeaderType > 1)
        return fail();
    DRW_DBG(" Path type "); DRW_DBG(parsedLeaderType);
    std::uint32_t parsedPointCount = 0;
    if (!readTableBodyCount(version, buf, objSize, kMaxLeaderVertices, 6,
                            parsedPointCount))
        return fail();
    const std::int32_t nPt = static_cast<std::int32_t>(parsedPointCount);
    DRW_DBG(" Num pts "); DRW_DBG(nPt);
    std::uint64_t pointBits = 0;
    if (!dwgSafety::multiply(parsedPointCount, 6, pointBits)
        || !proxyEntityHasBits(*buf, bodyEndBit, pointBits))
        return fail();

    // add vertexes
    std::vector<std::shared_ptr<DRW_Coord>> parsedVertices;
    if (!DRW::reserve(parsedVertices, nPt))
        return fail();
    for (std::uint32_t i = 0; i < parsedPointCount; i++){
        DRW_Coord vertex;
        if (!readBoundedBitCoord(*buf, bodyEndBit, vertex))
            return fail();
        parsedVertices.push_back(std::make_shared<DRW_Coord>(vertex));
        DRW_DBG("\nvertex "); DRW_DBGPT(vertex.x, vertex.y, vertex.z);
    }
    DRW_Coord parsedOrigin;
    DRW_Coord parsedExtrusion;
    DRW_Coord parsedHorizdir;
    DRW_Coord parsedOffsetblock;
    DRW_Coord parsedOffsettext{0.0, 0.0, 0.0};
    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedOrigin)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedExtrusion)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedHorizdir)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedOffsetblock))
        return fail();
    DRW_DBG("\norigin "); DRW_DBGPT(parsedOrigin.x, parsedOrigin.y, parsedOrigin.z);
    // ODA §20.4.47: Extrusion is plain 3DPOINT (3BD), not BE — confirmed by libreDWG dwg.spec:3439
    if (leaderHasEndpointProjection(version)) {
        if (!readBoundedBitCoord(*buf, bodyEndBit, parsedOffsettext))
            return fail();
        DRW_DBG("\nEndptproj "); DRW_DBGPT(parsedOffsettext.x, parsedOffsettext.y, parsedOffsettext.z);
    }
    if (version < DRW::AC1015) { //R14 -
        double ignoredDouble = 0.0;
        if (!readBoundedBitDouble(*buf, bodyEndBit, ignoredDouble))
            return fail();
    }
    double parsedTextheight = 0.0;
    double parsedTextwidth = 0.0;
    bool parsedHookline = false;
    bool parsedArrow = false;
    std::uint16_t parsedColoruse = 7;
    if ((leaderHasTextBox(version)
         && (!readBoundedBitDouble(*buf, bodyEndBit, parsedTextheight)
             || !readBoundedBitDouble(*buf, bodyEndBit, parsedTextwidth)))
        || !readBoundedBit(*buf, bodyEndBit, parsedHookline)
        || !readBoundedBit(*buf, bodyEndBit, parsedArrow))
        return fail();
    DRW_DBG("\ntextheight "); DRW_DBG(parsedTextheight); DRW_DBG(" textwidth "); DRW_DBG(parsedTextwidth);
    DRW_DBG(" hookline "); DRW_DBG(parsedHookline); DRW_DBG(" arrow flag "); DRW_DBG(parsedArrow);

    // ODA §20.4.47 places arrowhead type immediately after the hook and
    // arrow flags in every DWG version.  R2000+ keeps the field even though
    // the remaining legacy arrowhead data is absent.
    if (!readBoundedBitShort(*buf, bodyEndBit, ignoredShort))
        return fail();
    if (version < DRW::AC1015) { //R14 -
        double ignoredDimSize = 0.0;
        if (!readBoundedBitDouble(*buf, bodyEndBit, ignoredDimSize)
            || !readBoundedBit(*buf, bodyEndBit, ignoredBit)
            || !readBoundedBit(*buf, bodyEndBit, ignoredBit)
            || !readBoundedBitShort(*buf, bodyEndBit, ignoredShort)
            || !readBoundedBitShort(*buf, bodyEndBit, parsedColoruse)
            || !readBoundedBit(*buf, bodyEndBit, ignoredBit)
            || !readBoundedBit(*buf, bodyEndBit, ignoredBit))
            return fail();
    } else { //R2000+
        if (!readBoundedBit(*buf, bodyEndBit, ignoredBit)
            || !readBoundedBit(*buf, bodyEndBit, ignoredBit))
            return fail();
    }
    DRW_DBG("\n");
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();

    dwgBuffer handleProbe = buf->forkIndependent();
    ret = DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                         handleEndBit);
    if (!ret || !handleProbe.isGood())
        return fail();
    DRW_DBG("Remaining bytes: "); DRW_DBG(handleProbe.numRemainingBytes()); DRW_DBG("\n");
    dwgHandle parsedAnnotH;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, false,
                              parsedAnnotH))
        return fail();
    dwgHandle parsedDimStyleH;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, false,
                              parsedDimStyleH))
        return fail(); /* H 7 STYLE (hard pointer) */
    DRW_DBG("annot block Handle: "); DRW_DBGHL(parsedAnnotH.code, parsedAnnotH.size, parsedAnnotH.ref); DRW_DBG("\n");
    DRW_DBG("dim style Handle: "); DRW_DBGHL(parsedDimStyleH.code, parsedDimStyleH.size, parsedDimStyleH.ref); DRW_DBG("\n");
    DRW_DBG("Remaining bytes: "); DRW_DBG(handleProbe.numRemainingBytes()); DRW_DBG("\n");
//    RS crc;   //RS */
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!handleProbe.isGood() || !sBuf->isGood()
        || !finite(parsedOrigin) || !finite(parsedExtrusion)
        || !finite(parsedHorizdir) || !finite(parsedOffsetblock)
        || !finite(parsedOffsettext) || !std::isfinite(parsedTextheight)
        || !std::isfinite(parsedTextwidth)
        || !std::all_of(parsedVertices.begin(), parsedVertices.end(),
                         [](const std::shared_ptr<DRW_Coord>& point) {
                             return point != nullptr
                                 && std::isfinite(point->x)
                                 && std::isfinite(point->y)
                                 && std::isfinite(point->z);
                         }))
        return fail();
    *sourceBuf = handleProbe;
    flag = static_cast<int>(parsedAnnotationType);
    leadertype = parsedLeaderType;
    vertnum = nPt;
    origin = parsedOrigin;
    extrusionPoint = parsedExtrusion;
    horizdir = parsedHorizdir;
    offsetblock = parsedOffsetblock;
    offsettext = parsedOffsettext;
    textheight = parsedTextheight;
    textwidth = parsedTextwidth;
    hookline = parsedHookline;
    arrow = parsedArrow;
    coloruse = static_cast<int>(parsedColoruse);
    AnnotH = parsedAnnotH;
    annotHandle = AnnotH.ref;
    dimStyleH = parsedDimStyleH;
    vertexlist = std::move(parsedVertices);
    return true;
}

bool DRW_MLeader::parseDxfContextCode(int code, const std::unique_ptr<dxfReader>& reader){
    try {
        switch (code) {                              // block open/close markers
        case 300:
            if (m_dxfCtxState != 0
                || reader->getStringView() != "CONTEXT_DATA{")
                return false;
            m_dxfCtxState = 1;
            m_dxfBlockTransformIndex = 0;
            return true;
        case 301:
            if (m_dxfCtxState != 1 || reader->getStringView() != "}")
                return false;
            m_dxfCtxState = 0;
            return true;
        case 302:
            if (m_dxfCtxState != 1 || reader->getStringView() != "LEADER{"
                || context.roots.size() >= static_cast<std::size_t>(kMaxMLeaderItems)
                || !DRW::reserve(
                    context.roots,
                    static_cast<int>(context.roots.size() + 1u)))
                return false;
            context.roots.emplace_back();
            m_dxfCtxState = 2;
            return true;
        case 303:
            if (m_dxfCtxState != 2 || reader->getStringView() != "}")
                return false;
            m_dxfCtxState = 1;
            return true;
        case 304:
            if (m_dxfCtxState == 1) {
                if (!context.hasTextContents)
                    return false;
                return replaceDxfRetainedStringField(
                    reader, m_dxfRetainedContextTextBytes,
                    context.textLabel, reader->getUtf8String());
            }
            if (m_dxfCtxState != 2
                || reader->getStringView() != "LEADER_LINE{"
                || context.roots.empty()
                || context.roots.back().leaderLines.size()
                       >= static_cast<std::size_t>(kMaxMLeaderItems)
                || !DRW::reserve(
                    context.roots.back().leaderLines,
                    static_cast<int>(
                        context.roots.back().leaderLines.size() + 1u)))
                return false;
            context.roots.back().leaderLines.emplace_back();
            m_dxfLineVertexComponentCounts.fill(0u);
            m_dxfCtxState = 3;
            return true;
        case 305:
            if (m_dxfCtxState != 3 || reader->getStringView() != "}")
                return false;
            if (context.roots.empty()
                || context.roots.back().leaderLines.empty()
                || m_dxfLineVertexComponentCounts[0]
                    != context.roots.back().leaderLines.back().points.size()
                || m_dxfLineVertexComponentCounts[1]
                    > m_dxfLineVertexComponentCounts[0]
                || m_dxfLineVertexComponentCounts[2]
                    > m_dxfLineVertexComponentCounts[0])
                return false;
            m_dxfLineVertexComponentCounts.fill(0u);
            m_dxfCtxState = 2;
            return true;
        default: break;
        }

        if (m_dxfCtxState == 0)
            return false;                            // entity level — parseCode handles it

        if (m_dxfCtxState == 3) {                    // LEADER_LINE{}: a polyline + overrides
            DRW_MLeaderRoot* root = context.roots.empty() ? nullptr : &context.roots.back();
            DRW_MLeaderLeaderLine* line =
                (root && !root->leaderLines.empty()) ? &root->leaderLines.back() : nullptr;
            const auto assignVertexComponent = [this, &reader, line](
                std::size_t component) {
                if (line == nullptr
                    || component >= m_dxfLineVertexComponentCounts.size())
                    return false;
                std::size_t& count =
                    m_dxfLineVertexComponentCounts[component];
                if (count >= static_cast<std::size_t>(kMaxLeaderVertices)
                    || count > line->points.size())
                    return false;
                if (count == line->points.size()) {
                    if (!DRW::reserve(
                            line->points,
                            static_cast<int>(line->points.size() + 1u)))
                        return false;
                    line->points.emplace_back();
                }
                const double value = reader->getDouble();
                DRW_Coord& point = line->points[count];
                if (component == 0u)
                    point.x = value;
                else if (component == 1u)
                    point.y = value;
                else
                    point.z = value;
                ++count;
                return true;
            };
            if (line) switch (code) {
                case 10: return assignVertexComponent(0u);
                case 20: return assignVertexComponent(1u);
                case 30: return assignVertexComponent(2u);
                case 40: line->arrowSize = reader->getDouble(); return true;
                case 90: line->segmentIndex = reader->getInt32(); return true;
                case 91: line->leaderLineIndex = reader->getInt32(); return true;
                case 92:
                    line->color = reader->getInt32();
                    line->colorDwgMethod = 0xFFu;
                    line->colorDwgFlags = 0u;
                    line->colorDwgIndex = 0u;
                    line->colorDwgMetadataPresent = false;
                    return true;
                case 93: line->overrideFlags = reader->getInt32(); return true;
                case 170: line->leaderType = reader->getInt32(); return true;
                case 171: line->lineWeight = reader->getInt32(); return true;
                case 340:
                    line->lineTypeHandle.ref = reader->getHandleString();
                    line->lineTypeHandle.ref64 = line->lineTypeHandle.ref;
                    return true;
                case 341:
                    line->arrowHandle.ref = reader->getHandleString();
                    line->arrowHandle.ref64 = line->arrowHandle.ref;
                    return true;
                case 11:
                    if (line->breaks.size()
                            >= static_cast<std::size_t>(kMaxMLeaderItems)
                        || !DRW::reserve(
                            line->breaks,
                            static_cast<int>(line->breaks.size() + 1u)))
                        return false;
                    line->breaks.emplace_back(
                        DRW_Coord{reader->getDouble(), 0.0, 0.0},
                        DRW_Coord{});
                    return true;
                case 21:
                    if (!line->breaks.empty())
                        line->breaks.back().first.y = reader->getDouble();
                    return true;
                case 31:
                    if (!line->breaks.empty())
                        line->breaks.back().first.z = reader->getDouble();
                    return true;
                case 12:
                    if (!line->breaks.empty())
                        line->breaks.back().second.x = reader->getDouble();
                    return true;
                case 22:
                    if (!line->breaks.empty())
                        line->breaks.back().second.y = reader->getDouble();
                    return true;
                case 32:
                    if (!line->breaks.empty())
                        line->breaks.back().second.z = reader->getDouble();
                    return true;
                default: break;
            }
            return false;                            // never silently drop an unmodeled line field
        }

        if (m_dxfCtxState == 2) {                     // LEADER{}: one root attachment
            DRW_MLeaderRoot* root = context.roots.empty() ? nullptr : &context.roots.back();
            if (root) switch (code) {
                case 290: root->isContentValid = (reader->getInt32() != 0); return true;
                case 291: root->unknown291 = (reader->getInt32() != 0); return true;
                case 10: root->connectionPoint.x = reader->getDouble(); return true;
                case 20: root->connectionPoint.y = reader->getDouble(); return true;
                case 30: root->connectionPoint.z = reader->getDouble(); return true;
                case 11: root->direction.x = reader->getDouble(); return true;
                case 21: root->direction.y = reader->getDouble(); return true;
                case 31: root->direction.z = reader->getDouble(); return true;
                case 90: root->leaderIndex = reader->getInt32(); return true;
                case 40: root->landingDistance = reader->getDouble(); return true;
                case 271: root->attachmentDirection = reader->getInt32(); return true;
                case 12:
                    if (root->breaks.size()
                            >= static_cast<std::size_t>(kMaxMLeaderItems)
                        || !DRW::reserve(
                            root->breaks,
                            static_cast<int>(root->breaks.size() + 1u)))
                        return false;
                    root->breaks.emplace_back(
                        DRW_Coord{reader->getDouble(), 0.0, 0.0},
                        DRW_Coord{});
                    return true;
                case 22:
                    if (!root->breaks.empty())
                        root->breaks.back().first.y = reader->getDouble();
                    return true;
                case 32:
                    if (!root->breaks.empty())
                        root->breaks.back().first.z = reader->getDouble();
                    return true;
                case 13:
                    if (!root->breaks.empty())
                        root->breaks.back().second.x = reader->getDouble();
                    return true;
                case 23:
                    if (!root->breaks.empty())
                        root->breaks.back().second.y = reader->getDouble();
                    return true;
                case 33:
                    if (!root->breaks.empty())
                        root->breaks.back().second.z = reader->getDouble();
                    return true;
                default: break;
            }
            return false;                            // never silently drop an unmodeled root field
        }

        // Autodesk's context table and the ODA DWG layout make these branch
        // payloads conditional on their presence flags.  Keep DXF import
        // fail-closed when a producer supplies a branch payload while its
        // flag is false: the typed model cannot otherwise preserve the
        // distinction between absent fields and default-valued fields, and
        // the writer would omit the payload on re-export.
        const bool textPayloadCode = [code]() {
            switch (code) {
            case 11: case 21: case 31: case 340:
            case 12: case 22: case 32:
            case 13: case 23: case 33:
            case 42: case 43: case 44: case 45:
            case 170: case 90: case 171: case 91:
            case 141: case 92: case 291: case 292: case 173:
            case 293: case 142: case 143: case 294: case 144:
            case 295:
                return true;
            default:
                return false;
            }
        }();
        if (textPayloadCode && !context.hasTextContents)
            return false;

        const bool blockPayloadCode = [code]() {
            switch (code) {
            case 341: case 14: case 24: case 34:
            case 15: case 25: case 35:
            case 16: case 26: case 36:
            case 46: case 93: case 47:
                return true;
            default:
                return false;
            }
        }();
        if (blockPayloadCode && !context.hasContentsBlock)
            return false;

        switch (code) {                              // m_dxfCtxState == 1: CONTEXT_DATA{}
        case 40: context.overallScale = reader->getDouble(); return true;
        case 10: context.contentBasePoint.x = reader->getDouble(); return true;
        case 20: context.contentBasePoint.y = reader->getDouble(); return true;
        case 30: context.contentBasePoint.z = reader->getDouble(); return true;
        case 41: context.textHeight = reader->getDouble(); return true;
        case 140: context.arrowHeadSize = reader->getDouble(); return true;
        case 145: context.landingGap = reader->getDouble(); return true;
        case 174: context.styleLeftAttach = reader->getInt32(); return true;
        case 175: context.styleRightAttach = reader->getInt32(); return true;
        case 176: context.textAlignType = reader->getInt32(); return true;
        case 177: context.attachmentType = reader->getInt32(); return true;
        case 290: context.hasTextContents = (reader->getInt32() != 0); return true;
        /* text-content branch */
        case 11: context.textNormal.x = reader->getDouble(); return true;
        case 21: context.textNormal.y = reader->getDouble(); return true;
        case 31: context.textNormal.z = reader->getDouble(); return true;
        case 12: context.textLocation.x = reader->getDouble(); return true;
        case 22: context.textLocation.y = reader->getDouble(); return true;
        case 32: context.textLocation.z = reader->getDouble(); return true;
        case 13: context.textDirection.x = reader->getDouble(); return true;
        case 23: context.textDirection.y = reader->getDouble(); return true;
        case 33: context.textDirection.z = reader->getDouble(); return true;
        case 42: context.textRotation = reader->getDouble(); return true;
        case 43: context.boundaryWidth = reader->getDouble(); return true;
        case 44: context.boundaryHeight = reader->getDouble(); return true;
        case 45: context.lineSpacingFactor = reader->getDouble(); return true;
        case 170: context.lineSpacingStyle = reader->getInt32(); return true;
        case 90:
            context.textColor = reader->getInt32();
            context.textColorDwgMethod = 0xFFu;
            context.textColorDwgFlags = 0u;
            context.textColorDwgIndex = 0u;
            context.textColorDwgMetadataPresent = false;
            return true;
        case 171: context.alignment = reader->getInt32(); return true;
        case 172: {
            const std::int32_t value = reader->getInt32();
            if (value < 0
                || static_cast<std::uint32_t>(value)
                       > std::numeric_limits<std::uint16_t>::max())
                return false;
            context.flowDirection = static_cast<std::uint16_t>(value);
            return true;
        }
        case 91:
            context.bgFillColor = reader->getInt32();
            context.bgFillColorDwgMethod = 0xFFu;
            context.bgFillColorDwgFlags = 0u;
            context.bgFillColorDwgIndex = 0u;
            context.bgFillColorDwgMetadataPresent = false;
            return true;
        case 141: context.bgScaleFactor = reader->getDouble(); return true;
        case 92: context.bgTransparency = reader->getInt32(); return true;
        case 291: context.bgFillEnabled = (reader->getInt32() != 0); return true;
        case 292: context.bgMaskFillOn = (reader->getInt32() != 0); return true;
        case 173: context.columnType = reader->getInt32(); return true;
        case 293: context.textHeightAuto = (reader->getInt32() != 0); return true;
        case 142: context.columnWidth = reader->getDouble(); return true;
        case 143: context.columnGutter = reader->getDouble(); return true;
        case 294: context.columnFlowReversed = (reader->getInt32() != 0); return true;
        case 144:
            if (context.columnSizes.size() >= static_cast<std::size_t>(kMaxMLeaderItems)
                || !DRW::reserve(
                    context.columnSizes,
                    static_cast<int>(context.columnSizes.size() + 1u)))
                return false;
            context.columnSizes.push_back(reader->getDouble());
            return true;
        case 295: context.wordBreak = (reader->getInt32() != 0); return true;
        /* block-content branch */
        case 296: context.hasContentsBlock = (reader->getInt32() != 0); return true;
        case 14: context.blockNormal.x = reader->getDouble(); return true;
        case 24: context.blockNormal.y = reader->getDouble(); return true;
        case 34: context.blockNormal.z = reader->getDouble(); return true;
        case 15: context.blockLocation.x = reader->getDouble(); return true;
        case 25: context.blockLocation.y = reader->getDouble(); return true;
        case 35: context.blockLocation.z = reader->getDouble(); return true;
        case 16: context.blockScale.x = reader->getDouble(); return true;
        case 26: context.blockScale.y = reader->getDouble(); return true;
        case 36: context.blockScale.z = reader->getDouble(); return true;
        case 46: context.blockRotation = reader->getDouble(); return true;
        case 93:
            context.blockColor = reader->getInt32();
            context.blockColorDwgMethod = 0xFFu;
            context.blockColorDwgFlags = 0u;
            context.blockColorDwgIndex = 0u;
            context.blockColorDwgMetadataPresent = false;
            return true;
        case 340:
            context.textStyleHandle.ref = reader->getHandleString();
            context.textStyleHandle.ref64 = context.textStyleHandle.ref;
            return true;
        case 341:
            context.blockTableRecordHandle.ref = reader->getHandleString();
            context.blockTableRecordHandle.ref64 =
                context.blockTableRecordHandle.ref;
            return true;
        case 47:
            if (m_dxfBlockTransformIndex >= context.blockTransform.size())
                return false;
            context.blockTransform[m_dxfBlockTransformIndex++] =
                reader->getDouble();
            return true;
        /* common tail */
        case 110: case 120: case 130:
        case 111: case 121: case 131:
        case 112: case 122: case 132:
            // The helper answers true for every code in this set, so this
            // matches the nine `return true` arms it replaces.
            return readCoordTripletCode(code, reader, context.basePoint,
                                        context.baseDirection,
                                        context.baseVertical);
        case 297: context.isNormalReversed = (reader->getInt32() != 0); return true;
        case 272: context.styleBottomAttach = reader->getInt32(); return true;
        case 273: context.styleTopAttach = reader->getInt32(); return true;
        default: return false;                       // preserve or reject unknown context data
        }
    } catch (...) {
        return false;
    }
}

bool DRW_MLeader::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // The embedded CONTEXT_DATA{} block (§20.4.86) is routed by the nested-block
    // state machine; the remaining (entity-level) fields are read below and
    // mirror the DWG body parser.
    if (parseDxfContextCode(code, reader))
        return true;
    if (code == 100) {
        const std::string_view subclass = reader->getStringView();
        m_dxfMLeaderSubclassSeen = subclass == "AcDbMLeader";
        return DRW_Entity::parseCode(code, reader);
    }
    // A failed nested parse must not fall through to the permissive base
    // parser: that would silently discard malformed controls or over-limit
    // collections and still publish the entity.
    if (m_dxfCtxState != 0 || (code >= 300 && code <= 305))
        if (!(m_dxfCtxState == 0 && code == 302 &&
              m_dxfMLeaderSubclassSeen && !blockLabels.empty()))
            return false;
    switch (code) {
    case 170: leaderType = reader->getInt32(); break;
    case 171: leaderLineWeight = reader->getInt32(); break;
    case 172: {
        const std::int32_t value = reader->getInt32();
        if (value < 0
            || static_cast<std::uint32_t>(value)
                   > std::numeric_limits<std::uint16_t>::max())
            return false;
        styleContentType = static_cast<std::uint16_t>(value);
        break;
    }
    case 173: styleLeftAttach = reader->getInt32(); break;
    case 95:  styleRightAttach = reader->getInt32(); break;
    case 174: styleTextAngleType = reader->getInt32(); break;
    case 175: unknown175 = reader->getInt32(); break;
    case 176: styleAttachmentType = reader->getInt32(); break;
    case 178: ipeAlign = reader->getInt32(); break;
    case 179: justification = reader->getInt32(); break;
    case 271: attachmentDirection = reader->getInt32(); break;
    case 272: styleBottomAttach = reader->getInt32(); break;
    case 273: styleTopAttach = reader->getInt32(); break;
    case 90:  overrideFlags = reader->getInt32(); break;
    case 91:
        leaderColor = reader->getInt32();
        leaderColorDwgMethod = 0xFFu;
        leaderColorDwgFlags = 0u;
        leaderColorDwgIndex = 0u;
        leaderColorDwgMetadataPresent = false;
        break;
    case 92:
        if (!m_dxfMLeaderSubclassSeen)
            return DRW_Entity::parseCode(code, reader);
        styleTextColor = reader->getInt32();
        styleTextColorDwgMethod = 0xFFu;
        styleTextColorDwgFlags = 0u;
        styleTextColorDwgIndex = 0u;
        styleTextColorDwgMetadataPresent = false;
        break;
    case 93:
        styleBlockColor = reader->getInt32();
        styleBlockColorDwgMethod = 0xFFu;
        styleBlockColorDwgFlags = 0u;
        styleBlockColorDwgIndex = 0u;
        styleBlockColorDwgMetadataPresent = false;
        break;
    case 41:  landingDistance = reader->getDouble(); break;
    case 42:  defaultArrowHeadSize = reader->getDouble(); break;
    case 43:  styleBlockRotation = reader->getDouble(); break;
    case 45:  scaleFactor = reader->getDouble(); break;
    case 290: landingEnabled = (reader->getInt32() != 0); break;
    case 291: doglegEnabled = (reader->getInt32() != 0); break;
    case 292: styleTextFrameEnabled = (reader->getInt32() != 0); break;
    case 293: isAnnotative = (reader->getInt32() != 0); break;
    case 294: isTextDirectionNegative = (reader->getInt32() != 0); break;
    case 295: leaderExtendedToText = (reader->getInt32() != 0); break;
    case 340:
        styleHandle.ref = reader->getHandleString();
        styleHandle.ref64 = styleHandle.ref;
        break;
    case 341:
        leaderLineTypeHandle.ref = reader->getHandleString();
        leaderLineTypeHandle.ref64 = leaderLineTypeHandle.ref;
        break;
    case 342:
        arrowHeadHandle.ref = reader->getHandleString();
        arrowHeadHandle.ref64 = arrowHeadHandle.ref;
        break;
    case 343:
        styleTextStyleHandle.ref = reader->getHandleString();
        styleTextStyleHandle.ref64 = styleTextStyleHandle.ref;
        break;
    case 344:
        styleBlockHandle.ref = reader->getHandleString();
        styleBlockHandle.ref64 = styleBlockHandle.ref;
        break;
    case 10:
        styleBlockScale.x = reader->getDouble();
        break;
    case 20:
        styleBlockScale.y = reader->getDouble();
        break;
    case 30:
        styleBlockScale.z = reader->getDouble();
        break;
    case 270:
        classVersion = reader->getInt32();
        break;
    case 94: {
        if (arrowHeads.size() >= kMaxLeaderLines
            || !DRW::reserve(
                arrowHeads, static_cast<int>(arrowHeads.size() + 1u)))
            return false;
        ArrowHeadEntry entry;
        entry.dxfIndex = reader->getInt32();
        entry.hasDxfIndex = true;
        arrowHeads.push_back(entry);
        break;
    }
    case 345:
        if (arrowHeads.empty())
            return false;
        arrowHeads.back().handle.ref = reader->getHandleString();
        arrowHeads.back().handle.ref64 = arrowHeads.back().handle.ref;
        break;
    case 330: {
        if (!m_dxfMLeaderSubclassSeen)
            return DRW_Entity::parseCode(code, reader);
        if (blockLabels.size() >= kMaxLeaderLines
            || m_dxfRetainedBlockLabelTextBytes.size()
                   > blockLabels.size())
            return false;
        const std::size_t required = blockLabels.size() + 1u;
        if (!DRW::reserve(blockLabels, static_cast<int>(required))
            || !DRW::reserve(m_dxfRetainedBlockLabelTextBytes,
                             static_cast<int>(required)))
            return false;
        m_dxfRetainedBlockLabelTextBytes.resize(blockLabels.size(), 0u);
        blockLabels.emplace_back();
        m_dxfRetainedBlockLabelTextBytes.push_back(0u);
        blockLabels.back().attDefHandle.ref = reader->getHandleString();
        blockLabels.back().attDefHandle.ref64 =
            blockLabels.back().attDefHandle.ref;
        break;
    }
    case 302:
        if (blockLabels.empty()
            || m_dxfRetainedBlockLabelTextBytes.size()
                   != blockLabels.size())
            return false;
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedBlockLabelTextBytes.back(),
                blockLabels.back().labelText, reader->getUtf8String()))
            return false;
        break;
    case 177:
        if (blockLabels.empty())
            return false;
        blockLabels.back().uiIndex = reader->getInt32();
        break;
    case 44:
        if (blockLabels.empty())
            return false;
        blockLabels.back().width = reader->getDouble();
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }
    return true;
}

DRW_MLeader::DRW_MLeader(const DRW_MLeader& o)
    : DRW_Entity(o), context(o.context), classVersion(o.classVersion),
      styleHandle(o.styleHandle), overrideFlags(o.overrideFlags),
      leaderType(o.leaderType), leaderColor(o.leaderColor),
      leaderLineTypeHandle(o.leaderLineTypeHandle),
      leaderLineWeight(o.leaderLineWeight),
      landingEnabled(o.landingEnabled), doglegEnabled(o.doglegEnabled),
      landingDistance(o.landingDistance), arrowHeadHandle(o.arrowHeadHandle),
      defaultArrowHeadSize(o.defaultArrowHeadSize),
      styleContentType(o.styleContentType),
      styleTextStyleHandle(o.styleTextStyleHandle),
      styleLeftAttach(o.styleLeftAttach), styleRightAttach(o.styleRightAttach),
      styleTextAngleType(o.styleTextAngleType), unknown175(o.unknown175),
      styleTextColor(o.styleTextColor),
      styleTextFrameEnabled(o.styleTextFrameEnabled),
      styleBlockHandle(o.styleBlockHandle), styleBlockColor(o.styleBlockColor),
      styleBlockScale(o.styleBlockScale),
      styleBlockRotation(o.styleBlockRotation),
      styleAttachmentType(o.styleAttachmentType), isAnnotative(o.isAnnotative),
      arrowHeads(o.arrowHeads), blockLabels(o.blockLabels),
      isTextDirectionNegative(o.isTextDirectionNegative), ipeAlign(o.ipeAlign),
      justification(o.justification), scaleFactor(o.scaleFactor),
      attachmentDirection(o.attachmentDirection),
      styleTopAttach(o.styleTopAttach), styleBottomAttach(o.styleBottomAttach),
      leaderExtendedToText(o.leaderExtendedToText), m_dxfCtxState(0),
      m_dxfBlockTransformIndex(0), m_dxfMLeaderSubclassSeen(false),
      m_dxfRetainedContextTextBytes(o.m_dxfRetainedContextTextBytes),
      m_dxfRetainedBlockLabelTextBytes(
          o.m_dxfRetainedBlockLabelTextBytes),
      leaderColorRgb(o.leaderColorRgb),
      styleTextColorRgb(o.styleTextColorRgb),
      styleBlockColorRgb(o.styleBlockColorRgb),
      leaderColorName(o.leaderColorName),
      leaderColorBookName(o.leaderColorBookName),
      styleTextColorName(o.styleTextColorName),
      styleTextColorBookName(o.styleTextColorBookName),
      styleBlockColorName(o.styleBlockColorName),
      styleBlockColorBookName(o.styleBlockColorBookName),
      leaderColorDwgMethod(o.leaderColorDwgMethod),
      styleTextColorDwgMethod(o.styleTextColorDwgMethod),
      styleBlockColorDwgMethod(o.styleBlockColorDwgMethod),
      leaderColorDwgFlags(o.leaderColorDwgFlags),
      leaderColorDwgIndex(o.leaderColorDwgIndex),
      leaderColorDwgMetadataPresent(o.leaderColorDwgMetadataPresent),
      styleTextColorDwgFlags(o.styleTextColorDwgFlags),
      styleTextColorDwgIndex(o.styleTextColorDwgIndex),
      styleTextColorDwgMetadataPresent(o.styleTextColorDwgMetadataPresent),
      styleBlockColorDwgFlags(o.styleBlockColorDwgFlags),
      styleBlockColorDwgIndex(o.styleBlockColorDwgIndex),
      styleBlockColorDwgMetadataPresent(o.styleBlockColorDwgMetadataPresent) {}

bool DRW_Leader::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                             dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs; (void)strBuf;
    // The associated annotation is a hard-pointer edge (ODA §20.4.47), not
    // optional display metadata. Until the DWG writer can resolve and emit the
    // target through its document-wide identity map, refuse a non-null source
    // reference rather than silently serializing AnnotH as null below.
    if (!validatePayloadFields() || annotHandle != 0u
        || AnnotH.ref != 0u || AnnotH.ref64 != 0u)
        return false;
    return encodeEntityDwgTransaction(
        oType, buf, nullptr, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            (void)strings;
            oType = 45;
            if (!encodeDwgCommon(version, body))
                return false;

            body->putBit(0);
            body->putBitShort(static_cast<std::uint16_t>(flag));
            body->putBitShort(static_cast<std::int16_t>(leadertype));
            body->putBitLong(static_cast<std::int32_t>(vertexlist.size()));
            for (const auto &point : vertexlist)
                body->put3BitDouble(*point);
            body->put3BitDouble(origin);
            body->put3BitDouble(extrusionPoint);
            body->put3BitDouble(horizdir);
            body->put3BitDouble(offsetblock);
            if (leaderHasEndpointProjection(version))
                body->put3BitDouble(offsettext);
            if (version < DRW::AC1015)
                body->putBitDouble(0.0);
            if (leaderHasTextBox(version)) {
                body->putBitDouble(textheight);
                body->putBitDouble(textwidth);
            }
            body->putBit(static_cast<std::uint8_t>(hookline));
            body->putBit(static_cast<std::uint8_t>(arrow));
            body->putBitShort(0);
            if (version < DRW::AC1015) {
                body->putBitDouble(0.0);
                body->putBit(0);
                body->putBit(0);
                body->putBitShort(0);
                body->putBitShort(static_cast<std::uint16_t>(coloruse));
                body->putBit(0);
                body->putBit(0);
            } else {
                body->putBit(0);
                body->putBit(0);
            }

            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            dwgBufferW *const handleOutput =
                handles != nullptr ? handles : body;
            putNullableDwgReference(handleOutput, DRW::DwgHardPointer, 0);
            putNullableDwgReference(handleOutput, DRW::DwgHardPointer,
                                    dimStyleH.ref == 0u ? 0x15u : dimStyleH.ref);
            return true;
        });
}

DRW_Leader::DRW_Leader(const DRW_Leader& o)
    : DRW_Entity(o), m_dxfRetainedStyleBytes(o.m_dxfRetainedStyleBytes),
      style(o.style), arrow(o.arrow), leadertype(o.leadertype),
      flag(o.flag), hookline(o.hookline), hookflag(o.hookflag),
      textheight(o.textheight), textwidth(o.textwidth), vertnum(o.vertnum),
      coloruse(o.coloruse), annotHandle(o.annotHandle), origin(o.origin),
      extrusionPoint(o.extrusionPoint), horizdir(o.horizdir),
      offsetblock(o.offsetblock), offsettext(o.offsettext),
      // The count-seen marker belongs to an in-progress DXF parse. The
      // advisory declared count remains available in the copied public model.
      hasVertexCount(false), dimStyleH(o.dimStyleH),
      AnnotH(o.AnnotH) {
    eType = DRW::LEADER;
    m_dxfVertexFieldCounts.fill(0);
    vertexlist.reserve(o.vertexlist.size());
    for (const auto& vertex : o.vertexlist)
        vertexlist.push_back(
            vertex ? std::make_shared<DRW_Coord>(*vertex) : nullptr);
    vertexpoint.reset();
}

DRW_Leader& DRW_Leader::operator=(const DRW_Leader& o) {
    if (this != &o) {
        DRW_Entity::operator=(o);
        m_dxfRetainedStyleBytes = o.m_dxfRetainedStyleBytes;
        style = o.style;
        arrow = o.arrow;
        leadertype = o.leadertype;
        flag = o.flag;
        hookline = o.hookline;
        hookflag = o.hookflag;
        textheight = o.textheight;
        textwidth = o.textwidth;
        vertnum = o.vertnum;
        coloruse = o.coloruse;
        annotHandle = o.annotHandle;
        origin = o.origin;
        extrusionPoint = o.extrusionPoint;
        horizdir = o.horizdir;
        offsetblock = o.offsetblock;
        offsettext = o.offsettext;
        // Assignment also starts a fresh DXF parse walk; persisted vertex
        // coordinates and the declared count remain available for callers.
        hasVertexCount = false;
        m_dxfVertexFieldCounts.fill(0);
        dimStyleH = o.dimStyleH;
        AnnotH = o.AnnotH;
        std::vector<std::shared_ptr<DRW_Coord>> copies;
        copies.reserve(o.vertexlist.size());
        for (const auto& vertex : o.vertexlist)
            copies.push_back(
                vertex ? std::make_shared<DRW_Coord>(*vertex) : nullptr);
        vertexlist.swap(copies);
        vertexpoint.reset();
    }
    return *this;
}

DRW_Leader::DRW_Leader(DRW_Leader&&) noexcept = default;

DRW_Leader& DRW_Leader::operator=(DRW_Leader&&) noexcept = default;
