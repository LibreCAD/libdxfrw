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
bool appendTextBytesChecked(std::vector<std::uint8_t>& destination,
                            std::string_view text,
                            std::size_t maxSize);
}
namespace {
bool readBoundedRawLong64(dwgBuffer& buffer, std::uint64_t endBit,
                          std::uint64_t& value);
}

namespace {
bool appendTextBytesChecked(std::vector<std::uint8_t>& destination,
                            std::string_view text,
                            std::size_t maxSize){
    if (destination.size() > maxSize
        || text.size() > maxSize - destination.size())
        return false;
    const std::size_t newSize = destination.size() + text.size();
    if (newSize > static_cast<std::size_t>(std::numeric_limits<int>::max())
        || !DRW::reserve(destination, static_cast<int>(newSize)))
        return false;
    try {
        destination.insert(destination.end(), text.begin(), text.end());
    } catch (...) {
        return false;
    }
    return true;
}
}

namespace {
bool readBoundedRawLong64(dwgBuffer& buffer, std::uint64_t endBit,
                          std::uint64_t& value){
    if (!proxyEntityHasBits(buffer, endBit, 64))
        return false;
    dwgBuffer probe = buffer.forkIndependent();
    const std::uint64_t parsed = probe.getRawLong64();
    if (!probe.isGood())
        return false;
    buffer = probe;
    value = parsed;
    return true;
}
}

void DRW_Helix::resetDwgState() {
    DRW_Spline::resetDwgState();
    m_majorVersion = 0;
    m_maintVersion = 0;
    axisBasePt = DRW_Coord{0.0, 0.0, 0.0};
    startPt = DRW_Coord{0.0, 0.0, 0.0};
    axisVector = DRW_Coord{0.0, 0.0, 0.0};
    radius = 0.0;
    turns = 0.0;
    turnHeight = 0.0;
    handedness = false;
    constraintType = 0;
    m_parsingHelixSubclass = false;
}

bool DRW_Helix::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    bool ret = DRW_Entity::parseDwg(version, buf, NULL, bs);
    if (!ret)
        return fail();
    DRW_DBG("\n***************************** parsing helix *********************************************\n");
    if (!parseDwgSplineBody(version, buf))
        return fail();

    // AcDbHelix trailer (see field order above).
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::int32_t parsedMajorVersion = 0;
    std::int32_t parsedMaintVersion = 0;
    DRW_Coord parsedAxisBasePt;
    DRW_Coord parsedStartPt;
    DRW_Coord parsedAxisVector;
    double parsedRadius = 0.0;
    double parsedTurns = 0.0;
    double parsedTurnHeight = 0.0;
    bool parsedHandedness = false;
    std::uint8_t parsedConstraintType = 0;
    if (!readBoundedBitLong(*buf, bodyEndBit, parsedMajorVersion)
        || !readBoundedBitLong(*buf, bodyEndBit, parsedMaintVersion)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedAxisBasePt)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedStartPt)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedAxisVector)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedRadius)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedTurns)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedTurnHeight)
        || !readBoundedBit(*buf, bodyEndBit, parsedHandedness)
        || !readBoundedRawChar8(*buf, bodyEndBit, parsedConstraintType)
        || !std::isfinite(parsedAxisBasePt.x)
        || !std::isfinite(parsedAxisBasePt.y)
        || !std::isfinite(parsedAxisBasePt.z)
        || !std::isfinite(parsedStartPt.x)
        || !std::isfinite(parsedStartPt.y)
        || !std::isfinite(parsedStartPt.z)
        || !std::isfinite(parsedAxisVector.x)
        || !std::isfinite(parsedAxisVector.y)
        || !std::isfinite(parsedAxisVector.z)
        || !std::isfinite(parsedRadius)
        || !std::isfinite(parsedTurns)
        || !std::isfinite(parsedTurnHeight))
        return fail();
    DRW_DBG("\nhelix radius: "); DRW_DBG(parsedRadius); DRW_DBG(" turns: "); DRW_DBG(parsedTurns);

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    /* Common Entity Handle Data */
    dwgBuffer handleProbe = buf->forkIndependent();
    ret = DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                         handleEndBit);
    if (!ret || !handleProbe.isGood())
        return fail();
    //    RS crc;   //RS */
    m_majorVersion = parsedMajorVersion;
    m_maintVersion = parsedMaintVersion;
    axisBasePt = parsedAxisBasePt;
    startPt = parsedStartPt;
    axisVector = parsedAxisVector;
    radius = parsedRadius;
    turns = parsedTurns;
    turnHeight = parsedTurnHeight;
    handedness = parsedHandedness;
    constraintType = parsedConstraintType;
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_Image::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 12:
        vVector.x = reader->getDouble();
        break;
    case 22:
        vVector.y = reader->getDouble();
        break;
    case 32:
        vVector.z = reader->getDouble();
        break;
    case 13:
        sizeu = reader->getDouble();
        break;
    case 23:
        sizev = reader->getDouble();
        break;
    case 70:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, 0xFFFF, value))
                return false;
            m_displayProps = value;
        }
        break;
    case 90: {
        const std::int32_t value = reader->getInt32();
        if (value < 0 || value > kMaxClassVersion)
            return false;
        m_classVersion = value;
        break;
    }
    case 340:
        ref = reader->getHandleString();
        break;
    case 360:
        m_imageDefReactorHandle = reader->getHandleString();
        break;
    case 280:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, 1, value))
                return false;
            clip = value;
        }
        break;
    case 281:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, 100, value))
                return false;
            brightness = value;
        }
        break;
    case 282:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, 100, value))
                return false;
            contrast = value;
        }
        break;
    case 283:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, 100, value))
                return false;
            fade = value;
        }
        break;
    case 71:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, 2, value))
                return false;
            m_clipBoundaryType = value;
        }
        break;
    case 91:
        // The declared count is a structural invariant: reject negative or
        // implausibly large values before reserve() can allocate unboundedly.
        {
        const std::int32_t count = reader->getInt32();
        if (count < 0 || count > static_cast<std::int32_t>(DRW_Image::kMaxClipVertices))
            return false;
        clipPath.clear();
        if (!DRW::reserve(clipPath, count))
            return false;
        m_declaredClipVertexCount = count;
        m_clipPathHasOpenVertex = false;
        }
        break;
    case 14:
        // WIPEOUT polygon vertex x — start a new vertex.  Group 24 (y) follows.
        if (m_clipPathHasOpenVertex || clipPath.size() >= kMaxClipVertices)
            return false;
        clipPath.emplace_back(reader->getDouble(), 0.0);
        m_clipPathHasOpenVertex = true;
        break;
    case 24:
        // WIPEOUT polygon vertex y — complete the most recently started vertex.
        if (!m_clipPathHasOpenVertex || clipPath.empty())
            return false;
        clipPath.back().y = reader->getDouble();
        m_clipPathHasOpenVertex = false;
        break;
    case 290:
        // R2010+ Clip mode (IMAGE/WIPEOUT, ODA spec §20.4.80):
        // 0 = mask outside the polygon, 1 = mask inside.
        clipMode = reader->getBool();
        break;
    default:
        return DRW_Line::parseCode(code, reader);
    }

    return true;
}

bool DRW_Image::hasValidClipBoundary() const {
    return hasValidClipBoundary(m_clipBoundaryType);
}

bool DRW_Image::hasValidClipBoundary(int boundaryType) const {
    if (clipPath.size() > kMaxClipVertices || m_clipPathHasOpenVertex
        || m_declaredClipVertexCount == kIncompleteDxfClipBoundary
        || (m_declaredClipVertexCount >= 0
            && static_cast<std::size_t>(m_declaredClipVertexCount) != clipPath.size())) {
        return false;
    }
    switch (boundaryType) {
    case 0:
        return clipPath.empty();
    case 1:
        return clipPath.size() == 2;
    case 2:
        return clipPath.size() >= 3;
    default:
        return false;
    }
}

bool DRW_Image::hasValidDxfOutputClipBoundary() const {
    if (m_declaredClipVertexCount == kIncompleteDxfClipBoundary)
        return false;
    // An omitted rectangle uses DXF's default opposite corners.
    if (m_clipBoundaryType == 1 && clipPath.empty()
        && m_declaredClipVertexCount < 0 && !m_clipPathHasOpenVertex)
        return true;
    if (m_clipBoundaryType != 0 || clipPath.empty())
        return hasValidClipBoundary();
    // Preserve direct callers' type inference only when no parsed count is
    // present. This does not establish the provenance of the vertex list.
    return m_declaredClipVertexCount < 0 && !m_clipPathHasOpenVertex
        && clipPath.size() >= 2 && clipPath.size() <= kMaxClipVertices;
}

bool DRW_Image::validatePayloadFields() const {
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    return m_classVersion >= 0 && m_classVersion <= kMaxClassVersion
        && m_displayProps >= 0 && m_displayProps <= 0xffff
        && clip >= 0 && clip <= 1
        && brightness >= 0 && brightness <= 0xff
        && contrast >= 0 && contrast <= 0xff
        && fade >= 0 && fade <= 0xff
        && std::isfinite(sizeu) && std::isfinite(sizev)
        && finite(basePoint) && finite(secPoint) && finite(vVector)
        && clipPath.size() <= kMaxClipVertices
        && std::all_of(clipPath.cbegin(), clipPath.cend(),
                       [](const DRW_Coord& point) {
                           return std::isfinite(point.x)
                               && std::isfinite(point.y);
                       });
}

