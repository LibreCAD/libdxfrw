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

using drw_detail::appendRawBits;
using drw_detail::captureRawBits;
using drw_detail::colorBookEntryName;
using drw_detail::countFitsObjectBody;
using drw_detail::currentObjectDwgBit;
using drw_detail::dictionaryBitRangeAvailable;
using drw_detail::hasOpaqueVxBodyTail;
using drw_detail::isDefaultAmbientColorProjection;
using drw_detail::kMaxAssocItems;
using drw_detail::kMaxCadValueBytes;
using drw_detail::makeRefW;
using drw_detail::mapDwgLtypeShapeFlagsToDxf;
using drw_detail::minimumHandleCountBudgetWithin;
using drw_detail::objectBodyFitsSize;
using drw_detail::prepareDwgCmcColor;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readBoundedObjectHandle;
using drw_detail::readBoundedObjectHandleList;
using drw_detail::readTableEntryXrefFlagsWithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;
using drw_detail::splitColorBookEntryName;
using drw_detail::validUnsignedBitShort;
using drw_detail::vxObjectBodyDataEnd;

namespace {

constexpr double kDimstyleDegreesToRadians =
    0.017453292519943295769236907684886;

double encodeVportAspectRatio(DRW::Version version, double height,
                              double ratio) {
    if (version <= DRW::AC1009 || height == 0.0)
        return ratio;
    return ratio * height;
}

dwgHandle makeNullHandleW() { dwgHandle h; h.code = 0; h.size = 0; h.ref = 0; return h; }

bool readBitLongLongWithinBody(dwgBuffer *buf, DRW::Version version,
                               std::uint32_t objSize,
                               std::uint64_t& value) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 3))
        return false;

    dwgBuffer probe = buf->forkIndependent();
    const std::uint8_t byteCount = probe.get3Bits();
    std::uint64_t payloadBits = 0;
    if (!dwgSafety::multiply(byteCount, 8, payloadBits)
        || !probe.isGood()
        || !dictionaryBitRangeAvailable(&probe, version, objSize,
                                        payloadBits))
        return false;

    std::uint64_t parsedValue = 0;
    for (std::uint8_t i = 0; i < byteCount; ++i)
        parsedValue |= static_cast<std::uint64_t>(probe.getRawChar8())
            << (i * 8u);
    if (!probe.isGood())
        return false;
    value = parsedValue;
    *buf = probe;
    return true;
}

} // namespace

namespace {
    constexpr std::uint32_t kLtypeControl   = 0x05;
    constexpr std::uint32_t kLayerControl   = 0x02;
    constexpr std::uint32_t kStyleControl   = 0x03;
    constexpr std::uint32_t kUcsControl     = 0x07;
    constexpr std::uint32_t kViewControl    = 0x06;
    constexpr std::uint32_t kVportControl = DRW_Vport::kDwgControlHandle;
    constexpr std::uint32_t kAppIdControl   = 0x09;
    constexpr std::uint32_t kDimstyleControl = 0x0A;

    bool isNonZeroCoord(const DRW_Coord& coord) {
        return coord.x != 0.0 || coord.y != 0.0 || coord.z != 0.0;
    }

    // R2007+ replaces the legacy referenced/xref-index/dependent bit tuple
    // with one resolved-state BS. Emitting the old tuple shifts every
    // following table-record field for independent readers.
    void putTableEntryXrefFlags(DRW::Version version, dwgBufferW& buf,
                                int flags) {
        if (version > DRW::AC1018) {
            buf.putBitShort((flags & 0x10) != 0 ? 0x100 : 0);
            return;
        }
        buf.putBit(static_cast<std::uint8_t>((flags >> 6) & 1));
        buf.putBitShort(0);
        buf.putBit(static_cast<std::uint8_t>((flags >> 4) & 1));
    }

}

bool DRW_LType::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           dwgBufferW *strBuf, dwgBufferW *hdlBuf) const {
    return encodeDwgForWriter(version, buf, strBuf, hdlBuf, false);
}

bool DRW_LType::encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                   dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                                   bool typedLegacyNulls) const {
    if (buf == nullptr)
        return false;
    try {
        DRW_LType resolved = *this;
        if (!resolved.update() || !resolved.validatePayloadFields())
            return false;
        return resolved.encodeDwgResolved(version, buf, strBuf, hdlBuf,
                                          typedLegacyNulls);
    } catch (...) {
        return false;
    }
}

bool DRW_LType::encodeDwgResolved(DRW::Version version, dwgBufferW *buf,
                                  dwgBufferW *strBuf,
                                  dwgBufferW *hdlBuf) const {
    return encodeDwgResolved(version, buf, strBuf, hdlBuf, false);
}

