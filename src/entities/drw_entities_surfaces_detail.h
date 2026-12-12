#ifndef DRW_ENTITIES_SURFACES_DETAIL_H
#define DRW_ENTITIES_SURFACES_DETAIL_H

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
constexpr std::uint16_t kMaxLoftedSurfaceModelerFormatVersion = 3;
}

namespace {
struct SurfaceDwgPayloadInfo {
    bool acisEmpty = false;
    int acisVersion = 0;
    int modelerFormatVersion = 0;
    int uIsolines = 0;
    int vIsolines = 0;
    bool revolvedFieldsValid = false;
    std::uint32_t revolvedClassId = 0;
    std::uint32_t revolvedId = 0;
    DRW_Coord revolvedAxisPoint;
    DRW_Coord revolvedAxisVector;
    double revolvedAngle = 0.0;
    double revolvedStartAngle = 0.0;
    std::array<double, DRW_RevolvedSurface::kTransformSize> revolvedTransform{};
    double revolvedDraftAngle = 0.0;
    double revolvedDraftStartDistance = 0.0;
    double revolvedDraftEndDistance = 0.0;
    double revolvedTwistAngle = 0.0;
    bool revolvedSolid = false;
    bool revolvedCloseToAxis = false;
    bool extrudedFieldsValid = false;
    DRW_Coord extrudedSweepVector;
    std::array<double, DRW_ExtrudedSurface::kTransformSize>
        extrudedTransform{};
    std::array<double, DRW_ExtrudedSurface::kTransformSize>
        extrudedSweepEntityTransform{};
    std::array<double, DRW_ExtrudedSurface::kTransformSize>
        extrudedPathEntityTransform{};
    double extrudedDraftAngle = 0.0;
    double extrudedDraftStartDistance = 0.0;
    double extrudedDraftEndDistance = 0.0;
    double extrudedTwistAngle = 0.0;
    double extrudedScaleFactor = 0.0;
    double extrudedAlignAngle = 0.0;
    bool extrudedSolid = false;
    std::int32_t extrudedSweepAlignmentFlags = 0;
    std::int32_t extrudedPathFlags = 0;
    bool extrudedAlignStart = false;
    bool extrudedBank = false;
    bool extrudedBasePointSet = false;
    bool extrudedSweepEntityTransformComputed = false;
    bool extrudedPathEntityTransformComputed = false;
    DRW_Coord extrudedReferenceVector;
    bool sweptFieldsValid = false;
    std::uint32_t sweptClassVersion = 0;
    std::uint32_t sweptEntityId = 0;
    std::vector<std::uint8_t> sweptData;
    std::uint32_t sweptPathEntityId = 0;
    std::vector<std::uint8_t> sweptPathData;
    std::array<double, DRW_SweptSurface::kTransformSize>
        sweptEntityTransform{};
    std::array<double, DRW_SweptSurface::kTransformSize>
        sweptPathEntityTransform{};
    double sweptDraftAngle = 0.0;
    double sweptDraftStartDistance = 0.0;
    double sweptDraftEndDistance = 0.0;
    double sweptTwistAngle = 0.0;
    double sweptScaleFactor = 1.0;
    double sweptAlignAngle = 0.0;
    std::array<double, DRW_SweptSurface::kTransformSize>
        sweptEntityTransformed{};
    std::array<double, DRW_SweptSurface::kTransformSize>
        sweptPathEntityTransformed{};
    bool sweptSolid = false;
    std::int32_t sweptAlignmentFlags = 0;
    std::int32_t sweptPathFlags = 0;
    bool sweptAlignStart = false;
    bool sweptBank = false;
    bool sweptBasePointSet = false;
    bool sweptEntityTransformComputed = false;
    bool sweptPathEntityTransformComputed = false;
    DRW_Coord sweptReferenceVector;
    bool loftedFieldsValid = false;
    std::array<double, DRW_LoftedSurface::kTransformSize>
        loftedEntityTransform{};
    std::int32_t loftedPlaneNormalLoftingType = 0;
    double loftedStartDraftAngle = 0.0;
    double loftedEndDraftAngle = 0.0;
    double loftedStartDraftMagnitude = 0.0;
    double loftedEndDraftMagnitude = 0.0;
    bool loftedArcLengthParameterization = false;
    bool loftedNoTwist = true;
    bool loftedAlignDirection = true;
    bool loftedSimpleSurfaces = true;
    bool loftedClosedSurfaces = false;
    bool loftedSolid = false;
    bool loftedRuledSurface = false;
    bool loftedVirtualGuide = false;
    std::int32_t loftedNumCrossSections = 0;
    std::int32_t loftedNumGuideCurves = 0;
    bool nurbsFieldsValid = false;
    std::uint16_t nurbsShort170 = 0;
    bool nurbsCvHullDisplay = false;
    DRW_Coord nurbsUvec1;
    DRW_Coord nurbsVvec1;
    DRW_Coord nurbsUvec2;
    DRW_Coord nurbsVvec2;
};
}

namespace {
DRW_Coord inverseTransformOcsCoordinate(DRW_Coord normal,
                                        const DRW_Coord& coordinate);
}

namespace {
template <typename T>
bool finiteSurfaceMatrix(const T& values);
}

namespace {
bool decodeHexBytes(std::string_view hex, std::vector<std::uint8_t>& out);
}

namespace {
std::uint64_t surfaceDwgBit(const dwgBuffer& buffer);
}

namespace {
bool surfaceDwgHasBits(const dwgBuffer& buffer, std::uint64_t endBit,
                       std::uint64_t count);
}

namespace {
bool surfaceDwgReadBit(dwgBuffer& buffer, std::uint64_t endBit,
                       std::uint8_t& value);
}