void DRW_Image::resetDwgState() {
    DRW_Line::resetDwgState();
    m_classVersion = 0;
    ref = 0;
    m_imageDefReactorHandle = 0;
    m_displayProps = 0;
    vVector = DRW_Coord{0.0, 0.0, 0.0};
    sizeu = 0.0;
    sizev = 0.0;
    dz = 0.0;
    clip = 0;
    brightness = 50;
    contrast = 50;
    fade = 0;
    m_clipBoundaryType = 0;
    clipPath.clear();
    clipMode = false;
    m_declaredClipVertexCount = -1;
    m_clipPathHasOpenVertex = false;
}

bool DRW_Image::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    if (!ret)
        return fail();
    DRW_DBG("\n***************************** parsing image *********************************************\n");

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::int32_t parsedClassVersion = 0;
    DRW_Coord parsedBasePoint;
    DRW_Coord parsedSecPoint;
    DRW_Coord parsedVVector;
    double parsedSizeU = 0.0;
    double parsedSizeV = 0.0;
    std::uint16_t parsedDisplayProps = 0;
    bool parsedClip = false;
    std::uint8_t parsedBrightness = 0;
    std::uint8_t parsedContrast = 0;
    std::uint8_t parsedFade = 0;
    bool parsedClipMode = false;
    if (!readBoundedBitLong(*buf, bodyEndBit, parsedClassVersion)
        || parsedClassVersion < 0 || parsedClassVersion > kMaxClassVersion
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedBasePoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedSecPoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedVVector)
        || !readBoundedRawDouble(*buf, bodyEndBit, parsedSizeU)
        || !readBoundedRawDouble(*buf, bodyEndBit, parsedSizeV)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedDisplayProps)
        || !readBoundedBit(*buf, bodyEndBit, parsedClip)
        || !readBoundedRawChar8(*buf, bodyEndBit, parsedBrightness)
        || !readBoundedRawChar8(*buf, bodyEndBit, parsedContrast)
        || !readBoundedRawChar8(*buf, bodyEndBit, parsedFade)
        || (version > DRW::AC1021
            && !readBoundedBit(*buf, bodyEndBit, parsedClipMode))
        || !finite(parsedBasePoint) || !finite(parsedSecPoint)
        || !finite(parsedVVector) || !std::isfinite(parsedSizeU)
        || !std::isfinite(parsedSizeV))
        return fail();
    DRW_DBG("class Version: "); DRW_DBG(parsedClassVersion);
    DRW_DBG("\nbase point: "); DRW_DBGPT(parsedBasePoint.x, parsedBasePoint.y, parsedBasePoint.z);
    DRW_DBG("\nU vector: "); DRW_DBGPT(parsedSecPoint.x, parsedSecPoint.y, parsedSecPoint.z);
    DRW_DBG("\nV vector: "); DRW_DBGPT(parsedVVector.x, parsedVVector.y, parsedVVector.z);
    DRW_DBG("\nsize U: "); DRW_DBG(parsedSizeU); DRW_DBG("\nsize V: "); DRW_DBG(parsedSizeV);
    DRW_DBG("\ndisplay props: "); DRW_DBG(parsedDisplayProps);

    std::uint16_t parsedClipBoundaryType = 0;
    if (!readBoundedBitShort(*buf, bodyEndBit, parsedClipBoundaryType))
        return fail();
    std::vector<DRW_Coord> parsedClipPath;
    std::int32_t parsedDeclaredClipVertexCount = -1;
    if (parsedClipBoundaryType == 0) {
        // No clip boundary payload.
    } else if (parsedClipBoundaryType == 1){
        // Rectangles are encoded as exactly two opposite corners. Keep that
        // canonical payload intact; rendering expands it independently.
        DRW_Coord ll;
        DRW_Coord ur;
        if (!readBoundedRawDouble(*buf, bodyEndBit, ll.x)
            || !readBoundedRawDouble(*buf, bodyEndBit, ll.y)
            || !readBoundedRawDouble(*buf, bodyEndBit, ur.x)
            || !readBoundedRawDouble(*buf, bodyEndBit, ur.y)
            || !finite(ll) || !finite(ur))
            return fail();
        parsedClipPath.push_back(ll);
        parsedClipPath.push_back(ur);
        parsedDeclaredClipVertexCount = 2;
    } else if (parsedClipBoundaryType == 2) {
        std::uint32_t numVerts = 0;
        if (!readTableBodyCount(version, buf, objSize,
                                static_cast<std::uint32_t>(kMaxClipVertices),
                                128, numVerts))
            return fail();
        std::uint64_t vertexBits = 0;
        if (!dwgSafety::multiply(static_cast<std::uint64_t>(numVerts), 128,
                                 vertexBits)
            || !proxyEntityHasBits(*buf, bodyEndBit, vertexBits)
            || !DRW::reserve(parsedClipPath, numVerts))
            return fail();
        for (std::uint32_t i = 0; i < numVerts; ++i) {
            DRW_Coord point;
            if (!readBoundedRawDouble(*buf, bodyEndBit, point.x)
                || !readBoundedRawDouble(*buf, bodyEndBit, point.y)
                || !finite(point))
                return fail();
            parsedClipPath.push_back(point);
        }
        parsedDeclaredClipVertexCount = static_cast<std::int32_t>(numVerts);
    } else {
        DRW_DBG("unsupported image clip type: "); DRW_DBG(parsedClipBoundaryType); DRW_DBG("\n");
        return fail();
    }

    if ((parsedClipBoundaryType == 0 && !parsedClipPath.empty())
        || (parsedClipBoundaryType == 2 && parsedClipPath.size() < 3))
        return fail();

    if (!buf->isGood())
        return fail();
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = buf->forkIndependent();
    ret = DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                        handleEndBit);
    if (!ret)
        return fail();
    DRW_DBG("Remaining bytes: "); DRW_DBG(handleProbe.numRemainingBytes()); DRW_DBG("\n");

    if (!proxyEntityHasBits(handleProbe, handleEndBit, 8))
        return fail();
    dwgHandle biH;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, false, biH))
        return fail();
    DRW_DBG("ImageDef Handle: "); DRW_DBGHL(biH.code, biH.size, biH.ref);
    if (!proxyEntityHasBits(handleProbe, handleEndBit, 8))
        return fail();
    dwgHandle reactorH;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, false,
                              reactorH))
        return fail();
    DRW_DBG("ImageDefReactor Handle: "); DRW_DBGHL(reactorH.code, reactorH.size, reactorH.ref);
    DRW_DBG("Remaining bytes: "); DRW_DBG(handleProbe.numRemainingBytes()); DRW_DBG("\n");
    if (!handleProbe.isGood() || !sBuf->isGood())
        return fail();
    m_classVersion = parsedClassVersion;
    basePoint = parsedBasePoint;
    secPoint = parsedSecPoint;
    vVector = parsedVVector;
    sizeu = parsedSizeU;
    sizev = parsedSizeV;
    m_displayProps = parsedDisplayProps;
    clip = parsedClip ? 1 : 0;
    brightness = parsedBrightness;
    contrast = parsedContrast;
    fade = parsedFade;
    clipMode = parsedClipMode;
    m_clipBoundaryType = parsedClipBoundaryType;
    clipPath = std::move(parsedClipPath);
    m_declaredClipVertexCount = parsedDeclaredClipVertexCount;
    m_clipPathHasOpenVertex = false;
    *sourceBuf = handleProbe;
    ref = biH.ref;
    m_imageDefReactorHandle = reactorH.ref;
    return true;
}

bool DRW_Image::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                          dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs; (void)strBuf;
    if (!validatePayloadFields()) {
        DRW_DBG("IMAGE has an invalid scalar or clip field\n");
        return false;
    }
    // Some callers supply clipPath without a type. Infer a local output type
    // so a failed encode does not mutate the caller's entity state.
    int boundaryType = m_clipBoundaryType;
    if (boundaryType == 0 && !clipPath.empty()) {
        if (clipPath.size() == 2)
            boundaryType = 1;
        else if (clipPath.size() >= 3)
            boundaryType = 2;
    }
    if (!hasValidClipBoundary(boundaryType)) {
        DRW_DBG("IMAGE has invalid clip boundary\n");
        return false;
    }
    return encodeEntityDwgTransaction(
        oType, buf, nullptr, handleBuf,
        [this, version, boundaryType](dwgBufferW *body, dwgBufferW *strings,
                                      dwgBufferW *handles) {
            (void)strings;
            oType = 101; // IMAGE class id — see dwgreader.cpp case 101
            if (!encodeDwgCommon(version, body))
                return false;

            body->putBitLong(m_classVersion);
            body->putBitDouble(basePoint.x); body->putBitDouble(basePoint.y); body->putBitDouble(basePoint.z);
            body->putBitDouble(secPoint.x);  body->putBitDouble(secPoint.y);  body->putBitDouble(secPoint.z); // uvec
            body->putBitDouble(vVector.x);   body->putBitDouble(vVector.y);   body->putBitDouble(vVector.z);
            body->putRawDouble(sizeu);
            body->putRawDouble(sizev);
            body->putBitShort(static_cast<std::uint16_t>(m_displayProps));
            body->putBit(static_cast<std::uint8_t>(clip & 1));
            body->putRawChar8(static_cast<std::uint8_t>(brightness));
            body->putRawChar8(static_cast<std::uint8_t>(contrast));
            body->putRawChar8(static_cast<std::uint8_t>(fade));
            if (version > DRW::AC1021)
                body->putBit(clipMode ? 1 : 0);
            if (boundaryType == 0) {
                body->putBitShort(0);
            } else if (boundaryType == 1) {
                body->putBitShort(1);
                body->put2RawDouble(clipPath[0]);
                body->put2RawDouble(clipPath[1]);
            } else {
                body->putBitShort(2);
                body->putBitLong(static_cast<std::int32_t>(clipPath.size()));
                for (const DRW_Coord& point : clipPath)
                    body->put2RawDouble(point);
            }

            if (!encodeDwgEntHandle(version, body, handles))
                return false;

            // Emit trailing IMAGEDEF pointer then reactor owner.
            dwgBufferW *handleTarget = handles ? handles : body;
            const auto makeHandle = [](std::uint8_t code, std::uint32_t ref) {
                dwgHandle handle;
                handle.code = ref == 0 ? 0 : code;
                handle.ref = ref;
                handle.size = 0;
                for (std::uint32_t value = ref; value != 0; value >>= 8)
                    ++handle.size;
                return handle;
            };
            handleTarget->putHandle(makeHandle(5, ref));
            handleTarget->putHandle(
                makeHandle(3, m_imageDefReactorHandle));
            return handleTarget->isGood();
        });
}

