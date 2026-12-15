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
bool transformOcsCoordinateWithZOffsetStable(
    const DRW_Coord& normal, const DRW_Coord& coordinate, double zOffset,
    DRW_Coord& result) noexcept;
}
namespace {
void putNullableHardPointerHandle(dwgBufferW *buf, std::uint32_t ref);
}
namespace {
std::uint16_t bitShortFromInt(int value);
}
namespace {
std::shared_ptr<DRW_Entity> cloneHatchBoundaryEntity(
    const std::shared_ptr<DRW_Entity>& entity);
}
namespace {
std::vector<std::shared_ptr<DRW_Entity>> cloneHatchBoundaryEntities(
    const std::vector<std::shared_ptr<DRW_Entity>>& source);
}
static std::string arcAlignedD2T(double v);
static std::string arcAlignedStringOrDefault(const UTF8STRING& value,
                                             const std::string& fallback);

namespace {
bool transformOcsCoordinateWithZOffsetStable(
    const DRW_Coord& normal, const DRW_Coord& coordinate, double zOffset,
    DRW_Coord& result) noexcept{
    if (!std::isfinite(coordinate.x) || !std::isfinite(coordinate.y)
        || !std::isfinite(coordinate.z) || !std::isfinite(zOffset))
        return false;
    DRW_Coord axisX, axisY, axisZ;
    if (!calculateStableOcsAxes(normal, axisX, axisY, axisZ)) return false;

    const double scale = std::max(
        std::max({std::fabs(coordinate.x), std::fabs(coordinate.y),
                  std::fabs(coordinate.z)}), std::fabs(zOffset));
    if (scale == 0.0) {
        result = DRW_Coord();
        return true;
    }
    const double values[] = {coordinate.x / scale, coordinate.y / scale,
                             coordinate.z / scale, zOffset / scale};
    const auto dot = [&values, &coordinate, zOffset, scale](double x, double y, double z,
                               double& output) noexcept {
        const double coefficients[] = {x, y, z, z};
        if ((coordinate.x != 0.0 && (values[0] == 0.0
                || std::fpclassify(values[0]) == FP_SUBNORMAL))
            || (coordinate.y != 0.0 && (values[1] == 0.0
                || std::fpclassify(values[1]) == FP_SUBNORMAL))
            || (coordinate.z != 0.0 && (values[2] == 0.0
                || std::fpclassify(values[2]) == FP_SUBNORMAL))
            || (zOffset != 0.0 && (values[3] == 0.0
                || std::fpclassify(values[3]) == FP_SUBNORMAL))) {
            const double components[] = {coordinate.x, coordinate.y,
                                         coordinate.z, zOffset};
            double products[4]{};
            double errors[4]{};
            for (std::size_t i = 0; i < 4u; ++i) {
                products[i] = coefficients[i] * components[i];
                errors[i] = std::fma(coefficients[i], components[i],
                                     -products[i]);
            }
            std::size_t first = 0u;
            std::size_t second = 0u;
            bool foundOppositePair = false;
            double largestPair = -1.0;
            for (std::size_t i = 0; i < 4u; ++i) {
                for (std::size_t j = i + 1u; j < 4u; ++j) {
                    if (std::signbit(products[i])
                            == std::signbit(products[j])
                        || products[i] == 0.0 || products[j] == 0.0)
                        continue;
                    const double pairMagnitude = std::max(
                        std::fabs(products[i]), std::fabs(products[j]));
                    if (!foundOppositePair || pairMagnitude > largestPair) {
                        first = i;
                        second = j;
                        largestPair = pairMagnitude;
                        foundOppositePair = true;
                    }
                }
            }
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
            if (foundOppositePair) {
                for (std::size_t i = 0; i < 4u; ++i) {
                    if (i != first && i != second
                        && !addCompensated(products[i]))
                        return false;
                }
            } else {
                for (std::size_t i = 1u; i < 4u; ++i) {
                    if (!addCompensated(products[i]))
                        return false;
                }
            }
            for (const double error : errors) {
                if (!addCompensated(error))
                    return false;
            }
            output = sum + correction;
            return std::isfinite(output);
        }
        double sum = 0.0;
        double correction = 0.0;
        for (std::size_t i = 0; i < 4u; ++i) {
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
        output = normalized * scale;
        return std::isfinite(normalized) && std::isfinite(output);
    };

    DRW_Coord candidate;
    if (!dot(axisX.x, axisY.x, axisZ.x, candidate.x)
        || !dot(axisX.y, axisY.y, axisZ.y, candidate.y)
        || !dot(axisX.z, axisY.z, axisZ.z, candidate.z))
        return false;
    result = candidate;
    return true;
}
}

namespace {
void putNullableHardPointerHandle(dwgBufferW *buf, std::uint32_t ref){
    dwgHandle h;
    h.code = ref == 0 ? 0 : 5;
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
}

namespace {
std::uint16_t bitShortFromInt(int value){
    if (value < 0)
        return 0;
    if (value > 0xffff)
        return 0xffff;
    return static_cast<std::uint16_t>(value);
}
}

namespace {
std::shared_ptr<DRW_Entity> cloneHatchBoundaryEntity(
    const std::shared_ptr<DRW_Entity>& entity){
    if (!entity)
        return nullptr;

    // HATCH and MPOLYGON parsers emit only these five concrete boundary edge
    // types.  Keep the copy operation closed over that wire-format set so a
    // caller-injected polymorphic edge can never be silently aliased.
    switch (entity->eType) {
    case DRW::LINE: {
        const auto value = std::dynamic_pointer_cast<DRW_Line>(entity);
        if (value)
            return std::make_shared<DRW_Line>(*value);
        break;
    }
    case DRW::ARC: {
        const auto value = std::dynamic_pointer_cast<DRW_Arc>(entity);
        if (value)
            return std::make_shared<DRW_Arc>(*value);
        break;
    }
    case DRW::ELLIPSE: {
        const auto value = std::dynamic_pointer_cast<DRW_Ellipse>(entity);
        if (value)
            return std::make_shared<DRW_Ellipse>(*value);
        break;
    }
    case DRW::SPLINE: {
        const auto value = std::dynamic_pointer_cast<DRW_Spline>(entity);
        if (value)
            return std::make_shared<DRW_Spline>(*value);
        break;
    }
    case DRW::LWPOLYLINE: {
        const auto value = std::dynamic_pointer_cast<DRW_LWPolyline>(entity);
        if (value)
            return std::make_shared<DRW_LWPolyline>(*value);
        break;
    }
    default:
        break;
    }

    throw std::invalid_argument(
        "DRW_HatchLoop cannot copy an unsupported boundary entity type");
}
}

namespace {
std::vector<std::shared_ptr<DRW_Entity>> cloneHatchBoundaryEntities(
    const std::vector<std::shared_ptr<DRW_Entity>>& source){
    std::vector<std::shared_ptr<DRW_Entity>> copies;
    copies.reserve(source.size());
    for (const auto& entity : source)
        copies.push_back(cloneHatchBoundaryEntity(entity));
    return copies;
}
}

bool DRW_MLine::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    const auto parseVectorComponent = [this, &reader](
            std::size_t componentOrdinal,
            DRW_Coord DRW_MLineVertex::*vector,
            double DRW_Coord::*axis) {
        std::uint32_t& occurrence =
            m_dxfVectorComponentCounts[componentOrdinal];
        if (occurrence >= static_cast<std::uint32_t>(kMaxDxfVertices)
            || (m_dxfVertexCountSeen
                && occurrence >= static_cast<std::uint32_t>(numVerts)))
            return false;
        const std::size_t requiredSize =
            static_cast<std::size_t>(occurrence) + 1u;
        if (vertlist.size() < requiredSize
            && !DRW::resize(vertlist, static_cast<int>(requiredSize)))
            return false;
        (vertlist[occurrence].*vector).*axis = reader->getDouble();
        ++occurrence;
        return true;
    };
    switch (code) {
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedStyleNameBytes, styleName,
                reader->takeString()))
            return false;
        break;
    case 340:
        styleHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 40:
        scale = reader->getDouble();
        break;
    case 70:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, 2, value))
                return false;
            justification = static_cast<std::uint8_t>(value);
        }
        break;
    case 71:
        openClosed = reader->getInt32();
        break;
    case 72:
        if (m_dxfVertexCountSeen)
            return false;
        {
            const std::int32_t count = reader->getInt32();
            if (!isValidCount(count, kMaxDxfVertices))
                return false;
            const std::uint32_t declared = static_cast<std::uint32_t>(count);
            if (vertlist.size() > declared
                || std::any_of(m_dxfVectorComponentCounts.cbegin(),
                               m_dxfVectorComponentCounts.cend(),
                    [declared](std::uint32_t parsed) {
                        return parsed > declared;
                    }))
                return false;
            numVerts = static_cast<std::uint16_t>(count);
            m_dxfVertexCountSeen = true;
        }
        break;
    case 73:
        if (m_dxfLineCountSeen)
            return false;
        {
            const std::int32_t count = reader->getInt32();
            if (!isValidCount(count, kMaxDxfLines))
                return false;
            const std::uint8_t previousNumLines = numLines;
            numLines = static_cast<std::uint8_t>(count);
            m_dxfLineCountSeen = true;
            if (!attachPendingParameterBlocks()) {
                m_dxfLineCountSeen = false;
                numLines = previousNumLines;
                return false;
            }
        }
        break;
    case 10:
        basePoint.x = reader->getDouble();
        break;
    case 20:
        basePoint.y = reader->getDouble();
        break;
    case 30:
        basePoint.z = reader->getDouble();
        break;
    case 210:
        extPoint.x = reader->getDouble();
        break;
    case 220:
        extPoint.y = reader->getDouble();
        break;
    case 230:
        extPoint.z = reader->getDouble();
        break;
    case 11:
        if (!parseVectorComponent(0u, &DRW_MLineVertex::position,
                                  &DRW_Coord::x))
            return false;
        break;
    case 21:
        if (!parseVectorComponent(1u, &DRW_MLineVertex::position,
                                  &DRW_Coord::y))
            return false;
        break;
    case 31:
        if (!parseVectorComponent(2u, &DRW_MLineVertex::position,
                                  &DRW_Coord::z))
            return false;
        break;
    case 12:
        if (!parseVectorComponent(3u, &DRW_MLineVertex::vertexDir,
                                  &DRW_Coord::x))
            return false;
        break;
    case 22:
        if (!parseVectorComponent(4u, &DRW_MLineVertex::vertexDir,
                                  &DRW_Coord::y))
            return false;
        break;
    case 32:
        if (!parseVectorComponent(5u, &DRW_MLineVertex::vertexDir,
                                  &DRW_Coord::z))
            return false;
        break;
    case 13:
        if (!parseVectorComponent(6u, &DRW_MLineVertex::miterDir,
                                  &DRW_Coord::x))
            return false;
        break;
    case 23:
        if (!parseVectorComponent(7u, &DRW_MLineVertex::miterDir,
                                  &DRW_Coord::y))
            return false;
        break;
    case 33:
        if (!parseVectorComponent(8u, &DRW_MLineVertex::miterDir,
                                  &DRW_Coord::z))
            return false;
        break;
    // 74 = segment-param count for current element. Sets up the inner
    // vector and resets the running param count. 41 reads each param.
    // 75 = fill-param count; 42 reads each. After fills are consumed,
    // advance to the next element. AutoCAD emits 74/41*/75/42* per element.
    case 74:
        if (m_currentSegExpected >= 0 || m_currentAreaExpected >= 0)
            return false;
        {
            const std::int32_t count = reader->getInt32();
            if (!isValidCount(count, kMaxDxfParameters))
                return false;
            if (m_dxfLineCountSeen) {
                int parameterVertexIdx = m_currentParameterVertexIdx;
                int elementIdx = m_currentElementIdx;
                if (parameterVertexIdx < 0) {
                    parameterVertexIdx = 0;
                    elementIdx = 0;
                } else if (elementIdx == static_cast<int>(numLines)) {
                    ++parameterVertexIdx;
                    elementIdx = 0;
                }
                if (parameterVertexIdx >= kMaxDxfVertices
                    || (m_dxfVertexCountSeen
                        && parameterVertexIdx >= static_cast<int>(numVerts))
                    || elementIdx >= static_cast<int>(numLines))
                    return false;

                std::vector<double> segmentValues;
                if (!DRW::reserve(segmentValues, count))
                    return false;

                const std::size_t previousVertexCount = vertlist.size();
                const std::size_t requiredVertexCount =
                    static_cast<std::size_t>(parameterVertexIdx) + 1u;
                if (vertlist.size() < requiredVertexCount
                    && !DRW::resize(
                        vertlist, static_cast<int>(requiredVertexCount)))
                    return false;
                DRW_MLineVertex& vertex = vertlist[parameterVertexIdx];
                if (elementIdx != static_cast<int>(vertex.segParms.size())
                    || elementIdx
                        != static_cast<int>(vertex.areaFillParms.size())
                    || elementIdx >= kMaxDxfLines) {
                    if (vertlist.size() > previousVertexCount)
                        vertlist.resize(previousVertexCount);
                    return false;
                }
                const int requiredElementCount = elementIdx + 1;
                if (!DRW::reserve(vertex.segParms, requiredElementCount)
                    || !DRW::reserve(vertex.areaFillParms,
                                     requiredElementCount)) {
                    if (vertlist.size() > previousVertexCount)
                        vertlist.resize(previousVertexCount);
                    return false;
                }
                vertex.segParms.emplace_back(std::move(segmentValues));
                vertex.areaFillParms.emplace_back();
                m_currentParameterVertexIdx = parameterVertexIdx;
                m_currentElementIdx = elementIdx;
            } else {
                const std::size_t maxBlocks =
                    static_cast<std::size_t>(kMaxDxfVertices)
                    * static_cast<std::size_t>(kMaxDxfLines);
                if (m_dxfPendingParameters.size() >= maxBlocks)
                    return false;
                DxfParameterBlock pending;
                if (!DRW::reserve(pending.segment, count)
                    || !DRW::reserve(
                        m_dxfPendingParameters,
                        static_cast<int>(m_dxfPendingParameters.size() + 1u)))
                    return false;
                m_dxfPendingParameters.push_back(std::move(pending));
                m_currentPendingParameterIdx = static_cast<int>(
                    m_dxfPendingParameters.size() - 1u);
            }
            m_currentSegExpected = count;
            m_currentSegFillCount = 0;
        }
        break;
    case 41:
        if (m_currentSegExpected < 0)
            return false;
        if (m_dxfLineCountSeen) {
            if (m_currentParameterVertexIdx < 0
                || m_currentElementIdx >= static_cast<int>(
                    vertlist[m_currentParameterVertexIdx].segParms.size()))
                return false;
            auto& values = vertlist[m_currentParameterVertexIdx]
                .segParms[m_currentElementIdx];
            if (static_cast<std::int32_t>(values.size())
                >= m_currentSegExpected)
                return false;
            values.push_back(reader->getDouble());
        } else {
            if (m_currentPendingParameterIdx < 0
                || static_cast<std::size_t>(m_currentPendingParameterIdx)
                    >= m_dxfPendingParameters.size())
                return false;
            auto& values = m_dxfPendingParameters[
                m_currentPendingParameterIdx].segment;
            if (static_cast<std::int32_t>(values.size())
                >= m_currentSegExpected)
                return false;
            values.push_back(reader->getDouble());
        }
        break;
    case 75:
        if (m_currentSegExpected < 0 || m_currentAreaExpected >= 0)
            return false;
        if (m_dxfLineCountSeen) {
            if (m_currentParameterVertexIdx < 0
                || m_currentElementIdx >= static_cast<int>(
                    vertlist[m_currentParameterVertexIdx].segParms.size())
                || static_cast<std::int32_t>(vertlist[
                    m_currentParameterVertexIdx]
                        .segParms[m_currentElementIdx].size())
                    != m_currentSegExpected)
                return false;
        } else if (m_currentPendingParameterIdx < 0
                   || static_cast<std::size_t>(m_currentPendingParameterIdx)
                       >= m_dxfPendingParameters.size()
                   || static_cast<std::int32_t>(m_dxfPendingParameters[
                       m_currentPendingParameterIdx].segment.size())
                       != m_currentSegExpected) {
            return false;
        }
        {
            const std::int32_t fillCount = reader->getInt32();
            if (!isValidCount(fillCount, kMaxDxfParameters))
                return false;
            std::vector<double>* fillValues = nullptr;
            if (m_dxfLineCountSeen) {
                fillValues = &vertlist[m_currentParameterVertexIdx]
                    .areaFillParms[m_currentElementIdx];
            } else {
                fillValues = &m_dxfPendingParameters[
                    m_currentPendingParameterIdx].areaFill;
            }
            if (!DRW::reserve(*fillValues, fillCount))
                return false;
            m_currentSegExpected = -1;
            m_currentSegFillCount = fillCount;
        }
        m_currentAreaExpected = m_currentSegFillCount;
        if (m_currentAreaExpected == 0) {
            m_currentAreaExpected = -1;
            if (m_dxfLineCountSeen)
                ++m_currentElementIdx;
        }
        break;
    case 42:
        if (m_currentAreaExpected < 0)
            return false;
        if (m_dxfLineCountSeen) {
            if (m_currentParameterVertexIdx < 0
                || m_currentElementIdx >= static_cast<int>(
                    vertlist[m_currentParameterVertexIdx]
                        .areaFillParms.size()))
                return false;
            auto& values = vertlist[m_currentParameterVertexIdx]
                .areaFillParms[m_currentElementIdx];
            if (static_cast<std::int32_t>(values.size())
                >= m_currentAreaExpected)
                return false;
            values.push_back(reader->getDouble());
            if (static_cast<std::int32_t>(values.size())
                == m_currentAreaExpected) {
                m_currentAreaExpected = -1;
                ++m_currentElementIdx;
            }
        } else {
            if (m_currentPendingParameterIdx < 0
                || static_cast<std::size_t>(m_currentPendingParameterIdx)
                    >= m_dxfPendingParameters.size())
                return false;
            auto& values = m_dxfPendingParameters[
                m_currentPendingParameterIdx].areaFill;
            if (static_cast<std::int32_t>(values.size())
                >= m_currentAreaExpected)
                return false;
            values.push_back(reader->getDouble());
            if (static_cast<std::int32_t>(values.size())
                == m_currentAreaExpected)
                m_currentAreaExpected = -1;
        }
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }
    return true;
}

