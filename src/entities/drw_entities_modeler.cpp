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
bool isValidSubDMeshCreaseValue(double value) noexcept;
}

namespace {
bool isValidSubDMeshCreaseValue(double value) noexcept{
    return std::isfinite(value) && (value == -1.0 || value >= 0.0);
}
}

bool DRW_ModelerGeometry::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedModelerUidBytes, m_dxfModelerUid,
                reader->takeString()))
            return false;
        m_hasDxfModelerUid = true;
        break;
    case 1:
    case 3: {
        const std::string_view text = reader->getStringView();
        std::size_t decodedBytes = 0u;
        for (std::size_t i = 0; i < text.size(); ++i) {
            if (text[i] == '^' && i + 1 < text.size()
                && text[i + 1] == ' ') {
                ++decodedBytes;
                ++i;
            } else {
                ++decodedBytes;
            }
        }
        const std::size_t separatorBytes =
            code == 1 && !m_dxfPayloadChunks.empty() ? 1u : 0u;
        if (decodedBytes
                > std::numeric_limits<std::size_t>::max() - separatorBytes)
            return false;
        const std::size_t retainedBytes = separatorBytes + decodedBytes;
        const std::size_t originalSize = m_rawBytes.size();
        if (originalSize > dwgSafety::MaxBufferSize
            || retainedBytes > dwgSafety::MaxBufferSize - originalSize
            || originalSize + retainedBytes
                > static_cast<std::size_t>(std::numeric_limits<int>::max())
            || m_dxfPayloadChunks.size()
                >= static_cast<std::size_t>(
                    std::numeric_limits<int>::max()))
            return false;
        const std::size_t nextChunkCount = m_dxfPayloadChunks.size() + 1u;
        if (!DRW::reserve(m_rawBytes,
                          static_cast<int>(originalSize + retainedBytes))
            || !DRW::reserve(m_dxfPayloadChunks,
                             static_cast<int>(nextChunkCount)))
            return false;
        DxfReadRetainedLeaseCheckpoint retainedCheckpoint(
            m_dxfRetainedStringLease);
        if (!retainDxfReadBytes(m_dxfRetainedStringLease,
                                reader->retainedByteBudget(), retainedBytes))
            return false;
        const std::size_t offset = originalSize + separatorBytes;
        try {
            if (separatorBytes != 0u)
                m_rawBytes.push_back(static_cast<std::uint8_t>('\n'));
            for (std::size_t i = 0; i < text.size(); ++i) {
                const char value = text[i];
                if (value == '^' && i + 1 < text.size()
                    && text[i + 1] == ' ') {
                    m_rawBytes.push_back(static_cast<std::uint8_t>('^'));
                    ++i;
                } else {
                    m_rawBytes.push_back(static_cast<std::uint8_t>(value));
                }
            }
            m_dxfPayloadChunks.emplace_back(code, offset, decodedBytes);
        } catch (...) {
            m_rawBytes.resize(originalSize);
            return false;
        }
        retainedCheckpoint.commit();
        break;
    }
    case 70: {
        const int value = reader->getInt32();
        if (value < 0 || value > std::numeric_limits<std::uint16_t>::max())
            return false;
        m_modelerVersion = static_cast<std::uint16_t>(value);
        break;
    }
    case 290: {
        const int value = reader->getInt32();
        if (value != 0 && value != 1)
            return false;
        m_dxfModelerFlag = value != 0;
        m_hasDxfModelerFlag = true;
        break;
    }
    case 350:
    case 360:
        m_historyHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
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
            const std::size_t offset = m_rawBytes.size();
            const std::size_t length = retainedBytes;
            if (m_dxfPayloadChunks.size()
                    >= static_cast<std::size_t>(
                        std::numeric_limits<int>::max())
                || !DRW::reserve(
                    m_dxfPayloadChunks,
                    static_cast<int>(m_dxfPayloadChunks.size() + 1u)))
                return false;
            if (!appendHexBytesChecked(m_rawBytes, hex,
                                       dwgSafety::MaxBufferSize))
                return false;
            try {
                m_dxfPayloadChunks.emplace_back(code, offset, length);
            } catch (...) {
                m_rawBytes.resize(offset);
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

void DRW_Mesh::resetDwgState() {
    DRW_Entity::reset();
    version = 2;
    blendCrease = false;
    subdivisionLevel = 0;
    subdivVertices.clear();
    vertices.clear();
    faces.clear();
    edges.clear();
    creases.clear();
    unknown = 0;
    propertyOverrides.clear();
    m_dxfMeshSubclassSeen = false;
    m_dxfState = 0;
    m_dxfVertexCount = -1;
    m_dxfPhaseCounts = {{-1, -1, -1}};
    m_dxfPending = 0;
    m_dxfEdgeFrom = -1;
    m_dxfOverrideEntityCount = -1;
    m_dxfOverridePropertyCount = -1;
}

bool DRW_Mesh::parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs){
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
    dwgBuffer *stringStream = v > DRW::AC1018 ? &stringProbe : nullptr;
    if (!DRW_Entity::parseDwg(v, &bodyProbe, stringStream, bs))
        return fail();
    buf = &bodyProbe;
    DRW_DBG("\n***************************** parsing MESH (AcDbSubDMesh) *****************\n");
    std::uint64_t bodyEndBit = 0;
    if (!entityBodyDataEndBit(
            stringStream != nullptr ? *stringStream : bodyProbe,
            v, objSize, bodyEndBit))
        return fail();

    auto readCount = [&](std::uint32_t minimumBitsPerItem,
                         std::uint32_t& count) {
        return readTableBodyCount(
            v, buf, static_cast<std::uint32_t>(bodyEndBit),
            DRW_Mesh::kMaxMeshItems, minimumBitsPerItem, count);
    };

    std::uint16_t parsedVersion = 0;
    bool parsedBlendCrease = false;
    std::int32_t parsedSubdivisionLevel = 0;
    if (!readBoundedBitShort(*buf, bodyEndBit, parsedVersion)
        || !readBoundedBit(*buf, bodyEndBit, parsedBlendCrease)
        || !readBoundedBitLong(*buf, bodyEndBit, parsedSubdivisionLevel)
        || parsedSubdivisionLevel < 0) {
        return fail();
    }

    std::uint32_t nVert = 0; // BL vertex count (92)
    if (!readCount(6, nVert)) return fail(); // minimum 3BD width
    std::vector<DRW_Coord> parsedVertices;
    if (!DRW::reserve(parsedVertices, static_cast<int>(nVert)))
        return fail();
    std::vector<std::vector<std::int32_t>> parsedFaces;
    std::vector<std::pair<std::int32_t, std::int32_t>> parsedEdges;
    std::vector<double> parsedCreases;
    for (std::uint32_t i = 0; i < nVert; ++i) {
        DRW_Coord point;
        if (!readBoundedBitCoord(*buf, bodyEndBit, point))
            return fail();
        parsedVertices.push_back(point);
    }
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!buf->isGood()
        || (stringStream != nullptr && !stringStream->isGood())
        || !std::all_of(parsedVertices.begin(), parsedVertices.end(), finite))
        return fail();

    // faces (93) is a FLAT BL stream of length num_faces; each face is
    // [count, idx0, idx1, ...]. num_faces is the stream length, not the polygon
    // count — group on the fly.
    std::uint32_t faceItems = 0;                      // BL face-list size (93)
    if (!readCount(2, faceItems)) return fail();
    // Every face consumes at least its count word from the stream, so the
    // bounded stream length is also an upper bound for the number of parsed
    // face records. Reserve that bound before publishing any local faces;
    // otherwise parsedFaces.push_back() could throw outside the guarded
    // reserve paths while this DWG record is being decoded.
    if (!DRW::reserve(parsedFaces, static_cast<int>(faceItems)))
        return fail();
    std::int32_t remaining = static_cast<std::int32_t>(faceItems);
    while (remaining > 0 && buf->isGood()) {
        std::int32_t cnt = 0;
        if (!readBoundedBitLong(*buf, bodyEndBit, cnt))
            return fail();
        --remaining;
        // A SubDMesh face must contain at least three vertex indices. Keep
        // DWG admission aligned with the typed model invariant and the DXF
        // reader before constructing or publishing the face record.
        if (cnt < 3 || cnt > remaining)
            return fail();
        std::vector<std::int32_t> face;
        if (!DRW::reserve(face, cnt))
            return fail();
        for (std::int32_t j = 0; j < cnt; ++j) {
            std::int32_t index = 0;
            if (!readBoundedBitLong(*buf, bodyEndBit, index))
                return fail();
            if (index < 0 || static_cast<std::uint32_t>(index) >= nVert)
                return fail();
            face.push_back(index);
            --remaining;
        }
        if (!buf->isGood()) return fail();
        parsedFaces.push_back(std::move(face));
    }
    if (remaining != 0 || !buf->isGood()) return fail();

    std::uint32_t nEdges = 0;                         // BL edge count (94)
    if (!readCount(4, nEdges)) return fail(); // two minimum-width BL values
    if (!DRW::reserve(parsedEdges, static_cast<int>(nEdges)))
        return fail();
    for (std::uint32_t i = 0; i < nEdges; ++i) {
        std::int32_t from = 0;
        std::int32_t to = 0;
        if (!readBoundedBitLong(*buf, bodyEndBit, from)
            || !readBoundedBitLong(*buf, bodyEndBit, to))
            return fail();
        if (from < 0 || to < 0
            || static_cast<std::uint32_t>(from) >= nVert
            || static_cast<std::uint32_t>(to) >= nVert)
            return fail();
        parsedEdges.emplace_back(from, to);
    }
    if (!buf->isGood()) return fail();

    std::uint32_t nCrease = 0;                        // BL crease count (95)
    if (!readCount(2, nCrease)
        || nCrease > parsedEdges.size())
        return fail(); // each crease value addresses an existing level-0 edge
    if (!DRW::reserve(parsedCreases, static_cast<int>(nCrease)))
        return fail();
    for (std::uint32_t i = 0; i < nCrease; ++i) {
        double crease = 0.0;
        if (!readBoundedBitDouble(*buf, bodyEndBit, crease)
            || !isValidSubDMeshCreaseValue(crease))
            return fail();
        parsedCreases.push_back(crease);
    }
    if (!buf->isGood()
        || !std::all_of(parsedCreases.begin(), parsedCreases.end(),
                        [](double value) { return std::isfinite(value); }))
        return fail();

    bool parsedUnknownB1 = false;
    bool parsedUnknownB2 = false;
    if (!readBoundedBit(*buf, bodyEndBit, parsedUnknownB1)
        || !readBoundedBit(*buf, bodyEndBit, parsedUnknownB2))
        return fail(); // trailing undocumented one-bit fields
    // The only physically witnessed tail is 10. It is also the BitLong-zero
    // encoding consumed by ACadSharp/dwgTs, so this profile is unambiguous
    // across the competing body schemas. Other bit pairs may be alternate
    // flags or the prefix of a nonzero BitLong; do not publish a typed record
    // until a producer trace resolves that distinction.
    if (!parsedUnknownB1 || parsedUnknownB2)
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, v, objSize, bs, handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(v, &handleProbe, true, handleEndBit)
        || !handleProbe.isGood())
        return fail();
    vertices = std::move(parsedVertices);
    faces = std::move(parsedFaces);
    edges = std::move(parsedEdges);
    creases = std::move(parsedCreases);
    version = parsedVersion;
    blendCrease = parsedBlendCrease;
    subdivisionLevel = parsedSubdivisionLevel;
    unknown = (parsedUnknownB1 ? 1 : 0) | (parsedUnknownB2 ? 2 : 0);
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_Mesh::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    const auto assignVertexComponent = [this, &reader](
            std::size_t componentSlot, int component) {
        if (m_dxfState != 92 || m_dxfVertexCount < 0
            || componentSlot >= m_dxfPhaseCounts.size())
            return false;
        std::int32_t& componentCount = m_dxfPhaseCounts[componentSlot];
        if (componentCount < 0 || componentCount >= m_dxfVertexCount)
            return false;
        const std::size_t pointIndex = static_cast<std::size_t>(componentCount);
        if (pointIndex > vertices.size())
            return false;
        if (pointIndex == vertices.size())
            vertices.emplace_back();

        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        if (component == 0)
            vertices[pointIndex].x = value;
        else if (component == 1)
            vertices[pointIndex].y = value;
        else
            vertices[pointIndex].z = value;
        ++componentCount;
        return true;
    };
    try {
    switch (code) {
    case 71: {
        const std::int32_t value = reader->getInt32();
        if (value < 0 || value > std::numeric_limits<std::int16_t>::max())
            return false;
        version = static_cast<std::uint16_t>(value);
        return true;
    }
    case 72: {
        const std::int32_t value = reader->getInt32();
        if (value != 0 && value != 1)
            return false;
        blendCrease = value != 0;
        return true;
    }
    case 91: {
        const std::int32_t value = reader->getInt32();
        if (m_dxfOverrideEntityCount >= 0) {
            if (m_dxfState != 96
                || (!propertyOverrides.empty() && m_dxfOverridePropertyCount != 0)
                || propertyOverrides.size() >= static_cast<std::size_t>(m_dxfOverrideEntityCount))
                return false;
            propertyOverrides.push_back({value, {}});
            m_dxfOverridePropertyCount = -1;
            return true;
        }
        if (value < 0)
            return false;
        subdivisionLevel = value;
        return true;
    }
    case 100:
        if (reader->getStringView() == "AcDbSubDMesh")
            m_dxfMeshSubclassSeen = true;
        return true;
    case 92: { // base-vertex count; later 92 values belong to overrides
        if (!m_dxfMeshSubclassSeen)
            return DRW_Entity::parseCode(code, reader);
        if (m_dxfVertexCount >= 0) {
            if (m_dxfOverrideEntityCount < 0 || m_dxfState != 96
                || propertyOverrides.empty() || m_dxfOverridePropertyCount >= 0)
                return false;
            const std::int32_t count = reader->getInt32();
            if (!isValidCount(count, 4))
                return false;
            if (!DRW::reserve(propertyOverrides.back().propertyTypes, count))
                return false;
            m_dxfOverridePropertyCount = count;
            return true;
        }
        const std::int32_t count = reader->getInt32();
        if (!isValidCount(count, DRW_Mesh::kMaxMeshItems))
            return false;
        if (!DRW::reserve(vertices, count))
            return false;
        m_dxfVertexCount = count;
        m_dxfState = 92;
        m_dxfPhaseCounts = {{0, 0, 0}};
        m_dxfPending = 0;
        return true;
    }
    case 10:
        return assignVertexComponent(0u, 0);
    case 20:
        return assignVertexComponent(1u, 1);
    case 30:
        return assignVertexComponent(2u, 2);
    case 93: { // face-list item count
        if (m_dxfVertexCount < 0
            || m_dxfPhaseCounts[0] != m_dxfVertexCount
            || m_dxfPhaseCounts[1] != m_dxfVertexCount
            || m_dxfPhaseCounts[2] != m_dxfVertexCount
            || vertices.size() != static_cast<std::size_t>(m_dxfVertexCount))
            return false;
        const std::int32_t count = reader->getInt32();
        if (!isValidCount(count, DRW_Mesh::kMaxMeshItems))
            return false;
        const std::size_t additionalFaces =
            static_cast<std::size_t>(count) / 4u;
        if (faces.size() > static_cast<std::size_t>(DRW_Mesh::kMaxMeshItems)
            || additionalFaces > static_cast<std::size_t>(DRW_Mesh::kMaxMeshItems)
                - faces.size()
            || !DRW::reserve(faces, static_cast<int>(faces.size() + additionalFaces)))
            return false;
        m_dxfState = 93;
        m_dxfPhaseCounts = {{count, -1, -1}};
        m_dxfPending = 0;
        return true;
    }
    case 94: { // edge count; each edge consumes two code-90 values
        if (m_dxfPhaseCounts[0] != 0 || m_dxfPending != 0)
            return false;
        const std::int32_t count = reader->getInt32();
        if (!isValidCount(count, DRW_Mesh::kMaxMeshItems))
            return false;
        if (!DRW::reserve(edges, count))
            return false;
        m_dxfState = 94;
        m_dxfPhaseCounts[1] = count * 2;
        m_dxfEdgeFrom = -1;
        return true;
    }
    case 90: {
        const std::int32_t val = reader->getInt32();
        if (m_dxfState == 95) {
            if (m_dxfPhaseCounts[2] != 0)
                return false;
            if (m_dxfOverrideEntityCount >= 0)
                return false;
            if (!isValidCount(val, DRW_Mesh::kMaxMeshItems))
                return false;
            if (!DRW::reserve(propertyOverrides, val))
                return false;
            m_dxfOverrideEntityCount = val;
            m_dxfOverridePropertyCount = val == 0 ? 0 : -1;
            m_dxfState = 96;
        } else if (m_dxfState == 96) {
            if (m_dxfOverrideEntityCount < 0 || propertyOverrides.empty()
                || m_dxfOverridePropertyCount <= 0 || val < 0 || val > 3)
                return false;
            propertyOverrides.back().propertyTypes.push_back(val);
            --m_dxfOverridePropertyCount;
        } else if (m_dxfState == 93) {
            if (m_dxfPhaseCounts[0] <= 0)
                return false;
            if (m_dxfPending == 0) {
                if (val < 3 || val > m_dxfPhaseCounts[0] - 1)
                    return false;
                faces.emplace_back();
                if (!DRW::reserve(faces.back(), val)) {
                    faces.pop_back();
                    return false;
                }
                m_dxfPending = val;
                --m_dxfPhaseCounts[0];
            } else {
                if (val < 0 || val >= m_dxfVertexCount)
                    return false;
                if (!faces.empty())
                    faces.back().push_back(val);
                --m_dxfPhaseCounts[0];
                --m_dxfPending;
            }
        } else if (m_dxfState == 94) {
            if (m_dxfPhaseCounts[1] <= 0 || val < 0 || val >= m_dxfVertexCount)
                return false;
            --m_dxfPhaseCounts[1];
            if (m_dxfEdgeFrom < 0)
                m_dxfEdgeFrom = val;
            else {
                edges.emplace_back(m_dxfEdgeFrom, val);
                m_dxfEdgeFrom = -1;
            }
        } else {
            return false;
        }
        return true;
    }
    case 95: { // edge crease count
        if (m_dxfPhaseCounts[1] != 0 || m_dxfEdgeFrom != -1)
            return false;
        const std::int32_t count = reader->getInt32();
        if (!isValidCount(count, DRW_Mesh::kMaxMeshItems)
            || static_cast<std::size_t>(count) > edges.size())
            return false;
        if (!DRW::reserve(creases, count))
            return false;
        m_dxfState = 95;
        m_dxfPhaseCounts[2] = count;
        return true;
    }
    case 140:
        if (m_dxfState != 95 || m_dxfPhaseCounts[2] <= 0)
            return false;
        {
            const double value = reader->getDouble();
            if (!isValidSubDMeshCreaseValue(value))
                return false;
            creases.push_back(value);
        }
        --m_dxfPhaseCounts[2];
        return true;
    default:
        return DRW_Entity::parseCode(code, reader);
    }
    } catch (...) {
        return false;
    }
}

