/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2022 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include "drw_objects_detail.h"

using drw_detail::consumeZeroPaddingWithinBounds;
using drw_detail::countFitsObjectBody;
using drw_detail::currentObjectDwgBit;
using drw_detail::hasGeoDataCivilTail;
using drw_detail::isValidAssocCount;
using drw_detail::makeRefW;
using drw_detail::objectBodyDataEnd;
using drw_detail::objectBodyFitsSize;
using drw_detail::objectHandleStreamEndBit;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::read2RawDoubleWithinBody;
using drw_detail::read3BitDoubleWithinBody;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readBoundedObjectId;
using drw_detail::readHandleWithinBody;
using drw_detail::readObjectCommonHandles;
using drw_detail::readObjectHandleRef;
using drw_detail::readRawCharWithinBody;
using drw_detail::readRawDoubleWithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;

namespace {

bool spatialFilterBoundaryIsSimple(
    const std::vector<DRW_Coord>& boundary) {
    // Two points describe the special rectangular boundary, not a polygon.
    if (boundary.size() <= 2u)
        return true;

    std::size_t pointCount = boundary.size();
    const auto samePoint = [](const DRW_Coord& left, const DRW_Coord& right) {
        return left.x == right.x && left.y == right.y;
    };
    // Accept the common explicitly closed-ring spelling while testing the
    // same boundary that the implicit closing edge would represent.
    if (pointCount > 3u && samePoint(boundary.front(), boundary.back()))
        --pointCount;
    if (pointCount < 3u)
        return false;

    const auto orientation = [](const DRW_Coord& a, const DRW_Coord& b,
                                const DRW_Coord& c) {
        const long double abx = static_cast<long double>(b.x) - a.x;
        const long double aby = static_cast<long double>(b.y) - a.y;
        const long double acx = static_cast<long double>(c.x) - a.x;
        const long double acy = static_cast<long double>(c.y) - a.y;
        const long double left = abx * acy;
        const long double right = aby * acx;
        const long double determinant = left - right;
        if (!std::isfinite(left) || !std::isfinite(right)
            || !std::isfinite(determinant))
            return 2;
        if (determinant == 0.0L)
            return 0;
        const long double errorBound =
            8.0L * std::numeric_limits<long double>::epsilon()
            * (std::abs(left) + std::abs(right));
        if (std::abs(determinant) <= errorBound)
            return 2;
        return determinant < 0.0L ? -1 : 1;
    };
    const auto withinBounds = [](const DRW_Coord& point,
                                 const DRW_Coord& start,
                                 const DRW_Coord& end) {
        return point.x >= std::min(start.x, end.x)
            && point.x <= std::max(start.x, end.x)
            && point.y >= std::min(start.y, end.y)
            && point.y <= std::max(start.y, end.y);
    };
    const auto segmentsIntersect = [&](const DRW_Coord& a,
                                       const DRW_Coord& b,
                                       const DRW_Coord& c,
                                       const DRW_Coord& d) {
        const int abc = orientation(a, b, c);
        const int abd = orientation(a, b, d);
        const int cda = orientation(c, d, a);
        const int cdb = orientation(c, d, b);
        // Numerically ambiguous near-collinear pairs are refused
        // conservatively; a writer must not export a possibly invalid polygon.
        if (abc == 2 || abd == 2 || cda == 2 || cdb == 2)
            return true;
        if (abc == 0 && withinBounds(c, a, b))
            return true;
        if (abd == 0 && withinBounds(d, a, b))
            return true;
        if (cda == 0 && withinBounds(a, c, d))
            return true;
        if (cdb == 0 && withinBounds(b, c, d))
            return true;
        return ((abc < 0) != (abd < 0))
            && ((cda < 0) != (cdb < 0));
    };

    for (std::size_t current = 0; current < pointCount; ++current) {
        const std::size_t previous = (current + pointCount - 1u) % pointCount;
        const std::size_t next = (current + 1u) % pointCount;
        const DRW_Coord& a = boundary[previous];
        const DRW_Coord& b = boundary[current];
        const DRW_Coord& c = boundary[next];
        if (samePoint(a, b) || samePoint(b, c))
            return false;
        const int turn = orientation(a, b, c);
        if (turn == 2)
            return false;
        if (turn == 0
            && ((a.x < b.x && c.x < b.x)
                || (a.x > b.x && c.x > b.x)
                || (a.y < b.y && c.y < b.y)
                || (a.y > b.y && c.y > b.y)))
            return false;
    }

    for (std::size_t first = 0; first < pointCount; ++first) {
        const std::size_t firstNext = (first + 1u) % pointCount;
        const DRW_Coord& a = boundary[first];
        const DRW_Coord& b = boundary[firstNext];
        for (std::size_t second = first + 1u;
             second < pointCount; ++second) {
            const std::size_t secondNext = (second + 1u) % pointCount;
            if (second == firstNext || (first == 0u && secondNext == 0u))
                continue;
            const DRW_Coord& c = boundary[second];
            const DRW_Coord& d = boundary[secondNext];
            if (std::max(std::min(a.x, b.x), std::min(c.x, d.x))
                    > std::min(std::max(a.x, b.x), std::max(c.x, d.x))
                || std::max(std::min(a.y, b.y), std::min(c.y, d.y))
                    > std::min(std::max(a.y, b.y), std::max(c.y, d.y)))
                continue;
            if (segmentsIntersect(a, b, c, d))
                return false;
        }
    }
    return true;
}

} // namespace

bool DRW_SortEntsTable::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // AcDbSortentsTable DXF.  Body codes reuse the header handle codes, so the
    // "100 AcDbSortentsTable" marker gates them: before it, 5/330 are the
    // object's own handle/owner (base); after it, 330=block owner and the
    // 331(entity)/5(sort) pairs build the draw-order map.  Code map per dwgTs
    // parseObjectsSortEntsAndDimAssocDxf.ts.
    if (code == 100) {
        if (reader->getStringView() == "AcDbSortentsTable") {
            if (m_dxfInBody)
                return false;
            m_dxfInBody = true;
        }
        return true;
    }
    if (m_dxfInBody) {
        switch (code) {
        case 330: {
            if (m_dxfHasBlockOwner || m_dxfPendingEntity.has_value()
                || !m_entityHandles.empty() || !reader->isValidHandleString())
                return false;
            const std::uint32_t owner = reader->getHandleString();
            if (owner == DRW::NoHandle)
                return false;
            m_blockOwnerHandle = owner;
            m_dxfHasBlockOwner = true;
            return true;
        }
        case 331: {
            if (!m_dxfHasBlockOwner || m_dxfPendingEntity.has_value()
                || m_entityHandles.size() >= kMaxEntries
                || !reader->isValidHandleString())
                return false;
            // Null entity references are harmless and drop their pair.
            m_dxfPendingEntity = reader->getHandleString();
            return true;
        }
        case 5: {
            if (!m_dxfPendingEntity.has_value()
                || !reader->isValidHandleString())
                return false;
            const std::uint32_t sort = reader->getHandleString();
            if (*m_dxfPendingEntity != DRW::NoHandle) {
                m_entityHandles.push_back(*m_dxfPendingEntity);
                m_sortHandles.push_back(sort);
            }
            m_dxfPendingEntity.reset();
            return true;
        }
        default: break;
        }
    }
    return DRW_TableEntry::parseCode(code, reader);
}

bool DRW_SortEntsTable::finalizeDxf() {
    return m_dxfInBody && m_dxfHasBlockOwner && !m_dxfPendingEntity.has_value()
        && m_blockOwnerHandle != DRW::NoHandle
        && m_entityHandles.size() == m_sortHandles.size()
        && m_entityHandles.size() <= kMaxEntries;
}

