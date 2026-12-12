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
constexpr std::int32_t kMaxSplineItems = 1000000;
}

namespace {
struct DwgMPolygonFillColor {
    std::uint8_t method{0};
    std::uint16_t colorIndex{0};
    std::int32_t rgb24{-1};
    std::uint8_t flags{0};
    bool preserveFlags{false};
};
}

namespace {
bool deriveSplinePlaneNormal(
    const std::vector<std::shared_ptr<DRW_Coord>>& points,
    const DRW_Coord* startTangent, const DRW_Coord* endTangent,
    DRW_Coord& normal);
}
namespace {
bool readTableBodyShortCount(DRW::Version version, dwgBuffer *buf,
                             std::uint64_t objectSize, std::uint32_t maximum,
                             std::uint32_t minimumBitsPerItem,
                             std::uint32_t& value);
}
namespace {
bool writeDwgHatchBoundaryHandles(
        const std::vector<std::shared_ptr<DRW_HatchLoop>>& loops,
        dwgBufferW* dataBuffer, dwgBufferW* handleBuffer);
}
namespace {
bool readBoundedHatchGradient(dwgBuffer& body, dwgBuffer *stringBuffer,
                              std::uint64_t endBit, DRW::Version version,
                              int& isGradient, int& reserved,
                              double& angle, double& shift, int& singleColor,
                              double& tint, UTF8STRING& name,
                              std::vector<DRW_Hatch::GradientStop>& colors,
                              std::uint64_t stringEndBit =
                                  std::numeric_limits<std::uint64_t>::max());
}
namespace {
bool isValidSplineDegree(int degree);
}
namespace {
bool isValidControlSplineLayout(int degree, std::int32_t knotCount, std::int32_t controlCount);
}
namespace {
bool isValidFitSplineLayout(int degree, std::int32_t fitCount);
}
namespace {
bool isValidDxfControlKnotDomain(const DRW_Spline& spline);
}
namespace {
bool isValidSplinePayloadData(const DRW_Spline& spline);
}
namespace {
bool prepareDwgMPolygonFillColor(DRW::Version version,
                                const dwgBufferW *body,
                                const dwgBufferW *stringBuffer,
                                const DRW_MPolygon& polygon,
                                DwgMPolygonFillColor& color);
}

namespace {
bool deriveSplinePlaneNormal(
    const std::vector<std::shared_ptr<DRW_Coord>>& points,
    const DRW_Coord* startTangent, const DRW_Coord* endTangent,
    DRW_Coord& normal){
    if (points.size() < 2 || points.front() == nullptr)
        return false;

    const DRW_Coord& origin = *points.front();
    double coordinateScale = std::max({1.0, std::fabs(origin.x),
                                       std::fabs(origin.y),
                                       std::fabs(origin.z)});
    for (const auto& point : points) {
        if (point == nullptr || !std::isfinite(point->x)
            || !std::isfinite(point->y) || !std::isfinite(point->z))
            return false;
        coordinateScale = std::max({coordinateScale, std::fabs(point->x),
                                    std::fabs(point->y),
                                    std::fabs(point->z)});
    }
    const double pointTolerance = std::numeric_limits<double>::epsilon()
                                * coordinateScale * 64.0;

    std::vector<DRW_Coord> directions;
    directions.reserve(points.size() + 1);
    for (std::size_t i = 1; i < points.size(); ++i) {
        const double x = points[i]->x - origin.x;
        const double y = points[i]->y - origin.y;
        const double z = points[i]->z - origin.z;
        const double length = std::hypot(x, y, z);
        if (!std::isfinite(length))
            return false;
        if (length > pointTolerance)
            directions.emplace_back(x / length, y / length, z / length);
    }
    const auto addTangentDirection = [&directions](const DRW_Coord* tangent) {
        if (tangent == nullptr)
            return true;
        if (!std::isfinite(tangent->x) || !std::isfinite(tangent->y)
            || !std::isfinite(tangent->z))
            return false;
        const double length = std::hypot(tangent->x, tangent->y, tangent->z);
        if (!std::isfinite(length))
            return false;
        if (length > 0.0)
            directions.emplace_back(tangent->x / length, tangent->y / length,
                                    tangent->z / length);
        return true;
    };
    if (!addTangentDirection(startTangent)
        || !addTangentDirection(endTangent) || directions.size() < 2)
        return false;

    double nx = 0.0;
    double ny = 0.0;
    double nz = 0.0;
    bool havePlane = false;
    for (std::size_t i = 1; i < directions.size() && !havePlane; ++i) {
        for (std::size_t j = 0; j < i; ++j) {
            nx = directions[j].y * directions[i].z
               - directions[j].z * directions[i].y;
            ny = directions[j].z * directions[i].x
               - directions[j].x * directions[i].z;
            nz = directions[j].x * directions[i].y
               - directions[j].y * directions[i].x;
            const double normalLength = std::hypot(nx, ny, nz);
            if (normalLength > 1e-12) {
                nx /= normalLength;
                ny /= normalLength;
                nz /= normalLength;
                havePlane = true;
                break;
            }
        }
    }
    if (!havePlane)
        return false;

    const double absNx = std::fabs(nx);
    const double absNy = std::fabs(ny);
    const double absNz = std::fabs(nz);
    const double dominant = absNx >= absNy && absNx >= absNz ? nx
        : absNy >= absNz ? ny : nz;
    if (dominant < 0.0) {
        nx = -nx;
        ny = -ny;
        nz = -nz;
    }

    for (const auto& point : points) {
        const double distance = (point->x - origin.x) * nx
                              + (point->y - origin.y) * ny
                              + (point->z - origin.z) * nz;
        if (!std::isfinite(distance) || std::fabs(distance) > pointTolerance)
            return false;
    }

    const auto tangentInPlane = [nx, ny, nz](const DRW_Coord* tangent) {
        if (tangent == nullptr)
            return true;
        if (!std::isfinite(tangent->x) || !std::isfinite(tangent->y)
            || !std::isfinite(tangent->z))
            return false;
        const double length = std::hypot(tangent->x, tangent->y, tangent->z);
        if (!std::isfinite(length))
            return false;
        if (length == 0.0)
            return true;
        const double deviation = tangent->x * nx + tangent->y * ny
                              + tangent->z * nz;
        const double tangentTolerance = std::numeric_limits<double>::epsilon()
                                      * length * 64.0;
        return std::isfinite(deviation)
            && std::fabs(deviation) <= tangentTolerance;
    };
    if (!tangentInPlane(startTangent) || !tangentInPlane(endTangent))
        return false;

    normal = DRW_Coord(nx, ny, nz);
    return true;
}
}

namespace {
bool readTableBodyShortCount(DRW::Version version, dwgBuffer *buf,
                             std::uint64_t objectSize, std::uint32_t maximum,
                             std::uint32_t minimumBitsPerItem,
                             std::uint32_t& value){
    return readTableBodyCountImpl(version, buf, objectSize, maximum,
                                  minimumBitsPerItem, true, value);
}
}

namespace {
bool writeDwgHatchBoundaryHandles(
        const std::vector<std::shared_ptr<DRW_HatchLoop>>& loops,
        dwgBufferW* dataBuffer, dwgBufferW* handleBuffer){
    if (dataBuffer == nullptr)
        return false;
    dwgBufferW* output = handleBuffer != nullptr ? handleBuffer : dataBuffer;
    std::uint32_t total = 0;
    for (const auto& loop : loops) {
        if (!loop
            || loop->m_boundaryHandles.size()
                > static_cast<std::size_t>(kMaxHatchItems)
            || total > static_cast<std::uint32_t>(kMaxHatchItems)
                - static_cast<std::uint32_t>(loop->m_boundaryHandles.size()))
            return false;
        total += static_cast<std::uint32_t>(loop->m_boundaryHandles.size());
    }

    for (const auto& loop : loops) {
        for (std::uint32_t reference : loop->m_boundaryHandles) {
            dwgHandle handle;
            handle.code = 0x04u; // ODA soft-pointer H reference.
            handle.ref = reference;
            output->putHandle(handle);
        }
    }
    return output->isGood();
}
}

namespace {
bool readBoundedHatchGradient(dwgBuffer& body, dwgBuffer *stringBuffer,
                              std::uint64_t endBit, DRW::Version version,
                              int& isGradient, int& reserved,
                              double& angle, double& shift, int& singleColor,
                              double& tint, UTF8STRING& name,
                              std::vector<DRW_Hatch::GradientStop>& colors,
                              std::uint64_t stringEndBit){
    std::int32_t parsedIsGradient = 0;
    std::int32_t parsedReserved = 0;
    std::int32_t parsedSingleColor = 0;
    double parsedAngle = 0.0;
    double parsedShift = 0.0;
    double parsedTint = 0.0;
    if (!readBoundedBitLong(body, endBit, parsedIsGradient)
        || !readBoundedBitLong(body, endBit, parsedReserved)
        || !readBoundedBitDouble(body, endBit, parsedAngle)
        || !readBoundedBitDouble(body, endBit, parsedShift)
        || !readBoundedBitLong(body, endBit, parsedSingleColor)
        || !readBoundedBitDouble(body, endBit, parsedTint))
        return false;

    std::uint32_t colorCount = 0;
    if (!readTableBodyCount(version, &body, endBit, kMaxHatchItems, 14,
                            colorCount))
        return false;
    std::vector<DRW_Hatch::GradientStop> parsedColors;
    if (!DRW::reserve(parsedColors, colorCount))
        return false;
    std::size_t parsedGradientTextBytes = 0u;
    const auto retainGradientText = [&parsedGradientTextBytes](
            const UTF8STRING& text) {
        if (text.size() > kMaxTableStringBytes - parsedGradientTextBytes)
            return false;
        parsedGradientTextBytes += text.size();
        return true;
    };
    for (std::uint32_t i = 0; i < colorCount; ++i) {
        DRW_Hatch::GradientStop stop;
        std::uint16_t reservedColorIndex = 0;
        std::int32_t packedColor = 0;
        std::uint8_t colorFlags = 0;
        if (!readBoundedBitDouble(body, endBit, stop.value)
            || !readBoundedBitShort(body, endBit, reservedColorIndex)
            || reservedColorIndex != 0
            || !readBoundedBitLong(body, endBit, packedColor)
            || !readBoundedRawChar8(body, endBit, colorFlags)
            || (colorFlags & ~0x03u) != 0
            || !std::isfinite(stop.value))
            return false;

        // ODA §2.11 defines the R2004+ CMC short as reserved (always zero).
        // The method is carried by the packed color's high byte; do not treat
        // either that reserved short or the full packed value as DXF color
        // data. Optional name/book TV values follow in the string stream.
        const std::uint32_t packed = static_cast<std::uint32_t>(packedColor);
        const std::uint8_t method = static_cast<std::uint8_t>(packed >> 24);
        if (method == 0xC0u && (packed & 0x00FFFFFFu) == 0u) {
            stop.rgb = -1;
            stop.aciColor = 256;
        } else if (method == 0xC1u
                   && (packed & 0x00FFFFFFu) == 0u) {
            stop.rgb = -1;
            stop.aciColor = 0;
        } else if (method == 0xC2u) {
            stop.rgb = static_cast<std::int32_t>(packed & 0x00FFFFFFu);
            stop.aciColor = 0;
        } else if (method == 0xC3u
                   && (packed & 0x00FFFF00u) == 0
                   && (packed & 0xFFu) != 0) {
            stop.rgb = -1;
            stop.aciColor = static_cast<int>(packed & 0xFFu);
        } else if (method >= 0xC4u && method <= 0xC8u) {
            // These method bytes are recognized by the wider CMC encoding,
            // but HATCH-specific color semantics are not qualified here.
            // Keep a neutral typed projection and retain the exact bounded
            // CMC words for same-version DWG replay. The DXF writer continues
            // to reject this unmapped method.
            stop.rgb = -1;
            stop.aciColor = 0;
            stop.setOpaqueDwgCmcRaw(version, reservedColorIndex, packedColor,
                                    colorFlags);
        } else {
            return false;
        }
        if ((colorFlags & 0x01u) != 0
            && !readBoundedVariableText(*stringBuffer, stringEndBit, version,
                                        stop.colorName))
            return false;
        if (!retainGradientText(stop.colorName))
            return false;
        if ((colorFlags & 0x02u) != 0
            && !readBoundedVariableText(*stringBuffer, stringEndBit, version,
                                        stop.colorBookName))
            return false;
        if (!retainGradientText(stop.colorBookName))
            return false;
        stop.colorMethod = method;
        parsedColors.push_back(std::move(stop));
    }

    UTF8STRING parsedName;
    if (stringBuffer == nullptr
        || !readBoundedVariableText(*stringBuffer, stringEndBit, version,
                                    parsedName))
        return false;
    if (!retainGradientText(parsedName))
        return false;

    if (!std::isfinite(parsedAngle) || !std::isfinite(parsedShift)
        || !std::isfinite(parsedTint))
        return false;
    isGradient = parsedIsGradient;
    reserved = parsedReserved;
    angle = parsedAngle;
    shift = parsedShift;
    singleColor = parsedSingleColor;
    tint = parsedTint;
    name = std::move(parsedName);
    colors = std::move(parsedColors);
    return true;
}
}

