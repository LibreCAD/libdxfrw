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
using drw_detail::countFitsObjectBody;
using drw_detail::currentObjectDwgBit;
using drw_detail::hasLegacyPlotViewName;
using drw_detail::hasOnlyByteAlignmentRemaining;
using drw_detail::isDefaultAmbientColorProjection;
using drw_detail::objectBodyFitsSize;
using drw_detail::objectBodyIsEmpty;
using drw_detail::objectCurrentBit;
using drw_detail::objectHandleStreamEndBit;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::read2RawDoubleWithinBody;
using drw_detail::read3BitDoubleWithinBody;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readBoundedObjectHandle;
using drw_detail::readCmColorWithinBounds;
using drw_detail::readDxfIntInRange;
using drw_detail::readEmptyTableEntryHandleTail;
using drw_detail::readObjectCommonHandles;
using drw_detail::readRawCharWithinBody;
using drw_detail::readTableEntryXrefFlagsWithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;
using drw_detail::validAmbientColorDxfProjection;
using drw_detail::validR2007DwgCmcMetadata;
using drw_detail::validUnsignedBitShort;
using drw_detail::writeHandleWithCode;

namespace {

bool validViewAmbientColorDxfProjection(
        const DRW_DwgCmcColorMetadata& metadata, std::uint32_t color,
        std::int32_t rgb24, const UTF8STRING& publicName) noexcept {
    if (rgb24 != -1 || !publicName.empty())
        return false;
    if (!metadata.present)
        return true;
    if (!validR2007DwgCmcMetadata(metadata) || metadata.flags != 0u
        || !metadata.colorName.empty() || !metadata.bookName.empty())
        return false;
    switch (metadata.method) {
    case dwgColor::BYLAYER:
        return color == 256u;
    case dwgColor::BYBLOCK:
        return color == 0u;
    case dwgColor::ACI:
        return color >= 1u && color <= 255u;
    default:
        return false;
    }
}

} // namespace

bool DRW_ImageDef::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 1: {
        std::string value = reader->getUtf8String();
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedImageNameBytes, name,
                std::move(value)))
            return false;
        break;
    }
    case 5:
        if (!reader->isValidHandleString() || !reader->registerSelfHandle())
            return false;
        handle = reader->getHandleString();
        break;
    case 10:
        u = reader->getDouble();
        break;
    case 20:
        v = reader->getDouble();
        break;
    case 11:
        up = reader->getDouble();
        break;
    case 12:
        vp = reader->getDouble();
        break;
    case 21:
        vp = reader->getDouble();
        break;
    case 90: {
        const std::int32_t value = reader->getInt32();
        if (value < 0 || value > kMaxClassVersion)
            return false;
        imgVersion = value;
        break;
    }
    case 280:
        loaded = reader->getInt32();
        if (loaded < 0 || loaded > 1)
            return false;
        break;
    case 281:
        resolution = reader->getInt32();
        if (resolution < 0 || resolution > 0xff)
            return false;
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }

    return true;
}

bool DRW_ImageDef::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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

    DRW_ImageDef parsed;
    parsed.reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018)
        sBuf = &sBuff;
    if (!parsed.DRW_TableEntry::parseDwg(version, buf, sBuf, bs))
        return fail();
    DRW_DBG("\n***************************** parsing Image Def *********************************************\n");
    dwgBuffer bodyBuff = *buf;
    dwgBuffer bodyStringBuff = sBuff;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuff : buf;
    dwgBuffer *bodySBuf = version > DRW::AC1018 ? &bodyStringBuff : sBuf;

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuff, parsed.objSize, bodyEnd, stringEnd))
        return fail();

    std::int32_t parsedImageVersion = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                               parsedImageVersion)
        || parsedImageVersion < 0
        || parsedImageVersion > kMaxClassVersion)
        return fail();
    DRW_Coord imageSize{0.0, 0.0, 0.0};
    if (!read2RawDoubleWithinBody(bodyBuf, version, bodyEnd,
                                  imageSize)
        || !std::isfinite(imageSize.x) || !std::isfinite(imageSize.y))
        return fail();
    parsed.u = imageSize.x;
    parsed.v = imageSize.y;
    const auto readText = [version, bodyBuf, bodySBuf,
                           bodyEnd, stringEnd](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodySBuf, version,
                                            bodyEnd, stringEnd, value);
    };
    if (!readText(parsed.name))
        return fail();
    bool parsedLoaded = false;
    std::uint8_t parsedResolution = 0;
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedLoaded)
        || !readRawCharWithinBody(bodyBuf, version, bodyEnd,
                                  parsedResolution))
        return fail();
    DRW_Coord pixelSize{0.0, 0.0, 0.0};
    if (!read2RawDoubleWithinBody(bodyBuf, version, bodyEnd,
                                  pixelSize)
        || !std::isfinite(pixelSize.x) || !std::isfinite(pixelSize.y))
        return fail();
    parsed.imgVersion = parsedImageVersion;
    parsed.loaded = parsedLoaded;
    parsed.resolution = parsedResolution;
    parsed.up = pixelSize.x;
    parsed.vp = pixelSize.y;

    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!bodyBuf->isGood() || !bodySBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd))
        return fail();

    dwgBuffer handleBuff = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuff : buf;
    seekObjectHandleStream(version, handleBuf, parsed.objSize,
                           version >= DRW::AC1015);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuf->isGood()
        || !parsed.readDwgObjectCommonHandles(
            version, handleBuf, &parsedParentHandle, &parsedReactors,
            &parsedXDictHandle, true)
        || !buf->isGood() || !handleBuf->isGood())
        return fail();

    parsed.parentHandle = parsedParentHandle;
    parsed.reactorHandles = std::move(parsedReactors);
    parsed.xDictHandle = parsedXDictHandle;
    *this = std::move(parsed);
    return true;
    } catch (...) {
        return fail();
    }
}