bool DRW_Wipeout::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    return DRW_Image::parseCode(code, reader);
}

bool DRW_Wipeout::hasValidBoundary() const {
    return m_clipBoundaryType != 0 && hasValidClipBoundary();
}

bool DRW_Wipeout::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    if (buf == nullptr)
        return false;

    // Image parsing is transactional; keep it on a second cursor because a
    // valid image payload is still invalid for WIPEOUT when it has no clip
    // boundary. The wrapper must preserve the same failure contract.
    dwgBuffer probe = buf->forkIndependent();
    if (!DRW_Image::parseDwg(version, &probe, bs)) {
        buf->invalidate();
        resetDwgState();
        return false;
    }
    if (!hasValidBoundary()) {
        buf->invalidate();
        resetDwgState();
        return false;
    }
    *buf = probe;
    return true;
}

bool DRW_Wipeout::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                             dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs; (void)strBuf;
    if (!validatePayloadFields()) {
        DRW_DBG("WIPEOUT has an invalid scalar or clip field\n");
        return false;
    }
    if (clipPath.size() > DRW_Image::kMaxClipVertices) {
        DRW_DBG("WIPEOUT clip vertices exceed DWG limit\n");
        return false;
    }
    if (!hasValidBoundary()) {
        DRW_DBG("WIPEOUT has invalid clip boundary\n");
        return false;
    }
    // WIPEOUT is fixed DWG entity type 1109, independent of CLASSES.
    return encodeEntityDwgTransaction(
        oType, buf, nullptr, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            (void)strings;
            oType = dwgType::WIPEOUT;
            if (!encodeDwgCommon(version, body))
                return false;

            body->putBitLong(0);
            body->putBitDouble(basePoint.x); body->putBitDouble(basePoint.y); body->putBitDouble(basePoint.z);
            body->putBitDouble(secPoint.x);  body->putBitDouble(secPoint.y);  body->putBitDouble(secPoint.z);
            body->putBitDouble(vVector.x);   body->putBitDouble(vVector.y);   body->putBitDouble(vVector.z);
            body->putRawDouble(sizeu);
            body->putRawDouble(sizev);
            body->putBitShort(static_cast<std::uint16_t>(m_displayProps));
            body->putBit(static_cast<std::uint8_t>(clip & 1));
            body->putRawChar8(static_cast<std::uint8_t>(brightness));
            body->putRawChar8(static_cast<std::uint8_t>(contrast));
            body->putRawChar8(static_cast<std::uint8_t>(fade));
            if (version > DRW::AC1021)
                body->putBit(clipMode ? 1 : 0);
            if (m_clipBoundaryType == 1) {
                body->putBitShort(1);
                body->put2RawDouble(clipPath[0]);
                body->put2RawDouble(clipPath[1]);
            } else {
                body->putBitShort(2);
                body->putBitLong(static_cast<std::int32_t>(clipPath.size()));
                for (const DRW_Coord& point : clipPath)
                    body->put2RawDouble(point);
            }

            if (!encodeDwgEntHandle(version, body, handles))
                return false;

            dwgBufferW *handleTarget = handles ? handles : body;
            const auto makeHandle = [](std::uint8_t code, std::uint32_t ref) {
                dwgHandle handle;
                handle.code = ref == 0 ? 0 : code;
                handle.ref = ref;
                handle.size = 0;
                for (std::uint32_t value = ref; value != 0; value >>= 8)
                    ++handle.size;
                return handle;
            };
            handleTarget->putHandle(makeHandle(5, ref));
            handleTarget->putHandle(
                makeHandle(3, m_imageDefReactorHandle));
            return handleTarget->isGood();
        });
}

bool DRW_NavisworksModel::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 100) {
        const std::string_view subclass = reader->getStringView();
        if (subclass == "AcDbNavisworksModel")
            m_dxfInBody = true;
        return true;
    }
    if (!m_dxfInBody)
        return DRW_Entity::parseCode(code, reader);

    switch (code) {
    case 70: {
        const std::int32_t value = reader->getInt32();
        if (value < 0 || value > std::numeric_limits<std::uint16_t>::max())
            return false;
        flags = static_cast<std::uint16_t>(value);
        m_dxfSawFlags = true;
        return true;
    }
    case 340:
        definitionHandle = reader->getHandleString();
        m_dxfSawDefinition = true;
        return true;
    case 40:
        if (m_dxfTransformCount < kTransformSize) {
            transform[m_dxfTransformCount++] = reader->getDouble();
            return true;
        }
        if (m_dxfSawUnitFactor)
            return false;
        unitFactor = reader->getDouble();
        m_dxfSawUnitFactor = true;
        return true;
    default:
        return DRW_Entity::parseCode(code, reader);
    }
}

bool DRW_NavisworksModel::finalizeDxf() {
    return m_dxfTransformCount == kTransformSize && m_dxfSawUnitFactor
        && std::isfinite(unitFactor)
        && std::all_of(transform.begin(), transform.end(),
                       [](double value) { return std::isfinite(value); });
}

void DRW_NavisworksModel::resetDwgState() {
    DRW_Entity::reset();
    flags = 0;
    definitionHandle = 0;
    transform = {1.0, 0.0, 0.0, 0.0,
                 0.0, 1.0, 0.0, 0.0,
                 0.0, 0.0, 1.0, 0.0,
                 0.0, 0.0, 0.0, 1.0};
    unitFactor = 1.0;
}

bool DRW_NavisworksModel::parseDwg(DRW::Version version, dwgBuffer *buf,
                                   std::uint32_t bs) {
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
    if (version < DRW::AC1015)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    dwgBuffer stringBuffer = bodyProbe.forkIndependent();
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : &bodyProbe;
    if (!DRW_Entity::parseDwg(version, &bodyProbe, stringBuf, bs))
        return fail();

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    // BS is an unsigned bit-short at the codec boundary.  The flags are a
    // mask, so values with bit 15 set must survive instead of being rejected
    // through an intermediate signed conversion.
    std::uint16_t parsedFlags = 0;
    if (!readBoundedBitShort(bodyProbe, bodyEndBit, parsedFlags))
        return fail();

    std::uint32_t parsedDefinitionHandle = 0;
    if (version <= DRW::AC1018) {
        dwgHandle definition;
        if (!readBoundedDwgHandle(bodyProbe, handleEndBit, 0, false,
                                  definition))
            return fail();
        parsedDefinitionHandle = definition.ref;
    }

    std::array<double, 16> parsedTransform{};
    for (double& value : parsedTransform) {
        if (!readBoundedBitDouble(bodyProbe, bodyEndBit, value))
            return fail();
    }
    double parsedUnitFactor = 0.0;
    if (!readBoundedBitDouble(bodyProbe, bodyEndBit, parsedUnitFactor))
        return fail();
    if (!std::all_of(parsedTransform.begin(), parsedTransform.end(),
                    [](double value) { return std::isfinite(value); })
        || !std::isfinite(parsedUnitFactor)) {
        return fail();
    }

    if (!DRW_Entity::parseDwgEntHandle(version, &bodyProbe, true,
                                       handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (version > DRW::AC1018) {
        dwgHandle definition;
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                                  definition))
            return fail();
        parsedDefinitionHandle = definition.ref;
    }
    if (!handleProbe.isGood() || !stringBuf->isGood())
        return fail();
    flags = parsedFlags;
    transform = parsedTransform;
    unitFactor = parsedUnitFactor;
    definitionHandle = parsedDefinitionHandle;
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_NavisworksModel::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                    std::uint32_t bs, dwgBufferW *strBuf,
                                    dwgBufferW *handleBuf) {
    (void)bs;
    if (version < DRW::AC1015
        || !std::isfinite(unitFactor)
        || !std::all_of(transform.begin(), transform.end(),
                        [](double value) { return std::isfinite(value); }))
        return false;

    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            oType = kDwgClassNum;
            if (!encodeDwgCommon(version, body, strings))
                return false;

            body->putBitShort(flags);
            dwgBufferW *handleTarget = handles ? handles : body;
            const auto makeHandle = [](std::uint8_t code, std::uint32_t ref) {
                dwgHandle handle;
                handle.code = ref == 0 ? 0 : code;
                handle.ref = ref;
                handle.size = 0;
                for (std::uint32_t value = ref; value != 0; value >>= 8)
                    ++handle.size;
                return handle;
            };

            // AC1015/AC1018 place the definition handle before the matrix in
            // the legacy data stream. AC1021+ places it after common handles.
            if (version <= DRW::AC1018)
                body->putHandle(makeHandle(2, definitionHandle));
            for (double value : transform)
                body->putBitDouble(value);
            body->putBitDouble(unitFactor);

            if (!DRW_Entity::encodeDwgEntHandle(version, body, handles))
                return false;
            if (version > DRW::AC1018)
                handleTarget->putHandle(makeHandle(2, definitionHandle));
            return body->isGood()
                && (strings == nullptr || strings->isGood())
                && handleTarget->isGood();
        });
}