namespace {
bool isValidSplineDegree(int degree){
    return degree >= 1 && degree <= kMaxSplineDegree;
}
}

namespace {
bool isValidControlSplineLayout(int degree, std::int32_t knotCount, std::int32_t controlCount){
    if (!isValidSplineDegree(degree) || !isValidCount(knotCount, kMaxSplineItems) ||
        !isValidCount(controlCount, kMaxSplineItems)) {
        return false;
    }

    if (controlCount < degree + 1) {
        return false;
    }

    const std::int64_t expectedKnots = static_cast<std::int64_t>(controlCount) + degree + 1;
    return expectedKnots <= kMaxSplineItems && knotCount == expectedKnots;
}
}

namespace {
bool isValidFitSplineLayout(int degree, std::int32_t fitCount){
    return isValidSplineDegree(degree) && isValidCount(fitCount, kMaxSplineItems) &&
           fitCount >= 2;
}
}

namespace {
bool isValidDxfControlKnotDomain(const DRW_Spline& spline){
    if (spline.controllist.empty())
        return true; // Fit-only data have no explicit control-knot domain.
    if (spline.knotslist.size() > static_cast<std::size_t>(kMaxSplineItems)
        || spline.controllist.size() > static_cast<std::size_t>(kMaxSplineItems)
        || !isValidControlSplineLayout(spline.degree,
               static_cast<std::int32_t>(spline.knotslist.size()),
               static_cast<std::int32_t>(spline.controllist.size())))
        return false;
    // DXF stores the full c+p+1 knot vector: the active parameter interval is
    // [U[p], U[c]], for degree p and c controls. OpenNURBS omits two end knots
    // and therefore uses different indices. Finite/count checks precede this
    // completed-payload check; repeated knots and arbitrarily small positive
    // intervals are valid here, without a tolerance-based domain collapse.
    return std::is_sorted(spline.knotslist.cbegin(), spline.knotslist.cend())
        && spline.knotslist[static_cast<std::size_t>(spline.degree)]
            < spline.knotslist[spline.controllist.size()];
}
}

namespace {
bool isValidSplinePayloadData(const DRW_Spline& spline){
    const auto finite = [](double value) { return std::isfinite(value); };
    const auto finiteCoord = [&finite](const DRW_Coord& point) {
        return finite(point.x) && finite(point.y) && finite(point.z);
    };
    const auto validCount = [](std::size_t count) {
        return count <= static_cast<std::size_t>(kMaxSplineItems)
            && count <= static_cast<std::size_t>(
                std::numeric_limits<std::int32_t>::max());
    };
    const auto validPointList = [&finiteCoord, &validCount](const auto& points) {
        return validCount(points.size())
            && std::all_of(points.cbegin(), points.cend(),
                           [&finiteCoord](const auto& point) {
                               return point != nullptr && finiteCoord(*point);
                           });
    };
    return isValidSplineDegree(spline.degree)
        && spline.flags >= 0 && spline.flags <= 0xFFFF
        && finiteCoord(spline.normalVec) && finiteCoord(spline.tgStart)
        && finiteCoord(spline.tgEnd) && finite(spline.tolknot)
        && finite(spline.tolcontrol) && finite(spline.tolfit)
        && validCount(spline.knotslist.size())
        && std::all_of(spline.knotslist.cbegin(), spline.knotslist.cend(), finite)
        && validCount(spline.weightlist.size())
        && std::all_of(spline.weightlist.cbegin(), spline.weightlist.cend(), finite)
        && validPointList(spline.controllist) && validPointList(spline.fitlist)
        && spline.weightlist.size() <= spline.controllist.size();
}
}

bool DRW_MPolygon::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // MPOLYGON has distinct version/fill groups 70/71. It shares HATCH's
    // boundary/pattern/gradient codes, so delegate those
    // to DRW_Hatch::parseCode. It adds a trailer that plain HATCH never emits:
    //   63 / 421 / 430  fill color (ACI / RGB / book-name) — the filled area's
    //                   color, which may differ from the boundary outline color;
    //   11 / 21         MPOLYGON offset-vector components (not an edge point);
    //   99              count of degenerate boundary paths.
    // 63/421 are also gradient sub-codes in HATCH, so only claim them here when no
    // gradient is being accumulated (gradColors empty) — otherwise defer to base.
    // The MPOLYGON group-11/21 offset vector is a top-level trailer field,
    // whereas the same groups describe edge data inside boundary paths.
    if (m_dxfOffsetVectorPending) {
        if (code != 21)
            return false;
        xDirY = reader->getDouble();
        m_dxfOffsetVectorPending = false;
        return true;
    }
    if (dxfPatternTypeSeen() && code == 11) {
        xDirX = reader->getDouble();
        m_dxfOffsetVectorPending = true;
        return true;
    }
    if (dxfPatternTypeSeen() && code == 21)
        return false;
    if (!isValidDxfCoordinateTransition(code))
        return false;
    switch (code) {
    case 70:
        dxfVersion = reader->getInt32();
        return dxfVersion >= 0
            && dxfVersion <= std::numeric_limits<std::int16_t>::max();
    case 71:
        solid = reader->getInt32();
        return solid == 0 || solid == 1;
    case 73:
        // Before top-level group 76 this code belongs to a boundary path
        // (polyline closure or arc/ellipse direction); after it, Autodesk
        // assigns group 73 to MPOLYGON's annotated-boundary flag.
        if (dxfPatternTypeSeen()) {
            annotatedBoundary = reader->getInt32();
            return annotatedBoundary == 0 || annotatedBoundary == 1;
        }
        break;
    case 63:
        if (gradColors.empty()) {
            const int colorIndex = reader->getInt32();
            if (colorIndex < 0 || colorIndex > 256)
                return false;
            fillColorAci = colorIndex;
            fillColorDwgMethod = 0xFFu;
            fillColorDwgFlags = 0u;
            fillColorDwgIndex = 0u;
            fillColorDwgMetadataPresent = false;
            return true;
        }
        break;
    case 421:
        if (gradColors.empty()) {
            fillColorRgb = reader->getInt32();
            fillColorDwgMethod = 0xFFu;
            fillColorDwgFlags = 0u;
            fillColorDwgIndex = 0u;
            fillColorDwgMetadataPresent = false;
            return true;
        }
        break;
    case 430:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedFillColorNameBytes, fillColorName,
                reader->getUtf8String()))
            return false;
        fillColorDwgMethod = 0xFFu;
        fillColorDwgFlags = 0u;
        fillColorDwgIndex = 0u;
        fillColorDwgMetadataPresent = false;
        return true;
    case 99: {
        const int count = reader->getInt32();
        if (!isValidCount(count, kMaxHatchItems))
            return false;
        degenerateLoops = count;
        return true;
    }
    default:
        break;
    }
    return DRW_Hatch::parseCode(code, reader);
}

bool DRW_MPolygon::validateDxf() const {
    if (fillColorDwgMetadataPresent) {
        if (fillColorDwgIndex != 0u || (fillColorDwgFlags & ~0x03u) != 0u
            || (fillColorDwgFlags & 0x02u) != 0u
            || ((fillColorDwgFlags & 0x01u) == 0u
                && !fillColorName.empty())
            || ((fillColorDwgFlags & 0x01u) != 0u
                && fillColorName.empty())
            || !fillColorBookName.empty())
            return false;
        switch (fillColorDwgMethod) {
        case 0xC0u:
            if (fillColorAci != 256 || fillColorRgb != -1)
                return false;
            break;
        case 0xC1u:
            if (fillColorAci != 0 || fillColorRgb != -1)
                return false;
            break;
        case 0xC2u:
            if (fillColorAci != 256 || fillColorRgb < 0
                || fillColorRgb > 0x00FFFFFF)
                return false;
            break;
        case 0xC3u:
            if (fillColorAci < 1 || fillColorAci > 255
                || fillColorRgb != -1)
                return false;
            break;
        default:
            return false;
        }
    }
    return DRW_Hatch::validateDxf() && !m_dxfOffsetVectorPending
        && dxfVersion >= 0 && dxfVersion <= std::numeric_limits<std::int16_t>::max()
        && (solid == 0 || solid == 1)
        && (annotatedBoundary == 0 || annotatedBoundary == 1)
        && fillColorAci >= 0 && fillColorAci <= 256
        && isValidCount(degenerateLoops, kMaxHatchItems)
        && std::isfinite(xDirX) && std::isfinite(xDirY);
}