bool DRW_LType::encodeDwgResolved(DRW::Version version, dwgBufferW *buf,
                                  dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                                  bool typedLegacyNulls) const {
    if (buf == nullptr || !validatePayloadFields())
        return false;
    try {
        dwgBufferW *const callerBody = buf;
        dwgBufferW *const callerStringDest =
            (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
        dwgBufferW *const callerHandleDest =
            (hdlBuf != nullptr && version > DRW::AC1014) ? hdlBuf : callerBody;
        const bool separateStrings = callerStringDest != callerBody;
        const bool separateHandles = callerHandleDest != callerBody &&
                                     callerHandleDest != callerStringDest;
        dwgBufferW stagedBody;
        dwgBufferW stagedStrings;
        dwgBufferW stagedHandles;
        stagedBody = *callerBody;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;

        buf = &stagedBody;
        strBuf = separateStrings ? &stagedStrings : buf;
        hdlBuf = separateHandles ? &stagedHandles
                 : callerHandleDest == callerStringDest && separateStrings
                     ? &stagedStrings
                     : buf;
        dwgBufferW *sb = (strBuf && version > DRW::AC1018) ? strBuf : buf;
        dwgBufferW *hb = (hdlBuf && version > DRW::AC1014) ? hdlBuf : buf;

        const bool useSegments = !segments.empty();
        std::vector<std::uint8_t> stringArea;
        bool haveStrArea = false;
        for (const auto &segment : segments)
        haveStrArea |= (segment.shapeFlags & 0x02) != 0;
        const bool unicodeStringArea = version >= DRW::AC1021;
        const std::size_t stringAreaSize = unicodeStringArea ? 512u : 256u;
        if (version < DRW::AC1021 || haveStrArea) {
            stringArea.assign(stringAreaSize, 0);
        }
        // ODA 20.4.58 fixes this area at 256/512 bytes. Plan every text offset
        // before touching any output stream: offset zero is valid content, not
        // a fallback when a later string does not fit. Empty strings also
        // occupy a terminator so they cannot alias an earlier non-empty string.
        std::vector<std::uint16_t> shapeCodes;
        shapeCodes.reserve(static_cast<std::size_t>(size));
        std::size_t textOffset = version <= DRW::AC1014 ? 1u : 0u;
        const DRW_LTypeSegment simpleSegment;
        for (int i = 0; i < size; ++i) {
            const DRW_LTypeSegment &segment =
                useSegments ? segments[static_cast<std::size_t>(i)]
                            : simpleSegment;
            std::uint16_t shapeCode =
                static_cast<std::uint16_t>(segment.complexShapeCode);
            if ((segment.shapeFlags & 0x02) != 0) {
                const std::size_t terminatorSize = unicodeStringArea ? 2u : 1u;
                if (textOffset > stringArea.size() ||
                    terminatorSize > stringArea.size() - textOffset)
                    return false;
                const std::size_t remaining =
                    stringArea.size() - textOffset - terminatorSize;
                // A valid UTF-8 scalar consumes at most four input bytes and at
                // least one target byte. This conservative bound limits
                // temporary conversion storage; the actual budget below is
                // encoded bytes.
                if (segment.text.size() > remaining * 4u)
                    return false;
                const std::string encoded =
                    sb->encodeTextAreaString(segment.text, unicodeStringArea);
                if (encoded.size() > remaining ||
                    encoded.size() % terminatorSize != 0)
                    return false;
                // A NUL inside the encoded payload cannot be distinguished from
                // its terminator. Reject it rather than silently truncating
                // text.
                for (std::size_t pos = 0; pos < encoded.size();
                     pos += terminatorSize) {
                    if (encoded[pos] == '\0' &&
                        (!unicodeStringArea || encoded[pos + 1u] == '\0'))
                        return false;
                }
                shapeCode = static_cast<std::uint16_t>(textOffset);
                std::copy(
                    encoded.begin(), encoded.end(),
                    stringArea.begin() +
                        static_cast<std::vector<std::uint8_t>::difference_type>(
                            textOffset));
                textOffset += encoded.size() + terminatorSize;
            }
            shapeCodes.push_back(shapeCode);
        }

        sb->putVariableText(version, name);
        putTableEntryXrefFlags(version, *buf, flags);
        sb->putVariableText(version, desc);
        buf->putBitDouble(length);
        buf->putRawChar8(static_cast<std::uint8_t>(alignment));
        buf->putRawChar8(static_cast<std::uint8_t>(size));
        for (int i = 0; i < size; ++i) {
            const DRW_LTypeSegment &segment =
                useSegments ? segments[static_cast<std::size_t>(i)]
                            : simpleSegment;
            buf->putBitDouble(useSegments ? segment.length
                                          : path[static_cast<std::size_t>(i)]);
            buf->putBitShort(shapeCodes[static_cast<std::size_t>(i)]);
            buf->putRawDouble(segment.xOffset);
            buf->putRawDouble(segment.yOffset);
            buf->putBitDouble(segment.scale);
            buf->putBitDouble(segment.rotation);
            buf->putBitShort(static_cast<std::uint16_t>(
                mapDwgLtypeShapeFlagsToDxf(segment.shapeFlags)));
        }

        if (!stringArea.empty())
            buf->putBytes(stringArea.data(), stringArea.size());

        // ODA 20.4.58: control, reactors, xdictionary, external-reference
        // block, then one hard-pointer shapefile handle per dash.
        putCommonObjectHandlePrefix(
            hb, kLtypeControl, static_cast<std::int32_t>(reactorHandles.size()),
            xDictFlag, &reactorHandles, xDictHandle, DRW::DwgSoftPointer, false,
            version == DRW::AC1015 && typedLegacyNulls);
        dwgHandle xref = makeRefW(xrefBlockHandle.ref, DRW::DwgHardPointer);
        // Preserve an explicitly typed null; legacy untyped nulls stay
        // unchanged.
        if (xrefBlockHandle.ref == 0u &&
            ((version >= DRW::AC1018 &&
              xrefBlockHandle.code == DRW::DwgHardPointer) ||
             (version == DRW::AC1015 && typedLegacyNulls)))
            xref.code = DRW::DwgHardPointer;
        hb->putHandle(xref);
        for (int i = 0; i < size; ++i) {
            const std::size_t index = static_cast<std::size_t>(i);
            std::uint32_t ref = 0;
            if (useSegments)
                ref = segments[index].styleHandle.ref;
            if (ref == 0 && !shapeHandles.empty())
                ref = shapeHandles[index];
            hb->putHandle(makeRefW(ref, DRW::DwgHardPointer));
        }
        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;
        callerBody->swap(stagedBody);
        if (separateStrings)
            callerStringDest->swap(stagedStrings);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_LType::validatePayloadFields() const {
    return size >= 0
        && size <= std::numeric_limits<std::uint8_t>::max()
        && path.size() == static_cast<std::size_t>(size)
        && (segments.empty()
            || segments.size() == static_cast<std::size_t>(size))
        && (shapeHandles.empty()
            || shapeHandles.size() == static_cast<std::size_t>(size))
        && alignment >= 0 && alignment <= std::numeric_limits<std::uint8_t>::max()
        && std::isfinite(length)
        && std::all_of(path.cbegin(), path.cend(),
                       [](double value) { return std::isfinite(value); })
        && std::all_of(segments.cbegin(), segments.cend(),
                       [](const DRW_LTypeSegment& segment) {
                           return std::isfinite(segment.length)
                               && std::isfinite(segment.xOffset)
                               && std::isfinite(segment.yOffset)
                               && std::isfinite(segment.scale)
                               && std::isfinite(segment.rotation)
                               && segment.complexShapeCode >= 0
                               && segment.complexShapeCode <= 0xFFFF
                               && segment.shapeFlags >= 0
                               && segment.shapeFlags <= 0x0F;
                       })
        && flags >= 0 && (flags & ~0x70) == 0
        && dwgSafety::validReactorCount(numReactors)
        && reactorHandles.size() <= dwgSafety::MaxReactorCount
        && xDictFlag <= 1;
}

bool DRW_LType::validateDxf() const {
    return size >= 0
        && size <= std::numeric_limits<std::int16_t>::max()
        && path.size() == static_cast<std::size_t>(size)
        && (declaredSize < 0 || declaredSize == size)
        && (segments.empty()
            || segments.size() == static_cast<std::size_t>(size))
        && alignment == 'A'
        && std::isfinite(length)
        && std::all_of(path.cbegin(), path.cend(),
                       [](double value) { return std::isfinite(value); })
        && std::all_of(segments.cbegin(), segments.cend(),
                       [](const DRW_LTypeSegment& segment) {
                           return std::isfinite(segment.length)
                               && std::isfinite(segment.xOffset)
                               && std::isfinite(segment.yOffset)
                               && std::isfinite(segment.scale)
                               && std::isfinite(segment.rotation)
                               && segment.complexShapeCode >= 0
                               && segment.complexShapeCode
                                      <= std::numeric_limits<std::int16_t>::max()
                               && segment.shapeFlags >= 0
                               && segment.shapeFlags <= 0x0F;
                       })
        && flags >= 0 && (flags & ~0x70) == 0
        && ((flags & 0x20) == 0 || (flags & 0x10) != 0)
        && dwgSafety::validReactorCount(numReactors)
        && reactorHandles.size() <= dwgSafety::MaxReactorCount
        && xDictFlag <= 1;
}

bool DRW_Layer::validatePayloadFields() const {
    const std::int64_t colorValue = static_cast<std::int64_t>(color);
    const std::int64_t colorIndex = colorValue < 0 ? -colorValue : colorValue;
    return colorIndex >= 0
        && colorIndex <= static_cast<std::int64_t>(DRW::ColorByLayer)
        && (color24 == -1 || (color24 >= 0 && color24 <= 0xFFFFFF))
        && static_cast<int>(lWeight) >= 0
        && static_cast<int>(lWeight) <= DRW_LW_Conv::widthDefault
        && flags >= 0 && (flags & ~0x5F) == 0
        && dwgSafety::validReactorCount(numReactors)
        && reactorHandles.size() <= dwgSafety::MaxReactorCount
        && xDictFlag <= 1;
}

bool DRW_Layer::getDxfMaterialHandle(std::uint32_t &handle,
                                     bool &present) const noexcept {
    handle = 0u;
    present = !handleMaterialS.empty() || materialHandle.ref != 0u
        || materialHandle.ref64 != 0u;
    if (materialHandle.ref64 != 0u
        && materialHandle.ref64 != materialHandle.ref)
        return false;
    if (handleMaterialS.empty()) {
        handle = materialHandle.ref;
        return true;
    }
    if (handleMaterialS.size() > 16u)
        return false;
    for (const unsigned char c : handleMaterialS) {
        const unsigned digit = c >= '0' && c <= '9' ? c - '0'
            : c >= 'A' && c <= 'F' ? c - 'A' + 10u
            : c >= 'a' && c <= 'f' ? c - 'a' + 10u : 16u;
        if (digit > 15u || handle > (UINT32_MAX - digit) / 16u)
            return false;
        handle = handle * 16u + digit;
    }
    return materialHandle.ref == 0u || materialHandle.ref == handle;
}

bool DRW_Layer::getDxfPlotStyleHandle(std::uint32_t &handle,
                                      bool &present) const noexcept {
    handle = 0u;
    present = !handlePlotS.empty() || plotStyleHandle.ref != 0u
        || plotStyleHandle.ref64 != 0u;
    if (plotStyleHandle.ref64 != 0u
        && plotStyleHandle.ref64 != plotStyleHandle.ref)
        return false;
    if (handlePlotS.empty()) {
        handle = plotStyleHandle.ref;
        return true;
    }
    if (handlePlotS.size() > 16u)
        return false;
    for (const unsigned char c : handlePlotS) {
        const unsigned digit = c >= '0' && c <= '9' ? c - '0'
            : c >= 'A' && c <= 'F' ? c - 'A' + 10u
            : c >= 'a' && c <= 'f' ? c - 'a' + 10u : 16u;
        if (digit > 15u || handle > (UINT32_MAX - digit) / 16u)
            return false;
        handle = handle * 16u + digit;
    }
    return plotStyleHandle.ref == 0u || plotStyleHandle.ref == handle;
}

bool DRW_Layer::validateDxf() const {
    const std::int64_t colorValue = static_cast<std::int64_t>(color);
    const std::int64_t colorIndex = colorValue < 0
        ? -colorValue : colorValue;
    const bool indexedColor = colorIndex >= 1 && colorIndex <= 255;
    const bool trueColorOnly =
        colorIndex == static_cast<std::int64_t>(DRW::ColorByLayer)
        && color24 >= 0;
    const int lineWeight = static_cast<int>(lWeight);
    const bool validLayerLineWeight =
        (lineWeight >= static_cast<int>(DRW_LW_Conv::width00)
         && lineWeight <= static_cast<int>(DRW_LW_Conv::width23))
        || lineWeight == static_cast<int>(DRW_LW_Conv::widthDefault);
    return !hasInvalidDxfLineweight
        && validatePayloadFields()
        && (indexedColor || trueColorOnly)
        && flags <= std::numeric_limits<std::int16_t>::max()
        && validLayerLineWeight;
}

bool DRW_Layer::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           dwgBufferW *strBuf, dwgBufferW *hdlBuf) const {
    return encodeDwgForWriter(version, buf, strBuf, hdlBuf, false);
}

bool DRW_Layer::encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                   dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                                   bool typedWriterNulls) const {
    if (buf == nullptr || hasInvalidDxfLineweight || !validatePayloadFields())
        return false;
    if (version > DRW::AC1018 && (strBuf == nullptr || strBuf == buf))
        return false;
    const std::int64_t colorValue = static_cast<std::int64_t>(color);
    const bool layerOff = colorValue < 0;
    const std::int64_t colorIndexValue = layerOff ? -colorValue : colorValue;
    if (colorIndexValue < 0 ||
        colorIndexValue > static_cast<std::int64_t>(DRW::ColorByLayer))
        return false;
    const std::uint16_t colorIndex =
        static_cast<std::uint16_t>(colorIndexValue);
    const std::uint8_t canonicalMethod = color24 >= 0 ? dwgColor::RGB
                                         : colorIndex == 256u
                                             ? dwgColor::BYLAYER
                                         : colorIndex == 0u ? dwgColor::BYBLOCK
                                                            : dwgColor::ACIS;
    if (m_colorDwgMethod != 0 && m_colorDwgMethod != canonicalMethod)
        return false;
    if (m_hasDwgColorCmcMetadata &&
        (m_colorDwgMethod != canonicalMethod || m_colorDwgRawIndex != 0u ||
         (m_colorDwgFlags & ~0x03u) != 0u ||
         ((m_colorDwgFlags & 0x01u) == 0u && !m_colorDwgName.empty()) ||
         ((m_colorDwgFlags & 0x02u) == 0u && !m_colorDwgBookName.empty())))
        return false;
    if (version < DRW::AC1018 && (color24 >= 0 || !colorName.empty()))
        return false;
    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
    dwgBufferW *const callerHandleDest =
        (hdlBuf != nullptr && version > DRW::AC1014) ? hdlBuf : callerBody;
    const bool separateStrings = callerStringDest != callerBody;
    const bool separateHandles =
        callerHandleDest != callerBody && callerHandleDest != callerStringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *callerBody;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;

        buf = &stagedBody;
        strBuf = separateStrings ? &stagedStrings : buf;
        hdlBuf = separateHandles ? &stagedHandles
                 : callerHandleDest == callerStringDest && separateStrings
                     ? &stagedStrings
                     : buf;
        dwgBufferW *sb = (strBuf && version > DRW::AC1018) ? strBuf : buf;
        dwgBufferW *hb = (hdlBuf && version > DRW::AC1014) ? hdlBuf : buf;

        sb->putVariableText(version, name);
        putTableEntryXrefFlags(version, *buf, flags);

        if (version < DRW::AC1015) {
            buf->putBit(static_cast<std::uint8_t>(flags & 1)); // frozen
            buf->putBit(layerOff ? 1 : 0);                     // off
            buf->putBit(
                static_cast<std::uint8_t>((flags >> 1) & 1)); // frozen in new
            buf->putBit(static_cast<std::uint8_t>((flags >> 3) & 1)); // locked
        }
        if (version > DRW::AC1014) {
            int lwIdx = DRW_LW_Conv::lineWidth2dwgInt(lWeight);
            std::int16_t f = static_cast<std::int16_t>(
                (flags & 0x01) | (layerOff ? 0x02 : 0) | ((flags & 0x02) << 1) |
                ((flags & 0x04) << 1) | (plotF ? 0x10 : 0) |
                ((lwIdx & 0x1F) << 5));
            buf->putSBitShort(f);
        }
        if (version >= DRW::AC1018) {
            UTF8STRING bookName, entryName;
            std::uint8_t flags = 0u;
            const bool preserveParsedNames =
                m_hasDwgColorCmcMetadata &&
                colorName ==
                    colorBookEntryName(m_colorDwgBookName, m_colorDwgName,
                                       (m_colorDwgFlags & 0x02u) != 0u);
            if (preserveParsedNames) {
                bookName = m_colorDwgBookName;
                entryName = m_colorDwgName;
                flags = m_colorDwgFlags;
            } else {
                const bool hasBookName =
                    splitColorBookEntryName(colorName, bookName, entryName);
                flags = static_cast<std::uint8_t>(
                    (entryName.empty() ? 0u : 1u) | (hasBookName ? 2u : 0u));
            }
            const std::uint8_t method =
                m_colorDwgMethod != 0 ? m_colorDwgMethod : canonicalMethod;
            buf->putCmColorWithFlags(version, method, colorIndex, color24,
                                     entryName, bookName, flags, sb);
        } else {
            buf->putCmColor(version, colorIndex);
        }

        // ODA 20.4.54: common layer handles followed by versioned references.
        putCommonObjectHandlePrefix(
            hb, kLayerControl, static_cast<std::int32_t>(reactorHandles.size()),
            xDictFlag, &reactorHandles, xDictHandle, DRW::DwgSoftPointer, false,
            version == DRW::AC1015 && typedWriterNulls);
        dwgHandle xref = makeRefW(xrefBlockHandle.ref, DRW::DwgHardPointer);
        if (version == DRW::AC1015 && typedWriterNulls && xref.ref == 0u)
            xref.code = DRW::DwgHardPointer;
        // Preserve an explicitly typed null; legacy untyped nulls stay
        // unchanged.
        if (version >= DRW::AC1018 && xrefBlockHandle.ref == 0u &&
            xrefBlockHandle.code == DRW::DwgHardPointer)
            xref.code = DRW::DwgHardPointer;
        hb->putHandle(xref);
        // Synthesized layer 0 in AC1018–AC1024 and AC1032 uses role-5
        // nulls for absent PLOTSTYLE and MATERIAL pointers.
        const bool typedLayerPointers = typedWriterNulls
            && (version == DRW::AC1018 || version == DRW::AC1021
                || version == DRW::AC1024 || version == DRW::AC1032);
        if (version > DRW::AC1014) {
            auto plotStyle = makeRefW(plotStyleHandle.ref, DRW::DwgHardPointer);
            if (typedLayerPointers)
                plotStyle.code = DRW::DwgHardPointer;
            hb->putHandle(plotStyle);
        }
        if (version > DRW::AC1018) {
            auto material = makeRefW(materialHandle.ref, DRW::DwgHardPointer);
            if (typedLayerPointers)
                material.code = DRW::DwgHardPointer;
            hb->putHandle(material);
        }
        hb->putHandle(makeRefW(lTypeH.ref, DRW::DwgHardPointer));
        if (version >= DRW::AC1027) {
            auto unknown = makeRefW(unknownHandle.ref, DRW::DwgHardPointer);
            // Preserve an explicitly typed null from a parsed or authored
            // trailing hard pointer, as for the xref field above.
            if (unknown.ref == 0u
                && (((version == DRW::AC1027 || version == DRW::AC1032) && typedWriterNulls)
                    || (unknownHandle.ref64 == 0u
                        && unknownHandle.code == DRW::DwgHardPointer)))
                unknown.code = DRW::DwgHardPointer;
            hb->putHandle(unknown);
        }
        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;
        callerBody->swap(stagedBody);
        if (separateStrings)
            callerStringDest->swap(stagedStrings);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_Textstyle::encodeDwg(DRW::Version version, dwgBufferW *buf,
                              dwgBufferW *strBuf, dwgBufferW *hdlBuf) const {
    return encodeDwgForWriter(version, buf, strBuf, hdlBuf, false);
}

bool DRW_Textstyle::encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                       dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                                       bool typedLegacyNulls) const {
    if (buf == nullptr || !validatePayloadFields())
        return false;
    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
    dwgBufferW *const callerHandleDest =
        (hdlBuf != nullptr && version > DRW::AC1014) ? hdlBuf : callerBody;
    const bool separateStrings = callerStringDest != callerBody;
    const bool separateHandles =
        callerHandleDest != callerBody && callerHandleDest != callerStringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *callerBody;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;

        buf = &stagedBody;
        strBuf = separateStrings ? &stagedStrings : buf;
        hdlBuf = separateHandles ? &stagedHandles
            : callerHandleDest == callerStringDest && separateStrings
                ? &stagedStrings : buf;
        dwgBufferW *sb = (strBuf && version > DRW::AC1018) ? strBuf : buf;
        dwgBufferW *hb = (hdlBuf && version > DRW::AC1014) ? hdlBuf : buf;
        const auto reactorCount =
            static_cast<std::int32_t>(reactorHandles.size());

        sb->putVariableText(version, name);
        putTableEntryXrefFlags(version, *buf, flags);
        if (version > DRW::AC1018) {
            buf->putBit(static_cast<std::uint8_t>(flags & 1));
            buf->putBit(static_cast<std::uint8_t>((flags >> 2) & 1));
        } else {
            buf->putBit(static_cast<std::uint8_t>((flags >> 2) & 1));
            buf->putBit(static_cast<std::uint8_t>(flags & 1));
        }
        buf->putBitDouble(height);
        buf->putBitDouble(width);
        buf->putBitDouble(oblique / ARAD);
        buf->putRawChar8(static_cast<std::uint8_t>(genFlag));
        buf->putBitDouble(lastHeight);
        sb->putVariableText(version, font);
        sb->putVariableText(version, bigFont);

        putCommonObjectHandlePrefix(
            hb, kStyleControl, reactorCount, xDictFlag, &reactorHandles,
            xDictHandle, DRW::DwgSoftPointer, false,
            version == DRW::AC1015 && typedLegacyNulls);
        dwgHandle xref = makeRefW(xrefBlockHandle.ref, DRW::DwgHardPointer);
        if (version == DRW::AC1015 && typedLegacyNulls && xref.ref == 0u)
            xref.code = DRW::DwgHardPointer;
        // Preserve an explicitly supplied typed null. ODA §20.4.56 defines
        // this field as a hard pointer; legacy untyped nulls stay unchanged.
        if (version >= DRW::AC1018 && xrefBlockHandle.ref == 0u
            && xrefBlockHandle.code == DRW::DwgHardPointer)
            xref.code = DRW::DwgHardPointer;
        hb->putHandle(xref);

        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;
        callerBody->swap(stagedBody);
        if (separateStrings)
            callerStringDest->swap(stagedStrings);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_Dimstyle::encodeDwg(DRW::Version version, dwgBufferW *buf,
                              dwgBufferW *strBuf, dwgBufferW *hdlBuf) const {
    return encodeDwgForWriter(version, buf, strBuf, hdlBuf, false);
}

bool DRW_Dimstyle::encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                       dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                                       bool typedNullReferences) const {
    try {
    if (buf == nullptr || version < DRW::AC1015
        || !dwgSafety::validReactorCount(numReactors)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1u)
        return false;
    const auto validUnsigned = [](int value) {
        return validUnsignedBitShort(value);
    };
    const auto finite = [](double value) {
        return std::isfinite(value);
    };
    const auto dimtfillColorMethod = [this]() -> std::uint8_t {
        if (dimtfillclrMethod != 0)
            return dimtfillclrMethod;
        if (dimtfillclrRgb >= 0)
            return dwgColor::RGB;
        if (dimtfillclr == 0)
            return dwgColor::BYBLOCK;
        if (dimtfillclr == 256)
            return dwgColor::BYLAYER;
        return dwgColor::ACI;
    };
    const auto validDimtfillColor = [&]() {
        const bool hasName = !dimtfillclrName.empty();
        const bool hasBookName = !dimtfillclrBookName.empty();
        const std::uint8_t expectedFlags = static_cast<std::uint8_t>(
            (hasName ? 1u : 0u) | (hasBookName ? 2u : 0u));
        if (version <= DRW::AC1018) {
            return dimtfillclrRawIndex == 0u
                && dimtfillclrRgb == -1 && dimtfillclrMethod == 0
                && dimtfillclrFlags == 0 && !hasName && !hasBookName;
        }
        if (dimtfillclrRawIndex != 0u
            || !validUnsignedBitShort(dimtfillclr)
            || dimtfillclrRgb < -1 || dimtfillclrRgb > 0x00FFFFFF
            || (dimtfillclrFlags & ~0x03u) != 0u
            || (dimtfillclrMethod == 0 && dimtfillclrFlags != 0u)
            || (dimtfillclrMethod != 0
                && dimtfillclrFlags != expectedFlags))
            return false;
        switch (dimtfillColorMethod()) {
        case dwgColor::BYLAYER:
            return dimtfillclr == 256 && dimtfillclrRgb == -1;
        case dwgColor::BYBLOCK:
            return dimtfillclr == 0 && dimtfillclrRgb == -1;
        case dwgColor::RGB:
            return dimtfillclr == 256 && dimtfillclrRgb >= 0;
        case dwgColor::ACI:
            return dimtfillclr > 0 && dimtfillclr < 256
                && dimtfillclrRgb == -1;
        default:
            return false;
        }
    };
    struct EncodedDimColor {
        std::uint8_t method = 0u;
        std::uint8_t flags = 0u;
        std::uint16_t index = 0u;
        std::int32_t rgb24 = -1;
        UTF8STRING colorName;
        UTF8STRING bookName;
    };
    std::array<EncodedDimColor, 3> encodedDimColors{};
    const std::array<int, 3> dimColorValues{{dimclrd, dimclre, dimclrt}};
    bool hasDimColorNames = false;
    for (std::size_t i = 0; i < encodedDimColors.size(); ++i) {
        const DRW_DwgCmcColorMetadata& metadata = dimColorCmc[i];
        const std::int32_t rgb24 = metadata.hasRgb ? metadata.rgb24 : -1;
        const UTF8STRING publicName = colorBookEntryName(
            metadata.bookName, metadata.colorName,
            (metadata.flags & 0x02u) != 0u);
        EncodedDimColor& encoded = encodedDimColors[i];
        if ((metadata.hasRgb
             && (metadata.rgb24 < 0 || metadata.rgb24 > 0x00FFFFFF))
            || (!metadata.hasRgb && metadata.rgb24 != -1)
            || !prepareDwgCmcColor(metadata,
                                static_cast<std::uint32_t>(dimColorValues[i]),
                                rgb24, publicName, encoded.method,
                                encoded.index, encoded.colorName,
                                encoded.bookName, encoded.flags)
            || encoded.colorName.size() > kMaxCadValueBytes
            || encoded.bookName.size() > kMaxCadValueBytes
            || (version < DRW::AC1018
                && (rgb24 >= 0 || metadata.rawIndex != 0u
                    || encoded.flags != 0u))
            || (version <= DRW::AC1018 && encoded.flags != 0u))
            return false;
        hasDimColorNames = hasDimColorNames || encoded.flags != 0u;
        encoded.rgb24 = rgb24;
    }
    if (!validUnsigned(dimtad) || !validUnsigned(dimzin)
        || !validUnsigned(dimazin) || !validUnsigned(dimaltd)
        || !validUnsigned(dimadec) || !validUnsigned(dimdec)
        || !validUnsigned(dimtdec) || !validUnsigned(dimaltu)
        || !validUnsigned(dimalttd) || !validUnsigned(dimaunit)
        || !validUnsigned(dimfrac) || !validUnsigned(dimlunit)
        || !validUnsigned(dimdsep) || !validUnsigned(dimtmove)
        || !validUnsigned(dimjust) || !validUnsigned(dimtolj)
        || !validUnsigned(dimtzin) || !validUnsigned(dimaltz)
        || !validUnsigned(dimaltttz) || !validUnsigned(dimatfit)
        || !validDimtfillColor()
        || ((!dimtfillclrName.empty() || !dimtfillclrBookName.empty())
            && (version <= DRW::AC1018 || strBuf == nullptr
                || strBuf == buf))
        || (hasDimColorNames
            && (version <= DRW::AC1018 || strBuf == nullptr || strBuf == buf))
        || (version > DRW::AC1018
            && (!validUnsigned(dimtfill) || !validUnsigned(dimtfillclr)
                || !validUnsigned(dimarcsym)))
        || dimlwd < std::numeric_limits<std::int16_t>::min()
        || dimlwd > std::numeric_limits<std::int16_t>::max()
        || dimlwe < std::numeric_limits<std::int16_t>::min()
        || dimlwe > std::numeric_limits<std::int16_t>::max()
        || !finite(dimscale) || !finite(dimasz) || !finite(dimexo)
        || !finite(dimdli) || !finite(dimexe) || !finite(dimrnd)
        || !finite(dimdle) || !finite(dimtp) || !finite(dimtm)
        || !finite(dimtxt) || !finite(dimcen) || !finite(dimtsz)
        || !finite(dimaltf) || !finite(dimlfac) || !finite(dimtvp)
        || !finite(dimtfac) || !finite(dimgap) || !finite(dimaltrnd)
        || (version > DRW::AC1018
            && (!finite(dimfxl) || !finite(dimjogang)))
        || (version >= DRW::AC1024
            && (!finite(dimaltmzf) || !finite(dimmzf))))
        return false;
    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
    dwgBufferW *const callerHandleDest =
        (hdlBuf != nullptr && version > DRW::AC1014)
            ? hdlBuf : callerBody;
    const bool separateStrings = callerStringDest != callerBody;
    const bool separateHandles = callerHandleDest != callerBody
        && callerHandleDest != callerStringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    stagedBody = *callerBody;
    if (separateStrings)
        stagedStrings = *callerStringDest;
    if (separateHandles)
        stagedHandles = *callerHandleDest;

    buf = &stagedBody;
    strBuf = separateStrings ? &stagedStrings : buf;
    hdlBuf = separateHandles ? &stagedHandles
        : callerHandleDest == callerStringDest && separateStrings
            ? &stagedStrings : buf;
    dwgBufferW *sb = (strBuf && version > DRW::AC1018) ? strBuf : buf;
    dwgBufferW *hb = (hdlBuf && version > DRW::AC1014) ? hdlBuf : buf;

    sb->putVariableText(version, name);
    putTableEntryXrefFlags(version, *buf, flags);

    // DIMSTYLE body order follows dwg.spec's R2000b branch and dwgTs's
    // readDimStyleData(). Strings are routed to the R2007+ string stream.
    sb->putVariableText(version, dimpost);
    sb->putVariableText(version, dimapost);
    buf->putBitDouble(dimscale);
    buf->putBitDouble(dimasz);
    buf->putBitDouble(dimexo);
    buf->putBitDouble(dimdli);
    buf->putBitDouble(dimexe);
    buf->putBitDouble(dimrnd);
    buf->putBitDouble(dimdle);
    buf->putBitDouble(dimtp);
    buf->putBitDouble(dimtm);
    if (version > DRW::AC1018) {
        buf->putBitDouble(dimfxl);
        buf->putBitDouble(dimjogang * kDimstyleDegreesToRadians);
        buf->putBitShort(static_cast<std::uint16_t>(dimtfill));
        buf->putCmColor(version, dimtfillColorMethod(),
                        static_cast<std::uint16_t>(dimtfillclr),
                        dimtfillclrRgb, dimtfillclrName,
                        dimtfillclrBookName, sb);
    }

    buf->putBit(dimtol != 0);
    buf->putBit(dimlim != 0);
    buf->putBit(dimtih != 0);
    buf->putBit(dimtoh != 0);
    buf->putBit(dimse1 != 0);
    buf->putBit(dimse2 != 0);
    buf->putBitShort(static_cast<std::uint16_t>(dimtad));
    buf->putBitShort(static_cast<std::uint16_t>(dimzin));
    buf->putBitShort(static_cast<std::uint16_t>(dimazin));
    if (version > DRW::AC1018)
        buf->putBitShort(static_cast<std::uint16_t>(dimarcsym));

    buf->putBitDouble(dimtxt);
    buf->putBitDouble(dimcen);
    buf->putBitDouble(dimtsz);
    buf->putBitDouble(dimaltf);
    buf->putBitDouble(dimlfac);
    buf->putBitDouble(dimtvp);
    buf->putBitDouble(dimtfac);
    buf->putBitDouble(dimgap);
    buf->putBitDouble(dimaltrnd);

    buf->putBit(dimalt != 0);
    buf->putBitShort(static_cast<std::uint16_t>(dimaltd));
    buf->putBit(dimtofl != 0);
    buf->putBit(dimsah != 0);
    buf->putBit(dimtix != 0);
    buf->putBit(dimsoxd != 0);
    // ODA §20.4.68 defines DIMCLRD/E/T as CMC; keep each method and optional
    // payload aligned with the detached R2007+ string stream.
    for (const EncodedDimColor& color : encodedDimColors)
        buf->putCmColorWithFlags(version, color.method, color.index,
                                 color.rgb24, color.colorName,
                                 color.bookName, color.flags, sb);

    buf->putBitShort(static_cast<std::uint16_t>(dimadec));
    buf->putBitShort(static_cast<std::uint16_t>(dimdec));
    buf->putBitShort(static_cast<std::uint16_t>(dimtdec));
    buf->putBitShort(static_cast<std::uint16_t>(dimaltu));
    buf->putBitShort(static_cast<std::uint16_t>(dimalttd));
    buf->putBitShort(static_cast<std::uint16_t>(dimaunit));
    buf->putBitShort(static_cast<std::uint16_t>(dimfrac));
    buf->putBitShort(static_cast<std::uint16_t>(dimlunit));
    buf->putBitShort(static_cast<std::uint16_t>(dimdsep));
    buf->putBitShort(static_cast<std::uint16_t>(dimtmove));
    buf->putBitShort(static_cast<std::uint16_t>(dimjust));
    buf->putBit(dimsd1 != 0);
    buf->putBit(dimsd2 != 0);
    buf->putBitShort(static_cast<std::uint16_t>(dimtolj));
    buf->putBitShort(static_cast<std::uint16_t>(dimtzin));
    buf->putBitShort(static_cast<std::uint16_t>(dimaltz));
    buf->putBitShort(static_cast<std::uint16_t>(dimaltttz));
    buf->putBit(dimupt != 0);
    buf->putBitShort(static_cast<std::uint16_t>(dimatfit));

    if (version > DRW::AC1018) {
        buf->putBit(dimfxlon != 0);
        if (version >= DRW::AC1024) {
            buf->putBit(dimtxtdirection != 0);
            buf->putBitDouble(dimaltmzf);
            sb->putVariableText(version, dimaltmzs);
            buf->putBitDouble(dimmzf);
            sb->putVariableText(version, dimmzs);
        }
    }
    buf->putSBitShort(static_cast<std::int16_t>(dimlwd));
    buf->putSBitShort(static_cast<std::int16_t>(dimlwe));
    buf->putBit(0); // flag0, the final bit of the table-record flags field

    const std::uint8_t effectiveXDictFlag = version > DRW::AC1015 ? xDictFlag : 0u;
    putCommonObjectHandlePrefix(hb, kDimstyleControl, numReactors,
                                effectiveXDictFlag, &reactorHandles, xDictHandle,
                                DRW::DwgSoftPointer, false,
                                version == DRW::AC1015 && typedNullReferences);
    const auto hardReference = [typedNullReferences](std::uint32_t ref) {
        dwgHandle value = makeRefW(ref, DRW::DwgHardPointer);
        if (typedNullReferences && ref == 0u)
            value.code = DRW::DwgHardPointer;
        return value;
    };
    hb->putHandle(hardReference(xrefBlockHandle.ref));
    hb->putHandle(hardReference(dimtxstyH.ref));
    if (version >= DRW::AC1015) {
        hb->putHandle(hardReference(dimldrblkH.ref));
        hb->putHandle(hardReference(dimblkH.ref));
        hb->putHandle(hardReference(dimblk1H.ref));
        hb->putHandle(hardReference(dimblk2H.ref));
    }
    if (version >= DRW::AC1021) {
        hb->putHandle(hardReference(dimltypeH.ref));
        hb->putHandle(hardReference(dimltex1H.ref));
        hb->putHandle(hardReference(dimltex2H.ref));
    }
    if (!buf->isGood() || !sb->isGood() || !hb->isGood())
        return false;
    callerBody->swap(stagedBody);
    if (separateStrings)
        callerStringDest->swap(stagedStrings);
    if (separateHandles)
        callerHandleDest->swap(stagedHandles);
    return true;
    } catch (...) {
        return false;
    }
}

bool DRW_UCS::encodeDwg(DRW::Version version, dwgBufferW *buf,
                        dwgBufferW *strBuf, dwgBufferW *hdlBuf) const {
    if (buf == nullptr || !validatePayloadFields())
        return false;
    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
    dwgBufferW *const callerHandleDest =
        (hdlBuf != nullptr && version > DRW::AC1014)
            ? hdlBuf : callerBody;
    const bool separateStrings = callerStringDest != callerBody;
    const bool separateHandles = callerHandleDest != callerBody
        && callerHandleDest != callerStringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *callerBody;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;

        buf = &stagedBody;
        strBuf = separateStrings ? &stagedStrings : buf;
        hdlBuf = separateHandles ? &stagedHandles
            : callerHandleDest == callerStringDest && separateStrings
                ? &stagedStrings : buf;
        dwgBufferW *sb = (strBuf && version > DRW::AC1018) ? strBuf : buf;
        dwgBufferW *hb = (hdlBuf && version > DRW::AC1014) ? hdlBuf : buf;
        const auto reactorCount =
            static_cast<std::int32_t>(reactorHandles.size());

        sb->putVariableText(version, name);
        putTableEntryXrefFlags(version, *buf, flags);

        buf->put3BitDouble(origin);
        buf->put3BitDouble(xAxisDirection);
        buf->put3BitDouble(yAxisDirection);

        if (version > DRW::AC1014) {
            buf->putBitDouble(elevation);
            buf->putBitShort(static_cast<std::uint16_t>(orthoType));
            if (!orthographicOptions.empty()) {
                buf->putBitShort(static_cast<std::uint16_t>(
                    orthographicOptions.size()));
                for (const DRW_UCSOrthoPoint& option : orthographicOptions) {
                    buf->putBitShort(static_cast<std::uint16_t>(option.type));
                    buf->put3BitDouble(option.point);
                }
            } else if (isNonZeroCoord(orthoOrigin)) {
                buf->putBitShort(1);
                buf->putBitShort(static_cast<std::uint16_t>(orthoType));
                buf->put3BitDouble(orthoOrigin);
            } else {
                buf->putBitShort(0);
            }
        }

        putCommonObjectHandlePrefix(
            hb, kUcsControl, reactorCount, xDictFlag, &reactorHandles,
            xDictHandle);
        hb->putHandle(makeRefW(xrefBlockHandle.ref, DRW::DwgHardPointer));

        if (version > DRW::AC1014) {
            hb->putHandle(makeRefW(baseUcsHandle.ref, DRW::DwgHardPointer));
            hb->putHandle(makeRefW(namedUcsHandle.ref, DRW::DwgHardPointer));
        }
        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;

        callerBody->swap(stagedBody);
        if (separateStrings)
            callerStringDest->swap(stagedStrings);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_Vport::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           dwgBufferW *strBuf, dwgBufferW *hdlBuf) const {
    return encodeDwgForWriter(version, buf, strBuf, hdlBuf, false);
}

bool DRW_Vport::encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                    dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                                    bool typedNullReferences) const {
    if (buf == nullptr || !validatePayloadFields()
        || !drwHasEncodableDwgVportAngles(*this)
        || !std::isfinite(encodeVportAspectRatio(version, height, ratio)))
        return false;
    try {
    std::uint8_t ambientMethod = 0u;
    std::uint8_t ambientFlags = 0u;
    std::uint16_t ambientIndex = 0u;
    UTF8STRING ambientColorNameEntry;
    UTF8STRING ambientColorBookName;
    if (version > DRW::AC1018) {
        if (!prepareDwgCmcColor(m_ambientColorCmc, ambientColor,
                                ambientColorRgb, ambientColorName,
                                ambientMethod, ambientIndex,
                                ambientColorNameEntry, ambientColorBookName,
                                ambientFlags))
            return false;
    } else if (!isDefaultAmbientColorProjection(
                   m_ambientColorCmc, ambientColor, ambientColorRgb,
                   ambientColorName)) {
        return false;
    }
    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
    dwgBufferW *const callerHandleDest =
        (hdlBuf != nullptr && version > DRW::AC1014)
            ? hdlBuf : callerBody;
    const bool separateStrings = callerStringDest != callerBody;
    const bool separateHandles = callerHandleDest != callerBody
        && callerHandleDest != callerStringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    stagedBody = *callerBody;
    if (separateStrings)
        stagedStrings = *callerStringDest;
    if (separateHandles)
        stagedHandles = *callerHandleDest;

    buf = &stagedBody;
    strBuf = separateStrings ? &stagedStrings : buf;
    hdlBuf = separateHandles ? &stagedHandles
        : callerHandleDest == callerStringDest && separateStrings
            ? &stagedStrings : buf;
    const std::int32_t reactorCount =
        static_cast<std::int32_t>(reactorHandles.size());
    dwgBufferW *sb = (strBuf && version > DRW::AC1018) ? strBuf : buf;
    dwgBufferW *hb = (hdlBuf && version > DRW::AC1014) ? hdlBuf : buf;
    const std::uint8_t effectiveXDictFlag =
        version > DRW::AC1015 ? xDictFlag : 0;

    sb->putVariableText(version, name);
    putTableEntryXrefFlags(version, *buf, flags);
    buf->putBitDouble(height);
    buf->putBitDouble(encodeVportAspectRatio(version, height, ratio));
    buf->put2RawDouble(center);
    buf->putBitDouble(viewTarget.x); buf->putBitDouble(viewTarget.y); buf->putBitDouble(viewTarget.z);
    buf->putBitDouble(viewDir.x);    buf->putBitDouble(viewDir.y);    buf->putBitDouble(viewDir.z);
    buf->putBitDouble(twistAngle / ARAD);
    buf->putBitDouble(lensHeight);
    buf->putBitDouble(frontClip);
    buf->putBitDouble(backClip);
    buf->putBit(static_cast<std::uint8_t>(viewMode & 1));
    buf->putBit(static_cast<std::uint8_t>((viewMode >> 1) & 1));
    buf->putBit(static_cast<std::uint8_t>((viewMode >> 2) & 1));
    // DWG stores the fourth physical VIEWMODE bit inverted from DXF bit 16.
    buf->putBit(static_cast<std::uint8_t>((viewMode & 16) ? 0 : 1));
    if (version > DRW::AC1014) {
        buf->putRawChar8(static_cast<std::uint8_t>(renderMode));
        if (version > DRW::AC1018) {
            buf->putBit(useDefaultLighting ? 1 : 0);
            buf->putRawChar8(defaultLightingType);
            buf->putBitDouble(brightness);
            buf->putBitDouble(contrast);
            buf->putCmColorWithFlags(version, ambientMethod, ambientIndex,
                                     ambientColorRgb, ambientColorNameEntry,
                                     ambientColorBookName, ambientFlags, sb);
        }
    }
    buf->put2RawDouble(lowerLeft);
    buf->put2RawDouble(UpperRight);
    buf->putBit(static_cast<std::uint8_t>((viewMode >> 3) & 1));
    buf->putBitShort(static_cast<std::uint16_t>(circleZoom));
    buf->putBit(static_cast<std::uint8_t>(fastZoom & 1));
    buf->putBit(static_cast<std::uint8_t>(ucsIcon & 1));
    buf->putBit(static_cast<std::uint8_t>((ucsIcon >> 1) & 1));
    buf->putBit(static_cast<std::uint8_t>(grid & 1));
    buf->put2RawDouble(gridSpacing);
    buf->putBit(static_cast<std::uint8_t>(snap & 1));
    buf->putBit(static_cast<std::uint8_t>(snapStyle & 1));
    buf->putBitShort(static_cast<std::uint16_t>(snapIsopair));
    buf->putBitDouble(snapAngle / ARAD);
    buf->put2RawDouble(snapBase);
    buf->put2RawDouble(snapSpacing);
    if (version > DRW::AC1014) {
        buf->putBit(0);                     // ucs_at_origin (unknown)
        buf->putBit(ucsPerVP ? 1 : 0);      // ucsPerVP
        buf->putBitDouble(ucsOrigin.x); buf->putBitDouble(ucsOrigin.y); buf->putBitDouble(ucsOrigin.z); // ucsOrigin
        buf->putBitDouble(ucsXAxis.x);  buf->putBitDouble(ucsXAxis.y);  buf->putBitDouble(ucsXAxis.z);  // ucsX
        buf->putBitDouble(ucsYAxis.x);  buf->putBitDouble(ucsYAxis.y);  buf->putBitDouble(ucsYAxis.z);  // ucsY
        buf->putBitDouble(ucsElevation);    // ucsElev
        buf->putBitShort(static_cast<std::uint16_t>(ucsOrthoType)); // ucsOrthoType
        if (version > DRW::AC1018) {
            buf->putBitShort(static_cast<std::uint16_t>(gridBehavior));
            buf->putBitShort(static_cast<std::uint16_t>(gridMajorLines));
        }
    }

    putCommonObjectHandlePrefix(hb, kVportControl, reactorCount,
                                effectiveXDictFlag,
                                &reactorHandles, xDictHandle,
                                DRW::DwgSoftPointer, false,
                                version == DRW::AC1015 && typedNullReferences);
    const auto hardReference = [typedNullReferences](std::uint32_t ref) {
        dwgHandle value = makeRefW(ref, DRW::DwgHardPointer);
        if (typedNullReferences && ref == 0u)
            value.code = DRW::DwgHardPointer;
        return value;
    };
    hb->putHandle(hardReference(xrefBlockHandle.ref));
    if (version > DRW::AC1018) {
        const auto reference = [version, typedNullReferences](std::uint32_t ref,
                                                              std::uint8_t role) {
            dwgHandle value = makeRefW(ref, role);
            // ODA-produced AC1021 through AC1032 *ACTIVE records store
            // typed nulls here. Caller records retain their path.
            if ((version == DRW::AC1021 || version == DRW::AC1024
                 || version == DRW::AC1027 || version == DRW::AC1032)
                && typedNullReferences && ref == 0u)
                value.code = role;
            return value;
        };
        hb->putHandle(reference(backgroundHandle, DRW::DwgSoftPointer));
        hb->putHandle(reference(visualStyleHandle, DRW::DwgHardPointer));
        hb->putHandle(reference(m_sunHandle, DRW::DwgHardOwnership));
    }
    if (version > DRW::AC1014) {
        hb->putHandle(hardReference(namedUcsHandle));
        hb->putHandle(hardReference(baseUcsHandle));
    }
    if (!buf->isGood() || !sb->isGood() || !hb->isGood())
        return false;
    callerBody->swap(stagedBody);
    if (separateStrings)
        callerStringDest->swap(stagedStrings);
    if (separateHandles)
        callerHandleDest->swap(stagedHandles);
    return true;
    } catch (...) {
        return false;
    }
}