bool DRW_PointCloud::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 100) {
        m_dxfInBody = reader->getStringView() == "AcDbPointCloud";
        return true;
    }
    if (!m_dxfInBody)
        return DRW_Entity::parseCode(code, reader);
    switch (code) {
    case 70:
        m_dxfSawClassVersion = true;
        classVersion = reader->getInt32();
        break;
    case 10: origin.x = reader->getDouble(); break;
    case 20: origin.y = reader->getDouble(); break;
    case 30: origin.z = reader->getDouble(); break;
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedSavedFilenameBytes, savedFilename,
                reader->getUtf8String())) {
            return false;
        }
        break;
    case 90:
        if (m_dxfSawSourceCount)
            return false;
        m_dxfSawSourceCount = true;
        sourceFileCount = reader->getInt32();
        if (!isValidCount(sourceFileCount,
                          static_cast<std::int32_t>(kMaxItems))) {
            return false;
        }
        if (!releaseDxfRetainedStringBytes(
                m_dxfRetainedSourceFilesBytes))
            return false;
        sourceFiles.clear();
        if (!DRW::reserve(sourceFiles, sourceFileCount))
            return false;
        break;
    case 2:
        if (sourceFiles.size() >= static_cast<std::size_t>(sourceFileCount))
            return false;
        if (!appendDxfRetainedStringField(
                reader, m_dxfRetainedSourceFilesBytes, sourceFiles,
                reader->getUtf8String()))
            return false;
        break;
    case 3:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedUcsNameBytes, ucsName,
                reader->getUtf8String())) {
            return false;
        }
        break;
    case 11: extentsMin.x = reader->getDouble(); break;
    case 21: extentsMin.y = reader->getDouble(); break;
    case 31: extentsMin.z = reader->getDouble(); break;
    case 12: extentsMax.x = reader->getDouble(); break;
    case 22: extentsMax.y = reader->getDouble(); break;
    case 32: extentsMax.z = reader->getDouble(); break;
    case 92: {
        if (m_dxfSawPointCount)
            return false;
        m_dxfSawPointCount = true;
        const std::int32_t count = reader->getInt32();
        if (count < 0)
            return false;
        pointCount = static_cast<std::uint64_t>(count);
        break;
    }
    case 13: ucsOrigin.x = reader->getDouble(); break;
    case 23: ucsOrigin.y = reader->getDouble(); break;
    case 33: ucsOrigin.z = reader->getDouble(); break;
    case 210: ucsXDirection.x = reader->getDouble(); break;
    case 220: ucsXDirection.y = reader->getDouble(); break;
    case 230: ucsXDirection.z = reader->getDouble(); break;
    case 211: ucsYDirection.x = reader->getDouble(); break;
    case 221: ucsYDirection.y = reader->getDouble(); break;
    case 231: ucsYDirection.z = reader->getDouble(); break;
    case 212: ucsZDirection.x = reader->getDouble(); break;
    case 222: ucsZDirection.y = reader->getDouble(); break;
    case 232: ucsZDirection.z = reader->getDouble(); break;
    case 330:
        if (!m_dxfInBody)
            return DRW_Entity::parseCode(code, reader);
        definitionHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 360: reactorHandle = static_cast<std::uint32_t>(reader->getHandleString()); break;
    case 71: intensityScheme = reader->getInt32(); break;
    case 40: intensityStyle.minIntensity = reader->getDouble(); break;
    case 41: intensityStyle.maxIntensity = reader->getDouble(); break;
    case 42: intensityStyle.lowThreshold = reader->getDouble(); break;
    case 43: intensityStyle.highThreshold = reader->getDouble(); break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }
    return true;
}

bool DRW_PointCloud::finalizeDxf() {
    return m_dxfSawClassVersion && m_dxfSawSourceCount && m_dxfSawPointCount
        && isValidCount(sourceFileCount,
                        static_cast<std::int32_t>(kMaxItems))
        && sourceFiles.size() == static_cast<std::size_t>(sourceFileCount);
}

void DRW_PointCloud::resetDwgState() {
    DRW_Entity::reset();
    classVersion = 0;
    origin = DRW_Coord{0.0, 0.0, 0.0};
    savedFilename.clear();
    sourceFileCount = 0;
    sourceFiles.clear();
    extentsMin = DRW_Coord{0.0, 0.0, 0.0};
    extentsMax = DRW_Coord{0.0, 0.0, 0.0};
    pointCount = 0;
    ucsName.clear();
    ucsOrigin = DRW_Coord{0.0, 0.0, 0.0};
    ucsXDirection = DRW_Coord{1.0, 0.0, 0.0};
    ucsYDirection = DRW_Coord{0.0, 1.0, 0.0};
    ucsZDirection = DRW_Coord{0.0, 0.0, 1.0};
    definitionHandle = 0;
    reactorHandle = 0;
    showIntensity = false;
    intensityScheme = 0;
    intensityStyle = DRW_PointCloudIntensityStyle{};
    showClipping = false;
    clippingCount = 0;
    clippings.clear();
    m_dxfRetainedSavedFilenameBytes = 0u;
    m_dxfRetainedSourceFilesBytes = 0u;
    m_dxfRetainedUcsNameBytes = 0u;
    m_dxfInBody = false;
    m_dxfSawClassVersion = false;
    m_dxfSawSourceCount = false;
    m_dxfSawPointCount = false;
}