bool DRW_Mesh::validateGeometry() const {
    if (!subdivVertices.empty() || subdivisionLevel < 0
        || vertices.size() > static_cast<std::size_t>(kMaxMeshItems)
        || edges.size() > static_cast<std::size_t>(kMaxMeshItems)
        || faces.size() > static_cast<std::size_t>(kMaxMeshItems)
        || creases.size() > static_cast<std::size_t>(kMaxMeshItems)
        || creases.size() > edges.size())
        return false;

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!std::all_of(vertices.cbegin(), vertices.cend(), finite)
        || !std::all_of(creases.cbegin(), creases.cend(),
                        isValidSubDMeshCreaseValue))
        return false;
    std::int32_t faceStreamCount = 0;
    for (const auto& face : faces) {
        if (face.size() < 3
            || face.size() > static_cast<std::size_t>(kMaxMeshItems - 1)
            || faceStreamCount > kMaxMeshItems
                - static_cast<std::int32_t>(face.size() + 1))
            return false;
        for (std::int32_t index : face) {
            if (index < 0
                || static_cast<std::size_t>(index) >= vertices.size())
                return false;
        }
        faceStreamCount += static_cast<std::int32_t>(face.size() + 1);
    }
    for (const auto& edge : edges) {
        if (edge.first < 0 || edge.second < 0
            || static_cast<std::size_t>(edge.first) >= vertices.size()
            || static_cast<std::size_t>(edge.second) >= vertices.size())
            return false;
    }
    return true;
}