bool DRW_ViewportEntityHeader::parseDwg(DRW::Version version,
                                        dwgBuffer *buf, std::uint32_t bs) {
    if (buf == nullptr) {
        reset();
        return false;
    }

    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    try {

    // VX_TABLE_RECORD (type 71) is present from R13 (AC1012).  Its R13/R14
    // body uses the legacy inline object-size field, which the common table
    // entry parser has already consumed before this type-specific data.
    if (version < DRW::AC1012)
        return fail();

    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, stringBuf, bs))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = *stringBuf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();
    UTF8STRING parsedName;
    if (!readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                      bodyEnd, stringEnd, parsedName))
        return fail();
    int parsedFlags = 0;
    bool parsedIsOn = false;
    if (!readTableEntryXrefFlagsWithinBody(bodyBuf, version, bodyEnd,
                                           parsedFlags)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, parsedIsOn)
        || !bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *handleBuf, handleEndBit))
        return fail();
    seekObjectHandleStream(version, handleBuf, objSize);

    dwgHandle controlHandle;
    if (!readBoundedObjectHandle(*handleBuf, handle, true, controlHandle,
                                 handleEndBit))
        return fail();

    std::vector<std::uint32_t> parsedReactors;
    if (!readBoundedObjectHandleList(*handleBuf, handle, numReactors, false,
                                      &parsedReactors, handleEndBit))
        return fail();

    std::uint32_t parsedXDictHandle = 0;
    if (xDictFlag != 1) {
        dwgHandle xDictHandle;
        if (!readBoundedObjectHandle(*handleBuf, handle, false, xDictHandle,
                                     handleEndBit))
            return fail();
        parsedXDictHandle = xDictHandle.ref;
    }

    dwgHandle parsedXrefBlockHandle;
    dwgHandle parsedViewportEntityHandle;
    dwgHandle parsedPreviousHandle;
    if (!readBoundedObjectHandle(*handleBuf, handle, false,
                                 parsedXrefBlockHandle, handleEndBit)
        || !readBoundedObjectHandle(*handleBuf, handle, false,
                                    parsedViewportEntityHandle, handleEndBit)
        || !readBoundedObjectHandle(*handleBuf, handle, false,
                                    parsedPreviousHandle, handleEndBit)
        || !handleBuf->isGood())
        return fail();

    name = std::move(parsedName);
    flags = parsedFlags | (parsedIsOn ? 0x02 : 0);
    isOn = parsedIsOn;
    parentHandle = controlHandle.ref;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    xrefBlockHandle = parsedXrefBlockHandle.ref;
    viewportEntityHandle = parsedViewportEntityHandle.ref;
    previousViewportEntityHeaderHandle =
        parsedPreviousHandle.ref == handle ? 0 : parsedPreviousHandle.ref;
    return buf->isGood() && bodyBuf->isGood() && bodyStringBuf->isGood()
        && handleBuf->isGood()
        ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_ViewportEntityHeader::encodeDwg(DRW::Version version,
                                         dwgBufferW *buf,
                                         dwgBufferW *strBuf,
                                         dwgBufferW *hdlBuf) const {
    if (buf == nullptr || version < DRW::AC1015
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1)
        return false;

    // AC1015 has no on-disk xdictionary flag. The parser consequently
    // always consumes the legacy xdictionary handle in that version, even
    // when the record originated in a newer DWG.
    const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
        ? xDictFlag : 0;

    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
    dwgBufferW *const callerHandleDest =
        (hdlBuf != nullptr && version > DRW::AC1014)
            ? hdlBuf : callerBody;
    const bool separateStrings = callerStringDest != callerBody;
    const bool separateHandles = callerHandleDest != callerBody
        && callerHandleDest != callerStringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *callerBody;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;

        buf = &stagedBody;
        strBuf = separateStrings ? &stagedStrings : buf;
        hdlBuf = separateHandles ? &stagedHandles
            : callerHandleDest == callerStringDest && separateStrings
                ? &stagedStrings : buf;
        dwgBufferW *sb = (strBuf != nullptr && version > DRW::AC1018)
            ? strBuf : buf;
        dwgBufferW *hb = (hdlBuf != nullptr && version > DRW::AC1014)
            ? hdlBuf : buf;

        sb->putVariableText(version, name);
        putTableEntryXrefFlags(version, *buf, flags);
        buf->putBit(isOn ? 1 : 0);

        const std::int32_t reactorCount =
            static_cast<std::int32_t>(reactorHandles.size());
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), reactorCount,
            effectiveXDictFlag, &reactorHandles, xDictHandle);
        hb->putHandle(makeRefW(xrefBlockHandle, DRW::DwgHardPointer));
        hb->putHandle(makeRefW(viewportEntityHandle, DRW::DwgSoftOwnership));

        // The parser represents the required self-link as zero so callers do
        // not need to know the source handle. Recreate the on-disk self-link.
        const std::uint32_t previousHandle =
            previousViewportEntityHeaderHandle == 0
                ? handle : previousViewportEntityHeaderHandle;
        hb->putHandle(makeRefW(previousHandle, DRW::DwgHardPointer));
        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;

        callerBody->swap(stagedBody);
        if (separateStrings)
            callerStringDest->swap(stagedStrings);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_VxControl::parseDwg(DRW::Version version, dwgBuffer *buf,
                             std::uint32_t bs) {
    if (buf == nullptr) {
        reset();
        return false;
    }

    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    try {

    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, stringBuf, bs))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = *stringBuf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;
    std::uint32_t bodyEnd = objSize;
    std::uint32_t stringEnd = objSize;
    if (version > DRW::AC1018 && objSize != 0) {
        std::uint64_t stringStartBit = 0;
        std::uint64_t stringEndBit = 0;
        if (!bodyStringBuffer.getR2007StringStreamBounds(
                objSize, stringStartBit, stringEndBit)
            || stringStartBit > objSize || stringEndBit > objSize
            || stringEndBit < stringStartBit
            || stringStartBit > std::numeric_limits<std::uint32_t>::max()
            || stringEndBit > std::numeric_limits<std::uint32_t>::max()
            || currentObjectDwgBit(&bodyStringBuffer) != stringStartBit
            || !vxObjectBodyDataEnd(
                version, &bodyStringBuffer, objSize, bodyEnd))
            return fail();
        stringEnd = static_cast<std::uint32_t>(stringEndBit);
    }

    std::int32_t parsedClassVersion = 0;
    std::int32_t parsedFlags = 0;
    std::int32_t parsedRecordCount = 0;
    if (version > DRW::AC1018
        && (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                   parsedClassVersion)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedFlags)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      parsedRecordCount)))
        return fail();
    if (!bodyBuf->isGood() || !bodyStringBuf->isGood()
        || parsedClassVersion < 0 || parsedFlags < 0 || parsedRecordCount < 0
        || static_cast<std::uint32_t>(parsedRecordCount)
               > dwgSafety::MaxReactorCount)
        return fail();
    if (!objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    const std::uint64_t rawStartBit = currentObjectDwgBit(bodyBuf);
    std::vector<std::uint8_t> parsedRawData;
    const bool hasBoundedBody = version > DRW::AC1018 && objSize != 0;
    const bool hasOpaqueBodyTail = hasBoundedBody
        && hasOpaqueVxBodyTail(rawStartBit, bodyEnd);
    if (hasOpaqueBodyTail
        && !captureRawBits(bodyBuf, rawStartBit, bodyEnd, parsedRawData))
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *handleBuf, handleEndBit))
        return fail();
    seekObjectHandleStream(version, handleBuf, objSize,
                           /*includeLegacyObjectSize=*/true);

    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle,
                                    &parsedReactors, &parsedXDictHandle))
        return fail();

    if (static_cast<std::uint64_t>(parsedRecordCount)
            > minimumHandleCountBudgetWithin(handleBuf, handleEndBit))
        return fail();

    std::vector<std::uint32_t> parsedRecordHandles;
    if (!DRW::reserve(parsedRecordHandles, parsedRecordCount))
        return fail();
    for (std::int32_t i = 0; i < parsedRecordCount; ++i) {
        dwgHandle recordHandle;
        if (!readBoundedObjectHandle(*handleBuf, handle, false, recordHandle,
                                     handleEndBit))
            return fail();
        parsedRecordHandles.push_back(recordHandle.ref);
    }

    if (!buf->isGood() || !stringBuf->isGood() || !handleBuf->isGood())
        return fail();

    classVersion = static_cast<std::uint32_t>(parsedClassVersion);
    flags = static_cast<std::uint32_t>(parsedFlags);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    recordHandles = std::move(parsedRecordHandles);
    if (hasOpaqueBodyTail) {
        m_rawData = std::move(parsedRawData);
        m_rawDataBitSize = static_cast<std::uint32_t>(bodyEnd - rawStartBit);
        m_rawDataValid = true;
        m_rawDataVersion = version;
    }
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_VxControl::encodeDwg(DRW::Version version, dwgBufferW *buf,
                              dwgBufferW *strBuf,
                              dwgBufferW *handleBuf) const {
    if (buf == nullptr || version < DRW::AC1015
        || classVersion > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())
        || flags > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || recordHandles.size() > dwgSafety::MaxReactorCount) {
        return false;
    }
    if (m_rawDataValid && m_rawDataVersion != DRW::UNKNOWNV
        && version != m_rawDataVersion)
        return false;

    (void)strBuf;
    try {
        dwgBufferW stagedBody = *buf;
        const bool separateHandles = handleBuf != nullptr
            && handleBuf != buf && version > DRW::AC1014;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *handleBuf;
        dwgBufferW *hb = separateHandles ? &stagedHandles : &stagedBody;
        if (version > DRW::AC1018) {
            stagedBody.putBitLong(static_cast<std::int32_t>(classVersion));
            stagedBody.putBitLong(static_cast<std::int32_t>(flags));
            if (recordHandles.size()
                > static_cast<std::size_t>(
                    std::numeric_limits<std::int32_t>::max())) {
                return false;
            }
            stagedBody.putBitLong(
                static_cast<std::int32_t>(recordHandles.size()));
        }
        if (m_rawDataValid
            && !appendRawBits(m_rawData, m_rawDataBitSize, &stagedBody))
            return false;

        const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
            ? extensionDictionaryFlag() : 0;
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            effectiveXDictFlag, &reactorHandles, xDictHandle);
        for (std::uint32_t recordHandle : recordHandles)
            hb->putHandle(makeRefW(recordHandle, DRW::DwgSoftOwnership));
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

