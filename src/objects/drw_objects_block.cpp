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

using drw_detail::colorBookEntryName;
using drw_detail::currentObjectDwgBit;
using drw_detail::dictionaryBitRangeAvailable;
using drw_detail::isDefaultAmbientColorProjection;
using drw_detail::mapDwgLtypeShapeFlagsToDxf;
using drw_detail::objectBodyFitsSize;
using drw_detail::objectBodyIsEmpty;
using drw_detail::objectCurrentBit;
using drw_detail::objectHandleStreamEndBit;
using drw_detail::read2RawDoubleWithinBody;
using drw_detail::read3BitDoubleWithinBody;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readBoundedObjectHandle;
using drw_detail::readBoundedObjectHandleList;
using drw_detail::readCmColorWithinBounds;
using drw_detail::readDxfIntInRange;
using drw_detail::readEmptyTableEntryHandleTail;
using drw_detail::readObjectCommonHandles;
using drw_detail::readRawBytesWithinBody;
using drw_detail::readRawCharWithinBody;
using drw_detail::readRawDoubleWithinBody;
using drw_detail::readTableEntryXrefFlagsWithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;
using drw_detail::validAmbientColorDxfProjection;

namespace {

// R12 stores the DXF-facing ratio directly. R13 and later store the
// product of ratio and view height in the DWG body.
double decodeVportAspectRatio(DRW::Version version, double height,
                              double storedRatio) {
    if (version <= DRW::AC1009 || height == 0.0)
        return storedRatio;
    return storedRatio / height;
}

// libreDWG dwg.spec BLOCK_HEADER: num_owned is VALUEOUTOFBOUNDS at 0xf00000.
constexpr std::uint32_t kMaxOwnedBlockRecordEntities = 0xF00000u;

// libreDWG dwg.spec skips insert-handle vectors at this out-of-bounds
// threshold; reject the same count before walking a potentially hostile run.
constexpr std::uint32_t kMaxBlockRecordInsertCount = 0xF00000u;

// libreDWG dwg.spec BLOCK_HEADER: preview_size is VALUEOUTOFBOUNDS at 0xa00000.
constexpr std::uint32_t kMaxBlockRecordPreviewBytes = 0xA00000u;

bool decodeLTypeTextAreaString(const std::vector<std::uint8_t>& area,
                               int offset, bool unicode,
                               DRW_TextCodec* decoder, UTF8STRING& text) {
    text.clear();
    if (offset < 0 || static_cast<std::size_t>(offset) >= area.size())
        return false;

    const std::size_t start = static_cast<std::size_t>(offset);
    std::string raw;
    if (!unicode) {
        std::size_t end = start;
        while (end < area.size() && area[end] != 0)
            ++end;
        if (end == area.size())
            return false;
        raw.assign(reinterpret_cast<const char*>(area.data() + start),
                   end - start);
        text = decoder ? decoder->toUtf8(raw) : raw;
        return true;
    }

    std::size_t end = start;
    while (end + 1 < area.size()) {
        if (area[end] == 0 && area[end + 1] == 0) {
            raw.assign(reinterpret_cast<const char*>(area.data() + start),
                       end - start);
            text = decoder ? decoder->toUtf8(raw) : raw;
            return true;
        }
        end += 2;
    }
    return false;
}

} // namespace

int drw_detail::mapDwgLtypeShapeFlagsToDxf(int flags) noexcept {
    return flags;
}

bool DRW_LType::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 3:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedDescBytes, desc,
                reader->getUtf8String()))
            return false;
        break;
    case 72:
        {
            const int parsedAlignment = reader->getInt32();
            // Autodesk's LTYPE table defines the alignment code as ASCII A.
            // Validate before assignment so malformed records do not change
            // the typed entry on a failed parse.
            if (parsedAlignment != 'A')
                return false;
            alignment = parsedAlignment;
        }
        break;
    case 73:
        size = reader->getInt32();
        if (size < 0 || size > std::numeric_limits<std::int16_t>::max())
            return false;
        {
            std::size_t retainedSegmentBytes = 0u;
            for (const std::size_t bytes : m_dxfRetainedSegmentTextBytes) {
                if (bytes > (std::numeric_limits<std::size_t>::max)()
                                - retainedSegmentBytes)
                    return false;
                retainedSegmentBytes += bytes;
            }
            if (!releaseDxfRetainedStringBytes(retainedSegmentBytes))
                return false;
            m_dxfRetainedSegmentTextBytes.clear();
        }
        declaredSize = size;
        path.clear();
        segments.clear();
        shapeHandles.clear();
        pathIdx = 0;
        if (!DRW::reserve( path, size)) {
            return false;
        }
        if (!DRW::reserve(segments, size))
            return false;
        if (!DRW::reserve(m_dxfRetainedSegmentTextBytes, size))
            return false;
        break;
    case 40:
        length = reader->getDouble();
        if (!std::isfinite(length))
            return false;
        break;
    case 49:
        if (pathIdx < 0 || pathIdx >= size)
            return false;
        {
            const double value = reader->getDouble();
            if (!std::isfinite(value))
                return false;
            DRW_LTypeSegment segment;
            segment.length = value;
            path.push_back(value);
            segments.push_back(std::move(segment));
            m_dxfRetainedSegmentTextBytes.push_back(0u);
        }
        pathIdx++;
        break;
    case 74:
        if (segments.empty())
            return false;
        {
            const int parsedShapeFlags = reader->getInt32();
            // Group 74 is a 16-bit DXF value. Preserve nonnegative values
            // outside this writer's modeled flag mask on input; typed DXF
            // output remains bounded by validateDxf().
            if (parsedShapeFlags < 0
                || parsedShapeFlags
                    > std::numeric_limits<std::int16_t>::max())
                return false;
            segments.back().shapeFlags = parsedShapeFlags;
        }
        break;
    case 75:
        if (segments.empty())
            return false;
        {
            const int parsedShapeNumber = reader->getInt32();
            if (parsedShapeNumber < 0
                || parsedShapeNumber
                   > std::numeric_limits<std::int16_t>::max())
                return false;
            segments.back().complexShapeCode = parsedShapeNumber;
        }
        break;
    case 340:
        if (segments.empty() || !reader->isValidHandleString())
            return false;
        segments.back().styleHandle = dwgHandle{};
        segments.back().styleHandle.code = 5;
        segments.back().styleHandle.ref = reader->getHandleString();
        segments.back().styleHandle.ref64 =
            segments.back().styleHandle.ref;
        break;
    case 44:
        if (segments.empty())
            return false;
        segments.back().xOffset = reader->getDouble();
        if (!std::isfinite(segments.back().xOffset))
            return false;
        break;
    case 45:
        if (segments.empty())
            return false;
        segments.back().yOffset = reader->getDouble();
        if (!std::isfinite(segments.back().yOffset))
            return false;
        break;
    case 46:
        if (segments.empty())
            return false;
        segments.back().scale = reader->getDouble();
        if (!std::isfinite(segments.back().scale))
            return false;
        break;
    case 50:
        if (segments.empty())
            return false;
        segments.back().rotation = reader->getDouble() / ARAD;
        if (!std::isfinite(segments.back().rotation))
            return false;
        break;
    case 9:
        if (segments.empty() || (segments.back().shapeFlags & 0x02) == 0
            || m_dxfRetainedSegmentTextBytes.size() != segments.size())
            return false;
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedSegmentTextBytes.back(),
                segments.back().text, reader->getUtf8String()))
            return false;
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }

    return true;
}