bool DRW_MLine::attachPendingParameterBlocks() {
    if (m_dxfPendingParameters.empty())
        return true;
    if (!m_dxfLineCountSeen || numLines == 0u)
        return false;
    const std::size_t elementsPerVertex = numLines;
    const std::size_t maxBlocks = static_cast<std::size_t>(kMaxDxfVertices)
        * static_cast<std::size_t>(kMaxDxfLines);
    if (m_dxfPendingParameters.size() > maxBlocks
        || (m_dxfVertexCountSeen
            && m_dxfPendingParameters.size()
                > static_cast<std::size_t>(numVerts) * elementsPerVertex))
        return false;
    const std::size_t blockCount = m_dxfPendingParameters.size();
    const std::size_t requiredVertexCount =
        (blockCount + elementsPerVertex - 1u) / elementsPerVertex;
    if (requiredVertexCount > static_cast<std::size_t>(kMaxDxfVertices))
        return false;
    for (std::size_t vertexIndex = 0;
         vertexIndex < requiredVertexCount; ++vertexIndex) {
        if (vertexIndex < vertlist.size()
            && (!vertlist[vertexIndex].segParms.empty()
                || !vertlist[vertexIndex].areaFillParms.empty()))
            return false;
    }

    const std::size_t previousVertexCount = vertlist.size();
    if (vertlist.size() < requiredVertexCount
        && !DRW::resize(vertlist, static_cast<int>(requiredVertexCount)))
        return false;
    for (std::size_t vertexIndex = 0;
         vertexIndex < requiredVertexCount; ++vertexIndex) {
        const std::size_t firstBlock = vertexIndex * elementsPerVertex;
        const std::size_t blocksForVertex = std::min(
            elementsPerVertex, blockCount - firstBlock);
        DRW_MLineVertex& vertex = vertlist[vertexIndex];
        if (!DRW::reserve(vertex.segParms,
                          static_cast<int>(blocksForVertex))
            || !DRW::reserve(vertex.areaFillParms,
                             static_cast<int>(blocksForVertex))) {
            if (vertlist.size() > previousVertexCount)
                vertlist.resize(previousVertexCount);
            return false;
        }
    }

    for (std::size_t blockIndex = 0;
         blockIndex < blockCount; ++blockIndex) {
        const std::size_t vertexIndex = blockIndex / elementsPerVertex;
        DRW_MLineVertex& vertex = vertlist[vertexIndex];
        vertex.segParms.push_back(std::move(
            m_dxfPendingParameters[blockIndex].segment));
        vertex.areaFillParms.push_back(std::move(
            m_dxfPendingParameters[blockIndex].areaFill));
    }
    m_currentParameterVertexIdx = static_cast<int>(
        (blockCount - 1u) / elementsPerVertex);
    m_currentElementIdx = static_cast<int>(blockCount % elementsPerVertex);
    if (m_currentElementIdx == 0)
        m_currentElementIdx = static_cast<int>(elementsPerVertex);
    m_dxfPendingParameters.clear();
    m_currentPendingParameterIdx = -1;
    return true;
}