bool DRW_PointCloud::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr || version <= DRW::AC1018)
        return fail();

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    dwgBuffer stringProbe = sourceBuf->forkIndependent();
    if (!DRW_Entity::parseDwg(version, &bodyProbe, &stringProbe, bs))
        return fail();

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1021) {
        std::uint64_t ignoredBodyEndBit = 0;
        if (!entityBodyDataEndBit(stringProbe, version, objSize,
                                  ignoredBodyEndBit, &stringEndBit))
            return fail();
    }
    std::uint16_t parsedClassVersion = 0;
    if (!readBoundedBitShort(bodyProbe, bodyEndBit, parsedClassVersion)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit, origin))
        return fail();
    classVersion = parsedClassVersion;
    if (!finite(origin))
        return fail();
    if (!readBoundedVariableText(stringProbe, stringEndBit, version,
                                 savedFilename))
        return fail();
    std::uint32_t declaredSourceFiles = 0;
    if (!readTableBodyCount(
            version, &bodyProbe, objSize,
            static_cast<std::uint32_t>(kMaxItems), 2,
            declaredSourceFiles)) {
        return fail();
    }
    sourceFileCount = static_cast<int>(declaredSourceFiles);
    sourceFiles.clear();

    if (sourceFileCount == 0) {
        if (!readBoundedBitCoord(bodyProbe, bodyEndBit, extentsMin)
            || !readBoundedBitCoord(bodyProbe, bodyEndBit, extentsMax)
            || !readBoundedRawLong64(bodyProbe, bodyEndBit, pointCount))
            return fail();
        if (!finite(extentsMin) || !finite(extentsMax))
            return fail();
        if (!readBoundedVariableText(stringProbe, stringEndBit, version,
                                     ucsName))
            return fail();
        if (!readBoundedBitCoord(bodyProbe, bodyEndBit, ucsOrigin)
            || !readBoundedBitCoord(bodyProbe, bodyEndBit, ucsXDirection)
            || !readBoundedBitCoord(bodyProbe, bodyEndBit, ucsYDirection)
            || !readBoundedBitCoord(bodyProbe, bodyEndBit, ucsZDirection))
            return fail();
        if (!finite(ucsOrigin) || !finite(ucsXDirection)
            || !finite(ucsYDirection) || !finite(ucsZDirection)) {
            return fail();
        }

        if (version > DRW::AC1024) {
            std::uint16_t parsedIntensityScheme = 0;
            if (!readBoundedBit(bodyProbe, bodyEndBit, showIntensity)
                || !readBoundedBitShort(bodyProbe, bodyEndBit,
                                        parsedIntensityScheme)
                || !readBoundedBitDouble(bodyProbe, bodyEndBit,
                                         intensityStyle.minIntensity)
                || !readBoundedBitDouble(bodyProbe, bodyEndBit,
                                         intensityStyle.maxIntensity)
                || !readBoundedBitDouble(bodyProbe, bodyEndBit,
                                         intensityStyle.lowThreshold)
                || !readBoundedBitDouble(bodyProbe, bodyEndBit,
                                         intensityStyle.highThreshold))
                return fail();
            intensityScheme = static_cast<int>(parsedIntensityScheme);
            if (!std::isfinite(intensityStyle.minIntensity)
                || !std::isfinite(intensityStyle.maxIntensity)
                || !std::isfinite(intensityStyle.lowThreshold)
                || !std::isfinite(intensityStyle.highThreshold)) {
                return fail();
            }
            if (!readBoundedBit(bodyProbe, bodyEndBit, showClipping))
                return fail();

            std::uint32_t declaredClippings = 0;
            if (!readTableBodyCount(
                    version, &bodyProbe, objSize,
                    static_cast<std::uint32_t>(kMaxItems), 2,
                    declaredClippings)) {
                return fail();
            }
            clippingCount = static_cast<int>(declaredClippings);
            clippings.clear();
            if (!DRW::reserve(clippings, clippingCount))
                return fail();
            for (std::int32_t i = 0; i < clippingCount; ++i) {
                DRW_PointCloudClipping clipping;
                if (!readBoundedBit(bodyProbe, bodyEndBit,
                                    clipping.isInverted))
                    return fail();
                std::uint16_t clippingType = 0;
                if (!readBoundedBitShort(bodyProbe, bodyEndBit, clippingType))
                    return fail();
                clipping.type = clippingType;
                if (clipping.type < 1 || clipping.type > 3)
                    return fail();
                std::uint32_t vertexCount = 2;
                if (clipping.type == 3
                    && !readTableBodyCount(
                        version, &bodyProbe, objSize,
                        static_cast<std::uint32_t>(kMaxItems), 128,
                        vertexCount)) {
                    return fail();
                }
                clipping.vertexCount = static_cast<int>(vertexCount);
                if (!DRW::reserve(clipping.vertices, clipping.vertexCount))
                    return fail();
                for (std::int32_t j = 0; j < clipping.vertexCount; ++j) {
                    DRW_Coord vertex;
                    if (!readBounded2RawDouble(bodyProbe, bodyEndBit, vertex))
                        return fail();
                    clipping.vertices.push_back(vertex);
                }
                if (clipping.type == 1) {
                    if (!readBoundedBitDouble(bodyProbe, bodyEndBit,
                                              clipping.zMin)
                        || !readBoundedBitDouble(bodyProbe, bodyEndBit,
                                                 clipping.zMax))
                        return fail();
                }
                if (!std::all_of(
                        clipping.vertices.begin(), clipping.vertices.end(),
                        finite)
                    || !std::isfinite(clipping.zMin)
                    || !std::isfinite(clipping.zMax)) {
                    return fail();
                }
                clippings.push_back(std::move(clipping));
            }
        } else {
            showIntensity = false;
            intensityScheme = 0;
            showClipping = false;
            clippingCount = 0;
            clippings.clear();
        }
    }

    if (!DRW::reserve(sourceFiles, sourceFileCount))
        return fail();
    for (std::int32_t i = 0; i < sourceFileCount; ++i) {
        UTF8STRING sourceFile;
        if (!readBoundedVariableText(stringProbe, stringEndBit, version,
                                     sourceFile))
            return fail();
        sourceFiles.push_back(std::move(sourceFile));
    }

    if (!bodyProbe.isGood() || !stringProbe.isGood()
        || currentDwgBit(&bodyProbe) > bodyEndBit
        || currentDwgBit(&stringProbe) > stringEndBit)
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();
    std::uint32_t parsedDefinitionHandle = 0;
    std::uint32_t parsedReactorHandle = 0;
    if (version > DRW::AC1024 && sourceFileCount == 0) {
        dwgHandle definition;
        dwgHandle reactor;
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                                  definition)
            || !readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                                     reactor))
            return fail();
        parsedDefinitionHandle = definition.ref;
        parsedReactorHandle = reactor.ref;
    }
    if (!handleProbe.isGood() || !stringProbe.isGood())
        return fail();
    definitionHandle = parsedDefinitionHandle;
    reactorHandle = parsedReactorHandle;
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_PointCloud::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                                dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (version <= DRW::AC1018
        || classVersion > std::numeric_limits<std::uint16_t>::max()
        || sourceFileCount < 0
        || sourceFileCount > static_cast<int>(kMaxItems)
        || sourceFiles.size() != static_cast<std::size_t>(sourceFileCount)
        || clippingCount < 0
        || (sourceFileCount == 0 && clippings.size() > kMaxItems)
        || (sourceFileCount != 0
            && (clippingCount != 0 || !clippings.empty()
                || showIntensity || showClipping))
        || intensityScheme < 0
        || intensityScheme > std::numeric_limits<std::uint16_t>::max()
        || clippings.size() != static_cast<std::size_t>(clippingCount)) {
        return false;
    }
    if (!finite(origin) || !finite(extentsMin) || !finite(extentsMax)
        || !finite(ucsOrigin) || !finite(ucsXDirection)
        || !finite(ucsYDirection) || !finite(ucsZDirection)
        || !std::isfinite(intensityStyle.minIntensity)
        || !std::isfinite(intensityStyle.maxIntensity)
        || !std::isfinite(intensityStyle.lowThreshold)
        || !std::isfinite(intensityStyle.highThreshold)) {
        return false;
    }
    const auto equals = [](const DRW_Coord& point, double x, double y, double z) {
        return point.x == x && point.y == y && point.z == z;
    };
    // LibreDWG's POINTCLOUD grammar omits the extended fields for source-file
    // lists and before R2013b. Require model defaults for fields omitted by
    // the selected layout.
    if ((sourceFileCount != 0 || version <= DRW::AC1024)
        && (definitionHandle != 0 || reactorHandle != 0 || showIntensity
            || intensityScheme != 0 || intensityStyle.minIntensity != 0.0
            || intensityStyle.maxIntensity != 0.0
            || intensityStyle.lowThreshold != 0.0
            || intensityStyle.highThreshold != 0.0 || showClipping
            || clippingCount != 0 || !clippings.empty()))
        return false;
    if (sourceFileCount != 0
        && (!equals(extentsMin, 0.0, 0.0, 0.0)
            || !equals(extentsMax, 0.0, 0.0, 0.0) || pointCount != 0
            || !ucsName.empty() || !equals(ucsOrigin, 0.0, 0.0, 0.0)
            || !equals(ucsXDirection, 1.0, 0.0, 0.0)
            || !equals(ucsYDirection, 0.0, 1.0, 0.0)
            || !equals(ucsZDirection, 0.0, 0.0, 1.0)))
        return false;
    for (const DRW_PointCloudClipping& clipping : clippings) {
        if (clipping.type < 1 || clipping.type > 3
            || clipping.vertexCount < 0
            || clipping.vertexCount > static_cast<int>(kMaxItems)
            || clipping.vertices.size() != static_cast<std::size_t>(clipping.vertexCount)
            || (clipping.type != 3 && clipping.vertexCount != 2)
            || !std::isfinite(clipping.zMin)
            || !std::isfinite(clipping.zMax)
            || (clipping.type != 1
                && (clipping.zMin != 0.0 || clipping.zMax != 0.0))) {
            return false;
        }
        for (const DRW_Coord& vertex : clipping.vertices) {
            if (!finite(vertex) || vertex.z != 0.0)
                return false;
        }
    }

    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [&](dwgBufferW *buf, dwgBufferW *strBuf, dwgBufferW *handleBuf) {
            oType = kDwgClassNum;
            if (!encodeDwgCommon(version, buf, strBuf))
                return false;
            dwgBufferW *sBuf = strBuf ? strBuf : buf;
            buf->putBitShort(static_cast<std::uint16_t>(classVersion));
            buf->put3BitDouble(origin);
            sBuf->putVariableText(version, savedFilename);
            buf->putBitLong(sourceFileCount);
            if (sourceFileCount == 0) {
                buf->put3BitDouble(extentsMin);
                buf->put3BitDouble(extentsMax);
                buf->putRawLong64(pointCount);
                sBuf->putVariableText(version, ucsName);
                buf->put3BitDouble(ucsOrigin);
                buf->put3BitDouble(ucsXDirection);
                buf->put3BitDouble(ucsYDirection);
                buf->put3BitDouble(ucsZDirection);

                if (version > DRW::AC1024) {
                    buf->putBit(showIntensity ? 1 : 0);
                    buf->putBitShort(static_cast<std::uint16_t>(intensityScheme));
                    buf->putBitDouble(intensityStyle.minIntensity);
                    buf->putBitDouble(intensityStyle.maxIntensity);
                    buf->putBitDouble(intensityStyle.lowThreshold);
                    buf->putBitDouble(intensityStyle.highThreshold);
                    buf->putBit(showClipping ? 1 : 0);
                    buf->putBitLong(clippingCount);
                    for (const DRW_PointCloudClipping& clipping : clippings) {
                        buf->putBit(clipping.isInverted ? 1 : 0);
                        buf->putBitShort(static_cast<std::uint16_t>(clipping.type));
                        if (clipping.type == 3)
                            buf->putBitLong(clipping.vertexCount);
                        for (const DRW_Coord& vertex : clipping.vertices)
                            buf->put2RawDouble(vertex);
                        if (clipping.type == 1) {
                            buf->putBitDouble(clipping.zMin);
                            buf->putBitDouble(clipping.zMax);
                        }
                    }
                }
            }
            for (const UTF8STRING& sourceFile : sourceFiles)
                sBuf->putVariableText(version, sourceFile);

            if (!encodeDwgEntHandle(version, buf, handleBuf))
                return false;
            if (version > DRW::AC1024 && sourceFileCount == 0) {
                dwgBufferW *hBuf = handleBuf ? handleBuf : buf;
                auto putHandle = [hBuf](std::uint8_t code, std::uint32_t ref) {
                    dwgHandle handle;
                    handle.code = ref == 0 ? 0 : code;
                    handle.ref = ref;
                    handle.size = 0;
                    for (std::uint32_t value = ref; value != 0; value >>= 8)
                        ++handle.size;
                    hBuf->putHandle(handle);
                };
                putHandle(5, definitionHandle);
                putHandle(3, reactorHandle);
            }
            return true;
        });
}