//! Update line type
/*!
*  Update the size and length of line type according to the path
*  @author Rallaz
*/
bool DRW_LType::update() {
    // `path` is the legacy/simple view while `segments` carries complex dash
    // metadata. Keep a last-synchronized length snapshot so edits through
    // either public view have deterministic authority without erasing edits
    // made through the other one.
    try {
        const auto sameLengths = [](const std::vector<double>& lhs,
                                    const std::vector<double>& rhs) {
            return lhs == rhs;
        };
        const auto segmentLengths = [](const std::vector<DRW_LTypeSegment>& src) {
            std::vector<double> result;
            result.reserve(src.size());
            for (const DRW_LTypeSegment& segment : src)
                result.push_back(segment.length);
            return result;
        };
        const auto hasSegmentMetadata = [](const DRW_LTypeSegment& segment) {
            return segment.complexShapeCode != 0 || segment.styleHandle.ref != 0
                || segment.styleHandle.ref64 != 0 || segment.shapeFlags != 0
                || segment.xOffset != 0.0 || segment.yOffset != 0.0
                || segment.scale != 1.0 || segment.rotation != 0.0
                || !segment.text.empty();
        };

        std::vector<double> resolvedPath = path;
        std::vector<DRW_LTypeSegment> resolvedSegments = segments;
        std::vector<std::uint32_t> resolvedShapeHandles = shapeHandles;
        bool resized = false;

        if (hasSynchronizedLengths) {
            const bool pathChanged = !sameLengths(path, synchronizedLengths);
            const std::vector<double> currentSegmentLengths =
                segmentLengths(segments);
            const bool segmentsChanged =
                !sameLengths(currentSegmentLengths, synchronizedLengths);
            if (pathChanged && segmentsChanged) {
                if (!sameLengths(path, currentSegmentLengths))
                    return false;
                resolvedPath = path;
            } else if (pathChanged) {
                resolvedPath = path;
                if (resolvedPath.size() == segments.size()) {
                    for (std::size_t i = 0; i < resolvedPath.size(); ++i)
                        resolvedSegments[i].length = resolvedPath[i];
                } else {
                    const bool complex = std::any_of(
                        segments.cbegin(), segments.cend(), hasSegmentMetadata);
                    const bool hasShapeReferences = std::any_of(
                        shapeHandles.cbegin(), shapeHandles.cend(),
                        [](std::uint32_t handle) { return handle != 0; });
                    if (complex || hasShapeReferences)
                        return false;
                    resolvedSegments.clear();
                    resolvedSegments.reserve(resolvedPath.size());
                    for (double value : resolvedPath) {
                        DRW_LTypeSegment segment;
                        segment.length = value;
                        resolvedSegments.push_back(std::move(segment));
                    }
                    resized = true;
                }
            } else if (segmentsChanged) {
                resolvedPath = currentSegmentLengths;
                resized = resolvedPath.size() != synchronizedLengths.size();
                if (resized && std::any_of(
                        shapeHandles.cbegin(), shapeHandles.cend(),
                        [](std::uint32_t handle) { return handle != 0; }))
                    return false;
            }
        } else if (resolvedPath.empty() && !resolvedSegments.empty()) {
            resolvedPath = segmentLengths(resolvedSegments);
        } else if (resolvedSegments.empty() && !resolvedPath.empty()) {
            resolvedSegments.reserve(resolvedPath.size());
            for (double value : resolvedPath) {
                DRW_LTypeSegment segment;
                segment.length = value;
                resolvedSegments.push_back(std::move(segment));
            }
        } else if (!sameLengths(resolvedPath,
                                segmentLengths(resolvedSegments))) {
            return false;
        }

        if (resolvedPath.size() > static_cast<std::size_t>(
                std::numeric_limits<std::int16_t>::max()))
            return false;
        if (!std::all_of(resolvedPath.cbegin(), resolvedPath.cend(),
                         [](double value) { return std::isfinite(value); }))
            return false;
        if (resolvedShapeHandles.size() != 0
            && resolvedShapeHandles.size() != resolvedPath.size()) {
            const bool hasShapeReferences = std::any_of(
                resolvedShapeHandles.cbegin(), resolvedShapeHandles.cend(),
                [](std::uint32_t handle) { return handle != 0; });
            if (hasShapeReferences)
                return false;
            if (!resized && hasSynchronizedLengths)
                return false;
            resolvedShapeHandles.resize(resolvedPath.size(), 0);
        }
        if (resolvedSegments.size() != resolvedPath.size())
            return false;
        for (std::size_t i = 0; i < resolvedSegments.size(); ++i) {
            DRW_LTypeSegment& segment = resolvedSegments[i];
            if (!std::isfinite(segment.length)
                || !std::isfinite(segment.xOffset)
                || !std::isfinite(segment.yOffset)
                || !std::isfinite(segment.scale)
                || !std::isfinite(segment.rotation)
                || (segment.styleHandle.ref64 != 0
                    && static_cast<std::uint32_t>(segment.styleHandle.ref64)
                           != segment.styleHandle.ref))
                return false;
            const std::uint32_t segmentHandle = segment.styleHandle.ref;
            const std::uint32_t fallbackHandle = resolvedShapeHandles.empty()
                ? 0 : resolvedShapeHandles[i];
            if (segmentHandle != 0 && fallbackHandle != 0
                && segmentHandle != fallbackHandle)
                return false;
            const std::uint32_t resolvedHandle = segmentHandle != 0
                ? segmentHandle : fallbackHandle;
            if (resolvedHandle != 0) {
                if (segment.styleHandle.code == 0)
                    segment.styleHandle.code = 5;
                segment.styleHandle.ref = resolvedHandle;
                if (segment.styleHandle.ref64 == 0)
                    segment.styleHandle.ref64 = resolvedHandle;
                if (!resolvedShapeHandles.empty())
                    resolvedShapeHandles[i] = resolvedHandle;
            }
        }

        double total = 0.0;
        for (double value : resolvedPath) {
            total += std::fabs(value);
            if (!std::isfinite(total))
                return false;
        }
        const int resolvedSize = static_cast<int>(resolvedPath.size());
        // Preserve a caller's equivalent total when summing the same dashes
        // changes its last bit. A changed pattern or a materially different
        // total still uses the freshly computed value.
        const bool unchangedPath = !hasSynchronizedLengths ||
            sameLengths(resolvedPath, synchronizedLengths);
        const bool equivalentTotal = std::isfinite(length) &&
            (total == 0.0 ? length == 0.0 : length > 0.0) &&
            (length == total ||
             length == std::nextafter(total, std::numeric_limits<double>::infinity()) ||
             length == std::nextafter(total, -std::numeric_limits<double>::infinity()));
        const double resolvedLength = unchangedPath && size == resolvedSize && equivalentTotal
            ? length : total;

        // Commit only after all validation and allocation has succeeded.
        path = std::move(resolvedPath);
        segments = std::move(resolvedSegments);
        shapeHandles = std::move(resolvedShapeHandles);
        size = resolvedSize;
        length = resolvedLength;
        if (resized)
            declaredSize = resolvedSize;
        synchronizedLengths = path;
        hasSynchronizedLengths = true;
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_LType::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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

    DRW_LType parsed;
    parsed.reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018)
        sBuf = &sBuff;
    bool ret = parsed.DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing line type *********************************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuff = *buf;
    dwgBuffer bodyStringBuff = sBuff;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuff : buf;
    dwgBuffer *bodySBuf = version > DRW::AC1018 ? &bodyStringBuff : sBuf;

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuff, parsed.objSize, bodyEnd, stringEnd))
        return fail();

    const auto readText = [version, bodyBuf, bodySBuf,
                           bodyEnd, stringEnd](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodySBuf, version,
                                            bodyEnd, stringEnd, value);
    };
    const auto readFiniteBitDouble = [bodyBuf, version, bodyEnd](double& value) {
        return readBitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && std::isfinite(value);
    };
    const auto readFiniteRawDouble = [bodyBuf, version, bodyEnd](double& value) {
        return readRawDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && std::isfinite(value);
    };

    if (!readText(parsed.name))
        return fail();

    // The observed AC1015 legacy source stores its three built-in linetype
    // rows as name-only table entries. Do not try to read the modern common
    // flag/description/pattern body from beyond the declared object boundary.
    // This bounded compatibility path does not invent a parent or handle tail.
    if (version == DRW::AC1015
        && currentObjectDwgBit(bodyBuf) == bodyEnd
        && (parsed.name == "BYBLOCK" || parsed.name == "BYLAYER"
            || parsed.name == "CONTINUOUS")) {
        parsed.length = 0.0;
        parsed.alignment = 'A';
        parsed.size = 0;
        parsed.path.clear();
        parsed.segments.clear();
        parsed.shapeHandles.clear();
        parsed.pathIdx = 0;
        parsed.synchronizedLengths.clear();
        parsed.hasSynchronizedLengths = true;
        if (!parsed.validatePayloadFields())
            return fail();
        *this = std::move(parsed);
        return true;
    }

    if (objectBodyIsEmpty(buf, version, bodyEnd)) {
        std::uint32_t parsedParentHandle = 0;
        std::vector<std::uint32_t> parsedReactors;
        std::uint32_t parsedXDictHandle = 0;
        dwgHandle parsedXrefBlockHandle;
        if (!readEmptyTableEntryHandleTail(
                version, buf, parsed.objSize, bs, parsed.handle,
                parsed.numReactors, parsed.xDictFlag, parsedParentHandle,
                parsedReactors, parsedXDictHandle, &parsedXrefBlockHandle))
            return fail();
        parsed.parentHandle = parsedParentHandle;
        parsed.reactorHandles = std::move(parsedReactors);
        parsed.xDictHandle = parsedXDictHandle;
        parsed.xrefBlockHandle = parsedXrefBlockHandle;
        parsed.pathIdx = 0;
        *this = std::move(parsed);
        return true;
    }

    if (!readTableEntryXrefFlagsWithinBody(bodyBuf, version, bodyEnd,
                                           parsed.flags)
        || !readText(parsed.desc)
        || !readFiniteBitDouble(parsed.length))
        return fail();

    std::uint8_t parsedAlignment = 0;
    std::uint8_t parsedSize = 0;
    if (!readRawCharWithinBody(bodyBuf, version, bodyEnd, parsedAlignment)
        || !readRawCharWithinBody(bodyBuf, version, bodyEnd, parsedSize))
        return fail();
    std::vector<double> parsedPath;
    std::vector<DRW_LTypeSegment> parsedSegments;
    if (!DRW::reserve(parsedPath, static_cast<int>(parsedSize))
        || !DRW::reserve(parsedSegments, static_cast<int>(parsedSize)))
        return fail();
    bool haveStrArea = false;
    for (std::uint32_t i = 0; i < parsedSize; ++i) {
        double dashLength = 0.0;
        std::int32_t shapeCode = 0;
        double offsetX = 0.0;
        double offsetY = 0.0;
        double scale = 0.0;
        double rotation = 0.0;
        std::int32_t dashFlags = 0;
        if (!readFiniteBitDouble(dashLength)
            || !readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                       shapeCode)
            || !readFiniteRawDouble(offsetX)
            || !readFiniteRawDouble(offsetY)
            || !readFiniteBitDouble(scale)
            || !readFiniteBitDouble(rotation)
            || !readBitShortWithinBody(bodyBuf, version, bodyEnd, dashFlags))
            return fail();
        if (shapeCode < 0
            || shapeCode > std::numeric_limits<std::uint16_t>::max()
            || dashFlags < 0 || dashFlags > 0x0F)
            return fail();
        DRW_LTypeSegment segment;
        segment.length = dashLength;
        segment.complexShapeCode = shapeCode;
        segment.xOffset = offsetX;
        segment.yOffset = offsetY;
        segment.scale = scale;
        segment.rotation = rotation;
        segment.shapeFlags = mapDwgLtypeShapeFlagsToDxf(dashFlags);
        // ODA §20.4.58: R2007+ carries the 512-byte text area only when the
        // embedded-text bit (0x02) is present. Shape-only records use bit 0x04
        // and have no text area in this body.
        haveStrArea |= (dashFlags & 0x02) != 0;
        parsedPath.push_back(dashLength);
        parsedSegments.push_back(std::move(segment));
    }

    std::vector<std::uint8_t> stringArea;
    if (version < DRW::AC1021) {
        if (!DRW::resize(stringArea, 256)
            || !readRawBytesWithinBody(bodyBuf, version, bodyEnd,
                                       stringArea.data(), stringArea.size()))
            return fail();
    } else if (haveStrArea) {
        if (!DRW::resize(stringArea, 512)
            || !readRawBytesWithinBody(bodyBuf, version, bodyEnd,
                                       stringArea.data(), stringArea.size()))
            return fail();
    }
    for (auto& segment : parsedSegments) {
        if ((segment.shapeFlags & 0x02) != 0
            && !decodeLTypeTextAreaString(stringArea,
                                          segment.complexShapeCode,
                                          version >= DRW::AC1021,
                                          bodyBuf->decoder, segment.text))
            return fail();
    }
    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!bodyBuf->isGood() || !bodySBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd))
        return fail();

    dwgBuffer hBuff = *buf;
    const bool ac1015InlineHandleTail = version == DRW::AC1015
        && bodyBitOffset < bodyEnd;
    dwgBuffer *hBuf = version > DRW::AC1018 || ac1015InlineHandleTail
        ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (ac1015InlineHandleTail) {
        // This AC1015 profile counts the inline handle tail in its object-size
        // field. The tail begins where the typed body parser stopped and must
        // consume exactly the remaining declared bits.
        handleEndBit = bodyEnd;
    } else {
        if (!objectHandleStreamEndBit(*hBuf, version, parsed.objSize, bs,
                                      handleEndBit))
            return fail();
        seekObjectHandleStream(version, hBuf, parsed.objSize);
    }
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuf->isGood()
        || !readObjectCommonHandles(hBuf, version, parsed.handle, parsed.numReactors,
                                    parsed.xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();

    dwgHandle parsedXrefBlockHandle;
    if (!readBoundedObjectHandle(*hBuf, parsed.handle, false,
                                 parsedXrefBlockHandle,
                                 handleEndBit))
        return fail();
    std::vector<std::uint32_t> parsedShapeHandles;
    if (!DRW::reserve(parsedShapeHandles, static_cast<int>(parsedSize)))
        return fail();
    for (std::uint8_t i = 0; i < parsedSize; ++i) {
        dwgHandle dashStyle;
        if (!readBoundedObjectHandle(*hBuf, parsed.handle, false,
                                     dashStyle, handleEndBit)) {
            const bool remainingSegmentsHaveNoResources =
                std::all_of(parsedSegments.cbegin() + i,
                            parsedSegments.cend(),
                            [](const DRW_LTypeSegment& segment) {
                                return segment.complexShapeCode == 0
                                    && segment.shapeFlags == 0;
                            });
            // This AC1015 writer sometimes omits terminal null dash handles.
            // Since the remaining segments are simple and the declared inline
            // stream is exhausted, represent those absent null references as
            // zero without weakening complex-shape resource requirements.
            if (ac1015InlineHandleTail && hBuf->isGood()
                && currentObjectDwgBit(hBuf) == bodyEnd
                && remainingSegmentsHaveNoResources) {
                for (std::uint8_t missing = i; missing < parsedSize; ++missing) {
                    parsedShapeHandles.push_back(0u);
                    parsedSegments[missing].styleHandle = dwgHandle{};
                }
                break;
            }
            return fail();
        }
        parsedShapeHandles.push_back(dashStyle.ref);
        parsedSegments[static_cast<std::size_t>(i)].styleHandle = dashStyle;
    }
    if (!hBuf->isGood())
        return fail();
    if (ac1015InlineHandleTail
        && currentObjectDwgBit(hBuf) != bodyEnd)
        return fail();

    parsed.size = parsedSize;
    parsed.path = std::move(parsedPath);
    parsed.segments = std::move(parsedSegments);
    parsed.alignment = parsedAlignment;
    parsed.parentHandle = parsedParentHandle;
    parsed.reactorHandles = std::move(parsedReactors);
    parsed.xDictHandle = parsedXDictHandle;
    parsed.xrefBlockHandle = parsedXrefBlockHandle;
    parsed.shapeHandles = std::move(parsedShapeHandles);
    parsed.pathIdx = 0;
    if (!parsed.validatePayloadFields())
        return fail();
    parsed.synchronizedLengths = parsed.path;
    parsed.hasSynchronizedLengths = true;
    *this = std::move(parsed);
    return true;
    } catch (...) {
        return fail();
    }
}

