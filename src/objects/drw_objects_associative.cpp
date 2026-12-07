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

using drw_detail::Kind;
using drw_detail::colorBookEntryName;
using drw_detail::currentObjectDwgBit;
using drw_detail::isAssociativeConstrainedArc;
using drw_detail::isAssociativeConstrainedBoundedLine;
using drw_detail::isAssociativeConstrainedCircle;
using drw_detail::isAssociativeConstrainedDatumLine;
using drw_detail::isAssociativeConstrainedImplicitPoint;
using drw_detail::isAssociativeConstrainedRigidSet;
using drw_detail::isAssociativeDistanceConstraint;
using drw_detail::isAssociativeHorizontalConstraint;
using drw_detail::isAssociativeRadiusDiameterConstraint;
using drw_detail::isAssociativeVerticalConstraint;
using drw_detail::isPlainAssociativeGeometricalConstraint;
using drw_detail::kMaxCadValueBytes;
using drw_detail::objectBodyDataEnd;
using drw_detail::objectBodyFitsSize;
using drw_detail::objectHandleStreamEndBit;
using drw_detail::prepareDwgCmcColor;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readBoundedObjectId;
using drw_detail::readCmColorWithinBounds;
using drw_detail::readObjectCommonHandles;
using drw_detail::readRawBytesWithinBody;
using drw_detail::readRawCharWithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;

namespace {

std::uint64_t proxyCurrentBit(const dwgBuffer& buffer) {
    return buffer.getPosition() * 8u + buffer.getBitPos();
}

std::uint64_t proxyEndBit(const dwgBuffer& buffer, std::uint32_t objSize) {
    if (objSize != 0)
        return objSize;
    return buffer.size() > std::numeric_limits<std::uint64_t>::max() / 8u
        ? std::numeric_limits<std::uint64_t>::max()
        : buffer.size() * 8u;
}

bool proxyObjectDataBounds(const dwgBuffer& stringBuffer,
                           DRW::Version version, std::uint32_t objSize,
                           std::uint64_t& bodyEndBit,
                           std::uint64_t& stringEndBit) {
    if (version <= DRW::AC1018 || objSize == 0) {
        bodyEndBit = proxyEndBit(stringBuffer, objSize);
        stringEndBit = bodyEndBit;
        return true;
    }

    std::uint64_t stringStartBit = 0;
    if (!stringBuffer.getR2007StringStreamBounds(
            objSize, stringStartBit, stringEndBit)
        || stringStartBit > stringEndBit || stringEndBit > objSize
        || proxyCurrentBit(stringBuffer) != stringStartBit) {
        return false;
    }
    bodyEndBit = stringStartBit;
    return true;
}

bool proxyHasBits(const dwgBuffer& buffer, std::uint64_t endBit,
                  std::uint64_t count) {
    const std::uint64_t current = proxyCurrentBit(buffer);
    return current <= endBit && count <= endBit - current;
}

// Proxy metadata fields are encoded as ordinary BL/B values with no presence
// marker.  The object-size boundary is therefore the only reliable optional
// field boundary; a prefix that promises bytes beyond it is malformed.
bool readProxyOptionalBitLong(dwgBuffer& buffer, std::uint64_t endBit,
                              bool& present, std::int32_t& value) {
    present = false;
    if (!proxyHasBits(buffer, endBit, 2))
        return true;

    const std::uint8_t prefix = buffer.get2Bits();
    if (!buffer.isGood())
        return false;
    if (prefix == 0) {
        if (!proxyHasBits(buffer, endBit, 32))
            return false;
        value = static_cast<std::int32_t>(buffer.getRawLong32());
    } else if (prefix == 1) {
        if (!proxyHasBits(buffer, endBit, 8))
            return false;
        value = static_cast<std::int32_t>(buffer.getRawChar8());
    } else if (prefix == 2) {
        value = 0;
    } else {
        return false; // ODA §2.3 reserves BITLONG selector 11.
    }
    present = buffer.isGood();
    return present;
}

bool copyProxyBitRange(const dwgBuffer& source, std::uint64_t startBit,
                       std::uint64_t endBit, std::vector<std::uint8_t>& data) {
    data.clear();
    if (endBit <= startBit)
        return true;
    if (endBit > proxyEndBit(source, 0))
        return false;

    const std::uint64_t startByte = startBit >> 3;
    const std::uint64_t bitCount = endBit - startBit;
    const std::uint64_t byteCount = bitCount / 8u
        + ((bitCount & 7u) != 0 ? 1u : 0u);
    const std::uint64_t sourceEndByte =
        (endBit >> 3) + ((endBit & 7u) != 0);
    const std::uint64_t sourceByteCount = sourceEndByte - startByte;
    if (sourceEndByte < startByte
        || sourceByteCount > std::numeric_limits<std::size_t>::max()
        || sourceByteCount
               > static_cast<std::uint64_t>(std::numeric_limits<int>::max())
        || byteCount > sourceByteCount
        || !DRW::resize(data, static_cast<int>(sourceByteCount)))
        return false;
    dwgBuffer copy = source;
    if (!copy.setPosition(startByte)
        || (startBit & 7u) != 0) {
        if ((startBit & 7u) == 0)
            return false;
        copy.setBitPos(static_cast<std::uint8_t>(startBit & 7u));
        if (!copy.isGood())
            return false;
    }
    if (data.empty())
        return true;
    if (!copy.getBytes(data.data(), data.size()) || !copy.isGood())
        return false;
    data.resize(static_cast<std::size_t>(byteCount));
    // The DWG bit range may end inside a byte shared with the following
    // stream. DXF proxy code 161 declares the significant bits; clear the
    // unused low bits instead of leaking adjacent DWG bits into group 310.
    if ((bitCount & 7u) != 0)
        data.back() &= static_cast<std::uint8_t>(
            0xFFu << (8u - (bitCount & 7u)));
    return true;
}

int proxyDxfCode(std::uint8_t handleCode) {
    // ODA DWG spec §2.13 / §20.4.90: proxy objids are typed handles.
    // Autodesk DXF reference: 330 soft pointer, 340 hard pointer,
    // 350 soft owner, 360 hard owner.
    switch (handleCode) {
    case 2:
        return 350;
    case 3:
        return 360;
    case 5:
        return 340;
    case 4:
    case 6:
    case 8:
    case 10:
    case 12:
        return 330;
    default:
        return 330;
    }
}

} // namespace

