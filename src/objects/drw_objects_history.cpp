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
#include "drw_object_parse_failure.h"
#include "drw_objects_constraint_detail.h"

using drw_detail::currentObjectDwgBit;
using drw_detail::dictionaryBitRangeAvailable;
using drw_detail::isValidAssocCount;
using drw_detail::makeAssocPrefixStatus;
using drw_detail::objectBodyDataEnd;
using drw_detail::objectBodyFitsSize;
using drw_detail::objectHandleStreamEndBit;
using drw_detail::prefixStatusFromGood;
using drw_detail::read2RawDoubleWithinBody;
using drw_detail::read3BitDoubleWithinBody;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readCmColorWithinBounds;
using drw_detail::readObjectCommonHandles;
using drw_detail::readObjectHandleRef;
using drw_detail::readObjectHandleRefTransactional;
using drw_detail::readRawCharWithinBody;
using drw_detail::readRawDoubleWithinBody;
using drw_detail::readSBitShortWithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::seekObjectHandleStream;

namespace {

constexpr std::uint32_t kMaxAcShBlobBytes = 16 * 1024 * 1024;

bool readBitStringWithinBody(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t bodyEndBit,
                             std::uint32_t bitCount,
                             std::vector<std::uint8_t>& target) {
    constexpr std::uint64_t maxBits =
        static_cast<std::uint64_t>(kMaxAcShBlobBytes) * 8u;
    if (buf == nullptr || bitCount > maxBits
        || !dictionaryBitRangeAvailable(buf, version, bodyEndBit, bitCount))
        return false;

    const std::uint64_t byteCount64 =
        (static_cast<std::uint64_t>(bitCount) + 7u) / 8u;
    if (byteCount64 > static_cast<std::uint64_t>(std::numeric_limits<int>::max()))
        return false;
    std::vector<std::uint8_t> parsed;
    if (!DRW::resize(parsed, static_cast<int>(byteCount64)))
        return false;

    dwgBuffer probe = buf->forkIndependent();
    for (std::uint32_t bitIndex = 0; bitIndex < bitCount; ++bitIndex) {
        const std::uint8_t bit = probe.getBit();
        if (!probe.isGood())
            return false;
        if (bit != 0u)
            parsed[bitIndex / 8u] |= static_cast<std::uint8_t>(
                1u << (7u - bitIndex % 8u));
    }
    if (!probe.isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(&probe), bodyEndBit))
        return false;
    target = std::move(parsed);
    *buf = probe;
    return true;
}

bool readEvalExprPrefix(
    DRW::Version version, dwgBuffer *buf, dwgBuffer *sBuf,
    dwgBuffer *hBuff, std::uint32_t bodySize, std::uint32_t stringSize,
    DRW_AcShHistoryObject::EvalExprPrefix& value,
    std::uint64_t handleEndBit =
        std::numeric_limits<std::uint64_t>::max()) {
    if (buf == nullptr || !buf->isGood() || (sBuf != nullptr && !sBuf->isGood())
        || (hBuff != nullptr && !hBuff->isGood()))
        return false;

    dwgBuffer bodyProbe = buf->forkIndependent();
    const bool separateStringBuffer = sBuf != nullptr && sBuf != buf;
    dwgBuffer stringProbe = separateStringBuffer
        ? sBuf->forkIndependent() : bodyProbe.forkIndependent();
    dwgBuffer handleProbe = hBuff != nullptr
        ? hBuff->forkIndependent() : bodyProbe.forkIndependent();
    dwgBuffer *textBuf = separateStringBuffer ? &stringProbe : &bodyProbe;
    DRW_AcShHistoryObject::EvalExprPrefix parsed;

    auto readLong = [&]() {
        return readBitLongWithinBody(&bodyProbe, version, bodySize,
                                     parsed.m_unknown);
    };
    if (!readLong())
        return false;
    // Preserve the DWG-only first field separately from DXF group 90, which
    // is the trailing m_id. The shared version fields map to groups 98/99.
    if (!readBitLongWithinBody(&bodyProbe, version, bodySize,
                               parsed.m_value98)
        || !readBitLongWithinBody(&bodyProbe, version, bodySize,
                                  parsed.m_value99))
        return false;
    std::int32_t valueCode = 0;
    if (!readSBitShortWithinBody(&bodyProbe, version, bodySize, valueCode)
        || valueCode < std::numeric_limits<std::int16_t>::min()
        || valueCode > std::numeric_limits<std::int16_t>::max())
        return false;
    parsed.m_valueCode = static_cast<std::int16_t>(valueCode);
    parsed.m_hasEvaluatedValue = valueCode > 0;
    if (parsed.m_hasEvaluatedValue) {
        switch (valueCode) {
        case 40:
            if (!readBitDoubleWithinBody(&bodyProbe, version, bodySize,
                                         parsed.m_doubleValue))
                return false;
            break;
        case 10:
        case 11:
            // Current independent descriptions disagree on point storage
            // (raw doubles versus compressed 3D points). Reject until an
            // authoritative class-layout source or matching DWG witness
            // resolves the width unambiguously.
            return false;
        case 1:
            if (!readVariableTextWithinBounds(&bodyProbe, textBuf, version,
                                              bodySize, stringSize,
                                              parsed.m_textValue))
                return false;
            break;
        case 90:
            if (!readBitLongWithinBody(&bodyProbe, version, bodySize,
                                       parsed.m_longValue))
                return false;
            break;
        case 91:
            if (hBuff == nullptr
                || !readObjectHandleRefTransactional(&handleProbe,
                                                     parsed.m_handleValue,
                                                     handleEndBit))
                return false;
            break;
        case 70:
            // Secondary layout references disagree on the value's bit width.
            return false;
        default:
            // A positive group code with an unknown value encoding cannot be
            // skipped safely: its byte width is needed to reach the next field.
            return false;
        }
    }
    if (!readBitLongWithinBody(&bodyProbe, version, bodySize, parsed.m_id)
        || !bodyProbe.isGood() || !textBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(&bodyProbe), bodySize)
        || !objectBodyFitsSize(currentObjectDwgBit(textBuf), stringSize)
        || (hBuff != nullptr && !handleProbe.isGood()))
        return false;

    parsed.m_complete = true;
    *buf = bodyProbe;
    if (separateStringBuffer)
        *sBuf = stringProbe;
    if (hBuff != nullptr)
        *hBuff = handleProbe;
    value = std::move(parsed);
    return true;
}