bool DRW_MPolygon::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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

    fillColorAci = 0;
    fillColorRgb = -1;
    fillColorName.clear();
    fillColorBookName.clear();
    fillColorDwgMethod = 0xFFu;
    fillColorDwgFlags = 0u;
    fillColorDwgIndex = 0u;
    fillColorDwgMetadataPresent = false;
    annotatedBoundary = 0;
    xDirX = 0.0;
    xDirY = 0.0;
    m_dxfOffsetVectorPending = false;
    degenerateLoops = 0;
    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    dwgBuffer stringProbe = sourceBuf->forkIndependent();
    buf = &bodyProbe;
    dwgBuffer *sBuf = version > DRW::AC1018 ? &stringProbe : buf;
    std::uint32_t totalBoundItems = 0;
    std::vector<std::uint32_t> boundaryHandleCounts;
    bool havePixelSize = false;
    if (!DRW_Entity::parseDwg(
            version, buf, version > DRW::AC1018 ? &stringProbe : nullptr, bs)
        || !buf->isGood() || !sBuf->isGood())
        return fail();
    DRW_DBG("\n***************************** parsing mpolygon *********************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t stringStartBit = bodyEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1018) {
        stringStartBit = currentDwgBit(sBuf);
        if (version > DRW::AC1021) {
            std::uint64_t ignoredBodyEndBit = 0;
            if (!entityBodyDataEndBit(*sBuf, version, objSize,
                                      ignoredBodyEndBit, &stringEndBit))
                return fail();
        }
    }

    // Leading BS style (group 75) — read once here and again after the loops
    // below (HATCH has only the latter); matches the reference parser, which
    // discards this first read.
    std::uint16_t parsedLeadingStyle = 0;
    if (!readBoundedBitShort(*buf, bodyEndBit, parsedLeadingStyle))
        return fail();
    hstyle = parsedLeadingStyle;

    if (version > DRW::AC1015) { //2004+ gradient (same layout as HATCH)
        if (!readBoundedHatchGradient(
                *buf, sBuf, bodyEndBit, version, isGradient, gradReserved,
                gradAngle, gradShift, singleColor, gradTint, gradName,
                gradColors, stringEndBit))
            return fail();
    }
    if (!readBoundedBitDouble(*buf, bodyEndBit, basePoint.z)
        || !readBoundedBitCoord(*buf, bodyEndBit, extPoint)
        || !std::isfinite(basePoint.z)
        || !std::isfinite(extPoint.x)
        || !std::isfinite(extPoint.y)
        || !std::isfinite(extPoint.z))
        return fail();
    UTF8STRING parsedName;
    if (version > DRW::AC1018 && stringStartBit >= stringEndBit) {
        parsedName.clear();
    } else if (!readBoundedVariableText(*sBuf, stringEndBit, version,
                                        parsedName)) {
        return fail();
    }
    bool parsedSolid = false;
    bool parsedAssociative = false;
    if (!sBuf->isGood()
        || currentDwgBit(sBuf) > stringEndBit
        || !readBoundedBit(*buf, bodyEndBit, parsedSolid)
        || !readBoundedBit(*buf, bodyEndBit, parsedAssociative))
        return fail();
    solid = parsedSolid;
    associative = parsedAssociative;
    name = std::move(parsedName);

    if (!parseDwgBoundaryData(version, buf, totalBoundItems,
                              boundaryHandleCounts, havePixelSize))
        return fail();

    std::uint16_t parsedStyle = 0;
    std::uint16_t parsedPattern = 0;
    if (!readBoundedBitShort(*buf, bodyEndBit, parsedStyle)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedPattern))
        return fail();
    hstyle = parsedStyle;
    hpattern = parsedPattern;
    if (!solid){
        double parsedAngle = 0.0;
        double parsedScale = 0.0;
        bool parsedDoubleFlag = false;
        if (!readBoundedBitDouble(*buf, bodyEndBit, parsedAngle)
            || !readBoundedBitDouble(*buf, bodyEndBit, parsedScale)
            || !readBoundedBit(*buf, bodyEndBit, parsedDoubleFlag)
            || !std::isfinite(parsedAngle)
            || !std::isfinite(parsedScale))
            return fail();
        angle = parsedAngle;
        scale = parsedScale;
        doubleflag = parsedDoubleFlag;
        std::uint32_t parsedDeflines = 0;
        if (!readTableBodyShortCount(version, buf, objSize, kMaxHatchItems, 12,
                                     parsedDeflines))
            return fail();
        if (!DRW::reserve(patternLines, parsedDeflines))
            return fail();
        deflines = static_cast<int>(parsedDeflines);
        for (std::uint32_t i = 0 ; i < parsedDeflines; ++i){
            PatternLine patternLine;
            if (!readBoundedBitDouble(*buf, bodyEndBit, patternLine.angle)
                || !readBoundedBitDouble(*buf, bodyEndBit, patternLine.baseX)
                || !readBoundedBitDouble(*buf, bodyEndBit, patternLine.baseY)
                || !readBoundedBitDouble(*buf, bodyEndBit, patternLine.offsetX)
                || !readBoundedBitDouble(*buf, bodyEndBit, patternLine.offsetY)
                || !std::isfinite(patternLine.angle)
                || !std::isfinite(patternLine.baseX)
                || !std::isfinite(patternLine.baseY)
                || !std::isfinite(patternLine.offsetX)
                || !std::isfinite(patternLine.offsetY))
                return fail();
            std::uint32_t numDashL = 0;
            if (!readTableBodyShortCount(version, buf, objSize,
                                         kMaxHatchItems, 2, numDashL)
                || !proxyEntityHasBits(
                    *buf, bodyEndBit, static_cast<std::uint64_t>(numDashL) * 2u)
                || !DRW::reserve(patternLine.dashList, numDashL))
                return fail();
            for (std::uint32_t d = 0 ; d < numDashL; ++d) {
                double dash = 0.0;
                if (!readBoundedBitDouble(*buf, bodyEndBit, dash)
                    || !std::isfinite(dash))
                    return fail();
                patternLine.dashList.push_back(dash);
            }
            patternLines.push_back(std::move(patternLine));
        }
    }

    // MPOLYGON trailer (differs from HATCH): fill CMC + x-direction + degenerate
    // path count. No pixel size / seed points here.
    std::int32_t rgb = -1;
    UTF8STRING colName;
    UTF8STRING colBookName;
    std::uint8_t fillColorMethod = 0xFFu;
    std::uint8_t fillColorFlags = 0u;
    std::uint16_t fillColorIndex = 0u;
    std::uint32_t parsedFillColor = 0;
    if (!readBoundedCmColor(*buf, sBuf, bodyEndBit, version,
                            parsedFillColor, &rgb, nullptr, &colName,
                            &colBookName, stringEndBit, &fillColorMethod,
                            &fillColorFlags, &fillColorIndex))
        return fail();
    fillColorAci = static_cast<int>(parsedFillColor);
    fillColorRgb = rgb;
    fillColorName = std::move(colName);
    fillColorBookName = std::move(colBookName);
    if (version >= DRW::AC1018) {
        fillColorDwgMethod = fillColorMethod;
        fillColorDwgFlags = fillColorFlags;
        fillColorDwgIndex = fillColorIndex;
        fillColorDwgMetadataPresent = true;
    }
    DRW_Coord xdir;
    if (!readBounded2RawDouble(*buf, bodyEndBit, xdir)
        || !std::isfinite(xdir.x) || !std::isfinite(xdir.y))
        return fail();
    xDirX = xdir.x;
    xDirY = xdir.y;
    std::uint32_t parsedDegenerateLoops = 0;
    if (!readTableBodyCount(version, buf, objSize, kMaxHatchItems, 0,
                            parsedDegenerateLoops))
        return fail();
    degenerateLoops = static_cast<std::int32_t>(parsedDegenerateLoops);

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = buf->forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();
    if (!dwgHatchInternal::readBoundaryHandles(
            handleProbe, handleEndBit, handle, boundaryHandleCounts,
            looplist))
        return fail();

    *sourceBuf = handleProbe;
    return true;
}

bool drwHasEncodableDwgHatchPatternAngles(const DRW_Hatch& hatch) noexcept {
    if (hatch.solid) return true;
    const auto encodable = [](double degrees) noexcept {
        if (!std::isfinite(degrees)) return false;
        const double radians = degrees / ARAD;
        return degrees == 0.0 || (radians != 0.0
            && std::fpclassify(radians) != FP_SUBNORMAL);
    };
    if (!encodable(hatch.angle)) return false;
    for (const auto& line : hatch.patternLines)
        if (!encodable(line.angle)) return false;
    return true;
}

bool validateDwgHatchData(const DRW_Hatch& hatch, DRW::Version version) {
    if (hatch.looplist.size() > static_cast<std::size_t>(kMaxHatchItems)
        || hatch.patternLines.size() > static_cast<std::size_t>(kMaxHatchItems)
        || hatch.gradColors.size() > static_cast<std::size_t>(kMaxHatchItems)
        || hatch.seedPoints.size() > static_cast<std::size_t>(kMaxHatchItems))
        return false;

    std::uint32_t totalBoundaryHandles = 0;
    for (const auto& loop : hatch.looplist) {
        if (!loop
            || loop->objlist.size() > static_cast<std::size_t>(kMaxHatchItems)
            || loop->m_boundaryHandles.size() > static_cast<std::size_t>(kMaxHatchItems))
            return false;
        const std::uint32_t loopBoundaryHandles =
            static_cast<std::uint32_t>(loop->m_boundaryHandles.size());
        if (totalBoundaryHandles
            > static_cast<std::uint32_t>(kMaxHatchItems) - loopBoundaryHandles)
            return false;
        totalBoundaryHandles += loopBoundaryHandles;

        if ((loop->type & 2) != 0) {
            if (loop->objlist.size() != 1)
                return false;
            const auto* polyline =
                dynamic_cast<const DRW_LWPolyline*>(loop->objlist.front().get());
            if (!polyline || polyline->vertlist.size() > static_cast<std::size_t>(kMaxHatchItems))
                return false;
            for (const auto& vertex : polyline->vertlist) {
                if (!vertex)
                    return false;
            }
            continue;
        }

        for (const auto& entity : loop->objlist) {
          if (!entity)
            return false;
          // HATCH edge records have four wire types. A derived entity such as
          // RAY or HELIX must not be silently reduced to its base payload.
          switch (entity->eType) {
          case DRW::LINE:
            if (!dynamic_cast<const DRW_Line *>(entity.get())
                || dynamic_cast<const DRW_Ellipse *>(entity.get())
                || dynamic_cast<const DRW_3DLine *>(entity.get())
                || dynamic_cast<const DRW_Ray *>(entity.get())
                || dynamic_cast<const DRW_Trace *>(entity.get())
                || dynamic_cast<const DRW_Text *>(entity.get())
                || dynamic_cast<const DRW_Image *>(entity.get()))
              return false;
            continue;
          case DRW::ARC:
            if (!dynamic_cast<const DRW_Arc *>(entity.get())) return false;
            continue;
          case DRW::ELLIPSE:
            if (!dynamic_cast<const DRW_Ellipse *>(entity.get())) return false;
            continue;
          case DRW::SPLINE:
            if (dynamic_cast<const DRW_Helix *>(entity.get())) return false;
            break;
          default:
            return false;
          }
          const auto *spline = dynamic_cast<const DRW_Spline *>(entity.get());
          if (!spline ||
              spline->knotslist.size() >
                  static_cast<std::size_t>(kMaxHatchItems) ||
              spline->controllist.size() >
                  static_cast<std::size_t>(kMaxHatchItems) ||
              spline->fitlist.size() >
                  static_cast<std::size_t>(kMaxHatchItems) ||
              (!spline->weightlist.empty() &&
               spline->weightlist.size() != spline->controllist.size()))
            return false;
          // The optional public weight list is the canonical carrier. Only
          // old flag-marked rational splines may fall back to control Z;
          // unmarked Z alone is not evidence that the curve is rational.
          const bool hasCanonicalWeights = !spline->weightlist.empty();
          const bool isRational =
              (spline->flags & 4) != 0 || hasCanonicalWeights;
          for (std::size_t i = 0; i < spline->controllist.size(); ++i) {
            const auto &point = spline->controllist[i];
            if (!point)
              return false;
            if (isRational) {
              const double weight =
                  hasCanonicalWeights ? spline->weightlist[i] : point->z;
              if (!std::isfinite(weight))
                return false;
            }
          }
          for (const auto &point : spline->fitlist) {
            if (!point)
              return false;
          }
        }
    }

    if (dynamic_cast<const DRW_MPolygon*>(&hatch) == nullptr
        && !drwHasEncodableDwgHatchPatternAngles(hatch)) return false;
    for (const auto &line : hatch.patternLines) {
      if (line.dashList.size() > static_cast<std::size_t>(kMaxHatchItems))
        return false;
    }

    if (hatch.isGradient != 0) {
        std::size_t gradientTextBytes = hatch.gradName.size();
        if (gradientTextBytes > kMaxTableStringBytes)
            return false;
        for (const DRW_Hatch::GradientStop& stop : hatch.gradColors) {
            if (!std::isfinite(stop.value) || stop.rgb < -1
                || stop.rgb > 0xFFFFFF || stop.aciColor < 0
                || stop.aciColor > 256)
                return false;
            if (stop.colorName.size()
                    > kMaxTableStringBytes - gradientTextBytes)
                return false;
            gradientTextBytes += stop.colorName.size();
            if (stop.colorBookName.size()
                    > kMaxTableStringBytes - gradientTextBytes)
                return false;
            gradientTextBytes += stop.colorBookName.size();

            const bool hasRgb = stop.rgb >= 0;
            const bool hasAci = stop.aciColor != 0;
            if (stop.hasOpaqueDwgCmcRaw()) {
                const std::uint32_t rawPacked = static_cast<std::uint32_t>(
                    stop.opaqueDwgCmcPackedColor());
                const std::uint8_t rawMethod = static_cast<std::uint8_t>(
                    rawPacked >> 24u);
                const std::uint8_t rawFlags = stop.opaqueDwgCmcFlags();
                if (stop.colorMethod < 0xC4u || stop.colorMethod > 0xC8u
                    || rawMethod != stop.colorMethod
                    || stop.opaqueDwgCmcSourceVersion() != version
                    || stop.opaqueDwgCmcIndex() != 0u
                    || (rawFlags & ~0x03u) != 0u
                    || stop.rgb != -1 || stop.aciColor != 0
                    || ((rawFlags & 0x01u) == 0u
                        && !stop.colorName.empty())
                    || ((rawFlags & 0x02u) == 0u
                        && !stop.colorBookName.empty()))
                    return false;
                continue;
            }
            if (stop.colorMethod == 0xC0u) {
                if (hasRgb || stop.aciColor != 256)
                    return false;
            } else if (stop.colorMethod == 0xC1u) {
                if (hasRgb || stop.aciColor != 0)
                    return false;
            } else if (stop.colorMethod == 0xC2u) {
                if (!hasRgb || hasAci)
                    return false;
            } else if (stop.colorMethod == 0xC3u) {
                if (hasRgb || !hasAci || stop.aciColor > 255)
                    return false;
            } else if (stop.colorMethod == 0) {
                if ((hasRgb && hasAci) || (!hasRgb && !hasAci))
                    return false;
                if (hasRgb && stop.aciColor != 0)
                    return false;
            } else {
                return false;
            }
        }
    }
    return true;
}