// Inverse of DRW_ImageDef::parseDwg. Fixed object type 102 — body field
// order matches libreDWG / makeRawImageDefObject in the write smoke tests.
bool DRW_ImageDef::encodeDwg(DRW::Version version, dwgBufferW *buf,
                              dwgBufferW *strBuf,
                              dwgBufferW *handleBuf) const {
    if (buf == nullptr || imgVersion < 0 || imgVersion > kMaxClassVersion
        || loaded < 0 || loaded > 1
        || resolution < 0 || resolution > 0xff
        || !std::isfinite(u) || !std::isfinite(v)
        || !std::isfinite(up) || !std::isfinite(vp)
        || !dwgSafety::validReactorCount(numReactors) || xDictFlag > 1)
        return false;
    const bool separateStrings = strBuf != nullptr && strBuf != buf
        && version > DRW::AC1018;
    // R2004/R2007 use a detached trailing handle stream even though the
    // string stream is not detached until R2007. The writer supplies that
    // buffer from AC1015 onward so objSize stops before the handles.
    const bool separateHandles = handleBuf != nullptr && handleBuf != buf
        && version > DRW::AC1014;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *buf;
        if (separateStrings)
            stagedStrings = *strBuf;
        if (separateHandles && (!separateStrings || handleBuf != strBuf))
            stagedHandles = *handleBuf;
        dwgBufferW *sb = separateStrings ? &stagedStrings : &stagedBody;
        dwgBufferW *hb = !separateHandles ? &stagedBody
            : (separateStrings && handleBuf == strBuf
                ? &stagedStrings : &stagedHandles);

        stagedBody.putBitLong(static_cast<std::int32_t>(imgVersion));
        stagedBody.putRawDouble(u);
        stagedBody.putRawDouble(v);
        sb->putVariableText(version, name);
        stagedBody.putBit(loaded ? 1 : 0);
        stagedBody.putRawChar8(static_cast<std::uint8_t>(resolution));
        stagedBody.putRawDouble(up);
        stagedBody.putRawDouble(vp);

        // Common object handle prefix. IMAGEDEF has no table-entry xref slot.
        putCommonObjectHandlePrefix(hb,
                                    static_cast<std::uint32_t>(parentHandle),
                                    numReactors, xDictFlag, &reactorHandles,
                                    xDictHandle, DRW::DwgHardOwnership);
        if (!stagedBody.isGood() || !sb->isGood() || !hb->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateStrings)
            strBuf->swap(stagedStrings);
        if (separateHandles
            && (!separateStrings || handleBuf != strBuf))
            handleBuf->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_PlotSettings::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 5:
        if (!reader->isValidHandleString())
            return false;
        handle = reader->getHandleString();
        break;
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[0], pageSetupName,
                reader->getUtf8String()))
            return false;
        break;
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[1], printerConfig,
                reader->getUtf8String()))
            return false;
        break;
    case 4:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[2], paperSize,
                reader->getUtf8String()))
            return false;
        break;
    case 6:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[3], plotViewName,
                reader->getUtf8String()))
            return false;
        break;
    case 7:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[4], currentStyleSheet,
                reader->getUtf8String()))
            return false;
        break;
    case 40:
        marginLeft = reader->getDouble();
        break;
    case 41:
        marginBottom = reader->getDouble();
        break;
    case 42:
        marginRight = reader->getDouble();
        break;
    case 43:
        marginTop = reader->getDouble();
        break;
    case 44:
        paperWidth = reader->getDouble();
        break;
    case 45:
        paperHeight = reader->getDouble();
        break;
    case 46:
        plotOriginX = reader->getDouble();
        break;
    case 47:
        plotOriginY = reader->getDouble();
        break;
    case 48:
        windowMinX = reader->getDouble();
        break;
    case 49:
        windowMinY = reader->getDouble();
        break;
    case 140:
        windowMaxX = reader->getDouble();
        break;
    case 141:
        windowMaxY = reader->getDouble();
        break;
    case 142:
        realWorldUnits = reader->getDouble();
        break;
    case 143:
        drawingUnits = reader->getDouble();
        break;
    case 147:
        scaleFactor = reader->getDouble();
        break;
    case 148:
        paperImageOriginX = reader->getDouble();
        break;
    case 149:
        paperImageOriginY = reader->getDouble();
        break;
    case 333:
        if (!reader->isValidHandleString())
            return false;
        shadePlotHandle.ref = reader->getHandleString();
        break;
    case 70:
        plotLayoutFlags = reader->getInt32();
        break;
    case 72:
        paperUnits = reader->getInt32();
        break;
    case 73:
        plotRotation = reader->getInt32();
        break;
    case 74:
        plotType = reader->getInt32();
        break;
    case 75:
        scaleType = reader->getInt32();
        break;
    case 76:
        shadePlotMode = reader->getInt32();
        break;
    case 77:
        shadePlotResLevel = reader->getInt32();
        break;
    case 78:
        shadePlotCustomDPI = reader->getInt32();
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }

    return true;
}

