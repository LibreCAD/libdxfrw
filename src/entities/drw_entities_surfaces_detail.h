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

#include "drw_entities_preamble.h"

namespace {
constexpr std::uint16_t kMaxLoftedSurfaceModelerFormatVersion = 3;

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

template <typename T>
bool finiteSurfaceMatrix(const T& values){
    return std::all_of(values.begin(), values.end(),
                       [](double value) { return std::isfinite(value); });
}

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

std::uint64_t surfaceDwgBit(const dwgBuffer& buffer){
    return buffer.getPosition() * 8u + buffer.getBitPos();
}

bool surfaceDwgHasBits(const dwgBuffer& buffer, std::uint64_t endBit,
                       std::uint64_t count){
    const std::uint64_t current = surfaceDwgBit(buffer);
    return dwgSafety::range(current, count, endBit);
}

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

bool surfaceDwgReadRawChar(dwgBuffer& buffer, std::uint64_t endBit){
    std::uint8_t value = 0;
    return surfaceDwgReadRawChar(buffer, endBit, value);
}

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

bool surfaceDwgReadDouble(dwgBuffer& buffer, std::uint64_t endBit){
    double value = 0.0;
    return surfaceDwgReadDouble(buffer, endBit, value);
}

bool surfaceDwgRead3BitDouble(dwgBuffer& buffer, std::uint64_t endBit){
    return surfaceDwgReadDouble(buffer, endBit)
        && surfaceDwgReadDouble(buffer, endBit)
        && surfaceDwgReadDouble(buffer, endBit);
}

bool surfaceDwgRead3BitDouble(dwgBuffer& buffer, std::uint64_t endBit,
                              DRW_Coord& value){
    return surfaceDwgReadDouble(buffer, endBit, value.x)
        && surfaceDwgReadDouble(buffer, endBit, value.y)
        && surfaceDwgReadDouble(buffer, endBit, value.z);
}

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

std::uint8_t surfaceDwgPeekByte(const std::vector<std::uint8_t>& data,
                                std::size_t index, std::uint8_t bit){
    if (index >= data.size())
        return 0;
    if (bit == 0)
        return data[index];
    const std::uint8_t next = index + 1 < data.size() ? data[index + 1] : 0;
    return static_cast<std::uint8_t>((data[index] << bit) | (next >> (8 - bit)));
}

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

std::uint16_t surfaceModelerFormatVersionLimit(DRW::ETYPE type){
    return type == DRW::LOFTEDSURFACE ? kMaxLoftedSurfaceModelerFormatVersion
                                      : std::numeric_limits<std::uint16_t>::max();
}

template<class Matrix>
bool readSurfaceMatrix(dwgBuffer& buffer, std::uint64_t endBit, Matrix& matrix) {
    for (double& value : matrix) {
        if (!surfaceDwgReadDouble(buffer, endBit, value))
            return false;
    }
    return true;
}

// Both extruded and swept DWG records contain the same SweepOptions.
// Stage the entire tail before publishing any fields to the entity.
struct SurfaceSweepOptions {
    std::array<double, DRW_ExtrudedSurface::kTransformSize> sweepEntityTransform{};
    std::array<double, DRW_ExtrudedSurface::kTransformSize> pathEntityTransform{};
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

    bool read(dwgBuffer& candidate, std::uint64_t endBit) {
        return surfaceDwgReadDouble(candidate, endBit, draftAngle)
            && surfaceDwgReadDouble(candidate, endBit, draftStartDistance)
            && surfaceDwgReadDouble(candidate, endBit, draftEndDistance)
            && surfaceDwgReadDouble(candidate, endBit, twistAngle)
            && surfaceDwgReadDouble(candidate, endBit, scaleFactor)
            && surfaceDwgReadDouble(candidate, endBit, alignAngle)
            && readSurfaceMatrix(candidate, endBit, sweepEntityTransform)
            && readSurfaceMatrix(candidate, endBit, pathEntityTransform)
            && surfaceDwgReadBit(candidate, endBit, solid)
            && surfaceDwgReadBitShort(candidate, endBit, sweepAlignmentFlags)
            && surfaceDwgReadBitShort(candidate, endBit, pathFlags)
            && surfaceDwgReadBit(candidate, endBit, alignStart)
            && surfaceDwgReadBit(candidate, endBit, bank)
            && surfaceDwgReadBit(candidate, endBit, basePointSet)
            && surfaceDwgReadBit(candidate, endBit, sweepEntityTransformComputed)
            && surfaceDwgReadBit(candidate, endBit, pathEntityTransformComputed)
            && surfaceDwgRead3BitDouble(candidate, endBit, referenceVector);
    }