bool DRW_MLine::validateDxf() const {
    if (m_currentSegExpected >= 0 || m_currentAreaExpected >= 0
        || !m_dxfPendingParameters.empty())
        return false;
    if (m_dxfVertexCountSeen) {
        if (vertlist.size() != numVerts
            || m_dxfVectorComponentCounts[0]
                != static_cast<std::uint32_t>(numVerts))
            return false;
        for (const std::uint32_t count : m_dxfVectorComponentCounts) {
            if (count > numVerts)
                return false;
        }
    }
    if (m_dxfLineCountSeen) {
        for (const DRW_MLineVertex& vertex : vertlist) {
            if (vertex.segParms.size() != numLines
                || vertex.areaFillParms.size() != numLines)
                return false;
        }
    }
    return validatePayloadFields();
}

bool DRW_MLine::validatePayloadFields() const {
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!finite(basePoint) || !finite(extPoint) || !std::isfinite(scale)
        || openClosed < 0 || openClosed > 0xffff
        || numVerts > static_cast<std::uint16_t>(kMaxDxfVertices)
        || vertlist.size() > static_cast<std::size_t>(kMaxDxfVertices)
        || vertlist.size() != static_cast<std::size_t>(numVerts))
        return false;

    for (const DRW_MLineVertex& vertex : vertlist) {
        if (!finite(vertex.position) || !finite(vertex.vertexDir)
            || !finite(vertex.miterDir)
            || vertex.segParms.size() != numLines
            || vertex.areaFillParms.size() != numLines)
            return false;
        const auto validParameters = [](const auto& parameterLists) {
            return std::all_of(
                parameterLists.cbegin(), parameterLists.cend(),
                [](const std::vector<double>& values) {
                    return values.size() <= static_cast<std::size_t>(
                               DRW_MLine::kMaxDxfParameters)
                        && std::all_of(values.cbegin(), values.cend(),
                                       [](double value) {
                                           return std::isfinite(value);
                                       });
                });
        };
        if (!validParameters(vertex.segParms)
            || !validParameters(vertex.areaFillParms))
            return false;
    }
    return true;
}

void DRW_MLine::resetDwgState() {
    DRW_Entity::reset();
    scale = 1.0;
    justification = 0;
    basePoint = DRW_Coord{0.0, 0.0, 0.0};
    extPoint = DRW_Coord{0.0, 0.0, 1.0};
    openClosed = 1;
    numLines = 0;
    numVerts = 0;
    styleName.clear();
    m_dxfRetainedStyleNameBytes = 0u;
    styleHandle = 0;
    vertlist.clear();
    m_currentParameterVertexIdx = -1;
    m_currentElementIdx = 0;
    m_currentSegFillCount = 0;
    m_dxfVectorComponentCounts.fill(0u);
    m_currentSegExpected = -1;
    m_currentAreaExpected = -1;
    m_currentPendingParameterIdx = -1;
    m_dxfPendingParameters.clear();
    m_dxfVertexCountSeen = false;
    m_dxfLineCountSeen = false;
}

bool DRW_MLine::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    bool rawOnly = false;
    if (!parseDwgForReader(version, buf, bs, rawOnly))
        return false;
    if (rawOnly) {
        if (buf != nullptr)
            buf->invalidate();
        resetDwgState();
        return false;
    }
    return true;
}

bool DRW_MLine::parseDwgForReader(DRW::Version version, dwgBuffer *buf,
                                  std::uint32_t bs, bool &rawOnly){
    rawOnly = false;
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

    if (!DRW_Entity::parseDwgCommon(version, buf, bs)) return fail();
    DRW_DBG("\n***************************** parsing MLINE *********************\n");
    // Per ODA §19.4.78 / libreDWG dwg_decode_MLINE:
    //   BD scale, RC justification, 3BD basePoint, BE extrusion,
    //   BS open/closed flag, RC num_lines, BS num_verts,
    //   then per-vertex: 3BD pos, 3BD vdir, 3BD mdir,
    //     per-line: BS num_segparms × BD parm, BS num_areafillparms × BD parm.
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    double parsedScale = 0.0;
    std::uint8_t parsedJustification = 0;
    DRW_Coord parsedBasePoint;
    DRW_Coord parsedExtPoint;
    std::uint16_t parsedOpenClosed = 0;
    std::uint8_t parsedNumLines = 0;
    std::uint16_t parsedNumVerts = 0;
    if (!readBoundedBitDouble(*buf, bodyEndBit, parsedScale)
        || !readBoundedRawChar8(*buf, bodyEndBit, parsedJustification)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedBasePoint)
        || !readBoundedExtrusion(*buf, bodyEndBit, false, parsedExtPoint)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedOpenClosed)
        || !readBoundedRawChar8(*buf, bodyEndBit, parsedNumLines)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedNumVerts))
        return fail();
    if (!std::isfinite(parsedScale)
        || !std::isfinite(parsedBasePoint.x)
        || !std::isfinite(parsedBasePoint.y)
        || !std::isfinite(parsedBasePoint.z)
        || !std::isfinite(parsedExtPoint.x)
        || !std::isfinite(parsedExtPoint.y)
        || !std::isfinite(parsedExtPoint.z))
        return fail();
    DRW_DBG(" mline scale: "); DRW_DBG(parsedScale);
    DRW_DBG(" just: "); DRW_DBG(static_cast<int>(parsedJustification));
    DRW_DBG(" openClosed: "); DRW_DBG(parsedOpenClosed);
    DRW_DBG(" lines: "); DRW_DBG(static_cast<int>(parsedNumLines));
    DRW_DBG(" verts: "); DRW_DBG(parsedNumVerts); DRW_DBG("\n");
    if (!buf->isGood()
        || !isValidCount(static_cast<std::int32_t>(parsedNumVerts), kMaxDxfVertices)
        || !isValidCount(static_cast<std::int32_t>(parsedNumLines), kMaxDxfLines))
        return fail();

    // Each vertex always contains three minimum-width 3BD values and one
    // minimum-width BS for each segment/fill parameter count. Check this
    // before allocating the per-vertex/per-line vector grid.
    const std::uint64_t minimumBitsPerVertex =
        18u + static_cast<std::uint64_t>(parsedNumLines) * 4u;
    std::uint64_t minimumVertexBits = 0;
    if (!dwgSafety::multiply(static_cast<std::uint64_t>(parsedNumVerts),
                             minimumBitsPerVertex, minimumVertexBits)
        || !proxyEntityHasBits(*buf, bodyEndBit, minimumVertexBits))
        return fail();

    // The per-vertex parameter lists are also capped by the DWG spec. Keep a
    // combined budget so a valid per-list maximum cannot multiply into an
    // unbounded number of vector allocations on hostile input.
    constexpr std::uint64_t kMaxDwgParameters = 1000000;
    std::uint64_t totalParameters = 0;
    std::vector<DRW_MLineVertex> parsedVertices;
    if (!DRW::reserve(parsedVertices, parsedNumVerts))
        return fail();
    for (int vi = 0; vi < parsedNumVerts; ++vi) {
        DRW_MLineVertex vtx;
        if (!readBoundedBitCoord(*buf, bodyEndBit, vtx.position)
            || !readBoundedBitCoord(*buf, bodyEndBit, vtx.vertexDir)
            || !readBoundedBitCoord(*buf, bodyEndBit, vtx.miterDir))
            return fail();
        if (!DRW::reserve(vtx.segParms, parsedNumLines)
            || !DRW::reserve(vtx.areaFillParms, parsedNumLines))
            return fail();
        if (!DRW::resize(vtx.segParms, parsedNumLines)
            || !DRW::resize(vtx.areaFillParms, parsedNumLines))
            return fail();
        for (int li = 0; li < parsedNumLines; ++li) {
            std::uint16_t nSeg = 0;
            if (!readBoundedBitShort(*buf, bodyEndBit, nSeg)
                || !proxyEntityHasBits(*buf, bodyEndBit,
                                       static_cast<std::uint64_t>(nSeg) * 2u))
                return fail();
            if (!buf->isGood()
                || !isValidCount(static_cast<std::int32_t>(nSeg),
                                 kMaxDxfParameters)
                || totalParameters > kMaxDwgParameters - nSeg)
                return fail();
            totalParameters += nSeg;
            if (!DRW::reserve(vtx.segParms[li], nSeg))
                return fail();
            for (int s = 0; s < nSeg; ++s) {
                double value = 0.0;
                if (!readBoundedBitDouble(*buf, bodyEndBit, value)
                    || !std::isfinite(value))
                    return fail();
                vtx.segParms[li].push_back(value);
            }
            std::uint16_t nFill = 0;
            if (!readBoundedBitShort(*buf, bodyEndBit, nFill)
                || !proxyEntityHasBits(*buf, bodyEndBit,
                                       static_cast<std::uint64_t>(nFill) * 2u))
                return fail();
            if (!buf->isGood()
                || !isValidCount(static_cast<std::int32_t>(nFill),
                                 kMaxDxfParameters)
                || totalParameters > kMaxDwgParameters - nFill)
                return fail();
            totalParameters += nFill;
            if (!DRW::reserve(vtx.areaFillParms[li], nFill))
                return fail();
            for (int f = 0; f < nFill; ++f) {
                double value = 0.0;
                if (!readBoundedBitDouble(*buf, bodyEndBit, value)
                    || !std::isfinite(value))
                    return fail();
                vtx.areaFillParms[li].push_back(value);
            }
        }
        const auto finite = [](const DRW_Coord& point) {
            return std::isfinite(point.x) && std::isfinite(point.y)
                && std::isfinite(point.z);
        };
        if (!finite(vtx.position) || !finite(vtx.vertexDir)
            || !finite(vtx.miterDir))
            return fail();
        parsedVertices.push_back(std::move(vtx));
    }
    if (!buf->isGood())
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = buf->forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit))
        return fail();
    // MLINE has one extra handle in the handle stream after the standard
    // entity handles: the MLINESTYLE reference. Read if available — some
    // older files (R14) store the style name inline instead.
    std::uint32_t parsedStyleHandle = 0;
    if (version > DRW::AC1014
        && proxyEntityHasBits(handleProbe, handleEndBit, 8)) {
        dwgHandle styleH;
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, false,
                                  styleH))
            return fail();
        if (!handleProbe.isGood())
            return fail();
        // ODA §§2.13 and 20.4.50 assign this edge a hard-pointer role.
        // Keep a complete frame raw when the wire identity cannot be
        // represented or is not a hard pointer, instead of publishing a
        // narrowed or relabelled MLINESTYLE target.
        const bool canonicalNull = styleH.rawCode == 0u && styleH.size == 0u;
        rawOnly = styleH.ref64 > (std::numeric_limits<std::uint32_t>::max)()
            || (!canonicalNull && styleH.rawCode != DRW::DwgHardPointer);
        if (!rawOnly)
            parsedStyleHandle = styleH.ref;
        DRW_DBG(" MLINE style handle: ");
        DRW_DBGHL(styleH.code, styleH.size, styleH.ref); DRW_DBG("\n");
    }
    if (!handleProbe.isGood())
        return fail();
    *sourceBuf = handleProbe;
    scale = parsedScale;
    justification = parsedJustification;
    basePoint = parsedBasePoint;
    extPoint = parsedExtPoint;
    openClosed = parsedOpenClosed;
    numLines = parsedNumLines;
    numVerts = parsedNumVerts;
    styleHandle = parsedStyleHandle;
    vertlist = std::move(parsedVertices);
    return true;
}