bool DRW_Mesh::validateDxf() const {
    if (!m_dxfMeshSubclassSeen
        || m_dxfVertexCount < 0
        || vertices.size() != static_cast<std::size_t>(m_dxfVertexCount)
        || m_dxfPhaseCounts[0] != 0
        || m_dxfPending != 0
        || m_dxfPhaseCounts[1] != 0
        || m_dxfEdgeFrom != -1
        || m_dxfPhaseCounts[2] != 0
        || (m_dxfOverrideEntityCount >= 0
            && (m_dxfOverridePropertyCount < 0
                || m_dxfOverridePropertyCount != 0
                || propertyOverrides.size() != static_cast<std::size_t>(m_dxfOverrideEntityCount))))
        return false;
    for (const auto& overrideData : propertyOverrides) {
        if (overrideData.subEntityMarker < 0
            || overrideData.propertyTypes.size() > 4u)
            return false;
        if (!std::all_of(overrideData.propertyTypes.cbegin(),
                         overrideData.propertyTypes.cend(),
                         [](std::int32_t type) { return type >= 0 && type <= 3; }))
            return false;
    }
    return validateGeometry();
}

bool DRW_Mesh::validateDxfOutput() const {
    if (version > static_cast<std::uint16_t>(std::numeric_limits<std::int16_t>::max())
        || propertyOverrides.size() > static_cast<std::size_t>(kMaxMeshItems)
        // The trailing DWG-only flags have no DXF group-code mapping.
        || unknown != 0)
        return false;
    for (const auto& overrideData : propertyOverrides) {
        if (overrideData.subEntityMarker < 0
            || overrideData.propertyTypes.size() > 4u
            || !std::all_of(overrideData.propertyTypes.cbegin(),
                            overrideData.propertyTypes.cend(),
                            [](std::int32_t type) { return type >= 0 && type <= 3; }))
            return false;
    }
    return validateGeometry();
}

bool DRW_Mesh::encodeDwg(DRW::Version dwgVersion, dwgBufferW *buf, std::uint32_t bs,
                         dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs; (void)strBuf;
    // The current DWG MESH encoder covers the base cage only. DXF's
    // propertyOverrides stream has no verified DWG mapping here; refusing it
    // prevents a successful write from silently dropping caller data.
    // The observed cross-reader profile is the bit sequence 10: LibreDWG
    // describes it as flags (1,0), while ACadSharp/dwgTs decode it as
    // BitLong zero. Emit that canonical sequence for the model's default
    // value and for a record read from this profile. Other values have no
    // discriminating producer evidence and are refused.
    if (!propertyOverrides.empty() || (unknown != 0 && unknown != 1)
        || !validateGeometry())
        return false;

    std::int32_t faceStreamCount = 0;
    for (const auto& face : faces)
        faceStreamCount += static_cast<std::int32_t>(face.size() + 1);

    return encodeEntityDwgTransaction(
        oType, buf, nullptr, handleBuf,
        [this, dwgVersion, faceStreamCount](dwgBufferW *body,
                                            dwgBufferW *strings,
                                            dwgBufferW *handles) {
            (void)strings;
            oType = kDwgClassNum;
            if (!encodeDwgCommon(dwgVersion, body))
                return false;

            body->putBitShort(version);
            body->putBit(blendCrease ? 1 : 0);

            body->putBitLong(subdivisionLevel);

            body->putBitLong(static_cast<std::int32_t>(vertices.size()));
            for (const DRW_Coord& vertex : vertices)
                body->put3BitDouble(vertex);

            body->putBitLong(faceStreamCount);
            for (const auto& face : faces) {
                body->putBitLong(static_cast<std::int32_t>(face.size()));
                for (std::int32_t index : face)
                    body->putBitLong(index);
            }

            body->putBitLong(static_cast<std::int32_t>(edges.size()));
            for (const auto& edge : edges) {
                body->putBitLong(edge.first);
                body->putBitLong(edge.second);
            }

            body->putBitLong(static_cast<std::int32_t>(creases.size()));
            for (double crease : creases)
                body->putBitDouble(crease);

            body->putBit(1u);
            body->putBit(0u);

            return encodeDwgEntHandle(dwgVersion, body, handles);
        });
}

bool DRW_Shape::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedStyleNameBytes, m_styleName,
                reader->getUtf8String()))
            return false;
        break;
    case 10:
        m_insertionPoint.x = reader->getDouble();
        break;
    case 20:
        m_insertionPoint.y = reader->getDouble();
        break;
    case 30:
        m_insertionPoint.z = reader->getDouble();
        break;
    case 39:
        m_thickness = reader->getDouble();
        break;
    case 40:
        m_scale = reader->getDouble();
        break;
    case 41:
        m_widthFactor = reader->getDouble();
        break;
    case 50:
        m_rotation = reader->getDouble() / ARAD;
        break;
    case 51:
        m_oblique = reader->getDouble() / ARAD;
        break;
    case 210:
        m_extrusion.x = reader->getDouble();
        break;
    case 220:
        m_extrusion.y = reader->getDouble();
        break;
    case 230:
        m_extrusion.z = reader->getDouble();
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }
    return true;
}

