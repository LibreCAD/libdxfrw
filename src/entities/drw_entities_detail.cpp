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

namespace drw_detail {

bool takeTableCandidateWork(std::uint32_t units) noexcept{
    if (!tableContentCandidateTrace) return true;
    auto& trace=*tableContentCandidateTrace;
    constexpr std::uint32_t maxWork=12000u;
    if (!trace.valid || units>maxWork-trace.workUnits) {
        trace.valid=false; return false;
    }
    trace.workUnits+=units;
    return true;
}

bool isFiniteDwgCoord(const DRW_Coord& point) noexcept{
    return std::isfinite(point.x) && std::isfinite(point.y)
        && std::isfinite(point.z);
}

bool hasRepresentableDwgCircleGeometry(const DRW_Circle& circle) noexcept{
    const DRW_Coord& center = circle.basePoint;
    const DRW_Coord& normal = circle.extPoint;
    return isFiniteDwgCoord(center) && std::isfinite(circle.thickness)
        && std::isfinite(circle.radious) && circle.radious > 0.0
        && isFiniteDwgCoord(normal)
        && (normal.x != 0.0 || normal.y != 0.0 || normal.z != 0.0);
}

std::shared_ptr<DRW_Coord> makeCoordNoThrow() noexcept{
    try {
        return std::make_shared<DRW_Coord>();
    } catch (...) {
        return {};
    }
}

bool isValidTableLineWeight(int value) noexcept{
    static constexpr std::array<int, 27> values{{
        -3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40,
        50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211
    }};
    return std::find(values.begin(), values.end(), value) != values.end();
}

DRW_Coord extrusionUnitVector(DRW_Coord direction){
    // The arbitrary-axis rule assumes a unit normal. Keep its original
    // direction in the public entity, but normalize the temporary basis for
    // accepted non-unit input. Scale first to avoid overflow/underflow.
    if (std::hypot(direction.x, direction.y, direction.z) == 1.0)
        return direction;
    const double scale = std::max({std::fabs(direction.x),
                                   std::fabs(direction.y),
                                   std::fabs(direction.z)});
    if (!std::isfinite(scale) || scale == 0.0)
        return direction;
    direction.x /= scale;
    direction.y /= scale;
    direction.z /= scale;
    const double length = std::hypot(direction.x, direction.y, direction.z);
    direction.x /= length;
    direction.y /= length;
    direction.z /= length;
    return direction;
}

void calculateOcsAxes(DRW_Coord direction, DRW_Coord& axisX,
                      DRW_Coord& axisY){
    const DRW_Coord normal = extrusionUnitVector(direction);
    if (std::fabs(normal.x) < 0.015625
        && std::fabs(normal.y) < 0.015625) {
        // Ax = Wy x N, where Wy is [0, 1, 0].
        axisX = DRW_Coord(normal.z, 0.0, -normal.x);
    } else {
        // Ax = Wz x N, where Wz is [0, 0, 1].
        axisX = DRW_Coord(-normal.y, normal.x, 0.0);
    }
    axisX.unitize();

    // Ay = N x Ax.
    axisY = DRW_Coord(
        normal.y * axisX.z - axisX.y * normal.z,
        normal.z * axisX.x - axisX.z * normal.x,
        normal.x * axisX.y - axisX.x * normal.y);
    axisY.unitize();
}

bool calculateStableOcsAxes(const DRW_Coord& direction, DRW_Coord& axisX,
                            DRW_Coord& axisY, DRW_Coord& axisZ) noexcept{
    if (!std::isfinite(direction.x) || !std::isfinite(direction.y)
        || !std::isfinite(direction.z)
        || (direction.x == 0.0 && direction.y == 0.0 && direction.z == 0.0))
        return false;
    const auto lostOrSubnormal = [](double original, double normalized) {
        return original != 0.0 && (normalized == 0.0
            || std::fpclassify(normalized) == FP_SUBNORMAL);
    };
    const DRW_Coord normal = extrusionUnitVector(direction);
    if (lostOrSubnormal(direction.x, normal.x)
        || lostOrSubnormal(direction.y, normal.y)
        || lostOrSubnormal(direction.z, normal.z)) return false;
    calculateOcsAxes(direction, axisX, axisY);
    axisZ = DRW_Coord(
        axisX.y * axisY.z - axisX.z * axisY.y,
        axisX.z * axisY.x - axisX.x * axisY.z,
        axisX.x * axisY.y - axisX.y * axisY.x);
    for (const double component : {axisX.x, axisX.y, axisX.z,
                                   axisY.x, axisY.y, axisY.z,
                                   axisZ.x, axisZ.y, axisZ.z}) {
        if (!std::isfinite(component) || std::fpclassify(component) == FP_SUBNORMAL)
            return false;
    }
    if (lostOrSubnormal(normal.x, axisZ.x)
        || lostOrSubnormal(normal.y, axisZ.y)
        || lostOrSubnormal(normal.z, axisZ.z)) return false;
    const bool polar = std::fabs(normal.x) < 0.015625
        && std::fabs(normal.y) < 0.015625;
    return !((polar && ((normal.x != 0.0 && normal.y != 0.0 && axisY.x == 0.0)
                        || (normal.y != 0.0 && normal.z != 0.0 && axisY.z == 0.0)))
             || (!polar && ((normal.x != 0.0 && normal.z != 0.0 && axisY.x == 0.0)
                            || (normal.y != 0.0 && normal.z != 0.0 && axisY.y == 0.0))));
}

bool scaledCompensatedDot(const double* coefficients,
                          const DRW_Coord& coordinate,
                          double& result) noexcept{
    const double scale = std::max({std::fabs(coordinate.x),
                                   std::fabs(coordinate.y),
                                   std::fabs(coordinate.z)});
    if (!std::isfinite(scale)) return false;
    if (scale == 0.0) {
        result = 0.0;
        return true;
    }
    const double values[] = {coordinate.x / scale,
                             coordinate.y / scale,
                             coordinate.z / scale};
    if ((coordinate.x != 0.0 && (values[0] == 0.0
            || std::fpclassify(values[0]) == FP_SUBNORMAL))
        || (coordinate.y != 0.0 && (values[1] == 0.0
            || std::fpclassify(values[1]) == FP_SUBNORMAL))
        || (coordinate.z != 0.0 && (values[2] == 0.0
            || std::fpclassify(values[2]) == FP_SUBNORMAL))) {
        // Scaling the entire vector can underflow a small component before
        // large opposite-sign terms cancel. Recompute the three products in
        // their original exponent range; OCS basis coefficients are bounded
        // by one, so each individual product remains representable. Pair an
        // opposite-sign pair first to avoid an overflowing intermediate sum.
        double products[3]{};
        double errors[3]{};
        for (std::size_t i = 0; i < 3u; ++i) {
            const double component = i == 0u ? coordinate.x
                : i == 1u ? coordinate.y : coordinate.z;
            products[i] = coefficients[i] * component;
            errors[i] = std::fma(coefficients[i], component, -products[i]);
        }
        std::size_t first = 0u;
        std::size_t second = 0u;
        bool foundOppositePair = false;
        double largestPair = -1.0;
        for (std::size_t i = 0; i < 3u; ++i) {
            for (std::size_t j = i + 1u; j < 3u; ++j) {
                if (std::signbit(products[i]) == std::signbit(products[j])
                    || products[i] == 0.0 || products[j] == 0.0)
                    continue;
                const double pairMagnitude = std::max(std::fabs(products[i]),
                                                       std::fabs(products[j]));
                if (!foundOppositePair || pairMagnitude > largestPair) {
                    first = i;
                    second = j;
                    largestPair = pairMagnitude;
                    foundOppositePair = true;
                }
            }
        }
        std::size_t remaining = 0u;
        while (remaining == first || remaining == second)
            ++remaining;
        double sum = foundOppositePair
            ? products[first] + products[second] : products[0];
        double correction = 0.0;
        const auto addCompensated = [&sum, &correction](double value) {
            const double next = sum + value;
            if (!std::isfinite(next))
                return false;
            correction += std::fabs(sum) >= std::fabs(value)
                ? (sum - next) + value : (value - next) + sum;
            sum = next;
            return std::isfinite(correction);
        };
        if (!foundOppositePair) {
            if (!addCompensated(products[1])
                || !addCompensated(products[2]))
                return false;
        } else if (!addCompensated(products[remaining])) {
            return false;
        }
        for (const double error : errors) {
            if (!addCompensated(error))
                return false;
        }
        result = sum + correction;
        return std::isfinite(result);
    }
    double sum = 0.0;
    double correction = 0.0;
    for (std::size_t i = 0; i < 3u; ++i) {
        const double product = coefficients[i] * values[i];
        const double next = sum + product;
        if (std::fabs(sum) >= std::fabs(product))
            correction += (sum - next) + product;
        else
            correction += (product - next) + sum;
        sum = next;
        correction += std::fma(coefficients[i], values[i], -product);
    }
    const double normalized = sum + correction;
    result = normalized * scale;
    return std::isfinite(normalized) && std::isfinite(result);
}

bool transformOcsCoordinateStable(const DRW_Coord& normal,
                                  const DRW_Coord& coordinate,
                                  DRW_Coord& result) noexcept{
    if (!std::isfinite(coordinate.x) || !std::isfinite(coordinate.y)
        || !std::isfinite(coordinate.z)) return false;
    DRW_Coord axisX, axisY, axisZ;
    if (!calculateStableOcsAxes(normal, axisX, axisY, axisZ)) return false;
    DRW_Coord candidate;
    const double xCoefficients[] = {axisX.x, axisY.x, axisZ.x};
    const double yCoefficients[] = {axisX.y, axisY.y, axisZ.y};
    const double zCoefficients[] = {axisX.z, axisY.z, axisZ.z};
    if (!scaledCompensatedDot(xCoefficients, coordinate, candidate.x)
        || !scaledCompensatedDot(yCoefficients, coordinate, candidate.y)
        || !scaledCompensatedDot(zCoefficients, coordinate, candidate.z))
        return false;
    result = candidate;
    return true;
}

DRW_Coord transformOcsCoordinate(DRW_Coord normal,
                                 const DRW_Coord& coordinate){
    const double scale = std::max({std::fabs(coordinate.x),
                                   std::fabs(coordinate.y),
                                   std::fabs(coordinate.z)});
    if (std::isfinite(scale)
        && scale > std::numeric_limits<double>::max() / 4.0) {
        DRW_Coord stableResult;
        if (transformOcsCoordinateStable(normal, coordinate, stableResult))
            return stableResult;
    }
    DRW_Coord axisX;
    DRW_Coord axisY;
    calculateOcsAxes(normal, axisX, axisY);
    const DRW_Coord axisZ(
        axisX.y * axisY.z - axisX.z * axisY.y,
        axisX.z * axisY.x - axisX.x * axisY.z,
        axisX.x * axisY.y - axisX.y * axisY.x);
    return DRW_Coord(
        axisX.x * coordinate.x + axisY.x * coordinate.y
            + axisZ.x * coordinate.z,
        axisX.y * coordinate.x + axisY.y * coordinate.y
            + axisZ.y * coordinate.z,
        axisX.z * coordinate.x + axisY.z * coordinate.y
            + axisZ.z * coordinate.z);
}

bool isValidCount(std::int32_t count, std::int32_t maxCount){
    return count >= 0 && count <= maxCount;
}

bool readDxfBool(const std::unique_ptr<dxfReader>& reader, bool& value){
    int parsed = 0;
    if (!readDxfIntInRange(reader, 0, 1, parsed))
        return false;
    value = parsed != 0;
    return true;
}

int hexNibble(char c){
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}

bool appendHexBytesChecked(std::vector<std::uint8_t>& destination,
                           std::string_view hex, std::size_t maxSize){
    if ((hex.size() & 1u) != 0u || destination.size() > maxSize)
        return false;
    const std::size_t byteCount = hex.size() / 2u;
    if (byteCount > maxSize - destination.size())
        return false;
    const std::size_t originalSize = destination.size();
    const std::size_t newSize = originalSize + byteCount;
    if (newSize > static_cast<std::size_t>(std::numeric_limits<int>::max())
        || !DRW::reserve(destination, static_cast<int>(newSize)))
        return false;
    try {
        for (std::size_t i = 0; i < hex.size(); i += 2u) {
            const int hi = hexNibble(hex[i]);
            const int lo = hexNibble(hex[i + 1u]);
            if (hi < 0 || lo < 0) {
                destination.resize(originalSize);
                return false;
            }
            destination.push_back(static_cast<std::uint8_t>(
                (hi << 4) | lo));
        }
    } catch (...) {
        destination.resize(originalSize);
        return false;
    }
    return true;
}

std::uint64_t currentDwgBit(const dwgBuffer *buf){
    return buf->getPosition() * 8 + buf->getBitPos();
}

bool leaderHasEndpointProjection(DRW::Version version){
    return version >= DRW::AC1014;
}

bool leaderHasTextBox(DRW::Version version){
    // R2010+ files use the compact LEADER layout without these legacy fields.
    return version <= DRW::AC1021;
}

std::uint64_t tableBodyEndBit(DRW::Version version,
                              const dwgBuffer *stringBuf,
                              std::uint32_t objectSize){
    // AC1021 objects may legally omit the string footer when they have no
    // detached text. Keep their complete object body available; AC1024+
    // frames have the unambiguous extended object-data boundary.
    if (version > DRW::AC1021 && stringBuf != nullptr)
        return currentDwgBit(stringBuf);
    return objectSize;
}

bool readTableBodyCountImpl(DRW::Version version, dwgBuffer *buf,
                            std::uint64_t objectSize, std::uint32_t maximum,
                            std::uint32_t minimumBitsPerItem, bool bitShort,
                            std::uint32_t& value){
    if (buf == nullptr || !buf->isGood())
        return false;

    if (tableContentCandidateTrace) {
        if (!takeTableCandidateWork()) return false;
        // This observer is confined to the evidenced small 3x3 profile.
        maximum=std::min<std::uint32_t>(maximum,6u);
        dwgBuffer tag=buf->forkIndependent();
        if (tag.get2Bits()==3u || !tag.isGood()) return false;
    }
    dwgBuffer probe = buf->forkIndependent();
    const std::int64_t parsed = bitShort
        ? static_cast<std::int64_t>(probe.getBitShort())
        : static_cast<std::int64_t>(probe.getBitLong());
    if (!probe.isGood() || parsed < 0
        || static_cast<std::uint64_t>(parsed) > maximum)
        return false;

    if (version >= DRW::AC1015 && objectSize != 0) {
        const std::uint64_t current = currentDwgBit(&probe);
        if (current > objectSize || (minimumBitsPerItem != 0
                                     && static_cast<std::uint64_t>(parsed)
                                         > (objectSize - current)
                                             / minimumBitsPerItem))
            return false;
    }

    *buf = probe;
    value = static_cast<std::uint32_t>(parsed);
    return true;
}

bool readTableBodyCount(DRW::Version version, dwgBuffer *buf,
                        std::uint64_t objectSize, std::uint32_t maximum,
                        std::uint32_t minimumBitsPerItem,
                        std::uint32_t& value){
    return readTableBodyCountImpl(version, buf, objectSize, maximum,
                                  minimumBitsPerItem, false, value);
}

std::uint64_t proxyEntityEndBit(const dwgBuffer& buffer,
                                std::uint32_t objectSize){
    if (objectSize != 0)
        return objectSize;
    return buffer.size() > std::numeric_limits<std::uint64_t>::max() / 8u
        ? std::numeric_limits<std::uint64_t>::max()
        : static_cast<std::uint64_t>(buffer.size()) * 8u;
}

bool entityBodyDataEndBit(const dwgBuffer& stringBuffer,
                          DRW::Version version, std::uint32_t objectSize,
                          std::uint64_t& endBit,
                          std::uint64_t* stringEndBit){
    if (version <= DRW::AC1021 || objectSize == 0) {
        endBit = proxyEntityEndBit(stringBuffer, objectSize);
        if (stringEndBit != nullptr)
            *stringEndBit = endBit;
        return true;
    }

    std::uint64_t stringStartBit = 0;
    std::uint64_t parsedStringEndBit = 0;
    if (!stringBuffer.getR2007StringStreamBounds(
            objectSize, stringStartBit, parsedStringEndBit)
        || stringStartBit > parsedStringEndBit
        || parsedStringEndBit > objectSize
        || currentDwgBit(&stringBuffer) != stringStartBit) {
        return false;
    }
    endBit = stringStartBit;
    if (stringEndBit != nullptr)
        *stringEndBit = parsedStringEndBit;
    return true;
}

bool dwgHandleStreamEndBit(const dwgBuffer& buffer, DRW::Version version,
                           std::uint32_t objectSize, std::uint32_t handleBits,
                           std::uint64_t& endBit){
    if (version > DRW::AC1021) {
        std::uint64_t totalBits = 0;
        return dwgSafety::add(objectSize, handleBits, endBit)
            && dwgSafety::multiply(buffer.size(), 8, totalBits)
            && endBit <= totalBits;
    }
    return dwgSafety::multiply(buffer.size(), 8, endBit);
}

bool proxyEntityHasBits(const dwgBuffer& buffer, std::uint64_t endBit,
                        std::uint64_t count){
    if (!takeTableCandidateWork()) return false;
    const std::uint64_t current = currentDwgBit(&buffer);
    return dwgSafety::range(current, count, endBit);
}

bool copyDwgBitRange(const dwgBuffer& source, std::uint64_t startBit,
                     std::uint64_t endBit,
                     std::vector<std::uint8_t>& data){
    data.clear();
    if (endBit <= startBit)
        return true;

    const std::uint64_t sourceEnd = proxyEntityEndBit(source, 0);
    if (endBit > sourceEnd)
        return false;
    const std::uint64_t startByte = startBit >> 3;
    const std::uint64_t bitCount = endBit - startBit;
    const std::uint64_t byteCount = (bitCount >> 3)
        + ((bitCount & 7u) != 0 ? 1u : 0u);
    if (byteCount > std::numeric_limits<std::size_t>::max()
        || byteCount > static_cast<std::uint64_t>(std::numeric_limits<int>::max())
        || !DRW::resize(data, static_cast<int>(byteCount)))
        return false;
    dwgBuffer copy = source;
    if (!copy.setPosition(startByte))
        return false;
    if ((startBit & 7u) != 0) {
        copy.setBitPos(static_cast<std::uint8_t>(startBit & 7u));
        if (!copy.isGood())
            return false;
    }
    const std::size_t completeBytes = static_cast<std::size_t>(bitCount >> 3);
    if (completeBytes != 0u
        && (!copy.getBytes(data.data(), completeBytes) || !copy.isGood()))
        return false;

    // getBytes() returns complete octets from an unaligned start. For a
    // partial final octet, read only the admitted bits and leave the padding
    // bits zero; reading a whole byte here would leak the following string or
    // handle stream across the caller's declared bit boundary.
    const std::uint8_t trailingBits = static_cast<std::uint8_t>(bitCount & 7u);
    for (std::uint8_t bit = 0; bit < trailingBits; ++bit) {
        const std::uint64_t sourceBit = startBit
            + static_cast<std::uint64_t>(completeBytes) * 8u + bit;
        if (!copy.setPosition(sourceBit >> 3))
            return false;
        copy.setBitPos(static_cast<std::uint8_t>(sourceBit & 7u));
        if (!copy.isGood())
            return false;
        if (copy.getBit() != 0u) {
            data[completeBytes] |= static_cast<std::uint8_t>(
                1u << (7u - bit));
        }
        if (!copy.isGood())
            return false;
    }
    return true;
}

bool readBoundedBitShort(dwgBuffer& buffer, std::uint64_t endBit,
                         std::uint16_t& value){
    if (!proxyEntityHasBits(buffer, endBit, 2))
        return false;

    // BS has a two-bit selector followed by either no payload, one byte, or
    // two bytes. Probe the selector on an independent cursor before touching
    // the publishing cursor, so a frame boundary is checked exactly.
    dwgBuffer probe = buffer.forkIndependent();
    const std::uint8_t selector = probe.get2Bits();
    if (!probe.isGood())
        return false;
    const std::uint64_t bits = selector == 0 ? 18
        : selector == 1 ? 10 : 2;
    if (!proxyEntityHasBits(buffer, endBit, bits))
        return false;
    value = buffer.getBitShort();
    return buffer.isGood();
}

bool readBoundedRawChar8(dwgBuffer& buffer, std::uint64_t endBit,
                         std::uint8_t& value){
    if (!proxyEntityHasBits(buffer, endBit, 8))
        return false;
    value = buffer.getRawChar8();
    return buffer.isGood();
}

bool readBounded2Bits(dwgBuffer& buffer, std::uint64_t endBit,
                      std::uint8_t& value){
    if (!proxyEntityHasBits(buffer, endBit, 2))
        return false;
    value = buffer.get2Bits();
    return buffer.isGood();
}

bool readBoundedBit(dwgBuffer& buffer, std::uint64_t endBit, bool& value){
    if (!proxyEntityHasBits(buffer, endBit, 1))
        return false;
    value = buffer.getBit() != 0;
    return buffer.isGood();
}

bool readBoundedBitLong(dwgBuffer& buffer, std::uint64_t endBit,
                        std::int32_t& value){
    if (!proxyEntityHasBits(buffer, endBit, 2))
        return false;
    dwgBuffer probe = buffer.forkIndependent();
    std::uint8_t selector = 0;
    std::uint64_t payloadBits = 0;
    if (!dwgSafety::probeBitLongSelector(probe, selector, payloadBits))
        return false;
    if (tableContentCandidateTrace && selector==3u)
        return false; // ODA BL selector 11 is reserved.
    if (!proxyEntityHasBits(buffer, endBit, 2u + payloadBits))
        return false;
    value = buffer.getBitLong();
    return buffer.isGood();
}

bool readBoundedBitDouble(dwgBuffer& buffer, std::uint64_t endBit,
                          double& value){
    if (!proxyEntityHasBits(buffer, endBit, 2))
        return false;
    dwgBuffer probe = buffer.forkIndependent();
    const std::uint8_t selector = probe.get2Bits();
    if (!probe.isGood())
        return false;
    const std::uint64_t bits = selector == 0 ? 66 : 2;
    if (!proxyEntityHasBits(buffer, endBit, bits))
        return false;
    dwgBuffer candidate = buffer.forkIndependent();
    const double parsed = candidate.getBitDouble();
    if (!candidate.isGood() || currentDwgBit(&candidate) > endBit
        || !std::isfinite(parsed))
        return false;
    buffer = candidate;
    value = parsed;
    return true;
}

bool readBoundedBitCoord(dwgBuffer& buffer, std::uint64_t endBit,
                         DRW_Coord& value){
    return readBoundedBitDouble(buffer, endBit, value.x)
        && readBoundedBitDouble(buffer, endBit, value.y)
        && readBoundedBitDouble(buffer, endBit, value.z);
}

bool readBoundedEnColor(dwgBuffer& buffer, std::uint64_t endBit,
                        DRW::Version version, std::uint32_t& value){
    if (!buffer.isGood() || currentDwgBit(&buffer) > endBit)
        return false;
    dwgBuffer probe = buffer.forkIndependent();
    const std::uint32_t parsed = probe.getEnColor(version);
    if (!probe.isGood() || currentDwgBit(&probe) > endBit)
        return false;
    buffer = probe;
    buffer.lastEnColorHadDbColorRef = probe.lastEnColorHadDbColorRef;
    buffer.lastEnColorName = probe.lastEnColorName;
    buffer.lastEnColorBookName = probe.lastEnColorBookName;
    buffer.lastEnColorRgb = probe.lastEnColorRgb;
    buffer.lastEnColorAlphaRaw = probe.lastEnColorAlphaRaw;
    value = parsed;
    return true;
}

bool readBounded3BitDouble(dwgBuffer& buffer, std::uint64_t endBit,
                           DRW_Coord& value){
    dwgBuffer probe = buffer.forkIndependent();
    DRW_Coord parsed;
    if (!readBoundedBitDouble(probe, endBit, parsed.x)
        || !readBoundedBitDouble(probe, endBit, parsed.y)
        || !readBoundedBitDouble(probe, endBit, parsed.z))
        return false;
    buffer = probe;
    value = parsed;
    return true;
}

bool readBoundedBytes(dwgBuffer& buffer, std::uint64_t endBit,
                      std::uint8_t *data, std::size_t size){
    std::uint64_t bits = 0;
    if (!dwgSafety::multiply(static_cast<std::uint64_t>(size), 8, bits)
        || !proxyEntityHasBits(buffer, endBit, bits))
        return false;
    return size == 0 || (buffer.getBytes(data, size) && buffer.isGood());
}

bool readBounded2RawDouble(dwgBuffer& buffer, std::uint64_t endBit,
                           DRW_Coord& value){
    if (!proxyEntityHasBits(buffer, endBit, 128))
        return false;
    dwgBuffer probe = buffer.forkIndependent();
    DRW_Coord parsed = probe.get2RawDouble();
    if (!probe.isGood()
        || !std::isfinite(parsed.x)
        || !std::isfinite(parsed.y)
        || !std::isfinite(parsed.z))
        return false;
    parsed.z = 0.0; // 2RD carries only X and Y; keep the unused component defined.
    buffer = probe;
    value = parsed;
    return true;
}

bool readBoundedRawDouble(dwgBuffer& buffer, std::uint64_t endBit,
                          double& value){
    if (!proxyEntityHasBits(buffer, endBit, 64))
        return false;
    dwgBuffer probe = buffer.forkIndependent();
    const double parsed = probe.getRawDouble();
    if (!probe.isGood() || currentDwgBit(&probe) > endBit
        || !std::isfinite(parsed))
        return false;
    buffer = probe;
    value = parsed;
    return true;
}

bool readBoundedDwgHandle(dwgBuffer& buffer, std::uint64_t endBit,
                          std::uint32_t baseHandle, bool offset,
                          dwgHandle& value){
    if (!takeTableCandidateWork()) return false;
    if (!buffer.isGood() || currentDwgBit(&buffer) > endBit)
        return false;
    dwgBuffer probe = buffer.forkIndependent();
    dwgHandle parsed;
    if (!readDwgHandleChecked(probe, baseHandle, offset, parsed)
        || currentDwgBit(&probe) > endBit)
        return false;
    buffer = probe;
    value = parsed;
    return true;
}

bool isDwgSoftPointerHandleCode(std::uint8_t code){
    // ODA §2.13: absolute soft pointer plus the relative handle encodings
    // permitted for a soft-pointer field.
    return code == 0x04u || code == 0x06u || code == 0x08u
        || code == 0x0Au || code == 0x0Cu;
}

bool isDwgHardPointerHandleCode(std::uint8_t code){
    // ODA §2.13: only code 5 is a hard pointer. Relative handle codes
    // (6, 8, A, C) are soft-pointer references.
    return code == 0x05u;
}

bool isDwgHardOwnerHandleCode(std::uint8_t code){
    // ODA §2.13: code 3 denotes hard ownership.
    return code == 0x03u;
}

bool readBoundedDwgHandleWithRole(dwgBuffer& buffer,
                                  std::uint64_t endBit,
                                  std::uint32_t baseHandle,
                                  DwgHandleReferenceRole role,
                                  dwgHandle& value){
    if (!buffer.isGood() || currentDwgBit(&buffer) > endBit)
        return false;

    dwgBuffer rawProbe = buffer.forkIndependent();
    const dwgHandle raw = rawProbe.getHandle();
    if (!rawProbe.isGood() || currentDwgBit(&rawProbe) > endBit)
        return false;

    // Null references may retain an absolute relation code in the stream;
    // with no target, accept the untyped null or any absolute typed null.
    const bool relativeUnit = raw.code == 0x06u || raw.code == 0x08u;
    const bool validRole = relativeUnit
        ? raw.size == 0u && role == DwgHandleReferenceRole::SoftPointer
        : raw.ref64 == 0
        ? raw.size == 0u
            && (raw.code == 0u || (raw.code >= 0x02u && raw.code <= 0x05u))
        : role == DwgHandleReferenceRole::SoftPointer
            ? isDwgSoftPointerHandleCode(raw.code)
            : role == DwgHandleReferenceRole::HardPointer
                ? isDwgHardPointerHandleCode(raw.code)
                : isDwgHardOwnerHandleCode(raw.code);
    if (!validRole)
        return false;

    // ODA §2.13 relative handle encodings are soft pointers. Resolve them
    // against the owning object while retaining the encoded role check above.
    const bool resolveOffset =
        role == DwgHandleReferenceRole::SoftPointer;
    dwgBuffer resolvedProbe = buffer.forkIndependent();
    dwgHandle resolved;
    if (!readBoundedDwgHandle(resolvedProbe, endBit, baseHandle,
                              resolveOffset, resolved)
        || resolved.ref64 > std::numeric_limits<std::uint32_t>::max()
        || (isDwgSoftPointerHandleCode(raw.code) && raw.code != 0x04u
            && resolved.ref64 == 0u))
        return false;
    buffer = resolvedProbe;
    value = resolved;
    return true;
}

bool readBoundedVariableText(dwgBuffer& buffer, std::uint64_t endBit,
                             DRW::Version version, UTF8STRING& value){
    if (!proxyEntityHasBits(buffer, endBit, 2))
        return false;

    dwgBuffer probe = buffer.forkIndependent();
    const std::uint16_t units = probe.getBitShort();
    if (!probe.isGood())
        return false;

    const std::uint64_t bitsPerUnit = version > DRW::AC1018 ? 16u : 8u;
    std::uint64_t payloadBits = 0;
    if (!dwgSafety::multiply(static_cast<std::uint64_t>(units), bitsPerUnit,
                             payloadBits)
        || !proxyEntityHasBits(probe, endBit, payloadBits))
        return false;

    value = buffer.getVariableText(version, false);
    return buffer.isGood() && currentDwgBit(&buffer) <= endBit;
}

bool readBoundedDefaultDouble(dwgBuffer& buffer, std::uint64_t endBit,
                              double defaultValue, double& value){
    if (!proxyEntityHasBits(buffer, endBit, 2))
        return false;
    dwgBuffer probe = buffer.forkIndependent();
    const std::uint8_t selector = probe.get2Bits();
    if (!probe.isGood())
        return false;
    const std::uint64_t bits = selector == 0 ? 2
        : selector == 1 ? 34
        : selector == 2 ? 50 : 66;
    if (!proxyEntityHasBits(buffer, endBit, bits))
        return false;
    value = buffer.getDefaultDouble(defaultValue);
    return buffer.isGood();
}

bool readBoundedThickness(dwgBuffer& buffer, std::uint64_t endBit,
                          bool modern, double& value){
    if (!modern)
        return readBoundedBitDouble(buffer, endBit, value);
    if (!proxyEntityHasBits(buffer, endBit, 1))
        return false;
    dwgBuffer probe = buffer.forkIndependent();
    const bool isZero = probe.getBit() != 0;
    if (!probe.isGood())
        return false;
    buffer.getBit();
    if (!buffer.isGood())
        return false;
    if (isZero) {
        value = 0.0;
        return true;
    }
    return readBoundedBitDouble(buffer, endBit, value);
}

bool readBoundedExtrusion(dwgBuffer& buffer, std::uint64_t endBit,
                          bool modern, DRW_Coord& value){
    if (modern) {
        if (!proxyEntityHasBits(buffer, endBit, 1))
            return false;
        dwgBuffer probe = buffer.forkIndependent();
        const bool isDefault = probe.getBit() != 0;
        if (!probe.isGood())
            return false;
        buffer.getBit();
        if (!buffer.isGood())
            return false;
        if (isDefault) {
            value = DRW_Coord{0.0, 0.0, 1.0};
            return true;
        }
    }

    return readBoundedBitDouble(buffer, endBit, value.x)
        && readBoundedBitDouble(buffer, endBit, value.y)
        && readBoundedBitDouble(buffer, endBit, value.z);
}

bool readBoundedCmColor(dwgBuffer& buffer, dwgBuffer *stringBuffer,
                        std::uint64_t endBit, DRW::Version version,
                        std::uint32_t& value, std::int32_t *rgb24,
                        bool *hasRgbColor,
                        UTF8STRING *outName,
                        UTF8STRING *outBookName,
                        std::uint64_t stringEndBit,
                        std::uint8_t *outMethod,
                        std::uint8_t *outFlags,
                        std::uint16_t *outIndex){
    if (tableContentCandidateTrace) {
        // Check the bounded candidate and reject color-name fields before
        // the general decoder can consume or allocate their strings.
        dwgBuffer candidate=buffer.forkIndependent();
        std::uint16_t index=0u;
        std::int32_t rgb=0;
        std::uint8_t flags=0u;
        if (version!=DRW::AC1018
            || !readBoundedBitShort(candidate,endBit,index)
            || !readBoundedBitLong(candidate,endBit,rgb)
            || !readBoundedRawChar8(candidate,endBit,flags) || flags!=0u)
            return false;
    }
    const bool separateStringBuffer = stringBuffer != nullptr
        && stringBuffer != &buffer;
    dwgBuffer bodyProbe = buffer.forkIndependent();
    dwgBuffer stringProbe = separateStringBuffer
        ? stringBuffer->forkIndependent() : bodyProbe.forkIndependent();
    dwgBuffer *colorStringBuffer = separateStringBuffer
        ? &stringProbe : &bodyProbe;
    UTF8STRING parsedName;
    UTF8STRING parsedBookName;
    std::int32_t parsedRgb = -1;
    bool parsedHasRgb = false;
    std::uint8_t parsedMethod = 0;
    std::uint8_t parsedFlags = 0;
    std::uint16_t parsedIndex = 0;
    const std::uint32_t parsed = bodyProbe.getCmColor(
        version, &parsedRgb, colorStringBuffer, &parsedName, &parsedBookName,
        &parsedHasRgb, &parsedMethod, &parsedFlags, &parsedIndex);
    // The source-witness profile has no CMC name/book strings. They bypass
    // readTableText's candidate span recorder, so refuse them for this probe.
    if (tableContentCandidateTrace && parsedFlags!=0u)
        return false;
    if (!bodyProbe.isGood() || !colorStringBuffer->isGood()
        || currentDwgBit(&bodyProbe) > endBit
        || (separateStringBuffer
            && currentDwgBit(&stringProbe) > stringEndBit))
        return false;
    buffer = bodyProbe;
    if (separateStringBuffer)
        *stringBuffer = stringProbe;
    value = parsed;
    if (outName != nullptr)
        *outName = std::move(parsedName);
    if (outBookName != nullptr)
        *outBookName = std::move(parsedBookName);
    if (rgb24 != nullptr)
        *rgb24 = parsedRgb;
    if (hasRgbColor != nullptr)
        *hasRgbColor = parsedHasRgb;
    if (outMethod != nullptr)
        *outMethod = parsedMethod;
    if (outFlags != nullptr)
        *outFlags = parsedFlags;
    if (outIndex != nullptr)
        *outIndex = parsedIndex;
    return true;
}

bool sameStoredDouble(double a, double b){
    return std::memcmp(&a, &b, sizeof a) == 0;
}

void putDwgReference(dwgBufferW *buf, std::uint8_t code,
                     std::uint32_t ref){
    dwgHandle h;
    h.code = code;
    h.ref = ref;
    h.size = 0;
    if (ref != 0) {
        std::uint32_t t = ref;
        while (t != 0) {
            t >>= 8;
            ++h.size;
        }
    }
    buf->putHandle(h);
}

void putHardPointerHandle(dwgBufferW *buf, std::uint32_t ref){
    putDwgReference(buf, DRW::DwgHardPointer, ref);
}

bool hasDocumentedTableCadValueUnits(const DRW_CadValue& value){
    return value.m_unitType == 0 || value.m_unitType == 1
        || value.m_unitType == 2 || value.m_unitType == 4
        || value.m_unitType == 8;
}

bool prepareMTextBackgroundCmc(DRW::Version version, dwgBufferW *body,
                               dwgBufferW *stringBuffer, int colorIndex,
                               std::int32_t rgb24, double backgroundScale,
                               const UTF8STRING &combinedName,
                               std::uint8_t sourceMethod,
                               std::uint8_t sourceFlags,
                               std::uint16_t sourceIndex,
                               bool sourceMetadataPresent,
                               MTextBackgroundCmc &output){
  if (body == nullptr || colorIndex < 0 || colorIndex > 256 || rgb24 < -1 ||
      rgb24 > 0x00FFFFFF || !std::isfinite(backgroundScale))
    return false;

  output.colorName = combinedName;
  const std::string::size_type separator = output.colorName.find('$');
  if (separator != std::string::npos) {
    output.colorBookName = output.colorName.substr(0, separator);
    output.colorName.erase(0, separator + 1);
  }
  const bool hasNames =
      !output.colorName.empty() || !output.colorBookName.empty();
  if (sourceMetadataPresent
      && (sourceIndex != 0u || (sourceFlags & ~0x03u) != 0u
          || ((sourceFlags & 0x01u) == 0u
              && !output.colorName.empty())
          || ((sourceFlags & 0x02u) == 0u
              && !output.colorBookName.empty())))
    return false;

  if (version < DRW::AC1018) {
    // R2000 and earlier carry only an indexed color, not CMC RGB or names.
    if (rgb24 >= 0 || hasNames)
      return false;
    if (sourceMethod == 0xFFu)
      return true;
    if (sourceMethod == dwgColor::BYLAYER)
      return colorIndex == 256;
    if (sourceMethod == dwgColor::BYBLOCK)
      return colorIndex == 0;
    if (sourceMethod == dwgColor::ACIS)
      return colorIndex > 0 && colorIndex <= 255;
    return false;
  }

  std::uint8_t canonicalMethod = 0;
  if (rgb24 >= 0) {
    // DXF retains both its ACI fallback (63) and active true color (421).
    // An unmarked/authored model may project that pair to DWG's single RGB
    // CMC value; its reserved index is still zero. Do not mutate the source
    // fallback, or relax consistency for explicitly retained native CMC state.
    if (colorIndex != 256
        && (sourceMethod != 0xFFu || sourceMetadataPresent))
      return false;
    canonicalMethod = dwgColor::RGB;
  } else if (colorIndex == 256) {
    canonicalMethod = dwgColor::BYLAYER;
  } else if (colorIndex == 0) {
    canonicalMethod = dwgColor::BYBLOCK;
  } else {
    canonicalMethod = dwgColor::ACIS;
  }

  // Preserve an explicitly parsed method only when it is one of the
  // writer's qualified C0-C3 forms and agrees with the normalized model.
  // For example, C5 Foreground currently projects to ACI 7 for 2D consumers;
  // retaining its raw method prevents a DWG rewrite from silently changing
  // that source method to C3 while its payload semantics remain unqualified.
  if (sourceMethod != 0xFFu) {
    if ((sourceMethod != dwgColor::BYLAYER
         && sourceMethod != dwgColor::BYBLOCK
         && sourceMethod != dwgColor::RGB
         && sourceMethod != dwgColor::ACIS)
        || sourceMethod != canonicalMethod)
      return false;
    output.method = sourceMethod;
  } else {
    output.method = canonicalMethod;
  }
  output.flags = sourceMetadataPresent ? sourceFlags
      : static_cast<std::uint8_t>((output.colorName.empty() ? 0u : 1u)
                                  | (output.colorBookName.empty() ? 0u : 2u));
  output.preserveFlags = sourceMetadataPresent;

  // R2007+ CMC names are stored in the detached string stream. Falling
  // back to the data body would corrupt the following MTEXT fields.
  if ((hasNames || output.flags != 0u) && version > DRW::AC1018 &&
      (stringBuffer == nullptr || stringBuffer == body))
    return false;
  return true;
}

void writeMTextBackgroundCmc(DRW::Version version, dwgBufferW *body,
                             dwgBufferW *stringBuffer, int colorIndex,
                             std::int32_t rgb24,
                             const MTextBackgroundCmc &color){
  if (version < DRW::AC1018) {
    body->putCmColor(version, static_cast<std::uint16_t>(colorIndex));
    return;
  }
  if (color.preserveFlags) {
    body->putCmColorWithFlags(version, color.method,
                              static_cast<std::uint16_t>(colorIndex), rgb24,
                              color.colorName, color.colorBookName,
                              color.flags, stringBuffer);
  } else {
    body->putCmColor(version, color.method,
                     static_cast<std::uint16_t>(colorIndex), rgb24,
                     color.colorName, color.colorBookName, stringBuffer);
  }
}

bool writeR2018MTextContext(dwgBufferW& body, const DRW_MText& mtext){
  body.putBit(mtext.m_r2018IsNotAnnotative ? 1 : 0);
  if (!mtext.m_r2018IsNotAnnotative)
    return body.isGood();

  const auto finitePoint = [](const DRW_Coord& point) {
    return std::isfinite(point.x) && std::isfinite(point.y)
        && std::isfinite(point.z);
  };
  if (!finitePoint(mtext.m_r2018XAxisDir)
      || !finitePoint(mtext.m_r2018InsertionPoint)
      || !std::isfinite(mtext.m_r2018RectWidth)
      || !std::isfinite(mtext.m_r2018RectHeight)
      || !std::isfinite(mtext.m_r2018ExtentsHeight)
      || !std::isfinite(mtext.m_r2018ExtentsWidth)
      || mtext.m_r2018ColumnType > 2 || mtext.m_r2018ColumnCount < 0
      || mtext.m_r2018ColumnCount > kMaxMTextColumnHeights
      || mtext.m_r2018ColumnHeights.size()
          > static_cast<std::size_t>(kMaxMTextColumnHeights))
    return false;

  body.putBitShort(mtext.m_r2018Version);
  body.putBit(mtext.m_r2018DefaultFlag ? 1 : 0);
  body.putBitLong(mtext.m_r2018Attachment);
  body.put3BitDouble(mtext.m_r2018XAxisDir);
  body.put3BitDouble(mtext.m_r2018InsertionPoint);
  body.putBitDouble(mtext.m_r2018RectWidth);
  body.putBitDouble(mtext.m_r2018RectHeight);
  body.putBitDouble(mtext.m_r2018ExtentsWidth);
  body.putBitDouble(mtext.m_r2018ExtentsHeight);
  body.putBitShort(mtext.m_r2018ColumnType);
  if (mtext.m_r2018ColumnType != 0) {
    if (!std::isfinite(mtext.m_r2018ColumnWidth)
        || !std::isfinite(mtext.m_r2018ColumnGutter))
      return false;
    std::int32_t columnCount = mtext.m_r2018ColumnCount;
    if (!mtext.m_r2018ColumnAutoHeight && mtext.m_r2018ColumnType == 2
        && !mtext.m_r2018ColumnHeights.empty()) {
      columnCount = static_cast<std::int32_t>(
          mtext.m_r2018ColumnHeights.size());
    }
    if (!mtext.m_r2018ColumnAutoHeight && mtext.m_r2018ColumnType == 2
        && !mtext.m_r2018ColumnHeights.empty()
        && static_cast<std::size_t>(columnCount)
            != mtext.m_r2018ColumnHeights.size())
      return false;
    body.putBitLong(columnCount);
    body.putBitDouble(mtext.m_r2018ColumnWidth);
    body.putBitDouble(mtext.m_r2018ColumnGutter);
    body.putBit(mtext.m_r2018ColumnAutoHeight ? 1 : 0);
    body.putBit(mtext.m_r2018ColumnFlowReversed ? 1 : 0);
    if (!mtext.m_r2018ColumnAutoHeight && mtext.m_r2018ColumnType == 2) {
      for (std::int32_t index = 0; index < columnCount; ++index) {
        const double height = static_cast<std::size_t>(index)
                < mtext.m_r2018ColumnHeights.size()
            ? mtext.m_r2018ColumnHeights[static_cast<std::size_t>(index)]
            : 0.0;
        if (!std::isfinite(height))
          return false;
        body.putBitDouble(height);
      }
    }
  }
  return body.isGood();
}

bool parseEmbeddedMTextEntityMode(DRW::Version version, dwgBuffer *buf,
                                         std::uint64_t bodyEndBit,
                                         EmbeddedMTextHandleInfo& info,
                                         DRW_MText& mtext){
    std::uint8_t entmode = 0;
    if (!readBounded2Bits(*buf, bodyEndBit, entmode))
        return false;
    info.m_ownerHandle = entmode == 0;
    if (!readBoundedBitLong(*buf, bodyEndBit, info.m_numReactors)
        || !dwgSafety::validReactorCount(info.m_numReactors))
        return false;
    if (version > DRW::AC1015) {
        bool xDictFlag = false;
        if (!readBoundedBit(*buf, bodyEndBit, xDictFlag))
            return false;
        info.m_xDictFlag = xDictFlag ? 1 : 0;
    }
    if (version > DRW::AC1024) {
        bool hasDataStorage = false;
        if (!readBoundedBit(*buf, bodyEndBit, hasDataStorage))
            return false;
        mtext.setHasDataStorageBinaryData(hasDataStorage);
    } else if (version < DRW::AC1018) {
        bool noLinks = false;
        if (!readBoundedBit(*buf, bodyEndBit, noLinks))
            return false; // nolinks / have-next-links
    }
    std::uint32_t color = 0;
    if (!readBoundedEnColor(*buf, bodyEndBit, version, color))
        return false;
    mtext.color = static_cast<int>(color);
    info.m_hasAcDbColorHandle = buf->lastEnColorHadDbColorRef;
    mtext.color24 = buf->lastEnColorRgb;
    if (!buf->lastEnColorName.empty()) {
        mtext.colorName = buf->lastEnColorBookName.empty()
            ? buf->lastEnColorName
            : (buf->lastEnColorBookName + "$" + buf->lastEnColorName);
    }
    // Keep the same DWG ENC representation used by DRW_Entity::transparency;
    // DXF group 440's distinct type byte is normalized by parseCode.
    if (buf->lastEnColorAlphaRaw != 0)
        mtext.transparency = static_cast<int>(buf->lastEnColorAlphaRaw);
    if (!readBoundedBitDouble(*buf, bodyEndBit, mtext.ltypeScale))
        return false;
    if (version > DRW::AC1014) {
        std::uint8_t ltFlags = 0;
        std::uint8_t plotFlags = 0;
        if (!readBounded2Bits(*buf, bodyEndBit, ltFlags)
            || !readBounded2Bits(*buf, bodyEndBit, plotFlags))
            return false;
        info.m_ltFlags = ltFlags;
        info.m_plotFlags = plotFlags;
        switch (info.m_ltFlags) {
        case 0:
            mtext.lineType = "BYLAYER";
            break;
        case 1:
            mtext.lineType = "BYBLOCK";
            break;
        case 2:
            mtext.lineType = "CONTINUOUS";
            break;
        default:
            mtext.lineType.clear();
            break;
        }
    }
    if (version > DRW::AC1018) {
        std::uint8_t materialFlag = 0;
        std::uint8_t shadowFlag = 0;
        if (!readBounded2Bits(*buf, bodyEndBit, materialFlag)
            || !readBoundedRawChar8(*buf, bodyEndBit, shadowFlag))
            return false;
        info.m_materialFlag = materialFlag;
        info.m_shadowFlag = shadowFlag;
        mtext.shadow = static_cast<DRW::ShadowMode>(info.m_shadowFlag & 0x3);
    }
    if (version > DRW::AC1021) {
        if (!readBoundedBit(*buf, bodyEndBit, info.m_hasFullVisualStyle)
            || !readBoundedBit(*buf, bodyEndBit, info.m_hasFaceVisualStyle)
            || !readBoundedBit(*buf, bodyEndBit, info.m_hasEdgeVisualStyle))
            return false;
    }
    std::uint16_t invisibleFlag = 0;
    if (!readBoundedBitShort(*buf, bodyEndBit, invisibleFlag))
        return false;
    mtext.visible = (invisibleFlag & 1) == 0;
    if (version > DRW::AC1014) {
        std::uint8_t lineWeight = 0;
        if (!readBoundedRawChar8(*buf, bodyEndBit, lineWeight))
            return false;
        mtext.lWeight = DRW_LW_Conv::dwgInt2lineWidth(lineWeight);
    }
    return buf->isGood() && currentDwgBit(buf) <= bodyEndBit;
}

bool parseEmbeddedMTextDwgFields(
    DRW::Version version, dwgBuffer *buf, dwgBuffer *sBuf,
    DRW_MText& mtext, EmbeddedMTextHandleInfo& info,
    std::uint64_t bodyEndBit, std::uint64_t stringEndBit){
    mtext.m_backgroundColorDwgMethod = 0xFFu;
    mtext.m_backgroundColorDwgFlags = 0u;
    mtext.m_backgroundColorDwgIndex = 0u;
    mtext.m_backgroundColorDwgMetadataPresent = false;
    if (!parseEmbeddedMTextEntityMode(version, buf, bodyEndBit, info, mtext))
        return false;

    if (!readBoundedBitCoord(*buf, bodyEndBit, mtext.basePoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, mtext.extPoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, mtext.secPoint))
        return false;
    mtext.angle = atan2(mtext.secPoint.y, mtext.secPoint.x) * ARAD;
    if (!readBoundedBitDouble(*buf, bodyEndBit, mtext.widthscale))
        return false;
    if (version > DRW::AC1018) {
        if (!readBoundedBitDouble(*buf, bodyEndBit,
                                  mtext.m_definedHeight))
            return false;
        mtext.m_definedHeightPresent = true;
    }
    if (!readBoundedBitDouble(*buf, bodyEndBit, mtext.height))
        return false;
    std::uint16_t textgen = 0;
    std::uint16_t alignH = 0;
    double ignoredExtentsHeight = 0.0;
    double ignoredExtentsWidth = 0.0;
    if (!readBoundedBitShort(*buf, bodyEndBit, textgen)
        || !readBoundedBitShort(*buf, bodyEndBit, alignH)
        || !readBoundedBitDouble(*buf, bodyEndBit, ignoredExtentsHeight)
        || !readBoundedBitDouble(*buf, bodyEndBit, ignoredExtentsWidth))
        return false;
    mtext.textgen = textgen;
    mtext.alignH = static_cast<DRW_Text::HAlign>(alignH);
    if (!readBoundedVariableText(*sBuf, stringEndBit, version, mtext.text))
        return false;

    if (version > DRW::AC1014) {
        std::uint16_t ignoredLineSpacingStyle = 0;
        bool ignoredLineSpacingUnknown = false;
        if (!readBoundedBitShort(*buf, bodyEndBit,
                                 ignoredLineSpacingStyle)
            || !readBoundedBitDouble(*buf, bodyEndBit, mtext.interlin)
            || !readBoundedBit(*buf, bodyEndBit,
                               ignoredLineSpacingUnknown))
            return false;
    }
    if (version > DRW::AC1015) {
        if (!readBoundedBitLong(*buf, bodyEndBit, mtext.m_backgroundFlags))
            return false;
        if ((mtext.m_backgroundFlags & 0x01)
            || (version >= DRW::AC1032 && (mtext.m_backgroundFlags & 0x10))) {
            // getCmColor answers an RGB background with the index 256 -- the
            // ByLayer sentinel -- and hands the real colour back through
            // rgb24, which this call used to discard. Now that group 421 has
            // a member of its own, writing 63 without it would put ByLayer in
            // the file for every true-colour background a DWG carries.
            std::uint32_t backgroundColor = 0;
            std::int32_t backgroundRgb = 0;
            bool backgroundHasRgb = false;
            UTF8STRING backgroundColorName;
            UTF8STRING backgroundColorBookName;
            std::uint8_t backgroundColorMethod = 0xFFu;
            std::uint8_t backgroundColorFlags = 0u;
            std::uint16_t backgroundColorIndex = 0u;
            if (!readBoundedBitDouble(*buf, bodyEndBit,
                                      mtext.m_backgroundScale)
                || !readBoundedCmColor(*buf, sBuf, bodyEndBit, version,
                                       backgroundColor, &backgroundRgb,
                                       &backgroundHasRgb,
                                       &backgroundColorName,
                                       &backgroundColorBookName,
                                       stringEndBit,
                                       &backgroundColorMethod,
                                       &backgroundColorFlags,
                                       &backgroundColorIndex)
                || !readBoundedBitLong(*buf, bodyEndBit,
                                       mtext.m_backgroundTransparency))
                return false;
            mtext.m_backgroundColor = static_cast<int>(backgroundColor);
            mtext.m_backgroundColorTrue =
                backgroundHasRgb ? (backgroundRgb & 0xFFFFFF) : -1;
            mtext.m_backgroundTrueColor = mtext.m_backgroundColorTrue;
            mtext.m_backgroundColorName = backgroundColorBookName.empty()
                ? std::move(backgroundColorName)
                : backgroundColorBookName + "$" + backgroundColorName;
            mtext.m_backgroundColorDwgMethod = version >= DRW::AC1018
                ? backgroundColorMethod : 0xFFu;
            mtext.m_backgroundColorDwgFlags = backgroundColorFlags;
            mtext.m_backgroundColorDwgIndex = backgroundColorIndex;
            mtext.m_backgroundColorDwgMetadataPresent =
                version >= DRW::AC1018;
        }
    }

    if (version >= DRW::AC1032) {
        mtext.m_r2018ColumnHeights.clear();
        if (!readBoundedBit(*buf, bodyEndBit,
                            mtext.m_r2018IsNotAnnotative))
            return false;
        if (mtext.m_r2018IsNotAnnotative) {
            info.m_hasR2018AppIdHandle = true;
            if (!readBoundedBitShort(*buf, bodyEndBit,
                                     mtext.m_r2018Version)
                || !readBoundedBit(*buf, bodyEndBit,
                                   mtext.m_r2018DefaultFlag)
                || !readBoundedBitLong(*buf, bodyEndBit,
                                       mtext.m_r2018Attachment)
                || !readBoundedBitCoord(*buf, bodyEndBit,
                                        mtext.m_r2018XAxisDir)
                || !readBoundedBitCoord(*buf, bodyEndBit,
                                        mtext.m_r2018InsertionPoint)
                || !readBoundedBitDouble(*buf, bodyEndBit,
                                         mtext.m_r2018RectWidth)
                || !readBoundedBitDouble(*buf, bodyEndBit,
                                         mtext.m_r2018RectHeight)
                || !readBoundedBitDouble(*buf, bodyEndBit,
                                         mtext.m_r2018ExtentsWidth)
                || !readBoundedBitDouble(*buf, bodyEndBit,
                                         mtext.m_r2018ExtentsHeight)
                || !readBoundedBitShort(*buf, bodyEndBit,
                                        mtext.m_r2018ColumnType)
                || mtext.m_r2018ColumnType > 2)
                return false;
            if (mtext.m_r2018ColumnType != 0) {
                if (!readBoundedBitLong(*buf, bodyEndBit,
                                        mtext.m_r2018ColumnCount)
                    || !isValidCount(mtext.m_r2018ColumnCount,
                                     kMaxMTextColumnHeights)
                    || !readBoundedBitDouble(*buf, bodyEndBit,
                                             mtext.m_r2018ColumnWidth)
                    || !readBoundedBitDouble(*buf, bodyEndBit,
                                             mtext.m_r2018ColumnGutter)
                    || !readBoundedBit(*buf, bodyEndBit,
                                       mtext.m_r2018ColumnAutoHeight)
                    || !readBoundedBit(*buf, bodyEndBit,
                                       mtext.m_r2018ColumnFlowReversed))
                    return false;
                if (!mtext.m_r2018ColumnAutoHeight
                    && mtext.m_r2018ColumnType == 2
                    && mtext.m_r2018ColumnCount > 0) {
                    if (!DRW::reserve(mtext.m_r2018ColumnHeights,
                                      mtext.m_r2018ColumnCount))
                        return false;
                    for (std::int32_t index = 0;
                         index < mtext.m_r2018ColumnCount; ++index) {
                        double columnHeight = 0.0;
                        if (!readBoundedBitDouble(*buf, bodyEndBit,
                                                  columnHeight)
                            || !std::isfinite(columnHeight))
                            return false;
                        mtext.m_r2018ColumnHeights.push_back(columnHeight);
                    }
                }
            }
        }
    }
    return buf->isGood() && sBuf->isGood()
        && currentDwgBit(buf) <= bodyEndBit
        && currentDwgBit(sBuf) <= stringEndBit;
}

bool parseEmbeddedMTextDwg(
    DRW::Version version, dwgBuffer *buf, dwgBuffer *sBuf,
    DRW_MText& mtext, EmbeddedMTextHandleInfo& info,
    std::uint64_t bodyEndBit, std::uint64_t stringEndBit){
    if (buf == nullptr || sBuf == nullptr || !buf->isGood()
        || !sBuf->isGood())
        return false;

    const std::uint64_t bodyStartBit = currentDwgBit(buf);
    const std::uint64_t stringStartBit = currentDwgBit(sBuf);
    const auto totalBits = [](const dwgBuffer& buffer) {
        std::uint64_t bits = 0;
        return dwgSafety::multiply(buffer.size(), 8, bits) ? bits : 0;
    };
    if (bodyEndBit == std::numeric_limits<std::uint64_t>::max())
        bodyEndBit = totalBits(*buf);
    if (stringEndBit == std::numeric_limits<std::uint64_t>::max())
        stringEndBit = totalBits(*sBuf);
    if (bodyStartBit > bodyEndBit || stringStartBit > stringEndBit)
        return false;

    dwgBuffer bodyProbe = buf->forkIndependent();
    std::unique_ptr<dwgBuffer> separateStringProbe;
    dwgBuffer *stringProbe = &bodyProbe;
    if (sBuf != buf) {
        separateStringProbe = std::make_unique<dwgBuffer>(
            sBuf->forkIndependent());
        stringProbe = separateStringProbe.get();
    }
    if (!parseEmbeddedMTextDwgFields(version, &bodyProbe, stringProbe,
                                     mtext, info, bodyEndBit,
                                     stringEndBit))
        return false;

    const std::uint64_t bodyConsumed = currentDwgBit(&bodyProbe);
    const std::uint64_t stringConsumed = currentDwgBit(stringProbe);
    if (bodyConsumed < bodyStartBit || stringConsumed < stringStartBit
        || bodyConsumed > bodyEndBit || stringConsumed > stringEndBit)
        return false;

    const auto seekBits = [](dwgBuffer& buffer, std::uint64_t bit) {
        if (!buffer.setPosition(bit >> 3))
            return false;
        buffer.setBitPos(static_cast<std::uint8_t>(bit & 7u));
        return buffer.isGood() && currentDwgBit(&buffer) == bit;
    };
    if (!seekBits(*buf, bodyConsumed))
        return false;
    if (sBuf != buf && !seekBits(*sBuf, stringConsumed))
        return false;
    return true;
}

bool consumeEmbeddedMTextHandles(
    DRW::Version version, dwgBuffer *buf,
    const EmbeddedMTextHandleInfo& info, DRW_MText *mtext,
    std::uint64_t handleEndBit){
    if (buf == nullptr || !buf->isGood())
        return false;

    if (handleEndBit == std::numeric_limits<std::uint64_t>::max()) {
        if (!dwgSafety::multiply(buf->size(), 8, handleEndBit))
            return false;
    }
    dwgBuffer probe = buf->forkIndependent();
    auto readHandle = [&](bool offset, dwgHandle& value) {
        return readBoundedDwgHandle(probe, handleEndBit, 0, offset, value);
    };

    dwgHandle owner;
    if (info.m_ownerHandle && !readHandle(false, owner))
        return false;

    std::vector<std::uint32_t> reactors;
    if (info.m_numReactors < 0
        || !dwgSafety::validReactorCount(info.m_numReactors))
        return false;
    if (!DRW::reserve(reactors, info.m_numReactors))
        return false;
    for (int i = 0; i < info.m_numReactors; ++i) {
        dwgHandle reactor;
        if (!readHandle(false, reactor))
            return false;
        if (reactor.ref != 0)
            reactors.push_back(reactor.ref);
    }

    dwgHandle xDict;
    const bool hasXDict = version <= DRW::AC1015 || info.m_xDictFlag != 1;
    if (hasXDict && !readHandle(false, xDict))
        return false;

    dwgHandle color;
    if (info.m_hasAcDbColorHandle && !readHandle(false, color))
        return false;

    dwgHandle layer;
    const bool hasLayer = version > DRW::AC1014;
    if (hasLayer && !readHandle(false, layer))
        return false;

    dwgHandle lineType;
    const bool hasLineType = version > DRW::AC1014 && info.m_ltFlags == 3;
    if (hasLineType && !readHandle(false, lineType))
        return false;

    dwgHandle material;
    const bool hasMaterial = version > DRW::AC1018 && info.m_materialFlag == 3;
    if (hasMaterial && !readHandle(false, material))
        return false;

    dwgHandle shadow;
    const bool hasShadow = version > DRW::AC1018 && info.m_shadowFlag == 3;
    if (hasShadow && !readHandle(false, shadow))
        return false;

    dwgHandle plotStyle;
    const bool hasPlotStyle = info.m_plotFlags == 3;
    if (hasPlotStyle && !readHandle(false, plotStyle))
        return false;

    dwgHandle fullVisualStyle;
    const bool hasFullVisualStyle = version > DRW::AC1021
        && info.m_hasFullVisualStyle;
    if (hasFullVisualStyle && !readHandle(false, fullVisualStyle))
        return false;

    dwgHandle faceVisualStyle;
    const bool hasFaceVisualStyle = version > DRW::AC1021
        && info.m_hasFaceVisualStyle;
    if (hasFaceVisualStyle && !readHandle(false, faceVisualStyle))
        return false;

    dwgHandle edgeVisualStyle;
    const bool hasEdgeVisualStyle = version > DRW::AC1021
        && info.m_hasEdgeVisualStyle;
    if (hasEdgeVisualStyle && !readHandle(false, edgeVisualStyle))
        return false;

    dwgHandle style;
    if (info.m_hasStyleHandle && !readHandle(false, style))
        return false;

    dwgHandle appId;
    if (info.m_hasR2018AppIdHandle && !readHandle(false, appId))
        return false;

    if (mtext != nullptr) {
        if (info.m_ownerHandle)
            mtext->parentHandle = owner.ref;
        mtext->reactorHandles = std::move(reactors);
        if (hasXDict)
            mtext->xDictHandle = xDict.ref;
        if (info.m_hasAcDbColorHandle)
            mtext->setDwgAcDbColorHandle(true, color.ref);
        if (hasLayer)
            mtext->setDwgLayerHandle(layer.ref);
        if (hasLineType)
            mtext->setDwgLinetypeHandle(lineType.ref);
        if (hasMaterial)
            mtext->material = material.ref;
        if (hasShadow)
            mtext->shadowHandle = shadow.ref;
        if (hasPlotStyle)
            mtext->plotStyle = static_cast<int>(plotStyle.ref);
        if (hasFullVisualStyle)
            mtext->fullVisualStyleHandle = fullVisualStyle.ref;
        if (hasFaceVisualStyle)
            mtext->faceVisualStyleHandle = faceVisualStyle.ref;
        if (hasEdgeVisualStyle)
            mtext->edgeVisualStyleHandle = edgeVisualStyle.ref;
        if (info.m_hasStyleHandle)
            mtext->styleH = style;
        if (info.m_hasR2018AppIdHandle)
            mtext->m_r2018AppIdHandle = appId.ref;
    }
    *buf = probe;
    return true;
}

} // namespace drw_detail