bool DRW_Underlay::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 340:
        definitionHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 10: position.x = reader->getDouble(); break;
    case 20: position.y = reader->getDouble(); break;
    case 30: position.z = reader->getDouble(); break;
    case 41: scale.x = reader->getDouble(); break;
    case 42: scale.y = reader->getDouble(); break;
    case 43: scale.z = reader->getDouble(); break;
    case 50: rotation = reader->getDouble(); break;  // degrees in DXF
    case 210:
        haveExtrusion = true;
        extPoint.x = reader->getDouble();
        break;
    case 220: extPoint.y = reader->getDouble(); break;
    case 230: extPoint.z = reader->getDouble(); break;
    case 280: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0, 0xFF, value))
            return false;
        flags = static_cast<std::uint8_t>(value);
        break;
    }
    case 281: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0, 100, value))
            return false;
        contrast = static_cast<std::uint8_t>(value);
        break;
    }
    case 282: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0, 100, value))
            return false;
        fade = static_cast<std::uint8_t>(value);
        break;
    }
    case 11: {
        if (clipBoundary.size() >= kMaxClipVertices)
            return false;
        const int candidateVertexIdx = m_currentClipVertexIdx + 1;
        if (candidateVertexIdx < 0
            || candidateVertexIdx >= static_cast<int>(kMaxClipVertices))
            return false;
        if (candidateVertexIdx >= static_cast<int>(clipBoundary.size())) {
            if (!DRW::resize(clipBoundary, candidateVertexIdx + 1))
                return false;
        }
        clipBoundary[candidateVertexIdx].x = reader->getDouble();
        m_currentClipVertexIdx = candidateVertexIdx;
        break;
    }
    case 21:
        if (m_currentClipVertexIdx >= 0
            && m_currentClipVertexIdx < static_cast<int>(clipBoundary.size())) {
            clipBoundary[m_currentClipVertexIdx].y = reader->getDouble();
        }
        break;
    case 170: {
        const int count = reader->getInt32();
        if (!isValidCount(count, static_cast<std::int32_t>(kMaxClipVertices)))
            return false;
        if (!DRW::reserve(inverseClipBoundary, count))
            return false;
        m_inverseClipVertexCount = static_cast<std::uint32_t>(count);
        m_inverseClipCountSeen = true;
        break;
    }
    case 12: {
        if (inverseClipBoundary.size() >= kMaxClipVertices
            || (m_inverseClipCountSeen
                && inverseClipBoundary.size() >= m_inverseClipVertexCount))
            return false;
        const int candidateVertexIdx = m_currentInverseClipVertexIdx + 1;
        if (candidateVertexIdx < 0
            || candidateVertexIdx >= static_cast<int>(kMaxClipVertices)
            || (m_inverseClipCountSeen
                && candidateVertexIdx
                    >= static_cast<int>(m_inverseClipVertexCount)))
            return false;
        if (candidateVertexIdx
            >= static_cast<int>(inverseClipBoundary.size())) {
            if (!DRW::resize(inverseClipBoundary,
                             candidateVertexIdx + 1))
                return false;
        }
        inverseClipBoundary[candidateVertexIdx].x = reader->getDouble();
        m_currentInverseClipVertexIdx = candidateVertexIdx;
        break;
    }
    case 22:
        if (m_currentInverseClipVertexIdx >= 0
            && m_currentInverseClipVertexIdx
                   < static_cast<int>(inverseClipBoundary.size())) {
            inverseClipBoundary[m_currentInverseClipVertexIdx].y = reader->getDouble();
        }
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }
    return true;
}

void DRW_Underlay::applyExtrusion() {
    if (!haveExtrusion)
        return;

    // Underlay position uses OCS/ECS coordinates. Clip vertices remain in
    // the underlay's local 2D space and are intentionally not transformed.
    calculateAxis(extPoint);
    extrudePoint(extPoint, &position);
}

void DRW_Underlay::resetDwgState() {
    DRW_Entity::reset();
    // Entity carriers can be reused by callers. Clip payloads and their
    // parser counters belong to this record, not to the carrier lifetime.
    position = DRW_Coord{0.0, 0.0, 0.0};
    scale = DRW_Coord{1.0, 1.0, 1.0};
    rotation = 0.0;
    extPoint = DRW_Coord{0.0, 0.0, 1.0};
    flags = 2;
    contrast = 100;
    fade = 0;
    clipBoundary.clear();
    inverseClipBoundary.clear();
    m_currentClipVertexIdx = -1;
    m_currentInverseClipVertexIdx = -1;
    m_inverseClipVertexCount = 0;
    m_inverseClipCountSeen = false;
    definitionHandle = 0;
}

bool DRW_Underlay::validatePayloadFields() const {
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto finiteClipPoint = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y);
    };
    return finite(position) && finite(scale) && finite(extPoint)
        && std::isfinite(rotation)
        && std::all_of(clipBoundary.cbegin(), clipBoundary.cend(),
                       finiteClipPoint)
        && std::all_of(inverseClipBoundary.cbegin(),
                       inverseClipBoundary.cend(), finiteClipPoint);
}

bool DRW_Underlay::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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

    if (!DRW_Entity::parseDwgCommon(version, buf, bs)) return fail();
    DRW_DBG("\n***************************** parsing UNDERLAY ***************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedExtPoint;
    DRW_Coord parsedPosition;
    DRW_Coord parsedScale;
    double parsedRotation = 0.0;
    std::uint8_t parsedFlags = 0;
    std::uint8_t parsedContrast = 0;
    std::uint8_t parsedFade = 0;
    if (!readBoundedExtrusion(*buf, bodyEndBit, false, parsedExtPoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedPosition)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedRotation)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedScale.x)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedScale.y)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedScale.z)
        || !readBoundedRawChar8(*buf, bodyEndBit, parsedFlags)
        || !readBoundedRawChar8(*buf, bodyEndBit, parsedContrast)
        || !readBoundedRawChar8(*buf, bodyEndBit, parsedFade))
        return fail();
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!finite(parsedExtPoint) || !finite(parsedPosition)
        || !finite(parsedScale) || !std::isfinite(parsedRotation))
        return fail();
    std::uint32_t nClip = 0;
    DRW_DBG(" UNDERLAY pos: "); DRW_DBG(parsedPosition.x); DRW_DBG(",");
    DRW_DBG(parsedPosition.y); DRW_DBG(" rot: "); DRW_DBG(parsedRotation);
    DRW_DBG(" flags: "); DRW_DBGH(parsedFlags); DRW_DBG("\n");
    if (!readTableBodyCount(version, buf, objSize, kMaxClipVertices, 128,
                            nClip)
        || !proxyEntityHasBits(*buf, bodyEndBit,
                               static_cast<std::uint64_t>(nClip) * 128u))
        return fail();
    std::vector<DRW_Coord> parsedClipBoundary;
    if (!DRW::reserve(parsedClipBoundary, static_cast<std::size_t>(nClip)))
        return fail();
    for (std::uint32_t i = 0; i < nClip; ++i) {
        DRW_Coord p;
        if (!readBoundedRawDouble(*buf, bodyEndBit, p.x)
            || !readBoundedRawDouble(*buf, bodyEndBit, p.y)
            || !std::isfinite(p.x) || !std::isfinite(p.y))
            return fail();
        p.z = 0.0;
        parsedClipBoundary.push_back(p);
    }
    std::vector<DRW_Coord> parsedInverseClipBoundary;
    if (version > DRW::AC1021 && (parsedFlags & 0x10) != 0) {
        std::uint16_t nInverse = 0;
        if (!readBoundedBitShort(*buf, bodyEndBit, nInverse)
            || nInverse > kMaxClipVertices
            || !proxyEntityHasBits(
                *buf, bodyEndBit,
                static_cast<std::uint64_t>(nInverse) * 128u)
            || !DRW::reserve(parsedInverseClipBoundary,
                             static_cast<std::size_t>(nInverse)))
            return fail();
        for (std::uint16_t i = 0; i < nInverse; ++i) {
            DRW_Coord p;
            if (!readBoundedRawDouble(*buf, bodyEndBit, p.x)
                || !readBoundedRawDouble(*buf, bodyEndBit, p.y)
                || !std::isfinite(p.x) || !std::isfinite(p.y))
                return fail();
            p.z = 0.0;
            parsedInverseClipBoundary.push_back(p);
        }
    }
    if (!buf->isGood())
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = buf->forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit))
        return fail();
    std::uint32_t parsedDefinitionHandle = 0;
    if (version > DRW::AC1014
        && proxyEntityHasBits(handleProbe, handleEndBit, 16)) {
        dwgHandle defH;
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, true,
                                  defH))
            return fail();
        if (!handleProbe.isGood())
            return fail();
        parsedDefinitionHandle = defH.ref;
        DRW_DBG(" UNDERLAY definitionHandle: ");
        DRW_DBGHL(defH.code, defH.size, defH.ref); DRW_DBG("\n");
    }
    if (!handleProbe.isGood())
        return fail();
    *sourceBuf = handleProbe;
    extPoint = parsedExtPoint;
    position = parsedPosition;
    rotation = parsedRotation;
    scale = parsedScale;
    flags = parsedFlags;
    contrast = parsedContrast;
    fade = parsedFade;
    clipBoundary = std::move(parsedClipBoundary);
    inverseClipBoundary = std::move(parsedInverseClipBoundary);
    definitionHandle = parsedDefinitionHandle;
    return true;
}