namespace {
bool surfaceDwgReadRawChar(dwgBuffer& buffer, std::uint64_t endBit,
                           std::uint8_t& value);
}

namespace {
bool surfaceDwgReadRawChar(dwgBuffer& buffer, std::uint64_t endBit);
}

namespace {
bool surfaceDwgReadBitShort(dwgBuffer& buffer, std::uint64_t endBit,
                            std::uint16_t& value);
}

namespace {
bool surfaceDwgReadBitLong(dwgBuffer& buffer, std::uint64_t endBit,
                           std::int32_t& value);
}

namespace {
bool surfaceDwgReadDouble(dwgBuffer& buffer, std::uint64_t endBit,
                          double& value);
}

namespace {
bool surfaceDwgReadDouble(dwgBuffer& buffer, std::uint64_t endBit);
}

namespace {
bool surfaceDwgRead3BitDouble(dwgBuffer& buffer, std::uint64_t endBit);
}

namespace {
bool surfaceDwgRead3BitDouble(dwgBuffer& buffer, std::uint64_t endBit,
                              DRW_Coord& value);
}

namespace {
bool surfaceDwgSkipBytes(dwgBuffer& buffer, std::uint64_t endBit,
                         std::uint64_t count);
}

namespace {
bool surfaceDwgReadBytes(dwgBuffer& buffer, std::uint64_t endBit,
                         std::int32_t count, std::size_t maxCount,
                         std::vector<std::uint8_t>& data);
}

namespace {
std::uint8_t surfaceDwgPeekByte(const std::vector<std::uint8_t>& data,
                                std::size_t index, std::uint8_t bit);
}

namespace {
std::size_t surfaceDwgFindMarker(const std::vector<std::uint8_t>& data,
                                 std::size_t start, std::uint8_t bit,
                                 const std::uint8_t* marker,
                                 std::size_t markerSize);
}

namespace {
bool surfaceDwgSkipAcis(dwgBuffer& buffer, const std::vector<std::uint8_t>& data,
                        std::uint64_t endBit, bool& acisEmpty, int& acisVersion);
}

namespace {
bool surfaceDwgSkipWire(dwgBuffer& buffer, std::uint64_t endBit,
                        DRW::Version version);
}

namespace {
bool surfaceDwgSkipCommon3dSolid(dwgBuffer& buffer, std::uint64_t endBit,
                                 DRW::Version version, int acisVersion);
}

namespace {
bool surfaceHasModelerFormatVersion(DRW::ETYPE type);
}

namespace {
std::uint16_t surfaceModelerFormatVersionLimit(DRW::ETYPE type);
}

namespace {
bool readSurfaceDwgPayload(const std::vector<std::uint8_t>& data,
                           std::uint64_t bitSize, DRW::Version version,
                           DRW::ETYPE type,
                           bool hasModelerFormatVersion,
                           std::uint16_t modelerFormatVersionLimit,
                           SurfaceDwgPayloadInfo& info);
}

namespace {
void putSurfaceHandle(dwgBufferW *buf, std::uint32_t ref);
}

namespace {
std::size_t surfaceRawBitCapacity(const std::vector<std::uint8_t>& data);
}

namespace {
bool putSurfaceRawBits(dwgBufferW *buf, const std::vector<std::uint8_t>& data,
                       std::uint32_t bitSize);
}

namespace {
bool finiteSurfaceCoord(const DRW_Coord& value);
}

namespace {
DRW_Coord inverseTransformOcsCoordinate(DRW_Coord normal,
                                        const DRW_Coord& coordinate){
    DRW_Coord axisX;
    DRW_Coord axisY;
    calculateOcsAxes(normal, axisX, axisY);
    const DRW_Coord axisZ(
        axisX.y * axisY.z - axisX.z * axisY.y,
        axisX.z * axisY.x - axisX.x * axisY.z,
        axisX.x * axisY.y - axisX.y * axisY.x);
    return DRW_Coord(
        axisX.x * coordinate.x + axisX.y * coordinate.y
            + axisX.z * coordinate.z,
        axisY.x * coordinate.x + axisY.y * coordinate.y
            + axisY.z * coordinate.z,
        axisZ.x * coordinate.x + axisZ.y * coordinate.y
            + axisZ.z * coordinate.z);
}
}

namespace {
template <typename T>
bool finiteSurfaceMatrix(const T& values){
    return std::all_of(values.begin(), values.end(),
                       [](double value) { return std::isfinite(value); });
}
}

namespace {
bool decodeHexBytes(std::string_view hex, std::vector<std::uint8_t>& out){
    if ((hex.size() % 2) != 0)
        return false;

    out.clear();
    const std::size_t byteCount = hex.size() / 2;
    if (byteCount > static_cast<std::size_t>(std::numeric_limits<int>::max())
        || !DRW::reserve(out, static_cast<int>(byteCount)))
        return false;
    try {
        for (std::size_t i = 0; i < hex.size(); i += 2) {
            const int hi = hexNibble(hex[i]);
            const int lo = hexNibble(hex[i + 1]);
            if (hi < 0 || lo < 0) {
                out.clear();
                return false;
            }
            out.push_back(static_cast<std::uint8_t>((hi << 4) | lo));
        }
    } catch (...) {
        out.clear();
        return false;
    }

    return true;
}
}

namespace {
std::uint64_t surfaceDwgBit(const dwgBuffer& buffer){
    return buffer.getPosition() * 8u + buffer.getBitPos();
}
}

namespace {
bool surfaceDwgHasBits(const dwgBuffer& buffer, std::uint64_t endBit,
                       std::uint64_t count){
    const std::uint64_t current = surfaceDwgBit(buffer);
    return dwgSafety::range(current, count, endBit);
}
}