//! Class to handle layer entries
/*!
*  Class to handle layer symbol table entries
*  @author Rallaz
*/
bool DRW_Layer::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 6:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedLineTypeBytes, lineType,
                reader->getUtf8String()))
            return false;
        break;
    case DRW::dxfCode::COLOR:
        // ACI (including the negative off-layer flag), true color and color
        // name are independent DXF fields. Group order is not significant.
        color = reader->getInt32();
        m_colorDwgMethod = 0;
        m_hasDwgColorCmcMetadata = false;
        m_colorDwgFlags = 0u;
        m_colorDwgRawIndex = 0u;
        m_colorDwgName.clear();
        m_colorDwgBookName.clear();
        break;
    case 290:
        plotF = reader->getBool();
        break;
    case DRW::dxfCode::LINEWEIGHT: {
        const int rawLineweight = reader->getInt32();
        lWeight = DRW_LW_Conv::dxfInt2lineWidth(rawLineweight);
        hasInvalidDxfLineweight = rawLineweight < -3 || rawLineweight > 211;
        rawInvalidDxfLineweight = hasInvalidDxfLineweight ? rawLineweight : 0;
        break;
    }
    case DRW::dxfCode::PLOTSTYLE:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedPlotStyleHandleBytes, handlePlotS,
                reader->takeString()))
            return false;
        break;
    case 347:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedMaterialHandleBytes, handleMaterialS,
                reader->takeString()))
            return false;
        break;
    case 420:
        color24 = reader->getInt32();
        m_colorDwgMethod = 0;
        m_hasDwgColorCmcMetadata = false;
        m_colorDwgFlags = 0u;
        m_colorDwgRawIndex = 0u;
        m_colorDwgName.clear();
        m_colorDwgBookName.clear();
        break;
    case 430: {
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedColorNameBytes, colorName,
                reader->getUtf8String()))
            return false;
        m_colorDwgMethod = 0;
        m_hasDwgColorCmcMetadata = false;
        m_colorDwgFlags = 0u;
        m_colorDwgRawIndex = 0u;
        m_colorDwgName.clear();
        m_colorDwgBookName.clear();
        break;
    }
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }

    return true;
}