bool DRW_PlotSettings::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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

    DRW_PlotSettings parsed;
    parsed.reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {//2007+
        sBuf = &sBuff; //separate buffer for strings
    }
    bool ret = parsed.DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n********************** parsing Plot Settings **************************\n");
    if (!ret)
        return fail();

    // P4-02: AcDbPlotSettings body. Same wire layout as the PLOTSETTINGS
    // prefix embedded in DRW_Layout (libreDWG dwg.spec DWG_OBJECT(PLOTSETTINGS)
    // == LAYOUT plot prefix). Member names here mirror DRW_Layout so the decode
    // is a verbatim copy of the Layout path (drw_objects.cpp:3416-3452).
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
    const auto readShort = [bodyBuf, version, bodyEnd](int& value) {
        std::int32_t parsedValue = 0;
        if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedValue))
            return false;
        value = parsedValue;
        return true;
    };
    const auto readDouble = [bodyBuf, version, bodyEnd](double& value) {
        return readBitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && std::isfinite(value);
    };

    if (!readText(parsed.pageSetupName) // printer_cfg_file (1)
        || !readText(parsed.printerConfig) // paper_size (2)
        || !readShort(parsed.plotLayoutFlags)
        || !readDouble(parsed.marginLeft)
        || !readDouble(parsed.marginBottom)
        || !readDouble(parsed.marginRight)
        || !readDouble(parsed.marginTop)
        || !readDouble(parsed.paperWidth)
        || !readDouble(parsed.paperHeight)
        || !readText(parsed.paperSize) // canonical_media_name
        || !readDouble(parsed.plotOriginX)
        || !readDouble(parsed.plotOriginY)
        || !readShort(parsed.paperUnits)
        || !readShort(parsed.plotRotation)
        || !readShort(parsed.plotType)
        || !readDouble(parsed.windowMinX)
        || !readDouble(parsed.windowMinY)
        || !readDouble(parsed.windowMaxX)
        || !readDouble(parsed.windowMaxY))
        return fail();

    if (hasLegacyPlotViewName(version)
        && !readText(parsed.plotViewName)) { // R13-R2000: plotview_name
        return fail();
    }

    if (!readDouble(parsed.realWorldUnits) // paper_units (142)
        || !readDouble(parsed.drawingUnits) // drawing_units (143)
        || !readText(parsed.currentStyleSheet) // stylesheet (7)
        || !readShort(parsed.scaleType)
        || !readDouble(parsed.scaleFactor)
        || !readDouble(parsed.paperImageOriginX)
        || !readDouble(parsed.paperImageOriginY))
        return fail();

    if (version >= DRW::AC1018 // R2004+
        && (!readShort(parsed.shadePlotMode)
            || !readShort(parsed.shadePlotResLevel)
            || !readShort(parsed.shadePlotCustomDPI)))
        return fail();

    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!bodyBuf->isGood() || !bodySBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd))
        return fail();

    // Common handle prefix is followed by the PLOTSETTINGS-specific handle
    // tail in the physical stream (libreDWG dwg.spec, PLOTSETTINGS).
    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*hBuf, version, parsed.objSize, bs,
                                  handleEndBit))
        return fail();
    seekObjectHandleStream(version, hBuf, parsed.objSize,
                           /*includeLegacyObjectSize=*/true);
    if (!hBuf->isGood())
        return fail();

    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    // AC1015 has an inline handle stream. Preserve the legacy parser's
    // compatibility policy, but independently qualify its common links only
    // when the body boundary and every common handle role are exact.
    std::uint32_t qualifiedParentHandle = 0;
    std::vector<std::uint32_t> qualifiedReactors;
    std::uint32_t qualifiedXDictHandle = 0;
    bool qualifiedLegacyLinks = false;
    if (version == DRW::AC1015 && parsed.objSize != 0
        && bodyBitOffset == parsed.objSize) {
        dwgBuffer qualifiedProbe = hBuf->forkIndependent();
        qualifiedLegacyLinks = readObjectCommonHandles(
            &qualifiedProbe, version, parsed.handle, parsed.numReactors,
            parsed.xDictFlag, &qualifiedParentHandle, &qualifiedReactors,
            &qualifiedXDictHandle, handleEndBit, true);
    }
    if (!readObjectCommonHandles(hBuf, version, parsed.handle, parsed.numReactors,
                                 parsed.xDictFlag,
                                 &parsedParentHandle, &parsedReactors,
                                 &parsedXDictHandle, handleEndBit))
        return fail();

    dwgBuffer plotHandleBuffer = hBuf->forkIndependent();
    dwgHandle parsedPlotViewHandle;
    dwgHandle parsedShadePlotHandle;
    if (version > DRW::AC1015
        && !readBoundedObjectHandle(plotHandleBuffer, parsed.handle, false,
                                    parsedPlotViewHandle, handleEndBit))
        return fail();
    if (version > DRW::AC1018
        && !readBoundedObjectHandle(plotHandleBuffer, parsed.handle, false,
                                    parsedShadePlotHandle, handleEndBit))
        return fail();
    if (!plotHandleBuffer.isGood())
        return fail();
    *hBuf = plotHandleBuffer;

    if (qualifiedLegacyLinks && hasOnlyByteAlignmentRemaining(hBuf)
        && qualifiedParentHandle == parsedParentHandle
        && qualifiedReactors == parsedReactors
        && qualifiedXDictHandle == parsedXDictHandle)
        parsed.setDwgCommonLinkTailValidated(true);
    parsed.parentHandle = parsedParentHandle;
    parsed.reactorHandles = std::move(parsedReactors);
    parsed.xDictHandle = parsedXDictHandle;
    parsed.plotViewHandle = parsedPlotViewHandle;
    parsed.shadePlotHandle = parsedShadePlotHandle;
    *this = std::move(parsed);
    return true;
    } catch (...) {
        return fail();
    }
}