void DRW_Shape::resetDwgState() {
    DRW_Entity::reset();
    m_insertionPoint = DRW_Coord{0.0, 0.0, 0.0};
    m_scale = 1.0;
    m_rotation = 0.0;
    m_widthFactor = 1.0;
    m_oblique = 0.0;
    m_thickness = 0.0;
    m_shapeIndex = 0;
    m_extrusion = DRW_Coord{0.0, 0.0, 1.0};
    m_shapeFileHandle = 0;
    m_styleName.clear();
    m_dxfRetainedStyleNameBytes = 0u;
    m_objectSize = 0;
    m_bodyBitSize = 0;
    m_rawBytes.clear();
}

bool DRW_Shape::parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs){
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

    m_bodyBitSize = bs;
    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    if (!DRW_Entity::parseDwgCommon(v, &bodyProbe, bs))
        return fail();
    DRW_DBG("\n***************************** parsing SHAPE *****************************\n");

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord insertionPoint;
    DRW_Coord extrusion;
    double scale = 0.0;
    double rotation = 0.0;
    double widthFactor = 0.0;
    double oblique = 0.0;
    double thickness = 0.0;
    std::uint16_t shapeIndex = 0;
    if (!readBounded3BitDouble(bodyProbe, bodyEndBit, insertionPoint)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, scale)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, rotation)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, widthFactor)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, oblique)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, thickness)
        || !readBoundedBitShort(bodyProbe, bodyEndBit, shapeIndex)
        || !readBounded3BitDouble(bodyProbe, bodyEndBit, extrusion))
        return fail();
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!bodyProbe.isGood() || !finite(insertionPoint) || !finite(extrusion)
        || !std::isfinite(scale) || !std::isfinite(rotation)
        || !std::isfinite(widthFactor) || !std::isfinite(oblique)
        || !std::isfinite(thickness))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, v, objSize, bs, handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(v, &handleProbe, true, handleEndBit)
        || !handleProbe.isGood())
        return fail();

    // DwgObjectFrame removes the CRC trailer before exposing the body. The
    // SHAPEFILE hard pointer is therefore mandatory and must be parsed even
    // when only its exact handle bytes remain.
    dwgHandle shapeFileH;
    if (!readBoundedDwgHandleWithRole(handleProbe, handleEndBit, 0,
                                      DwgHandleReferenceRole::HardPointer,
                                      shapeFileH)
        || shapeFileH.ref == 0)
        return fail();

    m_insertionPoint = insertionPoint;
    m_scale = scale;
    m_rotation = rotation;
    m_widthFactor = widthFactor;
    m_oblique = oblique;
    m_thickness = thickness;
    m_shapeIndex = shapeIndex;
    m_extrusion = extrusion;
    m_shapeFileHandle = shapeFileH.ref;
    DRW_DBG(" SHAPEFILE Handle: ");
    DRW_DBGHL(shapeFileH.code, shapeFileH.size, shapeFileH.ref);
    DRW_DBG("\n");
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_Shape::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                          dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs; (void)strBuf;
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
               && std::isfinite(point.z);
    };
    if (!finite(m_insertionPoint) || !finite(m_extrusion)
        || !std::isfinite(m_scale) || !std::isfinite(m_rotation)
        || !std::isfinite(m_widthFactor) || !std::isfinite(m_oblique)
        || !std::isfinite(m_thickness) || m_shapeFileHandle == 0) {
        return false;
    }
    return encodeEntityDwgTransaction(
        oType, buf, nullptr, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            (void)strings;
            oType = 33; // SHAPE class id — see dwgreader.cpp case 33
            if (!encodeDwgCommon(version, body))
                return false;

            body->put3BitDouble(m_insertionPoint);
            body->putBitDouble(m_scale);
            body->putBitDouble(m_rotation);
            body->putBitDouble(m_widthFactor);
            body->putBitDouble(m_oblique);
            body->putBitDouble(m_thickness);
            body->putBitShort(m_shapeIndex);
            body->put3BitDouble(m_extrusion);

            if (!encodeDwgEntHandle(version, body, handles))
                return false;

            dwgHandle styleHandle;
            styleHandle.code = DRW::DwgHardPointer;
            styleHandle.ref = m_shapeFileHandle;
            styleHandle.size = 0;
            for (std::uint32_t value = m_shapeFileHandle; value != 0;
                 value >>= 8)
                ++styleHandle.size;
            (handles != nullptr ? handles : body)->putHandle(styleHandle);
            return true;
        });
}

bool DRW_Ole2Frame::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    const auto readUnsigned = [&](std::uint32_t maximum,
                                  std::uint32_t& target) {
        const int value = reader->getInt32();
        if (value < 0 || static_cast<std::uint32_t>(value) > maximum)
            return false;
        target = static_cast<std::uint32_t>(value);
        return true;
    };

    switch (code) {
    case 100: {
        const std::string_view subclass = reader->getStringView();
        m_dxfOleSubclassSeen = subclass == "AcDbOle2Frame";
        break;
    }
    case 3:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedOleClientBytes, m_oleClient,
                reader->getUtf8String()))
            return false;
        break;
    case 10:
        m_pt1.x = reader->getDouble();
        break;
    case 20:
        m_pt1.y = reader->getDouble();
        break;
    case 30:
        m_pt1.z = reader->getDouble();
        break;
    case 11:
        m_pt2.x = reader->getDouble();
        break;
    case 21:
        m_pt2.y = reader->getDouble();
        break;
    case 31:
        m_pt2.z = reader->getDouble();
        break;
    case 70: {
        std::uint32_t value = 0;
        if (!readUnsigned(std::numeric_limits<std::uint16_t>::max(), value))
            return false;
        m_oleVersion = static_cast<std::uint16_t>(value);
        break;
    }
    case 71: {
        std::uint32_t value = 0;
        if (!readUnsigned(std::numeric_limits<std::uint16_t>::max(), value))
            return false;
        m_flags = static_cast<std::uint16_t>(value);
        break;
    }
    case 72: {
        std::uint32_t value = 0;
        if (!readUnsigned(std::numeric_limits<std::uint16_t>::max(), value))
            return false;
        m_mode = static_cast<std::uint16_t>(value);
        break;
    }
    case 73: {
        std::uint32_t value = 0;
        if (!readUnsigned(std::numeric_limits<std::uint8_t>::max(), value))
            return false;
        m_lockAspect = static_cast<std::uint8_t>(value);
        break;
    }
    case 90: {
        std::uint32_t value = 0;
        if (!readUnsigned(kMaxOlePayloadBytes, value))
            return false;
        m_declaredPayloadLength = value;
        m_dxfPayloadLengthSpecified = true;
        m_payloadPresent = value != 0;
        break;
    }
    case 310: {
        if (!m_dxfOleSubclassSeen && !m_dxfPayloadLengthSpecified)
            return DRW_Entity::parseCode(code, reader);
        const std::string_view hex = reader->getStringView();
        if ((hex.size() & 1u) != 0u)
            return false;
        const std::size_t byteCount = hex.size() / 2u;
        if (m_payloadBytes.size() > kMaxOlePayloadBytes
            || byteCount > kMaxOlePayloadBytes
                              - std::min(m_payloadBytes.size(),
                                         static_cast<std::size_t>(
                                             kMaxOlePayloadBytes))) {
            m_payloadTooLarge = m_payloadBytes.size() > kMaxOlePayloadBytes
                || byteCount > kMaxOlePayloadBytes
                                   - std::min(m_payloadBytes.size(),
                                              static_cast<std::size_t>(
                                                  kMaxOlePayloadBytes));
            return false;
        }
        if (!appendHexBytesChecked(m_payloadBytes, hex,
                                   kMaxOlePayloadBytes))
            return false;
        m_payloadPresent = true;
        break;
    }
    default:
        return DRW_Entity::parseCode(code, reader);
    }
    return true;
}