namespace {
bool prepareDwgMPolygonFillColor(DRW::Version version,
                                const dwgBufferW *body,
                                const dwgBufferW *stringBuffer,
                                const DRW_MPolygon& polygon,
                                DwgMPolygonFillColor& color){
    if (body == nullptr || polygon.fillColorAci < 0
        || polygon.fillColorAci > 256 || polygon.fillColorRgb < -1
        || polygon.fillColorRgb > 0x00FFFFFF)
        return false;

    const std::size_t nameBytes = polygon.fillColorName.size();
    const std::size_t bookBytes = polygon.fillColorBookName.size();
    const std::size_t maxStringBytes =
        static_cast<std::size_t>(kMaxTableStringBytes);
    if (nameBytes > maxStringBytes || bookBytes > maxStringBytes - nameBytes)
        return false;
    const bool hasNames = nameBytes != 0u || bookBytes != 0u;
    const bool hasCmcMetadata = polygon.fillColorDwgMetadataPresent;
    const std::uint8_t sourceFlags = polygon.fillColorDwgFlags;
    if (hasCmcMetadata
        && (polygon.fillColorDwgIndex != 0u || (sourceFlags & ~0x03u) != 0u
            || ((sourceFlags & 0x01u) == 0u
                && !polygon.fillColorName.empty())
            || ((sourceFlags & 0x02u) == 0u
                && !polygon.fillColorBookName.empty())))
        return false;

    color.colorIndex = static_cast<std::uint16_t>(polygon.fillColorAci);
    std::uint8_t inferredMethod = 0u;
    if (polygon.fillColorRgb >= 0) {
        // getCmColor's normalized scalar for C2 is ByLayer (256); the CMC
        // itself carries a reserved index of zero, not an ACI value.
        if (polygon.fillColorAci != 256)
            return false;
        inferredMethod = 0xC2u;
        color.colorIndex = 0u;
        color.rgb24 = polygon.fillColorRgb;
    } else if (polygon.fillColorAci == 256) {
        inferredMethod = 0xC0u;
    } else if (polygon.fillColorAci == 0) {
        inferredMethod = 0xC1u;
    } else {
        inferredMethod = 0xC3u;
    }
    if (hasCmcMetadata && polygon.fillColorDwgMethod != inferredMethod)
        return false;
    if (version < DRW::AC1018) {
        // Older CMC is just an indexed short; RGB/names or explicit empty
        // optional strings cannot be represented there.
        return polygon.fillColorRgb < 0 && !hasNames
            && (!hasCmcMetadata || sourceFlags == 0u);
    }

    color.method = hasCmcMetadata ? polygon.fillColorDwgMethod
                                  : inferredMethod;
    color.flags = hasCmcMetadata
        ? sourceFlags
        : static_cast<std::uint8_t>((nameBytes == 0u ? 0u : 1u)
                                    | (bookBytes == 0u ? 0u : 2u));
    color.preserveFlags = hasCmcMetadata;

    // R2007+ stores optional CMC text in the detached string stream. Do not
    // fall back to the body stream, where that would shift the next field.
    if ((hasNames || color.flags != 0u) && version > DRW::AC1018
        && (stringBuffer == nullptr || stringBuffer == body))
        return false;
    return true;
}
}

bool DRW_MPolygon::encodeDwg(DRW::Version version, dwgBufferW *buf,
                             std::uint32_t bs, dwgBufferW *strBuf,
                             dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [&](dwgBufferW *body, dwgBufferW *strings, dwgBufferW *handles) {
            DwgMPolygonFillColor fillColor;
            if (!validateDwgHatchData(*this, version)
                || !prepareDwgMPolygonFillColor(version, body, strings, *this,
                                                fillColor)
                || !isValidCount(degenerateLoops, kMaxHatchItems))
                return false;
            oType = kDwgClassNum;
            if (!encodeDwgCommon(version, body, strings))
                return false;

            dwgBufferW *sb = strings ? strings : body;

            // AcDbMPolygon has a leading style field before the HATCH-like
            // gradient prologue. It repeats the style after boundary data.
            body->putBitShort(static_cast<std::uint16_t>(hstyle));
            encodeDwgGradientData(version, body, sb);

            body->putBitDouble(basePoint.z);
            body->put3BitDouble(extPoint);
            sb->putVariableText(version, name);
            body->putBit(static_cast<std::uint8_t>(solid));
            body->putBit(static_cast<std::uint8_t>(associative));
            if (!encodeDwgBoundaryData(version, body)) return false;

            body->putBitShort(static_cast<std::uint16_t>(hstyle));
            body->putBitShort(static_cast<std::uint16_t>(hpattern));

            if (!solid) {
                body->putBitDouble(angle);
                body->putBitDouble(scale);
                body->putBit(static_cast<std::uint8_t>(doubleflag));
                body->putBitShort(
                    static_cast<std::uint16_t>(patternLines.size()));
                for (const PatternLine& pl : patternLines) {
                    body->putBitDouble(pl.angle);
                    body->putBitDouble(pl.baseX);
                    body->putBitDouble(pl.baseY);
                    body->putBitDouble(pl.offsetX);
                    body->putBitDouble(pl.offsetY);
                    body->putBitShort(
                        static_cast<std::uint16_t>(pl.dashList.size()));
                    for (double dash : pl.dashList)
                        body->putBitDouble(dash);
                }
            }

            if (version < DRW::AC1018) {
                body->putCmColor(version, fillColor.colorIndex);
            } else if (fillColor.preserveFlags) {
                body->putCmColorWithFlags(
                    version, fillColor.method, fillColor.colorIndex,
                    fillColor.rgb24, fillColorName, fillColorBookName,
                    fillColor.flags, sb);
            } else {
                body->putCmColor(version, fillColor.method,
                                 fillColor.colorIndex, fillColor.rgb24,
                                 fillColorName, fillColorBookName, sb);
            }
            if (!body->isGood() || !sb->isGood())
                return false;
            body->put2RawDouble(DRW_Coord{xDirX, xDirY, 0.0});
            body->putBitLong(degenerateLoops);

            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            return writeDwgHatchBoundaryHandles(looplist, body, handles);
        });
}