bool readShHistoryNodePrefix(
    DRW::Version version, dwgBuffer *buf, dwgBuffer *sBuf, dwgBuffer *hBuff,
    std::uint32_t bodySize, std::uint32_t stringSize,
    DRW_AcShHistoryObject::HistoryNodePrefix& value,
    std::uint64_t handleEndBit =
        std::numeric_limits<std::uint64_t>::max()) {
    if (buf == nullptr || !buf->isGood() || (sBuf != nullptr && !sBuf->isGood())
        || (hBuff != nullptr && !hBuff->isGood()))
        return false;

    if (hBuff == nullptr)
        return false;
    dwgBuffer bodyProbe = buf->forkIndependent();
    const bool separateStringBuffer = sBuf != nullptr && sBuf != buf;
    dwgBuffer stringProbe = separateStringBuffer
        ? sBuf->forkIndependent() : bodyProbe.forkIndependent();
    dwgBuffer handleProbe = hBuff->forkIndependent();
    dwgBuffer *colorStringBuffer = separateStringBuffer
        ? &stringProbe : &bodyProbe;
    DRW_AcShHistoryObject::HistoryNodePrefix parsed;

    if (!readBitLongWithinBody(&bodyProbe, version, bodySize, parsed.m_major)
        || !readBitLongWithinBody(&bodyProbe, version, bodySize,
                                  parsed.m_minor)) {
        DRW_DBG("AcDbShHistoryNode failed reading version at bit ");
        DRW_DBG(currentObjectDwgBit(&bodyProbe)); DRW_DBG("\n");
        return false;
    }
    for (double& value : parsed.m_transform) {
        if (!readBitDoubleWithinBody(&bodyProbe, version, bodySize, value)) {
            DRW_DBG("AcDbShHistoryNode failed reading transform at bit ");
            DRW_DBG(currentObjectDwgBit(&bodyProbe)); DRW_DBG("\n");
            return false;
        }
    }
    if (!readCmColorWithinBounds(
            &bodyProbe, colorStringBuffer, version, bodySize, stringSize,
            parsed.m_colorIndex, &parsed.m_rgbColor, &parsed.m_colorName,
            &parsed.m_colorBookName, &parsed.m_hasRgbColor,
            &parsed.m_colorMethod, &parsed.m_colorFlags,
            &parsed.m_colorIndexRaw)) {
        DRW_DBG("AcDbShHistoryNode failed reading color at bit ");
        DRW_DBG(currentObjectDwgBit(&bodyProbe)); DRW_DBG("\n");
        return false;
    }
    parsed.m_colorIndexIsReserved = version >= DRW::AC1018;
    parsed.m_hasColorCmcMetadata = true;
    if (!readBitLongWithinBody(&bodyProbe, version, bodySize,
                               parsed.m_nodeValue)) {
        DRW_DBG("AcDbShHistoryNode failed reading node id at bit ");
        DRW_DBG(currentObjectDwgBit(&bodyProbe)); DRW_DBG("\n");
        return false;
    }
    if (!readObjectHandleRefTransactional(&handleProbe, parsed.m_handle,
                                          handleEndBit)) {
        DRW_DBG("AcDbShHistoryNode failed reading material handle at bit ");
        DRW_DBG(currentObjectDwgBit(&handleProbe)); DRW_DBG("\n");
        return false;
    }
    if (!bodyProbe.isGood() || !colorStringBuffer->isGood()
        || !handleProbe.isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(&bodyProbe), bodySize)
        || !objectBodyFitsSize(currentObjectDwgBit(colorStringBuffer),
                               stringSize)) {
        DRW_DBG("AcDbShHistoryNode failed final bounds check at body bit ");
        DRW_DBG(currentObjectDwgBit(&bodyProbe)); DRW_DBG(" string bit ");
        DRW_DBG(currentObjectDwgBit(colorStringBuffer)); DRW_DBG("\n");
        return false;
    }

    parsed.m_complete = true;
    *buf = bodyProbe;
    if (separateStringBuffer)
        *sBuf = stringProbe;
    *hBuff = handleProbe;
    value = std::move(parsed);
    return true;
}

} // namespace