bool DRW_Underlay::encodeDwg(DRW::Version version, dwgBufferW *buf,
                             std::uint32_t bs, dwgBufferW *strBuf,
                             dwgBufferW *handleBuf) {
    (void)bs;
    if (!validatePayloadFields()
        || clipBoundary.size() > kMaxClipVertices
        || inverseClipBoundary.size() > kMaxClipVertices
        || (version <= DRW::AC1021 && !inverseClipBoundary.empty()))
        return false;

    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [&](dwgBufferW *buf, dwgBufferW *, dwgBufferW *handleBuf) {
            switch (kind) {
            case DGN:
                oType = kDwgClassNumDgn;
                break;
            case DWF:
                oType = kDwgClassNumDwf;
                break;
            case PDF:
            default:
                oType = kDwgClassNumPdf;
                break;
            }
            if (!encodeDwgCommon(version, buf))
                return false;

            const bool hasInverseClip = !inverseClipBoundary.empty() || (flags & 0x10) != 0;
            const std::uint8_t wireFlags =
                hasInverseClip ? static_cast<std::uint8_t>(flags | 0x10) : flags;

            buf->putExtrusion(extPoint, false);
            buf->put3BitDouble(position);
            buf->putBitDouble(rotation);
            buf->putBitDouble(scale.x);
            buf->putBitDouble(scale.y);
            buf->putBitDouble(scale.z);
            buf->putRawChar8(wireFlags);
            buf->putRawChar8(contrast);
            buf->putRawChar8(fade);
            buf->putBitLong(static_cast<std::int32_t>(clipBoundary.size()));
            for (const auto& vertex : clipBoundary) {
                buf->putRawDouble(vertex.x);
                buf->putRawDouble(vertex.y);
            }
            if (version > DRW::AC1021 && hasInverseClip) {
                buf->putBitShort(static_cast<std::uint16_t>(inverseClipBoundary.size()));
                for (const auto& vertex : inverseClipBoundary) {
                    buf->putRawDouble(vertex.x);
                    buf->putRawDouble(vertex.y);
                }
            }

            if (!encodeDwgEntHandle(version, buf, handleBuf))
                return false;
            putNullableHardPointerHandle(handleBuf ? handleBuf : buf, definitionHandle);
            return true;
        });
}

bool DRW_Text::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 40:
        height = reader->getDouble();
        break;
    case 41:
        widthscale = reader->getDouble();
        break;
    case 50:
        angle = reader->getDouble();
        break;
    case 51:
        oblique = reader->getDouble();
        break;
    case 71:
        textgen = reader->getInt32();
        break;
    case 72:
        alignH = (HAlign)reader->getInt32();
        break;
    case 73:
        alignV = (VAlign)reader->getInt32();
        break;
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes, text,
                reader->getUtf8String()))
            return false;
        break;
    case 7:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedStyleBytes, style,
                reader->getUtf8String()))
            return false;
        break;
    default:
        return DRW_Line::parseCode(code, reader);
    }

    return true;
}

void DRW_Text::applyExtrusion() {
    if (!haveExtrusion)
        return;

    // TEXT insertion and alignment points use OCS coordinates. Convert both
    // with the entity's arbitrary-axis basis; angle remains relative to the
    // OCS X axis and extPoint remains the plane normal.
    calculateAxis(extPoint);
    extrudePoint(extPoint, &basePoint);
    extrudePoint(extPoint, &secPoint);
}

void DRW_Text::resetDwgState() {
    DRW_Entity::reset();
    basePoint = DRW_Coord{0.0, 0.0, 0.0};
    secPoint = DRW_Coord{0.0, 0.0, 0.0};
    thickness = 0.0;
    extPoint = DRW_Coord{0.0, 0.0, 1.0};
    xAxisAngle = 0.0;
    height = 0.0;
    text.clear();
    m_dxfRetainedTextBytes = 0u;
    m_dxfRetainedStyleBytes = 0u;
    angle = 0.0;
    widthscale = 1.0;
    oblique = 0.0;
    style = "STANDARD";
    textgen = 0;
    alignH = HLeft;
    alignV = VBaseLine;
    styleH = dwgHandle{};
}

bool DRW_Text::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    DRW_DBG("\n***************************** parsing text *********************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;

 // DataFlags RC Used to determine presence of subsequent data, set to 0xFF for R14-
    std::uint8_t data_flags = 0x00;
    if (version > DRW::AC1014) {//2000+
        if (!readBoundedRawChar8(*buf, bodyEndBit, data_flags))
            return fail(); /* DataFlags RC Used to determine presence of subsequent data */
        DRW_DBG("data_flags: "); DRW_DBG(data_flags); DRW_DBG("\n");
        if ( !(data_flags & 0x01) ) { /* Elevation RD --- present if !(DataFlags & 0x01) */
            if (!readBoundedRawDouble(*buf, bodyEndBit, basePoint.z))
                return fail();
        }
    } else {//14-
        if (!readBoundedBitDouble(*buf, bodyEndBit, basePoint.z))
            return fail(); /* Elevation BD --- */
    }
    if (!readBoundedRawDouble(*buf, bodyEndBit, basePoint.x)
        || !readBoundedRawDouble(*buf, bodyEndBit, basePoint.y))
        return fail(); /* Insertion pt 2RD 10 */
    DRW_DBG("Insert point: "); DRW_DBGPT(basePoint.x, basePoint.y, basePoint.z); DRW_DBG("\n");
    if (version > DRW::AC1014) {//2000+
        if ( !(data_flags & 0x02) ) { /* Alignment pt 2DD 11 present if !(DataFlags & 0x02), use 10 & 20 values for 2 default values.*/
            if (!readBoundedDefaultDouble(*buf, bodyEndBit, basePoint.x,
                                          secPoint.x)
                || !readBoundedDefaultDouble(*buf, bodyEndBit, basePoint.y,
                                              secPoint.y))
                return fail();
        } else {
            secPoint = basePoint;
        }
    } else {//14-
        if (!readBoundedRawDouble(*buf, bodyEndBit, secPoint.x)
            || !readBoundedRawDouble(*buf, bodyEndBit, secPoint.y))
            return fail();  /* Alignment pt 2RD 11 */
    }
    secPoint.z = basePoint.z;
    DRW_DBG("Alignment: "); DRW_DBGPT(secPoint.x, secPoint.y, basePoint.z); DRW_DBG("\n");
    if (!readBoundedExtrusion(*buf, bodyEndBit, version > DRW::AC1014,
                              extPoint))
        return fail();
    DRW_DBG("Extrusion: "); DRW_DBGPT(extPoint.x, extPoint.y, extPoint.z); DRW_DBG("\n");
    if (!readBoundedThickness(*buf, bodyEndBit, version > DRW::AC1014,
                              thickness))
        return fail(); /* Thickness BD 39 */

    if (version > DRW::AC1014) {//2000+
        if ( !(data_flags & 0x04) ) { /* Oblique ang RD 51 present if !(DataFlags & 0x04) */
            if (!readBoundedRawDouble(*buf, bodyEndBit, oblique))
                return fail();
        }
        if ( !(data_flags & 0x08) ) { /* Rotation ang RD 50 present if !(DataFlags & 0x08) */
            if (!readBoundedRawDouble(*buf, bodyEndBit, angle))
                return fail();
        }
        if (!readBoundedRawDouble(*buf, bodyEndBit, height))
            return fail(); /* Height RD 40 */
        if ( !(data_flags & 0x10) ) { /* Width factor RD 41 present if !(DataFlags & 0x10) */
            if (!readBoundedRawDouble(*buf, bodyEndBit, widthscale))
                return fail();
        }
    } else {//14-
        if (!readBoundedBitDouble(*buf, bodyEndBit, oblique)
            || !readBoundedBitDouble(*buf, bodyEndBit, angle)
            || !readBoundedBitDouble(*buf, bodyEndBit, height)
            || !readBoundedBitDouble(*buf, bodyEndBit, widthscale))
            return fail(); /* Oblique/rotation/height/width BD */
    }
    oblique *= ARAD;
    angle *= ARAD;
    if (!std::isfinite(basePoint.x) || !std::isfinite(basePoint.y)
        || !std::isfinite(basePoint.z) || !std::isfinite(secPoint.x)
        || !std::isfinite(secPoint.y) || !std::isfinite(secPoint.z)
        || !std::isfinite(extPoint.x) || !std::isfinite(extPoint.y)
        || !std::isfinite(extPoint.z) || !std::isfinite(thickness)
        || !std::isfinite(oblique) || !std::isfinite(angle)
        || !std::isfinite(height) || !std::isfinite(widthscale))
        return fail();
    DRW_DBG("thickness: "); DRW_DBG(thickness); DRW_DBG(", Oblique ang: "); DRW_DBG(oblique); DRW_DBG(", Width: ");
    DRW_DBG(widthscale); DRW_DBG(", Rotation: "); DRW_DBG(angle); DRW_DBG(", height: "); DRW_DBG(height); DRW_DBG("\n");
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1021) {
        std::uint64_t ignoredBodyEndBit = 0;
        if (!entityBodyDataEndBit(*sBuf, version, objSize,
                                  ignoredBodyEndBit, &stringEndBit))
            return fail();
    }
    UTF8STRING parsedText;
    if (version > DRW::AC1018
        && currentDwgBit(sBuf) >= stringEndBit) {
        parsedText.clear();
    } else if (!readBoundedVariableText(*sBuf, stringEndBit, version,
                                        parsedText)) {
        return fail();
    }
    DRW_DBG("text string: "); DRW_DBG(parsedText.c_str());DRW_DBG("\n");
    //textgen, alignH, alignV always present in R14-, data_flags set in initialisation
    if ( !(data_flags & 0x20) ) { /* Generation BS 71 present if !(DataFlags & 0x20) */
        std::uint16_t parsedTextgen = 0;
        if (!readBoundedBitShort(*buf, bodyEndBit, parsedTextgen))
            return fail();
        textgen = parsedTextgen;
        DRW_DBG("textgen: "); DRW_DBG(textgen);
    }
    if ( !(data_flags & 0x40) ) { /* Horiz align. BS 72 present if !(DataFlags & 0x40) */
        std::uint16_t parsedAlignH = 0;
        if (!readBoundedBitShort(*buf, bodyEndBit, parsedAlignH))
            return fail();
        alignH = static_cast<HAlign>(parsedAlignH);
        DRW_DBG(", alignH: "); DRW_DBG(alignH);
    }
    if ( !(data_flags & 0x80) ) { /* Vert align. BS 73 present if !(DataFlags & 0x80) */
        std::uint16_t parsedAlignV = 0;
        if (!readBoundedBitShort(*buf, bodyEndBit, parsedAlignV))
            return fail();
        alignV = static_cast<VAlign>(parsedAlignV);
        DRW_DBG(", alignV: "); DRW_DBG(alignV);
    }
    DRW_DBG("\n");

    if (!buf->isGood() || !sBuf->isGood()
        || currentDwgBit(buf) > bodyEndBit
        || currentDwgBit(sBuf) > stringEndBit)
        return fail();

    /* Common Entity Handle Data */
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = buf->forkIndependent();
    ret = DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                        handleEndBit);
    if (!ret)
        return fail();

    dwgHandle parsedStyleH;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                              parsedStyleH)
        || !handleProbe.isGood() || !sBuf->isGood())
        return fail();

    *sourceBuf = handleProbe;
    text = std::move(parsedText);
    styleH = parsedStyleH;
    DRW_DBG("text style Handle: "); DRW_DBGHL(styleH.code, styleH.size, styleH.ref); DRW_DBG("\n");
    /* CRC X --- */
    return true;
}