bool DRW_Hatch::parseDwgBoundaryData(
        DRW::Version version, dwgBuffer *buf,
        std::uint32_t &totalBoundItems,
        std::vector<std::uint32_t>& boundaryHandleCounts,
        bool &havePixelSize) {
    try {
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    totalBoundItems = 0;
    std::vector<std::uint32_t> parsedBoundaryHandleCounts;
    std::uint32_t parsedLoopCount = 0;
    if (!readTableBodyCount(version, buf, objSize, kMaxHatchItems, 4,
                            parsedLoopCount))
        return false;
    if (!DRW::reserve(looplist, parsedLoopCount))
        return false;
    if (!DRW::reserve(parsedBoundaryHandleCounts, parsedLoopCount))
        return false;
    loopsnum = static_cast<std::int32_t>(parsedLoopCount);
    DRW_DBG("solid: "); DRW_DBG(solid); DRW_DBG(" associative: "); DRW_DBG(associative);
    DRW_DBG(" loopsnum: "); DRW_DBG(loopsnum); DRW_DBG("\n");

    //read loops
    for (std::uint32_t i = 0 ; i < parsedLoopCount; ++i){
        std::int32_t loopType = 0;
        if (!readBoundedBitLong(*buf, bodyEndBit, loopType)
            || loopType < 0)
            return false;
        loop = std::make_shared<DRW_HatchLoop>(loopType);
        havePixelSize = havePixelSize || ((loop->type & 4) != 0);
        DRW_DBG(" loop["); DRW_DBG(i); DRW_DBG("] type: "); DRW_DBG(loop->type);
        if (!(loop->type & 2)){ //Not polyline
            std::uint32_t numPathSeg = 0;
            if (!readTableBodyCount(version, buf, objSize, kMaxHatchItems, 8,
                                    numPathSeg))
                return false;
            if (!DRW::reserve(loop->objlist, numPathSeg))
                return false;
            DRW_DBG(" numPathSeg: "); DRW_DBG(numPathSeg); DRW_DBG("\n");
            for (std::uint32_t j = 0; j<numPathSeg;++j){
                std::uint8_t typePath = 0;
                if (!readBoundedRawChar8(*buf, bodyEndBit, typePath)
                    || typePath < 1 || typePath > 4)
                    return false;
                DRW_DBG("  seg["); DRW_DBG(j); DRW_DBG("] typePath: "); DRW_DBG(typePath); DRW_DBG("\n");
                if (typePath == 1){ //line
                    DRW_Coord basePoint;
                    DRW_Coord secPoint;
                    if (!readBounded2RawDouble(*buf, bodyEndBit, basePoint)
                        || !readBounded2RawDouble(*buf, bodyEndBit, secPoint))
                        return false;
                    addLine();
                    line->basePoint = basePoint;
                    line->secPoint = secPoint;
                } else if (typePath == 2){ //circle arc
                    DRW_Coord basePoint;
                    double radius = 0.0;
                    double startAngle = 0.0;
                    double endAngle = 0.0;
                    bool isCcw = false;
                    if (!readBounded2RawDouble(*buf, bodyEndBit, basePoint)
                        || !readBoundedBitDouble(*buf, bodyEndBit, radius)
                        || !readBoundedBitDouble(*buf, bodyEndBit, startAngle)
                        || !readBoundedBitDouble(*buf, bodyEndBit, endAngle)
                        || !readBoundedBit(*buf, bodyEndBit, isCcw)
                        || !std::isfinite(basePoint.x)
                        || !std::isfinite(basePoint.y)
                        || !std::isfinite(radius)
                        || !std::isfinite(startAngle)
                        || !std::isfinite(endAngle))
                        return false;
                    addArc();
                    arc->basePoint = basePoint;
                    arc->radious = radius;
                    arc->staangle = startAngle;
                    arc->endangle = endAngle;
                    arc->isccw = isCcw;
                } else if (typePath == 3){ //ellipse arc
                    DRW_Coord basePoint;
                    DRW_Coord secPoint;
                    double ratio = 0.0;
                    double startParam = 0.0;
                    double endParam = 0.0;
                    bool isCcw = false;
                    if (!readBounded2RawDouble(*buf, bodyEndBit, basePoint)
                        || !readBounded2RawDouble(*buf, bodyEndBit, secPoint)
                        || !readBoundedBitDouble(*buf, bodyEndBit, ratio)
                        || !readBoundedBitDouble(*buf, bodyEndBit, startParam)
                        || !readBoundedBitDouble(*buf, bodyEndBit, endParam)
                        || !readBoundedBit(*buf, bodyEndBit, isCcw)
                        || !std::isfinite(basePoint.x)
                        || !std::isfinite(basePoint.y)
                        || !std::isfinite(secPoint.x)
                        || !std::isfinite(secPoint.y)
                        || !std::isfinite(ratio)
                        || !std::isfinite(startParam)
                        || !std::isfinite(endParam))
                        return false;
                    addEllipse();
                    ellipse->basePoint = basePoint;
                    ellipse->secPoint = secPoint;
                    ellipse->ratio = ratio;
                    ellipse->staparam = startParam;
                    ellipse->endparam = endParam;
                    ellipse->isccw = isCcw;
                } else if (typePath == 4){ //spline
                    std::int32_t degree = 0;
                    bool isRational = false;
                    bool isPeriodic = false;
                    if (!readBoundedBitLong(*buf, bodyEndBit, degree))
                        return false;
                    if (!isValidSplineDegree(degree))
                        return false;
                    if (!readBoundedBit(*buf, bodyEndBit, isRational)
                        || !readBoundedBit(*buf, bodyEndBit, isPeriodic))
                        return false;
                    std::uint32_t knotCount = 0;
                    if (!readTableBodyCount(version, buf, objSize,
                                            kMaxHatchItems, 2, knotCount))
                        return false;
                    std::uint32_t controlCount = 0;
                    if (!readTableBodyCount(version, buf, objSize,
                                            kMaxHatchItems, 128, controlCount))
                        return false;
                    DRW_Spline parsedSpline;
                    parsedSpline.degree = degree;
                    parsedSpline.nknots = static_cast<std::int32_t>(knotCount);
                    parsedSpline.ncontrol = static_cast<std::int32_t>(controlCount);
                    parsedSpline.flags = (isRational ? 4 : 0)
                        | (isPeriodic ? 2 : 0);
                    if (!DRW::reserve(parsedSpline.knotslist, knotCount)
                        || !DRW::reserve(parsedSpline.controllist, controlCount)
                        || (isRational
                            && !DRW::reserve(parsedSpline.weightlist,
                                             controlCount)))
                        return false;
                    for (std::uint32_t j = 0; j < knotCount;++j){
                        double knot = 0.0;
                        if (!readBoundedBitDouble(*buf, bodyEndBit, knot)
                            || !std::isfinite(knot))
                            return false;
                        parsedSpline.knotslist.push_back(knot);
                    }
                    for (std::uint32_t j = 0; j < controlCount;++j){
                        DRW_Coord control;
                        if (!readBounded2RawDouble(*buf, bodyEndBit, control)
                            || !std::isfinite(control.x)
                            || !std::isfinite(control.y))
                            return false;
                        if (isRational) {
                            double weight = 0.0;
                            if (!readBoundedBitDouble(*buf, bodyEndBit, weight)
                                || !std::isfinite(weight))
                                return false;
                            // ODA §20.4.75 defines this scalar after the 2D
                            // control point; it is not a geometric Z value.
                            // Keep the historical Z carrier for existing 2D
                            // consumers and also populate the canonical spline
                            // weights consumed by DXF HATCH output.
                            control.z = weight;
                            parsedSpline.weightlist.push_back(weight);
                        }
                        parsedSpline.controllist.push_back(
                            std::make_shared<DRW_Coord>(control));
                    }
                    if (version > DRW::AC1021) { //2010+
                        std::uint32_t fitCount = 0;
                        if (!readTableBodyCount(version, buf, objSize,
                                                kMaxHatchItems, 128, fitCount))
                            return false;
                        parsedSpline.nfit = static_cast<std::int32_t>(fitCount);
                        if (!DRW::reserve(parsedSpline.fitlist, fitCount))
                            return false;
                        for (std::uint32_t j = 0; j < fitCount;++j){
                            DRW_Coord fit;
                            if (!readBounded2RawDouble(*buf, bodyEndBit, fit)
                                || !std::isfinite(fit.x)
                                || !std::isfinite(fit.y))
                                return false;
                            parsedSpline.fitlist.push_back(
                                std::make_shared<DRW_Coord>(fit));
                        }
                        // ODA §20.4.75 specifies both tangent vectors after
                        // the R2010+ fit-point array, including when its count
                        // is zero.
                        if (!readBounded2RawDouble(*buf, bodyEndBit,
                                                   parsedSpline.tgStart)
                            || !readBounded2RawDouble(*buf, bodyEndBit,
                                                      parsedSpline.tgEnd)
                            || !std::isfinite(parsedSpline.tgStart.x)
                            || !std::isfinite(parsedSpline.tgStart.y)
                            || !std::isfinite(parsedSpline.tgEnd.x)
                            || !std::isfinite(parsedSpline.tgEnd.y))
                            return false;
                    }
                    addSpline();
                    *spline = std::move(parsedSpline);
                }
            }
        } else { //end not pline, start polyline
            if (!proxyEntityHasBits(*buf, bodyEndBit, 2))
                return false;
            bool asBulge = false;
            bool closed = false;
            if (!readBoundedBit(*buf, bodyEndBit, asBulge)
                || !readBoundedBit(*buf, bodyEndBit, closed))
                return false;
            std::uint32_t numVert = 0;
            if (!readTableBodyCount(version, buf, objSize, kMaxHatchItems,
                                    128, numVert))
                return false;
            if (!DRW::reserve(loop->objlist, 1))
                return false;
            DRW_DBG(" asBulge: "); DRW_DBG(asBulge); DRW_DBG(" closed: "); DRW_DBG(closed);
            DRW_DBG(" numVert: "); DRW_DBG(numVert); DRW_DBG("\n");
            std::vector<DRW_Vertex2D> vertices;
            if (!DRW::reserve(vertices, numVert))
                return false;
            for (std::uint32_t j = 0; j<numVert;++j){
                DRW_Vertex2D v;
                if (!readBoundedRawDouble(*buf, bodyEndBit, v.x)
                    || !readBoundedRawDouble(*buf, bodyEndBit, v.y)
                    || !std::isfinite(v.x) || !std::isfinite(v.y))
                    return false;
                if (asBulge
                    && (!readBoundedBitDouble(*buf, bodyEndBit, v.bulge)
                        || !std::isfinite(v.bulge)))
                    return false;
                vertices.push_back(v);
            }
            pline = std::make_shared<DRW_LWPolyline>();
            pline->flags = closed;
            for (const DRW_Vertex2D& vertex : vertices)
                pline->addVertex(vertex);
            loop->objlist.push_back(pline);
        }//end polyline
        loop->update();
        std::uint32_t boundaryHandleCount = 0;
        if (!readTableBodyCount(version, buf, objSize, kMaxHatchItems, 0,
                                boundaryHandleCount)
            || totalBoundItems > kMaxHatchItems - boundaryHandleCount)
            return false;
        looplist.push_back(loop);
        parsedBoundaryHandleCounts.push_back(boundaryHandleCount);
        totalBoundItems += boundaryHandleCount;
        DRW_DBG(" totalBoundItems: "); DRW_DBG(totalBoundItems);
    } //end read loops
    if (!buf->isGood())
        return false;
    boundaryHandleCounts = std::move(parsedBoundaryHandleCounts);
    return true;
    } catch (...) {
        return false;
    }
}

bool DRW_Hatch::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    dwgBuffer stringProbe = sourceBuf->forkIndependent();
    buf = &bodyProbe;
    dwgBuffer *sBuf = version > DRW::AC1018 ? &stringProbe : buf;
    std::uint32_t totalBoundItems = 0;
    std::vector<std::uint32_t> boundaryHandleCounts;
    bool havePixelSize = false;

    bool ret = DRW_Entity::parseDwg(
        version, buf, version > DRW::AC1018 ? &stringProbe : nullptr, bs);
    if (!ret || !buf->isGood() || !sBuf->isGood())
        return fail();
    DRW_DBG("\n***************************** parsing hatch *********************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t stringStartBit = bodyEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1018) {
        stringStartBit = currentDwgBit(sBuf);
        if (version > DRW::AC1021) {
            std::uint64_t ignoredBodyEndBit = 0;
            if (!entityBodyDataEndBit(*sBuf, version, objSize,
                                      ignoredBodyEndBit, &stringEndBit))
                return fail();
        }
    }

    if (version > DRW::AC1015) { //2004+
        if (!readBoundedHatchGradient(
                *buf, sBuf, bodyEndBit, version, isGradient, gradReserved,
                gradAngle, gradShift, singleColor, gradTint, gradName,
                gradColors, stringEndBit))
            return fail();
        DRW_DBG("\ngradient name: "); DRW_DBG(gradName.c_str()); DRW_DBG("\n");
    }
    DRW_Coord parsedBasePoint = basePoint;
    DRW_Coord parsedExtPoint;
    UTF8STRING parsedName;
    bool parsedSolid = false;
    bool parsedAssociative = false;
    if (!readBoundedBitDouble(*buf, bodyEndBit, parsedBasePoint.z)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedExtPoint)
        || !std::isfinite(parsedBasePoint.z)
        || !std::isfinite(parsedExtPoint.x)
        || !std::isfinite(parsedExtPoint.y)
        || !std::isfinite(parsedExtPoint.z))
        return fail();
    DRW_DBG("base point: "); DRW_DBGPT(parsedBasePoint.x, parsedBasePoint.y,
                                        parsedBasePoint.z);
    DRW_DBG("\nextrusion: "); DRW_DBGPT(parsedExtPoint.x, parsedExtPoint.y,
                                          parsedExtPoint.z);
    if (version > DRW::AC1018 && stringStartBit >= stringEndBit) {
        parsedName.clear();
    } else if (!readBoundedVariableText(*sBuf, stringEndBit, version,
                                        parsedName)) {
        return fail();
    }
    if (!sBuf->isGood()
        || currentDwgBit(sBuf) > stringEndBit
        || !readBoundedBit(*buf, bodyEndBit, parsedSolid)
        || !readBoundedBit(*buf, bodyEndBit, parsedAssociative))
        return fail();
    basePoint = parsedBasePoint;
    extPoint = parsedExtPoint;
    name = std::move(parsedName);
    solid = parsedSolid;
    associative = parsedAssociative;
    DRW_DBG("\nhatch pattern name: "); DRW_DBG(name.c_str()); DRW_DBG("\n");
    if (!parseDwgBoundaryData(version, buf, totalBoundItems,
                              boundaryHandleCounts, havePixelSize))
        return fail();

    std::uint16_t parsedStyle = 0;
    std::uint16_t parsedPattern = 0;
    if (!readBoundedBitShort(*buf, bodyEndBit, parsedStyle)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedPattern))
        return fail();
    hstyle = parsedStyle;
    hpattern = parsedPattern;
    DRW_DBG("\nhatch style: "); DRW_DBG(hstyle); DRW_DBG(" pattern type"); DRW_DBG(hpattern);
    if (!solid){
        double parsedAngle = 0.0;
        double parsedScale = 0.0;
        bool parsedDoubleFlag = false;
        if (!readBoundedBitDouble(*buf, bodyEndBit, parsedAngle)
            || !readBoundedBitDouble(*buf, bodyEndBit, parsedScale)
            || !readBoundedBit(*buf, bodyEndBit, parsedDoubleFlag)
            || !std::isfinite(parsedAngle)
            || !std::isfinite(parsedScale))
            return fail();
        angle = parsedAngle;
        scale = parsedScale;
        doubleflag = parsedDoubleFlag;
        std::uint32_t parsedDeflines = 0;
        if (!readTableBodyShortCount(version, buf, objSize, kMaxHatchItems, 12,
                                     parsedDeflines))
            return fail();
        deflines = static_cast<int>(parsedDeflines);
        for (std::uint32_t i = 0 ; i < parsedDeflines; ++i){
            PatternLine patternLine;
            if (!readBoundedBitDouble(*buf, bodyEndBit, patternLine.angle)
                || !readBoundedBitDouble(*buf, bodyEndBit, patternLine.baseX)
                || !readBoundedBitDouble(*buf, bodyEndBit, patternLine.baseY)
                || !readBoundedBitDouble(*buf, bodyEndBit, patternLine.offsetX)
                || !readBoundedBitDouble(*buf, bodyEndBit, patternLine.offsetY)
                || !std::isfinite(patternLine.angle)
                || !std::isfinite(patternLine.baseX)
                || !std::isfinite(patternLine.baseY)
                || !std::isfinite(patternLine.offsetX)
                || !std::isfinite(patternLine.offsetY))
                return fail();
            std::uint32_t numDashL = 0;
            if (!readTableBodyShortCount(version, buf, objSize,
                                         kMaxHatchItems, 2, numDashL)
                || !proxyEntityHasBits(
                    *buf, bodyEndBit, static_cast<std::uint64_t>(numDashL) * 2u)
                || !DRW::reserve(patternLine.dashList, numDashL))
                return fail();
            DRW_DBG("\ndef line: "); DRW_DBG(patternLine.angle); DRW_DBG(",");
            DRW_DBG(patternLine.baseX); DRW_DBG(","); DRW_DBG(patternLine.baseY);
            DRW_DBG(","); DRW_DBG(patternLine.offsetX); DRW_DBG(",");
            DRW_DBG(patternLine.offsetY);
            for (std::uint32_t i = 0 ; i < numDashL; ++i){
                double lengthL = 0.0;
                if (!readBoundedBitDouble(*buf, bodyEndBit, lengthL)
                    || !std::isfinite(lengthL))
                    return fail();
                patternLine.dashList.push_back(lengthL);
                DRW_DBG(","); DRW_DBG(lengthL);
            }
            patternLines.push_back(std::move(patternLine));
        }//end deflines
    } //end not solid

    if (havePixelSize){
        if (!readBoundedBitDouble(*buf, bodyEndBit, pixelSize)
            || !std::isfinite(pixelSize))
            return fail();
        DRW_DBG("\npixel size: "); DRW_DBG(pixelSize);
    }
    std::uint32_t numSeedPoints = 0;
    if (!readTableBodyCount(version, buf, objSize, kMaxHatchItems, 128,
                            numSeedPoints)
        || !proxyEntityHasBits(
            *buf, bodyEndBit, static_cast<std::uint64_t>(numSeedPoints) * 128u)
        || !DRW::reserve(seedPoints, numSeedPoints))
        return fail();
    DRW_DBG("\nnum Seed Points  "); DRW_DBG(numSeedPoints);
    for (std::uint32_t i = 0 ; i < numSeedPoints; ++i){
        DRW_Coord seedPt;
        if (!readBounded2RawDouble(*buf, bodyEndBit, seedPt)
            || !std::isfinite(seedPt.x)
            || !std::isfinite(seedPt.y))
            return fail();
        DRW_DBG("\n  "); DRW_DBG(seedPt.x); DRW_DBG(","); DRW_DBG(seedPt.y);
        seedPoints.push_back(seedPt);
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

    if (!dwgHatchInternal::readBoundaryHandles(
            handleProbe, handleEndBit, handle, boundaryHandleCounts,
            looplist))
        return fail();
    DRW_DBG("Remaining bytes: "); DRW_DBG(handleProbe.numRemainingBytes()); DRW_DBG("\n");
//    RS crc;   //RS */
    if (!handleProbe.isGood())
        return fail();
    *sourceBuf = handleProbe;
    return true;
}