bool drwDecodeConstraintGroupCandidate(
        const DRW_UnsupportedObject& raw,
        DRW_ConstraintGroupCandidate& result) {
    static_assert(std::is_nothrow_move_assignable<DRW_ConstraintGroupCandidate>::value,
                  "candidate publication must not throw");
    if (raw.m_version != DRW::AC1032 || raw.m_isEntity
        || raw.m_recordName != "ACDBASSOC2DCONSTRAINTGROUP"
        || raw.m_rawBytes.empty()
        || raw.m_rawBytes.size() != raw.m_objectSize
        || static_cast<std::uint64_t>(raw.m_bodyBitSize)
               > static_cast<std::uint64_t>(raw.m_rawBytes.size()) * 8u)
        return false;
    try {
        DRW_TextCodec decoder;
        decoder.setVersion(DRW::AC1032, false);
        dwgBuffer input(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &decoder);
        DRW_AssociativeObject object(raw.m_recordName);
        DRW_ConstraintGroupCandidate staged;
        bool parsed = false;
        if (!object.parseDwgConstraintCandidate(raw.m_version, &input,
                                                raw.m_bodyBitSize,
                                                &staged, &parsed)
            || !parsed || !input.isGood() || staged.m_sourceHandle != raw.m_handle)
            return false;
        result = std::move(staged);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_AcShHistoryObject::parseSweepActionBody(
    DRW::Version version, dwgBuffer* buffer, std::uint32_t bodyEndBit,
    SweepActionBodyCapture& output, std::uint64_t& parsedEndBit) {
    if (buffer == nullptr || !buffer->isGood())
        return false;
    dwgBuffer probe = buffer->forkIndependent();
    SweepActionBodyCapture parsed;
    const std::uint64_t bodyStart = currentObjectDwgBit(&probe);
    if (bodyStart > bodyEndBit)
        return false;
    const std::uint64_t bodyBitSize = bodyEndBit - bodyStart;
    if (bodyBitSize > std::numeric_limits<std::uint32_t>::max()
        || bodyBitSize > static_cast<std::uint64_t>(kMaxAcShBlobBytes) * 8u)
        return false;
    parsed.m_bodyStartBit = bodyStart;
    parsed.m_bodyBitSize = static_cast<std::uint32_t>(bodyBitSize);
    dwgBuffer rawBody = buffer->forkIndependent();
    if (!readBitStringWithinBody(
            &rawBody, version, bodyEndBit, parsed.m_bodyBitSize,
            parsed.m_bodyBits))
        return false;
    const auto readLong = [&](std::int32_t& value) {
        return readBitLongWithinBody(&probe, version, bodyEndBit, value);
    };
    const auto readShort = [&](std::int32_t& value) {
        return readBitShortWithinBody(&probe, version, bodyEndBit, value);
    };
    const auto readBit = [&](bool& value) {
        return readBitWithinBody(&probe, version, bodyEndBit, value);
    };
    const auto readDouble = [&](double& value) {
        return readBitDoubleWithinBody(&probe, version, bodyEndBit, value);
    };
    const auto readPoint = [&](DRW_Coord& value) {
        return read3BitDoubleWithinBody(&probe, version, bodyEndBit, value);
    };

    if (!readLong(parsed.m_operationMajor)
        || !readLong(parsed.m_operationMinor)
        || !readPoint(parsed.m_direction))
        return false;
    for (double& value : parsed.m_scalars) {
        if (!readDouble(value))
            return false;
    }
    if (!readBit(parsed.m_solid)
        || !readShort(parsed.m_alignOption)
        || !readShort(parsed.m_miterOption)
        || !readBit(parsed.m_optionFlags[0])
        || !readBit(parsed.m_optionFlags[1])
        || !readBit(parsed.m_optionFlags[2])
        || !readBit(parsed.m_optionFlags[3])
        || !readPoint(parsed.m_dwgVector)
        || !readBit(parsed.m_flag296))
        return false;
    for (double& value : parsed.m_sweepTransform) {
        if (!readDouble(value))
            return false;
    }
    for (double& value : parsed.m_pathTransform) {
        if (!readDouble(value))
            return false;
    }

    const auto readEmbedded = [&](std::int32_t& typeCode,
                                  std::uint32_t& bitSize,
                                  std::vector<std::uint8_t>& body) {
        const std::uint64_t entityStart = currentObjectDwgBit(&probe);
        if (!readLong(typeCode))
            return false;
        if (typeCode < 0)
            return false;
        if (typeCode == 0)
            return true;

        // ACadRust's pinned reader routes these polyline body profiles
        // through a distinct modeler-body codec. Preserve their complete
        // remaining action-body span opaquely until that codec is qualified.
        if (typeCode == 15 || typeCode == 16) {
            const std::uint64_t current = currentObjectDwgBit(&probe);
            if (entityStart > std::numeric_limits<std::uint32_t>::max()
                || !probe.setPosition(entityStart / 8u))
                return false;
            probe.setBitPos(static_cast<std::uint8_t>(entityStart % 8u));
            const std::uint64_t tailBits = bodyEndBit - entityStart;
            if (tailBits > std::numeric_limits<std::uint32_t>::max())
                return false;
            parsed.m_opaqueTailStartBit = entityStart;
            parsed.m_opaqueTailBitSize = static_cast<std::uint32_t>(tailBits);
            parsed.m_structuralFieldsComplete = false;
            return readBitStringWithinBody(
                &probe, version, bodyEndBit, parsed.m_opaqueTailBitSize,
                parsed.m_opaqueTailBits)
                && current >= entityStart;
        }

        std::int32_t declaredBits = 0;
        if (!readLong(declaredBits) || declaredBits < 0
            || static_cast<std::uint64_t>(declaredBits)
                > static_cast<std::uint64_t>(kMaxAcShBlobBytes) * 8u)
            return false;
        bitSize = static_cast<std::uint32_t>(declaredBits);
        return readBitStringWithinBody(
            &probe, version, bodyEndBit, bitSize, body);
    };

    if (!readEmbedded(parsed.m_profileType, parsed.m_profileBitSize,
                      parsed.m_profileBits))
        return false;
    if (parsed.m_opaqueTailBitSize == 0
        && !readEmbedded(parsed.m_pathType, parsed.m_pathBitSize,
                         parsed.m_pathBits))
        return false;

    const auto decodeEmbeddedPolyline = [version](
            std::int32_t typeCode, std::uint32_t bitSize,
            const std::vector<std::uint8_t>& bytes,
            SweepPolylineCapture& output) {
        if (typeCode != 77 || bitSize == 0
            || bitSize > static_cast<std::uint64_t>(kMaxAcShBlobBytes) * 8u
            || bytes.size() < (static_cast<std::size_t>(bitSize) + 7u) / 8u)
            return false;
        try {
            dwgBuffer entity(bytes.data(), bytes.size());
            SweepPolylineCapture decoded;
            std::int32_t flags = 0;
            if (!readBitShortWithinBody(&entity, version, bitSize, flags)
                || flags < 0 || flags > std::numeric_limits<std::uint16_t>::max())
                return false;
            decoded.m_flags = static_cast<std::uint16_t>(flags);
            const bool hasConstantWidth = (flags & 0x04) != 0;
            const bool hasElevation = (flags & 0x08) != 0;
            const bool hasThickness = (flags & 0x02) != 0;
            const bool hasNormal = (flags & 0x01) != 0;
            const bool hasBulges = (flags & 0x10) != 0;
            const bool hasWidths = (flags & 0x20) != 0;
            const bool hasVertexIds = (flags & 0x400) != 0;
            if ((flags & ~0x73fu) != 0)
                return false;
            if (hasConstantWidth
                && !readBitDoubleWithinBody(
                    &entity, version, bitSize, decoded.m_constantWidth))
                return false;
            if (hasElevation
                && !readBitDoubleWithinBody(
                    &entity, version, bitSize, decoded.m_elevation))
                return false;
            if (hasThickness
                && !readBitDoubleWithinBody(
                    &entity, version, bitSize, decoded.m_thickness))
                return false;
            if (hasNormal
                && !read3BitDoubleWithinBody(
                    &entity, version, bitSize, decoded.m_normal))
                return false;

            std::int32_t rawVertexCount = 0;
            if (!readBitLongWithinBody(
                    &entity, version, bitSize, rawVertexCount)
                || rawVertexCount < 0 || rawVertexCount > 1000000)
                return false;
            const std::uint32_t vertexCount =
                static_cast<std::uint32_t>(rawVertexCount);
            const auto readOptionalCount = [&](bool present,
                                               std::uint32_t maximum,
                                               std::uint32_t minimumBits,
                                               std::uint32_t& count) {
                if (!present) {
                    count = 0;
                    return true;
                }
                std::int32_t rawCount = 0;
                if (!readBitLongWithinBody(
                        &entity, version, bitSize, rawCount)
                    || rawCount < 0
                    || static_cast<std::uint32_t>(rawCount) > maximum)
                    return false;
                const std::uint64_t cursor = currentObjectDwgBit(&entity);
                if (cursor > bitSize
                    || (minimumBits != 0
                        && static_cast<std::uint64_t>(rawCount)
                            > (bitSize - cursor) / minimumBits))
                    return false;
                count = static_cast<std::uint32_t>(rawCount);
                return true;
            };
            std::uint32_t bulgeCount = 0;
            std::uint32_t vertexIdCount = 0;
            std::uint32_t widthCount = 0;
            if (!readOptionalCount(hasBulges, vertexCount, 2u, bulgeCount)
                || !readOptionalCount(
                    hasVertexIds && version > DRW::AC1021,
                    vertexCount, 2u, vertexIdCount)
                || !readOptionalCount(hasWidths, vertexCount, 4u, widthCount)
                || bulgeCount > vertexCount || vertexIdCount > vertexCount
                || widthCount > vertexCount)
                return false;

            std::uint64_t pointBits = 0;
            std::uint64_t optionalBits = 0;
            std::uint64_t valueBits = 0;
            if (!dwgSafety::multiply(vertexCount, 128u, pointBits)
                || !dwgSafety::multiply(bulgeCount, 2u, optionalBits)
                || !dwgSafety::multiply(vertexIdCount, 2u, valueBits)
                || !dwgSafety::add(optionalBits, valueBits, optionalBits)
                || !dwgSafety::multiply(widthCount, 4u, valueBits)
                || !dwgSafety::add(optionalBits, valueBits, optionalBits))
                return false;
            const std::uint64_t cursor = currentObjectDwgBit(&entity);
            std::uint64_t requiredBits = 0;
            if (!dwgSafety::add(pointBits, optionalBits, requiredBits)
                || cursor > bitSize || requiredBits > bitSize - cursor
                || !DRW::reserve(decoded.m_vertices, vertexCount))
                return false;
            for (std::uint32_t i = 0; i < vertexCount; ++i) {
                SweepPolylineVertex vertex;
                if (!readRawDoubleWithinBody(
                        &entity, version, bitSize, vertex.m_x)
                    || !readRawDoubleWithinBody(
                        &entity, version, bitSize, vertex.m_y))
                    return false;
                decoded.m_vertices.push_back(vertex);
            }
            for (std::uint32_t i = 0; i < bulgeCount; ++i) {
                double value = 0.0;
                if (!readBitDoubleWithinBody(
                        &entity, version, bitSize, value))
                    return false;
                decoded.m_vertices[i].m_bulge = value;
            }
            for (std::uint32_t i = 0; i < vertexIdCount; ++i) {
                std::int32_t value = 0;
                if (!readBitLongWithinBody(
                        &entity, version, bitSize, value))
                    return false;
                decoded.m_vertices[i].m_vertexId = value;
            }
            for (std::uint32_t i = 0; i < widthCount; ++i) {
                if (!readBitDoubleWithinBody(
                        &entity, version, bitSize,
                        decoded.m_vertices[i].m_startWidth)
                    || !readBitDoubleWithinBody(
                        &entity, version, bitSize,
                        decoded.m_vertices[i].m_endWidth))
                    return false;
            }
            const auto finite = [](double value) {
                return std::isfinite(value);
            };
            if (!finite(decoded.m_constantWidth)
                || !finite(decoded.m_elevation)
                || !finite(decoded.m_thickness)
                || !finite(decoded.m_normal.x) || !finite(decoded.m_normal.y)
                || !finite(decoded.m_normal.z)
                || !std::all_of(
                    decoded.m_vertices.begin(), decoded.m_vertices.end(),
                    [&finite](const SweepPolylineVertex& vertex) {
                        return finite(vertex.m_x) && finite(vertex.m_y)
                            && finite(vertex.m_bulge)
                            && finite(vertex.m_startWidth)
                            && finite(vertex.m_endWidth);
                    }))
                return false;
            const std::uint64_t consumedBits = currentObjectDwgBit(&entity);
            if (consumedBits > bitSize)
                return false;
            decoded.m_fieldsParsed = true;
            if (consumedBits < bitSize) {
                const std::uint64_t suffixBits = bitSize - consumedBits;
                if (suffixBits > std::numeric_limits<std::uint32_t>::max())
                    return false;
                decoded.m_opaqueSuffixStartBit = consumedBits;
                decoded.m_opaqueSuffixBitSize =
                    static_cast<std::uint32_t>(suffixBits);
                if (!readBitStringWithinBody(
                        &entity, version, bitSize,
                        decoded.m_opaqueSuffixBitSize,
                        decoded.m_opaqueSuffixBits))
                    return false;
            }
            decoded.m_spanCaptured = currentObjectDwgBit(&entity) == bitSize;
            output = std::move(decoded);
            return true;
        } catch (...) {
            return false;
        }
    };
    if (parsed.m_profileType == 77)
        decodeEmbeddedPolyline(parsed.m_profileType, parsed.m_profileBitSize,
                               parsed.m_profileBits,
                               parsed.m_profilePolyline);
    if (parsed.m_pathType == 77)
        decodeEmbeddedPolyline(parsed.m_pathType, parsed.m_pathBitSize,
                               parsed.m_pathBits, parsed.m_pathPolyline);

    const std::uint64_t cursor = currentObjectDwgBit(&probe);
    if (cursor > bodyEndBit)
        return false;
    if (cursor < bodyEndBit && parsed.m_opaqueTailBitSize == 0) {
        const std::uint64_t tailBits = bodyEndBit - cursor;
        if (tailBits > std::numeric_limits<std::uint32_t>::max())
            return false;
        parsed.m_opaqueTailStartBit = cursor;
        parsed.m_opaqueTailBitSize = static_cast<std::uint32_t>(tailBits);
        if (!readBitStringWithinBody(
                &probe, version, bodyEndBit, parsed.m_opaqueTailBitSize,
                parsed.m_opaqueTailBits))
            return false;
    }
    parsed.m_structuralFieldsComplete = parsed.m_opaqueTailBitSize == 0;
    parsed.m_exactBodyEnd = currentObjectDwgBit(&probe) == bodyEndBit
        && parsed.m_structuralFieldsComplete;
    parsedEndBit = currentObjectDwgBit(&probe);
    output = std::move(parsed);
    *buffer = probe;
    return true;
}

void DRW_AcShHistoryObject::reset() {
    DRW_TableEntry::reset();
    tType = DRW::ACSHHISTORYOBJECT;
    m_evalExprPrefix = EvalExprPrefix{};
    m_historyNodePrefix = HistoryNodePrefix{};
    m_major = 0;
    m_minor = 0;
    m_ownerHandle = 0;
    m_historyNodeId = 0;
    m_showHistory = false;
    m_recordHistory = false;
    m_direction = DRW_Coord();
    m_draftAngle = 0.0;
    m_startDraftDistance = 0.0;
    m_endDraftDistance = 0.0;
    m_scaleFactor = 1.0;
    m_twistAngle = 0.0;
    m_alignAngle = 0.0;
    m_binaryBlob1.clear();
    m_binaryBlob2.clear();
    m_shapeParams.clear();
    m_sweepActionBody = SweepActionBodyCapture{};
    m_operation = 0;
    m_operand1 = 0;
    m_operand2 = 0;
    m_bl92 = 0;
    m_bl95 = 0;
    m_baseDist = 0.0;
    m_otherDist = 0.0;
    m_edges.clear();
    m_radiuses.clear();
    m_startSetbacks.clear();
    m_endSetbacks.clear();
    m_axisPoint = DRW_Coord();
    m_revolveDirection = DRW_Coord();
    m_revolveAngle = 0.0;
    m_startAngle = 0.0;
    m_bd44 = 0.0;
    m_bd45 = 0.0;
    m_b290 = false;
    m_isCloseToAxis = false;
    m_numCrossSections = 0;
    m_numGuides = 0;
    m_extrusionDxfProjection = ExtrusionDxfProjection{};
    m_prefixStatuses.clear();
}

namespace {

struct AcShReader {
    using Status = DRW_AssociativePrefixStatus;
    using Kind = Status::Kind;
    DRW_AcShHistoryObject& object;
    DRW::Version version;
    dwgBuffer* body;
    dwgBuffer* strings;
    dwgBuffer& handles;
    const drw_detail::AssocObjectFrame& frame;
    std::uint32_t objectSize;

    bool bodyFits() const {
        return objectBodyFitsSize(currentObjectDwgBit(body), frame.bodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(strings), frame.stringEnd);
    }

    bool readLong(std::int32_t& value) {
        return readBitLongWithinBody(body, version, frame.bodyEnd, value);
    }

    bool readDouble(double& value) {
        return readBitDoubleWithinBody(body, version, frame.bodyEnd, value);
    }

    bool readVersion() {
        std::int32_t major = 0, minor = 0;
        if (!readLong(major) || !readLong(minor))
            return false;
        object.m_major = static_cast<std::uint32_t>(major);
        object.m_minor = static_cast<std::uint32_t>(minor);
        return true;
    }

    void appendStatus(Kind kind, std::uint64_t start, Status::ParseStatus status, std::uint16_t revision,
                      std::size_t handleCount = 0, std::size_t valueCount = 0, std::int32_t count = 0) {
        object.m_prefixStatuses.push_back(makeAssocPrefixStatus(
            kind, start, currentObjectDwgBit(body), status, revision, handleCount, valueCount, count));
    }

    bool readHistory() {
        const auto start = currentObjectDwgBit(body);
        dwgBuffer probe = *body;
        std::int32_t major = 0, minor = 0, id = 0;
        bool show = false, record = false;
        const bool modern = version > DRW::AC1018;
        const auto end = modern ? frame.bodyEnd : objectSize;
        const bool complete = (!modern || frame.bodyEndKnown)
            && readBitLongWithinBody(&probe, version, end, major)
            && readBitLongWithinBody(&probe, version, end, minor)
            && readBitLongWithinBody(&probe, version, end, id)
            && readBitWithinBody(&probe, version, end, show)
            && readBitWithinBody(&probe, version, end, record)
            && probe.isGood() && objectBodyFitsSize(currentObjectDwgBit(&probe), end)
            && objectBodyFitsSize(currentObjectDwgBit(strings), frame.stringEnd);
        const auto owner = readObjectHandleRef(&handles, frame.handleEnd);
        const bool handlesComplete = handles.isGood();
        appendStatus(Kind::AcDbShHistoryNode, start, prefixStatusFromGood(complete && handlesComplete),
                     static_cast<std::uint16_t>(major), handlesComplete ? 1u : 0u);
        if (!complete || !handlesComplete)
            return false;
        *body = probe;
        object.m_major = static_cast<std::uint32_t>(major);
        object.m_minor = static_cast<std::uint32_t>(minor);
        object.m_ownerHandle = owner;
        object.m_historyNodeId = static_cast<std::uint32_t>(id);
        object.m_showHistory = show;
        object.m_recordHistory = record;
        return true;
    }

    bool readPrefix() {
        auto& expression = object.m_evalExprPrefix;
        auto& history = object.m_historyNodePrefix;
        const auto evalStart = currentObjectDwgBit(body);
        const bool evalOk = readEvalExprPrefix(version, body, strings, &handles, frame.bodyEnd,
                                               objectSize, expression, frame.handleEnd);
        appendStatus(Kind::AcDbEvalExpr, evalStart, prefixStatusFromGood(evalOk && bodyFits()), 0,
                     evalOk && expression.m_valueCode == 91 ? 1u : 0u,
                     evalOk && expression.m_hasEvaluatedValue ? 1u : 0u, evalOk ? expression.m_valueCode : 0);
        const auto historyStart = currentObjectDwgBit(body);
        const bool historyOk = evalOk && readShHistoryNodePrefix(
            version, body, strings, &handles, frame.bodyEnd, objectSize, history, frame.handleEnd);
        appendStatus(Kind::AcDbShHistoryNode, historyStart, prefixStatusFromGood(historyOk && bodyFits()), 0,
                     historyOk ? 1u : 0u, historyOk ? 20u : 0u, historyOk ? history.m_nodeValue : 0);
        return historyOk;
    }

    template<class ParseSweep>
    void readSweep(ParseSweep parseSweep) {
        // The shared sweep/extrusion capture retains the two embedded entities
        // and any opaque suffix. An unclassified suffix keeps the status Partial.
        const auto start = currentObjectDwgBit(body);
        DRW_AcShHistoryObject::SweepActionBodyCapture parsed;
        auto end = start;
        const bool ok = parseSweep(version, body, frame.bodyEnd, parsed, end);
        auto& sweep = object.m_sweepActionBody;
        if (ok) {
            sweep = std::move(parsed);
            object.m_major = static_cast<std::uint32_t>(sweep.m_operationMajor);
            object.m_minor = static_cast<std::uint32_t>(sweep.m_operationMinor);
            object.m_direction = sweep.m_direction;
            object.m_draftAngle = sweep.m_scalars[0];
            object.m_startDraftDistance = sweep.m_scalars[1];
            object.m_endDraftDistance = sweep.m_scalars[2];
            object.m_twistAngle = sweep.m_scalars[3];
            object.m_scaleFactor = sweep.m_scalars[4];
            object.m_alignAngle = sweep.m_scalars[5];
            object.m_binaryBlob1 = sweep.m_profileBits;
            object.m_binaryBlob2 = sweep.m_pathBits;
        }
        const auto status = ok && sweep.m_exactBodyEnd && bodyFits()
            ? Status::ParseStatus::Complete : Status::ParseStatus::Partial;
        appendStatus(Kind::AcShActionBody, start, status, static_cast<std::uint16_t>(object.m_major), 0,
                     object.m_binaryBlob1.size() + object.m_binaryBlob2.size(),
                     ok ? static_cast<std::int32_t>(sweep.m_profileBitSize) : -1);
        object.m_prefixStatuses.back().m_sourceAssumption = "ACadRust peer + hash-bound AC1027 cursor trace";
    }

    std::size_t dimensions() const {
        const auto& name = object.m_recordName;
        if (name == "ACSH_BOX_CLASS" || name == "ACSH_WEDGE_CLASS") return 3;
        if (name == "ACSH_SPHERE_CLASS") return 1;
        if (name == "ACSH_CYLINDER_CLASS" || name == "ACSH_CONE_CLASS") return 4;
        return 0;
    }

    void readPrimitive(std::size_t count) {
        // A short primitive retains the dimensions already decoded.
        const auto start = currentObjectDwgBit(body);
        const bool versionOk = readVersion();
        auto& values = object.m_shapeParams;
        values.clear();
        values.reserve(count);
        for (std::size_t i = 0; versionOk && i < count; ++i) {
            double value = 0.0;
            if (!readDouble(value))
                break;
            values.push_back(value);
        }
        const bool complete = versionOk && body->isGood() && bodyFits() && values.size() == count;
        appendStatus(Kind::AcShActionBody, start, prefixStatusFromGood(complete),
                     static_cast<std::uint16_t>(object.m_major), 0, values.size(), static_cast<std::int32_t>(count));
    }

    bool readDoubles(std::int32_t count, std::vector<double>& values) {
        if (!isValidAssocCount(count) || !DRW::reserve(values, count))
            return false;
        for (std::int32_t i = 0; i < count; ++i) {
            double value = 0.0;
            if (!readDouble(value))
                return false;
            values.push_back(value);
        }
        return true;
    }

    bool readEdges(bool chamfer) {
        std::int32_t bl92 = 0, count = 0;
        double base = 0.0, other = 0.0;
        std::vector<std::uint32_t> edges;
        if (!readLong(bl92) || (chamfer && (!readDouble(base) || !readDouble(other)))
            || !readLong(count) || !isValidAssocCount(count) || !DRW::reserve(edges, count))
            return false;
        for (std::int32_t i = 0; i < count; ++i) {
            std::int32_t edge = 0;
            if (!readLong(edge))
                return false;
            edges.push_back(static_cast<std::uint32_t>(edge));
        }
        if (chamfer) {
            std::int32_t bl95 = 0;
            if (!readLong(bl95))
                return false;
            object.m_baseDist = base;
            object.m_otherDist = other;
            object.m_bl95 = static_cast<std::uint32_t>(bl95);
        } else {
            std::int32_t radii = 0, starts = 0, ends = 0;
            std::vector<double> values, startSetbacks, endSetbacks;
            // Counts are start then end. The value arrays appear in reverse order.
            if (!readLong(radii) || !readDoubles(radii, values)
                || !readLong(starts) || !readLong(ends)
                || !readDoubles(ends, endSetbacks) || !readDoubles(starts, startSetbacks))
                return false;
            object.m_radiuses = std::move(values);
            object.m_endSetbacks = std::move(endSetbacks);
            object.m_startSetbacks = std::move(startSetbacks);
        }
        object.m_bl92 = static_cast<std::uint32_t>(bl92);
        object.m_edges = std::move(edges);
        return true;
    }

    bool readRevolve() {
        const auto fieldFailed = [this](const char* field) {
            DRW_DBG("ACSH_REVOLVE_CLASS field failed at body bit ");
            DRW_DBG(currentObjectDwgBit(body)); DRW_DBG(": "); DRW_DBG(field); DRW_DBG("\n");
            return false;
        };
        DRW_DBG("ACSH_REVOLVE_CLASS shared prefix ends at body bit ");
        DRW_DBG(currentObjectDwgBit(body)); DRW_DBG("\n");
        auto& axis = object.m_axisPoint;
        auto& direction = object.m_revolveDirection;
        if (!read3BitDoubleWithinBody(body, version, frame.bodyEnd, axis))
            return fieldFailed("axis point");
        DRW_DBG("ACSH_REVOLVE_CLASS axis point end=");
        DRW_DBG(currentObjectDwgBit(body)); DRW_DBG(" value=");
        DRW_DBG(axis.x); DRW_DBG(","); DRW_DBG(axis.y); DRW_DBG(","); DRW_DBG(axis.z); DRW_DBG("\n");
        if (!read2RawDoubleWithinBody(body, version, frame.bodyEnd, direction))
            return fieldFailed("direction");
        DRW_DBG("ACSH_REVOLVE_CLASS direction end=");
        DRW_DBG(currentObjectDwgBit(body)); DRW_DBG(" value=");
        DRW_DBG(direction.x); DRW_DBG(","); DRW_DBG(direction.y); DRW_DBG("\n");
        const auto start = currentObjectDwgBit(body);
        dwgBuffer probe = body->forkIndependent();
        const auto code = probe.get2Bits();
        const bool ok = readDouble(object.m_revolveAngle);
        DRW_DBG("ACSH_REVOLVE_CLASS trace revolve angle start="); DRW_DBG(start);
        DRW_DBG(" code="); DRW_DBG(static_cast<unsigned>(code));
        DRW_DBG(" ok="); DRW_DBG(ok); DRW_DBG(" end="); DRW_DBG(currentObjectDwgBit(body));
        DRW_DBG(" value="); DRW_DBG(object.m_revolveAngle); DRW_DBG("\n");
        if (!ok)
            return fieldFailed("revolve angle");
        if (!readDouble(object.m_startAngle))
            return fieldFailed("start angle");
        if (!readDouble(object.m_draftAngle))
            return fieldFailed("draft angle");
        if (!readDouble(object.m_bd44) || !readDouble(object.m_bd45))
            return fieldFailed("bd44/bd45");
        if (!readDouble(object.m_twistAngle))
            return fieldFailed("twist angle");
        if (!readBitWithinBody(body, version, frame.bodyEnd, object.m_b290)
            || !readBitWithinBody(body, version, frame.bodyEnd, object.m_isCloseToAxis))
            return fieldFailed("boolean flags");
        return true;
    }

    bool readLoft() {
        const auto readCount = [this](const char* field, std::int32_t& value) {
            const auto start = currentObjectDwgBit(body);
            const bool ok = readLong(value);
            DRW_DBG("ACSH_LOFT_CLASS trace "); DRW_DBG(field);
            DRW_DBG(" start="); DRW_DBG(start); DRW_DBG(" ok="); DRW_DBG(ok);
            DRW_DBG(" value="); DRW_DBG(value); DRW_DBG(" end="); DRW_DBG(currentObjectDwgBit(body));
            DRW_DBG("\n");
            return ok;
        };
        std::int32_t cross = 0, guides = 0;
        if (!readCount("numCrossSections", cross) || !readCount("numGuides", guides))
            return false;
        // Cross-section and guide handles are outside the data stream.
        const bool valid = isValidAssocCount(cross) && isValidAssocCount(guides);
        DRW_DBG("ACSH_LOFT_CLASS count validation cross=");
        DRW_DBG(cross); DRW_DBG(" guides="); DRW_DBG(guides);
        DRW_DBG(" valid="); DRW_DBG(valid); DRW_DBG("\n");
        if (!valid)
            return false;
        object.m_numCrossSections = static_cast<std::uint32_t>(cross);
        object.m_numGuides = static_cast<std::uint32_t>(guides);
        return true;
    }

    bool readOperation() {
        const auto start = currentObjectDwgBit(body);
        if (!readVersion())
            return false;
        const auto& name = object.m_recordName;
        if (name == "ACSH_BOOLEAN_CLASS") {
            std::uint8_t operation = 0;
            std::int32_t first = 0, second = 0;
            if (!readRawCharWithinBody(body, version, frame.bodyEnd, operation)
                || !readLong(first) || !readLong(second))
                return false;
            object.m_operation = static_cast<std::int8_t>(operation); // RCd
            object.m_operand1 = static_cast<std::uint32_t>(first);
            object.m_operand2 = static_cast<std::uint32_t>(second);
        } else if (name == "ACSH_TORUS_CLASS") {
            double major = 0.0, minor = 0.0;
            if (!readDouble(major) || !readDouble(minor))
                return false;
            object.m_shapeParams.push_back(major);
            object.m_shapeParams.push_back(minor);
        } else if (name == "ACSH_REVOLVE_CLASS") {
            if (!readRevolve())
                return false;
        } else if (name == "ACSH_LOFT_CLASS") {
            if (!readLoft())
                return false;
        } else if (!readEdges(name == "ACSH_CHAMFER_CLASS")) {
            return false;
        }
        appendStatus(Kind::AcShActionBody, start, prefixStatusFromGood(body->isGood() && bodyFits()),
                     static_cast<std::uint16_t>(object.m_major));
        return true;
    }
};

} // namespace

bool DRW_AcShHistoryObject::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    const auto fail = drw_detail::makeDwgObjectParseFailure(buf, [this]() { reset(); });
    if (!buf)
        return fail();
    try {
        reset();
        dwgBuffer stringBuffer = *buf;
        dwgBuffer* strings = version > DRW::AC1018 ? &stringBuffer : buf;
        const bool parsed = DRW_TableEntry::parseDwg(version, buf, strings, bs);
        DRW_DBG("\n***************************** parsing ACSH shell ************************\n");
        if (!parsed)
            return fail();

        dwgBuffer handles = *buf;
        drw_detail::AssocObjectFrame frame;
        if (!drw_detail::readAssocObjectFrame(frame, version, buf, strings, handles,
                                             objSize, bs, handle, numReactors, xDictFlag))
            return fail();
        AcShReader reader{*this, version, buf, strings, handles, frame, objSize};
        if (m_recordName == "ACSH_HISTORY_CLASS") {
            if (!reader.readHistory())
                return fail();
        } else {
            const auto dimensions = reader.dimensions();
            const bool sweep = m_recordName == "ACSH_SWEEP_CLASS" || m_recordName == "ACSH_EXTRUSION_CLASS";
            // BREP carries an ACIS payload and remains outside the scalar projection.
            const bool operation = m_recordName == "ACSH_BOOLEAN_CLASS" || m_recordName == "ACSH_CHAMFER_CLASS"
                || m_recordName == "ACSH_FILLET_CLASS" || m_recordName == "ACSH_TORUS_CLASS"
                || m_recordName == "ACSH_REVOLVE_CLASS" || m_recordName == "ACSH_LOFT_CLASS";
            if ((dimensions || sweep || operation) && reader.readPrefix()) {
                if (sweep)
                    reader.readSweep(parseSweepActionBody);
                else if (buf->isGood()) {
                    if (dimensions)
                        reader.readPrimitive(dimensions);
                    else if (!reader.readOperation())
                        return fail();
                }
            }
        }
        if (frame.commonHandlesOk) {
            parentHandle = frame.parent;
            reactorHandles = std::move(frame.reactors);
            xDictHandle = frame.xdict;
        }
        DRW_DBG("ACSH shell: "); DRW_DBG(m_recordName.c_str()); DRW_DBG("\n");
        return true;
    } catch (...) {
        return fail();
    }
}