bool DRW_Layer::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    DRW_DBG("\n***************************** parsing layer *********************************************\n");
    if (!ret)
        return fail();

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, sBuff, objSize, bodyEnd, stringEnd))
        return fail();

    UTF8STRING parsedName;
    if (!readDwgNameWithSource(version, buf, sBuf, bodyEnd, stringEnd,
            oType, 51, handle, parsedName, m_dwgNameSource))
        return fail();
    if (objectBodyIsEmpty(buf, version, bodyEnd)) {
        std::uint32_t parsedParentHandle = 0;
        std::vector<std::uint32_t> parsedReactors;
        std::uint32_t parsedXDictHandle = 0;
        dwgHandle parsedXrefBlockHandle;
        if (!readEmptyTableEntryHandleTail(
                version, buf, objSize, bs, handle, numReactors, xDictFlag,
                parsedParentHandle, parsedReactors, parsedXDictHandle,
                &parsedXrefBlockHandle))
            return fail();
        name = std::move(parsedName);
        flags = 0;
        color = 0;
        color24 = -1;
        colorName.clear();
        m_colorDwgMethod = 0;
        plotF = true;
        lWeight = DRW_LW_Conv::widthDefault;
        parentHandle = parsedParentHandle;
        reactorHandles = std::move(parsedReactors);
        xDictHandle = parsedXDictHandle;
        xrefBlockHandle = parsedXrefBlockHandle;
        return true;
    }
    int parsedFlags = 0;
    bool parsedOff = false;
    if (!readTableEntryXrefFlagsWithinBody(buf, version, bodyEnd,
                                           parsedFlags))
        return fail();
    if (version < DRW::AC1015) {//14-
        bool parsedFrozen = false;
        bool parsedFrozenInNew = false;
        bool parsedLocked = false;
        if (!readBitWithinBody(buf, version, bodyEnd, parsedFrozen)
            || !readBitWithinBody(buf, version, bodyEnd, parsedOff)
            || !readBitWithinBody(buf, version, bodyEnd, parsedFrozenInNew)
            || !readBitWithinBody(buf, version, bodyEnd, parsedLocked))
            return fail();
        parsedFlags |= parsedFrozen ? 1 : 0; //layer frozen
        parsedFlags |= parsedFrozenInNew ? 2 : 0; //frozen in new
        parsedFlags |= parsedLocked ? 8 : 0; //locked
    }
    bool parsedPlot = true;
    auto parsedLineWeight = DRW_LW_Conv::widthDefault;
    if (version > DRW::AC1014) {//2000+
        std::int32_t f = 0;
        if (!readBitShortWithinBody(buf, version, bodyEnd, f))
            return fail();
        DRW_DBG(", flags 2000+: "); DRW_DBG(f); DRW_DBG("\n");
        parsedFlags |= f & 0x0001; //layer frozen
        parsedOff = (f & 0x0002) != 0;
        parsedFlags |= (f >> 1) & 0x0002;//frozen in new
        parsedFlags |= (f >> 1) & 0x0004;//locked
        parsedPlot = ((f >> 4) & 0x0001) != 0;
        parsedLineWeight = DRW_LW_Conv::dwgInt2lineWidth((f & 0x03E0) >> 5);
    }
    int parsedColor24 = -1;
    UTF8STRING cmcName, cmcBookName;
    std::uint32_t parsedColorValue = 0;
    std::uint8_t parsedColorMethod = 0;
    std::uint8_t parsedColorFlags = 0;
    std::uint16_t parsedColorRawIndex = 0;
    if (!readCmColorWithinBounds(buf, sBuf, version, bodyEnd, stringEnd,
                                 parsedColorValue, &parsedColor24,
                                 &cmcName, &cmcBookName, nullptr,
                                 &parsedColorMethod, &parsedColorFlags,
                                 &parsedColorRawIndex))
        return fail();
    int parsedColor = static_cast<int>(parsedColorValue);
    if (parsedOff && parsedColor > 0)
        parsedColor = -parsedColor;
    UTF8STRING parsedColorName = colorBookEntryName(
        cmcBookName, cmcName, (parsedColorFlags & 0x02u) != 0u);

    if (!buf->isGood() || !sBuf->isGood()
        || (version > DRW::AC1018
            && (!objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
                || !objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd))))
        return fail();

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = version > DRW::AC1018 ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*hBuf, version, objSize, bs,
                                  handleEndBit))
        return fail();
    seekObjectHandleStream(version, hBuf, objSize);
    if (!hBuf->isGood())
        return fail();

    dwgHandle parsedLayerControl;
    if (!readBoundedObjectHandle(*hBuf, handle, true, parsedLayerControl,
                                 handleEndBit))
        return fail();
    std::vector<std::uint32_t> parsedReactors;
    if (!readBoundedObjectHandleList(*hBuf, handle, numReactors, false,
                                     &parsedReactors, handleEndBit))
        return fail();
    std::uint32_t parsedXDictHandle = 0;
    if (xDictFlag != 1) {
        dwgHandle xDict;
        if (!readBoundedObjectHandle(*hBuf, handle, false, xDict,
                                     handleEndBit))
            return fail();
        parsedXDictHandle = xDict.ref;
    }

    std::vector<DRW_DwgSubrecordRange> parsedHandleFieldSpans;
    const auto readBodyHandle = [version, baseHandle = handle, hBuf, handleEndBit,
                                 &parsedHandleFieldSpans](
        const char *name, dwgHandle& value,
        bool allowLegacySoftPointer = false) {
        std::uint64_t startBit = 0u;
        if (!objectCurrentBit(*hBuf, startBit))
            return false;
        dwgHandle parsed;
        if (!readBoundedObjectHandle(*hBuf, baseHandle, false, parsed,
                                     handleEndBit))
            return false;
        std::uint64_t endBit = 0u;
        if (!objectCurrentBit(*hBuf, endBit) || endBit < startBit)
            return false;
        if (version >= DRW::AC1018
            && parsed.rawCode != DRW::DwgHardPointer
            && !(allowLegacySoftPointer
                 && parsed.rawCode == DRW::DwgSoftPointer
                 && parsed.ref != 0u)
            && !(parsed.ref == 0u
                 && parsed.rawCode == DRW::DwgNullReference)) {
            DRW_DBG("LAYER body hard-pointer role mismatch for ");
            DRW_DBG(name); DRW_DBG(": raw code ");
            DRW_DBG(static_cast<unsigned int>(parsed.rawCode));
            DRW_DBG(" target "); DRW_DBG(parsed.ref); DRW_DBG("\n");
            return false;
        }
        DRW_DwgSubrecordRange span;
        span.m_name = name;
        span.m_startBit = startBit;
        span.m_bitSize = endBit - startBit;
        span.m_version = version;
        span.m_rawHandleCode = parsed.rawCode;
        span.m_parseComplete = true;
        parsedHandleFieldSpans.push_back(std::move(span));
        value = parsed;
        return true;
    };
    dwgHandle parsedXrefBlockHandle;
    if (!readBodyHandle("xrefBlock", parsedXrefBlockHandle))
        return fail();
    dwgHandle parsedPlotStyle;
    if (version > DRW::AC1014
        && !readBodyHandle("plotStyle", parsedPlotStyle))
        return fail();
    dwgHandle parsedMaterial;
    if (version > DRW::AC1018
        && !readBodyHandle("material", parsedMaterial))
        return fail();
    dwgHandle parsedLineType;
    // Tracked LibreCAD ENC files use a soft pointer here. Extend the existing
    // AC1021 tolerant route only to the observed default-layer profiles; the
    // table reader records the role mismatch as an integrity error.
    const bool historicalDefaultLayer = parsedName == "0"
        && numReactors == 0 && parsedXDictHandle == 0u
        && parsedXrefBlockHandle.ref == 0u
        && (version == DRW::AC1018 || version == DRW::AC1027);
    if (!readBodyHandle("lineType", parsedLineType,
                        version == DRW::AC1021 || historicalDefaultLayer))
        return fail();
    dwgHandle parsedUnknownHandle;
    if (version >= DRW::AC1027) {
        if (!readBodyHandle("unknown", parsedUnknownHandle))
            return fail();
    }
    if (!buf->isGood() || !sBuf->isGood() || !hBuf->isGood()
        || (version > DRW::AC1018
            && !objectBodyFitsSize(currentObjectDwgBit(sBuf), objSize)))
        return fail();

    name = std::move(parsedName);
    flags = parsedFlags;
    color = parsedColor;
    color24 = parsedColor24;
    colorName = std::move(parsedColorName);
    m_colorDwgMethod = parsedColorMethod;
    m_hasDwgColorCmcMetadata = version >= DRW::AC1018;
    m_colorDwgFlags = parsedColorFlags;
    m_colorDwgRawIndex = parsedColorRawIndex;
    m_colorDwgName = std::move(cmcName);
    m_colorDwgBookName = std::move(cmcBookName);
    plotF = parsedPlot;
    lWeight = parsedLineWeight;
    parentHandle = parsedLayerControl.ref;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    xrefBlockHandle = parsedXrefBlockHandle;
    plotStyleHandle = parsedPlotStyle;
    materialHandle = parsedMaterial;
    unknownHandle = parsedUnknownHandle;
    m_dwgHandleFieldSpans = std::move(parsedHandleFieldSpans);
    handlePlotS = version > DRW::AC1014
        ? DRW::toHexStr(parsedPlotStyle.ref) : std::string();
    handleMaterialS = version > DRW::AC1018
        ? DRW::toHexStr(parsedMaterial.ref) : std::string();
    lTypeH = parsedLineType;
    if (!validatePayloadFields())
        return fail();
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_Block_Record::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    if (version > DRW::AC1018) {//2007+
        sBuf = &sBuff; //separate buffer for strings
    }
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing block record ******************************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuff = *buf;
    dwgBuffer bodyStringBuff = *sBuf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuff : buf;
    dwgBuffer *bodySBuf = version > DRW::AC1018 ? &bodyStringBuff : sBuf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuff, objSize, bodyEnd, stringEnd))
        return fail();

    const auto readText = [version, bodyBuf, bodySBuf, bodyEnd,
                           stringEnd](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodySBuf, version,
                                            bodyEnd, stringEnd, value);
    };

    const auto bodyBitRangeAvailable = [version, bodyBuf, bodyEnd](
        std::uint64_t requiredBits = 0) {
        // R13+ carries an absolute object-data bit offset. Pre-R13 records
        // retain the legacy stream behavior because their size field is not a
        // reliable body boundary.
        if (version < DRW::AC1012 || bodyEnd == 0)
            return true;
        const std::uint64_t currentBit = currentObjectDwgBit(bodyBuf);
        return currentBit <= bodyEnd && requiredBits <= bodyEnd - currentBit;
    };
    std::uint32_t insertCount = 0;//only 2000+
    std::uint32_t objectCount = 0; //only 2004+

    UTF8STRING parsedName;
    if (!readText(parsedName))
        return fail();
    int parsedFlags = 0;
    bool parsedXrefUnloaded = false;
    std::int32_t parsedXrefIndex = -1;
    DRW_Coord parsedBasePoint;
    UTF8STRING parsedXrefPath;
    UTF8STRING parsedDescription;
    std::vector<std::uint8_t> parsedPreviewData;
    int parsedInsUnits = 0;
    bool parsedCanExplode = true;
    std::uint8_t parsedBlockScaling = 0;
    std::vector<std::uint32_t> parsedEntMap;
    std::uint32_t parsedFirstEntity = DRW::NoHandle;
    std::uint32_t parsedLastEntity = DRW::NoHandle;
    std::uint32_t parsedBlock = 0;
    std::uint32_t parsedEndBlock = 0;
    std::uint32_t parsedLayoutHandle = 0;
    std::uint32_t parsedInsertCount = 0;
    std::vector<std::uint32_t> parsedInsertHandles;

    if (version > DRW::AC1018) {//2007+
        // R2007 stores only the BS resolved-state value here; is_xref_ref is
        // implicit in the table-record form and xref dependency is derived.
        std::int32_t resolved = 0;
        if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, resolved))
            return fail();
        parsedFlags |= 64;
        if (resolved == 256)
            parsedFlags |= 16;
    } else {
        bool xrefReference = false;
        std::int32_t xrefIndex = 0;
        bool xrefDependent = false;
        if (!readBitWithinBody(bodyBuf, version, bodyEnd, xrefReference)
            || !readBitShortWithinBody(bodyBuf, version, bodyEnd, xrefIndex)
            || !readBitWithinBody(bodyBuf, version, bodyEnd, xrefDependent))
            return fail();
        parsedFlags |= xrefReference << 6;//referenced external reference, block code 70, bit 7 (64)
        // The stream stores xrefindex + 1; zero represents no XREF index.
        // Keep the compressed short unsigned so indexes above INT16_MAX are
        // not sign-extended or truncated while retaining the DWG record.
        parsedXrefIndex = xrefIndex == 0 ? -1 : xrefIndex - 1;
        DRW_DBG(" xrefindex+1: "); DRW_DBG(xrefIndex);
        DRW_DBG(" xrefindex: "); DRW_DBG(parsedXrefIndex); DRW_DBG("\n");
        parsedFlags |= xrefDependent << 4;//is refx dependent, block code 70, bit 5 (16)
    }
    bool isAnonymous = false;
    bool hasAttributes = false;
    bool blockIsXref = false;
    bool xrefOverlaid = false;
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, isAnonymous)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, hasAttributes)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, blockIsXref)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, xrefOverlaid))
        return fail();
    parsedFlags |= isAnonymous; //if is anonymous block (*U) block code 70, bit 1 (1)
    parsedFlags |= hasAttributes << 1; //if block contains attdefs, block code 70, bit 2 (2)
    parsedFlags |= blockIsXref << 2; //if is a Xref, block code 70, bit 3 (4)
    parsedFlags |= xrefOverlaid << 3; //if is a overlaid Xref, block code 70, bit 4 (8)
    if (version > DRW::AC1014) {//2000+
        bool xrefUnloaded = false;
        if (!readBitWithinBody(bodyBuf, version, bodyEnd, xrefUnloaded))
            return fail();
        // The DWG loaded bit is not DXF BLOCK group-70 bit 32 (resolved). It
        // maps to BLOCK group 71: 1 means unloaded, and ODA says wire zero
        // means loaded. Keep the states independent in the model.
        parsedXrefUnloaded = blockIsXref && xrefUnloaded;
    }
    // Per ODA spec / libreDWG dwg.spec (SINCE R_2004a), num_owned is only
    // present when the block_record is neither an xref nor an overlaid xref.
    // Reading it unconditionally for XREFs misaligns the rest of the parse.
    if (version > DRW::AC1015 && !blockIsXref && !xrefOverlaid) {
        std::int32_t parsedObjectCount = 0;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                   parsedObjectCount)
            || parsedObjectCount < 0) {
            bodyBuf->invalidate();
            return fail();
        }
        objectCount = static_cast<std::uint32_t>(parsedObjectCount);
        const int remainingBytes = bodyBuf->numRemainingBytes();
        if (!bodyBuf->isGood()
            || objectCount >= kMaxOwnedBlockRecordEntities
            || remainingBytes < 0
            || static_cast<std::uint64_t>(objectCount)
                > static_cast<std::uint64_t>(remainingBytes)) {
            // Bound the file-controlled count before reserve(), and reject a
            // count that cannot fit in the enclosing object frame.
            bodyBuf->invalidate();
            return fail();
        }
        if (!DRW::reserve(parsedEntMap, objectCount))
            return fail();
    }
    if (!bodyBuf->isGood() || !bodyBitRangeAvailable())
        return fail();
    if (!read3BitDoubleWithinBody(bodyBuf, version, bodyEnd, parsedBasePoint))
        return fail();
    if (!readText(parsedXrefPath))
        return fail();

    if (version > DRW::AC1014) {//2000+
        insertCount = 0;
        bool insertTerminated = false;
        while (bodyBuf->isGood() && bodyBitRangeAvailable(8)) {
            std::uint8_t marker = 0;
            if (!readRawCharWithinBody(bodyBuf, version, bodyEnd, marker))
                return fail();
            if (marker == 0) {
                insertTerminated = true;
                break;
            }
            if (insertCount >= kMaxBlockRecordInsertCount) {
                bodyBuf->invalidate();
                return fail();
            }
            ++insertCount;
        }
        if (!bodyBuf->isGood() || !insertTerminated)
            return fail();
        parsedInsertCount = insertCount;
        if (!DRW::reserve(parsedInsertHandles, insertCount))
            return fail();
        if (!readText(parsedDescription))
            return fail();

        std::int32_t previewSize = 0;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, previewSize))
            return fail();
        const int remainingBytes = bodyBuf->numRemainingBytes();
        std::uint64_t previewBits = 0;
        if (!bodyBuf->isGood()
            || previewSize < 0
            || static_cast<std::uint32_t>(previewSize)
                > kMaxBlockRecordPreviewBytes
            || remainingBytes < 0
            || static_cast<std::uint64_t>(previewSize)
                > static_cast<std::uint64_t>(remainingBytes)
            || !dwgSafety::multiply(static_cast<std::uint64_t>(previewSize),
                                    8u, previewBits)
            || !dictionaryBitRangeAvailable(bodyBuf, version, bodyEnd,
                                            previewBits)) {
            bodyBuf->invalidate();
            return fail();
        }
        if (!DRW::resize(parsedPreviewData, previewSize))
            return fail();
        if (!readRawBytesWithinBody(bodyBuf, version, bodyEnd,
                                    parsedPreviewData.data(),
                                    parsedPreviewData.size()))
            return fail();
    }
    if (version > DRW::AC1018) {//2007+
        std::int32_t insertUnits = 0;
        if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, insertUnits)
            || !readBitWithinBody(bodyBuf, version, bodyEnd, parsedCanExplode)
            || !readRawCharWithinBody(bodyBuf, version, bodyEnd,
                                      parsedBlockScaling))
            return fail();
        parsedInsUnits = insertUnits;
    }

    if (!bodyBuf->isGood() || !bodySBuf->isGood() || !bodyBitRangeAvailable())
        return fail();

    *buf = *bodyBuf;
    if (sBuf != buf)
        *sBuf = *bodySBuf;

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = version > DRW::AC1018 ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*hBuf, version, objSize, bs,
                                  handleEndBit))
        return fail();
    seekObjectHandleStream(version, hBuf, objSize);
    if (!hBuf->isGood())
        return fail();
    dwgBuffer handleBuffer = hBuf->forkIndependent();
    const auto readHandle = [&handleBuffer, this, handleEndBit](
                                bool offset, dwgHandle& value) {
        if (!readBoundedObjectHandle(handleBuffer, handle, offset, value,
                                     handleEndBit))
            return false;
        // Relative +1/-1 encodings have no payload (ODA 2.13). The public
        // BLOCK_RECORD model stores 32-bit handles, including common refs.
        return value.ref64 <= std::numeric_limits<std::uint32_t>::max()
            && (!offset || ((value.rawCode != 0x06u && value.rawCode != 0x08u)
                            || value.size == 0u));
    };
    std::vector<DRW_DwgSubrecordRange> parsedHandleFieldSpans;
    const auto readBodyHandle = [version, &handleBuffer, &readHandle,
                                 &parsedHandleFieldSpans](
        const char *name, std::uint8_t expectedRole, bool offset,
        dwgHandle& value, bool allowLegacySoftPointer = false,
        bool allowLegacyHardOwnershipNull = false) {
        std::uint64_t startBit = 0u;
        if (!objectCurrentBit(handleBuffer, startBit))
            return false;
        dwgHandle parsed;
        // All accepted relative codes denote soft pointers. Resolve these
        // against this record, even for fields that normally use absolute
        // soft-pointer encodings such as first/last entity and INSERT refs.
        if (!readHandle(offset || expectedRole == DRW::DwgSoftPointer, parsed))
            return false;
        std::uint64_t endBit = 0u;
        if (!objectCurrentBit(handleBuffer, endBit) || endBit < startBit)
            return false;
        const bool relativeSoftPointer =
            expectedRole == DRW::DwgSoftPointer
            && (parsed.rawCode == 0x06u || parsed.rawCode == 0x08u
                || parsed.rawCode == 0x0Au || parsed.rawCode == 0x0Cu);
        if (parsed.rawCode != expectedRole && !relativeSoftPointer
            && !(allowLegacySoftPointer
                 && parsed.rawCode == DRW::DwgSoftPointer)
            && !(allowLegacyHardOwnershipNull && parsed.ref == 0u
                 && parsed.rawCode == DRW::DwgHardOwnership)
            && !(parsed.ref == 0u
                 && parsed.rawCode == DRW::DwgNullReference)) {
            DRW_DBG("BLOCK_HEADER body handle role mismatch for ");
            DRW_DBG(name); DRW_DBG(": raw code ");
            DRW_DBG(static_cast<unsigned int>(parsed.rawCode));
            DRW_DBG(" target "); DRW_DBG(parsed.ref); DRW_DBG("\n");
            return false;
        }
        DRW_DwgSubrecordRange span;
        span.m_name = name;
        span.m_startBit = startBit;
        span.m_bitSize = endBit - startBit;
        span.m_version = version;
        span.m_rawHandleCode = parsed.rawCode;
        span.m_parseComplete = true;
        parsedHandleFieldSpans.push_back(std::move(span));
        value = parsed;
        return true;
    };

    dwgHandle blockControlH;
    if (!readBodyHandle("blockControl", DRW::DwgSoftPointer, true,
                        blockControlH))
        return fail();
    std::vector<std::uint32_t> parsedReactors;
    if (!DRW::reserve(parsedReactors, numReactors))
        return fail();
    for (std::int32_t i = 0; i < numReactors; ++i) {
        dwgHandle reactor;
        if (!readHandle(false, reactor))
            return fail();
        parsedReactors.push_back(reactor.ref);
    }
    std::uint32_t parsedXDictHandle = 0;
    if (xDictFlag != 1) {
        dwgHandle xDict;
        if (!readHandle(false, xDict))
            return fail();
        parsedXDictHandle = xDict.ref;
    }
    // COMMON_TABLE_FLAGS contributes an external-reference handle before the
    // BLOCK_HEADER-specific block entity handle. It is usually null, but is
    // part of the ownership graph and must not be discarded.
    dwgHandle parsedXrefBlockHandle;
    if (!readBodyHandle("xrefBlock", DRW::DwgHardPointer, false,
                        parsedXrefBlockHandle))
        return fail();
    dwgHandle blockH;
    // Tracked LibreCAD ENC files use soft pointers for model/paper-space
    // ownership links. Preserve those wire roles in the bounded historical
    // profile; the table reader records them as errors for strict output.
    const bool historicalSpace = version == DRW::AC1021
        || ((version == DRW::AC1015 || version == DRW::AC1018
             || version == DRW::AC1027)
            && (parsedName == "*Model_Space" || parsedName == "*Paper_Space")
            && !blockIsXref && !xrefOverlaid && parsedXrefPath.empty()
            && insertCount == 0u && numReactors == 0
            && parsedXDictHandle == 0u && parsedXrefBlockHandle.ref == 0u);
    if (!readBodyHandle("block", DRW::DwgHardOwnership, true, blockH,
                        historicalSpace))
        return fail();
    parsedBlock = blockH.ref;

    // Per ODA spec / libreDWG dwg.spec — entities handle vector is gated on
    // num_owned, which itself is only present for non-XREF blocks. Mirror the
    // num_owned guard above so the loop is skipped explicitly for XREFs.
    if (version > DRW::AC1015 && !blockIsXref && !xrefOverlaid) {//2004+, non-XREF
        for (std::uint32_t i = 0; i < objectCount; ++i) {
            dwgHandle entityH;
            if (!readBodyHandle("ownedEntity", DRW::DwgHardOwnership,
                                false, entityH,
                                historicalSpace))
                return fail();
            parsedEntMap.push_back(entityH.ref);
        }
    } else if (version <= DRW::AC1015) {//2000-
        if(!blockIsXref && !xrefOverlaid){
            dwgHandle firstH;
            dwgHandle lastH;
            if (!readBodyHandle("firstEntity", DRW::DwgSoftPointer,
                                false, firstH)
                || !readBodyHandle("lastEntity", DRW::DwgSoftPointer,
                                   false, lastH))
                return fail();
            parsedFirstEntity = firstH.ref;
            parsedLastEntity = lastH.ref;
        }
    }
    dwgHandle endBlockH;
    if (!readBodyHandle("endBlock", DRW::DwgHardOwnership, true,
                        endBlockH, historicalSpace))
        return fail();
    parsedEndBlock = endBlockH.ref;

    if (version > DRW::AC1014) {//2000+
        const int remainingBytes = handleBuffer.numRemainingBytes();
        const std::uint64_t requiredHandleBytes =
            static_cast<std::uint64_t>(insertCount) + 1u; // layout handle
        if (!handleBuffer.isGood() || remainingBytes < 0
            || requiredHandleBytes > static_cast<std::uint64_t>(remainingBytes)) {
            handleBuffer.invalidate();
            return fail();
        }
        for (std::uint32_t i = 0; i < insertCount; ++i) {
            dwgHandle insertH;
            if (!readBodyHandle("insert", DRW::DwgSoftPointer, false,
                                insertH))
                return fail();
            if (insertH.ref != 0)
                parsedInsertHandles.push_back(insertH.ref);
        }
        dwgHandle layoutH;
        if (!readBodyHandle("layout", DRW::DwgHardPointer, false, layoutH,
                            false, historicalSpace))
            return fail();
        parsedLayoutHandle = layoutH.ref;  // hard pointer to owning LAYOUT (DXF 340)
    }
    if (!buf->isGood() || !sBuf->isGood() || !handleBuffer.isGood()
        || (version > DRW::AC1018
            && (!objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
                || !objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd))))
        return fail();
    *hBuf = handleBuffer;

    name = std::move(parsedName);
    flags = parsedFlags;
    xrefUnloaded = parsedXrefUnloaded;
    xrefIndex = parsedXrefIndex;
    basePoint = parsedBasePoint;
    xrefPath = std::move(parsedXrefPath);
    description = std::move(parsedDescription);
    previewData = std::move(parsedPreviewData);
    insUnits = parsedInsUnits;
    canExplode = parsedCanExplode;
    blockScaling = parsedBlockScaling;
    parentHandle = blockControlH.ref;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    xrefBlockHandle = parsedXrefBlockHandle;
    block = parsedBlock;
    entMap = std::move(parsedEntMap);
    firstEH = parsedFirstEntity;
    lastEH = parsedLastEntity;
    endBlock = parsedEndBlock;
    layoutHandle = parsedLayoutHandle;
    this->insertCount = parsedInsertCount;
    insertHandles = std::move(parsedInsertHandles);
    m_dwgHandleFieldSpans = std::move(parsedHandleFieldSpans);
    return true;
    } catch (...) {
        return fail();
    }
}

