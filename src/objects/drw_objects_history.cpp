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

bool DRW_AcShHistoryObject::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    DRW_DBG("\n***************************** parsing ACSH shell ************************\n");
    if (!ret)
        return fail();

    std::uint32_t objectDataEnd = 0;
    const bool objectDataEndKnown = objectBodyDataEnd(
        version, sBuf, objSize, objectDataEnd);
    const std::uint32_t boundedBodyEnd = objectDataEndKnown
        ? objectDataEnd : objSize;
    std::uint32_t stringDataEnd = objSize;
    if (version > DRW::AC1018 && objSize != 0) {
        std::uint64_t stringStartBit = 0;
        std::uint64_t stringEndBit = 0;
        if (!sBuf->getR2007StringStreamBounds(
                objSize, stringStartBit, stringEndBit)
            || stringStartBit > objSize || stringEndBit > objSize
            || stringEndBit < stringStartBit
            || stringStartBit > std::numeric_limits<std::uint32_t>::max()
            || stringEndBit > std::numeric_limits<std::uint32_t>::max()
            || currentObjectDwgBit(sBuf) != stringStartBit)
            return fail();
        stringDataEnd = static_cast<std::uint32_t>(stringEndBit);
    }

    const auto bodyFits = [buf, sBuf, boundedBodyEnd, stringDataEnd]() {
        return objectBodyFitsSize(currentObjectDwgBit(buf), boundedBodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(sBuf), stringDataEnd);
    };
    if (!bodyFits() && version > DRW::AC1018)
        return fail();

    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &hBuff, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    const bool commonHandlesOk = hBuff.isGood()
        && readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                   &parsedParentHandle, &parsedReactors,
                                   &parsedXDictHandle, handleEndBit);
    // Keep the legacy AC1018 raw-shell fallback; modern object frames expose
    // the handle boundary and must reject a truncated common prefix.
    if (version > DRW::AC1018 && !commonHandlesOk) {
        return fail();
    }

    const auto readBodyLong = [buf, version, boundedBodyEnd](
                                  std::int32_t& value) {
        return readBitLongWithinBody(buf, version, boundedBodyEnd, value);
    };
    const auto readBodyBit = [buf, version, boundedBodyEnd](bool& value) {
        return readBitWithinBody(buf, version, boundedBodyEnd, value);
    };
    const auto readBodyDouble = [buf, version, boundedBodyEnd](double& value) {
        return readBitDoubleWithinBody(buf, version, boundedBodyEnd, value);
    };
    const auto readBodyPoint = [buf, version, boundedBodyEnd](DRW_Coord& value) {
        return read3BitDoubleWithinBody(buf, version, boundedBodyEnd, value);
    };
    const auto readBodyRawPoint = [buf, version, boundedBodyEnd](DRW_Coord& value) {
        return read2RawDoubleWithinBody(buf, version, boundedBodyEnd, value);
    };
    auto appendPrefixStatus = [&](DRW_AssociativePrefixStatus::Kind kind,
                                  std::uint64_t startBit,
                                  DRW_AssociativePrefixStatus::ParseStatus status,
                                  std::uint16_t classVersion,
                                  size_t decodedHandleCount = 0,
                                  size_t decodedValueCount = 0,
                                  std::int32_t decodedCountValue = 0) {
        m_prefixStatuses.push_back(makeAssocPrefixStatus(
            kind, startBit, currentObjectDwgBit(buf), status, classVersion,
            decodedHandleCount, decodedValueCount, decodedCountValue));
    };
    if (m_recordName == "ACSH_HISTORY_CLASS") {
        const std::uint64_t startBit = currentObjectDwgBit(buf);
        dwgBuffer bodyBuff = *buf;
        std::int32_t major = 0;
        std::int32_t minor = 0;
        std::int32_t historyNodeId = 0;
        bool showHistory = false;
        bool recordHistory = false;
        const bool modern = version > DRW::AC1018;
        const std::uint32_t bodyEnd = modern ? boundedBodyEnd : objSize;
        const bool bodyComplete =
            (!modern || objectDataEndKnown)
            && readBitLongWithinBody(&bodyBuff, version, bodyEnd, major)
            && readBitLongWithinBody(&bodyBuff, version, bodyEnd, minor)
            && readBitLongWithinBody(&bodyBuff, version, bodyEnd, historyNodeId)
            && readBitWithinBody(&bodyBuff, version, bodyEnd, showHistory)
            && readBitWithinBody(&bodyBuff, version, bodyEnd, recordHistory)
            && bodyBuff.isGood()
            && objectBodyFitsSize(currentObjectDwgBit(&bodyBuff), bodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(sBuf), stringDataEnd);
        const std::uint32_t ownerHandle =
            readObjectHandleRef(&hBuff, handleEndBit);
        const bool handlesComplete = hBuff.isGood();
        appendPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbShHistoryNode, startBit,
            prefixStatusFromGood(bodyComplete && handlesComplete),
            static_cast<std::uint16_t>(major), handlesComplete ? 1u : 0u,
            0, 0);
        if (!bodyComplete || !handlesComplete) {
            return fail();
        }
        *buf = bodyBuff;
        m_major = static_cast<std::uint32_t>(major);
        m_minor = static_cast<std::uint32_t>(minor);
        m_ownerHandle = ownerHandle;
        m_historyNodeId = static_cast<std::uint32_t>(historyNodeId);
        m_showHistory = showHistory;
        m_recordHistory = recordHistory;
    } else if (m_recordName == "ACSH_SWEEP_CLASS"
               || m_recordName == "ACSH_EXTRUSION_CLASS") {
        // ACSH_EXTRUSION_CLASS and ACSH_SWEEP_CLASS share this candidate
        // AcDbShSweepBase action-body order. parseSweepActionBody bounds every
        // read, captures both embedded entity bit strings and preserves any
        // unclassified suffix; an opaque suffix keeps the prefix Partial and
        // the profile remains excluded from strict output.
        const std::uint64_t evalStartBit = currentObjectDwgBit(buf);
        const bool evalParsed = readEvalExprPrefix(
            version, buf, sBuf, &hBuff, boundedBodyEnd, objSize,
            m_evalExprPrefix, handleEndBit);
        appendPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbEvalExpr, evalStartBit,
            prefixStatusFromGood(evalParsed && bodyFits()), 0,
            evalParsed && m_evalExprPrefix.m_valueCode == 91 ? 1u : 0u,
            evalParsed && m_evalExprPrefix.m_hasEvaluatedValue ? 1u : 0u,
            evalParsed ? m_evalExprPrefix.m_valueCode : 0);
        const std::uint64_t historyStartBit = currentObjectDwgBit(buf);
        const bool historyParsed = evalParsed
            && readShHistoryNodePrefix(version, buf, sBuf, &hBuff,
                                       boundedBodyEnd, objSize,
                                       m_historyNodePrefix, handleEndBit);
        appendPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbShHistoryNode,
            historyStartBit,
            prefixStatusFromGood(historyParsed && bodyFits()), 0,
            historyParsed ? 1u : 0u, historyParsed ? 20u : 0u,
            historyParsed ? m_historyNodePrefix.m_nodeValue : 0);
        if (evalParsed && historyParsed) {
            const std::uint64_t actionBodyStartBit = currentObjectDwgBit(buf);
            SweepActionBodyCapture parsed;
            std::uint64_t parsedEndBit = actionBodyStartBit;
            const bool sweepTailOk = parseSweepActionBody(
                version, buf, boundedBodyEnd, parsed, parsedEndBit);
            if (sweepTailOk) {
                m_sweepActionBody = std::move(parsed);
                m_major = static_cast<std::uint32_t>(
                    m_sweepActionBody.m_operationMajor);
                m_minor = static_cast<std::uint32_t>(
                    m_sweepActionBody.m_operationMinor);
                m_direction = m_sweepActionBody.m_direction;
                m_draftAngle = m_sweepActionBody.m_scalars[0];
                m_startDraftDistance = m_sweepActionBody.m_scalars[1];
                m_endDraftDistance = m_sweepActionBody.m_scalars[2];
                m_twistAngle = m_sweepActionBody.m_scalars[3];
                m_scaleFactor = m_sweepActionBody.m_scalars[4];
                m_alignAngle = m_sweepActionBody.m_scalars[5];
                m_binaryBlob1 = m_sweepActionBody.m_profileBits;
                m_binaryBlob2 = m_sweepActionBody.m_pathBits;
            }
            const auto actionStatus = sweepTailOk
                && m_sweepActionBody.m_exactBodyEnd && bodyFits()
                ? DRW_AssociativePrefixStatus::ParseStatus::Complete
                : DRW_AssociativePrefixStatus::ParseStatus::Partial;
            appendPrefixStatus(
                DRW_AssociativePrefixStatus::Kind::AcShActionBody,
                actionBodyStartBit, actionStatus,
                static_cast<std::uint16_t>(m_major), 0,
                m_binaryBlob1.size() + m_binaryBlob2.size(),
                sweepTailOk ? static_cast<std::int32_t>(
                    m_sweepActionBody.m_profileBitSize) : -1);
            if (!m_prefixStatuses.empty())
                m_prefixStatuses.back().m_sourceAssumption =
                    "ACadRust peer + hash-bound AC1027 cursor trace";
        }
    } else if (m_recordName == "ACSH_BOX_CLASS"
               || m_recordName == "ACSH_WEDGE_CLASS"
               || m_recordName == "ACSH_SPHERE_CLASS"
               || m_recordName == "ACSH_CYLINDER_CLASS"
               || m_recordName == "ACSH_CONE_CLASS") {
        // Primitive-shape body = AcDbEvalExpr_fields + AcDbShHistoryNode_fields
        // + major BL + minor BL + per-class dims (BD). Reuses the shared prefix
        // skips from the SWEEP arm; matches dwgTs parseAcshBoxOrWedgeBody /
        // parseAcshSphereClass / parseAcshCylinderOrConeBody.
        const std::uint64_t evalStartBit = currentObjectDwgBit(buf);
        const bool evalParsed = readEvalExprPrefix(
            version, buf, sBuf, &hBuff, boundedBodyEnd, objSize,
            m_evalExprPrefix, handleEndBit);
        appendPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbEvalExpr, evalStartBit,
            prefixStatusFromGood(evalParsed && bodyFits()), 0,
            evalParsed && m_evalExprPrefix.m_valueCode == 91 ? 1u : 0u,
            evalParsed && m_evalExprPrefix.m_hasEvaluatedValue ? 1u : 0u,
            evalParsed ? m_evalExprPrefix.m_valueCode : 0);
        const std::uint64_t historyStartBit = currentObjectDwgBit(buf);
        const bool historyParsed = evalParsed
            && readShHistoryNodePrefix(version, buf, sBuf, &hBuff,
                                       boundedBodyEnd, objSize,
                                       m_historyNodePrefix, handleEndBit);
        appendPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbShHistoryNode,
            historyStartBit,
            prefixStatusFromGood(historyParsed && bodyFits()), 0,
            historyParsed ? 1u : 0u, historyParsed ? 20u : 0u,
            historyParsed ? m_historyNodePrefix.m_nodeValue : 0);
        if (evalParsed && historyParsed && buf->isGood()) {
            const std::uint64_t shapeStartBit = currentObjectDwgBit(buf);
            std::int32_t major = 0;
            std::int32_t minor = 0;
            const bool majorMinorOk = readBodyLong(major)
                && readBodyLong(minor);
            if (majorMinorOk) {
                m_major = static_cast<std::uint32_t>(major);
                m_minor = static_cast<std::uint32_t>(minor);
            }
            int dimCount = 3;                                   // box / wedge
            if (m_recordName == "ACSH_SPHERE_CLASS")
                dimCount = 1;                                   // radius
            else if (m_recordName == "ACSH_CYLINDER_CLASS"
                     || m_recordName == "ACSH_CONE_CLASS")
                dimCount = 4;   // height, majorRadius, minorRadius, xRadius
            m_shapeParams.clear();
            m_shapeParams.reserve(static_cast<size_t>(dimCount));
            for (int i = 0; majorMinorOk && i < dimCount; ++i) {
                double value = 0.0;
                if (!readBodyDouble(value))
                    break;
                m_shapeParams.push_back(value);
            }
            const bool shapeOk = majorMinorOk && buf->isGood() && bodyFits()
                && static_cast<int>(m_shapeParams.size()) == dimCount;
            appendPrefixStatus(
                DRW_AssociativePrefixStatus::Kind::AcShActionBody,
                shapeStartBit, prefixStatusFromGood(shapeOk),
                static_cast<std::uint16_t>(m_major), 0,
                m_shapeParams.size(), dimCount);
        }
    } else if (m_recordName == "ACSH_BOOLEAN_CLASS"
               || m_recordName == "ACSH_CHAMFER_CLASS"
               || m_recordName == "ACSH_FILLET_CLASS"
               || m_recordName == "ACSH_TORUS_CLASS"
               || m_recordName == "ACSH_REVOLVE_CLASS"
               || m_recordName == "ACSH_LOFT_CLASS") {
        // ACSH shape bodies whose fields are scalar and oracle-validatable
        // (dwgread -O JSON). All share the AcDbEvalExpr_fields +
        // AcDbShHistoryNode_fields prefix, then per-class dims. Matches dwgTs
        // parseAcshBooleanClass / parseAcshChamferClass / parseAcshFilletClass /
        // parseAcshTorusClass / parseAcshRevolveClass / parseAcshLoftClass.
        // (ACSH_BREP_CLASS is deliberately excluded: its body past the prefix is
        //  an ACIS solid payload, not scalar fields — dwg2.spec even flags
        //  "major // also in DWG?" — so it stays prefix-only + raw-shelved.)
        auto parseSharedPrefix = [&]() -> bool {
            const std::uint64_t evalStartBit = currentObjectDwgBit(buf);
            const bool evalParsed = readEvalExprPrefix(
                version, buf, sBuf, &hBuff, boundedBodyEnd, objSize,
                m_evalExprPrefix, handleEndBit);
            appendPrefixStatus(
                DRW_AssociativePrefixStatus::Kind::AcDbEvalExpr, evalStartBit,
                prefixStatusFromGood(evalParsed && bodyFits()), 0,
                evalParsed && m_evalExprPrefix.m_valueCode == 91 ? 1u : 0u,
                evalParsed && m_evalExprPrefix.m_hasEvaluatedValue ? 1u : 0u,
                evalParsed ? m_evalExprPrefix.m_valueCode : 0);
            const std::uint64_t historyStartBit = currentObjectDwgBit(buf);
            const bool historyParsed = evalParsed
                && readShHistoryNodePrefix(version, buf, sBuf, &hBuff,
                                           boundedBodyEnd, objSize,
                                           m_historyNodePrefix,
                                           handleEndBit);
            appendPrefixStatus(
                DRW_AssociativePrefixStatus::Kind::AcDbShHistoryNode,
                historyStartBit,
                prefixStatusFromGood(historyParsed && bodyFits()), 0,
                historyParsed ? 1u : 0u, historyParsed ? 20u : 0u,
                historyParsed ? m_historyNodePrefix.m_nodeValue : 0);
            return evalParsed && historyParsed && buf->isGood();
        };
        // Bounded vector<double> reader (BD elements), graceful on short read.
        auto readBoundedDoubles = [&](std::int32_t count,
                                      std::vector<double>& out) {
            out.clear();
            if (!isValidAssocCount(count))
                return false;
            if (!DRW::reserve(out, count))
                return false;
            for (std::int32_t i = 0; i < count; ++i) {
                double value = 0.0;
                if (!readBodyDouble(value))
                    return false;
                out.push_back(value);
            }
            return true;
        };

        if (parseSharedPrefix()) {
            const std::uint64_t bodyStartBit = currentObjectDwgBit(buf);
            std::int32_t major = 0;
            std::int32_t minor = 0;
            if (!readBodyLong(major) || !readBodyLong(minor))
                return fail();
            m_major = static_cast<std::uint32_t>(major);
            m_minor = static_cast<std::uint32_t>(minor);

            if (m_recordName == "ACSH_BOOLEAN_CLASS") {
                std::uint8_t operation = 0;
                std::int32_t operand1 = 0;
                std::int32_t operand2 = 0;
                if (!readRawCharWithinBody(buf, version, boundedBodyEnd,
                                           operation)
                    || !readBodyLong(operand1) || !readBodyLong(operand2))
                    return fail();
                m_operation = static_cast<std::int32_t>(
                    static_cast<std::int8_t>(operation));  // RCd
                m_operand1 = static_cast<std::uint32_t>(operand1);
                m_operand2 = static_cast<std::uint32_t>(operand2);
            } else if (m_recordName == "ACSH_CHAMFER_CLASS") {
                std::int32_t bl92 = 0;
                std::int32_t numEdges = 0;
                std::int32_t bl95 = 0;
                double baseDist = 0.0;
                double otherDist = 0.0;
                std::vector<std::uint32_t> edges;
                if (!readBodyLong(bl92) || !readBodyDouble(baseDist)
                    || !readBodyDouble(otherDist) || !readBodyLong(numEdges)
                    || !isValidAssocCount(numEdges))
                    return fail();
                if (!DRW::reserve(edges, numEdges))
                    return fail();
                for (std::int32_t i = 0; i < numEdges; ++i) {
                    std::int32_t edge = 0;
                    if (!readBodyLong(edge))
                        return fail();
                    edges.push_back(static_cast<std::uint32_t>(edge));
                }
                if (!readBodyLong(bl95))
                    return fail();
                m_bl92 = static_cast<std::uint32_t>(bl92);
                m_baseDist = baseDist;
                m_otherDist = otherDist;
                m_edges = std::move(edges);
                m_bl95 = static_cast<std::uint32_t>(bl95);
            } else if (m_recordName == "ACSH_FILLET_CLASS") {
                std::int32_t bl92 = 0;
                std::int32_t numEdges = 0;
                if (!readBodyLong(bl92) || !readBodyLong(numEdges)
                    || !isValidAssocCount(numEdges))
                    return fail();
                std::vector<std::uint32_t> edges;
                if (!DRW::reserve(edges, numEdges))
                    return fail();
                for (std::int32_t i = 0; i < numEdges; ++i) {
                    std::int32_t edge = 0;
                    if (!readBodyLong(edge))
                        return fail();
                    edges.push_back(static_cast<std::uint32_t>(edge));
                }
                std::int32_t numRadiuses = 0;
                std::int32_t numStartsetbacks = 0;
                std::int32_t numEndsetbacks = 0;
                std::vector<double> radiuses;
                std::vector<double> startSetbacks;
                std::vector<double> endSetbacks;
                if (!readBodyLong(numRadiuses)
                    || !readBoundedDoubles(numRadiuses, radiuses)
                    || !readBodyLong(numStartsetbacks)
                    || !readBodyLong(numEndsetbacks))
                    return fail();
                // spec order: endsetbacks[num_endsetbacks] then
                // startsetbacks[num_startsetbacks].
                if (!readBoundedDoubles(numEndsetbacks, endSetbacks)
                    || !readBoundedDoubles(numStartsetbacks, startSetbacks))
                    return fail();
                m_bl92 = static_cast<std::uint32_t>(bl92);
                m_edges = std::move(edges);
                m_radiuses = std::move(radiuses);
                m_endSetbacks = std::move(endSetbacks);
                m_startSetbacks = std::move(startSetbacks);
            } else if (m_recordName == "ACSH_TORUS_CLASS") {
                m_shapeParams.clear();
                double majorRadius = 0.0;
                double minorRadius = 0.0;
                if (!readBodyDouble(majorRadius)
                    || !readBodyDouble(minorRadius))
                    return fail();
                m_shapeParams.push_back(majorRadius);  // major_radius
                m_shapeParams.push_back(minorRadius);  // minor_radius
            } else if (m_recordName == "ACSH_REVOLVE_CLASS") {
                DRW_Coord axisPoint;
                DRW_Coord revolveDirection;
                double revolveAngle = 0.0;
                double startAngle = 0.0;
                double draftAngle = 0.0;
                double bd44 = 0.0;
                double bd45 = 0.0;
                double twistAngle = 0.0;
                bool b290 = false;
                bool isCloseToAxis = false;
                DRW_DBG("ACSH_REVOLVE_CLASS shared prefix ends at body bit ");
                DRW_DBG(currentObjectDwgBit(buf)); DRW_DBG("\n");
                const auto logDwgBitDouble = [buf, &readBodyDouble](
                    const char* field, double& value) {
                    const std::uint64_t startBit = currentObjectDwgBit(buf);
                    dwgBuffer codeProbe = buf->forkIndependent();
                    const std::uint8_t code = codeProbe.get2Bits();
                    const bool ok = readBodyDouble(value);
                    DRW_DBG("ACSH_REVOLVE_CLASS trace "); DRW_DBG(field);
                    DRW_DBG(" start="); DRW_DBG(startBit);
                    DRW_DBG(" code="); DRW_DBG(static_cast<unsigned>(code));
                    DRW_DBG(" ok="); DRW_DBG(ok);
                    DRW_DBG(" end="); DRW_DBG(currentObjectDwgBit(buf));
                    DRW_DBG(" value="); DRW_DBG(value); DRW_DBG("\n");
                    return ok;
                };
                const auto failRevolveField = [buf, &fail](const char* field) {
                    DRW_DBG("ACSH_REVOLVE_CLASS field failed at body bit ");
                    DRW_DBG(currentObjectDwgBit(buf)); DRW_DBG(": ");
                    DRW_DBG(field); DRW_DBG("\n");
                    return fail();
                };
                if (!readBodyPoint(axisPoint))
                    return failRevolveField("axis point");
                DRW_DBG("ACSH_REVOLVE_CLASS axis point end=");
                DRW_DBG(currentObjectDwgBit(buf)); DRW_DBG(" value=");
                DRW_DBG(axisPoint.x); DRW_DBG(","); DRW_DBG(axisPoint.y);
                DRW_DBG(","); DRW_DBG(axisPoint.z); DRW_DBG("\n");
                if (!readBodyRawPoint(revolveDirection))
                    return failRevolveField("direction");
                DRW_DBG("ACSH_REVOLVE_CLASS direction end=");
                DRW_DBG(currentObjectDwgBit(buf)); DRW_DBG(" value=");
                DRW_DBG(revolveDirection.x); DRW_DBG(",");
                DRW_DBG(revolveDirection.y); DRW_DBG("\n");
                if (!logDwgBitDouble("revolve angle", revolveAngle))
                    return failRevolveField("revolve angle");
                if (!readBodyDouble(startAngle))
                    return failRevolveField("start angle");
                if (!readBodyDouble(draftAngle))
                    return failRevolveField("draft angle");
                if (!readBodyDouble(bd44) || !readBodyDouble(bd45))
                    return failRevolveField("bd44/bd45");
                if (!readBodyDouble(twistAngle))
                    return failRevolveField("twist angle");
                if (!readBodyBit(b290) || !readBodyBit(isCloseToAxis))
                    return failRevolveField("boolean flags");
                m_axisPoint = axisPoint;
                m_revolveDirection = revolveDirection;
                m_revolveAngle = revolveAngle;
                m_startAngle = startAngle;
                m_draftAngle = draftAngle;
                m_bd44 = bd44;
                m_bd45 = bd45;
                m_twistAngle = twistAngle;
                m_b290 = b290;
                m_isCloseToAxis = isCloseToAxis;
            } else if (m_recordName == "ACSH_LOFT_CLASS") {
                std::int32_t numCross = 0;
                std::int32_t numGuides = 0;
                const auto logLoftLong = [buf, &readBodyLong](
                    const char* field, std::int32_t& value) {
                    const std::uint64_t startBit = currentObjectDwgBit(buf);
                    const bool ok = readBodyLong(value);
                    DRW_DBG("ACSH_LOFT_CLASS trace "); DRW_DBG(field);
                    DRW_DBG(" start="); DRW_DBG(startBit);
                    DRW_DBG(" ok="); DRW_DBG(ok);
                    DRW_DBG(" value="); DRW_DBG(value);
                    DRW_DBG(" end="); DRW_DBG(currentObjectDwgBit(buf));
                    DRW_DBG("\n");
                    return ok;
                };
                if (!logLoftLong("numCrossSections", numCross)
                    || !logLoftLong("numGuides", numGuides))
                    return fail();
                // crosssects[] / guides[] are CALL_SUBENT decode NOPs — the
                // per-element handles are not in the data stream (dwgTs).
                const bool validCounts = isValidAssocCount(numCross)
                    && isValidAssocCount(numGuides);
                DRW_DBG("ACSH_LOFT_CLASS count validation cross=");
                DRW_DBG(numCross); DRW_DBG(" guides=");
                DRW_DBG(numGuides); DRW_DBG(" valid=");
                DRW_DBG(validCounts); DRW_DBG("\n");
                if (!validCounts)
                    return fail();
                m_numCrossSections = static_cast<std::uint32_t>(numCross);
                m_numGuides = static_cast<std::uint32_t>(numGuides);
            }

            appendPrefixStatus(
                DRW_AssociativePrefixStatus::Kind::AcShActionBody, bodyStartBit,
                prefixStatusFromGood(buf->isGood() && bodyFits()),
                static_cast<std::uint16_t>(m_major), 0, 0, 0);
        }
    }

    DRW_UNUSED(sBuf);
    if (commonHandlesOk) {
        parentHandle = parsedParentHandle;
        reactorHandles = std::move(parsedReactors);
        xDictHandle = parsedXDictHandle;
    }
    DRW_DBG("ACSH shell: "); DRW_DBG(m_recordName.c_str()); DRW_DBG("\n");
    return ret;
    } catch (...) {
        return fail();
    }
}