bool DRW_PointCloudEx::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 100) {
        m_dxfInBody = reader->getStringView() == "AcDbPointCloud";
        return true;
    }
    if (!m_dxfInBody)
        return DRW_Entity::parseCode(code, reader);
    switch (code) {
    case 70:
        if (m_dxfSeen70++ != 0) return false;
        classVersion = reader->getInt32();
        break;
    case 10: extentsMin.x = reader->getDouble(); break;
    case 20: extentsMin.y = reader->getDouble(); break;
    case 30: extentsMin.z = reader->getDouble(); break;
    case 11: extentsMax.x = reader->getDouble(); break;
    case 21: extentsMax.y = reader->getDouble(); break;
    case 31: extentsMax.z = reader->getDouble(); break;
    case 12: ucsOrigin.x = reader->getDouble(); break;
    case 22: ucsOrigin.y = reader->getDouble(); break;
    case 32: ucsOrigin.z = reader->getDouble(); break;
    case 210: ucsXDirection.x = reader->getDouble(); break;
    case 220: ucsXDirection.y = reader->getDouble(); break;
    case 230: ucsXDirection.z = reader->getDouble(); break;
    case 211: ucsYDirection.x = reader->getDouble(); break;
    case 221: ucsYDirection.y = reader->getDouble(); break;
    case 231: ucsYDirection.z = reader->getDouble(); break;
    case 212: ucsZDirection.x = reader->getDouble(); break;
    case 222: ucsZDirection.y = reader->getDouble(); break;
    case 232: ucsZDirection.z = reader->getDouble(); break;
    case 290:
        if (m_dxfHasCropping) {
            if (m_dxfSeen290 % 2 == 0)
                m_dxfCurrentCropping.isInside = reader->getBool();
            else
                m_dxfCurrentCropping.isInverted = reader->getBool();
            ++m_dxfSeen290;
        } else {
            if (m_dxfSeen290++ != 0) return false;
            isLocked = reader->getBool();
        }
        break;
    case 330:
        if (!m_dxfInBody)
            return DRW_Entity::parseCode(code, reader);
        definitionHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 360:
        reactorHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 1: {
        bool retained = false;
        switch (m_dxfTextCount) {
        case 0:
            retained = replaceDxfRetainedStringField(
                reader, m_dxfRetainedNameBytes, name,
                reader->getUtf8String());
            break;
        case 1:
            retained = replaceDxfRetainedStringField(
                reader, m_dxfRetainedIntensityColorSchemeBytes,
                intensityColorScheme, reader->getUtf8String());
            break;
        case 2:
            retained = replaceDxfRetainedStringField(
                reader, m_dxfRetainedCurrentColorSchemeBytes,
                currentColorScheme, reader->getUtf8String());
            break;
        case 3:
            retained = replaceDxfRetainedStringField(
                reader, m_dxfRetainedClassificationColorSchemeBytes,
                classificationColorScheme, reader->getUtf8String());
            break;
        default:
            return false;
        }
        if (!retained)
            return false;
        ++m_dxfTextCount;
        break;
    }
    case 291: showIntensity = reader->getBool(); break;
    case 295: showCropping = reader->getBool(); break;
    case 71:
        if (m_dxfSeen71++ == 0)
            stylizationType = reader->getInt32();
        else if (m_dxfSeen71 == 2)
            intensityOutOfRangeBehavior = reader->getInt32();
        else
            return false;
        break;
    case 72: elevationOutOfRangeBehavior = reader->getInt32(); break;
    case 40:
        if (m_dxfSeen40++ == 0)
            elevationMin = reader->getDouble();
        else if (m_dxfSeen40 == 2)
            elevationMax = reader->getDouble();
        else
            return false;
        break;
    case 41: elevationMax = reader->getDouble(); break;
    case 90:
        if (m_dxfSeen90++ != 0) return false;
        intensityMin = reader->getInt32();
        break;
    case 91:
        if (m_dxfSeen91++ != 0) return false;
        intensityMax = reader->getInt32();
        break;
    case 292: elevationApplyToFixedRange = reader->getBool(); break;
    case 293: intensityAsGradient = reader->getBool(); break;
    case 294: elevationAsGradient = reader->getBool(); break;
    case 92: {
        if (m_dxfSawCroppingCount) return false;
        const std::int32_t count = reader->getInt32();
        if (!isValidCount(count, static_cast<std::int32_t>(kMaxItems)))
            return false;
        croppingCount = count;
        m_dxfSawCroppingCount = true;
        break;
    }
    case 93:
        if (m_dxfHasCropping) {
            if (m_dxfSeen93++ != 0) return false;
            m_dxfCurrentCropping.pointCount = reader->getInt32();
            if (!isValidCount(m_dxfCurrentCropping.pointCount,
                              static_cast<std::int32_t>(kMaxItems))) {
                return false;
            }
            m_dxfCurrentCropping.points.clear();
            if (!DRW::reserve(m_dxfCurrentCropping.points,
                              m_dxfCurrentCropping.pointCount))
                return false;
        } else if (m_dxfSawCroppingCount && croppingCount == 0) {
            if (m_dxfSeen93++ == 0)
                unknownInt0 = reader->getInt32();
            else if (m_dxfSeen93 == 2)
                unknownInt1 = reader->getInt32();
            else
                return false;
        } else {
            return false;
        }
        break;
    case 280:
        if (!m_dxfSawCroppingCount || croppingCount == 0
            || !finishDxfCropping()) {
            return false;
        }
        m_dxfCurrentCropping = DRW_PointCloudExCropping{};
        m_dxfCurrentCropping.type = reader->getInt32();
        if (m_dxfCurrentCropping.type < 0
            || m_dxfCurrentCropping.type > std::numeric_limits<std::uint16_t>::max()) {
            return false;
        }
        m_dxfHasCropping = true;
        m_dxfSeen290 = 0;
        m_dxfSeen93 = 0;
        m_dxfDirectionComponent = 0;
        m_dxfCropPlaneComponent = 0;
        m_dxfCropPointOpen = false;
        break;
    case 13:
    case 23:
    case 33:
        if (!m_dxfHasCropping) {
            if (code == 13) ucsOrigin.x = reader->getDouble();
            else if (code == 23) ucsOrigin.y = reader->getDouble();
            else ucsOrigin.z = reader->getDouble();
        } else if (m_dxfCropPlaneComponent < 3) {
            if (code == 13 && m_dxfCropPlaneComponent != 0) return false;
            if (code == 23 && m_dxfCropPlaneComponent != 1) return false;
            if (code == 33 && m_dxfCropPlaneComponent != 2) return false;
            const double value = reader->getDouble();
            if (code == 13) m_dxfCurrentCropping.cropPlane.x = value;
            else if (code == 23) m_dxfCurrentCropping.cropPlane.y = value;
            else m_dxfCurrentCropping.cropPlane.z = value;
            ++m_dxfCropPlaneComponent;
        } else {
            if (code == 13) {
                if (m_dxfCropPointOpen) return false;
                m_dxfCropPoint = DRW_Coord{};
                m_dxfCropPointOpen = true;
            } else if (!m_dxfCropPointOpen) {
                return false;
            }
            const double value = reader->getDouble();
            if (code == 13) m_dxfCropPoint.x = value;
            else if (code == 23) m_dxfCropPoint.y = value;
            else m_dxfCropPoint.z = value;
            if (code == 33) {
                m_dxfCurrentCropping.points.push_back(m_dxfCropPoint);
                m_dxfCropPointOpen = false;
            }
        }
        break;
    case 213:
    case 223:
    case 233: {
        if (!m_dxfHasCropping || m_dxfDirectionComponent >= 6)
            return false;
        const double value = reader->getDouble();
        DRW_Coord *direction = m_dxfDirectionComponent < 3
            ? &m_dxfCurrentCropping.cropXDirection
            : &m_dxfCurrentCropping.cropYDirection;
        const int component = static_cast<int>(m_dxfDirectionComponent % 3);
        if ((component == 0 && code != 213)
            || (component == 1 && code != 223)
            || (component == 2 && code != 233)) {
            return false;
        }
        if (component == 0) direction->x = value;
        else if (component == 1) direction->y = value;
        else direction->z = value;
        ++m_dxfDirectionComponent;
        break;
    }
    default:
        return DRW_Entity::parseCode(code, reader);
    }
    return true;
}