namespace {
bool surfaceDwgReadBit(dwgBuffer& buffer, std::uint64_t endBit,
                       std::uint8_t& value){
    if (!surfaceDwgHasBits(buffer, endBit, 1))
        return false;
    // Probe variable-width fields on a fork so a short object frame cannot
    // invalidate the reader before the caller re-anchors at its boundary.
    dwgBuffer candidate(buffer);
    value = candidate.getBit();
    if (!candidate.isGood() || surfaceDwgBit(candidate) > endBit)
        return false;
    buffer = candidate;
    return true;
}
}

namespace {
bool surfaceDwgReadRawChar(dwgBuffer& buffer, std::uint64_t endBit,
                           std::uint8_t& value){
    if (!surfaceDwgHasBits(buffer, endBit, 8))
        return false;
    dwgBuffer candidate(buffer);
    value = candidate.getRawChar8();
    if (!candidate.isGood() || surfaceDwgBit(candidate) > endBit)
        return false;
    buffer = candidate;
    return true;
}
}

namespace {
bool surfaceDwgReadRawChar(dwgBuffer& buffer, std::uint64_t endBit){
    std::uint8_t value = 0;
    return surfaceDwgReadRawChar(buffer, endBit, value);
}
}

namespace {
bool surfaceDwgReadBitShort(dwgBuffer& buffer, std::uint64_t endBit,
                            std::uint16_t& value){
    if (!surfaceDwgHasBits(buffer, endBit, 2))
        return false;
    dwgBuffer candidate(buffer);
    value = candidate.getBitShort();
    if (!candidate.isGood() || surfaceDwgBit(candidate) > endBit)
        return false;
    buffer = candidate;
    return true;
}
}

namespace {
bool surfaceDwgReadBitLong(dwgBuffer& buffer, std::uint64_t endBit,
                           std::int32_t& value){
    if (!surfaceDwgHasBits(buffer, endBit, 2))
        return false;
    dwgBuffer candidate(buffer);
    value = candidate.getBitLong();
    if (!candidate.isGood() || surfaceDwgBit(candidate) > endBit)
        return false;
    buffer = candidate;
    return true;
}
}

namespace {
bool surfaceDwgReadDouble(dwgBuffer& buffer, std::uint64_t endBit,
                          double& value){
    if (!surfaceDwgHasBits(buffer, endBit, 2))
        return false;
    dwgBuffer candidate(buffer);
    value = candidate.getBitDouble();
    if (!candidate.isGood() || surfaceDwgBit(candidate) > endBit
        || !std::isfinite(value))
        return false;
    buffer = candidate;
    return true;
}
}

namespace {
bool surfaceDwgReadDouble(dwgBuffer& buffer, std::uint64_t endBit){
    double value = 0.0;
    return surfaceDwgReadDouble(buffer, endBit, value);
}
}

namespace {
bool surfaceDwgRead3BitDouble(dwgBuffer& buffer, std::uint64_t endBit){
    return surfaceDwgReadDouble(buffer, endBit)
        && surfaceDwgReadDouble(buffer, endBit)
        && surfaceDwgReadDouble(buffer, endBit);
}
}

namespace {
bool surfaceDwgRead3BitDouble(dwgBuffer& buffer, std::uint64_t endBit,
                              DRW_Coord& value){
    return surfaceDwgReadDouble(buffer, endBit, value.x)
        && surfaceDwgReadDouble(buffer, endBit, value.y)
        && surfaceDwgReadDouble(buffer, endBit, value.z);
}
}

namespace {
bool surfaceDwgSkipBytes(dwgBuffer& buffer, std::uint64_t endBit,
                         std::uint64_t count){
    const std::uint64_t current = surfaceDwgBit(buffer);
    if (current > endBit
        || count > static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max()) / 8u
        || count > (endBit - current) / 8u)
        return false;
    return buffer.moveBitPos(static_cast<std::int32_t>(count * 8u))
        && buffer.isGood() && surfaceDwgBit(buffer) <= endBit;
}
}

namespace {
bool surfaceDwgReadBytes(dwgBuffer& buffer, std::uint64_t endBit,
                         std::int32_t count, std::size_t maxCount,
                         std::vector<std::uint8_t>& data){
    if (count < 0 || static_cast<std::size_t>(count) > maxCount
        || !surfaceDwgHasBits(buffer, endBit,
                              static_cast<std::uint64_t>(count) * 8u))
        return false;
    dwgBuffer candidate(buffer);
    std::vector<std::uint8_t> decoded;
    if (!DRW::resize(decoded, count))
        return false;
    for (std::uint8_t& value : decoded) {
        if (!surfaceDwgReadRawChar(candidate, endBit, value))
            return false;
    }
    data = std::move(decoded);
    buffer = candidate;
    return true;
}
}

namespace {
std::uint8_t surfaceDwgPeekByte(const std::vector<std::uint8_t>& data,
                                std::size_t index, std::uint8_t bit){
    if (index >= data.size())
        return 0;
    if (bit == 0)
        return data[index];
    const std::uint8_t next = index + 1 < data.size() ? data[index + 1] : 0;
    return static_cast<std::uint8_t>((data[index] << bit) | (next >> (8 - bit)));
}
}

namespace {
std::size_t surfaceDwgFindMarker(const std::vector<std::uint8_t>& data,
                                 std::size_t start, std::uint8_t bit,
                                 const std::uint8_t* marker,
                                 std::size_t markerSize){
    if (marker == nullptr || markerSize == 0 || data.size() < markerSize
        || start > data.size() - markerSize)
        return std::numeric_limits<std::size_t>::max();
    for (std::size_t index = start; index <= data.size() - markerSize; ++index) {
        bool matched = true;
        for (std::size_t offset = 0; offset < markerSize; ++offset) {
            if (surfaceDwgPeekByte(data, index + offset, bit) != marker[offset]) {
                matched = false;
                break;
            }
        }
        if (matched)
            return index;
    }
    return std::numeric_limits<std::size_t>::max();
}
}