void DRW_Hatch::encodeDwgGradientData(DRW::Version version, dwgBufferW *buf,
                                      dwgBufferW *strBuf) const {
    if (version <= DRW::AC1015)
        return;

    dwgBufferW *sb = strBuf ? strBuf : buf;
    buf->putBitLong(isGradient);
    buf->putBitLong(gradReserved);
    buf->putBitDouble(gradAngle);
    buf->putBitDouble(gradShift);
    buf->putBitLong(singleColor);
    buf->putBitDouble(gradTint);
    buf->putBitLong(static_cast<std::int32_t>(gradColors.size()));
    for (const GradientStop &stop : gradColors) {
      buf->putBitDouble(stop.value);
      if (stop.hasOpaqueDwgCmcRaw()) {
        const std::uint8_t flags = stop.opaqueDwgCmcFlags();
        buf->putBitShort(stop.opaqueDwgCmcIndex());
        buf->putBitLong(stop.opaqueDwgCmcPackedColor());
        buf->putRawChar8(flags);
        if (flags & 0x01u)
          sb->putVariableText(version, stop.colorName);
        if (flags & 0x02u)
          sb->putVariableText(version, stop.colorBookName);
        continue;
      }
      const bool isRgb = stop.rgb >= 0;
      const std::uint8_t method = stop.colorMethod != 0 ? stop.colorMethod
          : isRgb ? 0xC2u : stop.aciColor == 256 ? 0xC0u : 0xC3u;
      const std::uint16_t colorIndex = method == 0xC0u ? 256u
          : method == 0xC1u || method == 0xC2u ? 0u
          : static_cast<std::uint16_t>(stop.aciColor);
      const std::int32_t rgb24 = method == 0xC2u ? stop.rgb : -1;
      buf->putCmColor(version, method,
                      colorIndex, rgb24, stop.colorName,
                      stop.colorBookName, sb);
    }
    sb->putVariableText(version, gradName);
}

bool DRW_Hatch::encodeDwgBoundaryData(DRW::Version version, dwgBufferW *buf,
                                      bool includePixelSize) const {
  buf->putBitLong(static_cast<std::int32_t>(looplist.size()));

  for (const auto &lp : looplist) {
    buf->putBitLong(includePixelSize ? lp->type : lp->type & ~4);

    if (!(lp->type & 2)) {
      buf->putBitLong(static_cast<std::int32_t>(lp->objlist.size()));
      for (const auto &seg : lp->objlist) {
        // DRW_Ellipse derives from DRW_Line; preserve its edge type and fields.
        if (const auto *el =
                       (seg && seg->eType == DRW::ELLIPSE
                            ? dynamic_cast<const DRW_Ellipse *>(seg.get()) : nullptr)) {
          buf->putRawChar8(3); // ellipse arc
          buf->put2RawDouble(el->basePoint);
          buf->put2RawDouble(el->secPoint);
          buf->putBitDouble(el->ratio);
          buf->putBitDouble(el->staparam);
          buf->putBitDouble(el->endparam);
          buf->putBit(static_cast<std::uint8_t>(el->isccw));
        } else if (const auto *ln = seg && seg->eType == DRW::LINE
                              ? dynamic_cast<const DRW_Line *>(seg.get()) : nullptr) {
          buf->putRawChar8(1); // line
          buf->put2RawDouble(ln->basePoint);
          buf->put2RawDouble(ln->secPoint);
        } else if (const auto *arc = seg && seg->eType == DRW::ARC
                               ? dynamic_cast<const DRW_Arc *>(seg.get()) : nullptr) {
          buf->putRawChar8(2); // circular arc
          buf->put2RawDouble(arc->basePoint);
          buf->putBitDouble(arc->radious);
          buf->putBitDouble(arc->staangle);
          buf->putBitDouble(arc->endangle);
          buf->putBit(static_cast<std::uint8_t>(arc->isccw));
        } else if (const auto *sp =
                       (seg && seg->eType == DRW::SPLINE
                            ? dynamic_cast<const DRW_Spline *>(seg.get()) : nullptr)) {
          buf->putRawChar8(4); // spline
          buf->putBitLong(sp->degree);
          const bool hasCanonicalWeights = !sp->weightlist.empty();
          const bool isRational = (sp->flags & 4) != 0 || hasCanonicalWeights;
          bool isPeriodic = (sp->flags & 2) != 0;
          buf->putBit(static_cast<std::uint8_t>(isRational));
          buf->putBit(static_cast<std::uint8_t>(isPeriodic));
          buf->putBitLong(static_cast<std::int32_t>(sp->knotslist.size()));
          buf->putBitLong(static_cast<std::int32_t>(sp->controllist.size()));
          for (double k : sp->knotslist)
            buf->putBitDouble(k);
          for (std::size_t i = 0; i < sp->controllist.size(); ++i) {
            const auto &cp = sp->controllist[i];
            DRW_Coord c2{cp->x, cp->y, 0.0};
            buf->put2RawDouble(c2);
            if (isRational) {
              // The canonical vector is authoritative when
              // present. Retain the historical control-Z source
              // for flag-marked rational splines created by
              // existing 2D callers that predate weightlist.
              const double weight =
                  hasCanonicalWeights ? sp->weightlist[i] : cp->z;
              buf->putBitDouble(weight);
            }
          }
          if (version > DRW::AC1021) {
            buf->putBitLong(static_cast<std::int32_t>(sp->fitlist.size()));
            for (const auto &fp : sp->fitlist) {
              DRW_Coord f2{fp->x, fp->y, 0.0};
              buf->put2RawDouble(f2);
            }
            buf->put2RawDouble(sp->tgStart);
            buf->put2RawDouble(sp->tgEnd);
          }
        } else {
          return false;
        }
      }
    } else {
      const DRW_LWPolyline *pl = nullptr;
      if (!lp->objlist.empty())
        pl = dynamic_cast<const DRW_LWPolyline *>(lp->objlist[0].get());
      if (!pl)
        return false;

      bool asBulge = false;
      for (const auto &v : pl->vertlist)
        if (v->bulge != 0.0) {
          asBulge = true;
          break;
        }

      buf->putBit(static_cast<std::uint8_t>(asBulge));
      buf->putBit(static_cast<std::uint8_t>(pl->flags & 1));
      buf->putBitLong(static_cast<std::int32_t>(pl->vertlist.size()));
      for (const auto &v : pl->vertlist) {
        buf->putRawDouble(v->x);
        buf->putRawDouble(v->y);
        if (asBulge)
          buf->putBitDouble(v->bulge);
      }
    }

    buf->putBitLong(static_cast<std::int32_t>(lp->m_boundaryHandles.size()));
  }

  return true;
}