void DRW_Ole2Frame::resetDwgState() {
    DRW_Entity::reset();
    m_flags = 0;
    m_mode = 0;
    m_declaredPayloadLength = 0;
    m_payloadByteCount = 0;
    m_payloadStartBit = 0;
    m_payloadPresent = false;
    m_payloadTruncated = false;
    m_payloadTooLarge = false;
    m_hasR2000TrailingByte = false;
    m_r2000TrailingByte = 0;
    m_objectSize = 0;
    m_bodyBitSize = 0;
    m_payloadBytes.clear();
    m_pt1 = DRW_Coord{0.0, 0.0, 0.0};
    m_pt2 = DRW_Coord{0.0, 0.0, 0.0};
    m_lockAspect = 3;
    m_dxfPayloadLengthSpecified = false;
    m_dxfOleSubclassSeen = false;
    m_oleVersion = 2;
    m_oleClient = "OLE";
    m_dxfRetainedOleClientBytes = 0u;
    m_rawBytes.clear();
}

bool DRW_Ole2Frame::parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs){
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

    m_bodyBitSize = bs;
    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    if (!DRW_Entity::parseDwgCommon(v, &bodyProbe, bs))
        return fail();
    DRW_DBG("\n***************************** parsing OLE2FRAME ************************\n");

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint16_t parsedFlags = 0;
    std::uint16_t parsedMode = 0;
    std::int32_t declaredLength = 0;
    if (!readBoundedBitShort(bodyProbe, bodyEndBit, parsedFlags)
        || (v > DRW::AC1014
            && !readBoundedBitShort(bodyProbe, bodyEndBit, parsedMode))
        || !readBoundedBitLong(bodyProbe, bodyEndBit, declaredLength)
        || declaredLength < 0
        || static_cast<std::uint32_t>(declaredLength) > kMaxOlePayloadBytes)
        return fail();

    const std::uint64_t payloadStartBit = currentDwgBit(&bodyProbe);
    const auto bodyRemainingBits = [&](const dwgBuffer& cursor,
                                       std::uint64_t& remaining) {
        const std::uint64_t currentBit = currentDwgBit(&cursor);
        if (v > DRW::AC1014 && objSize != 0) {
            if (currentBit > bodyEndBit)
                return false;
            remaining = bodyEndBit - currentBit;
            return true;
        }
        const int bytes = cursor.numRemainingBytes();
        if (bytes < 0)
            return false;
        remaining = static_cast<std::uint64_t>(bytes) * 8u;
        return true;
    };

    std::uint64_t remainingBits = 0;
    if (!bodyRemainingBits(bodyProbe, remainingBits))
        return fail();
    const std::uint64_t trailingBits = v > DRW::AC1014 ? 8u : 0u;
    if (remainingBits < trailingBits
        || static_cast<std::uint64_t>(declaredLength)
               > (remainingBits - trailingBits) / 8u)
        return fail();

    std::vector<std::uint8_t> payload;
    if (!DRW::resize(payload, declaredLength))
        return fail();
    if (!readBoundedBytes(bodyProbe, bodyEndBit, payload.data(),
                          payload.size()))
        return fail();

    std::uint8_t trailingByte = 0;
    bool hasTrailingByte = false;
    if (v > DRW::AC1014) {
        if (!bodyRemainingBits(bodyProbe, remainingBits)
            || (remainingBits != 0 && remainingBits < 8))
            return fail();
        if (remainingBits >= 8) {
            if (!readBoundedRawChar8(bodyProbe, bodyEndBit, trailingByte))
                return fail();
            hasTrailingByte = true;
        }
    }

    // Decode the frame rectangle (DXF 10/11) from the OLE header. AutoCAD/ODA do
    // NOT store pt1/pt2 as DWG fields; they live in the first ~0x80 bytes of the
    // payload as raw little-endian doubles. Guarded so a non-finite/short
    // payload simply leaves both points at the origin.
    DRW_Coord point1;
    DRW_Coord point2;
    if (payload.size() >= 0x4a && payload[0] == 0x80) {
        auto rd = [&](std::size_t off) {
            double value = 0.0;
            std::memcpy(&value, payload.data() + off, sizeof(double));
            return value;
        };
        const DRW_Coord upperLeft(rd(0x02), rd(0x0a), rd(0x12));
        const DRW_Coord lowerRight(rd(0x32), rd(0x3a), rd(0x42));
        if (std::isfinite(upperLeft.x) && std::isfinite(upperLeft.y)
            && std::isfinite(upperLeft.z) && std::isfinite(lowerRight.x)
            && std::isfinite(lowerRight.y) && std::isfinite(lowerRight.z)) {
            point1 = upperLeft;
            point2 = lowerRight;
        }
    }

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, v, objSize, bs, handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(v, &handleProbe, true, handleEndBit)
        || !handleProbe.isGood())
        return fail();

    m_flags = parsedFlags;
    m_mode = parsedMode;
    m_declaredPayloadLength = static_cast<std::uint32_t>(declaredLength);
    m_payloadStartBit = payloadStartBit;
    m_payloadPresent = declaredLength > 0;
    m_payloadByteCount = static_cast<std::uint32_t>(declaredLength);
    m_payloadBytes = std::move(payload);
    m_hasR2000TrailingByte = hasTrailingByte;
    m_r2000TrailingByte = trailingByte;
    m_pt1 = point1;
    m_pt2 = point2;
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_Ole2Frame::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                              dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs; (void)strBuf;
    if (m_payloadTooLarge || m_payloadTruncated
        || m_payloadBytes.size() > kMaxOlePayloadBytes
        || (m_payloadPresent
            && m_declaredPayloadLength != m_payloadBytes.size())) {
        return false;
    }
    return encodeEntityDwgTransaction(
        oType, buf, nullptr, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            (void)strings;
            oType = 74; // OLE2FRAME class id — see dwgreader.cpp case 74
            if (!encodeDwgCommon(version, body))
                return false;

            body->putBitShort(m_flags);
            if (version > DRW::AC1014)
                body->putBitShort(m_mode);
            const std::uint32_t payloadLength =
                static_cast<std::uint32_t>(m_payloadBytes.size());
            body->putBitLong(static_cast<std::int32_t>(payloadLength));
            if (payloadLength > 0)
                body->putBytes(m_payloadBytes.data(), m_payloadBytes.size());
            // ODA §20.4.88: the R2000+ unknown RC is present before handles.
            if (version > DRW::AC1014)
                body->putRawChar8(m_r2000TrailingByte);
            return encodeDwgEntHandle(version, body, handles);
        });
}

bool DRW_OleFrame::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 100: {
        const std::string_view subclass = reader->getStringView();
        m_dxfOleSubclassSeen = subclass == "AcDbOleFrame";
        break;
    }
    case 70: {
        const int value = reader->getInt32();
        if (value < 0 || value > std::numeric_limits<std::uint16_t>::max())
            return false;
        m_flags = static_cast<std::uint16_t>(value);
        break;
    }
    case 90: {
        const int value = reader->getInt32();
        if (value < 0
            || static_cast<std::uint32_t>(value) > kMaxOlePayloadBytes) {
            m_payloadTooLarge = value >= 0;
            return false;
        }
        m_declaredPayloadLength = static_cast<std::uint32_t>(value);
        m_dxfPayloadLengthSpecified = true;
        m_payloadPresent = value != 0;
        break;
    }
    case 310: {
        if (!m_dxfOleSubclassSeen && !m_dxfPayloadLengthSpecified)
            return DRW_Entity::parseCode(code, reader);
        const std::string_view hex = reader->getStringView();
        if ((hex.size() & 1u) != 0u)
            return false;
        const std::size_t byteCount = hex.size() / 2u;
        if (m_payloadBytes.size() > kMaxOlePayloadBytes
            || byteCount > kMaxOlePayloadBytes
                              - std::min(m_payloadBytes.size(),
                                         static_cast<std::size_t>(
                                             kMaxOlePayloadBytes))) {
            m_payloadTooLarge = m_payloadBytes.size() > kMaxOlePayloadBytes
                || byteCount > kMaxOlePayloadBytes
                                   - std::min(m_payloadBytes.size(),
                                              static_cast<std::size_t>(
                                                  kMaxOlePayloadBytes));
            return false;
        }
        if (!appendHexBytesChecked(m_payloadBytes, hex,
                                   kMaxOlePayloadBytes))
            return false;
        m_payloadPresent = true;
        break;
    }
    default:
        return DRW_Entity::parseCode(code, reader);
    }
    return true;
}

void DRW_OleFrame::resetDwgState() {
    DRW_Entity::reset();
    m_flags = 0;
    m_mode = 0;
    m_declaredPayloadLength = 0;
    m_payloadByteCount = 0;
    m_payloadPresent = false;
    m_payloadTruncated = false;
    m_payloadTooLarge = false;
    m_objectSize = 0;
    m_bodyBitSize = 0;
    m_payloadBytes.clear();
    m_dxfPayloadLengthSpecified = false;
    m_dxfOleSubclassSeen = false;
    m_rawBytes.clear();
}