bool DRW_PlotSettings::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                 dwgBufferW *strBuf,
                                 dwgBufferW *handleBuf) const {
    if (buf == nullptr
        || !dwgSafety::validReactorCount(numReactors)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1
        || !validUnsignedBitShort(plotLayoutFlags)
        || !validUnsignedBitShort(paperUnits)
        || !validUnsignedBitShort(plotRotation)
        || !validUnsignedBitShort(plotType)
        || !validUnsignedBitShort(scaleType)
        || (version >= DRW::AC1018
            && (!validUnsignedBitShort(shadePlotMode)
                || !validUnsignedBitShort(shadePlotResLevel)
                || !validUnsignedBitShort(shadePlotCustomDPI)))
        || !std::isfinite(marginLeft) || !std::isfinite(marginBottom)
        || !std::isfinite(marginRight) || !std::isfinite(marginTop)
        || !std::isfinite(paperWidth) || !std::isfinite(paperHeight)
        || !std::isfinite(plotOriginX) || !std::isfinite(plotOriginY)
        || !std::isfinite(windowMinX) || !std::isfinite(windowMinY)
        || !std::isfinite(windowMaxX) || !std::isfinite(windowMaxY)
        || !std::isfinite(realWorldUnits) || !std::isfinite(drawingUnits)
        || !std::isfinite(scaleFactor)
        || !std::isfinite(paperImageOriginX)
        || !std::isfinite(paperImageOriginY))
        return false;

    const bool separateStrings = strBuf != nullptr && strBuf != buf
        && version > DRW::AC1018;
    const bool separateHandles = handleBuf != nullptr && handleBuf != buf
        && version > DRW::AC1014;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *buf;
        if (separateStrings)
            stagedStrings = *strBuf;
        if (separateHandles && (!separateStrings || handleBuf != strBuf))
            stagedHandles = *handleBuf;
        dwgBufferW *sb = separateStrings ? &stagedStrings : &stagedBody;
        dwgBufferW *hb = !separateHandles ? &stagedBody
            : (separateStrings && handleBuf == strBuf
                ? &stagedStrings : &stagedHandles);

        // AcDbPlotSettings data, in the order specified by libreDWG dwg.spec
        // and shared by the prefix embedded in LAYOUT.
        sb->putVariableText(version, pageSetupName);
        sb->putVariableText(version, printerConfig);
        stagedBody.putBitShort(static_cast<std::uint16_t>(plotLayoutFlags));
        stagedBody.putBitDouble(marginLeft);
        stagedBody.putBitDouble(marginBottom);
        stagedBody.putBitDouble(marginRight);
        stagedBody.putBitDouble(marginTop);
        stagedBody.putBitDouble(paperWidth);
        stagedBody.putBitDouble(paperHeight);
        sb->putVariableText(version, paperSize);
        stagedBody.putBitDouble(plotOriginX);
        stagedBody.putBitDouble(plotOriginY);
        stagedBody.putBitShort(static_cast<std::uint16_t>(paperUnits));
        stagedBody.putBitShort(static_cast<std::uint16_t>(plotRotation));
        stagedBody.putBitShort(static_cast<std::uint16_t>(plotType));
        stagedBody.putBitDouble(windowMinX);
        stagedBody.putBitDouble(windowMinY);
        stagedBody.putBitDouble(windowMaxX);
        stagedBody.putBitDouble(windowMaxY);

        if (hasLegacyPlotViewName(version))
            sb->putVariableText(version, plotViewName);

        stagedBody.putBitDouble(realWorldUnits);
        stagedBody.putBitDouble(drawingUnits);
        sb->putVariableText(version, currentStyleSheet);
        stagedBody.putBitShort(static_cast<std::uint16_t>(scaleType));
        stagedBody.putBitDouble(scaleFactor);
        stagedBody.putBitDouble(paperImageOriginX);
        stagedBody.putBitDouble(paperImageOriginY);

        if (version >= DRW::AC1018) {
            stagedBody.putBitShort(static_cast<std::uint16_t>(shadePlotMode));
            stagedBody.putBitShort(static_cast<std::uint16_t>(shadePlotResLevel));
            stagedBody.putBitShort(static_cast<std::uint16_t>(shadePlotCustomDPI));
        }

        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), numReactors,
            xDictFlag, &reactorHandles, xDictHandle);
        if (version >= DRW::AC1018)
            hb->putHandle(writeHandleWithCode(
                plotViewHandle, DRW::DwgHardPointer));
        if (version > DRW::AC1018)
            hb->putHandle(writeHandleWithCode(
                shadePlotHandle, DRW::DwgSoftPointer));

        if (!stagedBody.isGood() || !sb->isGood() || !hb->isGood())
            return false;
        buf->swap(stagedBody);
        if (separateStrings)
            strBuf->swap(stagedStrings);
        if (separateHandles
            && (!separateStrings || handleBuf != strBuf))
            handleBuf->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_UCS::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 10:
        origin.x = reader->getDouble();
        break;
    case 20:
        origin.y = reader->getDouble();
        break;
    case 30:
        origin.z = reader->getDouble();
        break;
    case 11:
        xAxisDirection.x = reader->getDouble();
        break;
    case 21:
        xAxisDirection.y = reader->getDouble();
        break;
    case 31:
        xAxisDirection.z = reader->getDouble();
        break;
    case 12:
        yAxisDirection.x = reader->getDouble();
        break;
    case 22:
        yAxisDirection.y = reader->getDouble();
        break;
    case 32:
        yAxisDirection.z = reader->getDouble();
        break;
    case 13:
        orthoOrigin.x = reader->getDouble();
        break;
    case 23:
        orthoOrigin.y = reader->getDouble();
        break;
    case 33:
        orthoOrigin.z = reader->getDouble();
        break;
    case 71:
        // Group 71 is a repeated orthographic-option type paired with the
        // following 13/23/33 point. The shared DXF decoder owns tuple state;
        // it must not overwrite the distinct scalar group 79 field.
        break;
    case 79:
        orthoType = reader->getInt32();
        break;
    case 146:
        elevation = reader->getDouble();
        break;
    case 345:
        namedUcsHandle.ref = reader->getHandleString();
        break;
    case 346:
        baseUcsHandle.ref = reader->getHandleString();
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_UCS::validatePayloadFields() const {
    return validatePayloadFields(0x50u);
}

bool DRW_UCS::validatePayloadFields(unsigned int flagMask) const {
    const auto finiteCoord = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto fitsBitShort = [](int value) {
        return value >= 0
            && value <= static_cast<int>(std::numeric_limits<std::uint16_t>::max());
    };
    return finiteCoord(origin) && finiteCoord(xAxisDirection)
        && finiteCoord(yAxisDirection) && finiteCoord(orthoOrigin)
        && std::isfinite(elevation)
        && flags >= 0 && (static_cast<unsigned int>(flags) & ~flagMask) == 0u
        && fitsBitShort(orthoType)
        && orthographicOptions.size() <= kMaxOrthographicOptions
        && dwgSafety::validReactorCount(numReactors)
        && reactorHandles.size() <= dwgSafety::MaxReactorCount
        && xDictFlag <= 1
        && std::all_of(orthographicOptions.begin(), orthographicOptions.end(),
                       [&fitsBitShort, &finiteCoord](const DRW_UCSOrthoPoint& option) {
                           return fitsBitShort(option.type)
                               && finiteCoord(option.point);
                       });
}

bool DRW_UCS::validateDxf() const {
    const auto validDxfOption = [](const DRW_UCSOrthoPoint& option) {
        return option.type >= 1 && option.type <= 6;
    };
    return validatePayloadFields(0x70u)
        && flags <= std::numeric_limits<std::int16_t>::max()
        && orthoType <= std::numeric_limits<std::int16_t>::max()
        && std::all_of(orthographicOptions.begin(), orthographicOptions.end(),
                       validDxfOption)
        // Autodesk's UCS table-record DXF contract defines 346 as the
        // optional base-UCS reference but does not define a 345 field here.
        // namedUcsHandle is retained for the DWG handle stream only; do not
        // serialize it as an undocumented UCS table tag.
        && namedUcsHandle.ref == 0;
}