bool DRW_Hatch::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs, dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [&](dwgBufferW *body, dwgBufferW *strings, dwgBufferW *handles) {
            if (!validateDwgHatchData(*this, version))
                return false;
            oType = 78;  // HATCH class id — see dwgreader.cpp:1380
            if (!encodeDwgCommon(version, body)) return false;

            dwgBufferW *sb = strings ? strings : body;
            encodeDwgGradientData(version, body, sb);

            body->putBitDouble(basePoint.z);            // BD: elevation
            body->put3BitDouble(extPoint);              // 3BD: extrusion (NOT BE-style for HATCH)
            sb->putVariableText(version, name);        // TV: hatch pattern name
            body->putBit(static_cast<std::uint8_t>(solid));
            body->putBit(static_cast<std::uint8_t>(associative));
            if (!encodeDwgBoundaryData(version, body, true)) return false;

            body->putBitShort(static_cast<std::uint16_t>(hstyle));
            body->putBitShort(static_cast<std::uint16_t>(hpattern));

            if (!solid) {
                body->putBitDouble(angle);
                body->putBitDouble(scale);
                body->putBit(static_cast<std::uint8_t>(doubleflag));
                body->putBitShort(static_cast<std::uint16_t>(patternLines.size()));
                for (const PatternLine& patternLine : patternLines) {
                    body->putBitDouble(patternLine.angle);
                    body->putBitDouble(patternLine.baseX);
                    body->putBitDouble(patternLine.baseY);
                    body->putBitDouble(patternLine.offsetX);
                    body->putBitDouble(patternLine.offsetY);
                    body->putBitShort(static_cast<std::uint16_t>(patternLine.dashList.size()));
                    for (double dash : patternLine.dashList)
                        body->putBitDouble(dash);
                }
            }

            bool havePixelSize = false;
            for (const auto& lp : looplist)
                havePixelSize = havePixelSize || (lp && ((lp->type & 4) != 0));
            if (havePixelSize)
                body->putBitDouble(pixelSize);

            body->putBitLong(static_cast<std::int32_t>(seedPoints.size()));
            for (const auto& sp : seedPoints) {
                body->putRawDouble(sp.x);
                body->putRawDouble(sp.y);
            }

            if (!encodeDwgEntHandle(version, body, handles)) return false;
            return writeDwgHatchBoundaryHandles(looplist, body, handles);
    });
}

bool DRW_Spline::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    const auto assignPointComponent = [&reader](
        std::vector<std::shared_ptr<DRW_Coord>>& points,
        std::shared_ptr<DxfPointComponentCursor>& cursor,
        int component, bool countSeen, std::int32_t expectedCount) {
        std::shared_ptr<DxfPointComponentCursor> newCursor;
        DxfPointComponentCursor* cursorValue = cursor.get();
        if (cursorValue == nullptr) {
            try {
                newCursor = std::make_shared<DxfPointComponentCursor>();
            } catch (...) {
                return false;
            }
            cursorValue = newCursor.get();
        }
        std::size_t* componentCount = component == 0 ? &cursorValue->x
            : component == 1 ? &cursorValue->y : &cursorValue->z;
        if (*componentCount >= static_cast<std::size_t>(kMaxDxfItems)
            || (countSeen
                && *componentCount
                    >= static_cast<std::size_t>(expectedCount)))
            return false;
        if (*componentCount > points.size())
            return false;

        const std::size_t index = *componentCount;
        std::shared_ptr<DRW_Coord> point;
        if (index == points.size() || !points[index]) {
            point = makeCoordNoThrow();
            if (!point)
                return false;
            if (index == points.size()) {
                if (!DRW::reserve(points, static_cast<int>(index + 1u)))
                    return false;
                points.push_back(point);
            } else {
                points[index] = point;
            }
        } else {
            point = points[index];
        }

        const double value = reader->getDouble();
        if (component == 0)
            point->x = value;
        else if (component == 1)
            point->y = value;
        else
            point->z = value;
        ++*componentCount;
        if (newCursor)
            cursor = std::move(newCursor);
        return true;
    };

    switch (code) {
    case 210:
        normalVec.x = reader->getDouble();
        break;
    case 220:
        normalVec.y = reader->getDouble();
        break;
    case 230:
        normalVec.z = reader->getDouble();
        break;
    case 12:
        tgStart.x = reader->getDouble();
        break;
    case 22:
        tgStart.y = reader->getDouble();
        break;
    case 32:
        tgStart.z = reader->getDouble();
        break;
    case 13:
        tgEnd.x = reader->getDouble();
        break;
    case 23:
        tgEnd.y = reader->getDouble();
        break;
    case 33:
        tgEnd.z = reader->getDouble();
        break;
    case 70:
        flags = reader->getInt32();
        break;
    case 71:
        degree = reader->getInt32();
        if (!isValidCount(degree, kMaxDxfDegree) || degree == 0)
            return false;
        m_dxfDegreeSeen = true;
        break;
    case 72:
        if (m_dxfKnotCountSeen)
            return false;
        nknots = reader->getInt32();
        if (!isValidCount(nknots, std::numeric_limits<std::int16_t>::max()))
            return false;
        m_dxfKnotCountSeen = true;
        break;
    case 73:
        if (m_dxfControlCountSeen)
            return false;
        ncontrol = reader->getInt32();
        if (!isValidCount(ncontrol, std::numeric_limits<std::int16_t>::max()))
            return false;
        m_dxfControlCountSeen = true;
        break;
    case 74:
        if (m_dxfFitCountSeen)
            return false;
        nfit = reader->getInt32();
        if (!isValidCount(nfit, std::numeric_limits<std::int16_t>::max()))
            return false;
        m_dxfFitCountSeen = true;
        break;
    case 42:
        tolknot = reader->getDouble();
        break;
    case 43:
        tolcontrol = reader->getDouble();
        break;
    case 44:
        tolfit = reader->getDouble();
        break;
    case 10:
        if (!assignPointComponent(controllist, m_dxfControlPointCursor,
                                  0, m_dxfControlCountSeen,
                                  ncontrol))
            return false;
        break;
    case 20:
        if (!assignPointComponent(controllist, m_dxfControlPointCursor,
                                  1, m_dxfControlCountSeen,
                                  ncontrol))
            return false;
        break;
    case 30:
        if (!assignPointComponent(controllist, m_dxfControlPointCursor,
                                  2, m_dxfControlCountSeen,
                                  ncontrol))
            return false;
        break;
    case 11:
        if (!assignPointComponent(fitlist, m_dxfFitPointCursor, 0,
                                  m_dxfFitCountSeen, nfit))
            return false;
        break;
    case 21:
        if (!assignPointComponent(fitlist, m_dxfFitPointCursor, 1,
                                  m_dxfFitCountSeen, nfit))
            return false;
        break;
    case 31:
        if (!assignPointComponent(fitlist, m_dxfFitPointCursor, 2,
                                  m_dxfFitCountSeen, nfit))
            return false;
        break;
    case 40:
        if (knotslist.size() >= static_cast<std::size_t>(kMaxDxfItems)
            || (m_dxfKnotCountSeen
                && knotslist.size() >= static_cast<std::size_t>(nknots)))
            return false;
        try {
            knotslist.push_back(reader->getDouble());
        } catch (...) {
            return false;
        }
        break;
    case 41:
        if (weightlist.size() >= static_cast<std::size_t>(kMaxDxfItems)
            || (m_dxfControlCountSeen
                && weightlist.size() >= static_cast<std::size_t>(ncontrol)))
            return false;
        try {
            weightlist.push_back(reader->getDouble());
        } catch (...) {
            return false;
        }
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }

    return true;
}

bool DRW_Spline::validateDxf() const {
    if (flags > std::numeric_limits<std::int16_t>::max())
        return false;
    // R2013+ DWG fit splines can select chord, square-root-chord, or uniform
    // knot parameterization. DXF's AcDbSpline group-code contract has no field
    // for that selector; only chord is the documented default. Emitting a
    // different selection as fit points alone would silently change the curve
    // when a DXF consumer rebuilds it.
    if (m_scenario == 2
        && (m_splineFlags1
            & (kSplineFlagMethodFitPoints | kSplineFlagUseKnotParameter))
            == (kSplineFlagMethodFitPoints | kSplineFlagUseKnotParameter)
        && m_knotParam != 0)
        return false;
    if (m_dxfKnotCountSeen
        && knotslist.size() != static_cast<std::size_t>(nknots))
        return false;
    if (m_dxfControlCountSeen
        && controllist.size() != static_cast<std::size_t>(ncontrol))
        return false;
    if (m_dxfFitCountSeen
        && fitlist.size() != static_cast<std::size_t>(nfit))
        return false;
    const bool controlComponentsObserved = m_dxfControlPointCursor
        && (m_dxfControlPointCursor->x != 0u
            || m_dxfControlPointCursor->y != 0u
            || m_dxfControlPointCursor->z != 0u);
    const std::size_t controlXCount = m_dxfControlPointCursor
        ? m_dxfControlPointCursor->x : 0u;
    if ((m_dxfControlCountSeen || controlComponentsObserved)
        && controlXCount != controllist.size())
        return false;
    const bool fitComponentsObserved = m_dxfFitPointCursor
        && (m_dxfFitPointCursor->x != 0u
            || m_dxfFitPointCursor->y != 0u
            || m_dxfFitPointCursor->z != 0u);
    const std::size_t fitXCount = m_dxfFitPointCursor
        ? m_dxfFitPointCursor->x : 0u;
    if ((m_dxfFitCountSeen || fitComponentsObserved)
        && fitXCount != fitlist.size())
        return false;
    if (!validatePayloadFields(/*allowMixedLists=*/true)
        || !isValidDxfControlKnotDomain(*this))
        return false;
    if (!weightlist.empty() && weightlist.size() != controllist.size())
        return false;
    // DXF group 41 may be omitted when every control-point weight is 1,
    // including when the rational flag is retained. A nonempty weight array
    // still has to describe every control point, as checked above.
    if ((flags & 0x04) != 0 && controllist.empty())
        return false;
    if (controllist.empty() && (!knotslist.empty() || !weightlist.empty()))
        return false;
    return true;
}

bool DRW_Spline::validatePayloadFields(bool allowMixedLists) const {
    // AutoCAD 2013+ fit spline flags include bits 32 and 1024.
    if (!isValidSplinePayloadData(*this))
        return false;

    // The DWG body has disjoint control-point and fit-point scenarios.  When
    // both lists are present, the encoder selects control points and would
    // silently discard the fit points, so reject that lossy representation.
    if (!allowMixedLists && !fitlist.empty() && !controllist.empty())
        return false;
    if (!fitlist.empty() && !controllist.empty())
        return isValidControlSplineLayout(
                   degree, static_cast<std::int32_t>(knotslist.size()),
                   static_cast<std::int32_t>(controllist.size()))
            && isValidFitSplineLayout(
                   degree, static_cast<std::int32_t>(fitlist.size()));
    if (!fitlist.empty())
        return isValidFitSplineLayout(
            degree, static_cast<std::int32_t>(fitlist.size()));
    return isValidControlSplineLayout(
        degree, static_cast<std::int32_t>(knotslist.size()),
        static_cast<std::int32_t>(controllist.size()));
}

bool DRW_Spline::validateHatchBoundaryDxf() const {
    if (!isValidSplinePayloadData(*this)
        || (!weightlist.empty() && weightlist.size() != controllist.size()))
        return false;
    // HATCH fit data are auxiliary when a complete control/knot definition
    // exists; a single auxiliary fit point does not invalidate that curve.
    // With no controls, retain the existing fit-only structural contract.
    if (controllist.empty())
        return isValidFitSplineLayout(
            degree, static_cast<std::int32_t>(fitlist.size()));
    return isValidDxfControlKnotDomain(*this);
}

bool DRW_Helix::validateDxf() const {
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    return DRW_Spline::validateDxf()
        && finite(axisBasePt) && finite(startPt) && finite(axisVector)
        && std::isfinite(radius) && std::isfinite(turns)
        && std::isfinite(turnHeight) && constraintType <= 2;
}

bool DRW_Helix::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    if (code == 100) {
        const std::string_view subclass = reader->getStringView();
        m_parsingHelixSubclass = (subclass == "AcDbHelix");
        return true;
    }

    if (!m_parsingHelixSubclass)
        return DRW_Spline::parseCode(code, reader);

    switch (code) {
    case 90:
        m_majorVersion = reader->getInt32();
        break;
    case 91:
        m_maintVersion = reader->getInt32();
        break;
    case 10:
        axisBasePt.x = reader->getDouble();
        break;
    case 20:
        axisBasePt.y = reader->getDouble();
        break;
    case 30:
        axisBasePt.z = reader->getDouble();
        break;
    case 11:
        startPt.x = reader->getDouble();
        break;
    case 21:
        startPt.y = reader->getDouble();
        break;
    case 31:
        startPt.z = reader->getDouble();
        break;
    case 12:
        axisVector.x = reader->getDouble();
        break;
    case 22:
        axisVector.y = reader->getDouble();
        break;
    case 32:
        axisVector.z = reader->getDouble();
        break;
    case 40:
        radius = reader->getDouble();
        break;
    case 41:
        turns = reader->getDouble();
        break;
    case 42:
        turnHeight = reader->getDouble();
        break;
    case 290:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, 1, value))
                return false;
            handedness = value != 0;
        }
        break;
    case 280:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, 2, value))
                return false;
            constraintType = static_cast<std::uint8_t>(value);
        }
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }

    return true;
}