bool DRW_OleFrame::parseDwg(DRW::Version version, dwgBuffer *buf,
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

    m_bodyBitSize = bs;
    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    if (!DRW_Entity::parseDwgCommon(version, &bodyProbe, bs))
        return fail();

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint16_t parsedFlags = 0;
    std::uint16_t parsedMode = 0;
    std::int32_t declaredLength = 0;
    if (!readBoundedBitShort(bodyProbe, bodyEndBit, parsedFlags)
        || (version > DRW::AC1014
            && !readBoundedBitShort(bodyProbe, bodyEndBit, parsedMode))
        || !readBoundedBitLong(bodyProbe, bodyEndBit, declaredLength)
        || declaredLength < 0
        || static_cast<std::uint32_t>(declaredLength) > kMaxOlePayloadBytes)
        return fail();

    std::uint64_t bodyRemainingBits = 0;
    const std::uint64_t currentBit = currentDwgBit(&bodyProbe);
    if (version > DRW::AC1014 && objSize != 0) {
        if (currentBit > bodyEndBit)
            return fail();
        bodyRemainingBits = bodyEndBit - currentBit;
    } else {
        const int remainingBytes = bodyProbe.numRemainingBytes();
        if (remainingBytes < 0)
            return fail();
        bodyRemainingBits = static_cast<std::uint64_t>(remainingBytes) * 8u;
    }

    if (static_cast<std::uint64_t>(declaredLength) > bodyRemainingBits / 8u)
        return fail();
    std::vector<std::uint8_t> payload;
    if (!DRW::resize(payload, declaredLength))
        return fail();
    if (!readBoundedBytes(bodyProbe, bodyEndBit, payload.data(),
                          payload.size()))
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

    m_flags = parsedFlags;
    m_mode = parsedMode;
    m_declaredPayloadLength = static_cast<std::uint32_t>(declaredLength);
    m_payloadPresent = declaredLength != 0;
    m_payloadByteCount = static_cast<std::uint32_t>(declaredLength);
    m_payloadBytes = std::move(payload);
    *sourceBuf = handleProbe;
    return true;

}

bool DRW_OleFrame::encodeDwg(DRW::Version version, dwgBufferW *buf,
                             std::uint32_t bs, dwgBufferW *strBuf,
                             dwgBufferW *handleBuf) {
    (void)bs;
    (void)strBuf;
    if (buf == nullptr || m_payloadTooLarge || m_payloadTruncated
        || m_payloadBytes.size() > kMaxOlePayloadBytes
        || (m_payloadPresent
            && m_declaredPayloadLength != m_payloadBytes.size())) {
        return false;
    }
    return encodeEntityDwgTransaction(
        oType, buf, nullptr, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            (void)strings;
            oType = 43;
            if (!encodeDwgCommon(version, body))
                return false;
            body->putBitShort(m_flags);
            if (version > DRW::AC1014)
                body->putBitShort(m_mode);
            const std::uint32_t payloadLength =
                static_cast<std::uint32_t>(m_payloadBytes.size());
            body->putBitLong(static_cast<std::int32_t>(payloadLength));
            if (payloadLength != 0)
                body->putBytes(m_payloadBytes.data(), m_payloadBytes.size());
            return encodeDwgEntHandle(version, body, handles);
        });
}

void DRW_Light::resetDwgState() {
    DRW_Entity::reset();
    m_dxfRetainedNameBytes = 0u;
    m_classVersion = 0;
    m_name.clear();
    m_type = 0;
    m_status = false;
    m_color = 0;
    m_colorRgb = -1;
    m_colorMethod = 0;
    m_colorName.clear();
    m_colorBookName.clear();
    m_colorDwgFlags = 0u;
    m_colorDwgIndex = 0u;
    m_colorDwgMetadataPresent = false;
    m_plotGlyph = false;
    m_intensity = 0.0;
    m_position = DRW_Coord{0.0, 0.0, 0.0};
    m_target = DRW_Coord{0.0, 0.0, 0.0};
    m_attenuationType = 0;
    m_useAttenuationLimits = false;
    m_attenuationStartLimit = 0.0;
    m_attenuationEndLimit = 0.0;
    m_hotspotAngle = 0.0;
    m_falloffAngle = 0.0;
    m_castShadows = false;
    m_shadowType = 0;
    m_shadowMapSize = 0;
    m_shadowMapSoftness = 0;
    m_hasPhotometricData = false;
    m_hasWebFile = false;
    m_webFile.clear();
    m_physicalIntensityMethod = 0;
    m_physicalIntensity = 0.0;
    m_illuminanceDistance = 0.0;
    m_lampColorType = 0;
    m_lampColorTemperature = 0.0;
    m_lampColorPreset = 0;
    m_webRotation = {1.0, 0.0, 0.0};
    m_extendedLightShape = 0;
    m_extendedLightLength = 0.0;
    m_extendedLightWidth = 0.0;
    m_extendedLightRadius = 0.0;
}

bool DRW_Light::validateDxf() const {
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const bool supportedColorMethod = m_colorMethod == 0u
        || m_colorMethod == 0xC3u;
    return typeid(*this) == typeid(DRW_Light)
        && eType == DRW::LIGHT
        && m_classVersion
            <= static_cast<std::uint32_t>(std::numeric_limits<int>::max())
        && m_type >= 1u && m_type <= 3u
        // DXF-origin true color is preserved separately from group 63. DWG
        // CMC metadata still needs an independently qualified mapping.
        && m_color <= 255u && m_colorRgb >= -1 && m_colorRgb <= 0x00FFFFFF
        && (m_colorRgb < 0 || m_colorMethod == 0u)
        && supportedColorMethod && m_colorName.empty()
        && m_colorBookName.empty() && m_colorDwgFlags == 0u
        && m_colorDwgIndex == 0u && !m_colorDwgMetadataPresent
        && m_attenuationType <= 2u && m_shadowType <= 1u
        && !m_hasPhotometricData && !m_hasWebFile && m_webFile.empty()
        && m_physicalIntensityMethod == 0u && m_physicalIntensity == 0.0
        && m_illuminanceDistance == 0.0 && m_lampColorType == 0u
        && m_lampColorTemperature == 0.0 && m_lampColorPreset == 0u
        && m_webRotation.x == 1.0 && m_webRotation.y == 0.0
        && m_webRotation.z == 0.0 && m_extendedLightShape == 0u
        && m_extendedLightLength == 0.0 && m_extendedLightWidth == 0.0
        && m_extendedLightRadius == 0.0
        && finite(m_position) && finite(m_target)
        && std::isfinite(m_intensity)
        && std::isfinite(m_attenuationStartLimit)
        && std::isfinite(m_attenuationEndLimit)
        && std::isfinite(m_hotspotAngle) && std::isfinite(m_falloffAngle);
}

bool DRW_Light::parseCode(int code,
                          const std::unique_ptr<dxfReader>& reader) {
    int value = 0;
    const auto readFiniteDouble = [&reader](double& target) {
        target = reader->getDouble();
        return std::isfinite(target);
    };
    try {
    switch (code) {
    case 90:
        if (!readDxfIntInRange(reader, 0,
                               std::numeric_limits<int>::max(), value))
            return false;
        m_classVersion = static_cast<std::uint32_t>(value);
        return true;
    case 1:
        return replaceDxfRetainedStringField(
            reader, m_dxfRetainedNameBytes, m_name,
            reader->getUtf8String());
    case 70:
        if (!readDxfIntInRange(reader, 0,
                               std::numeric_limits<int>::max(), value))
            return false;
        m_type = static_cast<std::uint32_t>(value);
        return true;
    case 290:
        return readDxfBool(reader, m_status);
    case 63:
        if (!readDxfIntInRange(reader, 0, 256, value))
            return false;
        m_color = static_cast<std::uint32_t>(value);
        return true;
    case 291:
        return readDxfBool(reader, m_plotGlyph);
    case 40:
        return readFiniteDouble(m_intensity);
    case 10:
        return readFiniteDouble(m_position.x);
    case 20:
        return readFiniteDouble(m_position.y);
    case 30:
        return readFiniteDouble(m_position.z);
    case 11:
        return readFiniteDouble(m_target.x);
    case 21:
        return readFiniteDouble(m_target.y);
    case 31:
        return readFiniteDouble(m_target.z);
    case 72:
        if (!readDxfIntInRange(reader, 0,
                               std::numeric_limits<int>::max(), value))
            return false;
        m_attenuationType = static_cast<std::uint32_t>(value);
        return true;
    case 292:
        return readDxfBool(reader, m_useAttenuationLimits);
    case 41:
        return readFiniteDouble(m_attenuationStartLimit);
    case 42:
        return readFiniteDouble(m_attenuationEndLimit);
    case 50:
        return readFiniteDouble(m_hotspotAngle);
    case 51:
        return readFiniteDouble(m_falloffAngle);
    case 293:
        return readDxfBool(reader, m_castShadows);
    case 73:
        if (!readDxfIntInRange(reader, 0,
                               std::numeric_limits<int>::max(), value))
            return false;
        m_shadowType = static_cast<std::uint32_t>(value);
        return true;
    case 91:
        if (!readDxfIntInRange(reader, 0,
                               std::numeric_limits<std::uint16_t>::max(),
                               value))
            return false;
        m_shadowMapSize = static_cast<std::uint16_t>(value);
        return true;
    case 280:
        if (!readDxfIntInRange(reader, 0,
                               std::numeric_limits<std::uint8_t>::max(),
                               value))
            return false;
        m_shadowMapSoftness = static_cast<std::uint8_t>(value);
        return true;
    case 421:
        // A repeated value cannot be losslessly represented by this field.
        if (m_colorRgb != -1 || !readDxfIntInRange(reader, 0, 0x00FFFFFF, value))
            return false;
        m_colorRgb = value;
        return true;
    default:
        return DRW_Entity::parseCode(code, reader);
    }
    } catch (...) {
        return false;
    }
}