bool DRW_UCS::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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

    // Full UCS table-record decode (P4-04). Field order = libreDWG
    // dwg.spec:4293-4342 DWG_TABLE(UCS), binary (non-DXF) order:
    //   COMMON_TABLE_FLAGS(name); 3BD ucsorg/ucsxdir/ucsydir;
    //   SINCE R2000b: BD ucs_elevation FIRST, then BS UCSORTHOVIEW,
    //   then BS num_orthopts + repeat[BS type, 3BD pt] (DATA section);
    //   handle stream: owner, reactors, xdict, xref, base_ucs, named_ucs.
    DRW_UCS parsed;
    parsed.reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {//2007+
        sBuf = &sBuff; //separate buffer for strings
    }
    bool ret = parsed.DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing UCS **************************************\n");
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
    DRW_DBG("ucs name: "); DRW_DBG(parsedName); DRW_DBG("\n");

    // COMMON_TABLE_FLAGS tail (mirror DRW_Vport: 64-flag, xrefindex, 16-flag).
    int parsedFlags = 0;
    if (!readTableEntryXrefFlagsWithinBody(bodyBuf, version, bodyEnd,
                                           parsedFlags))
        return fail();

    DRW_Coord parsedOrigin{0.0, 0.0, 0.0};
    DRW_Coord parsedXAxisDirection{0.0, 0.0, 0.0};
    DRW_Coord parsedYAxisDirection{0.0, 0.0, 0.0};
    if (!read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                  parsedOrigin)
        || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                     parsedXAxisDirection)
        || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                     parsedYAxisDirection))
        return fail();

    DRW_Coord parsedOrthoOrigin{0.0, 0.0, 0.0};
    std::vector<DRW_UCSOrthoPoint> parsedOrthographicOptions;
    double parsedElevation = 0.0;
    int parsedOrthoType = 0;

    if (version > DRW::AC1014) { //R2000+ (SINCE R_2000b)
        std::int32_t parsedOrthoTypeValue = 0;
        if (!readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                     parsedElevation)
            || !readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                       parsedOrthoTypeValue))
            return fail();
        parsedOrthoType = parsedOrthoTypeValue;
        // num_orthopts array stays in the DATA section (before the handle
        // stream). Consume it to keep alignment; retain the first point.
        std::int32_t parsedOrthographicCount = 0;
        if (!readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                    parsedOrthographicCount)
            || parsedOrthographicCount < 0
            || static_cast<std::uint32_t>(parsedOrthographicCount)
                > kMaxOrthographicOptions
            || !countFitsObjectBody(bodyBuf, version, bodyEnd,
                                    parsedOrthographicCount, 8))
            return fail();
        const auto numOrthopts = static_cast<std::uint32_t>(
            parsedOrthographicCount);
        if (!DRW::reserve(parsedOrthographicOptions,
                          static_cast<int>(numOrthopts)))
            return fail();
        for (std::uint32_t i = 0; i < numOrthopts; ++i) {
            DRW_UCSOrthoPoint option;
            std::int32_t parsedOptionType = 0;
            if (!readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                        parsedOptionType)
                || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                             option.point))
                return fail();
            option.type = parsedOptionType;
            parsedOrthographicOptions.push_back(option);
        }
        if (!parsedOrthographicOptions.empty())
            parsedOrthoOrigin = parsedOrthographicOptions.front().point;
    }

    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!bodyBuf->isGood() || !bodySBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd))
        return fail();

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*hBuf, version, parsed.objSize, bs,
                                  handleEndBit))
        return fail();
    seekObjectHandleStream(version, hBuf, parsed.objSize);
    if (!hBuf->isGood())
        return fail();

    std::vector<DRW_DwgSubrecordRange> parsedHandleFieldSpans;
    const auto readUcsHandle = [version, baseHandle = parsed.handle,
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
        if (field.rawCode != expectedRole && !canonicalNull) {
            DRW_DBG("UCS handle role mismatch for ");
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
    if (!readUcsHandle("control", true, DRW::DwgSoftPointer,
                       parsedControlHandle)
        || !dwgSafety::validReactorCount(parsed.numReactors)
        || !DRW::reserve(parsedReactors, parsed.numReactors))
        return fail();
    for (std::int32_t index = 0; index < parsed.numReactors; ++index) {
        const std::string name = "reactor[" + std::to_string(index) + "]";
        dwgHandle reactor;
        if (!readUcsHandle(name.c_str(), false, DRW::DwgSoftPointer,
                           reactor))
            return fail();
        parsedReactors.push_back(reactor.ref);
    }
    if (parsed.xDictFlag != 1
        && !readUcsHandle("xdict", false, DRW::DwgHardOwnership,
                          parsedXDictHandle))
        return fail();

    // COMMON_TABLE_FLAGS always carries the external-reference block handle
    // after the optional extension dictionary, even when it is null. Unlike
    // the control handle, this and the remaining table handles are raw refs.
    dwgHandle parsedXrefBlockHandle;
    if (!readUcsHandle("xrefBlock", false, DRW::DwgHardPointer,
                       parsedXrefBlockHandle))
        return fail();

    dwgHandle parsedBaseUcsHandle;
    dwgHandle parsedNamedUcsHandle;
    if (version > DRW::AC1014) { //R2000+
        if (!readUcsHandle("baseUcs", false, DRW::DwgHardPointer,
                           parsedBaseUcsHandle)
            || !readUcsHandle("namedUcs", false, DRW::DwgHardPointer,
                              parsedNamedUcsHandle))
            return fail();
        DRW_DBG(" base UCS Handle: "); DRW_DBGHL(parsedBaseUcsHandle.code, parsedBaseUcsHandle.size, parsedBaseUcsHandle.ref); DRW_DBG("\n");
        DRW_DBG(" named UCS Handle: "); DRW_DBGHL(parsedNamedUcsHandle.code, parsedNamedUcsHandle.size, parsedNamedUcsHandle.ref); DRW_DBG("\n");
    }

    if (!buf->isGood() || !bodySBuf->isGood() || !hBuf->isGood())
        return fail();

    parsed.name = std::move(parsedName);
    parsed.flags = parsedFlags;
    parsed.origin = parsedOrigin;
    parsed.xAxisDirection = parsedXAxisDirection;
    parsed.yAxisDirection = parsedYAxisDirection;
    parsed.orthoOrigin = parsedOrthoOrigin;
    parsed.elevation = parsedElevation;
    parsed.orthoType = parsedOrthoType;
    parsed.orthographicOptions = std::move(parsedOrthographicOptions);
    parsed.parentHandle = parsedControlHandle.ref;
    parsed.reactorHandles = std::move(parsedReactors);
    parsed.xDictHandle = parsedXDictHandle.ref;
    parsed.xrefBlockHandle = parsedXrefBlockHandle;
    parsed.baseUcsHandle = parsedBaseUcsHandle;
    parsed.namedUcsHandle = parsedNamedUcsHandle;
    parsed.m_dwgHandleFieldSpans = std::move(parsedHandleFieldSpans);
    if (!parsed.validatePayloadFields())
        return fail();
    *this = std::move(parsed);
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_View::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 40:
        size.y = reader->getDouble();
        break;
    case 41:
        size.x = reader->getDouble();
        break;
    case 10:
        center.x = reader->getDouble();
        break;
    case 20:
        center.y = reader->getDouble();
        break;
    case 11:
        viewDirectionFromTarget.x = reader->getDouble();
        break;
    case 21:
        viewDirectionFromTarget.y = reader->getDouble();
        break;
    case 31:
        viewDirectionFromTarget.z = reader->getDouble();
        break;
    case 12:
        targetPoint.x = reader->getDouble();
        break;
    case 22:
        targetPoint.y = reader->getDouble();
        break;
    case 32:
        targetPoint.z = reader->getDouble();
        break;
    case 42:
        lensLen = reader->getDouble();
        break;
    case 43:
        frontClippingPlaneOffset = reader->getDouble();
        break;
    case 44:
        backClippingPlaneOffset = reader->getDouble();
        break;
    case 50:
        twistAngle = reader->getDouble();
        break;
    case 71:
        viewMode = reader->getInt32();
        break;
    case 281:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            renderMode = static_cast<unsigned int>(value);
        }
        break;
    case 292:
        m_useDefaultLights = reader->getBool();
        break;
    case 282:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0,
                                   std::numeric_limits<std::uint8_t>::max(),
                                   value))
                return false;
            m_defaultLightingType = static_cast<std::uint8_t>(value);
        }
        break;
    case 141:
        m_brightness = reader->getDouble();
        break;
    case 142:
        m_contrast = reader->getDouble();
        break;
    case 63:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            m_ambientColorCmc = {};
            m_ambientColor = static_cast<std::uint32_t>(value);
        }
        break;
    case 421:
        if (!readDxfIntInRange(reader, 0, 0xFFFFFF, m_ambientColorRgb))
            return false;
        m_ambientColorCmc = {};
        break;
    case 431:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfAmbientColorNameBytes, m_ambientColorName,
                reader->getUtf8String()))
            return false;
        m_ambientColorCmc = {};
        break;
    case 332:
        m_backgroundHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 348:
        m_visualStyleHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 361:
        m_sunHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 334:
        m_liveSectionHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 72:
        hasUCS = reader->getBool();
        break;
    case 73:
        cameraPlottable = reader->getBool();
        break;
    case 110: case 120: case 130:
    case 111: case 121: case 131:
    case 112: case 122: case 132:
        readCoordTripletCode(code, reader, ucsOrigin, ucsXAxis, ucsYAxis);
        break;
    case 79:
        ucsOrthoType = reader->getInt32();
        break;
    case 146:
        ucsElevation = reader->getDouble();
        break;
    case 345:
        namedUCS_ID = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 346:
        baseUCS_ID = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_View::validatePayloadFields() const {
    return validatePayloadFields(0x51u);
}