namespace {
bool surfaceDwgSkipAcis(dwgBuffer& buffer, const std::vector<std::uint8_t>& data,
                        std::uint64_t endBit, bool& acisEmpty, int& acisVersion){
    std::uint8_t empty = 0;
    if (!surfaceDwgReadBit(buffer, endBit, empty))
        return false;
    acisEmpty = empty != 0;
    if (acisEmpty)
        return true;

    std::uint8_t unused = 0;
    std::uint16_t version = 0;
    if (!surfaceDwgReadBit(buffer, endBit, unused)
        || !surfaceDwgReadBitShort(buffer, endBit, version))
        return false;
    acisVersion = static_cast<int>(version);

    if (version == 2) {
        static constexpr std::uint8_t endAcis[] = {
            0x0E, 0x03, 0x45, 0x6E, 0x64, 0x0E, 0x02, 0x6F, 0x66, 0x0E,
            0x04, 0x41, 0x43, 0x49, 0x53, 0x0D, 0x04, 0x64, 0x61, 0x74,
            0x61};
        static constexpr std::uint8_t endAsm[] = {
            0x0E, 0x03, 0x45, 0x6E, 0x64, 0x0E, 0x02, 0x6F, 0x66, 0x0E,
            0x03, 0x41, 0x53, 0x4D, 0x0D, 0x04, 0x64, 0x61, 0x74, 0x61};
        const std::size_t start = static_cast<std::size_t>(buffer.getPosition());
        const std::uint8_t bit = buffer.getBitPos();
        std::size_t marker = surfaceDwgFindMarker(
            data, start, bit, endAcis, sizeof(endAcis));
        std::size_t markerSize = sizeof(endAcis);
        if (marker == std::numeric_limits<std::size_t>::max()) {
            marker = surfaceDwgFindMarker(
                data, start, bit, endAsm, sizeof(endAsm));
            markerSize = sizeof(endAsm);
        }
        if (marker == std::numeric_limits<std::size_t>::max()
            || marker < start)
            return false;
        return surfaceDwgSkipBytes(buffer, endBit,
                                   marker - start + markerSize);
    }

    for (std::uint32_t block = 0; block < 65536u; ++block) {
        std::int32_t blockSize = 0;
        if (!surfaceDwgReadBitLong(buffer, endBit, blockSize))
            return false;
        if (blockSize == 0)
            return true;
        if (blockSize < 0
            || !surfaceDwgSkipBytes(buffer, endBit,
                                    static_cast<std::uint32_t>(blockSize)))
            return false;
    }
    return false;
}
}

namespace {
bool surfaceDwgSkipWire(dwgBuffer& buffer, std::uint64_t endBit,
                        DRW::Version version){
    if (!surfaceDwgReadRawChar(buffer, endBit))
        return false;
    std::int32_t ignored = 0;
    if (!surfaceDwgReadBitLong(buffer, endBit, ignored))
        return false;
    std::uint16_t color = 0;
    if (version < DRW::AC1018) {
        if (!surfaceDwgReadBitShort(buffer, endBit, color))
            return false;
    } else if (!surfaceDwgReadBitLong(buffer, endBit, ignored)) {
        return false;
    }
    if (!surfaceDwgReadBitLong(buffer, endBit, ignored))
        return false;

    std::int32_t pointCount = 0;
    if (!surfaceDwgReadBitLong(buffer, endBit, pointCount)
        || pointCount < 0 || pointCount > 1000000)
        return false;
    for (std::int32_t point = 0; point < pointCount; ++point) {
        if (!surfaceDwgRead3BitDouble(buffer, endBit))
            return false;
    }

    std::uint8_t transformPresent = 0;
    if (!surfaceDwgReadBit(buffer, endBit, transformPresent))
        return false;
    if (transformPresent != 0) {
        for (int field = 0; field < 5; ++field) {
            if (!surfaceDwgRead3BitDouble(buffer, endBit))
                return false;
        }
        for (int field = 0; field < 3; ++field) {
            if (!surfaceDwgReadBit(buffer, endBit, transformPresent))
                return false;
        }
    }
    return true;
}
}