//! Class to handle text style entries
/*!
*  Class to handle text style symbol table entries
*  @author Rallaz
*/
bool DRW_Textstyle::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 3:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[0], font,
                reader->getUtf8String()))
            return false;
        break;
    case 4:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[1], bigFont,
                reader->getUtf8String()))
            return false;
        break;
    case 40:
        height = reader->getDouble();
        break;
    case 41:
        width = reader->getDouble();
        break;
    case 50:
        oblique = reader->getDouble();
        break;
    case 42:
        lastHeight = reader->getDouble();
        break;
    case 71:
        genFlag = reader->getInt32();
        break;
    case 1071: {
        const auto value=reader->getInt32();
        if(extData.empty()) {fontFamily=value;break;}
        const bool font=dxfStyleFont::prefix(extData,extData.size());
        if(!DRW_TableEntry::parseCode(code,reader))return false;
        if(font)fontFamily=value;
        break;
    }
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }

    return true;
}

bool DRW_Textstyle::validatePayloadFields() const {
    return std::isfinite(height) && std::isfinite(width)
        && std::isfinite(oblique) && std::isfinite(lastHeight)
        && flags >= 0 && (flags & ~0x75) == 0
        && genFlag >= 0 && (genFlag & ~0x06) == 0
        && dwgSafety::validReactorCount(numReactors)
        && reactorHandles.size() <= dwgSafety::MaxReactorCount
        && xDictFlag <= 1;
}