bool DRW_ImageDefinitionReactor::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // AcDbRasterImageDefReactor DXF: a single class-version field (90).
    switch (code) {
    case 90: {
        const std::int32_t value = reader->getInt32();
        if (value < 0 || value > kMaxClassVersion)
            return false;
        m_classVersion = value;
        break;
    }
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

void DRW_ImageDefinitionReactor::reset() {
    DRW_TableEntry::reset();
    tType = DRW::IMAGEDEFREACTOR;
    m_classVersion = 0;
}

bool DRW_ImageDefinitionReactor::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    reset();
    if (buf == nullptr)
        return fail();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing IMAGEDEF_REACTOR ******************\n");
    if (!ret)
        return fail();

    // Read the data-stream body (class_version) BEFORE the handle stream, then
    // seek buf itself to the handle stream: a no-op for <=AC1018 (handles are
    // inline right after the body) and a reposition for R2007+. The previous
    // order read parent/reactor/xdict handles from a body-start copy, which the
    // no-op <=AC1018 seek left pointing at the class_version bytes -> garbage
    // owner handles in every pre-R2007 drawing with a raster image. This mirrors
    // the EvaluationGraph fix (7edf47978) and the DRW_Dictionary pattern.
    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = *sBuf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();
    std::int32_t classVersion = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, classVersion)
        || classVersion < 0 || classVersion > kMaxClassVersion
        || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    dwgBuffer handleBuffer = *buf;
    if (version <= DRW::AC1018)
        handleBuffer = *bodyBuf;
    seekObjectHandleStream(version, &handleBuffer, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuffer.isGood()
        || !this->readDwgObjectCommonHandles(version, &handleBuffer, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();
    m_classVersion = static_cast<std::uint32_t>(classVersion);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
}

bool DRW_ImageDefinitionReactor::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                            dwgBufferW *strBuf,
                                            dwgBufferW *handleBuf) const {
    if (buf == nullptr || m_classVersion < 0
        || m_classVersion > kMaxClassVersion
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;
    DRW_UNUSED(strBuf);
    const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
        ? extensionDictionaryFlag() : 0;
    dwgBufferW stagedBody;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *buf;
        const bool separateHandles = handleBuf != nullptr && handleBuf != buf
            && version > DRW::AC1014;
        if (separateHandles)
            stagedHandles = *handleBuf;
        dwgBufferW *hb = separateHandles ? &stagedHandles : &stagedBody;
        stagedBody.putBitLong(m_classVersion);
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            effectiveXDictFlag, &reactorHandles, xDictHandle);
        if (!stagedBody.isGood() || !hb->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateHandles)
            handleBuf->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_SpatialFilter::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // AcDbSpatialFilter / AcDbFilter DXF: the clip boundary polygon, the OCS
    // normal + origin, clip flags/distances, and the two 4x3 transform matrices.
    static constexpr std::size_t kMatrixValueCount = 24;
    auto parseCode40Stream = [this]() {
        if (m_dxfCode40Values.size() < kMatrixValueCount)
            return true;
        const std::size_t matrixStart =
            m_dxfCode40Values.size() - kMatrixValueCount;
        std::vector<double> inverse;
        std::vector<double> insert;
        if (!DRW::reserve(inverse, 12) || !DRW::reserve(insert, 12))
            return false;
        try {
            inverse.insert(inverse.end(),
                           m_dxfCode40Values.begin()
                               + static_cast<std::ptrdiff_t>(matrixStart),
                           m_dxfCode40Values.begin()
                               + static_cast<std::ptrdiff_t>(matrixStart + 12));
            insert.insert(insert.end(),
                          m_dxfCode40Values.begin()
                              + static_cast<std::ptrdiff_t>(matrixStart + 12),
                          m_dxfCode40Values.begin()
                              + static_cast<std::ptrdiff_t>(matrixStart + 24));
        } catch (...) {
            return false;
        }
        if (matrixStart > 0)
            m_frontDistance = m_dxfCode40Values.front();
        m_inverseInsertTransform.swap(inverse);
        m_insertTransform.swap(insert);
        return true;
    };
    switch (code) {
    case 10:
        if (m_boundaryPoints.size() >= kMaxBoundaryPoints)
            return false;
        try {
            m_boundaryPoints.push_back(
                DRW_Coord(reader->getDouble(), 0.0, 0.0));
            m_dxfBoundaryPointYSeen.push_back(0u);
        } catch (...) {
            return false;
        }
        break;
    case 20:
        if (m_boundaryPoints.empty()
            || m_dxfBoundaryPointYSeen.size() != m_boundaryPoints.size()
            || m_dxfBoundaryPointYSeen.back() != 0u)
            return false;
        m_boundaryPoints.back().y = reader->getDouble();
        m_dxfBoundaryPointYSeen.back() = 1u;
        break;
    case 210: m_normal.x = reader->getDouble(); break;
    case 220: m_normal.y = reader->getDouble(); break;
    case 230: m_normal.z = reader->getDouble(); break;
    case 11: m_origin.x = reader->getDouble(); break;
    case 21: m_origin.y = reader->getDouble(); break;
    case 31: m_origin.z = reader->getDouble(); break;
    case 71:
    case 72:
    case 73: {
        const std::uint8_t flagMask = code == 71 ? 0x01u
            : (code == 72 ? 0x02u : 0x04u);
        if ((m_dxfFlagsSeenMask & flagMask) != 0u)
            return false;
        const std::int32_t flagValue = reader->getInt32();
        if (flagValue != 0 && flagValue != 1)
            return false;
        m_dxfFlagsSeenMask = static_cast<std::uint8_t>(
            m_dxfFlagsSeenMask | flagMask);
        if (code == 71)
            m_displayBoundary = (flagValue == 1);
        else if (code == 72)
            m_clipFrontPlane = (flagValue == 1);
        else
            m_clipBackPlane = (flagValue == 1);
        break;
    }
    case 40:
        if (m_dxfCode40Values.size() >= kMatrixValueCount + 1)
            return false;
        try {
            m_dxfCode40Values.push_back(reader->getDouble());
        } catch (...) {
            return false;
        }
        if (!parseCode40Stream())
            return false;
        break;
    case 41:
        if (m_dxfBackDistanceSeen)
            return false;
        m_backDistance = reader->getDouble();
        m_dxfBackDistanceSeen = true;
        break;
    case 70:
        if (m_dxfBoundaryPointCountSeen)
            return false;
        m_dxfBoundaryPointCount = reader->getInt32();
        if (m_dxfBoundaryPointCount < 2
            || m_dxfBoundaryPointCount
                > static_cast<std::int32_t>(kMaxBoundaryPoints))
            return false;
        m_dxfBoundaryPointCountSeen = true;
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_SpatialFilter::hasValidDxfFields() const {
    if (m_boundaryPoints.size() < 2u
        || m_boundaryPoints.size() > kMaxBoundaryPoints
        || m_inverseInsertTransform.size() != 12u
        || m_insertTransform.size() != 12u)
        return false;

    const auto finiteCoord = [](const DRW_Coord& value) {
        return std::isfinite(value.x) && std::isfinite(value.y)
            && std::isfinite(value.z);
    };
    if (!finiteCoord(m_normal) || !finiteCoord(m_origin)
        || !std::isfinite(m_frontDistance) || !std::isfinite(m_backDistance))
        return false;
    for (const DRW_Coord& point : m_boundaryPoints) {
        if (!finiteCoord(point) || point.z != 0.0)
            return false;
    }

    // Autodesk requires polygon clipping boundaries to be non-self-intersecting.
    if (!spatialFilterBoundaryIsSimple(m_boundaryPoints))
        return false;
    const auto finiteValues = [](const std::vector<double>& values) {
        return std::all_of(values.cbegin(), values.cend(),
                           [](double value) { return std::isfinite(value); });
    };
    return finiteValues(m_inverseInsertTransform)
        && finiteValues(m_insertTransform);
}

bool DRW_SpatialFilter::hasValidDxfSourceFields() const {
    if (!hasValidDxfFields()
        || m_dxfBoundaryPointYSeen.size() != m_boundaryPoints.size()
        || std::any_of(m_dxfBoundaryPointYSeen.cbegin(),
                       m_dxfBoundaryPointYSeen.cend(),
                       [](std::uint8_t seen) { return seen == 0u; })
        || (m_dxfBoundaryPointCountSeen
            && m_dxfBoundaryPointCount
                != static_cast<std::int32_t>(m_boundaryPoints.size()))
        || m_dxfCode40Values.size() != (m_clipFrontPlane ? 25u : 24u)
        || (m_clipBackPlane != m_dxfBackDistanceSeen))
        return false;

    return std::all_of(m_dxfCode40Values.cbegin(),
                       m_dxfCode40Values.cend(),
                       [](double value) { return std::isfinite(value); });
}

void DRW_SpatialFilter::reset() {
    DRW_TableEntry::reset();
    tType = DRW::SPATIALFILTER;
    m_boundaryPoints.clear();
    m_normal = DRW_Coord{0.0, 0.0, 1.0};
    m_origin = DRW_Coord{0.0, 0.0, 0.0};
    m_displayBoundary = false;
    m_clipFrontPlane = false;
    m_clipBackPlane = false;
    m_frontDistance = 0.0;
    m_backDistance = 0.0;
    m_inverseInsertTransform.clear();
    m_insertTransform.clear();
    m_dxfCode40Values.clear();
    m_dxfBoundaryPointYSeen.clear();
    m_dxfBoundaryPointCount = 0;
    m_dxfFlagsSeenMask = 0;
    m_dxfBoundaryPointCountSeen = false;
    m_dxfBackDistanceSeen = false;
}

bool DRW_SpatialFilter::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    reset();
    if (buf == nullptr)
        return fail();
    try {
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing SPATIAL_FILTER ********************\n");
    if (!ret)
        return fail();

    // Body fields FIRST (per libreDWG dwg2.spec DWG_OBJECT(SPATIAL_FILTER) and
    // ODA 20.4.94), then the common handle prefix via START_OBJECT_HANDLE_STREAM
    // -- matching the in-tree convention in DRW_DictionaryVar/DRW_PlotSettings.
    // For AC1015/AC1018 the handle stream is inline (hBuf == buf), so reading
    // the common handle prefix before the body would desync the bit position
    // and corrupt every subsequent body BitShort.
    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = *sBuf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : sBuf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();
    std::int32_t pointCount = 0;
    if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, pointCount)
        || pointCount < 0
        || pointCount > static_cast<std::int32_t>(kMaxBoundaryPoints))
        return fail();
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto finite2 = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y);
    };
    if (!countFitsObjectBody(bodyBuf, version, bodyEnd, pointCount, 128))
        return fail();
    std::vector<DRW_Coord> boundaryPoints;
    if (!DRW::reserve(boundaryPoints, pointCount))
        return fail();
    for (std::int32_t i = 0; i < pointCount; ++i) {
        DRW_Coord point;
        if (!read2RawDoubleWithinBody(bodyBuf, version, bodyEnd, point)
            || !finite2(point))
            return fail();
        boundaryPoints.push_back(point);
    }

    DRW_Coord normal;
    DRW_Coord origin;
    std::int32_t displayBoundaryValue = 0;
    std::int32_t clipFrontPlaneValue = 0;
    std::int32_t clipBackPlaneValue = 0;
    double frontDistance = 0.0;
    double backDistance = 0.0;
    if (!read3BitDoubleWithinBody(bodyBuf, version, bodyEnd, normal)
        || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd, origin)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                   displayBoundaryValue)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                   clipFrontPlaneValue)
        || (clipFrontPlaneValue != 0
            && !readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                         frontDistance))
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                   clipBackPlaneValue)
        || (clipBackPlaneValue != 0
            && !readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                        backDistance)))
        return fail();
    const bool displayBoundary = displayBoundaryValue != 0;
    const bool clipFrontPlane = clipFrontPlaneValue != 0;
    const bool clipBackPlane = clipBackPlaneValue != 0;

    auto readMatrix = [bodyBuf, version, bodyEnd](std::vector<double>& matrix) {
        matrix.clear();
        matrix.reserve(12);
        for (int i = 0; i < 12; ++i) {
            double value = 0.0;
            if (!readBitDoubleWithinBody(bodyBuf, version, bodyEnd, value))
                return false;
            matrix.push_back(value);
        }
        return true;
    };
    std::vector<double> inverseInsertTransform;
    std::vector<double> insertTransform;
    if (!readMatrix(inverseInsertTransform)
        || !readMatrix(insertTransform)
        || !bodyBuf->isGood() || !finite(normal) || !finite(origin)
        || (clipFrontPlane && !std::isfinite(frontDistance))
        || (clipBackPlane && !std::isfinite(backDistance))
        || !std::all_of(inverseInsertTransform.begin(),
                        inverseInsertTransform.end(),
                        [](double value) { return std::isfinite(value); })
        || !std::all_of(insertTransform.begin(), insertTransform.end(),
                        [](double value) { return std::isfinite(value); }))
        return fail();

    const std::uint64_t bodyBitOffset = currentObjectDwgBit(bodyBuf);
    if (version > DRW::AC1018 && bodyEnd != 0 && bodyBitOffset > bodyEnd)
        return fail();
    if (!bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    // Common handle prefix LAST.  For AC1015/AC1018 hBuf == buf (inline); for
    // AC1024+ hBuf is a separate cursor seeked to objSize.
    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    seekObjectHandleStream(version, hBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    m_boundaryPoints = std::move(boundaryPoints);
    m_normal = normal;
    m_origin = origin;
    m_displayBoundary = displayBoundary;
    m_clipFrontPlane = clipFrontPlane;
    m_frontDistance = frontDistance;
    m_clipBackPlane = clipBackPlane;
    m_backDistance = backDistance;
    m_inverseInsertTransform = std::move(inverseInsertTransform);
    m_insertTransform = std::move(insertTransform);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;

    DRW_DBG("SPATIAL_FILTER boundary points: ");
    DRW_DBG(static_cast<int>(m_boundaryPoints.size())); DRW_DBG("\n");
    return buf->isGood() && hBuf->isGood() ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_GeoData::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // GEODATA's archival v1 and modern v2+ tagged-code grammars overlap.
    // Keep the version-specific meanings separate; Autodesk's 2009 code-70
    // description also conflicts with later references and peer mappings, so
    // retain the v1 value as uninterpreted flags.
    auto ownerBytes = [this](DxfRetainedTextField field) -> std::size_t& {
        return m_dxfRetainedTextBytes[static_cast<std::size_t>(field)];
    };
    auto appendRetainedText = [this, &reader, &ownerBytes](
        DxfRetainedTextField field, UTF8STRING& destination,
        UTF8STRING value) {
        if (value.size()
            > (std::numeric_limits<std::size_t>::max)() - destination.size())
            return false;
        UTF8STRING combined = destination;
        combined += value;
        if (!replaceDxfRetainedStringBytes(
                reader, ownerBytes(field), combined.size()))
            return false;
        destination = std::move(combined);
        return true;
    };
    auto ensurePoint = [this](std::size_t index) {
        if (index >= 100000)
            return false;
        if (m_points.size() <= index)
            return DRW::resize(m_points, static_cast<int>(index + 1));
        return true;
    };
    auto ensureFace = [this](std::size_t index) {
        if (index >= 100000)
            return false;
        if (m_faces.size() <= index)
            return DRW::resize(m_faces, static_cast<int>(index + 1));
        return true;
    };
    const auto beginMesh = [this](std::int32_t count) {
        if (count < 0 || count > 100000)
            return false;
        m_points.clear();
        if (!DRW::reserve(m_points, count))
            return false;
        m_dxfSourcePointIndex = 0;
        m_dxfTargetPointIndex = 0;
        return true;
    };
    const bool legacy = m_version == 1;
    const bool legacyCivil = legacy && m_dxfInLegacyCivilData;
    switch (code) {
    case 100:
        m_dxfInGeoDataSubclass = reader->getStringView() == "AcDbGeoData";
        break;
    case 3: {
        const std::string_view marker = reader->getStringView();
        if (legacy && marker == "CIVIC3D_DATA_BEGIN") {
            m_legacy.m_civil.m_present = true;
            m_dxfInLegacyCivilData = true;
        } else {
            return DRW_TableEntry::parseCode(code, reader);
        }
        break;
    }
    case 4:
        if (legacy && reader->getStringView() == "CIVIC3D_DATA_END")
            m_dxfInLegacyCivilData = false;
        else
            return DRW_TableEntry::parseCode(code, reader);
        break;
    case 330:
        if (m_dxfInGeoDataSubclass)
            m_hostBlockHandle = reader->getHandleString();
        else
            parentHandle = reader->getHandleString();
        break;
    case 90:  m_version = reader->getInt32(); break;
    case 70:
        if (legacy)
            m_legacy.m_controlFlags = reader->getInt32();
        else
            m_coordinatesType = reader->getInt32();
        break;
    case 10:  m_designPoint.x = reader->getDouble(); break;
    case 20:  m_designPoint.y = reader->getDouble(); break;
    case 30:  m_designPoint.z = reader->getDouble(); break;
    case 11:
        if (legacy) m_legacy.m_secondWcsPoint.x = reader->getDouble();
        else m_referencePoint.x = reader->getDouble();
        break;
    case 21:
        if (legacy) m_legacy.m_secondWcsPoint.y = reader->getDouble();
        else m_referencePoint.y = reader->getDouble();
        break;
    case 31:
        if (legacy) m_legacy.m_secondWcsPoint.z = reader->getDouble();
        else m_referencePoint.z = reader->getDouble();
        break;
    case 40:
        if (legacy) m_legacy.m_geolocation[0] = reader->getDouble();
        else m_horizontalUnitScale = reader->getDouble();
        break;
    case 41:
        if (legacy) m_legacy.m_geolocation[1] = reader->getDouble();
        else m_verticalUnitScale = reader->getDouble();
        break;
    case 42:
        if (legacy) m_legacy.m_geolocation[2] = reader->getDouble();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 43:
        if (legacy) m_legacy.m_drawingScales[0] = reader->getDouble();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 44:
        if (legacy) m_legacy.m_drawingScales[1] = reader->getDouble();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 45:
        if (legacy) m_legacy.m_drawingScales[2] = reader->getDouble();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 46:
        if (legacy) m_legacy.m_mapUnits = reader->getDouble();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 52:
        if (legacy) m_legacy.m_northDirectionAngle = reader->getDouble();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 91:
        if (legacy) m_legacy.m_dwgUnits = reader->getInt32();
        else m_horizontalUnits = reader->getInt32();
        break;
    case 92:
        if (legacy && !legacyCivil) {
            if (!beginMesh(reader->getInt32()))
                return false;
        } else if (!legacy) {
            m_verticalUnits = reader->getInt32();
        } else {
            return DRW_TableEntry::parseCode(code, reader);
        }
        break;
    case 210: m_upDirection.x = reader->getDouble(); break;
    case 220: m_upDirection.y = reader->getDouble(); break;
    case 230: m_upDirection.z = reader->getDouble(); break;
    case 12:
        if (legacy) {
            if (!ensurePoint(m_dxfSourcePointIndex)) return false;
            m_points[m_dxfSourcePointIndex].m_source.x = reader->getDouble();
        } else {
            m_northDirection.x = reader->getDouble();
        }
        break;
    case 22:
        if (legacy) {
            if (!ensurePoint(m_dxfSourcePointIndex)) return false;
            m_points[m_dxfSourcePointIndex].m_source.y = reader->getDouble();
            ++m_dxfSourcePointIndex;
        } else {
            m_northDirection.y = reader->getDouble();
        }
        break;
    case 13:
        if (legacy) {
            if (!ensurePoint(m_dxfTargetPointIndex)) return false;
            m_points[m_dxfTargetPointIndex].m_destination.x = reader->getDouble();
        } else {
            if (!ensurePoint(m_dxfSourcePointIndex)) return false;
            m_points[m_dxfSourcePointIndex].m_source.x = reader->getDouble();
        }
        break;
    case 23:
        if (legacy) {
            if (!ensurePoint(m_dxfTargetPointIndex)) return false;
            m_points[m_dxfTargetPointIndex].m_destination.y = reader->getDouble();
            ++m_dxfTargetPointIndex;
        } else {
            if (!ensurePoint(m_dxfSourcePointIndex)) return false;
            m_points[m_dxfSourcePointIndex].m_source.y = reader->getDouble();
            ++m_dxfSourcePointIndex;
        }
        break;
    case 14:
    case 24:
        if (legacyCivil) {
            const std::size_t axis = code == 14 ? 0u : 1u;
            m_legacy.m_civil.m_localReferencePoint[axis] = reader->getDouble();
        } else if (!legacy) {
            const double value = reader->getDouble();
            const std::size_t axis = code == 14 ? 0u : 1u;
            if (!ensurePoint(m_dxfTargetPointIndex)) return false;
            if (axis == 0u)
                m_points[m_dxfTargetPointIndex].m_destination.x = value;
            if (axis == 1u) {
                m_points[m_dxfTargetPointIndex].m_destination.y = value;
                ++m_dxfTargetPointIndex;
            }
        } else {
            return DRW_TableEntry::parseCode(code, reader);
        }
        break;
    case 15:
    case 25:
        if (legacyCivil) {
            const std::size_t axis = code == 15 ? 0u : 1u;
            m_legacy.m_civil.m_gridReferencePoint[axis] = reader->getDouble();
        } else {
            return DRW_TableEntry::parseCode(code, reader);
        }
        break;
    case 16:
    case 26:
        if (legacyCivil) {
            const std::size_t axis = code == 16 ? 0u : 1u;
            m_legacy.m_civil.m_localRotationPoint[axis] = reader->getDouble();
        } else {
            return DRW_TableEntry::parseCode(code, reader);
        }
        break;
    case 17:
    case 27:
        if (legacyCivil) {
            const std::size_t axis = code == 17 ? 0u : 1u;
            m_legacy.m_civil.m_gridRotationPoint[axis] = reader->getDouble();
        } else {
            return DRW_TableEntry::parseCode(code, reader);
        }
        break;
    case 54:
        if (legacyCivil) m_legacy.m_civil.m_rotationAngle = reader->getDouble();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 95:
        if (legacyCivil) m_legacy.m_civil.m_scaleEstimationMethod = reader->getInt32();
        else if (!legacy) m_scaleEstimationMethod = reader->getInt32();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 140:
        if (legacyCivil) m_legacy.m_civil.m_gridAzimuth = reader->getDouble();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 141:
        if (legacyCivil) m_legacy.m_civil.m_ambiguous141Value = reader->getDouble();
        else if (!legacy) m_userSpecifiedScaleFactor = reader->getDouble();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 292:
        if (legacyCivil) m_legacy.m_civil.m_transformLocalToGrid = reader->getBool();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 293:
        if (legacyCivil) m_legacy.m_civil.m_useRotationPoints = reader->getBool();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 294:
        if (legacyCivil) m_legacy.m_civil.m_enableSeaLevelCorrection = reader->getBool();
        else if (!legacy) m_enableSeaLevelCorrection = reader->getBool();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 142:
        if (legacyCivil) m_legacy.m_civil.m_seaLevelElevation = reader->getDouble();
        else if (!legacy) m_seaLevelElevation = reader->getDouble();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 143:
        if (legacyCivil) m_legacy.m_civil.m_coordinateProjectionRadius = reader->getDouble();
        else if (!legacy) m_coordinateProjectionRadius = reader->getDouble();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 301: // coordinate-system definition (chunked; ^J -> newline)
        if (!appendRetainedText(
                DxfRetainedTextField::CoordinateSystemDefinition,
                m_coordinateSystemDefinition, reader->getUtf8String()))
            return false;
        break;
    case 303:
        if (legacy) {
            if (!replaceDxfRetainedStringField(
                    reader,
                    ownerBytes(DxfRetainedTextField::LegacyCoordinateSystemDescription),
                    m_legacy.m_coordinateSystemDescription,
                    reader->getUtf8String()))
                return false;
        } else if (!appendRetainedText(
                       DxfRetainedTextField::CoordinateSystemDefinition,
                       m_coordinateSystemDefinition,
                       reader->getUtf8String())) {
            return false;
        }
        break;
    case 302:
        if (!replaceDxfRetainedStringField(
                reader, ownerBytes(DxfRetainedTextField::GeoRssTag),
                m_geoRssTag, reader->getUtf8String()))
            return false;
        break;
    case 304:
        if (legacy) {
            if (!replaceDxfRetainedStringField(
                    reader,
                    ownerBytes(DxfRetainedTextField::LegacyCoordinateSystemDatum),
                    m_legacy.m_coordinateSystemDatum,
                    reader->getUtf8String()))
                return false;
        } else {
            return DRW_TableEntry::parseCode(code, reader);
        }
        break;
    case 305:
        if (!replaceDxfRetainedStringField(
                reader, ownerBytes(DxfRetainedTextField::ObservationFromTag),
                m_observationFromTag, reader->getUtf8String()))
            return false;
        break;
    case 306:
        if (!replaceDxfRetainedStringField(
                reader, ownerBytes(DxfRetainedTextField::ObservationToTag),
                m_observationToTag, reader->getUtf8String()))
            return false;
        break;
    case 307:
        if (!replaceDxfRetainedStringField(
                reader,
                ownerBytes(DxfRetainedTextField::ObservationCoverageTag),
                m_observationCoverageTag, reader->getUtf8String()))
            return false;
        break;
    case 93:
        if (legacyCivil) {
            m_legacy.m_civil.m_localReferencePointNumber = reader->getInt32();
            break;
        }
        if (legacy)
            return DRW_TableEntry::parseCode(code, reader);
        {
        const int count = reader->getInt32();
        if (!beginMesh(count))
            return false;
        break;
        }
    case 94:
        if (legacyCivil) m_legacy.m_civil.m_gridReferencePointNumber = reader->getInt32();
        else return DRW_TableEntry::parseCode(code, reader);
        break;
    case 96: {
        const int count = reader->getInt32();
        if (count < 0 || count > 100000)
            return false;
        m_faces.clear();
        if (!DRW::reserve(m_faces, count))
            return false;
        m_dxfFaceIndex = 0;
        break;
    }
    case 97:
        if (!ensureFace(m_dxfFaceIndex))
            return false;
        m_faces[m_dxfFaceIndex].m_index1 = reader->getInt32();
        break;
    case 98:
        if (!ensureFace(m_dxfFaceIndex))
            return false;
        m_faces[m_dxfFaceIndex].m_index2 = reader->getInt32();
        break;
    case 99:
        if (!ensureFace(m_dxfFaceIndex))
            return false;
        m_faces[m_dxfFaceIndex].m_index3 = reader->getInt32();
        ++m_dxfFaceIndex;
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

void DRW_GeoData::reset() {
    DRW_TableEntry::reset();
    tType = DRW::GEODATA;
    m_dxfInGeoDataSubclass = false;
    m_dxfInLegacyCivilData = false;
    m_dxfSourcePointIndex = 0;
    m_dxfTargetPointIndex = 0;
    m_dxfFaceIndex = 0;
    m_version = 0;
    m_hostBlockHandle = 0;
    m_coordinatesType = 0;
    m_designPoint = DRW_Coord{0.0, 0.0, 0.0};
    m_referencePoint = DRW_Coord{0.0, 0.0, 0.0};
    m_upDirection = DRW_Coord{0.0, 0.0, 1.0};
    m_northDirection = DRW_Coord{0.0, 1.0, 0.0};
    m_horizontalUnitScale = 1.0;
    m_verticalUnitScale = 1.0;
    m_horizontalUnits = 0;
    m_verticalUnits = 0;
    m_scaleEstimationMethod = 1;
    m_userSpecifiedScaleFactor = 1.0;
    m_enableSeaLevelCorrection = false;
    m_seaLevelElevation = 0.0;
    m_coordinateProjectionRadius = 0.0;
    m_coordinateSystemDefinition.clear();
    m_geoRssTag.clear();
    m_observationFromTag.clear();
    m_observationToTag.clear();
    m_observationCoverageTag.clear();
    m_points.clear();
    m_faces.clear();
    m_civilTail = DRW_GeoCivilTail{};
    m_legacy = DRW_GeoDataLegacy{};
    m_dxfRetainedTextBytes.fill(0u);
}

bool DRW_GeoData::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    reset();
    if (buf == nullptr)
        return fail();
    try {

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };

    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, sBuf, bs))
        return fail();
    DRW_DBG("\n***************************** parsing GEODATA ***************************\n");

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = *sBuf;
    dwgBuffer *bodyBuf = &bodyBuffer;
    dwgBuffer *bodyStringBuf = sBuf != buf ? &bodyStringBuffer
                                           : &bodyBuffer;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();
    const auto readLong = [&](std::int32_t& value) {
        return readBitLongWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readShort = [&](std::int32_t& value) {
        return readBitShortWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readBit = [&](bool& value) {
        return readBitWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readDouble = [&](double& value) {
        return readBitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && std::isfinite(value);
    };
    const auto readPoint = [&](DRW_Coord& value) {
        return read3BitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && finite(value);
    };
    const auto readRawPoint = [&](DRW_Coord& value) {
        return read2RawDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && finite(value);
    };
    const auto readText = [&](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                            bodyEnd, stringEnd, value);
    };

    std::int32_t parsedVersion = 0;
    if (!readLong(parsedVersion) || parsedVersion < 1 || parsedVersion > 3)
        return fail();

    std::uint32_t parsedHostBlockHandle = 0;
    if (version <= DRW::AC1018) {
        dwgHandle hostBlockHandle;
        if (!readHandleWithinBody(bodyBuf, version, bodyEnd, handle, false,
                                  hostBlockHandle))
            return fail();
        parsedHostBlockHandle = hostBlockHandle.ref;
    }

    std::int32_t parsedCoordinatesType = 0;
    if (parsedVersion >= 2 && !readShort(parsedCoordinatesType))
        return fail();
    DRW_Coord parsedDesignPoint{0.0, 0.0, 0.0};
    DRW_Coord parsedReferencePoint{0.0, 0.0, 0.0};
    DRW_Coord parsedUpDirection{0.0, 0.0, 1.0};
    DRW_Coord parsedNorthDirection{0.0, 1.0, 0.0};
    double parsedHorizontalUnitScale = 1.0;
    double parsedVerticalUnitScale = 1.0;
    std::int32_t parsedHorizontalUnits = 0;
    std::int32_t parsedVerticalUnits = 0;
    std::int32_t parsedScaleEstimationMethod = 0;
    double parsedUserSpecifiedScaleFactor = 1.0;
    bool parsedEnableSeaLevelCorrection = false;
    double parsedSeaLevelElevation = 0.0;
    double parsedCoordinateProjectionRadius = 0.0;
    UTF8STRING parsedCoordinateSystemDefinition;
    UTF8STRING parsedGeoRssTag;

    if (parsedVersion == 1) {
        DRW_Coord ignoredPoint;
        double angleValue = 0.0;
        UTF8STRING ignoredText;
        if (!readPoint(parsedReferencePoint)
            || !readLong(parsedHorizontalUnits)
            || !readPoint(parsedDesignPoint)
            || !readPoint(ignoredPoint)
            || !readPoint(parsedUpDirection)
            || !readDouble(angleValue)
            || !readPoint(ignoredPoint)
            || !readText(parsedCoordinateSystemDefinition)
            || !readText(parsedGeoRssTag)
            || !readDouble(parsedHorizontalUnitScale)
            || !readText(ignoredText) || !readText(ignoredText))
            return fail();
        parsedVerticalUnits = parsedHorizontalUnits;
        const double angle = M_PI / 2.0 - angleValue;
        parsedNorthDirection = DRW_Coord(std::cos(angle), std::sin(angle), 0.0);
        parsedVerticalUnitScale = parsedHorizontalUnitScale;
    } else {
        if (!readPoint(parsedDesignPoint) || !readPoint(parsedReferencePoint)
            || !readDouble(parsedHorizontalUnitScale)
            || !readLong(parsedHorizontalUnits)
            || !readDouble(parsedVerticalUnitScale)
            || !readLong(parsedVerticalUnits) || !readPoint(parsedUpDirection)
            || !readRawPoint(parsedNorthDirection)
            || !readLong(parsedScaleEstimationMethod)
            || !readDouble(parsedUserSpecifiedScaleFactor)
            || !readBit(parsedEnableSeaLevelCorrection)
            || !readDouble(parsedSeaLevelElevation)
            || !readDouble(parsedCoordinateProjectionRadius)
            || !readText(parsedCoordinateSystemDefinition)
            || !readText(parsedGeoRssTag))
            return fail();
    }

    UTF8STRING parsedObservationFromTag;
    UTF8STRING parsedObservationToTag;
    UTF8STRING parsedObservationCoverageTag;
    if (!readText(parsedObservationFromTag)
        || !readText(parsedObservationToTag)
        || !readText(parsedObservationCoverageTag))
        return fail();

    std::int32_t pointCount = 0;
    if (!readLong(pointCount) || pointCount < 0
        || pointCount > kMaxMeshItems
        || !countFitsObjectBody(bodyBuf, version, bodyEnd, pointCount, 256))
        return fail();
    std::vector<DRW_GeoMeshPoint> parsedPoints;
    if (!DRW::reserve(parsedPoints, pointCount))
        return fail();
    for (std::int32_t i = 0; i < pointCount; ++i) {
        DRW_GeoMeshPoint point;
        if (!read2RawDoubleWithinBody(bodyBuf, version, bodyEnd,
                                      point.m_source)
            || !read2RawDoubleWithinBody(bodyBuf, version, bodyEnd,
                                         point.m_destination)
            || !finite(point.m_source) || !finite(point.m_destination))
            return fail();
        parsedPoints.push_back(point);
    }

    std::int32_t faceCount = 0;
    if (!readLong(faceCount) || faceCount < 0 || faceCount > kMaxMeshItems
        || !countFitsObjectBody(bodyBuf, version, bodyEnd, faceCount, 6))
        return fail();
    std::vector<DRW_GeoMeshFace> parsedFaces;
    if (!DRW::reserve(parsedFaces, faceCount))
        return fail();
    for (std::int32_t i = 0; i < faceCount; ++i) {
        DRW_GeoMeshFace face;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, face.m_index1)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      face.m_index2)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      face.m_index3))
            return fail();
        parsedFaces.push_back(face);
    }

    // ODA §20.4.78 gates this fixed-length block on the target DWG release,
    // not the GEODATA object version.  The leading bit is data, not a tail
    // presence discriminator; consume every field whenever the target gate
    // says the block exists, even when that bit is false.
    DRW_GeoCivilTail parsedCivilTail;
    // AC1024 producers disagree on the target-release rule in §20.4.78.
    // A source-bound AutoCAD 2010 v2 frame ends exactly after its mesh, while
    // §20.4.78 and the generated present-tail control also admit a tail at
    // this target release. Admit the observed no-tail v2 variant only when
    // the physical object-body boundary proves there are no trailing bits;
    // keep decoding a present tail normally and do not generalize this to
    // v1 or later releases.
    const bool ac1024V2BodyEndsAfterMesh =
        version == DRW::AC1024 && parsedVersion == 2
        && currentObjectDwgBit(bodyBuf) == bodyEnd;
    if (hasGeoDataCivilTail(version) && !ac1024V2BodyEndsAfterMesh) {
        parsedCivilTail.m_present = true;
        if (!readBit(parsedCivilTail.m_hasCivilData)
            || !readBit(parsedCivilTail.m_reservedFlag1))
            return fail();
        for (double& value : parsedCivilTail.m_referenceCoordinates) {
            if (!readRawDoubleWithinBody(bodyBuf, version, bodyEnd, value)
                || !std::isfinite(value))
                return fail();
        }
        for (std::int32_t& value : parsedCivilTail.m_reservedLongs) {
            if (!readLong(value))
                return fail();
        }
        for (double& value : parsedCivilTail.m_reservedCoordinates) {
            if (!readRawDoubleWithinBody(bodyBuf, version, bodyEnd, value)
                || !std::isfinite(value))
                return fail();
        }
        if (!readBit(parsedCivilTail.m_reservedFlag2)
            || !readDouble(parsedCivilTail.m_northDirectionDegrees)
            || !readDouble(parsedCivilTail.m_northDirectionRadians)
            || !readLong(parsedCivilTail.m_scaleEstimationMethod)
            || !readDouble(parsedCivilTail.m_userSpecifiedScaleFactor)
            || !readBit(parsedCivilTail.m_enableSeaLevelCorrection)
            || !readDouble(parsedCivilTail.m_seaLevelElevation)
            || !readDouble(parsedCivilTail.m_coordinateProjectionRadius))
            return fail();
    }

    const std::uint64_t bodyBitOffset = currentObjectDwgBit(bodyBuf);
    if (!bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    if (!finite(parsedDesignPoint) || !finite(parsedReferencePoint)
        || !finite(parsedUpDirection) || !finite(parsedNorthDirection)
        || !std::isfinite(parsedHorizontalUnitScale)
        || !std::isfinite(parsedVerticalUnitScale)
        || !std::isfinite(parsedUserSpecifiedScaleFactor)
        || !std::isfinite(parsedSeaLevelElevation)
        || !std::isfinite(parsedCoordinateProjectionRadius))
        return fail();

    *buf = *bodyBuf;
    if (sBuf != buf)
        *sBuf = *bodyStringBuf;

    // For R2007+, the deferred handle stream starts with the common
    // owner/reactor/xDictionary prefix and ends with FIELD_HANDLE(host_block).
    // For AC1015/AC1018 hBuf is the inline cursor, already positioned after
    // the body above, where the host handle was consumed before the body.
    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *hBuf, handleEndBit))
        return fail();
    if (version > DRW::AC1018)
        seekObjectHandleStream(version, hBuf, objSize);
    if (!hBuf->isGood())
        return fail();
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();
    if (version > DRW::AC1018)
        parsedHostBlockHandle = readObjectHandleRef(hBuf, handleEndBit);
    if (!buf->isGood() || !sBuf->isGood() || !hBuf->isGood())
        return fail();

    m_version = parsedVersion;
    m_hostBlockHandle = parsedHostBlockHandle;
    m_coordinatesType = parsedCoordinatesType;
    m_designPoint = parsedDesignPoint;
    m_referencePoint = parsedReferencePoint;
    m_upDirection = parsedUpDirection;
    m_northDirection = parsedNorthDirection;
    m_horizontalUnitScale = parsedHorizontalUnitScale;
    m_verticalUnitScale = parsedVerticalUnitScale;
    m_horizontalUnits = parsedHorizontalUnits;
    m_verticalUnits = parsedVerticalUnits;
    m_scaleEstimationMethod = parsedScaleEstimationMethod;
    m_userSpecifiedScaleFactor = parsedUserSpecifiedScaleFactor;
    m_enableSeaLevelCorrection = parsedEnableSeaLevelCorrection;
    m_seaLevelElevation = parsedSeaLevelElevation;
    m_coordinateProjectionRadius = parsedCoordinateProjectionRadius;
    m_coordinateSystemDefinition = std::move(parsedCoordinateSystemDefinition);
    m_geoRssTag = std::move(parsedGeoRssTag);
    m_observationFromTag = parsedObservationFromTag;
    m_observationToTag = parsedObservationToTag;
    m_observationCoverageTag = parsedObservationCoverageTag;
    m_points = std::move(parsedPoints);
    m_faces = std::move(parsedFaces);
    m_civilTail = parsedCivilTail;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;

    DRW_DBG("GEODATA version: "); DRW_DBG(m_version);
    DRW_DBG(" points: "); DRW_DBG(static_cast<int>(m_points.size()));
    DRW_DBG(" faces: "); DRW_DBG(static_cast<int>(m_faces.size())); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_TableGeometry::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr || version < DRW::AC1021)
        return fail();
    try {
    reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, sBuf, bs))
        return fail();
    DRW_DBG("\n***************************** parsing TABLEGEOMETRY *********************\n");

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto finiteGeometry = [&finite](const DRW_TableGeometryContent& content) {
        return finite(content.m_topLeft) && finite(content.m_center)
            && std::isfinite(content.m_contentWidth)
            && std::isfinite(content.m_contentHeight)
            && std::isfinite(content.m_width)
            && std::isfinite(content.m_height);
    };

    dwgBuffer bodyBuff = *buf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuff : buf;
    dwgBuffer bodyStringBuff = *sBuf;
    dwgBuffer *bodySBuf = version > DRW::AC1018 ? &bodyStringBuff : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuff, objSize, bodyEnd, stringEnd))
        return fail();
    std::int32_t rowCount = 0;
    std::int32_t columnCount = 0;
    std::int32_t cellCount = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, rowCount)
        || !countFitsObjectBody(bodyBuf, version, bodyEnd, rowCount, 2)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd, columnCount)
        || !countFitsObjectBody(bodyBuf, version, bodyEnd, columnCount, 2)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd, cellCount)
        || !countFitsObjectBody(bodyBuf, version, bodyEnd, cellCount, 8)
        || !bodyBuf->isGood()
        || rowCount > kMaxRows || columnCount > kMaxColumns
        || cellCount > kMaxCells)
        return fail();

    const long long expectedCells = static_cast<long long>(rowCount)
        * static_cast<long long>(columnCount);
    if (expectedCells > kMaxCells || expectedCells != cellCount)
        return fail();

    std::vector<DRW_TableGeometryCell> cells;
    if (!DRW::reserve(cells, cellCount))
        return fail();
    std::uint64_t totalContentCount = 0;
    for (std::int32_t i = 0; i < cellCount; ++i) {
        DRW_TableGeometryCell cell;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, cell.m_flags)
            || !readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                        cell.m_widthWithGap)
            || !readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                        cell.m_heightWithGap)
            || !std::isfinite(cell.m_widthWithGap)
            || !std::isfinite(cell.m_heightWithGap))
            return fail();

        std::int32_t contentCount = 0;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, contentCount)
            // Seven compressed doubles are each at least
            // two bits; full values are still checked by the readers below.
            || !countFitsObjectBody(bodyBuf, version, bodyEnd, contentCount, 14)
            || !bodyBuf->isGood()
            || contentCount < 0 || contentCount > kMaxContentGeometry
            || static_cast<std::uint64_t>(contentCount)
                > static_cast<std::uint64_t>(kMaxContentGeometry) - totalContentCount)
            return fail();
        totalContentCount += static_cast<std::uint64_t>(contentCount);
        if (!DRW::reserve(cell.m_contents, contentCount))
            return fail();
        for (std::int32_t j = 0; j < contentCount; ++j) {
            DRW_TableGeometryContent content;
            if (!read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                          content.m_topLeft)
                || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                              content.m_center)
                || !readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                            content.m_contentWidth)
                || !readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                            content.m_contentHeight)
                || !readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                            content.m_width)
                || !readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                            content.m_height)
                || !readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                            content.m_dwgUnknownValue)
                || !std::isfinite(content.m_dwgUnknownValue)
                || !bodyBuf->isGood() || !finiteGeometry(content))
                return fail();
            content.m_hasDwgUnknownValue = true;
            if (content.m_dwgUnknownValue
                    >= static_cast<double>(std::numeric_limits<std::int32_t>::min())
                && content.m_dwgUnknownValue
                    <= static_cast<double>(std::numeric_limits<std::int32_t>::max())
                && std::trunc(content.m_dwgUnknownValue)
                    == content.m_dwgUnknownValue)
                content.m_unknown = static_cast<std::int32_t>(
                    content.m_dwgUnknownValue);
            cell.m_contents.push_back(content);
        }
        if (!bodyBuf->isGood())
            return fail();
        cells.push_back(std::move(cell));
    }

    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &hBuff, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                 &parsedParentHandle, &parsedReactors,
                                 &parsedXDictHandle, handleEndBit))
        return fail();

    for (DRW_TableGeometryCell& cell : cells) {
        // ODA 20.4.103 defines a soft pointer. ODA 2.13 also permits
        // relative soft pointers, resolved against the containing object.
        dwgHandle rawHandle;
        dwgHandle resolvedHandle;
        if (!readBoundedObjectId(hBuff, handleEndBit, handle,
                                 rawHandle, resolvedHandle))
            return fail();
        const bool relative = rawHandle.code == 0x06 || rawHandle.code == 0x08
            || rawHandle.code == 0x0A || rawHandle.code == 0x0C;
        if ((rawHandle.code != DRW::DwgSoftPointer && !relative)
            || ((rawHandle.code == 0x06 || rawHandle.code == 0x08)
                && rawHandle.size != 0)
            || resolvedHandle.ref64 > std::numeric_limits<std::uint32_t>::max())
            return fail();
        cell.m_unknownHandle = resolvedHandle.ref;
    }

    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!bodyBuf->isGood() || !bodySBuf->isGood() || !hBuff.isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd))
        return fail();

    m_rowCount = rowCount;
    m_columnCount = columnCount;
    m_cellCount = cellCount;
    m_cells = std::move(cells);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    DRW_DBG("TABLEGEOMETRY cells: "); DRW_DBG(static_cast<int>(m_cells.size())); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