namespace {
bool surfaceDwgSkipCommon3dSolid(dwgBuffer& buffer, std::uint64_t endBit,
                                 DRW::Version version, int acisVersion){
    std::uint8_t present = 0;
    if (!surfaceDwgReadBit(buffer, endBit, present))
        return false;
    if (present != 0) {
        if (!surfaceDwgReadBit(buffer, endBit, present))
            return false;
        if (present != 0 && !surfaceDwgRead3BitDouble(buffer, endBit))
            return false;

        std::int32_t ignored = 0;
        if (!surfaceDwgReadBitLong(buffer, endBit, ignored)
            || !surfaceDwgReadBit(buffer, endBit, present))
            return false;
        if (present != 0) {
            std::int32_t count = 0;
            if (!surfaceDwgReadBitLong(buffer, endBit, count)
                || count < 0 || count > 1000000)
                return false;
            for (std::int32_t i = 0; i < count; ++i) {
                if (!surfaceDwgSkipWire(buffer, endBit, version))
                    return false;
            }
            if (!surfaceDwgReadBitLong(buffer, endBit, count)
                || count < 0 || count > 1000000)
                return false;
            for (std::int32_t i = 0; i < count; ++i) {
                if (!surfaceDwgReadBitLong(buffer, endBit, ignored)
                    || !surfaceDwgRead3BitDouble(buffer, endBit)
                    || !surfaceDwgRead3BitDouble(buffer, endBit)
                    || !surfaceDwgRead3BitDouble(buffer, endBit)
                    || !surfaceDwgReadBit(buffer, endBit, present)
                    || !surfaceDwgReadBit(buffer, endBit, present))
                    return false;
                if (present != 0) {
                    std::int32_t wireCount = 0;
                    if (!surfaceDwgReadBitLong(buffer, endBit, wireCount)
                        || wireCount < 0 || wireCount > 1000000)
                        return false;
                    for (std::int32_t wire = 0; wire < wireCount; ++wire) {
                        if (!surfaceDwgSkipWire(buffer, endBit, version))
                            return false;
                    }
                }
            }
        }
    }

    if (!surfaceDwgReadBit(buffer, endBit, present))
        return false;
    if (acisVersion > 1 && version >= DRW::AC1021) {
        std::int32_t count = 0;
        if (!surfaceDwgReadBitLong(buffer, endBit, count)
            || count < 0 || count > 1000000)
            return false;
        for (std::int32_t i = 0; i < count; ++i) {
            std::int32_t ignored = 0;
            if (!surfaceDwgReadBitLong(buffer, endBit, ignored)
                || !surfaceDwgReadBitLong(buffer, endBit, ignored))
                return false;
        }
    }
    if (version >= DRW::AC1027) {
        if (!surfaceDwgReadBit(buffer, endBit, present))
            return false;
        std::int32_t ignored = 0;
        std::uint16_t ignoredShort = 0;
        if (!surfaceDwgReadBitLong(buffer, endBit, ignored)
            || !surfaceDwgReadBitShort(buffer, endBit, ignoredShort)
            || !surfaceDwgReadBitShort(buffer, endBit, ignoredShort)
            || !surfaceDwgSkipBytes(buffer, endBit, 8)
            || !surfaceDwgReadBitLong(buffer, endBit, ignored))
            return false;
    }
    return true;
}
}

namespace {
bool surfaceHasModelerFormatVersion(DRW::ETYPE type){
    switch (type) {
    case DRW::PLANESURFACE:
    case DRW::LOFTEDSURFACE:
    case DRW::REVOLVEDSURFACE:
    case DRW::SWEPTSURFACE:
        return true;
    case DRW::EXTRUDEDSURFACE:
    case DRW::NURBSURFACE:
    default:
        return false;
    }
}
}

namespace {
std::uint16_t surfaceModelerFormatVersionLimit(DRW::ETYPE type){
    return type == DRW::LOFTEDSURFACE ? kMaxLoftedSurfaceModelerFormatVersion
                                      : std::numeric_limits<std::uint16_t>::max();
}
}