bool DRW_Light::parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs){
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
    dwgBuffer *stringStream = v > DRW::AC1018 ? &stringProbe : nullptr;
    if (!DRW_Entity::parseDwg(v, &bodyProbe, stringStream, bs)
        || !bodyProbe.isGood() || !stringProbe.isGood())
        return fail();
    DRW_DBG("\n***************************** parsing LIGHT *****************************\n");

    const std::uint64_t bodyDataEndBit = dwgDataEndBit;
    std::uint64_t stringEndBit = bodyDataEndBit;
    if (stringStream != nullptr && v > DRW::AC1021) {
        std::uint64_t ignoredBodyEndBit = 0;
        if (!entityBodyDataEndBit(*stringStream, v, objSize,
                                  ignoredBodyEndBit, &stringEndBit))
            return fail();
    }

    std::int32_t parsedClassVersion = 0;
    UTF8STRING parsedName;
    std::int32_t parsedType = 0;
    bool parsedStatus = false;
    std::uint32_t parsedColor = 0;
    std::int32_t parsedColorRgb = -1;
    bool parsedColorHasRgb = false;
    std::uint8_t parsedColorMethod = 0;
    std::uint8_t parsedColorFlags = 0;
    std::uint16_t parsedColorIndex = 0;
    UTF8STRING parsedColorName;
    UTF8STRING parsedColorBookName;
    bool parsedPlotGlyph = false;
    double parsedIntensity = 0.0;
    DRW_Coord parsedPosition;
    DRW_Coord parsedTarget;
    std::int32_t parsedAttenuationType = 0;
    bool parsedUseAttenuationLimits = false;
    double parsedAttenuationStartLimit = 0.0;
    double parsedAttenuationEndLimit = 0.0;
    double parsedHotspotAngle = 0.0;
    double parsedFalloffAngle = 0.0;
    bool parsedCastShadows = false;
    std::int32_t parsedShadowType = 0;
    std::uint16_t parsedShadowMapSize = 0;
    std::uint8_t parsedShadowMapSoftness = 0;
    if (!readBoundedBitLong(bodyProbe, bodyDataEndBit, parsedClassVersion)
        || (stringStream != nullptr
            ? !readBoundedVariableText(stringProbe, stringEndBit, v,
                                       parsedName)
            : !readBoundedVariableText(bodyProbe, bodyDataEndBit, v,
                                       parsedName))
        || !readBoundedBitLong(bodyProbe, bodyDataEndBit, parsedType)
        || !readBoundedBit(bodyProbe, bodyDataEndBit, parsedStatus)
        || !readBoundedCmColor(bodyProbe, stringStream, bodyDataEndBit, v,
                               parsedColor, &parsedColorRgb,
                               &parsedColorHasRgb, &parsedColorName,
                               &parsedColorBookName, stringEndBit,
                               &parsedColorMethod, &parsedColorFlags,
                               &parsedColorIndex)
        || !readBoundedBit(bodyProbe, bodyDataEndBit, parsedPlotGlyph)
        || !readBoundedBitDouble(bodyProbe, bodyDataEndBit, parsedIntensity)
        || !readBoundedBitCoord(bodyProbe, bodyDataEndBit, parsedPosition)
        || !readBoundedBitCoord(bodyProbe, bodyDataEndBit, parsedTarget)
        || !readBoundedBitLong(bodyProbe, bodyDataEndBit,
                               parsedAttenuationType)
        || !readBoundedBit(bodyProbe, bodyDataEndBit,
                           parsedUseAttenuationLimits)
        || !readBoundedBitDouble(bodyProbe, bodyDataEndBit,
                                 parsedAttenuationStartLimit)
        || !readBoundedBitDouble(bodyProbe, bodyDataEndBit,
                                 parsedAttenuationEndLimit)
        || !readBoundedBitDouble(bodyProbe, bodyDataEndBit,
                                 parsedHotspotAngle)
        || !readBoundedBitDouble(bodyProbe, bodyDataEndBit,
                                 parsedFalloffAngle)
        || !readBoundedBit(bodyProbe, bodyDataEndBit, parsedCastShadows)
        || !readBoundedBitLong(bodyProbe, bodyDataEndBit, parsedShadowType)
        || !readBoundedBitShort(bodyProbe, bodyDataEndBit,
                                parsedShadowMapSize)
        || !readBoundedRawChar8(bodyProbe, bodyDataEndBit,
                                parsedShadowMapSoftness))
        return fail();

    bool hasPhotometricData = false;
    bool hasWebFile = false;
    UTF8STRING webFile;
    std::uint16_t physicalIntensityMethod = 0;
    double physicalIntensity = 0.0;
    double illuminanceDistance = 0.0;
    std::uint16_t lampColorType = 0;
    double lampColorTemperature = 0.0;
    std::uint16_t lampColorPreset = 0;
    DRW_Coord webRotation{1.0, 0.0, 0.0};
    std::uint16_t extendedLightShape = 0;
    double extendedLightLength = 0.0;
    double extendedLightWidth = 0.0;
    double extendedLightRadius = 0.0;
    if (v > DRW::AC1018
        && proxyEntityHasBits(bodyProbe, bodyDataEndBit, 1)) {
        if (!readBoundedBit(bodyProbe, bodyDataEndBit, hasPhotometricData))
            return fail();
        if (hasPhotometricData) {
            if (!readBoundedBit(bodyProbe, bodyDataEndBit, hasWebFile)
                || !readBoundedVariableText(stringProbe, stringEndBit, v,
                                             webFile)
                || !readBoundedBitShort(bodyProbe, bodyDataEndBit,
                                        physicalIntensityMethod)
                || !readBoundedBitDouble(bodyProbe, bodyDataEndBit,
                                         physicalIntensity)
                || !readBoundedBitDouble(bodyProbe, bodyDataEndBit,
                                         illuminanceDistance)
                || !readBoundedBitShort(bodyProbe, bodyDataEndBit,
                                        lampColorType)
                || !readBoundedBitDouble(bodyProbe, bodyDataEndBit,
                                         lampColorTemperature)
                || !readBoundedBitShort(bodyProbe, bodyDataEndBit,
                                        lampColorPreset)
                || !readBoundedBitCoord(bodyProbe, bodyDataEndBit,
                                        webRotation)
                || !readBoundedBitShort(bodyProbe, bodyDataEndBit,
                                        extendedLightShape)
                || !readBoundedBitDouble(bodyProbe, bodyDataEndBit,
                                         extendedLightLength)
                || !readBoundedBitDouble(bodyProbe, bodyDataEndBit,
                                         extendedLightWidth)
                || !readBoundedBitDouble(bodyProbe, bodyDataEndBit,
                                         extendedLightRadius))
                return fail();
        }
    }

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!bodyProbe.isGood() || !stringProbe.isGood()
        || currentDwgBit(&bodyProbe) > bodyDataEndBit
        || (stringStream != nullptr && currentDwgBit(&stringProbe) > stringEndBit)
        || parsedClassVersion < 0 || parsedType < 0
        || parsedAttenuationType < 0 || parsedShadowType < 0
        || !finite(parsedPosition) || !finite(parsedTarget)
        || !finite(webRotation)
        || !std::isfinite(parsedIntensity)
        || !std::isfinite(parsedAttenuationStartLimit)
        || !std::isfinite(parsedAttenuationEndLimit)
        || !std::isfinite(parsedHotspotAngle)
        || !std::isfinite(parsedFalloffAngle)
        || !std::isfinite(physicalIntensity)
        || !std::isfinite(illuminanceDistance)
        || !std::isfinite(lampColorTemperature)
        || !std::isfinite(extendedLightLength)
        || !std::isfinite(extendedLightWidth)
        || !std::isfinite(extendedLightRadius))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, v, objSize, bs, handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(v, &handleProbe, true, handleEndBit)
        || !handleProbe.isGood())
        return fail();

    m_classVersion = static_cast<std::uint32_t>(parsedClassVersion);
    m_name = std::move(parsedName);
    m_type = static_cast<std::uint32_t>(parsedType);
    m_status = parsedStatus;
    m_color = parsedColor;
    m_colorRgb = parsedColorHasRgb ? parsedColorRgb : -1;
    m_colorMethod = parsedColorMethod;
    m_colorName = std::move(parsedColorName);
    m_colorBookName = std::move(parsedColorBookName);
    m_colorDwgFlags = parsedColorFlags;
    m_colorDwgIndex = parsedColorIndex;
    m_colorDwgMetadataPresent = v >= DRW::AC1018;
    m_plotGlyph = parsedPlotGlyph;
    m_intensity = parsedIntensity;
    m_position = parsedPosition;
    m_target = parsedTarget;
    m_attenuationType = static_cast<std::uint32_t>(parsedAttenuationType);
    m_useAttenuationLimits = parsedUseAttenuationLimits;
    m_attenuationStartLimit = parsedAttenuationStartLimit;
    m_attenuationEndLimit = parsedAttenuationEndLimit;
    m_hotspotAngle = parsedHotspotAngle;
    m_falloffAngle = parsedFalloffAngle;
    m_castShadows = parsedCastShadows;
    m_shadowType = static_cast<std::uint32_t>(parsedShadowType);
    m_shadowMapSize = parsedShadowMapSize;
    m_shadowMapSoftness = parsedShadowMapSoftness;
    m_hasPhotometricData = hasPhotometricData;
    m_hasWebFile = hasWebFile;
    m_webFile = std::move(webFile);
    m_physicalIntensityMethod = physicalIntensityMethod;
    m_physicalIntensity = physicalIntensity;
    m_illuminanceDistance = illuminanceDistance;
    m_lampColorType = lampColorType;
    m_lampColorTemperature = lampColorTemperature;
    m_lampColorPreset = lampColorPreset;
    m_webRotation = webRotation;
    m_extendedLightShape = extendedLightShape;
    m_extendedLightLength = extendedLightLength;
    m_extendedLightWidth = extendedLightWidth;
    m_extendedLightRadius = extendedLightRadius;
    DRW_DBG("LIGHT name: "); DRW_DBG(m_name.c_str()); DRW_DBG("\n");
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_Camera::parseCode(int code,
                           const std::unique_ptr<dxfReader>& reader) {
    if (code == 340) {
        m_viewHandle = reader->getHandleString();
        return true;
    }
    return DRW_Entity::parseCode(code, reader);
}