bool DRW_View::validatePayloadFields(unsigned int flagMask) const {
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
    return finite2D(size) && finite2D(center)
        && finite3D(targetPoint) && finite3D(viewDirectionFromTarget)
        && finite3D(ucsOrigin) && finite3D(ucsXAxis) && finite3D(ucsYAxis)
        && std::isfinite(lensLen)
        && std::isfinite(frontClippingPlaneOffset)
        && std::isfinite(backClippingPlaneOffset)
        && std::isfinite(twistAngle) && std::isfinite(ucsElevation)
        && std::isfinite(m_brightness) && std::isfinite(m_contrast)
        && flags >= 0 && (static_cast<unsigned int>(flags) & ~flagMask) == 0u
        && viewMode >= 0 && (viewMode & ~0x17) == 0
        && renderMode <= std::numeric_limits<std::uint8_t>::max()
        && validUnsignedBitShort(ucsOrthoType)
        && fitsByte(static_cast<int>(m_defaultLightingType))
        && m_ambientColor <= std::numeric_limits<std::uint16_t>::max()
        && m_ambientColorRgb >= -1 && m_ambientColorRgb <= 0xFFFFFF
        && reactorHandles.size() <= dwgSafety::MaxReactorCount
        && xDictFlag <= 1;
}

bool DRW_View::validateDxf() const {
    return validatePayloadFields(0x71u)
        && validAmbientColorDxfProjection(m_ambientColorCmc,
                                          m_ambientColor, m_ambientColorRgb)
        && flags <= std::numeric_limits<std::int16_t>::max()
        && viewMode <= std::numeric_limits<std::int16_t>::max()
        && renderMode <= 6u
        && m_defaultLightingType <= 1u
        && ucsOrthoType <= std::numeric_limits<std::int16_t>::max()
        && m_ambientColor <= static_cast<std::uint32_t>(
            std::numeric_limits<std::int16_t>::max());
}

bool DRW_View::validateDxf(DRW::Version version) const {
    return validateDxf()
        && (version > DRW::AC1018
            ? validViewAmbientColorDxfProjection(
                  m_ambientColorCmc, m_ambientColor, m_ambientColorRgb,
                  m_ambientColorName)
            : isDefaultAmbientColorProjection(
                  m_ambientColorCmc, m_ambientColor, m_ambientColorRgb,
                  m_ambientColorName));
}

// VIEW DXF group 50 uses degrees; ODA 20.4.60 specifies DWG radians.
// Shared with writer admission so rejected selected records fail atomically.
bool drwHasEncodableDwgViewTwist(const DRW_View& view) noexcept {
    if (!std::isfinite(view.twistAngle)) return false;
    const double radians = view.twistAngle / ARAD;
    return view.twistAngle == 0.0 || (radians != 0.0
        && std::fpclassify(radians) != FP_SUBNORMAL);
}