namespace {
bool readSurfaceDwgPayload(const std::vector<std::uint8_t>& data,
                           std::uint64_t bitSize, DRW::Version version,
                           DRW::ETYPE type,
                           bool hasModelerFormatVersion,
                           std::uint16_t modelerFormatVersionLimit,
                           SurfaceDwgPayloadInfo& info){
    if (data.empty() || bitSize == 0
        || bitSize > static_cast<std::uint64_t>(data.size()) * 8u)
        return false;

    std::vector<std::uint8_t> payload = data;
    dwgBuffer buffer(payload.data(), payload.size());
    const std::uint64_t endBit = bitSize;
    bool acisEmpty = false;
    int acisVersion = 0;
    if (!surfaceDwgSkipAcis(buffer, payload, endBit, acisEmpty, acisVersion))
        return false;
    if (!acisEmpty
        && !surfaceDwgSkipCommon3dSolid(buffer, endBit, version, acisVersion))
        return false;

    std::uint16_t modelerFormatVersion = 0;
    std::uint16_t uIsolines = 0;
    std::uint16_t vIsolines = 0;
    if ((hasModelerFormatVersion
         && !surfaceDwgReadBitShort(buffer, endBit, modelerFormatVersion))
        || !surfaceDwgReadBitShort(buffer, endBit, uIsolines)
        || !surfaceDwgReadBitShort(buffer, endBit, vIsolines)) {
        return false;
    }
    if (hasModelerFormatVersion
        && modelerFormatVersion > modelerFormatVersionLimit)
        return false;

    if (type == DRW::EXTRUDEDSURFACE) {
        // DWG stores SweepOptions before the sweep vector and its transform;
        // keep the candidate isolated because the same fields have a
        // different order in the DXF subclass.
        dwgBuffer candidate = buffer;
        std::array<double, DRW_ExtrudedSurface::kTransformSize>
            sweepEntityTransform{};
        std::array<double, DRW_ExtrudedSurface::kTransformSize>
            pathEntityTransform{};
        std::array<double, DRW_ExtrudedSurface::kTransformSize>
            extrudedTransform{};
        double draftAngle = 0.0;
        double draftStartDistance = 0.0;
        double draftEndDistance = 0.0;
        double twistAngle = 0.0;
        double scaleFactor = 0.0;
        double alignAngle = 0.0;
        std::uint8_t solid = 0;
        std::uint16_t sweepAlignmentFlags = 0;
        std::uint16_t pathFlags = 0;
        std::uint8_t alignStart = 0;
        std::uint8_t bank = 0;
        std::uint8_t basePointSet = 0;
        std::uint8_t sweepEntityTransformComputed = 0;
        std::uint8_t pathEntityTransformComputed = 0;
        DRW_Coord referenceVector;
        DRW_Coord sweepVector;
        auto readMatrix = [&](std::array<double,
                              DRW_ExtrudedSurface::kTransformSize>& matrix) {
            for (double& value : matrix) {
                if (!surfaceDwgReadDouble(candidate, endBit, value))
                    return false;
            }
            return true;
        };
        bool valid = surfaceDwgReadDouble(candidate, endBit, draftAngle)
            && surfaceDwgReadDouble(candidate, endBit, draftStartDistance)
            && surfaceDwgReadDouble(candidate, endBit, draftEndDistance)
            && surfaceDwgReadDouble(candidate, endBit, twistAngle)
            && surfaceDwgReadDouble(candidate, endBit, scaleFactor)
            && surfaceDwgReadDouble(candidate, endBit, alignAngle)
            && readMatrix(sweepEntityTransform)
            && readMatrix(pathEntityTransform)
            && surfaceDwgReadBit(candidate, endBit, solid)
            && surfaceDwgReadBitShort(candidate, endBit, sweepAlignmentFlags)
            && surfaceDwgReadBitShort(candidate, endBit, pathFlags)
            && surfaceDwgReadBit(candidate, endBit, alignStart)
            && surfaceDwgReadBit(candidate, endBit, bank)
            && surfaceDwgReadBit(candidate, endBit, basePointSet)
            && surfaceDwgReadBit(candidate, endBit, sweepEntityTransformComputed)
            && surfaceDwgReadBit(candidate, endBit, pathEntityTransformComputed)
            && surfaceDwgRead3BitDouble(candidate, endBit, referenceVector)
            && surfaceDwgRead3BitDouble(candidate, endBit, sweepVector)
            && readMatrix(extrudedTransform);
        if (valid) {
            info.extrudedFieldsValid = true;
            info.extrudedSweepVector = sweepVector;
            info.extrudedTransform = extrudedTransform;
            info.extrudedSweepEntityTransform = sweepEntityTransform;
            info.extrudedPathEntityTransform = pathEntityTransform;
            info.extrudedDraftAngle = draftAngle;
            info.extrudedDraftStartDistance = draftStartDistance;
            info.extrudedDraftEndDistance = draftEndDistance;
            info.extrudedTwistAngle = twistAngle;
            info.extrudedScaleFactor = scaleFactor;
            info.extrudedAlignAngle = alignAngle;
            info.extrudedSolid = solid != 0;
            info.extrudedSweepAlignmentFlags = sweepAlignmentFlags;
            info.extrudedPathFlags = pathFlags;
            info.extrudedAlignStart = alignStart != 0;
            info.extrudedBank = bank != 0;
            info.extrudedBasePointSet = basePointSet != 0;
            info.extrudedSweepEntityTransformComputed =
                sweepEntityTransformComputed != 0;
            info.extrudedPathEntityTransformComputed =
                pathEntityTransformComputed != 0;
            info.extrudedReferenceVector = referenceVector;
        }
    } else if (type == DRW::LOFTEDSURFACE) {
        dwgBuffer candidate = buffer;
        std::array<double, DRW_LoftedSurface::kTransformSize>
            loftEntityTransform{};
        std::int32_t planeNormalLoftingType = 0;
        double startDraftAngle = 0.0;
        double endDraftAngle = 0.0;
        double startDraftMagnitude = 0.0;
        double endDraftMagnitude = 0.0;
        std::uint8_t arcLengthParameterization = 0;
        std::uint8_t noTwist = 0;
        std::uint8_t alignDirection = 0;
        std::uint8_t simpleSurfaces = 0;
        std::uint8_t closedSurfaces = 0;
        std::uint8_t solid = 0;
        std::uint8_t ruledSurface = 0;
        std::uint8_t virtualGuide = 0;
        std::uint16_t numCrossSections = 0;
        std::uint16_t numGuideCurves = 0;
        auto readMatrix = [&](std::array<double,
                              DRW_LoftedSurface::kTransformSize>& matrix) {
            for (double& value : matrix) {
                if (!surfaceDwgReadDouble(candidate, endBit, value))
                    return false;
            }
            return true;
        };
        const bool valid = readMatrix(loftEntityTransform)
            && surfaceDwgReadBitLong(candidate, endBit,
                                     planeNormalLoftingType)
            && surfaceDwgReadDouble(candidate, endBit, startDraftAngle)
            && surfaceDwgReadDouble(candidate, endBit, endDraftAngle)
            && surfaceDwgReadDouble(candidate, endBit, startDraftMagnitude)
            && surfaceDwgReadDouble(candidate, endBit, endDraftMagnitude)
            && surfaceDwgReadBit(candidate, endBit, arcLengthParameterization)
            && surfaceDwgReadBit(candidate, endBit, noTwist)
            && surfaceDwgReadBit(candidate, endBit, alignDirection)
            && surfaceDwgReadBit(candidate, endBit, simpleSurfaces)
            && surfaceDwgReadBit(candidate, endBit, closedSurfaces)
            && surfaceDwgReadBit(candidate, endBit, solid)
            && surfaceDwgReadBit(candidate, endBit, ruledSurface)
            && surfaceDwgReadBit(candidate, endBit, virtualGuide)
            && surfaceDwgReadBitShort(candidate, endBit, numCrossSections)
            && surfaceDwgReadBitShort(candidate, endBit, numGuideCurves)
            && numCrossSections <= DRW_LoftedSurface::kMaxReferenceTokenCount
            && numGuideCurves <= DRW_LoftedSurface::kMaxReferenceTokenCount;
        if (valid) {
            info.loftedFieldsValid = true;
            info.loftedEntityTransform = loftEntityTransform;
            info.loftedPlaneNormalLoftingType = planeNormalLoftingType;
            info.loftedStartDraftAngle = startDraftAngle;
            info.loftedEndDraftAngle = endDraftAngle;
            info.loftedStartDraftMagnitude = startDraftMagnitude;
            info.loftedEndDraftMagnitude = endDraftMagnitude;
            info.loftedArcLengthParameterization = arcLengthParameterization != 0;
            info.loftedNoTwist = noTwist != 0;
            info.loftedAlignDirection = alignDirection != 0;
            info.loftedSimpleSurfaces = simpleSurfaces != 0;
            info.loftedClosedSurfaces = closedSurfaces != 0;
            info.loftedSolid = solid != 0;
            info.loftedRuledSurface = ruledSurface != 0;
            info.loftedVirtualGuide = virtualGuide != 0;
            info.loftedNumCrossSections = numCrossSections;
            info.loftedNumGuideCurves = numGuideCurves;
        }
    } else if (type == DRW::SWEPTSURFACE) {
        dwgBuffer candidate = buffer;
        std::int32_t classVersion = 0;
        std::int32_t sweepEntityId = 0;
        std::int32_t sweepDataSize = 0;
        std::int32_t pathEntityId = 0;
        std::int32_t pathDataSize = 0;
        std::vector<std::uint8_t> sweepData;
        std::vector<std::uint8_t> pathData;
        std::array<double, DRW_SweptSurface::kTransformSize>
            sweepEntityTransform{};
        std::array<double, DRW_SweptSurface::kTransformSize>
            pathEntityTransform{};
        double draftAngle = 0.0;
        double draftStartDistance = 0.0;
        double draftEndDistance = 0.0;
        double twistAngle = 0.0;
        double scaleFactor = 1.0;
        double alignAngle = 0.0;
        std::uint8_t solid = 0;
        std::uint16_t sweepAlignmentFlags = 0;
        std::uint16_t pathFlags = 0;
        std::uint8_t alignStart = 0;
        std::uint8_t bank = 0;
        std::uint8_t basePointSet = 0;
        std::uint8_t sweepEntityTransformComputed = 0;
        std::uint8_t pathEntityTransformComputed = 0;
        DRW_Coord referenceVector;
        auto readMatrix = [&](std::array<double,
                              DRW_SweptSurface::kTransformSize>& matrix) {
            for (double& value : matrix) {
                if (!surfaceDwgReadDouble(candidate, endBit, value))
                    return false;
            }
            return true;
        };
        bool valid = surfaceDwgReadBitLong(candidate, endBit, classVersion)
            && classVersion >= 0 && classVersion <= 10
            && surfaceDwgReadBitLong(candidate, endBit, sweepEntityId)
            && sweepEntityId >= 0
            && surfaceDwgReadBitLong(candidate, endBit, sweepDataSize)
            && surfaceDwgReadBytes(candidate, endBit, sweepDataSize,
                                    DRW_SweptSurface::kMaxSweepDataSize,
                                    sweepData)
            && surfaceDwgReadBitLong(candidate, endBit, pathEntityId)
            && pathEntityId >= 0
            && surfaceDwgReadBitLong(candidate, endBit, pathDataSize)
            && surfaceDwgReadBytes(candidate, endBit, pathDataSize,
                                    DRW_SweptSurface::kMaxSweepDataSize,
                                    pathData)
            && surfaceDwgReadDouble(candidate, endBit, draftAngle)
            && surfaceDwgReadDouble(candidate, endBit, draftStartDistance)
            && surfaceDwgReadDouble(candidate, endBit, draftEndDistance)
            && surfaceDwgReadDouble(candidate, endBit, twistAngle)
            && surfaceDwgReadDouble(candidate, endBit, scaleFactor)
            && surfaceDwgReadDouble(candidate, endBit, alignAngle)
            && readMatrix(sweepEntityTransform)
            && readMatrix(pathEntityTransform)
            && surfaceDwgReadBit(candidate, endBit, solid)
            && surfaceDwgReadBitShort(candidate, endBit, sweepAlignmentFlags)
            && surfaceDwgReadBitShort(candidate, endBit, pathFlags)
            && surfaceDwgReadBit(candidate, endBit, alignStart)
            && surfaceDwgReadBit(candidate, endBit, bank)
            && surfaceDwgReadBit(candidate, endBit, basePointSet)
            && surfaceDwgReadBit(candidate, endBit, sweepEntityTransformComputed)
            && surfaceDwgReadBit(candidate, endBit, pathEntityTransformComputed)
            && surfaceDwgRead3BitDouble(candidate, endBit, referenceVector);
        if (valid) {
            info.sweptFieldsValid = true;
            info.sweptClassVersion = static_cast<std::uint32_t>(classVersion);
            info.sweptEntityId = static_cast<std::uint32_t>(sweepEntityId);
            info.sweptData = std::move(sweepData);
            info.sweptPathEntityId = static_cast<std::uint32_t>(pathEntityId);
            info.sweptPathData = std::move(pathData);
            info.sweptEntityTransform = sweepEntityTransform;
            info.sweptPathEntityTransform = pathEntityTransform;
            info.sweptDraftAngle = draftAngle;
            info.sweptDraftStartDistance = draftStartDistance;
            info.sweptDraftEndDistance = draftEndDistance;
            info.sweptTwistAngle = twistAngle;
            info.sweptScaleFactor = scaleFactor;
            info.sweptAlignAngle = alignAngle;
            info.sweptSolid = solid != 0;
            info.sweptAlignmentFlags = sweepAlignmentFlags;
            info.sweptPathFlags = pathFlags;
            info.sweptAlignStart = alignStart != 0;
            info.sweptBank = bank != 0;
            info.sweptBasePointSet = basePointSet != 0;
            info.sweptEntityTransformComputed =
                sweepEntityTransformComputed != 0;
            info.sweptPathEntityTransformComputed =
                pathEntityTransformComputed != 0;
            info.sweptReferenceVector = referenceVector;
        }
    } else if (type == DRW::NURBSURFACE && version >= DRW::AC1027) {
        dwgBuffer candidate = buffer;
        std::uint16_t short170 = 0;
        std::uint8_t cvHullDisplay = 0;
        DRW_Coord uvec1;
        DRW_Coord vvec1;
        DRW_Coord uvec2;
        DRW_Coord vvec2;
        const bool valid = surfaceDwgReadBitShort(candidate, endBit, short170)
            && surfaceDwgReadBit(candidate, endBit, cvHullDisplay)
            && surfaceDwgRead3BitDouble(candidate, endBit, uvec1)
            && surfaceDwgRead3BitDouble(candidate, endBit, vvec1)
            && surfaceDwgRead3BitDouble(candidate, endBit, uvec2)
            && surfaceDwgRead3BitDouble(candidate, endBit, vvec2);
        if (valid) {
            info.nurbsFieldsValid = true;
            info.nurbsShort170 = short170;
            info.nurbsCvHullDisplay = cvHullDisplay != 0;
            info.nurbsUvec1 = uvec1;
            info.nurbsVvec1 = vvec1;
            info.nurbsUvec2 = uvec2;
            info.nurbsVvec2 = vvec2;
        }
    } else if (type == DRW::REVOLVEDSURFACE) {
        // The AcDbRevolvedSurface tail is optional from the carrier's point
        // of view: retain the complete bounded body when a producer omits or
        // truncates it, but publish the typed values only as one transaction.
        dwgBuffer candidate = buffer;
        std::int32_t classVersion = 0;
        std::int32_t id = 0;
        DRW_Coord axisPoint;
        DRW_Coord axisVector;
        std::array<double, DRW_RevolvedSurface::kTransformSize> transform{};
        double revolveAngle = 0.0;
        double startAngle = 0.0;
        double draftAngle = 0.0;
        double draftStartDistance = 0.0;
        double draftEndDistance = 0.0;
        double twistAngle = 0.0;
        std::uint8_t solid = 0;
        std::uint8_t closeToAxis = 0;
        bool valid = surfaceDwgReadBitLong(candidate, endBit, classVersion)
            && classVersion >= 0 && classVersion <= 10
            && surfaceDwgReadBitLong(candidate, endBit, id)
            && id >= 0
            && surfaceDwgRead3BitDouble(candidate, endBit, axisPoint)
            && surfaceDwgRead3BitDouble(candidate, endBit, axisVector)
            && surfaceDwgReadDouble(candidate, endBit, revolveAngle)
            && surfaceDwgReadDouble(candidate, endBit, startAngle);
        for (double& value : transform) {
            valid = valid && surfaceDwgReadDouble(candidate, endBit, value);
        }
        valid = valid
            && surfaceDwgReadDouble(candidate, endBit, draftAngle)
            && surfaceDwgReadDouble(candidate, endBit, draftStartDistance)
            && surfaceDwgReadDouble(candidate, endBit, draftEndDistance)
            && surfaceDwgReadDouble(candidate, endBit, twistAngle)
            && surfaceDwgReadBit(candidate, endBit, solid)
            && surfaceDwgReadBit(candidate, endBit, closeToAxis);
        if (valid) {
            info.revolvedFieldsValid = true;
            info.revolvedClassId = static_cast<std::uint32_t>(classVersion);
            info.revolvedId = static_cast<std::uint32_t>(id);
            info.revolvedAxisPoint = axisPoint;
            info.revolvedAxisVector = axisVector;
            info.revolvedAngle = revolveAngle;
            info.revolvedStartAngle = startAngle;
            info.revolvedTransform = transform;
            info.revolvedDraftAngle = draftAngle;
            info.revolvedDraftStartDistance = draftStartDistance;
            info.revolvedDraftEndDistance = draftEndDistance;
            info.revolvedTwistAngle = twistAngle;
            info.revolvedSolid = solid != 0;
            info.revolvedCloseToAxis = closeToAxis != 0;
        }
    }

    info.acisEmpty = acisEmpty;
    info.acisVersion = acisVersion;
    info.modelerFormatVersion = static_cast<int>(modelerFormatVersion);
    info.uIsolines = static_cast<int>(uIsolines);
    info.vIsolines = static_cast<int>(vIsolines);
    return true;
}
}