void DRW_Camera::resetDwgState() {
    DRW_Entity::reset();
    m_viewHandle = 0;
}

bool DRW_Camera::parseDwg(DRW::Version v, dwgBuffer *buf,
                          std::uint32_t bs) {
    resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr || v < DRW::AC1015)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    dwgBuffer stringProbe = sourceBuf->forkIndependent();
    if (!DRW_Entity::parseDwg(
            v, &bodyProbe, v > DRW::AC1018 ? &stringProbe : nullptr, bs)
        || !bodyProbe.isGood() || !stringProbe.isGood())
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, v, objSize, bs, handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(v, &handleProbe, true, handleEndBit)
        || !handleProbe.isGood())
        return fail();

    std::uint32_t viewHandle = 0;
    if (proxyEntityHasBits(handleProbe, handleEndBit, 8)) {
        dwgHandle viewH;
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false, viewH))
            return fail();
        viewHandle = viewH.ref;
    } else if (currentDwgBit(&handleProbe) != handleEndBit) {
        return fail();
    }

    m_viewHandle = viewHandle;
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_Camera::encodeDwg(DRW::Version v, dwgBufferW *buf,
                           std::uint32_t bs, dwgBufferW *strBuf,
                           dwgBufferW *handleBuf) {
    (void)bs;
    if (v < DRW::AC1015 || buf == nullptr)
        return false;

    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [&](dwgBufferW *body, dwgBufferW *strings,
            dwgBufferW *handles) {
            oType = kDwgClassNum;
            if (!encodeDwgCommon(v, body, strings)
                || !encodeDwgEntHandle(v, body, handles))
                return false;

            putHardPointerHandle(handles ? handles : body, m_viewHandle);
            return true;
        });
}

bool DRW_GeoPositionMarker::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 90:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            m_classVersion = static_cast<std::uint32_t>(value);
        }
        return true;
    case 10:
        m_position.x = reader->getDouble();
        return true;
    case 20:
        m_position.y = reader->getDouble();
        return true;
    case 30:
        m_position.z = reader->getDouble();
        return true;
    case 40:
        if (m_dxfDouble40Count++ == 0)
            m_radius = reader->getDouble();
        else if (m_dxfDouble40Count == 2)
            m_landingGap = reader->getDouble();
        else
            (void)reader->getDouble();
        return true;
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedNotesBytes, m_notes,
                reader->getUtf8String()))
            return false;
        return true;
    case 280:
        {
            const int value = reader->getInt32();
            if (value < 0 || value > std::numeric_limits<std::uint8_t>::max())
                return false;
            m_textAlignment = static_cast<std::uint8_t>(value);
        }
        return true;
    case 290:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, 1, value))
                return false;
            if (m_dxfBool290Count++ == 0)
                m_mtextVisible = value != 0;
            else if (m_dxfBool290Count == 2)
                m_enableFrameText = value != 0;
        }
        return true;
    default:
        return DRW_Entity::parseCode(code, reader);
    }
}

bool DRW_GeoPositionMarker::parseDxfVariant(const DRW_Variant& value) {
    switch (value.code()) {
    case 90:
        if (value.type() != DRW_Variant::INTEGER)
            return false;
        if (value.i_val() < 0)
            return false;
        m_classVersion = static_cast<std::uint32_t>(value.i_val());
        return true;
    case 10:
        if (value.type() != DRW_Variant::DOUBLE)
            return false;
        m_position.x = value.d_val();
        return true;
    case 20:
        if (value.type() != DRW_Variant::DOUBLE)
            return false;
        m_position.y = value.d_val();
        return true;
    case 30:
        if (value.type() != DRW_Variant::DOUBLE)
            return false;
        m_position.z = value.d_val();
        return true;
    case 40:
        if (value.type() != DRW_Variant::DOUBLE)
            return false;
        if (m_dxfDouble40Count++ == 0)
            m_radius = value.d_val();
        else if (m_dxfDouble40Count == 2)
            m_landingGap = value.d_val();
        return true;
    case 1:
        if (value.type() != DRW_Variant::STRING)
            return false;
        m_notes = value.c_str();
        return true;
    case 280:
        if (value.type() != DRW_Variant::INTEGER)
            return false;
        if (value.i_val() < 0
            || value.i_val() > std::numeric_limits<std::uint8_t>::max())
            return false;
        m_textAlignment = static_cast<std::uint8_t>(value.i_val());
        return true;
    case 290:
        if (value.type() != DRW_Variant::INTEGER)
            return false;
        if (value.i_val() < 0 || value.i_val() > 1)
            return false;
        if (m_dxfBool290Count++ == 0)
            m_mtextVisible = value.i_val() != 0;
        else if (m_dxfBool290Count == 2)
            m_enableFrameText = value.i_val() != 0;
        return true;
    default:
        return true; // Common and unknown groups remain raw-authoritative.
    }
}

void DRW_GeoPositionMarker::resetDwgState() {
    DRW_Entity::reset();
    m_classVersion = 0;
    m_position = DRW_Coord{0.0, 0.0, 0.0};
    m_radius = 0.0;
    m_notes.clear();
    m_dxfRetainedNotesBytes = 0u;
    m_landingGap = 0.0;
    m_mtextVisible = false;
    m_textAlignment = 0;
    m_enableFrameText = false;
    mtext.reset();
    m_dxfDouble40Count = 0;
    m_dxfBool290Count = 0;
}