bool DRW_Textstyle::validateDxf() const {
    return validatePayloadFields()
        && (!name.empty() || (flags & 0x01) != 0)
        && flags <= std::numeric_limits<std::int16_t>::max()
        && genFlag <= std::numeric_limits<std::int16_t>::max();
}

bool DRW_Textstyle::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    DRW_DBG("\n***************************** parsing text style *********************************************\n");
    if (!ret)
        return fail();

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, sBuff, objSize, bodyEnd, stringEnd))
        return fail();

    const auto readText = [version, buf, sBuf, bodyEnd, stringEnd](UTF8STRING& value) {
        return readVariableTextWithinBounds(buf, sBuf, version, bodyEnd,
                                            stringEnd, value);
    };

    const auto readFiniteDouble = [buf, version, bodyEnd](double& value) {
        return readBitDoubleWithinBody(buf, version, bodyEnd, value)
            && std::isfinite(value);
    };

    UTF8STRING parsedName;
    if (!readText(parsedName))
        return fail();

    if (objectBodyIsEmpty(buf, version, bodyEnd)) {
        std::uint32_t parsedParentHandle = 0;
        std::vector<std::uint32_t> parsedReactors;
        std::uint32_t parsedXDictHandle = 0;
        dwgHandle parsedXrefBlockHandle;
        if (!readEmptyTableEntryHandleTail(
                version, buf, objSize, bs, handle, numReactors, xDictFlag,
                parsedParentHandle, parsedReactors, parsedXDictHandle,
                &parsedXrefBlockHandle))
            return fail();
        name = std::move(parsedName);
        flags = 0;
        parentHandle = parsedParentHandle;
        reactorHandles = std::move(parsedReactors);
        xDictHandle = parsedXDictHandle;
        xrefBlockHandle = parsedXrefBlockHandle;
        return true;
    }

    int parsedFlags = 0;
    if (!readTableEntryXrefFlagsWithinBody(buf, version, bodyEnd, parsedFlags))
        return fail();

    bool parsedShapeFile = false;
    bool parsedVerticalText = false;
    if (version > DRW::AC1018) {
        if (!readBitWithinBody(buf, version, bodyEnd, parsedShapeFile)
            || !readBitWithinBody(buf, version, bodyEnd, parsedVerticalText))
            return fail();
    } else {
        if (!readBitWithinBody(buf, version, bodyEnd, parsedVerticalText)
            || !readBitWithinBody(buf, version, bodyEnd, parsedShapeFile))
            return fail();
    }

    int parsedHeightFlags = 0;
    if (parsedShapeFile)
        parsedHeightFlags |= 1;
    if (parsedVerticalText)
        parsedHeightFlags |= 4;
    parsedFlags |= parsedHeightFlags;

    double parsedHeight = 0.0;
    double parsedWidth = 0.0;
    double parsedOblique = 0.0;
    std::uint8_t parsedGenFlag = 0;
    double parsedLastHeight = 0.0;
    if (!readFiniteDouble(parsedHeight)
        || !readFiniteDouble(parsedWidth)
        || !readFiniteDouble(parsedOblique)
        || !readRawCharWithinBody(buf, version, bodyEnd, parsedGenFlag)
        || !readFiniteDouble(parsedLastHeight))
        return fail();
    parsedOblique *= ARAD; // DWG radians to the public DXF degrees
    if (!std::isfinite(parsedOblique))
        return fail();

    UTF8STRING parsedFont;
    UTF8STRING parsedBigFont;
    if (!readText(parsedFont) || !readText(parsedBigFont)
        || !buf->isGood() || !sBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd))
        return fail();

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = version > DRW::AC1018 ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*hBuf, version, objSize, bs,
                                  handleEndBit))
        return fail();
    seekObjectHandleStream(version, hBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuf->isGood()
        || !readObjectCommonHandles(hBuf, version, handle, numReactors, xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();

    dwgHandle parsedXrefBlockHandle;
    if (!readBoundedObjectHandle(*hBuf, handle, false, parsedXrefBlockHandle,
                                 handleEndBit)
        || !buf->isGood() || !sBuf->isGood() || !hBuf->isGood())
        return fail();

    name = std::move(parsedName);
    flags = parsedFlags;
    height = parsedHeight;
    width = parsedWidth;
    oblique = parsedOblique;
    genFlag = static_cast<int>(parsedGenFlag);
    lastHeight = parsedLastHeight;
    font = std::move(parsedFont);
    bigFont = std::move(parsedBigFont);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    xrefBlockHandle = parsedXrefBlockHandle;
    return validatePayloadFields();
    } catch (...) {
        return fail();
    }
}

//! Class to handle vport entries
/*!
*  Class to handle vport symbol table entries
*  @author Rallaz
*/
bool DRW_Vport::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 10:
        lowerLeft.x = reader->getDouble();
        break;
    case 20:
        lowerLeft.y = reader->getDouble();
        break;
    case 11:
        UpperRight.x = reader->getDouble();
        break;
    case 21:
        UpperRight.y = reader->getDouble();
        break;
    case 12:
        center.x = reader->getDouble();
        break;
    case 22:
        center.y = reader->getDouble();
        break;
    case 13:
        snapBase.x = reader->getDouble();
        break;
    case 23:
        snapBase.y = reader->getDouble();
        break;
    case 14:
        snapSpacing.x = reader->getDouble();
        break;
    case 24:
        snapSpacing.y = reader->getDouble();
        break;
    case 15:
        gridSpacing.x = reader->getDouble();
        break;
    case 25:
        gridSpacing.y = reader->getDouble();
        break;
    case 16:
        viewDir.x = reader->getDouble();
        break;
    case 26:
        viewDir.y = reader->getDouble();
        break;
    case 36:
        viewDir.z = reader->getDouble();
        break;
    case 17:
        viewTarget.x = reader->getDouble();
        break;
    case 27:
        viewTarget.y = reader->getDouble();
        break;
    case 37:
        viewTarget.z = reader->getDouble();
        break;
    case 40:
        height = reader->getDouble();
        break;
    case 41:
        ratio = reader->getDouble();
        break;
    case 42:
        lensHeight = reader->getDouble();
        break;
    case 43:
        frontClip = reader->getDouble();
        break;
    case 44:
        backClip = reader->getDouble();
        break;
    case 50:
        snapAngle = reader->getDouble();
        break;
    case 51:
        twistAngle = reader->getDouble();
        break;
    case 71:
        viewMode = reader->getInt32();
        break;
    case 72:
        circleZoom = reader->getInt32();
        break;
    case 73:
        fastZoom = reader->getInt32();
        break;
    case 74:
        ucsIcon = reader->getInt32();
        break;
    case 75:
        snap = reader->getInt32();
        break;
    case 76:
        grid = reader->getInt32();
        break;
    case 77:
        snapStyle = reader->getInt32();
        break;
    case 78:
        snapIsopair = reader->getInt32();
        break;
    case 60:
        gridBehavior = reader->getInt32();
        break;
    case 61:
        gridMajorLines = reader->getInt32();
        break;
    case 63:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            m_ambientColorCmc = {};
            ambientColor = static_cast<std::uint32_t>(value);
        }
        break;
    case 421:
        if (!readDxfIntInRange(reader, 0, 0xFFFFFF, ambientColorRgb))
            return false;
        m_ambientColorCmc = {};
        break;
    case 431:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfAmbientColorNameBytes, ambientColorName,
                reader->getUtf8String()))
            return false;
        m_ambientColorCmc = {};
        break;
    case 65:
        ucsPerVP = reader->getBool();
        break;
    case 79:
        ucsOrthoType = reader->getInt32();
        break;
    case 110: case 120: case 130:
    case 111: case 121: case 131:
    case 112: case 122: case 132:
        readCoordTripletCode(code, reader, ucsOrigin, ucsXAxis, ucsYAxis);
        break;
    case 141:
        brightness = reader->getDouble();
        break;
    case 142:
        contrast = reader->getDouble();
        break;
    case 146:
        ucsElevation = reader->getDouble();
        break;
    case 170:
        if (!readDxfIntInRange(reader, 0, 5, shadePlotMode))
            return false;
        hasDxfShadePlotMode = true;
        break;
    case 281:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            renderMode = static_cast<unsigned int>(value);
        }
        break;
    case 282:
        {
            const int value = reader->getInt32();
            if (value < 0 || value > std::numeric_limits<std::uint8_t>::max())
                return false;
            defaultLightingType = static_cast<std::uint8_t>(value);
        }
        break;
    case 292:
        useDefaultLighting = reader->getBool();
        break;
    case 332:
        backgroundHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 333:
        shadePlotHandle = static_cast<std::uint32_t>(reader->getHandleString());
        hasDxfShadePlotHandle = true;
        break;
    case 345:
        namedUcsHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 346:
        baseUcsHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 348:
        visualStyleHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 361:
        m_sunHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }

    return true;
}