namespace {
void putSurfaceHandle(dwgBufferW *buf, std::uint32_t ref){
    dwgHandle h;
    h.code = 5;
    h.ref = ref;
    h.size = 0;
    for (std::uint32_t value = ref; value != 0; value >>= 8)
        ++h.size;
    buf->putHandle(h);
}
}

namespace {
std::size_t surfaceRawBitCapacity(const std::vector<std::uint8_t>& data){
    constexpr std::size_t maxBitSize =
        std::numeric_limits<std::uint32_t>::max();
    constexpr std::size_t maxBytes = maxBitSize / 8u;
    return data.size() > maxBytes ? maxBitSize : data.size() * 8u;
}
}

namespace {
bool putSurfaceRawBits(dwgBufferW *buf, const std::vector<std::uint8_t>& data,
                       std::uint32_t bitSize){
    const std::size_t bitCapacity = surfaceRawBitCapacity(data);
    if (buf == nullptr || bitSize == 0 || bitSize > bitCapacity)
        return false;
    for (std::uint32_t bit = 0; bit < bitSize; ++bit) {
        const std::uint8_t byte = data[bit >> 3];
        buf->putBit((byte >> (7u - (bit & 7u))) & 1u);
    }
    return true;
}
}

namespace {
bool finiteSurfaceCoord(const DRW_Coord& value){
    return std::isfinite(value.x) && std::isfinite(value.y)
        && std::isfinite(value.z);
}
}

#endif // DRW_ENTITIES_SURFACES_DETAIL_H