bool DRW_PointCloudEx::finishDxfCropping() {
    if (!m_dxfHasCropping)
        return true;
    if (m_dxfSeen290 != 2 || m_dxfDirectionComponent != 6
        || m_dxfCropPlaneComponent != 3 || m_dxfCropPointOpen
        || m_dxfSeen93 != 1
        || m_dxfCurrentCropping.points.size()
               != static_cast<std::size_t>(m_dxfCurrentCropping.pointCount)) {
        return false;
    }
    croppings.push_back(m_dxfCurrentCropping);
    m_dxfHasCropping = false;
    return true;
}

bool DRW_PointCloudEx::finalizeDxf() {
    if (!finishDxfCropping())
        return false;
    if (m_dxfSeen70 != 1 || !m_dxfSawCroppingCount)
        return false;
    if (croppingCount == 0)
        return m_dxfSeen93 == 2 && croppings.empty();
    return croppings.size() == static_cast<std::size_t>(croppingCount);
}

void DRW_PointCloudEx::resetDwgState() {
    DRW_Entity::reset();
    classVersion = 0;
    extentsMin = DRW_Coord{0.0, 0.0, 0.0};
    extentsMax = DRW_Coord{0.0, 0.0, 0.0};
    ucsOrigin = DRW_Coord{0.0, 0.0, 0.0};
    ucsXDirection = DRW_Coord{1.0, 0.0, 0.0};
    ucsYDirection = DRW_Coord{0.0, 1.0, 0.0};
    ucsZDirection = DRW_Coord{0.0, 0.0, 1.0};
    isLocked = false;
    definitionHandle = 0;
    reactorHandle = 0;
    name.clear();
    showIntensity = false;
    showCropping = false;
    croppingCount = 0;
    unknownInt0 = 0;
    unknownInt1 = 0;
    stylizationType = 0;
    intensityColorScheme.clear();
    currentColorScheme.clear();
    classificationColorScheme.clear();
    m_dxfRetainedNameBytes = 0u;
    m_dxfRetainedIntensityColorSchemeBytes = 0u;
    m_dxfRetainedCurrentColorSchemeBytes = 0u;
    m_dxfRetainedClassificationColorSchemeBytes = 0u;
    elevationMin = 0.0;
    elevationMax = 0.0;
    intensityMin = 0.0;
    intensityMax = 0.0;
    intensityOutOfRangeBehavior = 0;
    elevationOutOfRangeBehavior = 0;
    elevationApplyToFixedRange = false;
    intensityAsGradient = false;
    elevationAsGradient = false;
    croppings.clear();
    m_dxfCurrentCropping = DRW_PointCloudExCropping{};
    m_dxfTextCount = 0;
    m_dxfSeen70 = 0;
    m_dxfSeen71 = 0;
    m_dxfSeen90 = 0;
    m_dxfSeen91 = 0;
    m_dxfSeen93 = 0;
    m_dxfSeen290 = 0;
    m_dxfSeen40 = 0;
    m_dxfDirectionComponent = 0;
    m_dxfCropPlaneComponent = 0;
    m_dxfSawCroppingCount = false;
    m_dxfInBody = false;
    m_dxfHasCropping = false;
    m_dxfCropPointOpen = false;
    m_dxfCropPoint = DRW_Coord{0.0, 0.0, 0.0};
}

bool DRW_PointCloudEx::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr || version <= DRW::AC1024)
        return fail();

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    dwgBuffer stringProbe = sourceBuf->forkIndependent();
    if (!DRW_Entity::parseDwg(version, &bodyProbe, &stringProbe, bs))
        return fail();

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1021) {
        std::uint64_t ignoredBodyEndBit = 0;
        if (!entityBodyDataEndBit(stringProbe, version, objSize,
                                  ignoredBodyEndBit, &stringEndBit))
            return fail();
    }
    std::uint16_t parsedClassVersion = 0;
    if (!readBoundedBitShort(bodyProbe, bodyEndBit, parsedClassVersion)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit, extentsMin)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit, extentsMax)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit, ucsOrigin)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit, ucsXDirection)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit, ucsYDirection)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit, ucsZDirection))
        return fail();
    classVersion = parsedClassVersion;
    if (!finite(extentsMin) || !finite(extentsMax) || !finite(ucsOrigin)
        || !finite(ucsXDirection) || !finite(ucsYDirection)
        || !finite(ucsZDirection)) {
        return fail();
    }
    if (!readBoundedBit(bodyProbe, bodyEndBit, isLocked))
        return fail();
    if (!readBoundedVariableText(stringProbe, stringEndBit, version, name))
        return fail();
    if (!readBoundedBit(bodyProbe, bodyEndBit, showIntensity)
        || !readBoundedBit(bodyProbe, bodyEndBit, showCropping))
        return fail();
    std::uint32_t declaredCroppings = 0;
    if (!readTableBodyCount(
            version, &bodyProbe, objSize,
            static_cast<std::uint32_t>(kMaxItems), 24,
            declaredCroppings)) {
        return fail();
    }
    croppingCount = static_cast<int>(declaredCroppings);
    croppings.clear();
    if (croppingCount == 0) {
        std::uint16_t parsedStylizationType = 0;
        if (!readBoundedBitLong(bodyProbe, bodyEndBit, unknownInt0)
            || !readBoundedBitLong(bodyProbe, bodyEndBit, unknownInt1)
            || !readBoundedBitShort(bodyProbe, bodyEndBit,
                                    parsedStylizationType))
            return fail();
        stylizationType = parsedStylizationType;
        if (!readBoundedVariableText(stringProbe, stringEndBit, version,
                                     intensityColorScheme)
            || !readBoundedVariableText(stringProbe, stringEndBit, version,
                                        currentColorScheme)
            || !readBoundedVariableText(stringProbe, stringEndBit, version,
                                        classificationColorScheme))
            return fail();
        std::int32_t parsedIntensityMin = 0;
        std::int32_t parsedIntensityMax = 0;
        if (!readBoundedBitDouble(bodyProbe, bodyEndBit, elevationMin)
            || !readBoundedBitDouble(bodyProbe, bodyEndBit, elevationMax)
            || !readBoundedBitLong(bodyProbe, bodyEndBit, parsedIntensityMin)
            || !readBoundedBitLong(bodyProbe, bodyEndBit, parsedIntensityMax))
            return fail();
        intensityMin = static_cast<double>(parsedIntensityMin);
        intensityMax = static_cast<double>(parsedIntensityMax);
        if (!std::isfinite(elevationMin) || !std::isfinite(elevationMax))
            return fail();
        std::uint16_t parsedIntensityBehavior = 0;
        std::uint16_t parsedElevationBehavior = 0;
        if (!readBoundedBitShort(bodyProbe, bodyEndBit,
                                 parsedIntensityBehavior)
            || !readBoundedBitShort(bodyProbe, bodyEndBit,
                                    parsedElevationBehavior)
            || !readBoundedBit(bodyProbe, bodyEndBit,
                               elevationApplyToFixedRange)
            || !readBoundedBit(bodyProbe, bodyEndBit, intensityAsGradient)
            || !readBoundedBit(bodyProbe, bodyEndBit, elevationAsGradient))
            return fail();
        intensityOutOfRangeBehavior = parsedIntensityBehavior;
        elevationOutOfRangeBehavior = parsedElevationBehavior;
    } else {
        unknownInt0 = 0;
        unknownInt1 = 0;
    }
    if (!bodyProbe.isGood() || !stringProbe.isGood()
        || currentDwgBit(&bodyProbe) > bodyEndBit
        || currentDwgBit(&stringProbe) > stringEndBit)
        return fail();

    if (!DRW::reserve(croppings, croppingCount))
        return fail();
    for (std::uint32_t i = 0; i < declaredCroppings; ++i) {
        DRW_PointCloudExCropping cropping;
        std::uint16_t croppingType = 0;
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, croppingType)
            || !readBoundedBit(bodyProbe, bodyEndBit, cropping.isInside)
            || !readBoundedBit(bodyProbe, bodyEndBit, cropping.isInverted)
            || !readBoundedBitCoord(bodyProbe, bodyEndBit,
                                     cropping.cropPlane)
            || !readBoundedBitCoord(bodyProbe, bodyEndBit,
                                     cropping.cropXDirection)
            || !readBoundedBitCoord(bodyProbe, bodyEndBit,
                                     cropping.cropYDirection)) {
            return fail();
        }
        cropping.type = static_cast<int>(croppingType);
        if (!finite(cropping.cropPlane) || !finite(cropping.cropXDirection)
            || !finite(cropping.cropYDirection)) {
            return fail();
        }
        std::uint32_t declaredPoints = 0;
        if (!readTableBodyCount(
                version, &bodyProbe, objSize,
                static_cast<std::uint32_t>(kMaxItems),
                6, declaredPoints)) {
            return fail();
        }
        std::uint64_t pointBits = 0;
        if (!dwgSafety::multiply(declaredPoints, 6, pointBits)
            || !proxyEntityHasBits(bodyProbe, bodyEndBit, pointBits)) {
            return fail();
        }
        cropping.pointCount = static_cast<int>(declaredPoints);
        if (!DRW::reserve(cropping.points, cropping.pointCount))
            return fail();
        for (std::uint32_t j = 0; j < declaredPoints; ++j) {
            DRW_Coord point;
            if (!readBoundedBitCoord(bodyProbe, bodyEndBit, point))
                return fail();
            cropping.points.push_back(point);
        }
        if (!std::all_of(cropping.points.begin(), cropping.points.end(), finite))
            return fail();
        croppings.push_back(std::move(cropping));
    }

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();
    dwgHandle definition;
    dwgHandle reactor;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                              definition)
        || !readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                                 reactor))
        return fail();
    const std::uint32_t parsedDefinitionHandle = definition.ref;
    const std::uint32_t parsedReactorHandle = reactor.ref;
    if (!handleProbe.isGood() || !stringProbe.isGood())
        return fail();
    definitionHandle = parsedDefinitionHandle;
    reactorHandle = parsedReactorHandle;
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_PointCloudEx::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                                  dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto fitsUint16 = [](int value) {
        return value >= 0
            && value <= std::numeric_limits<std::uint16_t>::max();
    };
    if (version <= DRW::AC1024
        || classVersion > std::numeric_limits<std::uint16_t>::max()
        || croppingCount < 0
        || croppingCount > static_cast<int>(kMaxItems)
        || croppings.size() != static_cast<std::size_t>(croppingCount)) {
        return false;
    }
    for (const DRW_PointCloudExCropping& cropping : croppings) {
        if (cropping.pointCount < 0
            || cropping.pointCount > static_cast<int>(kMaxItems)
            || cropping.points.size() != static_cast<std::size_t>(cropping.pointCount)) {
            return false;
        }
        if (!fitsUint16(cropping.type) || !finite(cropping.cropPlane)
            || !finite(cropping.cropXDirection)
            || !finite(cropping.cropYDirection)) {
            return false;
        }
        for (const DRW_Coord& point : cropping.points) {
            if (!finite(point))
                return false;
        }
    }
    if (!finite(extentsMin) || !finite(extentsMax) || !finite(ucsOrigin)
        || !finite(ucsXDirection) || !finite(ucsYDirection)
        || !finite(ucsZDirection) || !std::isfinite(elevationMin)
        || !std::isfinite(elevationMax)
        || !fitsUint16(stylizationType)
        || !fitsUint16(intensityOutOfRangeBehavior)
        || !fitsUint16(elevationOutOfRangeBehavior)) {
        return false;
    }
    const auto integral32 = [](double value) {
        return std::isfinite(value)
            && value >= static_cast<double>(std::numeric_limits<std::int32_t>::min())
            && value <= static_cast<double>(std::numeric_limits<std::int32_t>::max())
            && std::floor(value) == value;
    };
    if (croppingCount == 0
        && (!integral32(intensityMin) || !integral32(intensityMax))) {
        return false;
    }
    // The modeled DWG layout carries these values only when there are no
    // croppings. Refuse values that would otherwise disappear on readback.
    if (croppingCount != 0
        && (unknownInt0 != 0 || unknownInt1 != 0 || stylizationType != 0
            || !intensityColorScheme.empty() || !currentColorScheme.empty()
            || !classificationColorScheme.empty() || elevationMin != 0.0
            || elevationMax != 0.0 || intensityMin != 0.0
            || intensityMax != 0.0 || intensityOutOfRangeBehavior != 0
            || elevationOutOfRangeBehavior != 0 || elevationApplyToFixedRange
            || intensityAsGradient || elevationAsGradient)) {
        return false;
    }

    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [&](dwgBufferW *buf, dwgBufferW *strBuf, dwgBufferW *handleBuf) {
            oType = kDwgClassNum;
            if (!encodeDwgCommon(version, buf, strBuf))
                return false;
            dwgBufferW *sBuf = strBuf ? strBuf : buf;
            buf->putBitShort(static_cast<std::uint16_t>(classVersion));
            buf->put3BitDouble(extentsMin);
            buf->put3BitDouble(extentsMax);
            buf->put3BitDouble(ucsOrigin);
            buf->put3BitDouble(ucsXDirection);
            buf->put3BitDouble(ucsYDirection);
            buf->put3BitDouble(ucsZDirection);
            buf->putBit(isLocked ? 1 : 0);
            sBuf->putVariableText(version, name);
            buf->putBit(showIntensity ? 1 : 0);
            buf->putBit(showCropping ? 1 : 0);
            buf->putBitLong(croppingCount);
            if (croppingCount == 0) {
                buf->putBitLong(unknownInt0);
                buf->putBitLong(unknownInt1);
                buf->putBitShort(static_cast<std::uint16_t>(stylizationType));
                sBuf->putVariableText(version, intensityColorScheme);
                sBuf->putVariableText(version, currentColorScheme);
                sBuf->putVariableText(version, classificationColorScheme);
                buf->putBitDouble(elevationMin);
                buf->putBitDouble(elevationMax);
                buf->putBitLong(static_cast<std::int32_t>(intensityMin));
                buf->putBitLong(static_cast<std::int32_t>(intensityMax));
                buf->putBitShort(static_cast<std::uint16_t>(intensityOutOfRangeBehavior));
                buf->putBitShort(static_cast<std::uint16_t>(elevationOutOfRangeBehavior));
                buf->putBit(elevationApplyToFixedRange ? 1 : 0);
                buf->putBit(intensityAsGradient ? 1 : 0);
                buf->putBit(elevationAsGradient ? 1 : 0);
            }
            for (const DRW_PointCloudExCropping& cropping : croppings) {
                buf->putBitShort(static_cast<std::uint16_t>(cropping.type));
                buf->putBit(cropping.isInside ? 1 : 0);
                buf->putBit(cropping.isInverted ? 1 : 0);
                buf->put3BitDouble(cropping.cropPlane);
                buf->put3BitDouble(cropping.cropXDirection);
                buf->put3BitDouble(cropping.cropYDirection);
                buf->putBitLong(cropping.pointCount);
                for (const DRW_Coord& point : cropping.points)
                    buf->put3BitDouble(point);
            }
            if (!encodeDwgEntHandle(version, buf, handleBuf))
                return false;

            dwgBufferW *hBuf = handleBuf ? handleBuf : buf;
            auto putHandle = [hBuf](std::uint8_t code, std::uint32_t ref) {
                dwgHandle handle;
                handle.code = ref == 0 ? 0 : code;
                handle.ref = ref;
                handle.size = 0;
                for (std::uint32_t value = ref; value != 0; value >>= 8)
                    ++handle.size;
                hBuf->putHandle(handle);
            };
            putHandle(5, definitionHandle);
            putHandle(3, reactorHandle);
            return true;
        });
}