bool DRW_RText::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // RTEXT's DXF layout is a TEXT subset (1 text, 7 style, 10/20/30 insertion,
    // 40 height, 50 rotation deg, 210/220/230 extrusion) plus a flags long (70)
    // that plain TEXT does not carry.
    if (70 == code) {
        m_rTextFlags = reader->getInt32();
        return true;
    }
    return DRW_Text::parseCode(code, reader);
}

bool DRW_RText::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    resetDwgState();
    m_rTextFlags = 0;
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        resetDwgState();
        m_rTextFlags = 0;
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    buf = &bodyProbe;
    dwgBuffer sBuff = buf->forkIndependent();
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018)   // 2007+ strings live in a separate stream
        sBuf = &sBuff;
    bool ret = DRW_Entity::parseDwg(version, buf, sBuf, bs);
    if (!ret)
        return fail();
    DRW_DBG("\n***************************** parsing rtext ********************************************\n");

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedBasePoint;
    DRW_Coord parsedExtrusion;
    double parsedAngle = 0.0;
    double parsedHeight = 0.0;
    std::uint16_t parsedFlags = 0;
    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedBasePoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedExtrusion)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedAngle)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedHeight)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedFlags)
        || !std::isfinite(parsedBasePoint.x)
        || !std::isfinite(parsedBasePoint.y)
        || !std::isfinite(parsedBasePoint.z)
        || !std::isfinite(parsedExtrusion.x)
        || !std::isfinite(parsedExtrusion.y)
        || !std::isfinite(parsedExtrusion.z)
        || !std::isfinite(parsedAngle)
        || !std::isfinite(parsedHeight))
        return fail();
    basePoint = parsedBasePoint;         // insertion 3BD
    secPoint = parsedBasePoint;          // no separate alignment point
    extPoint = parsedExtrusion;          // extrusion 3BD
    angle = parsedAngle * ARAD;          // rotation BD (radians) -> degrees
    height = parsedHeight;               // height BD
    m_rTextFlags = parsedFlags;          // flags BS
    if (!std::isfinite(angle))
        return fail();
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1021) {
        std::uint64_t ignoredBodyEndBit = 0;
        if (!entityBodyDataEndBit(*sBuf, version, objSize,
                                  ignoredBodyEndBit, &stringEndBit))
            return fail();
    }
    UTF8STRING parsedText;
    if (version > DRW::AC1018
        && currentDwgBit(sBuf) >= stringEndBit) {
        parsedText.clear();
    } else if (!readBoundedVariableText(*sBuf, stringEndBit, version,
                                        parsedText)) {
        return fail();
    }
    DRW_DBG("rtext string: "); DRW_DBG(parsedText.c_str()); DRW_DBG("\n");

    if (!buf->isGood() || !sBuf->isGood()
        || currentDwgBit(buf) > bodyEndBit
        || currentDwgBit(sBuf) > stringEndBit)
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
    dwgHandle parsedStyleH;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                              parsedStyleH)
        || !handleProbe.isGood() || !sBuf->isGood())
        return fail();

    *sourceBuf = handleProbe;
    text = std::move(parsedText);
    styleH = parsedStyleH;
    return true;
}

bool DRW_RText::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                          dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            oType = kDwgClassNum;
            if (!encodeDwgCommon(version, body))
                return false;

            body->put3BitDouble(basePoint);
            body->put3BitDouble(extPoint);
            body->putBitDouble(angle / ARAD);
            body->putBitDouble(height);
            body->putBitShort(bitShortFromInt(m_rTextFlags));
            (strings ? strings : body)->putVariableText(version, text);

            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            dwgBufferW *handleTarget = handles ? handles : body;
            putHardPointerHandle(handleTarget,
                                 (styleH.ref == 0) ? 0x13 : styleH.ref);
            return handleTarget->isGood();
        });
}

void DRW_ArcAlignedText::applyArcApproximation(){
    const double mid = 0.5 * (m_startAngle + m_endAngle);
    basePoint.x = m_center.x + m_radius * std::cos(mid);
    basePoint.y = m_center.y + m_radius * std::sin(mid);
    basePoint.z = m_center.z;
    secPoint = basePoint;
    // Baseline tangent to the arc at the mid-point; angle stored in degrees to
    // match DRW_Text (which the DWG path fills via `angle *= ARAD`).
    angle = (mid + M_PI_2) * ARAD;
    // Height from the text-size D2T string when parseable, else a fraction of
    // the radius so the approximation is at least visible.
    double h = 0.0;
    if (!DxfNumeric::parseFinitePrefix(m_textSize, h)) h = 0.0;
    if (h > 0.0)
        height = h;
    else if (height <= 0.0)
        height = 0.1 * m_radius;
}

static std::string arcAlignedD2T(double v){
    return DxfNumeric::formatDouble(v);
}

static std::string arcAlignedStringOrDefault(const UTF8STRING& value,
                                             const std::string& fallback){
    return value.empty() ? fallback : value;
}

bool DRW_ArcAlignedText::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                   std::uint32_t bs, dwgBufferW *strBuf,
                                   dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [&](dwgBufferW *body, dwgBufferW *strings, dwgBufferW *handles) {
            oType = kDwgClassNum;
            if (!encodeDwgCommon(version, body)) return false;

            dwgBufferW *sb = strings ? strings : body;
            sb->putVariableText(version, arcAlignedStringOrDefault(
                m_textSize, arcAlignedD2T(height > 0.0 ? height : 0.0)));
            sb->putVariableText(version, arcAlignedStringOrDefault(
                m_xScale, arcAlignedD2T(widthscale > 0.0 ? widthscale : 1.0)));
            sb->putVariableText(version,
                                arcAlignedStringOrDefault(m_charSpacing, "1"));
            sb->putVariableText(version, style.empty() ? "Standard" : style);
            sb->putVariableText(version, m_fontName);
            sb->putVariableText(version, m_bigFontName);
            sb->putVariableText(version, text);
            sb->putVariableText(version,
                                arcAlignedStringOrDefault(m_offsetFromArc, "0"));
            sb->putVariableText(version,
                                arcAlignedStringOrDefault(m_rightOffset, "0"));
            sb->putVariableText(version,
                                arcAlignedStringOrDefault(m_leftOffset, "0"));

            body->put3BitDouble(m_center);
            body->putBitDouble(m_radius);
            body->putBitDouble(m_startAngle);
            body->putBitDouble(m_endAngle);
            body->put3BitDouble(extPoint);
            body->putBitLong(static_cast<std::int32_t>(m_rawColor));
            body->putBitShort(bitShortFromInt(m_characterSet));
            body->putBitShort(bitShortFromInt(m_pitchAndFamily));
            body->putBitShort(bitShortFromInt(m_isShx));
            body->putBitShort(bitShortFromInt(m_isBold));
            body->putBitShort(bitShortFromInt(m_isItalic));
            body->putBitShort(bitShortFromInt(m_isUnderlined));
            body->putBitShort(bitShortFromInt(m_alignment));
            body->putBitShort(bitShortFromInt(m_isReverse));
            body->putBitShort(bitShortFromInt(m_wizardFlag));
            body->putBitShort(bitShortFromInt(m_textPosition));
            body->putBitShort(bitShortFromInt(m_textDirection));

            if (version <= DRW::AC1018)
                putNullableHardPointerHandle(body, m_arcHandle);
            if (!encodeDwgEntHandle(version, body, handles)) return false;
            if (version > DRW::AC1018)
                putNullableHardPointerHandle(
                    handles ? handles : body, m_arcHandle);
            return true;
        });
}