bool DRW_VbaProject::parseDwg(DRW::Version version, dwgBuffer *buf,
                              std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr || version < DRW::AC1015)
        return fail();

    try {
    reset();
    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, stringBuf, bs))
        return fail();

    dwgBuffer bodyBuff = *buf;
    dwgBuffer *bodyBuf = &bodyBuff;
    std::uint32_t bodyEnd = objSize;
    if (version > DRW::AC1018
        && !objectBodyDataEnd(version, stringBuf, objSize, bodyEnd))
        return fail();

    std::int32_t dataSize = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, dataSize)
        || dataSize < 0
        || static_cast<std::uint64_t>(dataSize) > dwgSafety::MaxBufferSize) {
        return fail();
    }

    std::vector<std::uint8_t> data;
    if (!DRW::resize(data, dataSize))
        return fail();
    if (!readRawBytesWithinBody(bodyBuf, version, bodyEnd, data.data(),
                                data.size()))
        return fail();

    dwgBuffer handleBuffer = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &handleBuffer, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuffer.isGood()
        || !readObjectCommonHandles(&handleBuffer, version, handle, numReactors,
                                    xDictFlag, &parsedParentHandle,
                                    &parsedReactors, &parsedXDictHandle,
                                    handleEndBit)
        || !bodyBuf->isGood() || !stringBuf->isGood()
        || !handleBuffer.isGood())
        return fail();

    m_dataSize = static_cast<std::uint32_t>(data.size());
    m_data = std::move(data);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_VbaProject::encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf,
                               dwgBufferW *handleBuf) const {
    if (buf == nullptr || version < DRW::AC1015
        || m_data.size() > dwgSafety::MaxBufferSize
        || m_dataSize != m_data.size()
        || !dwgSafety::validReactorCount(numReactors)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1) {
        return false;
    }

    DRW_UNUSED(strBuf);
    try {
        dwgBufferW *const callerBody = buf;
        dwgBufferW *const callerHandleDest =
            handleBuf != nullptr && version > DRW::AC1014
                ? handleBuf : callerBody;
        const bool separateHandles = callerHandleDest != callerBody;
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        dwgBufferW *hb = separateHandles ? &stagedHandles : buf;
        buf->putBitLong(static_cast<std::int32_t>(m_dataSize));
        if (!m_data.empty())
            buf->putBytes(m_data.data(), m_data.size());
        putCommonObjectHandlePrefix(hb,
                                    static_cast<std::uint32_t>(parentHandle),
                                    numReactors, xDictFlag, &reactorHandles,
                                    xDictHandle);
        if (!buf->isGood() || !hb->isGood())
            return false;
        callerBody->swap(stagedBody);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_ProxyObject::parseDwg(DRW::Version version, dwgBuffer *buf,
                               std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr || version < DRW::AC1015)
        return fail();

    try {
    reset();
    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, stringBuf, bs))
        return fail();

    std::uint64_t dataEndBit = 0;
    std::uint64_t stringEndBit = 0;
    if (objSize == 0
        || !proxyObjectDataBounds(*stringBuf, version, objSize,
                                  dataEndBit, stringEndBit)
        || dataEndBit > proxyEndBit(*buf, 0))
        return fail();

    bool present = false;
    std::int32_t value = 0;
    if (!readProxyOptionalBitLong(*buf, dataEndBit, present, value))
        return fail();
    if (present) {
        // DXF group 90 is the fixed internal DWG object typecode (0x1F3 for
        // ACAD_PROXY_OBJECT); the DWG object's class ID is serialized here
        // and maps to DXF group 91.
        m_hasProxyClassId = true;
        m_proxyClassId = value;
    }
    m_hasProxyCarrierId = true;
    m_proxyCarrierId = kDwgType;

    if (version >= DRW::AC1018 && proxyHasBits(*stringBuf, stringEndBit, 2)) {
        if (dataEndBit > std::numeric_limits<std::uint32_t>::max()
            || stringEndBit > std::numeric_limits<std::uint32_t>::max()
            || !readVariableTextWithinBounds(
                buf, stringBuf, version, static_cast<std::uint32_t>(dataEndBit),
                static_cast<std::uint32_t>(stringEndBit), m_proxySubclass))
            return fail();
    }

    if (version >= DRW::AC1032) {
        bool hasDwgVersion = false;
        bool hasMaintenanceVersion = false;
        std::int32_t dwgVersion = 0;
        std::int32_t maintenanceVersion = 0;
        if (!readProxyOptionalBitLong(*buf, dataEndBit, hasDwgVersion,
                                      dwgVersion)
            || !readProxyOptionalBitLong(*buf, dataEndBit,
                                         hasMaintenanceVersion,
                                         maintenanceVersion)) {
            return fail();
        }
        if (hasDwgVersion || hasMaintenanceVersion) {
            m_hasProxyDrawingFormat = true;
            m_proxyDwgVersion = static_cast<std::uint16_t>(dwgVersion);
            m_proxyMaintenanceVersion =
                static_cast<std::uint16_t>(maintenanceVersion);
            m_proxyDrawingFormat =
                (static_cast<std::uint32_t>(m_proxyMaintenanceVersion) << 16u)
                | static_cast<std::uint16_t>(m_proxyDwgVersion);
        }
    } else {
        if (!readProxyOptionalBitLong(*buf, dataEndBit, present, value))
            return fail();
        if (present) {
            m_hasProxyDrawingFormat = true;
            m_proxyDrawingFormat = static_cast<std::uint32_t>(value);
            m_proxyDwgVersion = static_cast<std::uint16_t>(value);
            m_proxyMaintenanceVersion =
                static_cast<std::uint16_t>(static_cast<std::uint32_t>(value)
                                           >> 16u);
        }
    }

    if (version >= DRW::AC1015 && proxyHasBits(*buf, dataEndBit, 1)) {
        if (dataEndBit > std::numeric_limits<std::uint32_t>::max()
            || !readBitWithinBody(buf, version,
                                  static_cast<std::uint32_t>(dataEndBit),
                                  m_fromDxf))
            return fail();
        m_hasFromDxf = true;
    }

    const std::uint64_t payloadStartBit = proxyCurrentBit(*buf);
    if (payloadStartBit > dataEndBit
        || !copyProxyBitRange(*buf, payloadStartBit, dataEndBit,
                              m_objectData))
        return fail();
    m_objectDataBitSize = static_cast<std::uint32_t>(dataEndBit
                                                     - payloadStartBit);
    m_hasObjectDataBitSize = true;

    dwgBuffer handleBuffer = *buf;
    seekObjectHandleStream(version, &handleBuffer, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs,
                                  handleEndBit))
        return fail();
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuffer.isGood()
        || !readObjectCommonHandles(&handleBuffer, version, handle, numReactors,
                                    xDictFlag, &parsedParentHandle,
                                    &parsedReactors, &parsedXDictHandle,
                                    handleEndBit))
        return fail();

    dwgBuffer objectIdBuffer = handleBuffer.forkIndependent();
    std::vector<DRW_ProxyObjectIdRef> parsedObjectIdRefs;
    while (proxyHasBits(objectIdBuffer, handleEndBit, 8)) {
        dwgHandle rawHandle;
        dwgHandle resolvedHandle;
        if (!readBoundedObjectId(objectIdBuffer, handleEndBit, handle,
                                 rawHandle, resolvedHandle))
            return fail();
        if (rawHandle.code == 0 && rawHandle.ref64 == 0)
            break;

        DRW_ProxyObjectIdRef ref;
        ref.m_dxfCode = proxyDxfCode(rawHandle.code);
        ref.m_handleCode = rawHandle.code;
        ref.m_handle = resolvedHandle.ref64;
        ref.m_rawHandle = rawHandle.ref64;
        parsedObjectIdRefs.push_back(ref);
    }
    if (!objectIdBuffer.isGood())
        return fail();
    handleBuffer = objectIdBuffer;

    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    m_objectIdRefs = std::move(parsedObjectIdRefs);
    return buf->isGood() && stringBuf->isGood() && handleBuffer.isGood()
        ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_Sun::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 90:
        m_classVersion = reader->getInt32();
        break;
    case 290:
        m_isOn = reader->getBool();
        break;
    case 63:
        // Preserve a separately supplied group 421 regardless of tag order;
        // typed DXF output must continue to reject this unqualified field.
        m_color = reader->getInt32();
        m_colorCmc = DRW_DwgCmcColorMetadata{};
        m_colorName.clear();
        break;
    case 421:
        m_color24 = reader->getInt32();  // 24-bit true color (optional)
        m_colorCmc = DRW_DwgCmcColorMetadata{};
        m_colorName.clear();
        break;
    case 40:
        m_intensity = reader->getDouble();
        break;
    case 291:
        m_hasShadow = reader->getBool();
        break;
    case 91:
        m_julianDay = reader->getInt32();
        break;
    case 92:
        m_milliseconds = reader->getInt32();
        break;
    case 292:
        m_isDaylightSavings = reader->getBool();
        break;
    case 70:
        m_shadowType = reader->getInt32();
        break;
    case 71:
        m_shadowMapSize = reader->getInt32();
        break;
    case 280:
        m_shadowSoftness = reader->getInt32();
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_Sun::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    if (!DRW_TableEntry::parseDwg(version, buf, sBuf, bs))
        return fail();
    DRW_DBG("\n***************************** parsing SUN *******************************\n");

    dwgBuffer bodyBuff = *buf;
    dwgBuffer bodyStringBuff = *sBuf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuff : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuff : sBuf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuff, objSize, bodyEnd, stringEnd))
        return fail();
    dwgBuffer hBuff = *buf;
    std::int32_t classVersion = 0;
    bool isOn = false;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, classVersion)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, isOn))
        return fail();

    std::int32_t color24 = -1;
    bool hasRgbColor = false;
    std::uint8_t colorMethod = 0u;
    std::uint8_t colorFlags = 0u;
    std::uint16_t colorRawIndex = 0u;
    UTF8STRING colorName;
    UTF8STRING colorBookName;
    dwgBuffer* colorStringBuf = bodyStringBuf;
    std::uint32_t color = 0;
    if (!readCmColorWithinBounds(bodyBuf, colorStringBuf, version, bodyEnd,
                                 stringEnd, color, &color24, &colorName,
                                 &colorBookName, &hasRgbColor,
                                 &colorMethod, &colorFlags,
                                 &colorRawIndex))
        return fail();

    double intensity = 0.0;
    bool hasShadow = false;
    std::int32_t julianDay = 0;
    std::int32_t milliseconds = 0;
    bool isDaylightSavings = false;
    std::int32_t shadowType = 0;
    std::int32_t shadowMapSize = 0;
    std::uint8_t shadowSoftness = 0;
    if (!readBitDoubleWithinBody(bodyBuf, version, bodyEnd, intensity)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, hasShadow)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd, julianDay)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd, milliseconds)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, isDaylightSavings)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd, shadowType)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd, shadowMapSize)
        || !readRawCharWithinBody(bodyBuf, version, bodyEnd, shadowSoftness))
        return fail();

    const std::uint64_t bodyBitOffset = currentObjectDwgBit(bodyBuf);
    if (!bodyBuf->isGood() || !sBuf->isGood()
        || classVersion < 0 || classVersion > 10
        || shadowType < 0 || shadowType > 2 || shadowMapSize > 3968
        || !std::isfinite(intensity)
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    if (version <= DRW::AC1018 && objSize == 0)
        hBuff = *bodyBuf;
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuff.isGood()
        || !readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();

    if (!hBuff.isGood())
        return fail();

    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    m_classVersion = static_cast<std::uint32_t>(classVersion);
    m_isOn = isOn;
    m_color = color;
    m_color24 = hasRgbColor ? color24 : -1;
    m_colorCmc.present = version >= DRW::AC1018;
    m_colorCmc.method = colorMethod;
    m_colorCmc.flags = colorFlags;
    m_colorCmc.rawIndex = colorRawIndex;
    m_colorCmc.colorName = std::move(colorName);
    m_colorCmc.bookName = std::move(colorBookName);
    m_colorName = colorBookEntryName(m_colorCmc.bookName,
                                     m_colorCmc.colorName,
                                     !m_colorCmc.bookName.empty());
    m_intensity = intensity;
    m_hasShadow = hasShadow;
    m_julianDay = julianDay;
    m_milliseconds = milliseconds;
    m_isDaylightSavings = isDaylightSavings;
    m_shadowType = static_cast<std::uint32_t>(shadowType);
    m_shadowMapSize = shadowMapSize;
    m_shadowSoftness = shadowSoftness;

    DRW_DBG("SUN on: "); DRW_DBG(m_isOn ? 1 : 0); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_Sun::encodeDwg(DRW::Version version, dwgBufferW *buf,
                        dwgBufferW *handleBuf,
                        dwgBufferW *strBuf) const {
    if (buf == nullptr || version < DRW::AC1021
        || m_classVersion > 10 || m_shadowType > 2
        || m_shadowMapSize > 3968
        || !std::isfinite(m_intensity)
        || m_color > std::numeric_limits<std::uint16_t>::max()
        || m_color24 < -1 || m_color24 > 0x00FFFFFF
        || m_colorName.size() > kMaxCadValueBytes
        || m_colorCmc.colorName.size() > kMaxCadValueBytes
        || m_colorCmc.bookName.size() > kMaxCadValueBytes
        || !dwgSafety::validReactorCount(reactorCount())
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;

    try {
        std::uint8_t colorMethod = 0u;
        std::uint8_t colorFlags = 0u;
        std::uint16_t colorIndex = 0u;
        UTF8STRING colorName;
        UTF8STRING colorBookName;
        if (!prepareDwgCmcColor(m_colorCmc, m_color, m_color24,
                                m_colorName, colorMethod, colorIndex,
                                colorName, colorBookName, colorFlags))
            return false;
        dwgBufferW *const stringDest = strBuf ? strBuf : buf;
        if (colorFlags != 0u && (version > DRW::AC1018)
            && (strBuf == nullptr || stringDest == buf))
            return false;

        dwgBufferW *const handleDest =
            (handleBuf != nullptr && version > DRW::AC1018)
                ? handleBuf : buf;
        const bool separateStrings = stringDest != buf;
        const bool separateHandles =
            handleDest != buf && handleDest != stringDest;
        dwgBufferW stagedBody;
        dwgBufferW stagedStrings;
        dwgBufferW stagedHandles;
        stagedBody = *buf;
        if (separateStrings)
            stagedStrings = *stringDest;
        if (separateHandles)
            stagedHandles = *handleDest;

        dwgBufferW *const bodyOut = &stagedBody;
        dwgBufferW *const stringOut = separateStrings
            ? &stagedStrings : bodyOut;
        dwgBufferW *const handleOut = handleDest == buf ? bodyOut
            : handleDest == stringDest ? stringOut : &stagedHandles;
        bodyOut->putBitLong(static_cast<std::int32_t>(m_classVersion));
        bodyOut->putBit(m_isOn ? 1 : 0);
        bodyOut->putCmColorWithFlags(
            version, colorMethod, colorIndex, m_color24,
            colorName, colorBookName, colorFlags, stringOut);
        bodyOut->putBitDouble(m_intensity);
        bodyOut->putBit(m_hasShadow ? 1 : 0);
        bodyOut->putBitLong(m_julianDay);
        bodyOut->putBitLong(m_milliseconds);
        bodyOut->putBit(m_isDaylightSavings ? 1 : 0);
        bodyOut->putBitLong(static_cast<std::int32_t>(m_shadowType));
        bodyOut->putBitShort(static_cast<std::int16_t>(m_shadowMapSize));
        bodyOut->putRawChar8(m_shadowSoftness);

        putCommonObjectHandlePrefix(
            handleOut, static_cast<std::uint32_t>(parentHandle),
            reactorCount(), extensionDictionaryFlag(), &reactorHandles,
            xDictHandle);
        if (!bodyOut->isGood() || !stringOut->isGood()
            || !handleOut->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateStrings)
            stringDest->swap(stagedStrings);
        if (separateHandles)
            handleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

void DRW_AssociativeObject::reset() {
    DRW_TableEntry::reset();
    tType = DRW::ASSOCIATIVEOBJECT;
    m_classVersion = 0;
    m_dependencyBodyVersion = 0;
    m_dimBaseVersion = 0;
    m_dimensionDependencyBodyParsed = false;
    m_constraintGroupBodyParsed = false;
    m_constraintGroupVersion = 0;
    m_constraintGroupFlag = false;
    m_constraintWorkplane = {};
    m_constraintGroupReference = 0;
    m_constraintActionCount = 0;
    m_constraintActionsParsed = false;
    m_constraintActions.clear();
    m_constraintNextNodeIdRead = false;
    m_constraintNextNodeId = 0;
    m_constraintNodeCount = 0;
    m_constraintNodesParsed = false;
    m_constraintNodes.clear();
    m_constraintNodes.clear();
    m_geometryStatus = 0;
    m_owningNetworkHandle = 0;
    m_actionBodyHandle = 0;
    m_actionIndex = 0;
    m_maxDependencyIndex = 0;
    m_dependencies.clear();
    m_actions.clear();
    m_ownedParams.clear();
    m_ownedActions.clear();
    m_networkVersion = 0;
    m_networkActionIndex = 0;
    m_actionPrefixParsed = false;
    m_networkFieldsParsed = false;
    m_geomDependencyFieldsParsed = false;
    m_geomClassVersion = 0;
    m_geomEnabled = false;
    m_geomPersistentSubentityClassName.clear();
    m_geomPersistentSubentityFieldsParsed = false;
    m_geomPersistentSubentityClassVersion = 0;
    m_geomPersistentSubentityIndex1 = 0;
    m_geomPersistentSubentityIndex2 = 0;
    m_geomDependentOnCompoundObject = false;
    m_associativeVariableFieldsParsed = false;
    m_associativeVariableWireComplete = false;
    m_variableOwnedDependenciesParsed = false;
    m_variableOwnedDependencies.clear();
    m_variableSuffixMarkerPresent = false;
    m_variableSuffixMarker = 0;
    m_variableClassVersion = 0;
    m_variableName.clear();
    m_variableExpression.clear();
    m_variableEvaluator.clear();
    m_variableDescription.clear();
    m_variableValueParsed = false;
    m_variableValueCode = 0;
    m_variableValueKind = DRW_AssociativeObject::EvalVariantKind::Missing;
    m_variableValueReal = 0.0;
    m_variableValueInt32 = 0;
    m_variableHasT78 = false;
    m_variableT78.clear();
    m_variableB290 = false;
    m_dxfVariableNameBytes = 0u;
    m_dxfVariableExpressionBytes = 0u;
    m_dxfVariableEvaluatorBytes = 0u;
    m_dxfVariableDescriptionBytes = 0u;
    m_dxfVariableT78Bytes = 0u;
    m_dxfDependencyNameBytes = 0u;
    m_dxfValueDependencyNameBytes = 0u;
    m_persistentSubentityCount = 0;
    m_persistentSubentityHandles.clear();
    m_persistentUnknown0 = 0;
    m_persistentUnknown2 = 0;
    m_persistentAssocStepCount = 0;
    m_persistentAssocSubentityCount = 0;
    m_persistentSteps.clear();
    m_persistentSubentityIds.clear();
    m_valueParamCount = 0;
    m_ownedParamPrefixCount = 0;
    m_valueParamsParsed = false;
    m_actionParamPrefixParsed = false;
    m_singleDependencyActionParamParsed = false;
    m_compoundActionParamParsed = false;
    m_dependencyHandle = 0;
    m_readDependencyHandle = 0;
    m_writeDependencyHandle = 0;
    m_dependencyFieldsParsed = false;
    m_dependencyWireComplete = false;
    m_valueDependencyFieldsParsed = false;
    m_valueDependencyClassVersion = 0;
    m_valueDependencyName.clear();
    m_valueDependencyValueCode = 0;
    m_valueDependencyValueKind = EvalVariantKind::Missing;
    m_valueDependencyValueReal = 0.0;
    m_valueDependencyValueInt32 = 0;
    m_dependencyIsRead = false;
    m_dependencyIsWrite = false;
    m_dependencyIsAttachedToObject = false;
    m_dependencyIsDelegatingToOwningAction = false;
    m_dependencyOrder = 0;
    m_dependencyNamePresent = false;
    m_dependencyName.clear();
    m_dependencyNodeHandle = 0;
    m_dependencyBodyHandle = 0;
    m_dependencyBodyId = 0;
    m_rNodeHandle = 0;
    m_dNodeHandle = 0;
    m_status = 0;
    m_osnapMode = 0;
    m_parameter = 0.0;
    m_point = DRW_Coord();
    m_prefixStatuses.clear();
    m_dxfPersistentSubentityBody = false;
    m_dxfAssociativeGeomSubclass = 0;
    m_dxfAssociativeActionSubclass = false;
    m_dxfAssociativeNetworkSubclass = false;
    m_dxfAssociativeVariableSubclass = false;
    m_dxfAssociativeDependencySubclass = false;
    m_dxfAssociativeActionIntIndex = 0;
    m_dxfAssociativeActionOwnerSeen = false;
    m_dxfAssociativeActionBodySeen = false;
    m_dxfAssociativeActionUnexpectedField = false;
    m_dxfAssociativeActionDependencyCount = -1;
    m_dxfAssociativeNetworkIntIndex = 0;
    m_dxfAssociativeNetworkActionCount = -1;
    m_dxfAssociativeNetworkOwnedActionCount = -1;
    m_dxfAssociativeNetworkUnexpectedField = false;
    m_dxfAssociativeVariableStringIndex = 0;
    m_dxfAssociativeVariableClassVersionSeen = false;
    m_dxfAssociativeVariableDiscriminatorSeen = false;
    m_dxfAssociativeVariableBoolIndex = 0;
    m_dxfAssociativeVariableUnexpectedField = false;
    m_dxfAssociativeConstraintGroupSubclass = false;
    m_dxfConstraintGroupStage = 0u;
    m_dxfConstraintGroupActionsRemaining = 0u;
    m_dxfConstraintGroupNodesRemaining = 0u;
    m_dxfConstraintGroupConnectionsRemaining = 0u;
    m_dxfConstraintGroupPointIndex = 0u;
    m_dxfConstraintGroupPointTarget = 0u;
    m_dxfConstraintGroupPointBaseCode = 10;
    m_dxfConstraintGroupPointAfterStage = 0u;
    m_dxfConstraintNode = {};
    m_dxfConstraintGroupUnexpectedField = false;
    m_dxfAssociativeDependencyIntIndex = 0;
    m_dxfAssociativeDependencyBoolIndex = 0;
    m_dxfAssociativeDependencyHandleIndex = 0;
    m_dxfAssociativeDependencyNameSeen = false;
    m_dxfAssociativeDependencyBodyHandleSeen = false;
    m_dxfAssociativeDependencyUnexpectedField = false;
    m_dxfAssociativeDimDependencyBodyStage = 0u;
    m_dxfAssociativeDimDependencyBodyUnexpectedField = false;
    m_dxfAssociativeValueDependencySubclass = false;
    m_dxfAssociativeValueDependencyIntIndex = 0u;
    m_dxfAssociativeValueDependencyNameSeen = false;
    m_dxfAssociativeValueDependencyValueSeen = false;
    m_dxfAssociativeValueDependencyUnexpectedField = false;
    m_dxfGeomClassVersionPresent = false;
    m_dxfGeomEnabledPresent = false;
    m_dxfGeomSubentityClassNamePresent = false;
    m_dxfGeomSubentityTailCount = 0u;
    m_dxfGeomSubentityUnexpectedField = false;
    m_dxfGeomDependentOnCompoundObjectPresent = false;
}

bool DRW_AssociativeObject::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    constexpr std::int32_t kMaxAssociativeDxfReferences = 100000;
    const auto updateGeomFieldStatus = [this]() {
        const bool edgeSubentity =
            m_geomPersistentSubentityClassName
                == "AcDbAssocEdgePersSubentId";
        const bool subentityTailComplete = edgeSubentity
            ? m_dxfGeomSubentityTailCount == 3u
            : m_dxfGeomSubentityTailCount == 0u;
        m_geomDependencyFieldsParsed = m_dxfGeomClassVersionPresent
            && m_dxfGeomEnabledPresent
            && m_dxfGeomSubentityClassNamePresent
            && m_dxfGeomDependentOnCompoundObjectPresent
            && subentityTailComplete
            && !m_dxfGeomSubentityUnexpectedField;
        m_geomPersistentSubentityFieldsParsed = edgeSubentity
            && subentityTailComplete
            && !m_dxfGeomSubentityUnexpectedField;
        if (m_geomDependencyFieldsParsed)
            m_dependencyWireComplete = m_dependencyFieldsParsed;
    };
    const auto updateAssociativeActionPrefixStatus = [this]() {
        m_actionPrefixParsed =
            m_dxfAssociativeActionIntIndex == 5u
            && m_dxfAssociativeActionOwnerSeen
            && m_dxfAssociativeActionBodySeen
            && !m_dxfAssociativeActionUnexpectedField
            && m_dxfAssociativeActionDependencyCount == 0
            && m_dependencies.empty();
    };
    const auto updateAssociativeNetworkStatus = [this,
            &updateAssociativeActionPrefixStatus]() {
        updateAssociativeActionPrefixStatus();
        const bool networkCountsComplete =
            m_dxfAssociativeNetworkIntIndex == 4u
            && !m_dxfAssociativeNetworkUnexpectedField
            && m_dxfAssociativeNetworkActionCount >= 0
            && m_dxfAssociativeNetworkOwnedActionCount >= 0
            && m_actions.size() == static_cast<std::size_t>(
                m_dxfAssociativeNetworkActionCount)
            && m_ownedActions.size() == static_cast<std::size_t>(
                m_dxfAssociativeNetworkOwnedActionCount);
        m_networkFieldsParsed = m_actionPrefixParsed && networkCountsComplete;
    };
    const auto updateAssociativeDependencyStatus = [this]() {
        const bool nameStateComplete = m_dependencyNamePresent
            ? m_dxfAssociativeDependencyNameSeen
            : !m_dxfAssociativeDependencyNameSeen
                && m_dependencyName.empty();
        m_dependencyFieldsParsed =
            !m_dxfAssociativeDependencyUnexpectedField
            && m_dxfAssociativeDependencyIntIndex == 4u
            && m_dxfAssociativeDependencyBoolIndex == 5u
            && m_dxfAssociativeDependencyHandleIndex == 3u
            && m_dxfAssociativeDependencyBodyHandleSeen
            && nameStateComplete;
        if (m_recordName == "ACDBASSOCDEPENDENCY")
            m_dependencyWireComplete = m_dependencyFieldsParsed;
    };
    const auto updateAssociativeValueDependencyStatus = [this]() {
        const bool valueValid =
            m_valueDependencyValueCode == 40
                ? m_valueDependencyValueKind == EvalVariantKind::Real
                    && std::isfinite(m_valueDependencyValueReal)
                : m_valueDependencyValueCode == 90
                    && m_valueDependencyValueKind == EvalVariantKind::Int32;
        m_valueDependencyFieldsParsed =
            !m_dxfAssociativeValueDependencyUnexpectedField
            && m_dxfAssociativeValueDependencyIntIndex >= 1u
            && m_dxfAssociativeValueDependencyNameSeen
            && m_dxfAssociativeValueDependencyValueSeen
            && m_valueDependencyClassVersion == 0
            && valueValid;
        m_dependencyWireComplete = m_dependencyFieldsParsed
            && m_valueDependencyFieldsParsed;
    };
    if (code == 100) {
        const std::string_view subclass = reader->getStringView();
        const bool dimensionDependencyBody =
            m_recordName == "ACDBASSOCDIMDEPENDENCYBODY"
            || m_recordName == "ASSOCDIMDEPENDENCYBODY";
        if (dimensionDependencyBody) {
            if (m_dxfAssociativeDimDependencyBodyStage == 0u
                && subclass == "AcDbAssocDependencyBody") {
                m_dependencyBodyVersion = 0u;
                m_dimBaseVersion = 0u;
                m_classVersion = 0u;
                name.clear();
                m_dimensionDependencyBodyParsed = false;
                m_dxfAssociativeDimDependencyBodyStage = 1u;
            } else if (m_dxfAssociativeDimDependencyBodyStage == 2u
                       && subclass
                           == "AcDbImpAssocDimDependencyBodyBase") {
                m_dxfAssociativeDimDependencyBodyStage = 3u;
            } else if (m_dxfAssociativeDimDependencyBodyStage == 5u
                       && subclass == "AcDbAssocDimDependencyBody") {
                m_dxfAssociativeDimDependencyBodyStage = 6u;
            } else {
                m_dxfAssociativeDimDependencyBodyUnexpectedField = true;
                m_dimensionDependencyBodyParsed = false;
            }
            return true;
        }
        m_dxfAssociativeActionSubclass = false;
        m_dxfAssociativeNetworkSubclass = false;
        m_dxfAssociativeVariableSubclass = false;
        m_dxfAssociativeDependencySubclass = false;
        m_dxfAssociativeValueDependencySubclass = false;
        m_dxfAssociativeConstraintGroupSubclass = false;
        m_dxfAssociativeGeomSubclass = 0;
        m_dxfPersistentSubentityBody = false;
        if (subclass == "AcDbAssocAction") {
            m_dxfAssociativeActionSubclass = true;
            m_dxfAssociativeActionIntIndex = 0;
            m_dxfAssociativeActionOwnerSeen = false;
            m_dxfAssociativeActionBodySeen = false;
            m_dxfAssociativeActionUnexpectedField = false;
            m_dxfAssociativeActionDependencyCount = -1;
            m_dependencies.clear();
                m_actionPrefixParsed = false;
                m_networkFieldsParsed = false;
            return true;
        }
        if (subclass == "AcDbAssocNetwork") {
            m_dxfAssociativeNetworkSubclass = true;
            m_dxfAssociativeNetworkIntIndex = 0;
            m_dxfAssociativeNetworkActionCount = -1;
            m_dxfAssociativeNetworkOwnedActionCount = -1;
            m_dxfAssociativeNetworkUnexpectedField = false;
            m_actions.clear();
            m_ownedActions.clear();
            m_networkFieldsParsed = false;
            return true;
        }
        if (subclass == "AcDbAssocVariable") {
            m_dxfAssociativeVariableSubclass = true;
            m_dxfAssociativeVariableStringIndex = 0;
            m_dxfAssociativeVariableClassVersionSeen = false;
            m_dxfAssociativeVariableDiscriminatorSeen = false;
            m_dxfAssociativeVariableBoolIndex = 0;
            m_dxfAssociativeVariableUnexpectedField = false;
            m_associativeVariableFieldsParsed = false;
            m_variableValueParsed = false;
            m_variableValueKind = EvalVariantKind::Missing;
            m_variableValueCode = 0;
            return true;
        }
        if (subclass == "AcDbAssoc2dConstraintGroup") {
            m_dxfAssociativeConstraintGroupSubclass = true;
            m_dxfConstraintGroupStage = 1u;
            m_dxfConstraintGroupActionsRemaining = 0u;
            m_dxfConstraintGroupNodesRemaining = 0u;
            m_dxfConstraintGroupConnectionsRemaining = 0u;
            m_dxfConstraintGroupPointIndex = 0u;
            m_dxfConstraintGroupPointTarget = 0u;
            m_dxfConstraintGroupPointBaseCode = 10;
            m_dxfConstraintGroupPointAfterStage = 0u;
            m_dxfConstraintGroupUnexpectedField = false;
            m_constraintGroupBodyParsed = false;
            m_constraintActionsParsed = false;
            m_constraintActions.clear();
            m_constraintNodesParsed = false;
            m_constraintNodes.clear();
            return true;
        }
        if (subclass == "AcDbAssocDependency") {
            m_dxfAssociativeDependencySubclass = true;
            m_dxfAssociativeDependencyIntIndex = 0u;
            m_dxfAssociativeDependencyBoolIndex = 0u;
            m_dxfAssociativeDependencyHandleIndex = 0u;
            m_dxfAssociativeDependencyNameSeen = false;
            m_dxfAssociativeDependencyBodyHandleSeen = false;
            m_dxfAssociativeDependencyUnexpectedField = false;
            m_dependencyFieldsParsed = false;
            m_dependencyWireComplete = false;
            m_dependencyName.clear();
            m_dependencyNamePresent = false;
            return true;
        }
        if (subclass == "AcDbAssocValueDependency") {
            m_dxfAssociativeValueDependencySubclass = true;
            m_dxfAssociativeValueDependencyIntIndex = 0u;
            m_dxfAssociativeValueDependencyNameSeen = false;
            m_dxfAssociativeValueDependencyValueSeen = false;
            m_dxfAssociativeValueDependencyUnexpectedField = false;
            m_valueDependencyFieldsParsed = false;
            m_dependencyWireComplete = false;
            m_valueDependencyClassVersion = 0;
            m_valueDependencyName.clear();
            m_valueDependencyValueCode = 0;
            m_valueDependencyValueKind = EvalVariantKind::Missing;
            m_valueDependencyValueReal = 0.0;
            m_valueDependencyValueInt32 = 0;
            return true;
        }
        if (subclass == "AcDbAssocGeomDependency") {
            m_dxfAssociativeGeomSubclass = 1;
            m_dxfPersistentSubentityBody = false;
            return true;
        }
        if (subclass == "AcDbAssocPersSubentId") {
            m_dxfAssociativeGeomSubclass = 2;
            m_dxfPersistentSubentityBody = false;
            m_dxfGeomSubentityTailCount = 0u;
            m_dxfGeomSubentityUnexpectedField = false;
            m_geomPersistentSubentityFieldsParsed = false;
            m_geomPersistentSubentityClassVersion = 0;
            m_geomPersistentSubentityIndex1 = 0;
            m_geomPersistentSubentityIndex2 = 0;
            return true;
        }
        if (subclass == "AcDbPersSubentManager") {
            m_dxfPersistentSubentityBody = true;
            return true;
        }
        return true;
    }
    if ((m_recordName == "ACDBASSOCDIMDEPENDENCYBODY"
         || m_recordName == "ASSOCDIMDEPENDENCYBODY")
        && m_dxfAssociativeDimDependencyBodyStage != 0u) {
        if (m_dxfAssociativeDimDependencyBodyUnexpectedField)
            return true;
        if (code == 90) {
            const std::int32_t value = reader->getInt32();
            if (value < 0
                || value > std::numeric_limits<std::uint16_t>::max()) {
                m_dxfAssociativeDimDependencyBodyUnexpectedField = true;
                m_dimensionDependencyBodyParsed = false;
                return true;
            }
            switch (m_dxfAssociativeDimDependencyBodyStage) {
            case 1u:
                m_dependencyBodyVersion = static_cast<std::uint16_t>(value);
                m_dxfAssociativeDimDependencyBodyStage = 2u;
                break;
            case 3u:
                m_dimBaseVersion = static_cast<std::uint16_t>(value);
                m_dxfAssociativeDimDependencyBodyStage = 4u;
                break;
            case 6u:
                m_classVersion = static_cast<std::uint16_t>(value);
                m_dxfAssociativeDimDependencyBodyStage = 7u;
                m_dimensionDependencyBodyParsed = true;
                break;
            default:
                m_dxfAssociativeDimDependencyBodyUnexpectedField = true;
                m_dimensionDependencyBodyParsed = false;
                break;
            }
            return true;
        }
        if (code == 1
            && m_dxfAssociativeDimDependencyBodyStage == 4u) {
            name = reader->getUtf8String();
            m_dxfAssociativeDimDependencyBodyStage = 5u;
            return true;
        }
        m_dxfAssociativeDimDependencyBodyUnexpectedField = true;
        m_dimensionDependencyBodyParsed = false;
        return true;
    }
    // The AcDbAssoc2dConstraintGroup DXF body follows AcDbAssocAction without
    // an additional subclass marker in the emitted form. Switch parsers at
    // the first group-body code once the shared action prefix is complete.
    if (!m_dxfAssociativeConstraintGroupSubclass
        && m_dxfAssociativeActionSubclass
        && m_recordName == "ACDBASSOC2DCONSTRAINTGROUP"
        && m_dxfAssociativeActionIntIndex == 5u && code == 90) {
        m_dxfAssociativeActionSubclass = false;
        m_dxfAssociativeConstraintGroupSubclass = true;
        m_dxfConstraintGroupStage = 1u;
        m_dxfConstraintGroupActionsRemaining = 0u;
        m_dxfConstraintGroupNodesRemaining = 0u;
        m_dxfConstraintGroupConnectionsRemaining = 0u;
        m_dxfConstraintGroupPointIndex = 0u;
        m_dxfConstraintGroupPointTarget = 0u;
        m_dxfConstraintGroupPointBaseCode = 10;
        m_dxfConstraintGroupPointAfterStage = 0u;
        m_dxfConstraintGroupUnexpectedField =
            m_dxfAssociativeActionUnexpectedField
            || !m_dxfAssociativeActionOwnerSeen
            || !m_dxfAssociativeActionBodySeen
            || m_dxfAssociativeActionDependencyCount != 0
            || !m_dependencies.empty();
        m_constraintGroupBodyParsed = false;
        m_constraintActionsParsed = false;
        m_constraintActions.clear();
        m_constraintNodesParsed = false;
        m_constraintNodes.clear();
        if (m_dxfConstraintGroupUnexpectedField) {
            m_dxfConstraintGroupStage = 0xFFu;
            return true;
        }
    }
    if (m_dxfAssociativeConstraintGroupSubclass) {
        constexpr std::uint8_t kGroupVersion = 1u;
        constexpr std::uint8_t kGroupFlag = 2u;
        constexpr std::uint8_t kWorkplane = 3u;
        constexpr std::uint8_t kGroupReference = 4u;
        constexpr std::uint8_t kActionCount = 5u;
        constexpr std::uint8_t kActions = 6u;
        constexpr std::uint8_t kNextNodeId = 7u;
        constexpr std::uint8_t kNodeCount = 8u;
        static constexpr std::uint8_t kNodeClass = 9u;
        constexpr std::uint8_t kNodeOwner = 10u;
        constexpr std::uint8_t kNodeId = 11u;
        constexpr std::uint8_t kNodeConnectionCount = 12u;
        constexpr std::uint8_t kNodeConnections = 13u;
        static constexpr std::uint8_t kNodeGeometryHandle = 14u;
        constexpr std::uint8_t kNodeGeometryId = 15u;
        static constexpr std::uint8_t kNodeOwnerId = 17u;
        constexpr std::uint8_t kNodeImplied = 18u;
        constexpr std::uint8_t kNodeActivePlaceholder = 19u;
        constexpr std::uint8_t kNodeDatumLineIndex = 20u;
        constexpr std::uint8_t kNodeValueDependency = 21u;
        constexpr std::uint8_t kNodeDimensionDependency = 22u;
        constexpr std::uint8_t kNodeRadiusDiameterMode = 23u;
        static constexpr std::uint8_t kNodePoint = 24u;
        constexpr std::uint8_t kNodeOptionalPointOrType = 25u;
        constexpr std::uint8_t kNodePointType = 26u;
        constexpr std::uint8_t kNodePointIndex = 27u;
        constexpr std::uint8_t kNodeCurveNodeId = 28u;
        constexpr std::uint8_t kNodeBoundedRay = 29u;
        constexpr std::uint8_t kNodeCircleValues = 30u;
        constexpr std::uint8_t kNodeDirectionType = 31u;
        constexpr std::uint8_t kNodeRigidFlag = 32u;
        constexpr std::uint8_t kNodeRigidTransform = 33u;
        constexpr std::uint8_t kNodeRigidGeometryCount = 34u;
        constexpr std::uint8_t kNodeRigidGeometryIds = 35u;
        constexpr std::uint8_t kNodeFinish = 36u;
        constexpr std::uint8_t kAfterLinePoint = 37u;
        constexpr std::uint8_t kAfterBoundedLinePoint = 38u;
        constexpr std::uint8_t kAfterCircleCenter = 39u;
        constexpr std::uint8_t kAfterCircleNormal = 40u;
        constexpr std::uint8_t kAfterArcStartPoint = 41u;
        constexpr std::uint8_t kAfterBoundedStartPoint = 42u;
        static constexpr std::uint8_t kComplete = 43u;
        const auto failProfile = [this]() {
            m_dxfConstraintGroupUnexpectedField = true;
            m_constraintGroupBodyParsed = false;
            m_constraintActionsParsed = false;
            m_constraintNodesParsed = false;
            m_dxfConstraintGroupStage = 0xFFu;
        };
        const auto readLong = [&reader, code](std::int32_t& value) {
            if (code != 90)
                return false;
            value = reader->getInt32();
            return true;
        };
        const auto readHandle = [&reader, code](std::uint32_t& value,
                                                 int expectedCode) {
            if (code != expectedCode || !reader->isValidHandleString())
                return false;
            value = reader->getHandleString();
            return true;
        };
        const auto finishNode = [this]() {
            m_constraintNodes.push_back(m_dxfConstraintNode);
            if (m_dxfConstraintGroupNodesRemaining == 0u) {
                m_dxfConstraintGroupUnexpectedField = true;
                m_constraintNodesParsed = false;
                m_constraintGroupBodyParsed = false;
                m_dxfConstraintGroupStage = 0xFFu;
                return;
            }
            if (--m_dxfConstraintGroupNodesRemaining == 0u) {
                m_constraintNodesParsed = true;
                m_constraintGroupBodyParsed = true;
                m_dxfConstraintGroupStage = kComplete;
            } else {
                m_dxfConstraintNode = {};
                m_dxfConstraintGroupStage = kNodeClass;
            }
        };
        const auto startPoint = [this](std::uint8_t target, int baseCode,
                                       std::uint8_t afterStage) {
            m_dxfConstraintGroupPointTarget = target;
            m_dxfConstraintGroupPointBaseCode = baseCode;
            m_dxfConstraintGroupPointIndex = 0u;
            m_dxfConstraintGroupPointAfterStage = afterStage;
            m_dxfConstraintGroupStage = kNodePoint;
        };
        const auto nodeKind = [](const auto& className)
                -> DRW_AssociativeConstraintNode::DataKind {
            using Kind = DRW_AssociativeConstraintNode::DataKind;
            if (isPlainAssociativeGeometricalConstraint(className))
                return Kind::Geometrical;
            if (isAssociativeHorizontalConstraint(className))
                return Kind::Horizontal;
            if (isAssociativeVerticalConstraint(className))
                return Kind::Vertical;
            if (isAssociativeRadiusDiameterConstraint(className))
                return Kind::RadiusDiameter;
            if (isAssociativeConstrainedDatumLine(className))
                return Kind::Line;
            if (isAssociativeConstrainedImplicitPoint(className))
                return Kind::ImplicitPoint;
            if (isAssociativeConstrainedBoundedLine(className))
                return Kind::BoundedLine;
            if (isAssociativeConstrainedCircle(className))
                return Kind::Circle;
            if (isAssociativeConstrainedArc(className))
                return Kind::Arc;
            if (isAssociativeDistanceConstraint(className))
                return Kind::Distance;
            if (isAssociativeConstrainedRigidSet(className))
                return Kind::RigidSet;
            return Kind::Unsupported;
        };
        const auto beginNodeData = [this]() {
            using Kind = DRW_AssociativeConstraintNode::DataKind;
            switch (m_dxfConstraintNode.m_dataKind) {
            case Kind::Geometrical:
            case Kind::Horizontal:
            case Kind::Vertical:
            case Kind::RadiusDiameter:
            case Kind::Distance:
                m_dxfConstraintGroupStage = kNodeOwnerId;
                break;
            case Kind::Line:
            case Kind::ImplicitPoint:
            case Kind::BoundedLine:
            case Kind::Circle:
            case Kind::Arc:
            case Kind::RigidSet:
                m_dxfConstraintGroupStage = kNodeGeometryHandle;
                break;
            case Kind::Unsupported:
                m_dxfConstraintGroupStage = 0xFFu;
                m_dxfConstraintGroupUnexpectedField = true;
                break;
            }
        };
        if (m_dxfConstraintGroupStage == 0xFFu)
            return true;
        switch (m_dxfConstraintGroupStage) {
        case kGroupVersion: {
            std::int32_t value = 0;
            if (!readLong(value) || value != 2) {
                failProfile();
                return true;
            }
            m_constraintGroupVersion = value;
            m_dxfConstraintGroupStage = kGroupFlag;
            return true;
        }
        case kGroupFlag: {
            if (code != 70) {
                failProfile();
                return true;
            }
            const std::int32_t value = reader->getInt32();
            if (value != 0 && value != 1) {
                failProfile();
                return true;
            }
            m_constraintGroupFlag = value != 0;
            m_dxfConstraintGroupPointIndex = 0u;
            m_dxfConstraintGroupStage = kWorkplane;
            return true;
        }
        case kWorkplane: {
            static constexpr std::array<int, 3> kPointCodes{{10, 20, 30}};
            const std::size_t point = m_dxfConstraintGroupPointIndex / 3u;
            const std::size_t coordinate =
                m_dxfConstraintGroupPointIndex % 3u;
            if (point >= m_constraintWorkplane.size()
                || code != kPointCodes[coordinate]) {
                failProfile();
                return true;
            }
            const double value = reader->getDouble();
            DRW_Coord& target = m_constraintWorkplane[point];
            if (coordinate == 0u)
                target.x = value;
            else if (coordinate == 1u)
                target.y = value;
            else
                target.z = value;
            if (++m_dxfConstraintGroupPointIndex == 9u)
                m_dxfConstraintGroupStage = kGroupReference;
            return true;
        }
        case kGroupReference:
            if (!readHandle(m_constraintGroupReference, 360)) {
                failProfile();
                return true;
            }
            m_dxfConstraintGroupStage = kActionCount;
            return true;
        case kActionCount: {
            std::int32_t count = 0;
            if (!readLong(count) || count < 0
                || count > kMaxAssociativeDxfReferences) {
                failProfile();
                return true;
            }
            m_constraintActionCount = count;
            m_dxfConstraintGroupActionsRemaining =
                static_cast<std::size_t>(count);
            m_dxfConstraintGroupStage = count == 0
                ? kNextNodeId : kActions;
            if (count == 0)
                m_constraintActionsParsed = true;
            return true;
        }
        case kActions: {
            std::uint32_t action = 0u;
            if (!readHandle(action, 360)
                || action == 0u || action == DRW::NoHandle) {
                failProfile();
                return true;
            }
            m_constraintActions.push_back(action);
            if (--m_dxfConstraintGroupActionsRemaining == 0u) {
                m_constraintActionsParsed = true;
                m_dxfConstraintGroupStage = kNextNodeId;
            }
            return true;
        }
        case kNextNodeId: {
            if (!readLong(m_constraintNextNodeId)
                || m_constraintNextNodeId < 0) {
                failProfile();
                return true;
            }
            m_constraintNextNodeIdRead = true;
            m_dxfConstraintGroupStage = kNodeCount;
            return true;
        }
        case kNodeCount: {
            std::int32_t count = 0;
            if (!readLong(count) || count < 0
                || count > kMaxAssociativeDxfReferences) {
                failProfile();
                return true;
            }
            m_constraintNodeCount = count;
            m_dxfConstraintGroupNodesRemaining =
                static_cast<std::size_t>(count);
            if (count == 0) {
                m_constraintNodesParsed = true;
                m_constraintGroupBodyParsed = true;
                m_dxfConstraintGroupStage = kComplete;
            } else {
                m_dxfConstraintGroupStage = kNodeClass;
            }
            return true;
        }
        case kNodeClass: {
            if (code != 1) {
                failProfile();
                return true;
            }
            const std::string nodeClass = reader->getUtf8String();
            const DRW_AssociativeConstraintNode::DataKind kind =
                nodeKind(nodeClass);
            if (kind == DRW_AssociativeConstraintNode::DataKind::Unsupported) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode = {};
            m_dxfConstraintNode.m_className = nodeClass;
            m_dxfConstraintNode.m_dataKind = kind;
            m_dxfConstraintNode.m_classDataParsed = true;
            m_dxfConstraintGroupStage = kNodeOwner;
            return true;
        }
        case kNodeOwner: {
            std::uint32_t owner = 0u;
            if (!readHandle(owner, 330) || owner != handle) {
                failProfile();
                return true;
            }
            m_dxfConstraintGroupStage = kNodeId;
            return true;
        }
        case kNodeId: {
            if (!readLong(m_dxfConstraintNode.m_nodeId)
                || m_dxfConstraintNode.m_nodeId < 0) {
                failProfile();
                return true;
            }
            m_dxfConstraintGroupStage = kNodeConnectionCount;
            return true;
        }
        case kNodeConnectionCount: {
            std::int32_t count = 0;
            if (!readLong(count) || count < 0
                || count > kMaxAssociativeDxfReferences) {
                failProfile();
                return true;
            }
            m_dxfConstraintGroupConnectionsRemaining =
                static_cast<std::size_t>(count);
            if (count == 0)
                beginNodeData();
            else
                m_dxfConstraintGroupStage = kNodeConnections;
            return true;
        }
        case kNodeConnections: {
            std::int32_t connection = 0;
            if (!readLong(connection) || connection < 0) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_connections.push_back(connection);
            if (--m_dxfConstraintGroupConnectionsRemaining == 0u)
                beginNodeData();
            return true;
        }
        case kNodeOwnerId:
            if (!readLong(m_dxfConstraintNode.m_ownerId)) {
                failProfile();
                return true;
            }
            m_dxfConstraintGroupStage = kNodeImplied;
            return true;
        case kNodeImplied: {
            if (code != 290) {
                failProfile();
                return true;
            }
            const std::int32_t value = reader->getInt32();
            if (value != 0 && value != 1) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_isImplied = value != 0;
            m_dxfConstraintGroupStage = kNodeActivePlaceholder;
            return true;
        }
        case kNodeActivePlaceholder: {
            if (code != 290 || reader->getInt32() != 0) {
                failProfile();
                return true;
            }
            switch (m_dxfConstraintNode.m_dataKind) {
            case DRW_AssociativeConstraintNode::DataKind::Geometrical:
                finishNode();
                break;
            case DRW_AssociativeConstraintNode::DataKind::Horizontal:
            case DRW_AssociativeConstraintNode::DataKind::Vertical:
                m_dxfConstraintGroupStage = kNodeDatumLineIndex;
                break;
            case DRW_AssociativeConstraintNode::DataKind::RadiusDiameter:
            case DRW_AssociativeConstraintNode::DataKind::Distance:
                m_dxfConstraintGroupStage = kNodeValueDependency;
                break;
            default:
                failProfile();
                break;
            }
            return true;
        }
        case kNodeDatumLineIndex:
            if (!readLong(m_dxfConstraintNode.m_datumLineIndex)) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_hasDatumLineIndex = true;
            finishNode();
            return true;
        case kNodeValueDependency: {
            std::uint32_t dependency = 0u;
            if (!readHandle(dependency, 340)) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_hasValueDependencyHandle = true;
            m_dxfConstraintNode.m_valueDependencyCode = DRW::DwgHardPointer;
            m_dxfConstraintNode.m_valueDependencyHandle = dependency;
            m_dxfConstraintGroupStage = kNodeDimensionDependency;
            return true;
        }
        case kNodeDimensionDependency: {
            std::uint32_t dependency = 0u;
            if (!readHandle(dependency, 340)) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_hasDimensionDependencyHandle = true;
            m_dxfConstraintNode.m_dimensionDependencyCode =
                DRW::DwgHardPointer;
            m_dxfConstraintNode.m_dimensionDependencyHandle = dependency;
            m_dxfConstraintGroupStage =
                m_dxfConstraintNode.m_dataKind
                    == DRW_AssociativeConstraintNode::DataKind::RadiusDiameter
                ? kNodeRadiusDiameterMode : kNodeDirectionType;
            return true;
        }
        case kNodeRadiusDiameterMode: {
            if (code != 280) {
                failProfile();
                return true;
            }
            const std::int32_t value = reader->getInt32();
            if (value < 0 || value > 255) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_radiusDiameterMode =
                static_cast<std::uint8_t>(value);
            finishNode();
            return true;
        }
        case kNodeGeometryHandle: {
            std::uint32_t dependency = 0u;
            if (!readHandle(dependency, 330)) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_hasGeometryDependency = true;
            m_dxfConstraintNode.m_geometryDependencyCode =
                DRW::DwgSoftPointer;
            m_dxfConstraintNode.m_geometryDependencyHandle = dependency;
            m_dxfConstraintGroupStage = kNodeGeometryId;
            return true;
        }
        case kNodeGeometryId:
            if (!readLong(m_dxfConstraintNode.m_geometryNodeId)) {
                failProfile();
                return true;
            }
            switch (m_dxfConstraintNode.m_dataKind) {
            case DRW_AssociativeConstraintNode::DataKind::Line:
                startPoint(1u, 10, kAfterLinePoint);
                break;
            case DRW_AssociativeConstraintNode::DataKind::ImplicitPoint:
                m_dxfConstraintGroupStage = kNodeOptionalPointOrType;
                break;
            case DRW_AssociativeConstraintNode::DataKind::BoundedLine:
                startPoint(1u, 10, kAfterBoundedLinePoint);
                break;
            case DRW_AssociativeConstraintNode::DataKind::Circle:
            case DRW_AssociativeConstraintNode::DataKind::Arc:
                startPoint(3u, 10, kAfterCircleCenter);
                break;
            case DRW_AssociativeConstraintNode::DataKind::RigidSet:
                m_dxfConstraintGroupStage = kNodeRigidFlag;
                break;
            default:
                failProfile();
                break;
            }
            return true;
        case kNodeOptionalPointOrType:
            if (code == 10) {
                startPoint(1u, 10, kNodePointType);
                m_dxfConstraintNode.m_hasPoint = true;
                const double value = reader->getDouble();
                if (!std::isfinite(value)) {
                    failProfile();
                    return true;
                }
                m_dxfConstraintNode.m_point.x = value;
                m_dxfConstraintGroupPointIndex = 1u;
                return true;
            }
            if (code == 280) {
                const std::int32_t value = reader->getInt32();
                if (value < 0 || value > 255) {
                    failProfile();
                    return true;
                }
                m_dxfConstraintNode.m_pointType =
                    static_cast<std::uint8_t>(value);
                m_dxfConstraintGroupStage = kNodePointIndex;
            } else {
                failProfile();
            }
            return true;
        case kNodePoint:
            break;
        case kNodePointType: {
            if (code != 280) {
                failProfile();
                return true;
            }
            const std::int32_t value = reader->getInt32();
            if (value < 0 || value > 255) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_pointType =
                static_cast<std::uint8_t>(value);
            m_dxfConstraintGroupStage = kNodePointIndex;
            return true;
        }
        case kNodePointIndex:
            if (!readLong(m_dxfConstraintNode.m_pointIndex)) {
                failProfile();
                return true;
            }
            m_dxfConstraintGroupStage = kNodeCurveNodeId;
            return true;
        case kNodeCurveNodeId:
            if (!readLong(m_dxfConstraintNode.m_curveNodeId)) {
                failProfile();
                return true;
            }
            finishNode();
            return true;
        case kNodeBoundedRay: {
            if (code != 290) {
                failProfile();
                return true;
            }
            const std::int32_t value = reader->getInt32();
            if (value != 0 && value != 1) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_isRay = value != 0;
            startPoint(5u, 10, kAfterBoundedStartPoint);
            return true;
        }
        case kNodeCircleValues: {
            if (code != 40) {
                failProfile();
                return true;
            }
            const double value = reader->getDouble();
            if (!std::isfinite(value)) {
                failProfile();
                return true;
            }
            if (m_dxfConstraintGroupPointIndex == 0u)
                m_dxfConstraintNode.m_radius = value;
            else if (m_dxfConstraintGroupPointIndex == 1u)
                m_dxfConstraintNode.m_startParameter = value;
            else if (m_dxfConstraintGroupPointIndex == 2u)
                m_dxfConstraintNode.m_endParameter = value;
            else {
                failProfile();
                return true;
            }
            if (++m_dxfConstraintGroupPointIndex == 3u) {
                if (m_dxfConstraintNode.m_dataKind
                    == DRW_AssociativeConstraintNode::DataKind::Arc)
                    startPoint(5u, 10, kAfterArcStartPoint);
                else
                    finishNode();
            }
            return true;
        }
        case kNodeDirectionType: {
            if (code != 280) {
                failProfile();
                return true;
            }
            const std::int32_t value = reader->getInt32();
            if (value < 0 || value > 255) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_directionType =
                static_cast<std::uint8_t>(value);
            if (m_dxfConstraintNode.m_directionType != 0u) {
                m_dxfConstraintNode.m_hasDistance = true;
                startPoint(7u, 10, kNodeFinish);
            } else {
                finishNode();
            }
            return true;
        }
        case kNodeRigidFlag: {
            if (code != 290) {
                failProfile();
                return true;
            }
            const std::int32_t value = reader->getInt32();
            if (value != 0 && value != 1) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_hasRigidSetReservedFlag = true;
            m_dxfConstraintNode.m_rigidSetReservedFlag = value != 0;
            m_dxfConstraintGroupPointIndex = 0u;
            m_dxfConstraintGroupStage = kNodeRigidTransform;
            return true;
        }
        case kNodeRigidTransform: {
            if (code != 40 || m_dxfConstraintGroupPointIndex >= 16u) {
                failProfile();
                return true;
            }
            const double value = reader->getDouble();
            if (!std::isfinite(value)) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_rigidSetTransform[
                m_dxfConstraintGroupPointIndex++] = value;
            if (m_dxfConstraintGroupPointIndex == 16u) {
                m_dxfConstraintNode.m_hasRigidSetTransform = true;
                m_dxfConstraintGroupStage = kNodeRigidGeometryCount;
            }
            return true;
        }
        case kNodeRigidGeometryCount: {
            std::int32_t count = 0;
            if (!readLong(count) || count < 0
                || count > kMaxAssociativeDxfReferences) {
                failProfile();
                return true;
            }
            m_dxfConstraintGroupConnectionsRemaining =
                static_cast<std::size_t>(count);
            if (count == 0)
                finishNode();
            else
                m_dxfConstraintGroupStage = kNodeRigidGeometryIds;
            return true;
        }
        case kNodeRigidGeometryIds: {
            std::int32_t geometryId = 0;
            if (!readLong(geometryId)) {
                failProfile();
                return true;
            }
            m_dxfConstraintNode.m_rigidSetGeometryIds.push_back(geometryId);
            if (--m_dxfConstraintGroupConnectionsRemaining == 0u)
                finishNode();
            return true;
        }
        case kNodeFinish:
            finishNode();
            return true;
        case kComplete:
            failProfile();
            return true;
        default:
            failProfile();
            return true;
        }
        if (m_dxfConstraintGroupStage == kNodePoint) {
            const std::size_t coordinate = m_dxfConstraintGroupPointIndex;
            const int expectedCode = m_dxfConstraintGroupPointBaseCode
                + static_cast<int>(coordinate) * 10;
            if (coordinate >= 3u || code != expectedCode) {
                failProfile();
                return true;
            }
            const double value = reader->getDouble();
            if (!std::isfinite(value)) {
                failProfile();
                return true;
            }
            DRW_Coord* target = nullptr;
            switch (m_dxfConstraintGroupPointTarget) {
            case 1u: target = &m_dxfConstraintNode.m_point; break;
            case 2u: target = &m_dxfConstraintNode.m_direction; break;
            case 3u: target = &m_dxfConstraintNode.m_center; break;
            case 4u: target = &m_dxfConstraintNode.m_normal; break;
            case 5u: target = &m_dxfConstraintNode.m_startPoint; break;
            case 6u: target = &m_dxfConstraintNode.m_endPoint; break;
            case 7u: target = &m_dxfConstraintNode.m_distance; break;
            default: break;
            }
            if (target == nullptr) {
                failProfile();
                return true;
            }
            if (coordinate == 0u)
                target->x = value;
            else if (coordinate == 1u)
                target->y = value;
            else
                target->z = value;
            if (++m_dxfConstraintGroupPointIndex == 3u) {
                if (m_dxfConstraintGroupPointTarget == 1u
                    || m_dxfConstraintGroupPointTarget == 7u)
                    m_dxfConstraintNode.m_hasPoint =
                        m_dxfConstraintGroupPointTarget == 1u;
                if (m_dxfConstraintGroupPointTarget == 7u)
                    m_dxfConstraintNode.m_hasDistance = true;
                const std::uint8_t after =
                    m_dxfConstraintGroupPointAfterStage;
                if (after == kAfterLinePoint) {
                    startPoint(2u, 10, kNodeFinish);
                } else if (after == kAfterBoundedLinePoint) {
                    startPoint(2u, 10, kNodeBoundedRay);
                } else if (after == kAfterCircleCenter) {
                    startPoint(4u, 10, kAfterCircleNormal);
                } else if (after == kAfterCircleNormal) {
                    startPoint(2u, 10, kNodeCircleValues);
                } else if (after == kNodeCircleValues) {
                    m_dxfConstraintGroupPointIndex = 0u;
                    m_dxfConstraintGroupStage = kNodeCircleValues;
                } else if (after == kAfterArcStartPoint) {
                    if (m_dxfConstraintNode.m_dataKind
                        == DRW_AssociativeConstraintNode::DataKind::Arc)
                        startPoint(6u, 11, kNodeFinish);
                    else
                        failProfile();
                } else if (after == kAfterBoundedStartPoint) {
                    if (m_dxfConstraintNode.m_dataKind
                        == DRW_AssociativeConstraintNode::DataKind::BoundedLine)
                        startPoint(6u, 11, kNodeFinish);
                    else
                        failProfile();
                } else {
                    m_dxfConstraintGroupStage = after;
                }
                if (m_dxfConstraintGroupStage == kNodeFinish)
                    finishNode();
            }
            return true;
        }
    }
    if (m_dxfAssociativeActionSubclass) {
        if (code == 90) {
            const std::int32_t value = reader->getInt32();
            switch (m_dxfAssociativeActionIntIndex) {
            case 0:
                if (value >= 0
                    && value <= std::numeric_limits<std::uint16_t>::max())
                    m_classVersion = static_cast<std::uint16_t>(value);
                break;
            case 1:
                m_geometryStatus = value;
                break;
            case 2:
                m_actionIndex = value;
                break;
            case 3:
                m_maxDependencyIndex = value;
                break;
            case 4:
                m_dxfAssociativeActionDependencyCount =
                    value >= 0 && value <= kMaxAssociativeDxfReferences
                        ? value : -2;
                break;
            default:
                m_dxfAssociativeActionUnexpectedField = true;
                return true;
            }
            ++m_dxfAssociativeActionIntIndex;
            updateAssociativeActionPrefixStatus();
            return true;
        }
        if (code == 330 || code == 360) {
            if (!reader->isValidHandleString())
                return false;
            const std::uint32_t reference = reader->getHandleString();
            if (code == 330 && !m_dxfAssociativeActionOwnerSeen) {
                m_owningNetworkHandle = reference;
                m_dxfAssociativeActionOwnerSeen = true;
            } else if (code == 360 && !m_dxfAssociativeActionBodySeen) {
                m_actionBodyHandle = reference;
                m_dxfAssociativeActionBodySeen = true;
            } else if (m_dxfAssociativeActionDependencyCount >= 0
                && m_dependencies.size()
                    < static_cast<std::size_t>(
                        m_dxfAssociativeActionDependencyCount)) {
                m_dependencies.push_back({code == 360, reference});
            } else {
                m_dxfAssociativeActionUnexpectedField = true;
            }
            updateAssociativeActionPrefixStatus();
            return true;
        }
        m_dxfAssociativeActionUnexpectedField = true;
        updateAssociativeActionPrefixStatus();
    }
    if (m_dxfAssociativeNetworkSubclass) {
        if (code == 90) {
            const std::int32_t value = reader->getInt32();
            switch (m_dxfAssociativeNetworkIntIndex) {
            case 0:
                m_networkVersion = value;
                break;
            case 1:
                m_networkActionIndex = value;
                break;
            case 2:
                m_dxfAssociativeNetworkActionCount =
                    value >= 0 && value <= kMaxAssociativeDxfReferences
                        ? value : -2;
                break;
            case 3:
                m_dxfAssociativeNetworkOwnedActionCount =
                    value >= 0 && value <= kMaxAssociativeDxfReferences
                        && m_dxfAssociativeNetworkActionCount >= 0
                        && m_actions.size() == static_cast<std::size_t>(
                            m_dxfAssociativeNetworkActionCount)
                        ? value : -2;
                break;
            default:
                m_dxfAssociativeNetworkUnexpectedField = true;
                m_networkFieldsParsed = false;
                return true;
            }
            ++m_dxfAssociativeNetworkIntIndex;
            updateAssociativeNetworkStatus();
            return true;
        }
        if (code == 330 || code == 360) {
            if (!reader->isValidHandleString())
                return false;
            const std::uint32_t reference = reader->getHandleString();
            if (m_dxfAssociativeNetworkActionCount >= 0
                && m_actions.size() < static_cast<std::size_t>(
                    m_dxfAssociativeNetworkActionCount)) {
                m_actions.push_back({code == 360, reference});
            } else if (m_dxfAssociativeNetworkOwnedActionCount >= 0
                && m_ownedActions.size() < static_cast<std::size_t>(
                    m_dxfAssociativeNetworkOwnedActionCount)) {
                m_ownedActions.push_back(reference);
            } else {
                m_dxfAssociativeNetworkUnexpectedField = true;
                m_networkFieldsParsed = false;
            }
            updateAssociativeNetworkStatus();
            return true;
        }
        m_dxfAssociativeNetworkUnexpectedField = true;
        m_networkFieldsParsed = false;
    }
    if (m_dxfAssociativeVariableSubclass) {
        if (code == 90) {
            const std::int32_t value = reader->getInt32();
            if (!m_dxfAssociativeVariableClassVersionSeen) {
                m_variableClassVersion = value;
                m_dxfAssociativeVariableClassVersionSeen = true;
            } else if (m_dxfAssociativeVariableDiscriminatorSeen
                && m_variableValueCode == 90 && !m_variableValueParsed) {
                m_variableValueInt32 = value;
                m_variableValueKind = EvalVariantKind::Int32;
                m_variableValueParsed = true;
            } else {
                m_dxfAssociativeVariableUnexpectedField = true;
            }
        } else if (code == 70) {
            if (m_dxfAssociativeVariableDiscriminatorSeen)
                m_dxfAssociativeVariableUnexpectedField = true;
            m_variableValueCode = reader->getInt32();
            m_dxfAssociativeVariableDiscriminatorSeen = true;
            if (m_variableValueCode != 40 && m_variableValueCode != 90)
                m_variableValueKind = EvalVariantKind::Unsupported;
        } else if (code == 40) {
            const double value = reader->getDouble();
            if (m_dxfAssociativeVariableDiscriminatorSeen
                && m_variableValueCode == 40 && !m_variableValueParsed) {
                m_variableValueReal = value;
                m_variableValueKind = EvalVariantKind::Real;
                m_variableValueParsed = std::isfinite(value);
            } else {
                m_dxfAssociativeVariableUnexpectedField = true;
            }
        } else if (code == 290) {
            const bool value = reader->getBool();
            if (m_dxfAssociativeVariableBoolIndex == 0u)
                m_variableHasT78 = value;
            else if (m_dxfAssociativeVariableBoolIndex == 1u)
                m_variableB290 = value;
            else
                m_dxfAssociativeVariableUnexpectedField = true;
            if (m_dxfAssociativeVariableBoolIndex < 2u)
                ++m_dxfAssociativeVariableBoolIndex;
        } else if (code == 1) {
            std::string value = reader->getUtf8String();
            switch (m_dxfAssociativeVariableStringIndex) {
            case 0:
                if (!replaceDxfRetainedStringField(reader,
                        m_dxfVariableNameBytes, m_variableName,
                        std::move(value)))
                    return false;
                break;
            case 1:
                if (!replaceDxfRetainedStringField(reader,
                        m_dxfVariableExpressionBytes, m_variableExpression,
                        std::move(value)))
                    return false;
                break;
            case 2:
                if (!replaceDxfRetainedStringField(reader,
                        m_dxfVariableEvaluatorBytes, m_variableEvaluator,
                        std::move(value)))
                    return false;
                break;
            case 3:
                if (!replaceDxfRetainedStringField(reader,
                        m_dxfVariableDescriptionBytes, m_variableDescription,
                        std::move(value)))
                    return false;
                break;
            case 4:
                if (!replaceDxfRetainedStringField(reader,
                        m_dxfVariableT78Bytes, m_variableT78,
                        std::move(value)))
                    return false;
                break;
            default:
                m_dxfAssociativeVariableUnexpectedField = true;
                m_associativeVariableFieldsParsed = false;
                return true;
            }
            ++m_dxfAssociativeVariableStringIndex;
        } else {
            m_dxfAssociativeVariableUnexpectedField = true;
        }
        m_associativeVariableFieldsParsed =
            !m_dxfAssociativeVariableUnexpectedField
            && m_dxfAssociativeVariableClassVersionSeen
            && m_dxfAssociativeVariableStringIndex == 5u
            && m_dxfAssociativeVariableDiscriminatorSeen
            && m_variableValueParsed
            && m_dxfAssociativeVariableBoolIndex == 2u;
        return true;
    }
    if (m_dxfAssociativeValueDependencySubclass) {
        if (code == 90) {
            const std::int32_t value = reader->getInt32();
            if (m_dxfAssociativeValueDependencyIntIndex == 0u
                && !m_dxfAssociativeValueDependencyNameSeen) {
                m_valueDependencyClassVersion = value;
            } else if (m_dxfAssociativeValueDependencyNameSeen
                && !m_dxfAssociativeValueDependencyValueSeen) {
                m_valueDependencyValueCode = 90;
                m_valueDependencyValueKind = EvalVariantKind::Int32;
                m_valueDependencyValueInt32 = value;
                m_dxfAssociativeValueDependencyValueSeen = true;
            } else {
                m_dxfAssociativeValueDependencyUnexpectedField = true;
            }
            if (m_dxfAssociativeValueDependencyIntIndex
                < std::numeric_limits<std::uint8_t>::max())
                ++m_dxfAssociativeValueDependencyIntIndex;
            else
                m_dxfAssociativeValueDependencyUnexpectedField = true;
            updateAssociativeValueDependencyStatus();
            return true;
        }
        if (code == 40) {
            const double value = reader->getDouble();
            if (m_dxfAssociativeValueDependencyNameSeen
                && !m_dxfAssociativeValueDependencyValueSeen) {
                m_valueDependencyValueCode = 40;
                m_valueDependencyValueKind = EvalVariantKind::Real;
                m_valueDependencyValueReal = value;
                m_dxfAssociativeValueDependencyValueSeen = true;
            } else {
                m_dxfAssociativeValueDependencyUnexpectedField = true;
            }
            updateAssociativeValueDependencyStatus();
            return true;
        }
        if (code == 1) {
            if (m_dxfAssociativeValueDependencyIntIndex != 1u
                || m_dxfAssociativeValueDependencyNameSeen
                || m_dxfAssociativeValueDependencyValueSeen) {
                m_dxfAssociativeValueDependencyUnexpectedField = true;
            } else {
                std::string value = reader->getUtf8String();
                if (!replaceDxfRetainedStringField(
                        reader, m_dxfValueDependencyNameBytes,
                        m_valueDependencyName, std::move(value)))
                    return false;
                m_dxfAssociativeValueDependencyNameSeen = true;
            }
            updateAssociativeValueDependencyStatus();
            return true;
        }
        m_dxfAssociativeValueDependencyUnexpectedField = true;
        m_valueDependencyFieldsParsed = false;
        m_dependencyWireComplete = false;
        return true;
    }
    if (m_dxfAssociativeDependencySubclass) {
        if (code == 90) {
            const std::int32_t value = reader->getInt32();
            switch (m_dxfAssociativeDependencyIntIndex) {
            case 0:
                if (value < 0 || value > 3) {
                    m_dxfAssociativeDependencyUnexpectedField = true;
                } else {
                    m_classVersion = static_cast<std::uint16_t>(value);
                }
                break;
            case 1:
                m_status = value;
                break;
            case 2:
                if (m_dxfAssociativeDependencyBoolIndex != 4u)
                    m_dxfAssociativeDependencyUnexpectedField = true;
                m_dependencyOrder = value;
                break;
            case 3:
                if (m_dxfAssociativeDependencyBoolIndex != 5u
                    || m_dxfAssociativeDependencyHandleIndex != 3u
                    || !m_dxfAssociativeDependencyBodyHandleSeen
                    || (m_dependencyNamePresent
                        != m_dxfAssociativeDependencyNameSeen)) {
                    m_dxfAssociativeDependencyUnexpectedField = true;
                }
                m_dependencyBodyId = value;
                break;
            default:
                m_dxfAssociativeDependencyUnexpectedField = true;
                break;
            }
            if (m_dxfAssociativeDependencyIntIndex < 4u)
                ++m_dxfAssociativeDependencyIntIndex;
            else
                m_dxfAssociativeDependencyUnexpectedField = true;
            updateAssociativeDependencyStatus();
            return true;
        }
        if (code == 290) {
            const bool value = reader->getBool();
            if (m_dxfAssociativeDependencyBoolIndex < 4u
                && m_dxfAssociativeDependencyIntIndex == 2u) {
                switch (m_dxfAssociativeDependencyBoolIndex) {
                case 0: m_dependencyIsRead = value; break;
                case 1: m_dependencyIsWrite = value; break;
                case 2: m_dependencyIsAttachedToObject = value; break;
                case 3:
                    m_dependencyIsDelegatingToOwningAction = value;
                    break;
                default: break;
                }
            } else if (m_dxfAssociativeDependencyBoolIndex == 4u
                       && m_dxfAssociativeDependencyIntIndex == 3u
                       && m_dxfAssociativeDependencyHandleIndex == 1u) {
                m_dependencyNamePresent = value;
            } else {
                m_dxfAssociativeDependencyUnexpectedField = true;
            }
            if (m_dxfAssociativeDependencyBoolIndex < 5u)
                ++m_dxfAssociativeDependencyBoolIndex;
            else
                m_dxfAssociativeDependencyUnexpectedField = true;
            updateAssociativeDependencyStatus();
            return true;
        }
        if (code == 330) {
            if (!reader->isValidHandleString())
                return false;
            const std::uint32_t value = reader->getHandleString();
            if (m_dxfAssociativeDependencyIntIndex != 3u) {
                m_dxfAssociativeDependencyUnexpectedField = true;
            } else if (m_dxfAssociativeDependencyHandleIndex == 0u
                       && m_dxfAssociativeDependencyBoolIndex == 4u) {
                m_dependencyHandle = value;
            } else if (m_dxfAssociativeDependencyBoolIndex == 5u
                       && (m_dxfAssociativeDependencyHandleIndex == 1u
                           || m_dxfAssociativeDependencyHandleIndex == 2u)
                       && (!m_dependencyNamePresent
                           || m_dxfAssociativeDependencyNameSeen)) {
                if (m_dxfAssociativeDependencyHandleIndex == 1u)
                    m_readDependencyHandle = value;
                else {
                    m_dependencyNodeHandle = value;
                    m_writeDependencyHandle = value;
                }
            } else {
                m_dxfAssociativeDependencyUnexpectedField = true;
            }
            if (!m_dxfAssociativeDependencyUnexpectedField
                && m_dxfAssociativeDependencyHandleIndex < 3u)
                ++m_dxfAssociativeDependencyHandleIndex;
            updateAssociativeDependencyStatus();
            return true;
        }
        if (code == 360) {
            if (!reader->isValidHandleString())
                return false;
            if (m_dxfAssociativeDependencyIntIndex != 3u
                || m_dxfAssociativeDependencyBoolIndex != 5u
                || m_dxfAssociativeDependencyHandleIndex != 3u
                || m_dxfAssociativeDependencyBodyHandleSeen
                || (m_dependencyNamePresent
                    != m_dxfAssociativeDependencyNameSeen)) {
                m_dxfAssociativeDependencyUnexpectedField = true;
            } else {
                m_dependencyBodyHandle = reader->getHandleString();
                m_dxfAssociativeDependencyBodyHandleSeen = true;
            }
            updateAssociativeDependencyStatus();
            return true;
        }
        if (code == 1) {
            if (m_dxfAssociativeDependencyIntIndex != 3u
                || m_dxfAssociativeDependencyBoolIndex != 5u
                || m_dxfAssociativeDependencyHandleIndex != 1u
                || !m_dependencyNamePresent
                || m_dxfAssociativeDependencyNameSeen) {
                m_dxfAssociativeDependencyUnexpectedField = true;
            } else {
                std::string value = reader->getUtf8String();
                if (!replaceDxfRetainedStringField(
                        reader, m_dxfDependencyNameBytes,
                        m_dependencyName, std::move(value)))
                    return false;
                m_dxfAssociativeDependencyNameSeen = true;
            }
            updateAssociativeDependencyStatus();
            return true;
        }
        if (code >= 1000 && code <= 1071)
            return DRW_TableEntry::parseCode(code, reader);
        m_dxfAssociativeDependencyUnexpectedField = true;
        m_dependencyFieldsParsed = false;
        m_dependencyWireComplete = false;
        return true;
    }
    if (m_dxfAssociativeGeomSubclass == 1) {
        if (code == 90) {
            m_geomClassVersion = reader->getInt32();
            m_dxfGeomClassVersionPresent = true;
            updateGeomFieldStatus();
            return true;
        }
        if (code == 290) {
            m_geomEnabled = reader->getBool();
            m_dxfGeomEnabledPresent = true;
            updateGeomFieldStatus();
            return true;
        }
    } else if (m_dxfAssociativeGeomSubclass == 2) {
        if (code == 1) {
            if (m_dxfGeomSubentityClassNamePresent) {
                m_dxfGeomSubentityUnexpectedField = true;
                m_geomDependencyFieldsParsed = false;
                m_dependencyWireComplete = false;
                return true;
            }
            m_geomPersistentSubentityClassName = reader->getUtf8String();
            m_dxfGeomSubentityClassNamePresent = true;
            updateGeomFieldStatus();
            return true;
        }
        if (code == 90) {
            const std::int32_t value = reader->getInt32();
            if (m_geomPersistentSubentityClassName
                    != "AcDbAssocEdgePersSubentId"
                || m_dxfGeomSubentityTailCount >= 3u
                || (m_dxfGeomSubentityTailCount == 0u
                    && (value < 0
                        || value > std::numeric_limits<std::uint16_t>::max()))) {
                m_dxfGeomSubentityUnexpectedField = true;
                m_geomDependencyFieldsParsed = false;
                m_dependencyWireComplete = false;
                return true;
            }
            switch (m_dxfGeomSubentityTailCount) {
            case 0u:
                m_geomPersistentSubentityClassVersion = value;
                break;
            case 1u:
                m_geomPersistentSubentityIndex1 = value;
                break;
            case 2u:
                m_geomPersistentSubentityIndex2 = value;
                break;
            default:
                m_dxfGeomSubentityUnexpectedField = true;
                break;
            }
            if (m_dxfGeomSubentityTailCount < 3u)
                ++m_dxfGeomSubentityTailCount;
            updateGeomFieldStatus();
            return true;
        }
        if (code == 290) {
            if (!m_dxfGeomSubentityClassNamePresent
                || (m_geomPersistentSubentityClassName
                        == "AcDbAssocEdgePersSubentId"
                    && m_dxfGeomSubentityTailCount != 3u)
                || (m_geomPersistentSubentityClassName
                        != "AcDbAssocEdgePersSubentId"
                    && m_dxfGeomSubentityTailCount != 0u)
                || m_dxfGeomDependentOnCompoundObjectPresent) {
                m_dxfGeomSubentityUnexpectedField = true;
                m_geomDependencyFieldsParsed = false;
                m_dependencyWireComplete = false;
                return true;
            }
            m_geomDependentOnCompoundObject = reader->getBool();
            m_dxfGeomDependentOnCompoundObjectPresent = true;
            updateGeomFieldStatus();
            return true;
        }
    }
    if (m_dxfPersistentSubentityBody) {
        // No source-qualified class schema is available. Leave group 90 and
        // group 330 values to the exact raw-DXF carrier rather than assigning
        // them as a class version or overwriting the common owner handle.
        return true;
    }
    return DRW_TableEntry::parseCode(code, reader);
}

bool DRW_AssociativeObject::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    return parseDwgConstraintCandidate(version, buf, bs, nullptr, nullptr);
}