// ODA §20.4.103: cell soft pointers are in the handle stream, in row
// major order. The containing writer must qualify the referenced graph.
bool DRW_TableGeometry::encodeDwg(
    DRW::Version version, dwgBufferW *buf, dwgBufferW * /*strBuf*/,
    dwgBufferW *handleBuf) const {
    if (buf == nullptr || version < DRW::AC1021 || version > DRW::AC1032
        || m_rowCount < 0 || m_rowCount > kMaxRows
        || m_columnCount < 0 || m_columnCount > kMaxColumns
        || m_cellCount < 0 || m_cellCount > kMaxCells
        || static_cast<std::int64_t>(m_rowCount) * m_columnCount != m_cellCount
        || m_cells.size() != static_cast<std::size_t>(m_cellCount)
        || !dwgSafety::validReactorCount(reactorCount())
        || reactorHandles.size() != static_cast<std::size_t>(reactorCount())
        || extensionDictionaryFlag() > 1 || hasDataStorageBinaryData()
        || (extensionDictionaryFlag() == 1 && xDictHandle != 0u))
        return false;

    const auto finitePoint = [](const DRW_Coord& p) {
        return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    };
    std::size_t contents = 0u;
    for (const DRW_TableGeometryCell& cell : m_cells) {
        if (!std::isfinite(cell.m_widthWithGap)
            || !std::isfinite(cell.m_heightWithGap)
            || cell.m_contents.size() > static_cast<std::size_t>(kMaxContentGeometry) - contents)
            return false;
        contents += cell.m_contents.size();
        for (const DRW_TableGeometryContent& c : cell.m_contents) {
            if (!finitePoint(c.m_topLeft) || !finitePoint(c.m_center)
                || !std::isfinite(c.m_contentWidth) || !std::isfinite(c.m_contentHeight)
                || !std::isfinite(c.m_width) || !std::isfinite(c.m_height))
                return false;
            if (c.m_hasDwgUnknownValue) {
                const double value = c.m_dwgUnknownValue;
                if (!std::isfinite(value))
                    return false;
                const bool fits = value >= (std::numeric_limits<std::int32_t>::min)()
                    && value <= (std::numeric_limits<std::int32_t>::max)()
                    && std::trunc(value) == value;
                if (c.m_unknown != (fits ? static_cast<std::int32_t>(value) : 0))
                    return false;
            }
        }
    }

    try {
        dwgBufferW body = *buf;
        const bool separate = handleBuf != nullptr && handleBuf != buf;
        dwgBufferW handles;
        if (separate)
            handles = *handleBuf;
        dwgBufferW* hb = separate ? &handles : &body;
        body.putBitLong(m_rowCount);
        body.putBitLong(m_columnCount);
        body.putBitLong(m_cellCount);
        for (const DRW_TableGeometryCell& cell : m_cells) {
            body.putBitLong(cell.m_flags);
            body.putBitDouble(cell.m_widthWithGap);
            body.putBitDouble(cell.m_heightWithGap);
            body.putBitLong(static_cast<std::int32_t>(cell.m_contents.size()));
            for (const DRW_TableGeometryContent& c : cell.m_contents) {
                body.put3BitDouble(c.m_topLeft);
                body.put3BitDouble(c.m_center);
                body.putBitDouble(c.m_contentWidth);
                body.putBitDouble(c.m_contentHeight);
                body.putBitDouble(c.m_width);
                body.putBitDouble(c.m_height);
                body.putBitDouble(c.m_hasDwgUnknownValue
                    ? c.m_dwgUnknownValue : static_cast<double>(c.m_unknown));
            }
        }
        drw_detail::putCommonObjectHandlePrefix(
            hb, parentHandle, reactorCount(), extensionDictionaryFlag(),
            &reactorHandles, xDictHandle);
        for (const DRW_TableGeometryCell& cell : m_cells) {
            // The typed null still carries the soft-pointer role expected by
            // the TABLEGEOMETRY record.
            dwgHandle ref = makeRefW(cell.m_unknownHandle, DRW::DwgSoftPointer);
            ref.code = DRW::DwgSoftPointer;
            hb->putHandle(ref);
        }
        if (!body.isGood() || !hb->isGood())
            return false;
        buf->swap(body);
        if (separate)
            handleBuf->swap(handles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_DimensionAssociation::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {

    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018)
        sBuf = &sBuff;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing DIMASSOC **************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuff = *buf;
    dwgBuffer *bodyBuf = &bodyBuff;
    dwgBuffer bodyStringBuff = sBuff;
    dwgBuffer *bodySBuf = version > DRW::AC1018
        ? &bodyStringBuff : bodyBuf;
    std::uint32_t bodyEnd = objSize;
    std::uint32_t stringEnd = objSize;
    std::uint64_t stringStartBit = 0;
    std::uint64_t stringEndBit = 0;
    if (version > DRW::AC1018) {
        if (!bodyStringBuff.getR2007StringStreamBounds(
                objSize, stringStartBit, stringEndBit)
            || stringStartBit > objSize || stringEndBit > objSize
            || stringEndBit < stringStartBit
            || stringStartBit > std::numeric_limits<std::uint32_t>::max()
            || stringEndBit > std::numeric_limits<std::uint32_t>::max()
            || currentObjectDwgBit(&bodyStringBuff) != stringStartBit)
            return fail();
        bodyEnd = static_cast<std::uint32_t>(stringStartBit);
        stringEnd = static_cast<std::uint32_t>(stringEndBit);
    }
    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuff.isGood()
        || !readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();

    const std::uint32_t parsedDimensionHandle =
        readObjectHandleRef(&hBuff, handleEndBit);
    if (!hBuff.isGood())
        return fail();

    auto readText = [&](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodySBuf, version,
                                            bodyEnd, stringEnd, value);
    };

    std::int32_t associativityValue = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, associativityValue)
        || associativityValue < 0
        || (static_cast<std::uint32_t>(associativityValue) & ~0x0Fu) != 0)
        return fail();
    const std::uint32_t associativityFlags =
        static_cast<std::uint32_t>(associativityValue);
    bool parsedIsTransSpace = false;
    std::uint8_t parsedRotatedDimensionType = 0;
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedIsTransSpace)
        || !readRawCharWithinBody(bodyBuf, version, bodyEnd,
                                  parsedRotatedDimensionType))
        return fail();

    bool hasUnrepresentableDetail = false;
    auto readOsnapRef = [&](DRW_DimensionAssociationOsnapRef& ref) {
        if (!readText(ref.m_className)
            || !readRawCharWithinBody(bodyBuf, version, bodyEnd,
                                      ref.m_objectOsnapType)
            || ref.m_objectOsnapType > 13)
            return false;
        ref.m_hasObjectOsnapType = true;
        if (ref.m_className != "AcDbOsnapPointRef")
            hasUnrepresentableDetail = true;
        std::int32_t xrefCount = 0;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, xrefCount)
            || !isValidAssocCount(xrefCount))
            return false;
        ref.m_objectHandles.reserve(static_cast<std::size_t>(xrefCount));
        for (std::int32_t i = 0; i < xrefCount; ++i) {
            const std::uint32_t objectHandle =
                readObjectHandleRef(&hBuff, handleEndBit);
            if (!hBuff.isGood())
                return false;
            ref.m_objectHandles.push_back(objectHandle);
            if (i == 0)
                ref.m_objectHandle = objectHandle;
        }
        if (ref.m_objectOsnapType != 0) {
            std::int32_t mainSubentType = 0;
            std::int32_t mainGsmarker = 0;
            std::int32_t xrefPathCount = 0;
            if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                       mainSubentType)
                || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                          mainGsmarker)
                || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                          xrefPathCount)
                || !isValidAssocCount(xrefPathCount))
                return false;
            ref.m_hasSubentType = true;
            ref.m_subentType = mainSubentType;
            ref.m_hasGsMarker = true;
            ref.m_gsMarker = mainGsmarker;
            if (mainSubentType < std::numeric_limits<std::int16_t>::min()
                || mainSubentType > std::numeric_limits<std::int16_t>::max())
                hasUnrepresentableDetail = true;
            if (xrefPathCount > 1)
                hasUnrepresentableDetail = true;
            for (std::int32_t i = 0; i < xrefPathCount; ++i) {
                UTF8STRING path;
                if (!readText(path))
                    return false;
                if (i == 0) {
                    ref.m_hasXrefObjectHandleString = true;
                    ref.m_xrefObjectHandleString = std::move(path);
                }
            }
        }
        double osnapDistance = 0.0;
        DRW_Coord osnapPoint;
        if (!readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                     osnapDistance)
            || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                         osnapPoint))
            return false;
        if (!std::isfinite(osnapDistance)
            || !std::isfinite(osnapPoint.x)
            || !std::isfinite(osnapPoint.y)
            || !std::isfinite(osnapPoint.z)) {
            return false;
        }
        ref.m_hasNearParameter = true;
        ref.m_nearParameter = osnapDistance;
        ref.m_hasOsnapPoint = true;
        ref.m_osnapPoint = osnapPoint;
        if (ref.m_objectOsnapType == 6 || ref.m_objectOsnapType == 11) {
            std::int32_t intersectionCount = 0;
            if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                       intersectionCount)
                || !isValidAssocCount(intersectionCount))
                return false;
            for (std::int32_t i = 0; i < intersectionCount; ++i) {
                const std::uint32_t objectHandle =
                    readObjectHandleRef(&hBuff, handleEndBit);
                if (!hBuff.isGood())
                    return false;
                if (i == 0) {
                    ref.m_hasIntersectionObjectHandle = true;
                    ref.m_intersectionObjectHandle = objectHandle;
                }
            }
            std::int32_t intersectionSubentType = 0;
            std::int32_t intersectionGsmarker = 0;
            std::int32_t intersectionPathCount = 0;
            if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                       intersectionSubentType)
                || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                          intersectionGsmarker)
                || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                          intersectionPathCount)
                || !isValidAssocCount(intersectionPathCount))
                return false;
            ref.m_hasIntersectionSubentType = true;
            ref.m_intersectionSubentType = intersectionSubentType;
            ref.m_hasIntersectionGsMarker = true;
            ref.m_intersectionGsMarker = intersectionGsmarker;
            if (intersectionSubentType
                    < std::numeric_limits<std::int16_t>::min()
                || intersectionSubentType
                    > std::numeric_limits<std::int16_t>::max())
                hasUnrepresentableDetail = true;
            if (intersectionCount != 1
                || ref.m_intersectionObjectHandle == 0
                || ref.m_objectHandle == 0
                || intersectionPathCount > 1)
                hasUnrepresentableDetail = true;
            for (std::int32_t i = 0; i < intersectionPathCount; ++i) {
                UTF8STRING path;
                if (!readText(path))
                    return false;
                if (i == 0) {
                    ref.m_hasIntersectionXrefObjectHandleString = true;
                    ref.m_intersectionXrefObjectHandleString =
                        std::move(path);
                }
            }
        }
        bool hasLastPointRef = false;
        if (!readBitWithinBody(bodyBuf, version, bodyEnd, hasLastPointRef))
            return false;
        ref.m_hasLastPointRef = true;
        ref.m_lastPointRef = hasLastPointRef ? 1 : 0;
        return bodyBuf->isGood() && bodySBuf->isGood();
    };

    std::vector<DRW_DimensionAssociationOsnapRef> osnapRefs;
    osnapRefs.reserve(4);
    for (std::uint32_t flag = 1; flag <= 8; flag <<= 1) {
        if ((associativityFlags & flag) != 0) {
            DRW_DimensionAssociationOsnapRef ref;
            if (!readOsnapRef(ref)) {
                return fail();
            }
            osnapRefs.push_back(std::move(ref));
        }
    }

    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!bodyBuf->isGood() || !bodySBuf->isGood() || !hBuff.isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd))
        return fail();

    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    m_dimensionHandle = parsedDimensionHandle;
    m_associativityFlags = associativityFlags;
    m_isTransSpace = parsedIsTransSpace;
    m_rotatedDimensionType = parsedRotatedDimensionType;
    m_osnapRefs = std::move(osnapRefs);
    m_hasUnrepresentableDetail = hasUnrepresentableDetail;

    DRW_DBG("DIMASSOC dimension handle: "); DRW_DBG(m_dimensionHandle);
    DRW_DBG(" refs: "); DRW_DBG(static_cast<int>(m_osnapRefs.size())); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_EvaluationGraph::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto clearState = [this]() {
        DRW_TableEntry::reset();
        tType = DRW::EVALUATIONGRAPH;
        m_value96 = 0;
        m_value97 = 0;
        m_nodes.clear();
        m_edges.clear();
    };
    const auto fail = [buf, &clearState]() {
        if (buf != nullptr)
            buf->invalidate();
        clearState();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {
    clearState();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018)
        sBuf = &sBuff;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing ACAD_EVALUATION_GRAPH *************\n");
    if (!ret)
        return fail();

    // Body layout (value96/97, nodes, edges) is identical at every version
    // (matches dwgTs parseEvaluationGraph + LibreDWG DWG_OBJECT(EVALUATION_GRAPH)),
    // and the body holds no strings, so sBuf is unused here. Read the whole body
    // from buf, then validate the handle stream from a fork. Re-anchor the
    // handle cursor at objSize for every version carrying that boundary, as
    // dwgTs readObjectHandleData does for AC1015 and later.
    dwgBuffer bodyBuff = *buf;
    dwgBuffer *bodyBuf = &bodyBuff;
    dwgBuffer bodyStringBuff = *sBuf;
    dwgBuffer *bodySBuf = &bodyStringBuff;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuff, objSize, bodyEnd, stringEnd))
        return fail();
    std::int32_t value96 = 0;
    std::int32_t value97 = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, value96)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd, value97))
        return fail();

    std::int32_t nodeCount = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, nodeCount)
        || !isValidAssocCount(nodeCount,
                              static_cast<std::int32_t>(kMaxEntries))
        || !countFitsObjectBody(bodyBuf, version, bodyEnd, nodeCount, 14))
        return fail();
    std::vector<DRW_EvaluationGraphNode> nodes;
    if (!DRW::reserve(nodes, nodeCount))
        return fail();
    for (std::int32_t i = 0; i < nodeCount; ++i) {
        DRW_EvaluationGraphNode node;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, node.m_index)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      node.m_flags)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      node.m_nextNodeIndex)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd, node.m_data1)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd, node.m_data2)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd, node.m_data3)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd, node.m_data4))
            return fail();
        nodes.push_back(node);
    }

    std::int32_t edgeCount = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, edgeCount)
        || !isValidAssocCount(edgeCount,
                              static_cast<std::int32_t>(kMaxEntries))
        || !countFitsObjectBody(bodyBuf, version, bodyEnd, edgeCount, 20))
        return fail();
    std::vector<DRW_EvaluationGraphEdge> edges;
    if (!DRW::reserve(edges, edgeCount))
        return fail();
    for (std::int32_t i = 0; i < edgeCount; ++i) {
        DRW_EvaluationGraphEdge edge;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, edge.m_value92)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      edge.m_value93)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      edge.m_value94)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      edge.m_value91a)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      edge.m_value91b)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      edge.m_value92a)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      edge.m_value92b)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      edge.m_value92c)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      edge.m_value92d)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      edge.m_value92e))
            return fail();
        edges.push_back(edge);
    }

    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuff.isGood()
        || !readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();
    for (auto &node : nodes) {
        node.m_expressionHandle = readObjectHandleRef(&hBuff, handleEndBit);
        if (!hBuff.isGood())
            return fail();
    }

    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!bodyBuf->isGood() || !bodySBuf->isGood() || !hBuff.isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd))
        return fail();

    m_value96 = value96;
    m_value97 = value97;
    m_nodes = std::move(nodes);
    m_edges = std::move(edges);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;

    DRW_DBG("EVALUATION_GRAPH nodes: "); DRW_DBG(static_cast<int>(m_nodes.size()));
    DRW_DBG(" edges: "); DRW_DBG(static_cast<int>(m_edges.size())); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_BlockRepresentationData::parseDwg(DRW::Version version,
                                             dwgBuffer *buf,
                                             std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {
    reset();

    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, sBuf, bs))
        return fail();

    dwgBuffer bodyBuff = *buf;
    dwgBuffer *bodyBuf = &bodyBuff;
    std::uint32_t bodyEnd = objSize;
    if (version > DRW::AC1018
        && !objectBodyDataEnd(version, sBuf, objSize, bodyEnd))
        return fail();

    // libreDWG/dwgTs: value70 is followed by the common object handle stream
    // and one hard-pointer block reference. The raw object carrier remains the
    // authoritative replay representation for versions not edited here.
    std::int32_t parsedFlag = 0;
    if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedFlag))
        return fail();
    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    if (version <= DRW::AC1018 && objSize == 0)
        hBuff = bodyBuff;
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuff.isGood()
        || !readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();
    const std::uint32_t blockHandle = readObjectHandleRef(&hBuff, handleEndBit);
    if (!hBuff.isGood())
        return fail();
    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!bodyBuf->isGood() || !sBuf->isGood() || !hBuff.isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd))
        return fail();
    const bool bodyPaddingComplete =
        consumeZeroPaddingWithinBounds(bodyBuf, bodyEnd, 7u);
    const std::uint64_t bodyEndOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();

    m_flag = static_cast<std::uint16_t>(parsedFlag);
    m_blockHandle = blockHandle;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    DRW_DBG("BLOCKREPRESENTATIONDATA body: flag=");
    DRW_DBG(parsedFlag);
    DRW_DBG(" cursor=");
    DRW_DBG(static_cast<unsigned long long>(bodyEndOffset));
    DRW_DBG(" end=");
    DRW_DBG(static_cast<unsigned long long>(bodyEnd));
    DRW_DBG(" block=");
    DRW_DBG(blockHandle);
    DRW_DBG("\n");
    m_bodyFullyDecoded = parsedFlag >= 0
        && parsedFlag <= std::numeric_limits<std::uint16_t>::max()
        && bodyPaddingComplete && bodyEndOffset == bodyEnd
        && blockHandle != 0 && blockHandle != DRW::NoHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_BlockRepresentationData::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    if (reader == nullptr)
        return false;
    if (code == 100) {
        if (reader->getStringView() == "AcDbBlockRepresentationData") {
            if (m_dxfSubclassSeen)
                m_dxfBodyComplete = false;
            m_dxfSubclassSeen = true;
            m_dxfInBody = true;
        } else if (m_dxfInBody) {
            // The admitted record body has one subclass and only the fields
            // below. Preserve later class data through the raw DXF companion,
            // but do not claim the typed projection is complete.
            m_dxfBodyComplete = false;
            m_dxfInBody = false;
        }
        return true;
    }
    if (!m_dxfInBody)
        return DRW_TableEntry::parseCode(code, reader);

    switch (code) {
    case 70: {
        const std::int32_t flag = reader->getInt32();
        if (m_dxfFlagSeen || flag < 0
            || flag > std::numeric_limits<std::uint16_t>::max()) {
            m_dxfBodyComplete = false;
            return true;
        }
        m_flag = static_cast<std::uint16_t>(flag);
        m_dxfFlagSeen = true;
        return true;
    }
    case 340:
        if (m_dxfBlockSeen || !reader->isValidHandleString()) {
            (void)reader->getHandleString();
            m_dxfBodyComplete = false;
            return true;
        }
        m_blockHandle = reader->getHandleString();
        m_dxfBlockSeen = true;
        return true;
    default:
        if (code != 102 && (code < 1000 || code > 1071))
            m_dxfBodyComplete = false;
        return DRW_TableEntry::parseCode(code, reader);
    }
}