bool DRW_ArcAlignedText::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // ARCALIGNEDTEXT repurposes several TEXT codes (2/10/40/41/50/51/70…), so it
    // must not delegate those to DRW_Text; unknown codes fall through to the
    // AcDbEntity common parser.  Angles (50/51) are DXF degrees -> radians.
    const auto parseD2TField = [this, &reader](std::size_t index,
                                                UTF8STRING& destination) {
        // max_digits10 significant digits plus sign, decimal point and a
        // signed three-digit exponent fit in 24 bytes for every finite double.
        // Reserve the worst case before formatting and retaining the result.
        constexpr std::size_t kMaxD2TTextBytes =
            static_cast<std::size_t>(
                std::numeric_limits<double>::max_digits10) + 7u;
        const auto& budget = reader->retainedByteBudget();
        DxfReadRetainedReservation formattedOutput(budget,
                                                   kMaxD2TTextBytes);
        if (budget != nullptr && !formattedOutput.reserved())
            return false;
        std::string value = arcAlignedD2T(reader->getDouble());
        if (budget != nullptr) {
            if (value.size() > kMaxD2TTextBytes) {
                budget->reject();
                return false;
            }
            if (!formattedOutput.resize(value.size()))
                return false;
        }
        return replaceDxfRetainedStringField(
            reader, m_dxfRetainedD2TFieldBytes[index], destination,
            std::move(value), formattedOutput);
    };
    switch (code) {
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes, text,
                reader->getUtf8String()))
            return false;
        break;
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedFontNameBytes, m_fontName,
                reader->getUtf8String()))
            return false;
        break;
    case 3:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedBigFontNameBytes, m_bigFontName,
                reader->getUtf8String()))
            return false;
        break;
    case 7:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedStyleBytes, style,
                reader->getUtf8String()))
            return false;
        break;
    case 10:  m_center.x = reader->getDouble(); break;
    case 20:  m_center.y = reader->getDouble(); break;
    case 30:  m_center.z = reader->getDouble(); break;
    case 40:  m_radius = reader->getDouble(); break;
    case 41:
        if (!parseD2TField(0u, m_xScale))
            return false;
        break;
    case 42:
        if (!parseD2TField(1u, m_textSize))
            return false;
        break;
    case 43:
        if (!parseD2TField(2u, m_charSpacing))
            return false;
        break;
    case 44:
        if (!parseD2TField(3u, m_offsetFromArc))
            return false;
        break;
    case 45:
        if (!parseD2TField(4u, m_rightOffset))
            return false;
        break;
    case 46:
        if (!parseD2TField(5u, m_leftOffset))
            return false;
        break;
    case 50:  m_startAngle = reader->getDouble() / ARAD; break;
    case 51:  m_endAngle = reader->getDouble() / ARAD; break;
    case 70:  m_isReverse = reader->getInt32(); break;
    case 71:  m_textDirection = reader->getInt32(); break;
    case 72:  m_alignment = reader->getInt32(); break;
    case 73:  m_textPosition = reader->getInt32(); break;
    case 74:  m_isBold = reader->getInt32(); break;
    case 75:  m_isItalic = reader->getInt32(); break;
    case 76:  m_isUnderlined = reader->getInt32(); break;
    case 77:  m_characterSet = reader->getInt32(); break;
    case 78:  m_pitchAndFamily = reader->getInt32(); break;
    case 79:  m_isShx = reader->getInt32(); break;
    case 90:  m_rawColor = reader->getInt32(); break;
    case 210: extPoint.x = reader->getDouble(); break;
    case 220: extPoint.y = reader->getDouble(); break;
    case 230: extPoint.z = reader->getDouble(); break;
    case 280: m_wizardFlag = reader->getInt32(); break;
    default:  return DRW_Entity::parseCode(code, reader);
    }
    return true;
}

void DRW_ArcAlignedText::resetDwgState() {
    DRW_Text::resetDwgState();
    m_center = DRW_Coord{0.0, 0.0, 0.0};
    m_radius = 0.0;
    m_startAngle = 0.0;
    m_endAngle = 0.0;
    m_textSize.clear();
    m_xScale.clear();
    m_charSpacing.clear();
    m_offsetFromArc.clear();
    m_rightOffset.clear();
    m_leftOffset.clear();
    m_fontName.clear();
    m_bigFontName.clear();
    m_dxfRetainedFontNameBytes = 0u;
    m_dxfRetainedBigFontNameBytes = 0u;
    m_dxfRetainedD2TFieldBytes.fill(0u);
    m_rawColor = 0;
    m_characterSet = 0;
    m_pitchAndFamily = 0;
    m_isShx = 0;
    m_isBold = 0;
    m_isItalic = 0;
    m_isUnderlined = 0;
    m_alignment = 0;
    m_isReverse = 0;
    m_wizardFlag = 0;
    m_textPosition = 0;
    m_textDirection = 0;
    m_arcHandle = 0;
}

bool DRW_ArcAlignedText::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    // The arc reference is an optional trailer whose position depends on the
    // DWG version. Never carry it across a reused or truncated record.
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
    if (version > DRW::AC1018)   // 2007+ strings live in a separate stream
        sBuf = &sBuff;
    bool ret = DRW_Entity::parseDwg(version, buf, sBuf, bs);
    if (!ret)
        return fail();
    DRW_DBG("\n***************************** parsing arcalignedtext **********************************\n");

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1021) {
        std::uint64_t ignoredBodyEndBit = 0;
        if (!entityBodyDataEndBit(*sBuf, version, objSize,
                                  ignoredBodyEndBit, &stringEndBit))
            return fail();
    }

    UTF8STRING parsedTextSize;
    UTF8STRING parsedXScale;
    UTF8STRING parsedCharSpacing;
    UTF8STRING parsedStyle;
    UTF8STRING parsedFontName;
    UTF8STRING parsedBigFontName;
    UTF8STRING parsedText;
    UTF8STRING parsedOffsetFromArc;
    UTF8STRING parsedRightOffset;
    UTF8STRING parsedLeftOffset;
    if (!readBoundedVariableText(*sBuf, stringEndBit, version,
                                 parsedTextSize)
        || !readBoundedVariableText(*sBuf, stringEndBit, version,
                                    parsedXScale)
        || !readBoundedVariableText(*sBuf, stringEndBit, version,
                                    parsedCharSpacing)
        || !readBoundedVariableText(*sBuf, stringEndBit, version,
                                    parsedStyle)
        || !readBoundedVariableText(*sBuf, stringEndBit, version,
                                    parsedFontName)
        || !readBoundedVariableText(*sBuf, stringEndBit, version,
                                    parsedBigFontName)
        || !readBoundedVariableText(*sBuf, stringEndBit, version,
                                    parsedText)
        || !readBoundedVariableText(*sBuf, stringEndBit, version,
                                    parsedOffsetFromArc)
        || !readBoundedVariableText(*sBuf, stringEndBit, version,
                                    parsedRightOffset)
        || !readBoundedVariableText(*sBuf, stringEndBit, version,
                                    parsedLeftOffset))
        return fail();

    DRW_Coord parsedCenter;
    double parsedRadius = 0.0;
    double parsedStartAngle = 0.0;
    double parsedEndAngle = 0.0;
    DRW_Coord parsedExtPoint;
    std::int32_t parsedRawColor = 0;
    std::uint16_t parsedCharacterSet = 0;
    std::uint16_t parsedPitchAndFamily = 0;
    std::uint16_t parsedIsShx = 0;
    std::uint16_t parsedIsBold = 0;
    std::uint16_t parsedIsItalic = 0;
    std::uint16_t parsedIsUnderlined = 0;
    std::uint16_t parsedAlignment = 0;
    std::uint16_t parsedIsReverse = 0;
    std::uint16_t parsedWizardFlag = 0;
    std::uint16_t parsedTextPosition = 0;
    std::uint16_t parsedTextDirection = 0;
    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedCenter)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedRadius)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedStartAngle)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedEndAngle)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedExtPoint)
        || !readBoundedBitLong(*buf, bodyEndBit, parsedRawColor)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedCharacterSet)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedPitchAndFamily)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedIsShx)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedIsBold)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedIsItalic)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedIsUnderlined)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedAlignment)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedIsReverse)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedWizardFlag)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedTextPosition)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedTextDirection))
        return fail();
    DRW_DBG("arcalignedtext string: "); DRW_DBG(parsedText.c_str());
    DRW_DBG("\n");

    if (!buf->isGood() || !sBuf->isGood()
        || currentDwgBit(buf) > bodyEndBit
        || currentDwgBit(sBuf) > stringEndBit
        || !std::isfinite(parsedCenter.x) || !std::isfinite(parsedCenter.y)
        || !std::isfinite(parsedCenter.z) || !std::isfinite(parsedRadius)
        || parsedRadius < 0.0 || !std::isfinite(parsedStartAngle)
        || !std::isfinite(parsedEndAngle) || !std::isfinite(parsedExtPoint.x)
        || !std::isfinite(parsedExtPoint.y)
        || !std::isfinite(parsedExtPoint.z))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    // R2004- keeps the arc handle before the common handle stream; R2007+ after.
    dwgBuffer handleProbe = buf->forkIndependent();
    std::uint32_t parsedArcHandle = 0;
    if (version <= DRW::AC1018
        && proxyEntityHasBits(handleProbe, handleEndBit, 8)) {
        dwgHandle arcHandle;
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                                  arcHandle))
            return fail();
        parsedArcHandle = arcHandle.ref;
    }

    ret = DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                        handleEndBit);
    if (!ret)
        return fail();
    if (version > DRW::AC1018
        && proxyEntityHasBits(handleProbe, handleEndBit, 8)) {
        dwgHandle arcHandle;
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                                  arcHandle))
            return fail();
        parsedArcHandle = arcHandle.ref;
    }
    if (!handleProbe.isGood())
        return fail();

    *sourceBuf = handleProbe;
    m_textSize = std::move(parsedTextSize);
    m_xScale = std::move(parsedXScale);
    m_charSpacing = std::move(parsedCharSpacing);
    style = std::move(parsedStyle);
    m_fontName = std::move(parsedFontName);
    m_bigFontName = std::move(parsedBigFontName);
    text = std::move(parsedText);
    m_offsetFromArc = std::move(parsedOffsetFromArc);
    m_rightOffset = std::move(parsedRightOffset);
    m_leftOffset = std::move(parsedLeftOffset);
    m_center = parsedCenter;
    m_radius = parsedRadius;
    m_startAngle = parsedStartAngle;
    m_endAngle = parsedEndAngle;
    extPoint = parsedExtPoint;
    m_rawColor = parsedRawColor;
    m_characterSet = parsedCharacterSet;
    m_pitchAndFamily = parsedPitchAndFamily;
    m_isShx = parsedIsShx;
    m_isBold = parsedIsBold;
    m_isItalic = parsedIsItalic;
    m_isUnderlined = parsedIsUnderlined;
    m_alignment = parsedAlignment;
    m_isReverse = parsedIsReverse;
    m_wizardFlag = parsedWizardFlag;
    m_textPosition = parsedTextPosition;
    m_textDirection = parsedTextDirection;
    m_arcHandle = parsedArcHandle;
    applyArcApproximation();
    return true;
}