bool DRW_VxTableRecord::parseDwg(DRW::Version version, dwgBuffer *buf,
                                 std::uint32_t bs) {
    if (buf == nullptr) {
        reset();
        return false;
    }

    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    try {

    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, stringBuf, bs))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = *stringBuf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;
    std::uint32_t bodyEnd = objSize;
    std::uint32_t stringEnd = objSize;
    if (version > DRW::AC1018 && objSize != 0) {
        std::uint64_t stringStartBit = 0;
        std::uint64_t stringEndBit = 0;
        if (!bodyStringBuffer.getR2007StringStreamBounds(
                objSize, stringStartBit, stringEndBit)
            || stringStartBit > objSize || stringEndBit > objSize
            || stringEndBit < stringStartBit
            || stringStartBit > std::numeric_limits<std::uint32_t>::max()
            || stringEndBit > std::numeric_limits<std::uint32_t>::max()
            || currentObjectDwgBit(&bodyStringBuffer) != stringStartBit
            || !vxObjectBodyDataEnd(
                version, &bodyStringBuffer, objSize, bodyEnd))
            return fail();
        stringEnd = static_cast<std::uint32_t>(stringEndBit);
    }

    std::int32_t parsedClassVersion = 0;
    std::int32_t parsedFlags = 0;
    UTF8STRING parsedName;
    if (version > DRW::AC1018) {
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                   parsedClassVersion)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedFlags))
            return fail();
        if (!readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                          bodyEnd, stringEnd, parsedName))
            return fail();
    }
    if (!bodyBuf->isGood() || !bodyStringBuf->isGood()
        || parsedClassVersion < 0 || parsedFlags < 0
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    const std::uint64_t rawStartBit = currentObjectDwgBit(bodyBuf);
    std::vector<std::uint8_t> parsedRawData;
    const bool hasBoundedBody = version > DRW::AC1018 && objSize != 0;
    const bool hasOpaqueBodyTail = hasBoundedBody
        && hasOpaqueVxBodyTail(rawStartBit, bodyEnd);
    if (hasOpaqueBodyTail
        && !captureRawBits(bodyBuf, rawStartBit, bodyEnd, parsedRawData))
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *handleBuf, handleEndBit))
        return fail();
    seekObjectHandleStream(version, handleBuf, objSize,
                           /*includeLegacyObjectSize=*/true);

    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle,
                                    &parsedReactors, &parsedXDictHandle))
        return fail();
    if (!buf->isGood() || !stringBuf->isGood() || !handleBuf->isGood())
        return fail();

    name = std::move(parsedName);
    classVersion = static_cast<std::uint32_t>(parsedClassVersion);
    flags = static_cast<std::uint32_t>(parsedFlags);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    if (hasOpaqueBodyTail) {
        m_rawData = std::move(parsedRawData);
        m_rawDataBitSize = static_cast<std::uint32_t>(bodyEnd - rawStartBit);
        m_rawDataValid = true;
        m_rawDataVersion = version;
    }
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_VxTableRecord::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                  dwgBufferW *strBuf,
                                  dwgBufferW *handleBuf) const {
    if (buf == nullptr || version < DRW::AC1015
        || classVersion > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())
        || flags > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())
        || reactorHandles.size() > dwgSafety::MaxReactorCount) {
        return false;
    }
    if (m_rawDataValid && m_rawDataVersion != DRW::UNKNOWNV
        && version != m_rawDataVersion)
        return false;

    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
    dwgBufferW *const callerHandleDest =
        (handleBuf != nullptr && version > DRW::AC1014)
            ? handleBuf : callerBody;
    const bool separateStrings = callerStringDest != callerBody;
    const bool separateHandles = callerHandleDest != callerBody
        && callerHandleDest != callerStringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *callerBody;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;

        buf = &stagedBody;
        strBuf = separateStrings ? &stagedStrings : buf;
        handleBuf = separateHandles ? &stagedHandles
            : callerHandleDest == callerStringDest && separateStrings
                ? &stagedStrings : buf;
        dwgBufferW *sb = (strBuf != nullptr && version > DRW::AC1018)
            ? strBuf : buf;
        dwgBufferW *hb = (handleBuf != nullptr && version > DRW::AC1014)
            ? handleBuf : buf;
        if (version > DRW::AC1018) {
            buf->putBitLong(static_cast<std::int32_t>(classVersion));
            buf->putBitLong(static_cast<std::int32_t>(flags));
            sb->putVariableText(version, name);
        }
        if (m_rawDataValid
            && !appendRawBits(m_rawData, m_rawDataBitSize, buf))
            return false;

        const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
            ? extensionDictionaryFlag() : 0;
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            effectiveXDictFlag, &reactorHandles, xDictHandle);
        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;

        callerBody->swap(stagedBody);
        if (separateStrings)
            callerStringDest->swap(stagedStrings);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_TvDeviceProperties::parseDwg(DRW::Version version,
                                      dwgBuffer *buf, std::uint32_t bs) {
    if (buf == nullptr) {
        reset();
        return false;
    }

    reset();
    const auto fail = [this, buf]() {
        reset();
        buf->invalidate();
        return false;
    };
    try {

    dwgBuffer stringBuffer = *buf;
    if (!DRW_TableEntry::parseDwg(version, buf, &stringBuffer, bs))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = stringBuffer;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();

    // dwgTs::parseTvDeviceProperties reads the first six fields in every
    // version. Optional fields are present only while the bounded R2007+
    // body still has data; this prevents a short body from consuming handles.
    const auto bodyBytesRemaining = [&]() {
        if (version > DRW::AC1018 && bodyEnd > 0)
            return currentObjectDwgBit(bodyBuf) < bodyEnd;
        return bodyBuf->numRemainingBytes() > 0;
    };
    const auto bodyWithinBounds = [&]() {
        return objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd);
    };

    std::int32_t parsedFlags = 0;
    std::int32_t parsedMaxRegenThreads = 0;
    std::int32_t parsedUseLutPalette = 0;
    std::uint64_t parsedAlternateHighlight = 0;
    std::uint64_t parsedAlternateHighlightColor = 0;
    std::uint64_t parsedGeometryShaderUsage = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedFlags)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                   parsedMaxRegenThreads)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                  parsedUseLutPalette)
        || !readBitLongLongWithinBody(bodyBuf, version, bodyEnd,
                                      parsedAlternateHighlight)
        || !readBitLongLongWithinBody(bodyBuf, version, bodyEnd,
                                      parsedAlternateHighlightColor)
        || !readBitLongLongWithinBody(bodyBuf, version, bodyEnd,
                                      parsedGeometryShaderUsage)
        || !bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !bodyWithinBounds())
        return fail();

    std::int32_t parsedBlendingMode = 0;
    double parsedAntialiasingLevel = 0.0;
    double parsedValueBd2 = 0.0;
    if (bodyBytesRemaining()) {
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                   parsedBlendingMode))
            return fail();
        if (!bodyBuf->isGood() || !bodyWithinBounds())
            return fail();
    }
    if (bodyBytesRemaining()) {
        if (!readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                     parsedAntialiasingLevel)
            || !std::isfinite(parsedAntialiasingLevel))
            return fail();
        if (!bodyBuf->isGood() || !bodyWithinBounds())
            return fail();
    }
    if (bodyBytesRemaining()) {
        if (!readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                     parsedValueBd2)
            || !std::isfinite(parsedValueBd2))
            return fail();
        if (!bodyBuf->isGood() || !bodyWithinBounds())
            return fail();
    }

    dwgBuffer handleBuffer = *buf;
    seekObjectHandleStream(version, &handleBuffer, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, &handleBuffer,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle)
        || !handleBuffer.isGood())
        return fail();

    if (!bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    flags = parsedFlags;
    maxRegenThreads = parsedMaxRegenThreads;
    useLutPalette = parsedUseLutPalette;
    alternateHighlight = parsedAlternateHighlight;
    alternateHighlightColor = parsedAlternateHighlightColor;
    geometryShaderUsage = parsedGeometryShaderUsage;
    blendingMode = parsedBlendingMode;
    antialiasingLevel = parsedAntialiasingLevel;
    valueBd2 = parsedValueBd2;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_TvDeviceProperties::encodeDwg(DRW::Version version,
                                       dwgBufferW *buf, dwgBufferW *strBuf,
                                       dwgBufferW *handleBuf) const {
    if (buf == nullptr || version < DRW::AC1015
        || maxRegenThreads < 0
        || maxRegenThreads > std::numeric_limits<std::uint16_t>::max()
        || !std::isfinite(antialiasingLevel)
        || !std::isfinite(valueBd2)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1)
        return false;

    (void)strBuf;
    try {
        dwgBufferW stagedBody = *buf;
        const bool separateHandles = handleBuf != nullptr
            && handleBuf != buf && version > DRW::AC1014;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *handleBuf;
        dwgBufferW *hb = separateHandles ? &stagedHandles : &stagedBody;
        stagedBody.putBitLong(flags);
        stagedBody.putBitShort(static_cast<std::uint16_t>(maxRegenThreads));
        stagedBody.putBitLong(useLutPalette);
        stagedBody.putBitLongLong(alternateHighlight);
        stagedBody.putBitLongLong(alternateHighlightColor);
        stagedBody.putBitLongLong(geometryShaderUsage);
        stagedBody.putBitLong(blendingMode);
        stagedBody.putBitDouble(antialiasingLevel);
        stagedBody.putBitDouble(valueBd2);
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()), xDictFlag,
            &reactorHandles, xDictHandle);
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

bool DRW_CsacDocumentOptions::parseDwg(DRW::Version version,
                                       dwgBuffer *buf, std::uint32_t bs) {
    if (buf == nullptr) {
        reset();
        return false;
    }

    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    try {

    dwgBuffer stringBuffer = *buf;
    if (!DRW_TableEntry::parseDwg(version, buf, &stringBuffer, bs))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = stringBuffer;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();

    const auto bodyBytesRemaining = [version, bodyBuf, bodyEnd]() {
        if (version <= DRW::AC1018 || bodyEnd == 0)
            return false;
        return currentObjectDwgBit(bodyBuf) < bodyEnd;
    };
    std::int32_t parsedClassVersionValue = 0;
    std::int32_t parsedFlagsValue = 0;
    if (bodyBytesRemaining()
        && !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                  parsedClassVersionValue))
        return fail();
    if (bodyBytesRemaining()
        && !readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedFlagsValue))
        return fail();
    if (!bodyBuf->isGood() || !bodyStringBuf->isGood())
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *handleBuf, handleEndBit))
        return fail();
    seekObjectHandleStream(version, handleBuf, objSize,
                           /*includeLegacyObjectSize=*/true);

    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle,
                                    &parsedReactors, &parsedXDictHandle)
        || !handleBuf->isGood())
        return fail();

    classVersion = static_cast<std::uint32_t>(parsedClassVersionValue);
    flags = static_cast<std::uint32_t>(parsedFlagsValue);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    if (!bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !handleBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_ContextDataManager::parseDwg(DRW::Version version,
                                      dwgBuffer *buf, std::uint32_t bs) {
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
    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, stringBuf, bs))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = *stringBuf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();

    bool countReadOk = true;
    std::uint32_t remainingRecordBudget =
        static_cast<std::uint32_t>(kMaxAssocItems);
    const auto readCount = [&]() -> std::uint32_t {
        std::int32_t count = 0;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, count)
            || count < 0 || count > static_cast<std::int32_t>(kMaxAssocItems)) {
            countReadOk = false;
            return 0;
        }
        return static_cast<std::uint32_t>(count);
    };

    const std::uint32_t parsedSubManagerCount = readCount();
    if (!countReadOk || !buf->isGood()
        || parsedSubManagerCount > remainingRecordBudget)
        return fail();
    remainingRecordBudget -= parsedSubManagerCount;

    std::vector<DRW_ContextDataSubManager> parsedSubManagers;
    if (!DRW::reserve(parsedSubManagers,
                      static_cast<int>(parsedSubManagerCount)))
        return fail();
    for (std::uint32_t i = 0; i < parsedSubManagerCount; ++i) {
        const std::uint32_t entryCount = readCount();
        if (!countReadOk || !bodyBuf->isGood()
            || entryCount > remainingRecordBudget
            || !countFitsObjectBody(bodyStringBuf, version, stringEnd,
                                    static_cast<std::int32_t>(entryCount), 2u))
            return fail();
        remainingRecordBudget -= entryCount;

        DRW_ContextDataSubManager subManager;
        subManager.entryCount = entryCount;
        if (!DRW::reserve(subManager.entries, static_cast<int>(entryCount)))
            return fail();
        for (std::uint32_t j = 0; j < entryCount; ++j) {
            UTF8STRING text;
            if (!readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                              bodyEnd, stringEnd, text))
                return fail();
            subManager.entries.push_back({std::move(text), 0});
        }
        parsedSubManagers.push_back(std::move(subManager));
    }

    const std::uint64_t bodyBitOffset = currentObjectDwgBit(bodyBuf);
    const std::uint64_t stringBodyBitOffset = currentObjectDwgBit(bodyStringBuf);
    if (!bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(stringBodyBitOffset, stringEnd))
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *handleBuf, handleEndBit))
        return fail();
    seekObjectHandleStream(version, handleBuf, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle,
                                    &parsedReactors, &parsedXDictHandle))
        return fail();

    // The context-data tail is optional for compact/legacy records, but a
    // present tail contains one handle for the object context, every
    // sub-manager, and every entry. Stage it separately so a truncated final
    // handle cannot publish a partially decoded manager.
    dwgBuffer handleProbe = *handleBuf;
    const bool hasOptionalTail = currentObjectDwgBit(&handleProbe) < handleEndBit;
    const auto readOptionalHandle = [&] (std::uint32_t& value) {
        value = 0;
        if (!hasOptionalTail)
            return true;
        dwgHandle parsedHandle;
        if (!readBoundedObjectHandle(handleProbe, 0, false, parsedHandle,
                                     handleEndBit))
            return false;
        value = parsedHandle.ref;
        return true;
    };

    std::uint32_t parsedObjectContextHandle = 0;
    if (!readOptionalHandle(parsedObjectContextHandle))
        return fail();
    for (DRW_ContextDataSubManager& subManager : parsedSubManagers) {
        if (!readOptionalHandle(subManager.handle))
            return fail();
        for (DRW_ContextDataManagerEntry& entry : subManager.entries) {
            if (!readOptionalHandle(entry.itemHandle))
                return fail();
        }
    }
    *handleBuf = handleProbe;

    objectContextHandle = parsedObjectContextHandle;
    subManagerCount = parsedSubManagerCount;
    subManagers = std::move(parsedSubManagers);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return buf->isGood() && bodyBuf->isGood() && bodyStringBuf->isGood()
        && handleBuf->isGood()
        && objectBodyFitsSize(bodyBitOffset, bodyEnd)
        && objectBodyFitsSize(stringBodyBitOffset, stringEnd)
        ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_View::encodeDwg(DRW::Version version, dwgBufferW *buf,
                          dwgBufferW *strBuf, dwgBufferW *hdlBuf) const {
    if (buf == nullptr || !validatePayloadFields()
        || !drwHasEncodableDwgViewTwist(*this)
        || (version > DRW::AC1014 && !hasUCS
            && (baseUCS_ID != 0u || namedUCS_ID != 0u)))
        return false;
    std::uint8_t ambientMethod = 0u;
    std::uint8_t ambientFlags = 0u;
    std::uint16_t ambientIndex = 0u;
    UTF8STRING ambientColorNameEntry;
    UTF8STRING ambientColorBookName;
    if (version > DRW::AC1018) {
        if (!prepareDwgCmcColor(m_ambientColorCmc, m_ambientColor,
                                m_ambientColorRgb, m_ambientColorName,
                                ambientMethod, ambientIndex,
                                ambientColorNameEntry, ambientColorBookName,
                                ambientFlags))
            return false;
    } else if (!isDefaultAmbientColorProjection(
                   m_ambientColorCmc, m_ambientColor, m_ambientColorRgb,
                   m_ambientColorName)) {
        return false;
    }
    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
    dwgBufferW *const callerHandleDest =
        (hdlBuf != nullptr && version > DRW::AC1014)
            ? hdlBuf : callerBody;
    const bool separateStrings = callerStringDest != callerBody;
    const bool separateHandles = callerHandleDest != callerBody
        && callerHandleDest != callerStringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *callerBody;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;

        buf = &stagedBody;
        strBuf = separateStrings ? &stagedStrings : buf;
        hdlBuf = separateHandles ? &stagedHandles
            : callerHandleDest == callerStringDest && separateStrings
                ? &stagedStrings : buf;
        const std::int32_t reactorCount =
            static_cast<std::int32_t>(reactorHandles.size());
        dwgBufferW *sb = (strBuf && version > DRW::AC1018) ? strBuf : buf;
        dwgBufferW *hb = (hdlBuf && version > DRW::AC1014) ? hdlBuf : buf;

        sb->putVariableText(version, name);
        putTableEntryXrefFlags(version, *buf, flags);
        buf->putBitDouble(size.y);
        buf->putBitDouble(size.x);
        buf->put2RawDouble(center);
        buf->put3BitDouble(targetPoint);
        buf->put3BitDouble(viewDirectionFromTarget);
        buf->putBitDouble(twistAngle / ARAD);
        buf->putBitDouble(lensLen);
        buf->putBitDouble(frontClippingPlaneOffset);
        buf->putBitDouble(backClippingPlaneOffset);
        buf->putBit(static_cast<std::uint8_t>(viewMode & 1));
        buf->putBit(static_cast<std::uint8_t>((viewMode >> 1) & 1));
        buf->putBit(static_cast<std::uint8_t>((viewMode >> 2) & 1));
        // DWG stores the fourth view-mode bit inverted from DXF group 71 bit 4.
        buf->putBit(static_cast<std::uint8_t>((viewMode & 16) ? 0 : 1));
        if (version > DRW::AC1014) {
            buf->putRawChar8(static_cast<std::uint8_t>(renderMode));
            if (version > DRW::AC1018) {
                buf->putBit(static_cast<std::uint8_t>(
                    m_useDefaultLights ? 1 : 0));
                buf->putRawChar8(m_defaultLightingType);
                buf->putBitDouble(m_brightness);
                buf->putBitDouble(m_contrast);
                buf->putCmColorWithFlags(version, ambientMethod, ambientIndex,
                                         m_ambientColorRgb, ambientColorNameEntry,
                                         ambientColorBookName, ambientFlags, sb);
            }
        }
        buf->putBit(static_cast<std::uint8_t>(flags & 1));  // paper-space flag
        if (version > DRW::AC1014) {
            buf->putBit(static_cast<std::uint8_t>(hasUCS ? 1 : 0));
            if (hasUCS) {
                buf->put3BitDouble(ucsOrigin);
                buf->put3BitDouble(ucsXAxis);
                buf->put3BitDouble(ucsYAxis);
                buf->putBitDouble(ucsElevation);
                buf->putBitShort(static_cast<std::uint16_t>(ucsOrthoType));
            }
        }
        if (version > DRW::AC1018)
            buf->putBit(static_cast<std::uint8_t>(
                cameraPlottable ? 1 : 0));

        putCommonObjectHandlePrefix(hb, kViewControl, reactorCount, xDictFlag,
                                    &reactorHandles, xDictHandle);
        hb->putHandle(makeRefW(xrefBlockHandle.ref, DRW::DwgHardPointer));
        if (version > DRW::AC1018) {
            hb->putHandle(makeRefW(m_backgroundHandle, DRW::DwgSoftPointer));
            hb->putHandle(makeRefW(m_visualStyleHandle, DRW::DwgHardPointer));
            hb->putHandle(makeRefW(m_sunHandle, DRW::DwgHardOwnership));
        }
        if (version > DRW::AC1014 && hasUCS) {
            hb->putHandle(makeRefW(baseUCS_ID, DRW::DwgHardPointer));
            hb->putHandle(makeRefW(namedUCS_ID, DRW::DwgHardPointer));
        }
        if (version > DRW::AC1018)
            hb->putHandle(makeRefW(m_liveSectionHandle, DRW::DwgSoftPointer));

        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;
        callerBody->swap(stagedBody);
        if (separateStrings)
            callerStringDest->swap(stagedStrings);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_AppId::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           dwgBufferW *strBuf, dwgBufferW *hdlBuf) const {
    return encodeDwgForWriter(version, buf, strBuf, hdlBuf, false);
}