bool DRW_BlockRepresentationData::finalizeDxf() noexcept {
    m_bodyFullyDecoded = m_dxfInBody && m_dxfSubclassSeen
        && m_dxfFlagSeen && m_dxfBlockSeen && m_dxfBodyComplete
        && m_blockHandle != 0u && m_blockHandle != DRW::NoHandle;
    return m_bodyFullyDecoded;
}

bool DRW_BlockRepresentationData::encodeDwg(
    DRW::Version version, dwgBufferW *buf, dwgBufferW *strBuf,
    dwgBufferW *handleBuf) const {
    if (buf == nullptr || version < DRW::AC1015
        || !dwgSafety::validReactorCount(reactorCount())
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1
        || hasDataStorageBinaryData())
        return false;

    (void)strBuf;
    dwgBufferW stagedBody;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *buf;
        const bool separateHandles = handleBuf != nullptr && handleBuf != buf
            && version > DRW::AC1014;
        if (separateHandles)
            stagedHandles = *handleBuf;
        dwgBufferW *hb = separateHandles ? &stagedHandles : &stagedBody;
        stagedBody.putBitShort(m_flag);
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), reactorCount(),
            extensionDictionaryFlag(), &reactorHandles, xDictHandle);
        // dwg2.spec: block is a hard-owner reference (code 3, DXF 340).
        hb->putHandle(makeRefW(m_blockHandle, DRW::DwgHardOwnership));
        if (!stagedBody.isGood() || !hb->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateHandles)
            handleBuf->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_AcDbPlaceholder::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {
    reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing ACDBPLACEHOLDER *******************\n");
    if (!ret)
        return fail();

    if (!objectBodyFitsSize(currentObjectDwgBit(buf), objSize))
        return fail();

    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuff.isGood()
        || !readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();
    if (!sBuf->isGood() || !hBuff.isGood())
        return fail();

    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_AcDbPlaceholder::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                    dwgBufferW *handleBuf) const {
    return encodeDwgForWriter(version, buf, handleBuf, false);
}

bool DRW_AcDbPlaceholder::encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                             dwgBufferW *handleBuf,
                                             bool typedLegacyNull) const {
    if (buf == nullptr || !dwgSafety::validReactorCount(reactorCount())
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;

    try {
        dwgBufferW *const callerBody = buf;
        dwgBufferW *const callerHandleDest =
            (handleBuf != nullptr && version > DRW::AC1014)
                ? handleBuf : callerBody;
        const bool separateHandles = callerHandleDest != callerBody;
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        dwgBufferW *hb = separateHandles ? &stagedHandles : buf;
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), reactorCount(),
            extensionDictionaryFlag(), &reactorHandles, xDictHandle,
            DRW::DwgSoftPointer, false,
            version == DRW::AC1015 && typedLegacyNull);
        if (!buf->isGood() || !hb->isGood())
            return false;
        callerBody->swap(stagedBody);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}