bool DRW_View::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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

    DRW_View parsed;
    parsed.reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {//2007+
        sBuf = &sBuff; //separate buffer for strings
    }
    bool ret = parsed.DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing VIEW *********************************************\n");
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
    DRW_DBG("view name: "); DRW_DBG(parsedName); DRW_DBG("\n");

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

    double parsedSizeY = 0.0;
    double parsedSizeX = 0.0;
    DRW_Coord parsedCenter{0.0, 0.0, 0.0};
    DRW_Coord parsedTargetPoint{0.0, 0.0, 0.0};
    DRW_Coord parsedViewDirection{0.0, 0.0, 0.0};
    double parsedTwistAngle = 0.0;
    double parsedLensLen = 0.0;
    double parsedFrontClip = 0.0;
    double parsedBackClip = 0.0;
    if (!readBitDouble(parsedSizeY)
        || !readBitDouble(parsedSizeX)
        || !readRawPoint(parsedCenter)
        || !readPoint(parsedTargetPoint)
        || !readPoint(parsedViewDirection)
        || !readBitDouble(parsedTwistAngle)
        || !readBitDouble(parsedLensLen)
        || !readBitDouble(parsedFrontClip)
        || !readBitDouble(parsedBackClip))
        return fail();

    int parsedViewMode = 0;
    bool parsedBit = false;
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedBit))
        return fail();
    parsedViewMode |= parsedBit ? 1 : 0;       // DXF 71 bit 0 (1)
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedBit))
        return fail();
    parsedViewMode |= parsedBit ? 2 : 0;       // DXF 71 bit 1 (2)
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedBit))
        return fail();
    parsedViewMode |= parsedBit ? 4 : 0;       // DXF 71 bit 2 (4)
    // ODA 20.4.60: stored bit 3 is the opposite of DXF 71 bit 4 (16).
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedBit))
        return fail();
    if (!parsedBit)
        parsedViewMode |= 16;

    std::uint8_t parsedRenderMode = 0;
    if (version > DRW::AC1014
        && !readRawCharWithinBody(bodyBuf, version, bodyEnd,
                                  parsedRenderMode))
        return fail();
    bool parsedUseDefaultLights = true;
    std::uint8_t parsedDefaultLightingType = 1;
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
    if (version > DRW::AC1018) { //2007+
        if (!readBitWithinBody(bodyBuf, version, bodyEnd,
                               parsedUseDefaultLights)
            || !readRawCharWithinBody(bodyBuf, version, bodyEnd,
                                      parsedDefaultLightingType)
            || !readBitDouble(parsedBrightness)
            || !readBitDouble(parsedContrast)
            || !readCmColorWithinBounds(bodyBuf, bodySBuf, version,
                                        bodyEnd, stringEnd,
                                        parsedAmbientColor,
                                        &parsedAmbientColorRgb,
                                        &parsedAmbientColorName,
                                        &parsedAmbientColorBookName,
                                        &hasParsedAmbientColorRgb,
                                        &parsedAmbientColorMethod,
                                        &parsedAmbientColorFlags,
                                        &parsedAmbientColorRawIndex))
            return fail();
    }
    if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedBit))
        return fail();
    if (parsedBit)
        parsedFlags |= 1; // paper-space flag, code 70 bit 0
    else
        parsedFlags &= ~1;

    bool parsedHasUCS = false;
    DRW_Coord parsedUcsOrigin{0.0, 0.0, 0.0};
    DRW_Coord parsedUcsXAxis{0.0, 0.0, 0.0};
    DRW_Coord parsedUcsYAxis{0.0, 0.0, 0.0};
    double parsedUcsElevation = 0.0;
    int parsedUcsOrthoType = 1;
    if (version > DRW::AC1014) { //2000+
        if (!readBitWithinBody(bodyBuf, version, bodyEnd, parsedHasUCS))
            return fail();
        if (parsedHasUCS) {
            if (!readPoint(parsedUcsOrigin)
                || !readPoint(parsedUcsXAxis)
                || !readPoint(parsedUcsYAxis)
                || !readBitDouble(parsedUcsElevation))
                return fail();
            std::int32_t parsedUcsOrthoTypeValue = 0;
            if (!readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                        parsedUcsOrthoTypeValue))
                return fail();
            parsedUcsOrthoType = parsedUcsOrthoTypeValue;
        }
    }
    bool parsedCameraPlottable = false;
    if (version > DRW::AC1018) { //2007+
        if (!readBitWithinBody(bodyBuf, version, bodyEnd,
                               parsedCameraPlottable))
            return fail();
    }
    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!bodyBuf->isGood() || !bodySBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd))
        return fail();

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*hBuf, version, parsed.objSize, bs,
                                  handleEndBit))
        return fail();
    seekObjectHandleStream(version, hBuf, parsed.objSize);
    if (!hBuf->isGood())
        return fail();

    std::vector<DRW_DwgSubrecordRange> parsedHandleFieldSpans;
    const auto readViewHandle = [version, baseHandle = parsed.handle,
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
        const bool nullReference = field.ref == 0u && field.ref64 == 0u
            && field.size == 0u
            && (field.rawCode == DRW::DwgNullReference
                || (field.rawCode >= DRW::DwgSoftOwnership
                    && field.rawCode <= DRW::DwgHardPointer));
        if (field.rawCode != expectedRole && !nullReference) {
            DRW_DBG("VIEW handle role mismatch for ");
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
    if (!readViewHandle("control", true, DRW::DwgSoftPointer,
                        parsedControlHandle)
        || !dwgSafety::validReactorCount(parsed.numReactors)
        || !DRW::reserve(parsedReactors, parsed.numReactors))
        return fail();
    for (std::int32_t index = 0; index < parsed.numReactors; ++index) {
        const std::string spanName =
            "reactor[" + std::to_string(index) + "]";
        dwgHandle reactor;
        if (!readViewHandle(spanName.c_str(), false,
                            DRW::DwgSoftPointer, reactor))
            return fail();
        parsedReactors.push_back(reactor.ref);
    }
    if (parsed.xDictFlag != 1
        && !readViewHandle("xdict", false, DRW::DwgHardOwnership,
                           parsedXDictHandle))
        return fail();
    // COMMON_TABLE_FLAGS carries the external-reference block handle for all
    // R13+ table records, including views that have no associated UCS.
    dwgHandle parsedXrefBlockHandle;
    if (!readViewHandle("xrefBlock", false, DRW::DwgHardPointer,
                        parsedXrefBlockHandle))
        return fail();
    dwgHandle parsedBackgroundHandle;
    dwgHandle parsedVisualStyleHandle;
    dwgHandle parsedSunHandle;
    if (version > DRW::AC1018) { //2007+
        if (!readViewHandle("background", false, DRW::DwgSoftPointer,
                            parsedBackgroundHandle)
            || !readViewHandle("visualStyle", false, DRW::DwgHardPointer,
                               parsedVisualStyleHandle)
            || !readViewHandle("sun", false, DRW::DwgHardOwnership,
                               parsedSunHandle))
            return fail();
    }
    dwgHandle parsedBaseUcsHandle;
    dwgHandle parsedNamedUcsHandle;
    if (version > DRW::AC1014 && parsedHasUCS) { // R2000+ associated UCS
        if (!readViewHandle("baseUcs", false, DRW::DwgHardPointer,
                            parsedBaseUcsHandle))
            return fail();
        if (!readViewHandle("namedUcs", false,
                            DRW::DwgHardPointer, parsedNamedUcsHandle))
            return fail();
    }

    dwgHandle parsedLiveSectionHandle;
    if (version > DRW::AC1018) { //2007+
        if (!readViewHandle("liveSection", false, DRW::DwgSoftPointer,
                            parsedLiveSectionHandle))
            return fail();
    }
    if (!buf->isGood() || !bodySBuf->isGood() || !hBuf->isGood())
        return fail();

    parsed.name = std::move(parsedName);
    parsed.flags = parsedFlags;
    parsed.size.y = parsedSizeY;
    parsed.size.x = parsedSizeX;
    parsed.center = parsedCenter;
    parsed.targetPoint = parsedTargetPoint;
    parsed.viewDirectionFromTarget = parsedViewDirection;
    parsedTwistAngle *= ARAD;
    if (!std::isfinite(parsedTwistAngle)) return fail();
    parsed.twistAngle = parsedTwistAngle;
    parsed.lensLen = parsedLensLen;
    parsed.frontClippingPlaneOffset = parsedFrontClip;
    parsed.backClippingPlaneOffset = parsedBackClip;
    parsed.viewMode = parsedViewMode;
    parsed.renderMode = parsedRenderMode;
    parsed.hasUCS = parsedHasUCS;
    parsed.cameraPlottable = parsedCameraPlottable;
    parsed.ucsOrigin = parsedUcsOrigin;
    parsed.ucsXAxis = parsedUcsXAxis;
    parsed.ucsYAxis = parsedUcsYAxis;
    parsed.ucsElevation = parsedUcsElevation;
    parsed.ucsOrthoType = parsedUcsOrthoType;
    parsed.m_useDefaultLights = parsedUseDefaultLights;
    parsed.m_defaultLightingType = parsedDefaultLightingType;
    parsed.m_brightness = parsedBrightness;
    parsed.m_contrast = parsedContrast;
    parsed.m_ambientColor = parsedAmbientColor;
    parsed.m_ambientColorRgb = hasParsedAmbientColorRgb
        ? parsedAmbientColorRgb : -1;
    parsed.m_ambientColorName = colorBookEntryName(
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
    parsed.parentHandle = parsedControlHandle.ref;
    parsed.reactorHandles = std::move(parsedReactors);
    parsed.xDictHandle = parsedXDictHandle.ref;
    parsed.xrefBlockHandle = parsedXrefBlockHandle;
    parsed.m_backgroundHandle = parsedBackgroundHandle.ref;
    parsed.m_visualStyleHandle = parsedVisualStyleHandle.ref;
    parsed.m_sunHandle = parsedSunHandle.ref;
    parsed.m_dwgHandleFieldSpans = std::move(parsedHandleFieldSpans);
    parsed.baseUCS_ID = parsedBaseUcsHandle.ref;
    parsed.namedUCS_ID = parsedNamedUcsHandle.ref;
    parsed.m_liveSectionHandle = parsedLiveSectionHandle.ref;
    if (!parsed.validatePayloadFields())
        return fail();
    *this = std::move(parsed);
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_AppId::parseCode(int code,
                          const std::unique_ptr<dxfReader>& reader) {
    if (code == 71) {
        const std::int32_t value = reader->getInt32();
        if (value < 0 || value > std::numeric_limits<std::uint8_t>::max())
            return false;
        unknown71 = static_cast<std::uint8_t>(value);
        return true;
    }
    return DRW_TableEntry::parseCode(code, reader);
}

bool DRW_AppId::validatePayloadFields() const {
    return flags >= 0 && (flags & ~0x50) == 0
        && dwgSafety::validReactorCount(numReactors)
        && reactorHandles.size() <= dwgSafety::MaxReactorCount
        && xDictFlag <= 1;
}

bool DRW_AppId::validateDxf() const {
    // DXF documents bit 32 (resolved externally dependent xref) as well as
    // 16/64. Keep this domain separate from native DWG qualification.
    return flags >= 0 && (flags & ~0x70) == 0
        && dwgSafety::validReactorCount(numReactors)
        && reactorHandles.size() <= dwgSafety::MaxReactorCount
        && xDictFlag <= 1
        && flags <= std::numeric_limits<std::int16_t>::max();
}

bool DRW_AppId::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    DRW_DBG("\n***************************** parsing app Id *********************************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = *sBuf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();

    UTF8STRING parsedName;
    if (!readDwgNameWithSource(version, bodyBuf, bodyStringBuf, bodyEnd,
            stringEnd, oType, 67, handle, parsedName, m_dwgNameSource))
        return fail();

    if (objectBodyIsEmpty(bodyBuf, version, bodyEnd)) {
        std::uint32_t parsedParentHandle = 0;
        std::vector<std::uint32_t> parsedReactors;
        std::uint32_t parsedXDictHandle = 0;
        if (!readEmptyTableEntryHandleTail(
                version, buf, objSize, bs, handle, numReactors, xDictFlag,
                parsedParentHandle, parsedReactors, parsedXDictHandle))
            return fail();
        name = std::move(parsedName);
        flags = 0;
        parentHandle = parsedParentHandle;
        reactorHandles = std::move(parsedReactors);
        xDictHandle = parsedXDictHandle;
        return true;
    }

    int parsedFlags = 0;
    std::uint8_t parsedUnknown71 = 0;
    if (!readTableEntryXrefFlagsWithinBody(bodyBuf, version, bodyEnd,
                                           parsedFlags)
        || !readRawCharWithinBody(bodyBuf, version, bodyEnd, parsedUnknown71)
        || !bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = version > DRW::AC1018 ? &hBuff : buf;
    seekObjectHandleStream(version, hBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle,
                                       &parsedReactors, &parsedXDictHandle))
        return fail();

    dwgHandle ignoredXref;
    if (!readDwgObjectHandleWithinFrame(version, *hBuf, false, ignoredXref)
        || !hBuf->isGood())
        return fail();

    name = std::move(parsedName);
    flags = parsedFlags;
    unknown71 = parsedUnknown71;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    if (!buf->isGood() || !bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !hBuf->isGood() || !validatePayloadFields())
        return fail();
    return true;
    } catch (...) {
        return fail();
    }
}

// ---------------------------------------------------------------------------
// encodeDwg implementations for table entry classes
// ---------------------------------------------------------------------------

// Reserved control-object handles (mirrors dwgwriter15.cpp constants).