bool DRW_AppId::encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                    dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                                    bool typedNullReference) const {
    if (buf == nullptr || !validatePayloadFields())
        return false;
    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
    dwgBufferW *const callerHandleDest =
        (hdlBuf != nullptr && version > DRW::AC1014)
            ? hdlBuf : callerBody;
    const bool separateStrings = callerStringDest != callerBody;
    const bool separateHandles = callerHandleDest != callerBody
        && callerHandleDest != callerStringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *callerBody;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;

        buf = &stagedBody;
        strBuf = separateStrings ? &stagedStrings : buf;
        hdlBuf = separateHandles ? &stagedHandles
            : callerHandleDest == callerStringDest && separateStrings
                ? &stagedStrings : buf;
        dwgBufferW *sb = (strBuf && version > DRW::AC1018) ? strBuf : buf;
        dwgBufferW *hb = (hdlBuf && version > DRW::AC1014) ? hdlBuf : buf;
        const auto reactorCount =
            static_cast<std::int32_t>(reactorHandles.size());

        sb->putVariableText(version, name);
        putTableEntryXrefFlags(version, *buf, flags);
        buf->putRawChar8(unknown71);

        putCommonObjectHandlePrefix(hb, kAppIdControl, reactorCount,
                                    xDictFlag, &reactorHandles, xDictHandle,
                                    DRW::DwgSoftPointer, false,
                                    version == DRW::AC1015
                                        && typedNullReference);
        dwgHandle xref = makeNullHandleW();
        if (typedNullReference)
            xref.code = DRW::DwgHardPointer;
        hb->putHandle(xref);
        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;

        callerBody->swap(stagedBody);
        if (separateStrings)
            callerStringDest->swap(stagedStrings);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

//Early OBJECTS support: keep DWG import from failing on common non-graphical
//objects that do not affect LibreCAD's 2D model directly. These parsers read
//enough sample-validated metadata to preserve references without promoting
//metadata-tail uncertainty to a geometry read failure.