void DRW_Spline::resetDwgState() {
    DRW_Entity::reset();
    normalVec = DRW_Coord{0.0, 0.0, 0.0};
    tgStart = DRW_Coord{0.0, 0.0, 0.0};
    tgEnd = DRW_Coord{0.0, 0.0, 0.0};
    flags = 0;
    degree = 0;
    m_scenario = 0;
    m_splineFlags1 = 0;
    m_knotParam = 15;
    nknots = 0;
    ncontrol = 0;
    nfit = 0;
    tolknot = 0.0000001;
    tolcontrol = 0.0000001;
    tolfit = 0.0000001;
    knotslist.clear();
    weightlist.clear();
    controllist.clear();
    fitlist.clear();
    m_dxfControlPointCursor.reset();
    m_dxfFitPointCursor.reset();
    m_dxfDegreeSeen = false;
    m_dxfKnotCountSeen = false;
    m_dxfControlCountSeen = false;
    m_dxfFitCountSeen = false;
}

bool DRW_Spline::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    if (!parseDwgSplineBody(version, buf))
        return fail();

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
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_Spline::parseDwgSplineBody(DRW::Version version, dwgBuffer *buf){
    try {
    DRW_DBG("\n***************************** parsing spline *********************************************\n");
    if (buf == nullptr || !buf->isGood())
        return false;
    std::uint8_t weight = 0; // RLZ ??? flags, weight, code 70, bit 4 (16)
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t controlBits = 0;

    std::int32_t scenario = 0;
    if (!readBoundedBitLong(*buf, bodyEndBit, scenario))
        return false;
    m_scenario = scenario;
    DRW_DBG("scenario: "); DRW_DBG(scenario);
    if (version > DRW::AC1024) {
        std::int32_t splFlag1 = 0;
        std::int32_t knotParam = 0;
        if (!readBoundedBitLong(*buf, bodyEndBit, splFlag1)
            || !readBoundedBitLong(*buf, bodyEndBit, knotParam))
            return false;
        m_splineFlags1 = splFlag1;
        m_knotParam = knotParam;
        if (knotParam == kSplineKnotParamCustom || !(splFlag1 & kSplineFlagUseKnotParameter)) {
            scenario = 1;
        } else if (splFlag1 & kSplineFlagMethodFitPoints) {
            scenario = 2;
        }
        m_scenario = scenario;
        DRW_DBG(" 2013 splFlag1: "); DRW_DBG(splFlag1);
        DRW_DBG(" 2013 knotParam: "); DRW_DBG(knotParam);
//        DRW_DBG("unk bit: "); DRW_DBG(buf->getBit());
    }
    if (!readBoundedBitLong(*buf, bodyEndBit, degree))
        return false;
    DRW_DBG(" degree: "); DRW_DBG(degree); DRW_DBG("\n");
    if (!isValidSplineDegree(degree)) {
        DRW_DBG("\ndwg Spline, invalid degree "); DRW_DBG(degree); DRW_DBG("\n");
        return false;
    }
    if (scenario == 2) {
        flags = 0;
        if (m_splineFlags1 & kSplineFlagClosed)
            flags |= 1;
        if (!readBoundedBitDouble(*buf, bodyEndBit, tolfit)
            || !readBoundedBitCoord(*buf, bodyEndBit, tgStart)
            || !readBoundedBitCoord(*buf, bodyEndBit, tgEnd))
            return false;
        DRW_DBG("flags: "); DRW_DBG(flags); DRW_DBG(" tolfit: "); DRW_DBG(tolfit);
        DRW_DBG(" Start Tangent: "); DRW_DBGPT(tgStart.x, tgStart.y, tgStart.z);
        DRW_DBG("\nEnd Tangent: "); DRW_DBGPT(tgEnd.x, tgEnd.y, tgEnd.z);
        std::uint32_t parsedFitCount = 0;
        if (!readTableBodyCount(version, buf, objSize, kMaxSplineItems, 6,
                                parsedFitCount)) {
            return false;
        }
        nfit = static_cast<std::int32_t>(parsedFitCount);
        if (!isValidFitSplineLayout(degree, nfit)) {
            DRW_DBG("\ndwg Spline, invalid fit layout degree/count: ");
            DRW_DBG(degree); DRW_DBG("/"); DRW_DBG(nfit); DRW_DBG("\n");
            return false;
        }
        DRW_DBG("\nnumber of fit points: "); DRW_DBG(nfit);
    } else if (scenario == 1) {
        flags = 0;
        bool rational = false;
        bool closed = false;
        bool periodic = false;
        if (!readBoundedBit(*buf, bodyEndBit, rational)
            || !readBoundedBit(*buf, bodyEndBit, closed)
            || !readBoundedBit(*buf, bodyEndBit, periodic)
            || !readBoundedBitDouble(*buf, bodyEndBit, tolknot)
            || !readBoundedBitDouble(*buf, bodyEndBit, tolcontrol))
            return false;
        flags |= rational ? 4 : 0;
        flags |= closed ? 1 : 0;
        flags |= periodic ? 2 : 0;
        DRW_DBG("flags: "); DRW_DBG(flags); DRW_DBG(" knot tolerance: "); DRW_DBG(tolknot);
        DRW_DBG(" control point tolerance: "); DRW_DBG(tolcontrol);
        std::uint32_t parsedKnotCount = 0;
        if (!readTableBodyCount(version, buf, objSize, kMaxSplineItems, 2,
                                parsedKnotCount)) {
            return false;
        }
        nknots = static_cast<std::int32_t>(parsedKnotCount);
        std::uint32_t parsedControlCount = 0;
        if (!readTableBodyCount(version, buf, objSize, kMaxSplineItems, 6,
                                parsedControlCount)) {
            return false;
        }
        ncontrol = static_cast<std::int32_t>(parsedControlCount);
        if (!isValidControlSplineLayout(degree, nknots, ncontrol)) {
            DRW_DBG("\ndwg Spline, invalid control layout degree/knots/control: ");
            DRW_DBG(degree); DRW_DBG("/"); DRW_DBG(nknots); DRW_DBG("/");
            DRW_DBG(ncontrol); DRW_DBG("\n");
            return false;
        }
        bool hasWeights = false;
        if (!readBoundedBit(*buf, bodyEndBit, hasWeights))
            return false;
        weight = hasWeights ? 1 : 0;
        // DXF SPLINE group-70 bit 4 (0x04) means rational. Bit 16 (0x10)
        // means linear and also implies planar; it is not the DWG weight flag.
        if (weight) flags |= 0x04;
        if (!dwgSafety::multiply(static_cast<std::uint64_t>(ncontrol),
                                 weight ? 8u : 6u, controlBits))
            return false;
        if (!proxyEntityHasBits(*buf, bodyEndBit, controlBits)) {
            return false;
        }
        DRW_DBG("\nnum of knots: "); DRW_DBG(nknots); DRW_DBG(" num of control pt: ");
        DRW_DBG(ncontrol); DRW_DBG(" weight bit: "); DRW_DBG(weight);
    } else {
        DRW_DBG("\ndwg Spline, unknown scenario "); DRW_DBG(scenario);
        DRW_DBG(" (expected 1 or 2)\n");
        return false; //RLZ: from doc only 1 or 2 are ok ?
    }

    std::vector<double> parsedKnots;
    std::vector<double> parsedWeights;
    std::vector<std::shared_ptr<DRW_Coord>> parsedControls;
    std::vector<std::shared_ptr<DRW_Coord>> parsedFits;
    std::uint64_t knotBits = 0;
    std::uint64_t fitBits = 0;
    std::uint64_t requiredBits = 0;
    if (!dwgSafety::multiply(static_cast<std::uint64_t>(nknots), 2,
                             knotBits)
        || !dwgSafety::multiply(static_cast<std::uint64_t>(nfit), 6,
                                fitBits)
        || !dwgSafety::add(knotBits, controlBits, requiredBits)
        || !dwgSafety::add(requiredBits, fitBits, requiredBits)
        || !proxyEntityHasBits(*buf, bodyEndBit, requiredBits)) {
        return false;
    }
    if (!DRW::reserve(parsedKnots, nknots)) {
        return false;
    }
    for (std::int32_t i= 0; i<nknots; ++i){
        double knot = 0.0;
        if (!readBoundedBitDouble(*buf, bodyEndBit, knot)
            || !std::isfinite(knot))
            return false;
        parsedKnots.push_back(knot);
    }
    if (!DRW::reserve(parsedControls, ncontrol)) {
        return false;
    }
    if (weight && !DRW::reserve(parsedWeights, ncontrol)) {
        return false;
    }
    for (std::int32_t i= 0; i<ncontrol; ++i){
        DRW_Coord control;
        if (!readBoundedBitCoord(*buf, bodyEndBit, control)
            || !std::isfinite(control.x)
            || !std::isfinite(control.y)
            || !std::isfinite(control.z))
            return false;
        parsedControls.push_back(std::make_shared<DRW_Coord>(control));
        if (weight) {
            //per-control-point weight; required for hyperbola/parabola
            //conic detection in consumers (e.g. LibreCAD addSpline)
            double w = 0.0; //RLZ Warning: D (BD or RD)
            if (!readBoundedBitDouble(*buf, bodyEndBit, w)
                || !std::isfinite(w))
                return false;
            parsedWeights.push_back(w);
            DRW_DBG("\n w: "); DRW_DBG(w);
        }
    }
    if (!DRW::reserve(parsedFits, nfit)) {
        return false;
    }
    for (std::int32_t i= 0; i<nfit; ++i) {
        DRW_Coord fit;
        if (!readBoundedBitCoord(*buf, bodyEndBit, fit)
            || !std::isfinite(fit.x)
            || !std::isfinite(fit.y)
            || !std::isfinite(fit.z))
            return false;
        parsedFits.push_back(std::make_shared<DRW_Coord>(fit));
    }

    DRW_Coord parsedNormal;
    const bool hasPlanarControls = scenario == 1
        && deriveSplinePlaneNormal(parsedControls, nullptr, nullptr,
                                   parsedNormal);
    const bool hasPlanarFitPoints = scenario == 2
        && deriveSplinePlaneNormal(parsedFits, &tgStart, &tgEnd,
                                   parsedNormal);
    if (hasPlanarControls || hasPlanarFitPoints) {
        flags |= 0x08;
        normalVec = parsedNormal;
    }

    if (DRW_DBGGL == DRW_dbg::Level::Debug) {
        DRW_DBG("\nknots list: ");
        for (auto const& v: parsedKnots) {
            DRW_DBG("\n"); DRW_DBG(v);
        }
        DRW_DBG("\ncontrol point list: ");
        for (auto const& v: parsedControls) {
            DRW_DBG("\n"); DRW_DBGPT(v->x, v->y, v->z);
        }
        DRW_DBG("\nfit point list: ");
        for (auto const& v: parsedFits) {
            DRW_DBG("\n"); DRW_DBGPT(v->x, v->y, v->z);
        }
    }

    if (!buf->isGood())
        return false;
    knotslist = std::move(parsedKnots);
    weightlist = std::move(parsedWeights);
    controllist = std::move(parsedControls);
    fitlist = std::move(parsedFits);
    return true;
    } catch (...) {
        return false;
    }
}