DRW_Attrib::~DRW_Attrib() = default;

DRW_Attrib::DRW_Attrib(const DRW_Attrib& o)
    : DRW_Text(o), m_dxfRetainedTagBytes(o.m_dxfRetainedTagBytes),
      tag(o.tag), attribFlags(o.attribFlags),
      m_fieldLength(o.m_fieldLength),
      lockPosition(o.lockPosition), attVersion(o.attVersion),
      m_attributeType(o.m_attributeType),
      keepDuplicateRecords(o.keepDuplicateRecords),
      hasDxfXrecord(o.hasDxfXrecord),
      m_r2018OuterAnnotativeData(o.m_r2018OuterAnnotativeData),
      m_r2018OuterAnnotativeUnknown(o.m_r2018OuterAnnotativeUnknown),
      m_r2018OuterAnnotativeAppHandle(o.m_r2018OuterAnnotativeAppHandle),
      m_r2018OuterAnnotativeAppIdName(o.m_r2018OuterAnnotativeAppIdName),
      mtext(o.mtext ? std::make_unique<DRW_MText>(*o.mtext) : nullptr) {
    // Subclass routing is parser state, not persisted ATTRIB data.  A copied
    // model must begin a fresh DXF subclass walk.
    dxfInAttributeSubclass = false;
    copyExtDataFrom(o);
}

DRW_Attrib& DRW_Attrib::operator=(const DRW_Attrib& o) {
    if (this != &o) {
        DRW_Text::operator=(o);
        m_dxfRetainedTagBytes = o.m_dxfRetainedTagBytes;
        tag = o.tag;
        attribFlags = o.attribFlags;
        m_fieldLength = o.m_fieldLength;
        lockPosition = o.lockPosition;
        attVersion = o.attVersion;
        m_attributeType = o.m_attributeType;
        keepDuplicateRecords = o.keepDuplicateRecords;
        hasDxfXrecord = o.hasDxfXrecord;
        m_r2018OuterAnnotativeData = o.m_r2018OuterAnnotativeData;
        m_r2018OuterAnnotativeUnknown = o.m_r2018OuterAnnotativeUnknown;
        m_r2018OuterAnnotativeAppHandle =
            o.m_r2018OuterAnnotativeAppHandle;
        m_r2018OuterAnnotativeAppIdName =
            o.m_r2018OuterAnnotativeAppIdName;
        mtext = o.mtext ? std::make_unique<DRW_MText>(*o.mtext) : nullptr;
        // Do not retain the destination parser's subclass mode after an
        // assignment; the copied model starts a fresh DXF walk.
        dxfInAttributeSubclass = false;
        dxfInAttributeXrecord = false;
        dxfAfterAttributeXrecord = false;
        m_dxfLegacyAttributeHeader = {};
        copyExtDataFrom(o);
    }
    return *this;
}

DRW_Attrib::DRW_Attrib(DRW_Attrib&&) noexcept = default;

DRW_Attrib& DRW_Attrib::operator=(DRW_Attrib&&) noexcept = default;

DRW_Insert::DRW_Insert(const DRW_Insert& o): DRW_Point(o),
    name(o.name), xscale(o.xscale), yscale(o.yscale), zscale(o.zscale),
    angle(o.angle), colcount(o.colcount), rowcount(o.rowcount),
    colspace(o.colspace), rowspace(o.rowspace),
    seqEndEntity(o.seqEndEntity
        ? std::make_shared<DRW_SeqEnd>(*o.seqEndEntity) : nullptr),
    blockRecH(o.blockRecH), seqendH(o.seqendH),
    attribHandles(o.attribHandles),
    m_dxfRetainedNameBytes(o.m_dxfRetainedNameBytes) {
    eType = DRW::INSERT;
    for (const auto& attribute : o.attlist)
        attlist.push_back(
            attribute ? std::make_shared<DRW_Attrib>(*attribute) : nullptr);
    clearParserCursor();
}

DRW_Insert& DRW_Insert::operator=(const DRW_Insert& o) {
    if (this != &o) {
        DRW_Point::operator=(o);
        eType = DRW::INSERT;
        name = o.name;
        xscale = o.xscale;
        yscale = o.yscale;
        zscale = o.zscale;
        angle = o.angle;
        colcount = o.colcount;
        rowcount = o.rowcount;
        colspace = o.colspace;
        rowspace = o.rowspace;
        blockRecH = o.blockRecH;
        seqendH = o.seqendH;
        attribHandles = o.attribHandles;
        m_dxfRetainedNameBytes = o.m_dxfRetainedNameBytes;
        seqEndEntity = o.seqEndEntity
            ? std::make_shared<DRW_SeqEnd>(*o.seqEndEntity) : nullptr;
        attlist.clear();
        for (const auto& attribute : o.attlist)
            attlist.push_back(
                attribute ? std::make_shared<DRW_Attrib>(*attribute) : nullptr);
        clearParserCursor();
    }
    return *this;
}

DRW_Insert::DRW_Insert(DRW_Insert&&) noexcept = default;

DRW_Insert& DRW_Insert::operator=(DRW_Insert&&) noexcept = default;

void DRW_Insert::applyExtrusion() {
    if (!haveExtrusion)
        return;

    // INSERT group 10 is a point in OCS. Keep its local angle and extrusion
    // normal so consumers can still construct the block's oriented frame.
    calculateAxis(extPoint);
    extrudePoint(extPoint, &basePoint);
}

DRW_HatchLoop::DRW_HatchLoop(const DRW_HatchLoop& rhs)
    : type(rhs.type), numedges(rhs.numedges),
      objlist(cloneHatchBoundaryEntities(rhs.objlist)),
      m_boundaryHandles(rhs.m_boundaryHandles) {}

DRW_HatchLoop& DRW_HatchLoop::operator=(const DRW_HatchLoop& rhs) {
    if (this != &rhs) {
        auto copies = cloneHatchBoundaryEntities(rhs.objlist);
        type = rhs.type;
        numedges = rhs.numedges;
        m_boundaryHandles = rhs.m_boundaryHandles;
        objlist.swap(copies);
    }
    return *this;
}

DRW_Coord DRW_Hatch::boundaryPointToWcs(
    const DRW_Coord& ocsPoint) const {
    DRW_Coord elevatedPoint(ocsPoint.x, ocsPoint.y,
                            basePoint.z + ocsPoint.z);
    if (!std::isfinite(elevatedPoint.z)) {
        DRW_Coord stableResult;
        if (transformOcsCoordinateWithZOffsetStable(
                extPoint, ocsPoint, basePoint.z, stableResult))
            return stableResult;
    }
    return transformOcsCoordinate(extPoint, elevatedPoint);
}

bool DRW_MLine::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                           dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs; (void)strBuf;
    if (!validatePayloadFields())
        return false;
    return encodeEntityDwgTransaction(
        oType, buf, nullptr, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            (void)strings;
            oType = 47;
            if (!encodeDwgCommon(version, body))
                return false;

            body->putBitDouble(scale);
            body->putRawChar8(justification);
            body->put3BitDouble(basePoint);
            body->putExtrusion(extPoint, false);
            body->putBitShort(static_cast<std::uint16_t>(openClosed));
            body->putRawChar8(numLines);
            body->putBitShort(numVerts);

            for (const auto &vertex : vertlist) {
                body->put3BitDouble(vertex.position);
                body->put3BitDouble(vertex.vertexDir);
                body->put3BitDouble(vertex.miterDir);
                for (int lineIndex = 0;
                     lineIndex < static_cast<int>(numLines); ++lineIndex) {
                    const auto &segments = vertex.segParms[lineIndex];
                    const auto &fills = vertex.areaFillParms[lineIndex];
                    body->putBitShort(
                        static_cast<std::uint16_t>(segments.size()));
                    for (double segment : segments)
                        body->putBitDouble(segment);
                    body->putBitShort(static_cast<std::uint16_t>(fills.size()));
                    for (double fill : fills)
                        body->putBitDouble(fill);
                }
            }

            if (!encodeDwgEntHandle(version, body, handles))
                return false;
            if (version > DRW::AC1014) {
                dwgBufferW *const handleOutput =
                    handles != nullptr ? handles : body;
                putNullableDwgReference(handleOutput, DRW::DwgHardPointer, styleHandle);
            }
            return true;
        });
}