    template<class Surface>
    void apply(Surface& s) const {
        s.sweepEntityTransform = sweepEntityTransform;
        s.pathEntityTransform = pathEntityTransform;
        s.draftAngle = draftAngle;
        s.draftStartDistance = draftStartDistance;
        s.draftEndDistance = draftEndDistance;
        s.twistAngle = twistAngle;
        s.scaleFactor = scaleFactor;
        s.alignAngle = alignAngle;
        s.solid = solid != 0;
        s.sweepAlignmentFlags = sweepAlignmentFlags;
        s.pathFlags = pathFlags;
        s.alignStart = alignStart != 0;
        s.bank = bank != 0;
        s.basePointSet = basePointSet != 0;
        s.sweepEntityTransformComputed = sweepEntityTransformComputed != 0;
        s.pathEntityTransformComputed = pathEntityTransformComputed != 0;
        s.referenceVector = referenceVector;
    }
};

void readExtrudedTail(DRW_ExtrudedSurface& s, dwgBuffer candidate, std::uint64_t endBit) {
    SurfaceSweepOptions options;
    DRW_Coord sweepVector;
    decltype(s.extrudedTransform) transform{};
    if (options.read(candidate, endBit)
        && surfaceDwgRead3BitDouble(candidate, endBit, sweepVector)
        && readSurfaceMatrix(candidate, endBit, transform)) {
        s.sweepVector = sweepVector;
        s.extrudedTransform = transform;
        options.apply(s);
    }
}

void readSweptTail(DRW_SweptSurface& s, dwgBuffer candidate, std::uint64_t endBit) {
    SurfaceSweepOptions options;
    std::int32_t classVersion = 0;
    std::int32_t sweepId = 0;
    std::int32_t pathId = 0;
    std::vector<std::uint8_t> sweepData;
    std::vector<std::uint8_t> pathData;
    const auto readEntity = [&](std::int32_t& id, std::vector<std::uint8_t>& data) {
        std::int32_t size = 0;
        return surfaceDwgReadBitLong(candidate, endBit, id) && id >= 0
            && surfaceDwgReadBitLong(candidate, endBit, size)
            && surfaceDwgReadBytes(candidate, endBit, size,
                                   DRW_SweptSurface::kMaxSweepDataSize, data);
    };
    if (surfaceDwgReadBitLong(candidate, endBit, classVersion)
        && classVersion >= 0 && classVersion <= 10
        && readEntity(sweepId, sweepData) && readEntity(pathId, pathData)
        && options.read(candidate, endBit)) {
        s.classVersion = static_cast<std::uint32_t>(classVersion);
        s.sweepEntityId = static_cast<std::uint32_t>(sweepId);
        s.sweepData = sweepData;
        s.pathEntityId = static_cast<std::uint32_t>(pathId);
        s.pathData = pathData;
        options.apply(s);
    }
}

void readLoftedTail(DRW_LoftedSurface& s, dwgBuffer candidate, std::uint64_t endBit) {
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
    const bool valid = readSurfaceMatrix(candidate, endBit, loftEntityTransform)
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
        s.loftEntityTransform = loftEntityTransform;
        s.planeNormalLoftingType = planeNormalLoftingType;
        s.startDraftAngle = startDraftAngle;
        s.endDraftAngle = endDraftAngle;
        s.startDraftMagnitude = startDraftMagnitude;
        s.endDraftMagnitude = endDraftMagnitude;
        s.arcLengthParameterization = arcLengthParameterization != 0;
        s.noTwist = noTwist != 0;
        s.alignDirection = alignDirection != 0;
        s.simpleSurfaces = simpleSurfaces != 0;
        s.closedSurfaces = closedSurfaces != 0;
        s.solid = solid != 0;
        s.ruledSurface = ruledSurface != 0;
        s.virtualGuide = virtualGuide != 0;
        s.numCrossSections = numCrossSections;
        s.numGuideCurves = numGuideCurves;
    }
}