bool DRW_Vport::validatePayloadFields() const {
    const auto finite2D = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y);
    };
    const auto finite3D = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto fitsByte = [](int value) {
        return value >= 0
            && value <= static_cast<int>(std::numeric_limits<std::uint8_t>::max());
    };
    const auto fitsBitShort = [](int value) {
        return value >= 0
            && value <= static_cast<int>(std::numeric_limits<std::uint16_t>::max());
    };
    return finite2D(lowerLeft) && finite2D(UpperRight)
        && finite2D(center) && finite2D(snapBase)
        && finite2D(snapSpacing) && finite2D(gridSpacing)
        && finite3D(viewDir) && finite3D(viewTarget)
        && std::isfinite(height) && std::isfinite(ratio)
        && std::isfinite(lensHeight) && std::isfinite(frontClip)
        && std::isfinite(backClip) && std::isfinite(snapAngle)
        && std::isfinite(twistAngle) && std::isfinite(ucsOrigin.x)
        && std::isfinite(ucsOrigin.y) && std::isfinite(ucsOrigin.z)
        && std::isfinite(ucsXAxis.x) && std::isfinite(ucsXAxis.y)
        && std::isfinite(ucsXAxis.z) && std::isfinite(ucsYAxis.x)
        && std::isfinite(ucsYAxis.y) && std::isfinite(ucsYAxis.z)
        && std::isfinite(ucsElevation)
        && flags >= 0 && (flags & ~0x50) == 0
        && viewMode >= 0 && (viewMode & ~0x1F) == 0
        && fitsBitShort(circleZoom) && (fastZoom == 0 || fastZoom == 1)
        && ucsIcon >= 0 && ucsIcon <= 3
        && (snap == 0 || snap == 1) && (grid == 0 || grid == 1)
        && (snapStyle == 0 || snapStyle == 1)
        && fitsBitShort(snapIsopair) && fitsBitShort(ucsOrthoType)
        && fitsBitShort(gridBehavior) && fitsBitShort(gridMajorLines)
        && fitsByte(renderMode)
        && fitsByte(defaultLightingType)
        && ambientColor <= std::numeric_limits<std::uint16_t>::max()
        && ambientColorRgb >= -1 && ambientColorRgb <= 0xFFFFFF
        && std::isfinite(brightness) && std::isfinite(contrast)
        && reactorHandles.size() <= dwgSafety::MaxReactorCount
        && xDictFlag <= 1;
}

bool DRW_Vport::validateDxf() const {
    return validatePayloadFields()
        && shadePlotMode >= 0 && shadePlotMode <= 5
        && renderMode <= 6u
        && defaultLightingType <= 1u
        && validAmbientColorDxfProjection(m_ambientColorCmc, ambientColor,
                                          ambientColorRgb)
        && ambientColor <= static_cast<std::uint32_t>(
            std::numeric_limits<std::int16_t>::max());
}

bool DRW_Vport::validateDxf(DRW::Version version) const {
    return validateDxf()
        && (version > DRW::AC1018
            || isDefaultAmbientColorProjection(
                m_ambientColorCmc, ambientColor, ambientColorRgb,
                ambientColorName));
}

// VPORT DXF groups 50 and 51 use degrees; their DWG BDs are radians.
// Shared with writer admission so rejected selected records fail atomically.
bool drwHasEncodableDwgVportAngles(const DRW_Vport& vport) noexcept {
    const auto encodable = [](double degrees) noexcept {
        if (!std::isfinite(degrees)) return false;
        const double radians = degrees / ARAD;
        return degrees == 0.0 || (radians != 0.0
            && std::fpclassify(radians) != FP_SUBNORMAL);
    };
    return encodable(vport.snapAngle) && encodable(vport.twistAngle);
}