bool DRW_Surface::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 1:
    case 3: {
        // SURFACE ACIS payloads use text groups in the AcDbModelerGeometry
        // subclass. Keep the bytes verbatim; group 3 is a continuation of
        // the same payload and must not be interpreted as a surface field.
        const std::string_view text = reader->getStringView();
        const std::size_t offset = rawAcisData.size();
        if (dxfPayloadChunks.size()
                >= static_cast<std::size_t>(
                    std::numeric_limits<int>::max())
            || !DRW::reserve(dxfPayloadChunks,
                             static_cast<int>(dxfPayloadChunks.size() + 1u)))
            return false;
        DxfReadRetainedLeaseCheckpoint retainedCheckpoint(
            m_dxfRetainedStringLease);
        if (!retainDxfReadBytes(m_dxfRetainedStringLease,
                                reader->retainedByteBudget(), text.size()))
            return false;
        if (!appendTextBytesChecked(rawAcisData, text,
                                    dwgSafety::MaxBufferSize))
            return false;
        try {
            dxfPayloadChunks.emplace_back(code, offset, text.size());
        } catch (...) {
            rawAcisData.resize(offset);
            return false;
        }
        retainedCheckpoint.commit();
        break;
    }
    case 70: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0,
                               std::numeric_limits<std::int16_t>::max(), value))
            return false;
        modelerFormatVersion = value;
        break;
    }
    case 71: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0,
                               std::numeric_limits<std::int16_t>::max(), value))
            return false;
        uIsolines = value;
        break;
    }
    case 72: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0,
                               std::numeric_limits<std::int16_t>::max(), value))
            return false;
        vIsolines = value;
        break;
    }
    case 310:
        // AcDbEntity proxy graphics precede the AcDbModelerGeometry subclass,
        // so the announced bytes belong to the entity, not to the ACIS body.
        if (numProxyGraph > 0
            && proxyGraphics.size() < static_cast<std::size_t>(numProxyGraph))
            return DRW_Entity::parseCode(code, reader);
        {
            const std::string_view hex = reader->getStringView();
            if ((hex.size() & 1u) != 0u)
                return false;
            const std::size_t retainedBytes = hex.size() / 2u;
            DxfReadRetainedLeaseCheckpoint retainedCheckpoint(
                m_dxfRetainedStringLease);
            if (!retainDxfReadBytes(m_dxfRetainedStringLease,
                                    reader->retainedByteBudget(),
                                    retainedBytes))
                return false;
            const std::size_t offset = rawAcisData.size();
            const std::size_t length = retainedBytes;
            if (dxfPayloadChunks.size()
                    >= static_cast<std::size_t>(
                        std::numeric_limits<int>::max())
                || !DRW::reserve(
                    dxfPayloadChunks,
                    static_cast<int>(dxfPayloadChunks.size() + 1u)))
                return false;
            if (!appendHexBytesChecked(rawAcisData, hex,
                                       dwgSafety::MaxBufferSize))
                return false;
            try {
                dxfPayloadChunks.emplace_back(code, offset, length);
            } catch (...) {
                rawAcisData.resize(offset);
                return false;
            }
            retainedCheckpoint.commit();
        }
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }
    return true;
}