void readNurbsTail(DRW_NurbsSurface& s, dwgBuffer candidate, std::uint64_t endBit) {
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
        s.short170 = short170;
        s.cvHullDisplay = cvHullDisplay != 0;
        s.uvec1 = uvec1;
        s.vvec1 = vvec1;
        s.uvec2 = uvec2;
        s.vvec2 = vvec2;
    }
}

void readRevolvedTail(DRW_RevolvedSurface& s, dwgBuffer candidate, std::uint64_t endBit) {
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
    valid = valid && readSurfaceMatrix(candidate, endBit, transform)
        && surfaceDwgReadDouble(candidate, endBit, draftAngle)
        && surfaceDwgReadDouble(candidate, endBit, draftStartDistance)
        && surfaceDwgReadDouble(candidate, endBit, draftEndDistance)
        && surfaceDwgReadDouble(candidate, endBit, twistAngle)
        && surfaceDwgReadBit(candidate, endBit, solid)
        && surfaceDwgReadBit(candidate, endBit, closeToAxis);
    if (valid) {
        s.classId = static_cast<std::uint32_t>(classVersion);
        s.id = static_cast<std::uint32_t>(id);
        s.axisPoint = axisPoint;
        s.axisVector = axisVector;
        s.revolveAngle = revolveAngle;
        s.startAngle = startAngle;
        s.transform = transform;
        s.draftAngle = draftAngle;
        s.draftStartDistance = draftStartDistance;
        s.draftEndDistance = draftEndDistance;
        s.twistAngle = twistAngle;
        s.solid = solid != 0;
        s.closeToAxis = closeToAxis != 0;
    }
}

bool readSurfaceDwgPayload(DRW_Surface& s, std::uint64_t bitSize, DRW::Version version) {
    const auto& data = s.rawAcisData;
    const bool hasModelerFormatVersion = surfaceHasModelerFormatVersion(s.eType);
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
        && modelerFormatVersion > surfaceModelerFormatVersionLimit(s.eType))
        return false;

    // Common data remains useful even when the optional subtype tail is
    // absent or truncated. The bounded original body is retained for replay.
    s.acisEmpty = acisEmpty;
    s.acisVersion = acisVersion;
    s.modelerFormatVersion = modelerFormatVersion;
    s.uIsolines = uIsolines;
    s.vIsolines = vIsolines;
    switch (s.eType) {
    case DRW::EXTRUDEDSURFACE:
        readExtrudedTail(static_cast<DRW_ExtrudedSurface&>(s), buffer, endBit);
        break;
    case DRW::LOFTEDSURFACE:
        readLoftedTail(static_cast<DRW_LoftedSurface&>(s), buffer, endBit);
        break;
    case DRW::SWEPTSURFACE:
        readSweptTail(static_cast<DRW_SweptSurface&>(s), buffer, endBit);
        break;
    case DRW::NURBSURFACE:
        if (version >= DRW::AC1027)
            readNurbsTail(static_cast<DRW_NurbsSurface&>(s), buffer, endBit);
        break;
    case DRW::REVOLVEDSURFACE:
        readRevolvedTail(static_cast<DRW_RevolvedSurface&>(s), buffer, endBit);
        break;
    default:
        break;
    }
    return true;
}

void putSurfaceHandle(dwgBufferW *buf, std::uint32_t ref){
    dwgHandle h;
    h.code = 5;
    h.ref = ref;
    h.size = 0;
    for (std::uint32_t value = ref; value != 0; value >>= 8)
        ++h.size;
    buf->putHandle(h);
}

std::size_t surfaceRawBitCapacity(const std::vector<std::uint8_t>& data){
    constexpr std::size_t maxBitSize =
        std::numeric_limits<std::uint32_t>::max();
    constexpr std::size_t maxBytes = maxBitSize / 8u;
    return data.size() > maxBytes ? maxBitSize : data.size() * 8u;
}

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

bool finiteSurfaceCoord(const DRW_Coord& value){
    return std::isfinite(value.x) && std::isfinite(value.y)
        && std::isfinite(value.z);
}
}

#endif // DRW_ENTITIES_SURFACES_DETAIL_H