bool DRW_Vport::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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

    DRW_Vport parsed;
    parsed.reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {//2007+
        sBuf = &sBuff; //separate buffer for strings
    }
    bool ret = parsed.DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing VPort ************************************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuff = *buf;
    dwgBuffer bodyStringBuff = sBuff;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuff : buf;
    dwgBuffer *bodySBuf = version > DRW::AC1018 ? &bodyStringBuff : sBuf;

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuff, parsed.objSize, bodyEnd, stringEnd))
        return fail();

    const auto readText = [version, bodyBuf, bodySBuf,
                           bodyEnd, stringEnd](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodySBuf, version,
                                            bodyEnd, stringEnd, value);
    };
    UTF8STRING parsedName;
    if (!readText(parsedName))
        return fail();

    const auto finite2D = [](const DRW_Coord& value) {
        return std::isfinite(value.x) && std::isfinite(value.y);
    };
    const auto finite3D = [](const DRW_Coord& value) {
        return std::isfinite(value.x) && std::isfinite(value.y)
            && std::isfinite(value.z);
    };
    const auto readBitDouble = [bodyBuf, version, bodyEnd](double& value) {
        return readBitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && std::isfinite(value);
    };
    const auto readRawPoint = [bodyBuf, version, bodyEnd, &finite2D](
                                  DRW_Coord& value) {
        return read2RawDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && finite2D(value);
    };
    const auto readPoint = [bodyBuf, version, bodyEnd, &finite3D](
                               DRW_Coord& value) {
        return read3BitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && finite3D(value);
    };

    int parsedFlags = 0;
    if (!readTableEntryXrefFlagsWithinBody(bodyBuf, version, bodyEnd,
                                           parsedFlags))
        return fail();

    double parsedHeight = 0.0;
    double parsedRatio = 0.0;
    DRW_Coord parsedCenter{0.0, 0.0, 0.0};
    DRW_Coord parsedViewTarget{0.0, 0.0, 0.0};
    DRW_Coord parsedViewDir{0.0, 0.0, 0.0};
    double parsedTwistAngle = 0.0;
    double parsedLensHeight = 0.0;
    double parsedFrontClip = 0.0;
    double parsedBackClip = 0.0;
    if (!readBitDouble(parsedHeight)
        || !readBitDouble(parsedRatio)
        || !readRawPoint(parsedCenter)
        || !readPoint(parsedViewTarget)
        || !readPoint(parsedViewDir)
        || !readBitDouble(parsedTwistAngle)
        || !readBitDouble(parsedLensHeight)
        || !readBitDouble(parsedFrontClip)
        || !readBitDouble(parsedBackClip))
        return fail();

    int parsedViewMode = 0;
    bool parsedBit = false;
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedBit))
        return fail();
    parsedViewMode |= parsedBit ? 1 : 0;
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedBit))
        return fail();
    parsedViewMode |= parsedBit ? 2 : 0;
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedBit))
        return fail();
    parsedViewMode |= parsedBit ? 4 : 0;
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedBit))
        return fail();
    if (!parsedBit)
        parsedViewMode |= 16;

    std::uint8_t parsedRenderMode = 0;
    if (version > DRW::AC1014
        && !readRawCharWithinBody(bodyBuf, version, bodyEnd,
                                  parsedRenderMode))
        return fail();
    // These fields do not exist before R2007. Preserve the public VPORT
    // defaults in those files rather than inventing nondefault settings.
    bool parsedUseDefaultLighting = parsed.useDefaultLighting;
    std::uint8_t parsedDefaultLightingType = parsed.defaultLightingType;
    double parsedBrightness = 0.0;
    double parsedContrast = 0.0;
    std::uint32_t parsedAmbientColor = 250;
    std::int32_t parsedAmbientColorRgb = -1;
    std::uint8_t parsedAmbientColorMethod = 0u;
    std::uint8_t parsedAmbientColorFlags = 0u;
    std::uint16_t parsedAmbientColorRawIndex = 0u;
    UTF8STRING parsedAmbientColorName;
    UTF8STRING parsedAmbientColorBookName;
    bool hasParsedAmbientColorRgb = false;
    if (version > DRW::AC1018) {
        if (!readBitWithinBody(bodyBuf, version, bodyEnd,
                               parsedUseDefaultLighting)
            || !readRawCharWithinBody(bodyBuf, version, bodyEnd,
                                      parsedDefaultLightingType)
            || !readBitDouble(parsedBrightness)
            || !readBitDouble(parsedContrast)
            || !readCmColorWithinBounds(bodyBuf, bodySBuf, version,
                                        bodyEnd, stringEnd,
                                        parsedAmbientColor, &parsedAmbientColorRgb,
                                        &parsedAmbientColorName,
                                        &parsedAmbientColorBookName,
                                        &hasParsedAmbientColorRgb,
                                        &parsedAmbientColorMethod,
                                        &parsedAmbientColorFlags,
                                        &parsedAmbientColorRawIndex))
            return fail();
    }

    DRW_Coord parsedLowerLeft{0.0, 0.0, 0.0};
    DRW_Coord parsedUpperRight{0.0, 0.0, 0.0};
    if (!readRawPoint(parsedLowerLeft)
        || !readRawPoint(parsedUpperRight)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, parsedBit))
        return fail();
    if (parsedBit)
        parsedViewMode |= 8;

    std::int32_t parsedCircleZoom = 0;
    bool parsedFastZoomBit = false;
    bool parsedUcsIconBit = false;
    int parsedUcsIcon = 0;
    bool parsedGridBit = false;
    DRW_Coord parsedGridSpacing{0.0, 0.0, 0.0};
    bool parsedSnapBit = false;
    bool parsedSnapStyleBit = false;
    std::int32_t parsedSnapIsopair = 0;
    double parsedSnapAngle = 0.0;
    DRW_Coord parsedSnapBase{0.0, 0.0, 0.0};
    DRW_Coord parsedSnapSpacing{0.0, 0.0, 0.0};
    if (!readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                parsedCircleZoom)
        || !readBitWithinBody(bodyBuf, version, bodyEnd,
                              parsedFastZoomBit)
        || !readBitWithinBody(bodyBuf, version, bodyEnd,
                              parsedUcsIconBit))
        return fail();
    parsedUcsIcon |= parsedUcsIconBit ? 1 : 0;
    if (!readBitWithinBody(bodyBuf, version, bodyEnd,
                           parsedUcsIconBit))
        return fail();
    parsedUcsIcon |= parsedUcsIconBit ? 2 : 0;
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedGridBit)
        || !readRawPoint(parsedGridSpacing)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, parsedSnapBit)
        || !readBitWithinBody(bodyBuf, version, bodyEnd,
                              parsedSnapStyleBit)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                   parsedSnapIsopair)
        || !readBitDouble(parsedSnapAngle)
        || !readRawPoint(parsedSnapBase)
        || !readRawPoint(parsedSnapSpacing))
        return fail();

    bool parsedUcsPerVP = false;
    DRW_Coord parsedUcsOrigin{0.0, 0.0, 0.0};
    DRW_Coord parsedUcsXAxis{1.0, 0.0, 0.0};
    DRW_Coord parsedUcsYAxis{0.0, 1.0, 0.0};
    double parsedUcsElevation = 0.0;
    int parsedUcsOrthoType = 0;
    int parsedGridBehavior = 7;
    int parsedGridMajorLines = 5;
    if (version > DRW::AC1014) {
        bool ignoredUcsAtOrigin = false;
        if (!readBitWithinBody(bodyBuf, version, bodyEnd,
                               ignoredUcsAtOrigin)
            || !readBitWithinBody(bodyBuf, version, bodyEnd,
                                  parsedUcsPerVP)
            || !readPoint(parsedUcsOrigin)
            || !readPoint(parsedUcsXAxis)
            || !readPoint(parsedUcsYAxis)
            || !readBitDouble(parsedUcsElevation)
            || !readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                       parsedUcsOrthoType))
            return fail();
        if (version > DRW::AC1018) {
            std::int32_t parsedGridBehaviorValue = 0;
            std::int32_t parsedGridMajorLinesValue = 0;
            if (!readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                        parsedGridBehaviorValue)
                || !readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                            parsedGridMajorLinesValue))
                return fail();
            parsedGridBehavior = parsedGridBehaviorValue;
            parsedGridMajorLines = parsedGridMajorLinesValue;
        }
    }

    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!bodyBuf->isGood() || !bodySBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd))
        return fail();

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = version > DRW::AC1018 ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*hBuf, version, parsed.objSize, bs,
                                  handleEndBit))
        return fail();
    seekObjectHandleStream(version, hBuf, parsed.objSize);
    if (!hBuf->isGood())
        return fail();

    std::vector<DRW_DwgSubrecordRange> parsedHandleFieldSpans;
    const auto readVportHandle = [version, baseHandle = parsed.handle,
                                  hBuf, handleEndBit,
                                  &parsedHandleFieldSpans](
        const char *name, bool offset, std::uint8_t expectedRole,
        dwgHandle& value) {
        std::uint64_t startBit = 0u;
        if (!objectCurrentBit(*hBuf, startBit))
            return false;
        dwgHandle field;
        if (!readBoundedObjectHandle(*hBuf, baseHandle, offset, field,
                                     handleEndBit))
            return false;
        std::uint64_t endBit = 0u;
        if (!objectCurrentBit(*hBuf, endBit) || endBit < startBit)
            return false;
        const bool canonicalNull = field.ref == 0u
            && field.rawCode == DRW::DwgNullReference;
        // ODA v5.4.1 §2.13 says relative offset-handle encodings are always
        // soft pointers. Only the VPORT control field is read with offset=true.
        const bool relativeSoftPointer = offset
            && expectedRole == DRW::DwgSoftPointer
            && (field.rawCode == 0x06u || field.rawCode == 0x08u
                || field.rawCode == 0x0Au || field.rawCode == 0x0Cu);
        if (field.rawCode != expectedRole && !relativeSoftPointer
            && !canonicalNull) {
            DRW_DBG("VPORT handle role mismatch for ");
            DRW_DBG(name); DRW_DBG(": raw code ");
            DRW_DBG(static_cast<unsigned int>(field.rawCode));
            DRW_DBG(" target "); DRW_DBG(field.ref); DRW_DBG("\n");
            return false;
        }
        DRW_DwgSubrecordRange span;
        span.m_name = name;
        span.m_startBit = startBit;
        span.m_bitSize = endBit - startBit;
        span.m_version = version;
        span.m_rawHandleCode = field.rawCode;
        span.m_parseComplete = true;
        parsedHandleFieldSpans.push_back(std::move(span));
        value = field;
        return true;
    };
    dwgHandle parsedControlHandle;
    std::vector<std::uint32_t> parsedReactors;
    dwgHandle parsedXDictHandle;
    if (!readVportHandle("control", true, DRW::DwgSoftPointer,
                         parsedControlHandle))
        return fail();
    if (!dwgSafety::validReactorCount(parsed.numReactors)
        || !DRW::reserve(parsedReactors, parsed.numReactors))
        return fail();
    for (std::int32_t index = 0; index < parsed.numReactors; ++index) {
        const std::string name = "reactor[" + std::to_string(index) + "]";
        dwgHandle reactor;
        if (!readVportHandle(name.c_str(), false, DRW::DwgSoftPointer,
                             reactor))
            return fail();
        parsedReactors.push_back(reactor.ref);
    }
    if (parsed.xDictFlag != 1
        && !readVportHandle("xdict", false, DRW::DwgHardOwnership,
                            parsedXDictHandle))
        return fail();

    dwgHandle parsedXrefBlockHandle;
    if (!readVportHandle("xrefBlock", false, DRW::DwgHardPointer,
                         parsedXrefBlockHandle))
        return fail();
    dwgHandle parsedBackgroundHandle;
    dwgHandle parsedVisualStyleHandle;
    dwgHandle parsedSunHandle;
    if (version > DRW::AC1018) {
        if (!readVportHandle("background", false, DRW::DwgSoftPointer,
                             parsedBackgroundHandle)
            || !readVportHandle("visualStyle", false,
                                DRW::DwgHardPointer,
                                parsedVisualStyleHandle)
            || !readVportHandle("sun", false, DRW::DwgHardOwnership,
                                parsedSunHandle))
            return fail();
    }
    dwgHandle parsedNamedUcsHandle;
    dwgHandle parsedBaseUcsHandle;
    if (version > DRW::AC1014) {
        if (!readVportHandle("namedUcs", false, DRW::DwgHardPointer,
                             parsedNamedUcsHandle)
            || !readVportHandle("baseUcs", false, DRW::DwgHardPointer,
                                parsedBaseUcsHandle))
            return fail();
    }

    if (!buf->isGood() || !bodySBuf->isGood() || !hBuf->isGood())
        return fail();

    const double parsedAspectRatio =
        decodeVportAspectRatio(version, parsedHeight, parsedRatio);
    if (!std::isfinite(parsedAspectRatio))
        return fail();
    parsedSnapAngle *= ARAD;
    parsedTwistAngle *= ARAD;
    if (!std::isfinite(parsedSnapAngle) || !std::isfinite(parsedTwistAngle))
        return fail();

    parsed.name = std::move(parsedName);
    parsed.flags = parsedFlags;
    parsed.height = parsedHeight;
    parsed.ratio = parsedAspectRatio;
    parsed.center = parsedCenter;
    parsed.viewTarget = parsedViewTarget;
    parsed.viewDir = parsedViewDir;
    parsed.twistAngle = parsedTwistAngle;
    parsed.lensHeight = parsedLensHeight;
    parsed.frontClip = parsedFrontClip;
    parsed.backClip = parsedBackClip;
    parsed.viewMode = parsedViewMode;
    parsed.renderMode = parsedRenderMode;
    parsed.useDefaultLighting = parsedUseDefaultLighting;
    parsed.defaultLightingType = parsedDefaultLightingType;
    parsed.brightness = parsedBrightness;
    parsed.contrast = parsedContrast;
    parsed.ambientColor = parsedAmbientColor;
    parsed.ambientColorRgb = hasParsedAmbientColorRgb
        ? parsedAmbientColorRgb : -1;
    parsed.ambientColorName = colorBookEntryName(
        parsedAmbientColorBookName, parsedAmbientColorName,
        (parsedAmbientColorFlags & 0x02u) != 0u);
    if (version > DRW::AC1018) {
        parsed.m_ambientColorCmc.present = true;
        parsed.m_ambientColorCmc.method = parsedAmbientColorMethod;
        parsed.m_ambientColorCmc.flags = parsedAmbientColorFlags;
        parsed.m_ambientColorCmc.rawIndex = parsedAmbientColorRawIndex;
        parsed.m_ambientColorCmc.colorName =
            std::move(parsedAmbientColorName);
        parsed.m_ambientColorCmc.bookName =
            std::move(parsedAmbientColorBookName);
    }
    parsed.lowerLeft = parsedLowerLeft;
    parsed.UpperRight = parsedUpperRight;
    parsed.circleZoom = parsedCircleZoom;
    parsed.fastZoom = parsedFastZoomBit;
    parsed.ucsIcon = parsedUcsIcon;
    parsed.grid = parsedGridBit;
    parsed.gridSpacing = parsedGridSpacing;
    parsed.snap = parsedSnapBit;
    parsed.snapStyle = parsedSnapStyleBit;
    parsed.snapIsopair = parsedSnapIsopair;
    parsed.snapAngle = parsedSnapAngle;
    parsed.snapBase = parsedSnapBase;
    parsed.snapSpacing = parsedSnapSpacing;
    parsed.ucsPerVP = parsedUcsPerVP;
    parsed.ucsOrigin = parsedUcsOrigin;
    parsed.ucsXAxis = parsedUcsXAxis;
    parsed.ucsYAxis = parsedUcsYAxis;
    parsed.ucsElevation = parsedUcsElevation;
    parsed.ucsOrthoType = parsedUcsOrthoType;
    parsed.gridBehavior = parsedGridBehavior;
    parsed.gridMajorLines = parsedGridMajorLines;
    parsed.parentHandle = parsedControlHandle.ref;
    parsed.reactorHandles = std::move(parsedReactors);
    parsed.xDictHandle = parsedXDictHandle.ref;
    parsed.xrefBlockHandle = parsedXrefBlockHandle;
    parsed.backgroundHandle = parsedBackgroundHandle.ref;
    parsed.visualStyleHandle = parsedVisualStyleHandle.ref;
    parsed.m_sunHandle = parsedSunHandle.ref;
    parsed.namedUcsHandle = parsedNamedUcsHandle.ref;
    parsed.baseUcsHandle = parsedBaseUcsHandle.ref;
    parsed.m_dwgHandleFieldSpans = std::move(parsedHandleFieldSpans);
    *this = std::move(parsed);
    return true;
    } catch (...) {
        return fail();
    }
}
