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
using drw_detail::countFitsObjectBody;
using drw_detail::currentObjectDwgBit;
using drw_detail::dictionaryBitRangeAvailable;
using drw_detail::hasOnlyByteAlignmentRemaining;
using drw_detail::makeRefW;
using drw_detail::minimumHandleCountBudgetWithin;
using drw_detail::objectBodyFitsSize;
using drw_detail::objectCurrentBit;
using drw_detail::objectHandleStreamEndBit;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::read2RawDoubleWithinBody;
using drw_detail::read3BitDoubleWithinBody;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readHandleWithinBody;
using drw_detail::readObjectCommonHandles;
using drw_detail::readRawCharWithinBody;
using drw_detail::readRepresentableObjectHandleRefTransactional;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;

namespace {

constexpr std::int32_t kMaxMTextObjectColumnHeights = 4096;

constexpr std::int32_t kMaxStoredObjectContextPoints = 4096;

bool readVariableTextWithinBody(dwgBuffer *buf, dwgBuffer *stringBuf,
                                DRW::Version version, std::uint32_t objSize,
                                UTF8STRING& value) {
    return readVariableTextWithinBounds(buf, stringBuf, version, objSize,
                                        objSize, value);
}

} // namespace

bool DRW_UnderlayDefinition::parseCode(int code,
                                       const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedFilenameBytes, filename,
                reader->getUtf8String()))
            return false;
        break;
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedSheetNameBytes, sheetName,
                reader->getUtf8String()))
            return false;
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_UnderlayDefinition::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                       dwgBufferW *strBuf,
                                       dwgBufferW *handleBuf) const {
    if (buf == nullptr || !dwgSafety::validReactorCount(reactorCount())
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;
    try {
        dwgBufferW *const callerBody = buf;
        dwgBufferW *const callerStringDest =
            (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
        dwgBufferW *const callerHandleDest =
            (handleBuf != nullptr && version > DRW::AC1014)
                ? handleBuf : callerBody;
        const bool separateStrings = callerStringDest != callerBody;
        const bool separateHandles = callerHandleDest != callerBody
            && callerHandleDest != callerStringDest;
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedStrings;
        dwgBufferW stagedHandles;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        dwgBufferW *sb = separateStrings ? &stagedStrings : buf;
        dwgBufferW *hb = separateHandles ? &stagedHandles
            : callerHandleDest == callerStringDest && separateStrings
                ? &stagedStrings : buf;

        sb->putVariableText(version, filename);
        sb->putVariableText(version, sheetName);

        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), reactorCount(),
            extensionDictionaryFlag(), &reactorHandles, xDictHandle);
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

// SCALE (AcDbScale) — annotation-scale entry, ODA §20.4.92,
// libreDWG dwg2.spec:1195-1203:
//   BS  flag           (always 0, group code 70)
//   T   name           (e.g. "1:48", group code 300)
//   BD  paperUnits     (numerator,  group code 140)
//   BD  drawingUnits   (denominator, group code 141)
//   B   isUnitScale    (true for the 1:1 entry, group code 290)
//   START_OBJECT_HANDLE_STREAM (parent dictionary, reactors, xdic)
bool DRW_Scale::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 70:
        flag = reader->getInt32();
        break;
    case 140: {
        const double parsedPaperUnits = reader->getDouble();
        if (!std::isfinite(parsedPaperUnits) || parsedPaperUnits <= 0.0)
            return false;
        paperUnits = parsedPaperUnits;
        break;
    }
    case 141: {
        const double parsedDrawingUnits = reader->getDouble();
        if (!std::isfinite(parsedDrawingUnits) || parsedDrawingUnits <= 0.0)
            return false;
        drawingUnits = parsedDrawingUnits;
        break;
    }
    case 290:
        isUnitScale = reader->getBool();
        break;
    case 300: {
        std::string value = reader->getUtf8String();
        if (!replaceDxfRetainedNameField(reader, std::move(value)))
            return false;
        break;
    }
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_Scale::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto clearState = [this]() {
        DRW_TableEntry::reset();
        tType = DRW::SCALE;
        flag = 0;
        name.clear();
        paperUnits = 1.0;
        drawingUnits = 1.0;
        isUnitScale = false;
    };
    const auto fail = [buf, &clearState]() {
        if (buf != nullptr)
            buf->invalidate();
        clearState();
        return false;
    };
    if (buf == nullptr)
        return fail();
    clearState();
    try {
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {  // 2007+ uses separate string stream
        sBuf = &sBuff;
    }
    if (!DRW_TableEntry::parseDwg(version, buf, sBuf, bs))
        return fail();
    DRW_DBG("\n***************************** parsing SCALE (AcDbScale) ******************\n");

    dwgBuffer bodyBuff = *buf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuff : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, sBuff, objSize, bodyEnd, stringEnd))
        return fail();
    std::int32_t parsedFlag = 0;
    double parsedPaperUnits = 1.0;
    double parsedDrawingUnits = 1.0;
    bool parsedIsUnitScale = false;
    UTF8STRING parsedName;
    const auto readText = [version, bodyBuf, sBuf, bodyEnd, stringEnd](
                              UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, sBuf, version, bodyEnd,
                                            stringEnd, value);
    };
    const auto readFiniteBitDouble = [bodyBuf, version, bodyEnd](double& value) {
        return readBitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && std::isfinite(value) && value > 0.0;
    };
    if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedFlag)) {
        return fail();
    }
    if (!readText(parsedName)) {
        return fail();
    }
    if (!readFiniteBitDouble(parsedPaperUnits)
        || !readFiniteBitDouble(parsedDrawingUnits)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, parsedIsUnitScale)) {
        return fail();
    }

    DRW_DBG("SCALE name='"); DRW_DBG(parsedName.c_str());
    DRW_DBG("' paper="); DRW_DBG(parsedPaperUnits);
    DRW_DBG(" drawing="); DRW_DBG(parsedDrawingUnits);
    DRW_DBG(" unitScale="); DRW_DBG(parsedIsUnitScale ? 1 : 0);
    DRW_DBG("\n");

    // The body is followed by the standard OBJECTS handle stream. Legacy
    // records keep their fields inline; every R13+ record exposes the absolute
    // handle-stream bit offset in objSize, even when the body was only partially
    // decoded.
    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = version > DRW::AC1018 ? &hBuff : buf;
    seekObjectHandleStream(version, hBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!this->readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle)
        || !bodyBuf->isGood() || !sBuf->isGood() || !hBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || (version > DRW::AC1018
            && !objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd))) {
        return fail();
    }

    flag = static_cast<std::uint16_t>(parsedFlag);
    name = parsedName;
    paperUnits = parsedPaperUnits;
    drawingUnits = parsedDrawingUnits;
    isUnitScale = parsedIsUnitScale;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

void DRW_ObjectContextData::reset() {
    DRW_TableEntry::reset();
    tType = DRW::OBJECTCONTEXTDATA;
    m_classVersion = 0;
    m_hasFileToExtensionDictionary = true;
    m_defaultFlag = false;
    m_scaleHandle = 0;
    m_blockHandle = 0;
    m_annotatedHandle = 0;
    m_horizontalMode = 0;
    m_attachment = 0;
    m_rotation = 0.0;
    m_insertionPoint = DRW_Coord();
    m_alignmentPoint = DRW_Coord();
    m_xAxisDir = DRW_Coord(1.0, 0.0, 0.0);
    m_rectangleWidth = 0.0;
    m_rectangleHeight = 0.0;
    m_extentsWidth = 0.0;
    m_extentsHeight = 0.0;
    m_columnType = 0;
    m_columnHeightCount = 0;
    m_fragmentCount = 0;
    m_columnWidth = 0.0;
    m_columnGutter = 0.0;
    m_columnAutoHeight = false;
    m_columnFlowReversed = false;
    m_columnHeights.clear();
    m_embeddedScaleEnabled = false;
    m_embeddedScaleFlag = 0;
    m_embeddedScaleName.clear();
    m_embeddedScalePaperUnits = 1.0;
    m_embeddedScaleDrawingUnits = 1.0;
    m_embeddedScaleUnitScale = false;
    m_definitionPoint = DRW_Coord();
    m_isDefaultTextLocation = false;
    m_textRotation = 0.0;
    m_unknown293 = false;
    m_dimTofl = false;
    m_dimOsxd = false;
    m_dimAtFit = false;
    m_dimTix = false;
    m_dimTMove = false;
    m_overrideCode = 0;
    m_hasArrow2 = false;
    m_flipArrow2 = false;
    m_flipArrow1 = false;
    m_featureLocationPoint = DRW_Coord();
    m_leaderEndpoint = DRW_Coord();
    m_leaderPoints.clear();
    m_leaderUnknown290 = false;
    m_leaderXDir = DRW_Coord(1.0, 0.0, 0.0);
    m_leaderInsertionOffset = DRW_Coord();
    m_leaderEndpointProjection = DRW_Coord();
    m_blkRefRotation = 0.0;
    m_blkRefInsertionPoint = DRW_Coord();
    m_blkRefScale = DRW_Coord(1.0, 1.0, 1.0);
    m_fcfLocation = DRW_Coord();
    m_fcfHorizontalDirection = DRW_Coord(1.0, 0.0, 0.0);
}

bool DRW_ObjectContextData::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr) {
        return fail();
    }
    try {
    reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing OBJECTCONTEXTDATA shell ***********\n");
    if (!ret) {
        return fail();
    }

    std::uint32_t bodyEnd = objSize;
    std::uint32_t stringEnd = objSize;
    if (version > DRW::AC1018 && objSize != 0) {
        dwgBuffer stringBounds = *sBuf;
        std::uint64_t stringStartBit = 0;
        std::uint64_t stringEndBit = 0;
        if (!stringBounds.getR2007StringStreamBounds(
                objSize, stringStartBit, stringEndBit)
            || stringStartBit > objSize || stringEndBit > objSize
            || stringEndBit < stringStartBit
            || stringStartBit > std::numeric_limits<std::uint32_t>::max()
            || stringEndBit > std::numeric_limits<std::uint32_t>::max()
            || currentObjectDwgBit(&stringBounds) != stringStartBit)
            return fail();
        bodyEnd = static_cast<std::uint32_t>(stringStartBit);
        stringEnd = static_cast<std::uint32_t>(stringEndBit);
    }

    auto currentBit = [&]() -> std::uint64_t {
        return currentObjectDwgBit(buf);
    };
    auto hasBody = [&]() -> bool {
        return bodyEnd == 0 || currentBit() < bodyEnd;
    };
    const bool hasShell = hasBody();
    // Read a complete field on a fork and publish the cursor only after its
    // selected wire width and payload have both been validated.  A single
    // `hasBody()` bit is insufficient for variable-width DWG primitives: a
    // truncated BS/BL/BD/3BD could otherwise consume the following handles.
    // The pre-check uses the minimum selector width; compressed values are
    // allowed to use their shorter constant/RC forms. The post-check catches
    // a selected payload that crosses the framed object boundary.
    auto readBodyValue = [&](std::uint64_t minimumBits, const auto& reader,
                             auto& target) {
        if (!hasBody() || !dictionaryBitRangeAvailable(
                buf, version, bodyEnd, minimumBits)) {
            return false;
        }
        dwgBuffer probe = buf->forkIndependent();
        auto value = reader(probe);
        if (!probe.isGood()
            || !objectBodyFitsSize(currentObjectDwgBit(&probe), bodyEnd))
            return false;
        *buf = probe;
        target = std::move(value);
        return true;
    };
    const auto readBodyBit = [&](bool& target) {
        return readBodyValue(1, [](dwgBuffer& reader) {
            return reader.getBit() != 0;
        }, target);
    };
    const auto readBodyBitShort = [&](std::uint16_t& target) {
        return readBodyValue(2, [](dwgBuffer& reader) {
            return reader.getBitShort();
        }, target);
    };
    const auto readBodyBitLong = [&](std::int32_t& target) {
        return readBodyValue(2, [](dwgBuffer& reader) {
            return reader.getBitLong();
        }, target);
    };
    const auto readBodyBitDouble = [&](double& target) {
        double parsed = 0.0;
        if (!readBodyValue(2, [](dwgBuffer& reader) {
                return reader.getBitDouble();
            }, parsed)
            || !std::isfinite(parsed))
            return false;
        target = parsed;
        return true;
    };
    const auto readBody3BitDouble = [&](DRW_Coord& target) {
        DRW_Coord parsed;
        if (!readBodyValue(6, [](dwgBuffer& reader) {
                return reader.get3BitDouble();
            }, parsed)
            || !std::isfinite(parsed.x)
            || !std::isfinite(parsed.y)
            || !std::isfinite(parsed.z))
            return false;
        target = parsed;
        return true;
    };
    const auto readBody2RawDouble = [&](DRW_Coord& target) {
        DRW_Coord parsed;
        if (!readBodyValue(128, [](dwgBuffer& reader) {
                return reader.get2RawDouble();
            }, parsed)
            || !std::isfinite(parsed.x)
            || !std::isfinite(parsed.y))
            return false;
        target = parsed;
        return true;
    };
    const auto readBodyRawChar = [&](std::uint8_t& target) {
        return readBodyValue(8, [](dwgBuffer& reader) {
            return reader.getRawChar8();
        }, target);
    };
    const auto readBodyText = [&](UTF8STRING& target) {
        if (version > DRW::AC1018) {
            // A modern context may omit the detached string stream. The
            // body still remains independently bounded, so an empty stream
            // is valid even when no body bits remain.
            if (objSize != 0 && currentObjectDwgBit(sBuf) == stringEnd) {
                target.clear();
                return true;
            }
            return readVariableTextWithinBounds(buf, sBuf, version,
                                                bodyEnd, stringEnd, target);
        }
        if (!hasBody())
            return false;
        return readVariableTextWithinBody(buf, sBuf, version, bodyEnd, target);
    };
    auto readDimensionBody = [&]() {
        return readBody2RawDouble(m_definitionPoint)
            && readBodyBit(m_isDefaultTextLocation)
            && readBodyBitDouble(m_textRotation)
            && readBodyBit(m_unknown293)
            && readBodyBit(m_dimTofl)
            && readBodyBit(m_dimOsxd)
            && readBodyBit(m_dimAtFit)
            && readBodyBit(m_dimTix)
            && readBodyBit(m_dimTMove)
            && readBodyRawChar(m_overrideCode)
            && readBodyBit(m_hasArrow2)
            && readBodyBit(m_flipArrow2)
            && readBodyBit(m_flipArrow1);
    };

    if (hasShell
        && (!readBodyBitShort(m_classVersion)
            || (version >= DRW::AC1024
                && !readBodyBit(m_hasFileToExtensionDictionary))
            || !readBodyBit(m_defaultFlag)))
        return fail();

    // The class-version/default fields are the stable context shell. A
    // shell-only record ends here; only a remaining bit range is a kind body.
    const bool hasTypedBody = hasBody();
    if (hasTypedBody) {
        switch (m_kind) {
    case Kind::Text: {
        dwgBuffer textBodyStart = buf->forkIndependent();
        const bool textBodyComplete =
            readBodyBitShort(m_horizontalMode)
            && readBodyBitDouble(m_rotation)
            && readBody2RawDouble(m_insertionPoint)
            && readBody2RawDouble(m_alignmentPoint);
        if (!textBodyComplete) {
            *buf = textBodyStart;
            m_kind = Kind::Unknown;
            m_horizontalMode = 0;
            m_rotation = 0.0;
            m_insertionPoint = DRW_Coord();
            m_alignmentPoint = DRW_Coord();
            DRW_DBG("OBJECTCONTEXTDATA text body retained raw: incomplete typed field sequence\n");
        }
        break;
    }
    case Kind::MText:
        if (!readBodyBitLong(m_attachment)
            || !readBody3BitDouble(m_xAxisDir)
            || !readBody3BitDouble(m_insertionPoint)
            || !readBodyBitDouble(m_rectangleWidth)
            || !readBodyBitDouble(m_rectangleHeight)
            || !readBodyBitDouble(m_extentsWidth)
            || !readBodyBitDouble(m_extentsHeight)
            || !readBodyBitLong(m_columnType))
            return fail();
        if (m_columnType != 0) {
            std::int32_t declaredCount = 0;
            if (!readBodyBitLong(declaredCount))
                return fail();
            const std::int32_t safeCount = declaredCount <= 0
                ? 0
                : std::min(declaredCount,
                           static_cast<std::int32_t>(dwgSafety::MaxOwnedObjectCount));
            if (m_columnType == 1)
                m_fragmentCount = safeCount;
            else
                m_columnHeightCount = safeCount;

            if (!readBodyBitDouble(m_columnWidth)
                || !readBodyBitDouble(m_columnGutter)
                || !readBodyBit(m_columnAutoHeight)
                || !readBodyBit(m_columnFlowReversed))
                return fail();

            if (m_columnType == 2 && !m_columnAutoHeight) {
                if (!countFitsObjectBody(buf, version, bodyEnd,
                                         m_columnHeightCount, 2))
                    return fail();
                if (!DRW::reserve(
                        m_columnHeights,
                        std::min(m_columnHeightCount,
                                 kMaxMTextObjectColumnHeights)))
                    return fail();
                for (std::int32_t i = 0;
                     i < m_columnHeightCount && i < kMaxMTextObjectColumnHeights;
                     ++i) {
                    double height = 0.0;
                    if (!readBodyBitDouble(height))
                        return fail();
                    m_columnHeights.push_back(height);
                }
            }
        }
        break;
    case Kind::MTextAttribute:
        if (!readBodyBitShort(m_horizontalMode)
            || !readBodyBitDouble(m_rotation)
            || !readBody2RawDouble(m_insertionPoint)
            || !readBody2RawDouble(m_alignmentPoint)
            || !readBodyBit(m_embeddedScaleEnabled))
            return fail();
        if (m_embeddedScaleEnabled) {
            if (!readBodyBitShort(m_embeddedScaleFlag)
                || !readBodyText(m_embeddedScaleName)
                || !readBodyBitDouble(m_embeddedScalePaperUnits)
                || !readBodyBitDouble(m_embeddedScaleDrawingUnits)
                || !readBodyBit(m_embeddedScaleUnitScale))
                return fail();
        }
        break;
    case Kind::OrdinateDimension:
        if (!readDimensionBody()
            || !readBody3BitDouble(m_featureLocationPoint)
            || !readBody3BitDouble(m_leaderEndpoint))
            return fail();
        break;
    case Kind::AlignedDimension:
    case Kind::AngularDimension:
    case Kind::RadialDimension:
    case Kind::LargeRadialDimension:
    case Kind::DiameterDimension:
        if (!readDimensionBody())
            return fail();
        break;
    case Kind::Leader:
        // AcDbLeaderObjectContextData. Field order per LibreDWG
        // dwg2.spec DWG_OBJECT(LEADEROBJECTCONTEXTDATA): BL num_points,
        // num_points x 3BD points, 3BD x_direction, B b290, 3BD inspt_offset,
        // 3BD endptproj.
        {
            std::int32_t pointCount = 0;
            if (!readBodyBitLong(pointCount)
                || pointCount < 0
                || pointCount > (1 << 20)
                || !countFitsObjectBody(buf, version, bodyEnd, pointCount, 6))
                return fail();
            if (!DRW::reserve(
                    m_leaderPoints,
                    std::min(pointCount, kMaxStoredObjectContextPoints)))
                return fail();
            for (std::int32_t i = 0; i < pointCount; ++i) {
                DRW_Coord point;
                if (!readBody3BitDouble(point))
                    return fail();
                if (i < kMaxStoredObjectContextPoints)
                    m_leaderPoints.push_back(point);
            }
            if (!readBody3BitDouble(m_leaderXDir)
                || !readBodyBit(m_leaderUnknown290)
                || !readBody3BitDouble(m_leaderInsertionOffset)
                || !readBody3BitDouble(m_leaderEndpointProjection))
                return fail();
        }
        break;
    case Kind::BlockReference:
        if (!readBodyBitDouble(m_blkRefRotation)
            || !readBody3BitDouble(m_blkRefInsertionPoint)
            || !readBodyBitDouble(m_blkRefScale.x)
            || !readBodyBitDouble(m_blkRefScale.y)
            || !readBodyBitDouble(m_blkRefScale.z))
            return fail();
        break;
    case Kind::Fcf:
        if (!readBody3BitDouble(m_fcfLocation)
            || !readBody3BitDouble(m_fcfHorizontalDirection))
            return fail();
        break;
    case Kind::MLeader:
        // The local oracles expose no stable typed body fields beyond the
        // class-version/default shell; retain the version-specific body raw.
        break;
    case Kind::AnnotScale:
    case Kind::Unknown:
    default:
        break;
        }
    }

    // R2007+ embedded scale text is optional and remains on the raw shelf when
    // its separate string stream cannot be decoded; the binary body and handle
    // cursors are the framing contract enforced here.
    if (!buf->isGood() || !sBuf->isGood())
        return fail();

    // Object-context readers intentionally tolerate body under-decode: the
    // stable metadata is in the common preamble and trailing handles, while the
    // original raw bytes are still delivered through addUnsupportedObject.  Re-
    // anchor to objSize whenever present (R2000+ and R2010+), matching the TS
    // oracle's readObjectHandleData behavior and avoiding handle-shift bugs.
    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                 &parsedParentHandle, &parsedReactors,
                                 &parsedXDictHandle, handleEndBit))
        return fail();

    auto readOptionalHandle = [&](std::uint32_t& value) {
        std::uint64_t currentHandleBit = 0;
        if (!objectCurrentBit(hBuff, currentHandleBit)
            || currentHandleBit > handleEndBit)
            return false;
        // Handle headers are byte-sized. A frame may retain the final
        // alignment bits after the last optional handle; this is not a
        // partial handle and was accepted by the legacy reader.
        if (currentHandleBit == handleEndBit
            || handleEndBit - currentHandleBit < 8u) {
            value = 0;
            return true;
        }
        return readRepresentableObjectHandleRefTransactional(
            &hBuff, value, handleEndBit);
    };
    std::uint32_t scaleHandle = 0;
    if (!readOptionalHandle(scaleHandle))
        return fail();
    std::uint32_t blockHandle = 0;
    if (isDimensionFamily() && hBuff.isGood()
        && !readOptionalHandle(blockHandle))
        return fail();
    if (!hBuff.isGood())
        return fail();

    const std::uint64_t bodyBitOffset = currentObjectDwgBit(buf);
    if (!buf->isGood() || !sBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd)) {
        return fail();
    }

    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    m_annotatedHandle = static_cast<std::uint32_t>(parsedParentHandle);
    m_scaleHandle = scaleHandle;
    m_blockHandle = blockHandle;

    DRW_DBG("OBJECTCONTEXTDATA kind="); DRW_DBG(static_cast<int>(m_kind));
    DRW_DBG(" handle="); DRW_DBG(handle);
    DRW_DBG(" scale="); DRW_DBG(m_scaleHandle);
    DRW_DBG("\n");
    // The typed body remains best-effort, but malformed framing and handle
    // tails must not publish a partial context record.
    if (!buf->isGood() || !sBuf->isGood() || !hBuff.isGood())
        return fail();
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_Group::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 300:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedDescriptionBytes, m_description,
                reader->getUtf8String()))
            return false;
        break;
    case 70:
        m_isUnnamed = reader->getInt32() != 0;
        break;
    case 71:
        m_selectable = reader->getInt32() != 0;
        break;
    case 340:
        if (m_entityHandles.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        m_entityHandles.push_back(reader->getHandleString());
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

void DRW_Group::reset() {
    DRW_TableEntry::reset();
    tType = DRW::GROUP;
    m_description.clear();
    m_dxfRetainedDescriptionBytes = 0u;
    m_isUnnamed = false;
    m_selectable = true;
    m_entityHandles.clear();
    m_dwgEntityHandlesComplete = false;
}

bool DRW_Group::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    DRW_DBG("\n***************************** parsing GROUP *****************************\n");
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

    UTF8STRING parsedDescription;
    if (!readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                      bodyEnd, stringEnd, parsedDescription))
        return fail();
    std::int32_t unnamed = 0;
    std::int32_t selectable = 0;
    if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, unnamed)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd, selectable)
        || (unnamed != 0 && unnamed != 1)
        || (selectable != 0 && selectable != 1)
        || !bodyBuf->isGood() || !bodyStringBuf->isGood())
        return fail();
    // A producer-saved GROUP can have dictionary key *A1 and body text
    // "Superhatch" (its paired DXF 300 description). Do not conflate them.
    // As with DXF callbacks, name remains unresolved until the owning
    // dictionary graph is validated by the consumer.
    m_description = std::move(parsedDescription);
    name.clear();
    m_isUnnamed = unnamed > 0;
    m_selectable = selectable > 0;

    std::int32_t handleCount = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, handleCount)
        || handleCount < 0
        || handleCount > static_cast<std::int32_t>(kMaxEntityHandles)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    // Use the inline-vs-snapshot pattern matching LAYOUT/MLeaderStyle: for
    // pre-R2007+ the handle stream is inline so operate on buf directly;
    // for R2007+ snapshot buf and seek to the absolute handle-stream offset.
    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *hBuf, handleEndBit))
        return fail();
    const auto consumedBodyBits = currentObjectDwgBit(bodyBuf);
    seekObjectHandleStream(version, hBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuf->isGood())
        return fail();
    // R2000's explicit data-end field delimits the inline handle stream
    // (ODA §§20.1, 20.4.72). Check its common roles before using this tail
    // as source proof. The tolerant read path remains available when the
    // stricter role or boundary proof is unavailable.
    const bool r2000CommonRoles = version == DRW::AC1015 && bodyEnd != 0u
        && consumedBodyBits == bodyEnd
        && readObjectCommonHandles(hBuf, version, handle, numReactors, xDictFlag,
            &parsedParentHandle, &parsedReactors, &parsedXDictHandle, handleEndBit,
            /*validateLegacyDictionaryGroupRoles=*/true, /*imageDefParentHardOwner=*/false,
            /*allowDimstyleNullSoftPointerXdict=*/false, /*requireRepresentableHandles=*/true);
    if (!r2000CommonRoles
        && !this->readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    if (static_cast<std::uint64_t>(handleCount)
            > minimumHandleCountBudgetWithin(hBuf, handleEndBit))
        return fail();

    std::vector<std::uint32_t> entityHandles;
    if (!DRW::reserve(entityHandles, handleCount))
        return fail();
    bool unqualifiedMemberRole = false;
    dwgBuffer entityHandleBuffer = hBuf->forkIndependent();
    for (std::int32_t i = 0; i < handleCount; ++i) {
        dwgHandle entityH;
        if (!readDwgObjectHandleWithinFrame(version, entityHandleBuffer, false, entityH))
            return fail();
        if (entityH.ref == DRW::NoHandle
            || entityH.ref64 > std::numeric_limits<std::uint32_t>::max()
            || ((version == DRW::AC1012 || version == DRW::AC1014)
                && entityH.code != DRW::DwgHardPointer))
            return fail();
        if (entityH.code != DRW::DwgHardPointer)
            unqualifiedMemberRole = true;
        entityHandles.push_back(entityH.ref);
    }
    if (!buf->isGood() || !entityHandleBuffer.isGood())
        return fail();
    // The bounded record remains available as a raw frame, but a non-hard
    // pointer cannot qualify GROUP membership under ODA §20.4.72.
    if (unqualifiedMemberRole)
        return true;
    *hBuf = entityHandleBuffer;
    m_entityHandles = std::move(entityHandles);
    m_dwgEntityHandlesComplete = true;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    // Publish only after the complete ordered member list passed its hard
    // pointer checks. R2000 must also reach the end of its inline stream
    // with at most byte-alignment padding after the final member.
    commonLinkTailValidated = version > DRW::AC1018
        || version == DRW::AC1012 || version == DRW::AC1014
        || (r2000CommonRoles && hasOnlyByteAlignmentRemaining(hBuf));

    DRW_DBG("GROUP description='"); DRW_DBG(m_description.c_str());
    DRW_DBG("' handles="); DRW_DBG(static_cast<int>(m_entityHandles.size())); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_LightList::getAcLightDictionaryHandle(
        std::uint32_t& handle) const noexcept {
    handle = 0u;
    bool foundGroup = false;
    for (const auto& group : appData) {
        if (group.empty())
            continue;
        const DRW_Variant& marker = group.front();
        if (marker.code() != 102 || marker.type() != DRW_Variant::STRING
            || marker.content.s == nullptr)
            continue;
        std::string_view name(*marker.content.s);
        if (!name.empty() && name.front() == '{')
            name.remove_prefix(1u);
        if (name != "ACAD_REACTORS")
            continue;
        if (foundGroup)
            return false;
        foundGroup = true;

        auto valueIt = group.begin();
        ++valueIt;
        for (; valueIt != group.end(); ++valueIt) {
            const DRW_Variant& value = *valueIt;
            if (value.code() == 102 && value.type() == DRW_Variant::STRING
                && value.content.s != nullptr
                && *value.content.s == "}")
                break;
            if (value.code() != 330)
                continue;
            if (value.type() != DRW_Variant::STRING
                || value.content.s == nullptr)
                return false;

            std::string_view digits(*value.content.s);
            if (digits.size() >= 2u && digits[0] == '0'
                && (digits[1] == 'x' || digits[1] == 'X'))
                digits.remove_prefix(2u);
            if (digits.empty())
                return false;
            std::uint32_t parsed = 0u;
            for (const char character : digits) {
                std::uint32_t digit = 0u;
                if (character >= '0' && character <= '9')
                    digit = static_cast<std::uint32_t>(character - '0');
                else if (character >= 'a' && character <= 'f')
                    digit = static_cast<std::uint32_t>(character - 'a' + 10);
                else if (character >= 'A' && character <= 'F')
                    digit = static_cast<std::uint32_t>(character - 'A' + 10);
                else
                    return false;
                if (parsed > (std::numeric_limits<std::uint32_t>::max()
                                  - digit)
                                 / 16u)
                    return false;
                parsed = parsed * 16u + digit;
            }
            if (parsed == 0u)
                return false;
            handle = parsed;
            return true;
        }
        return false;
    }
    return false;
}

bool DRW_LightList::parseCode(int code,
                              const std::unique_ptr<dxfReader>& reader) {
    if (code == 100) {
        m_dxfInLightListSubclass =
            reader->getStringView() == "AcDbLightList";
        return true;
    }
    if (code == 102) {
        const std::size_t reactorStart = reactorHandles.size();
        const std::size_t appDataStart = appData.size();
        if (!DRW_TableEntry::parseCode(code, reader))
            return false;
        if (appData.size() == appDataStart + 1u
            && !appData.back().empty()) {
            const DRW_Variant& marker = appData.back().front();
            std::string_view appName;
            if (marker.type() == DRW_Variant::STRING
                && marker.content.s != nullptr) {
                appName = *marker.content.s;
                if (!appName.empty() && appName.front() == '{')
                    appName.remove_prefix(1u);
            }
            if (marker.code() == 102
                && marker.type() == DRW_Variant::STRING
                && appName == "ACAD_REACTORS"
                && reactorHandles.size() > reactorStart) {
                // For LIGHTLIST, Autodesk defines the first 330 in this group
                // as the ACAD_LIGHT owner-dictionary pointer, not a reactor.
                reactorHandles.erase(reactorHandles.begin()
                                     + static_cast<std::ptrdiff_t>(reactorStart));
            }
        }
        return true;
    }
    if (m_dxfInLightListSubclass) {
        switch (code) {
        case 90:
            {
                const std::int32_t value = reader->getInt32();
                if (value < 0)
                    return false;
                if (m_dxfSeen90 == 0)
                    m_classVersion = static_cast<std::uint32_t>(value);
                else if (m_dxfSeen90 == 1)
                    m_lightCount = static_cast<std::uint32_t>(value);
            }
            ++m_dxfSeen90;
            return true;
        case 5:
            if (!reader->isValidHandleString())
                return false;
            m_dxfPendingLightHandle = reader->getHandleString();
            return true;
        case 1:
            if (m_dxfPendingLightHandle != 0) {
                if (m_lights.size() >= kMaxLightCount)
                    return false;
                UTF8STRING name = reader->getUtf8String();
                if (m_lights.size() == m_lights.capacity()
                    && !DRW::reserve(m_lights,
                                     static_cast<int>(m_lights.size() + 1u)))
                    return false;
                if (!retainDxfRetainedStringBytes(
                        reader, m_dxfRetainedLightNameBytes, name.size()))
                    return false;
                DRW_LightListEntry entry;
                entry.m_handle = m_dxfPendingLightHandle;
                entry.m_name = std::move(name);
                m_lights.push_back(std::move(entry));
                m_dxfPendingLightHandle = 0;
            }
            return true;
        default:
            break;
        }
    }
    return DRW_TableEntry::parseCode(code, reader);
}

void DRW_LightList::reset() {
    DRW_TableEntry::reset();
    tType = DRW::LIGHTLIST;
    m_classVersion = 0;
    m_lightCount = 0;
    m_lights.clear();
    m_dxfInLightListSubclass = false;
    m_dxfPendingLightHandle = 0;
    m_dxfSeen90 = 0;
    m_dxfRetainedLightNameBytes = 0u;
}

bool DRW_LightList::parseDwg(DRW::Version version, dwgBuffer *buf,
                             std::uint32_t bs) {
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
    std::int32_t classVersion = 0;
    std::int32_t lightCount = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, classVersion)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd, lightCount)
        || classVersion < 0 || lightCount < 0
        || static_cast<std::uint32_t>(lightCount) > kMaxLightCount)
        return fail();

    const std::uint32_t minimumLightBits = bodyBuf == bodyStringBuf ? 10u : 8u;
    if (!countFitsObjectBody(bodyBuf, version, bodyEnd, lightCount,
                             minimumLightBits)
        || (bodyBuf != bodyStringBuf
            && !countFitsObjectBody(bodyStringBuf, version, stringEnd,
                                    lightCount,
                                    2u)))
        return fail();

    std::vector<DRW_LightListEntry> lights;
    if (!DRW::reserve(lights, lightCount))
        return fail();
    for (std::int32_t i = 0; i < lightCount; ++i) {
        dwgHandle lightHandle;
        if (!readHandleWithinBody(bodyBuf, version, bodyEnd, handle, false,
                                  lightHandle))
            return fail();
        DRW_LightListEntry entry;
        entry.m_handle = lightHandle.ref;
        if (!readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                          bodyEnd, stringEnd, entry.m_name))
            return fail();
        if (!bodyStringBuf->isGood()
            || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
            || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
            return fail();
        lights.push_back(std::move(entry));
    }

    if (!bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    if (version > DRW::AC1018)
        seekObjectHandleStream(version, handleBuf, objSize);

    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    if (!buf->isGood() || !stringBuf->isGood() || !handleBuf->isGood())
        return fail();
    m_classVersion = static_cast<std::uint32_t>(classVersion);
    m_lightCount = static_cast<std::uint32_t>(lightCount);
    m_lights = std::move(lights);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_LightList::encodeDwg(DRW::Version version, dwgBufferW *buf,
                              dwgBufferW *strBuf,
                              dwgBufferW *handleBuf) const {
    if (buf == nullptr || m_lightCount > kMaxLightCount
        || m_lights.size() != static_cast<std::size_t>(m_lightCount)
        || m_classVersion > static_cast<std::uint32_t>(
            std::numeric_limits<std::int32_t>::max())
        || !dwgSafety::validReactorCount(reactorCount())
        || extensionDictionaryFlag() > 1) {
        return false;
    }

    try {
        dwgBufferW *const callerBody = buf;
        dwgBufferW *const callerStringDest =
            (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
        dwgBufferW *const callerHandleDest =
            (handleBuf != nullptr && version > DRW::AC1014)
                ? handleBuf : callerBody;
        const bool separateStrings = callerStringDest != callerBody;
        const bool separateHandles = callerHandleDest != callerBody
            && callerHandleDest != callerStringDest;
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedStrings;
        dwgBufferW stagedHandles;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        dwgBufferW *stringBuf = separateStrings ? &stagedStrings
            : buf;
        dwgBufferW *handles = separateHandles ? &stagedHandles
            : callerHandleDest == callerStringDest && separateStrings
                ? &stagedStrings : buf;

        // AcDbLightList stores each type-specific light reference in the object
        // body, followed by the common object handle stream.
        buf->putBitLong(static_cast<std::int32_t>(m_classVersion));
        buf->putBitLong(static_cast<std::int32_t>(m_lightCount));
        for (const DRW_LightListEntry& light : m_lights) {
            // libreDWG's AcDbLightList definition uses SUB_FIELD_HANDLE(..., 5,
            // 5): each child LIGHT is a hard-pointer reference in the body, not
            // part of the common object handle stream.
            buf->putHandle(makeRefW(
                light.m_handle, DRW::DwgHardPointer));
            stringBuf->putVariableText(version, light.m_name);
        }
        putCommonObjectHandlePrefix(handles,
                                    static_cast<std::uint32_t>(parentHandle),
                                    reactorCount(), extensionDictionaryFlag(),
                                    &reactorHandles, xDictHandle);
        if (!buf->isGood() || !stringBuf->isGood() || !handles->isGood())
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

bool DRW_LayerFilter::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 8) {
        if (m_names.size() >= kMaxNameCount)
            return false;
        if (!appendDxfRetainedStringField(
                reader, m_dxfRetainedNameBytes, m_names,
                reader->getUtf8String()))
            return false;
        m_nameCount = static_cast<std::uint32_t>(m_names.size());
        return true;
    }
    return DRW_TableEntry::parseCode(code, reader);
}

bool DRW_LayerFilter::parseDwg(DRW::Version version, dwgBuffer *buf,
                               std::uint32_t bs) {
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
    std::int32_t nameCount = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, nameCount)
        || nameCount < 0
        || static_cast<std::uint32_t>(nameCount) > kMaxNameCount)
        return fail();

    // Each variable-text name starts with at least a two-bit length selector.
    // Check the active string stream before reserving for a file-controlled
    // count; modern DWG stores names in the detached string stream.
    if (!countFitsObjectBody(bodyStringBuf, version, stringEnd, nameCount, 2u))
        return fail();

    std::vector<UTF8STRING> names;
    if (!DRW::reserve(names, nameCount))
        return fail();
    const auto readText = [&](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                            bodyEnd, stringEnd, value);
    };
    for (std::int32_t i = 0; i < nameCount; ++i) {
        UTF8STRING name;
        if (!readText(name))
            return fail();
        names.push_back(std::move(name));
    }

    if (!objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    dwgBuffer handleBuffer = *buf;
    if (version <= DRW::AC1018)
        handleBuffer = *bodyBuf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    if (!buf->isGood() || !handleBuf->isGood())
        return fail();
    m_nameCount = static_cast<std::uint32_t>(names.size());
    m_names = std::move(names);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_DataLink::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 100) {
        m_dxfInDataLinkBody = reader->getStringView() == "AcDbDataLink";
        return true;
    }
    if (!m_dxfInDataLinkBody)
        return DRW_TableEntry::parseCode(code, reader);

    const auto readShort = [&reader](std::int16_t& target) {
        const int value = reader->getInt32();
        if (value < std::numeric_limits<std::int16_t>::min()
            || value > std::numeric_limits<std::int16_t>::max())
            return false;
        target = static_cast<std::int16_t>(value);
        return true;
    };
    switch (code) {
    case 1: {
        const std::string_view marker = reader->getStringView();
        if (marker == "CUSTOMDATA" || marker == "DATAMAP_BEGIN") {
            m_dxfInCustomData = true;
        } else if (marker == "DATAMAP_END") {
            m_dxfInCustomData = false;
        } else {
            UTF8STRING value = reader->getUtf8String();
            if (!m_dxfDataAdapterSeen) {
                if (!replaceDxfRetainedStringField(
                        reader, m_dxfRetainedTextBytes[0], m_dataAdapter,
                        std::move(value)))
                    return false;
                m_dxfDataAdapterSeen = true;
            }
        }
        return true;
    }
    case 300: {
        UTF8STRING value = reader->getUtf8String();
        return replaceDxfRetainedStringField(
            reader, m_dxfRetainedTextBytes[1], m_description,
            std::move(value));
    }
    case 301: {
        UTF8STRING value = reader->getUtf8String();
        return replaceDxfRetainedStringField(
            reader, m_dxfRetainedTextBytes[2], m_tooltip,
            std::move(value));
    }
    case 302: {
        UTF8STRING value = reader->getUtf8String();
        return replaceDxfRetainedStringField(
            reader, m_dxfRetainedTextBytes[3], m_connectionString,
            std::move(value));
    }
    case 90: m_option = reader->getInt32(); return true;
    case 91: m_updateOption = reader->getInt32(); return true;
    case 92: m_value92 = reader->getInt32(); return true;
    case 93: m_value93 = reader->getInt32(); return true;
    case 94: {
        const std::int32_t value = reader->getInt32();
        if (value < 0 || value > kMaxCustomDataCount)
            return false;
        m_customDataCount = value;
        return true;
    }
    case 170: return readShort(m_year);
    case 171: return readShort(m_month);
    case 172: return readShort(m_day);
    case 173: return readShort(m_hour);
    case 174: return readShort(m_minute);
    case 175: return readShort(m_seconds);
    case 176: return readShort(m_milliseconds);
    case 177: return readShort(m_pathOption);
    case 330:
        if (m_dxfInCustomData) {
            m_dxfPendingTargetHandle = reader->getHandleString();
            m_dxfHasPendingTargetHandle = true;
            return true;
        }
        return DRW_TableEntry::parseCode(code, reader);
    case 304: {
        UTF8STRING value = reader->getUtf8String();
        if (m_dxfInCustomData && m_dxfHasPendingTargetHandle) {
            if (m_customData.size()
                >= static_cast<std::size_t>(kMaxCustomDataCount))
                return false;
            if (m_customData.size() == m_customData.capacity()
                && !DRW::reserve(
                    m_customData,
                    static_cast<int>(m_customData.size() + 1u)))
                return false;
            DRW_DataLinkCustomData custom;
            custom.m_targetHandle = m_dxfPendingTargetHandle;
            if (!replaceDxfRetainedStringField(
                    reader, custom.m_dxfRetainedTextBytes, custom.m_text,
                    std::move(value)))
                return false;
            m_customData.push_back(std::move(custom));
            m_dxfPendingTargetHandle = 0;
            m_dxfHasPendingTargetHandle = false;
        } else {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedTextBytes[4], m_updateStatus,
                    std::move(value)))
                return false;
        }
        return true;
    }
    case 305:
        (void)reader->getStringView();
        m_dxfInCustomData = true;
        return true;
    case 309:
        m_dxfInCustomData = false;
        return true;
    case 360:
        m_hardOwnerHandle = reader->getHandleString();
        return true;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

bool DRW_DataLink::parseDwg(DRW::Version version, dwgBuffer *buf,
                            std::uint32_t bs) {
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
    const auto readText = [&](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                            bodyEnd, stringEnd, value);
    };
    const auto readLong = [&](std::int32_t& value) {
        return readBitLongWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readShort = [&](std::int32_t& value) {
        return readBitShortWithinBody(bodyBuf, version, bodyEnd, value);
    };

    UTF8STRING dataAdapter;
    UTF8STRING description;
    UTF8STRING tooltip;
    UTF8STRING connectionString;
    std::int32_t option = 0;
    std::int32_t updateOption = 0;
    std::int32_t value92 = 0;
    std::int32_t year = 0;
    std::int32_t month = 0;
    std::int32_t day = 0;
    std::int32_t hour = 0;
    std::int32_t minute = 0;
    std::int32_t seconds = 0;
    std::int32_t milliseconds = 0;
    std::int32_t pathOption = 0;
    std::int32_t value93 = 0;
    UTF8STRING updateStatus;
    if (!readText(dataAdapter) || !readText(description)
        || !readText(tooltip) || !readText(connectionString)
        || !readLong(option) || !readLong(updateOption) || !readLong(value92)
        || !readShort(year) || !readShort(month) || !readShort(day)
        || !readShort(hour) || !readShort(minute) || !readShort(seconds)
        || !readShort(milliseconds) || !readShort(pathOption)
        || !readLong(value93) || !readText(updateStatus))
        return fail();

    std::int32_t customDataCount = 0;
    if (!readLong(customDataCount)
        || customDataCount < 0 || customDataCount > kMaxCustomDataCount)
        return fail();

    const std::uint32_t minimumCustomDataBits = bodyStringBuf == bodyBuf
        ? 10u : 8u;
    if (!countFitsObjectBody(bodyBuf, version, bodyEnd, customDataCount,
                             minimumCustomDataBits)
        || (bodyStringBuf != bodyBuf
            && !countFitsObjectBody(bodyStringBuf, version, stringEnd,
                                    customDataCount, 2u)))
        return fail();

    std::vector<DRW_DataLinkCustomData> customData;
    if (!DRW::reserve(customData, customDataCount))
        return fail();
    for (std::int32_t i = 0; i < customDataCount; ++i) {
        dwgHandle targetHandle;
        if (!readHandleWithinBody(bodyBuf, version, bodyEnd, handle, false,
                                  targetHandle))
            return fail();
        DRW_DataLinkCustomData custom;
        custom.m_targetHandle = targetHandle.ref;
        if (!readText(custom.m_text))
            return fail();
        customData.push_back(std::move(custom));
    }

    dwgHandle hardOwner;
    if (!readHandleWithinBody(bodyBuf, version, bodyEnd, handle, false,
                              hardOwner))
        return fail();

    if (!bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    *buf = *bodyBuf;
    if (stringBuf != buf)
        *stringBuf = *bodyStringBuf;

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    if (!buf->isGood() || !stringBuf->isGood() || !handleBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();
    m_dataAdapter = dataAdapter;
    m_description = description;
    m_tooltip = tooltip;
    m_connectionString = connectionString;
    m_option = option;
    m_updateOption = updateOption;
    m_value92 = value92;
    m_year = year;
    m_month = month;
    m_day = day;
    m_hour = hour;
    m_minute = minute;
    m_seconds = seconds;
    m_milliseconds = milliseconds;
    m_pathOption = pathOption;
    m_value93 = value93;
    m_updateStatus = updateStatus;
    m_customDataCount = customDataCount;
    m_customData = std::move(customData);
    m_hardOwnerHandle = hardOwner.ref;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_GeoMapImage::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 100) {
        m_dxfInGeoMapImageBody = reader->getStringView() == "AcDbGeomapImage";
        return true;
    }
    if (!m_dxfInGeoMapImageBody)
        return DRW_TableEntry::parseCode(code, reader);

    const auto readByte = [&reader](std::uint8_t& target) {
        const std::int32_t value = reader->getInt32();
        if (value < 0 || value > 255)
            return false;
        target = static_cast<std::uint8_t>(value);
        return true;
    };
    switch (code) {
    case 90:
        m_classVersion = reader->getInt32();
        return m_classVersion >= 0;
    case 10: m_insertionPoint.x = reader->getDouble(); return true;
    case 20: m_insertionPoint.y = reader->getDouble(); return true;
    case 30: m_insertionPoint.z = reader->getDouble(); return true;
    case 13: m_imageSize.x = reader->getDouble(); return true;
    case 23: m_imageSize.y = reader->getDouble(); return true;
    case 70: {
        const std::int32_t value = reader->getInt32();
        if (value < 0 || value > 65535)
            return false;
        m_displayProps = static_cast<std::uint16_t>(value);
        return true;
    }
    case 280: {
        const std::int32_t value = reader->getInt32();
        if (value < 0 || value > 1)
            return false;
        m_clipping = value != 0;
        return true;
    }
    case 281: return readByte(m_brightness);
    case 282: return readByte(m_contrast);
    case 283: return readByte(m_fade);
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

bool DRW_GeoMapImage::parseDwg(DRW::Version version, dwgBuffer *buf,
                               std::uint32_t bs) {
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
    std::int32_t classVersion = 0;
    DRW_Coord insertionPoint;
    DRW_Coord imageSize;
    std::int32_t displayProps = 0;
    bool clipping = false;
    std::uint8_t brightness = 0;
    std::uint8_t contrast = 0;
    std::uint8_t fade = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, classVersion)
        || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                     insertionPoint)
        || !read2RawDoubleWithinBody(bodyBuf, version, bodyEnd, imageSize)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd, displayProps)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, clipping)
        || !readRawCharWithinBody(bodyBuf, version, bodyEnd, brightness)
        || !readRawCharWithinBody(bodyBuf, version, bodyEnd, contrast)
        || !readRawCharWithinBody(bodyBuf, version, bodyEnd, fade))
        return fail();

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto finite2 = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y);
    };
    if (!bodyBuf->isGood() || !bodyStringBuf->isGood() || classVersion < 0
        || classVersion > 10
        || displayProps < 0 || !finite(insertionPoint)
        || !finite2(imageSize))
        return fail();

    const std::uint64_t bodyBitOffset = currentObjectDwgBit(bodyBuf);
    if (!objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    dwgBuffer handleBuffer = *buf;
    if (version <= DRW::AC1018)
        handleBuffer = *bodyBuf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    if (!buf->isGood() || !handleBuf->isGood())
        return fail();
    m_classVersion = classVersion;
    m_insertionPoint = insertionPoint;
    m_imageSize = imageSize;
    m_displayProps = static_cast<std::uint16_t>(displayProps);
    m_clipping = clipping;
    m_brightness = brightness;
    m_contrast = contrast;
    m_fade = fade;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_DimensionAssociation::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // AcDbDimAssoc DXF.  Gated by "100 AcDbDimAssoc" so body 330 is the
    // dimension handle (not the object owner).  Osnap-ref blocks open with code
    // 1 (className) then 72 (osnap type) + 331 (object handle); refs are kept in
    // arrival order (mapping to first/second/... point by associativity-flag bit
    // is a refinement).  Code map per dwgTs parseObjectsSortEntsAndDimAssocDxf.ts.
    if (code == 100) {
        const std::string_view subclass = reader->getStringView();
        if (subclass == "AcDbDimAssoc") {
            if (m_dxfInBody)
                m_hasUnrepresentableDetail = true;
            m_dxfInBody = true;
        } else if (m_dxfInBody) {
            // Preserve unfamiliar post-DimAssoc subclass data in the raw DXF
            // carrier, but do not allow a typed rewrite to silently drop it.
            m_hasUnrepresentableDetail = true;
        }
        return true;
    }
    if (m_dxfInBody) {
        const auto noteBodyField = [this](std::uint8_t field) {
            if ((m_dxfSeenBodyFields & field) != 0)
                m_hasUnrepresentableDetail = true;
            m_dxfSeenBodyFields |= field;
        };
        switch (code) {
        case 330:
            noteBodyField(0x01u);
            m_dimensionHandle = reader->getHandleString();
            return true;
        case 90:
            noteBodyField(0x02u);
            m_associativityFlags = reader->getInt32();
            return true;
        case 70:
            noteBodyField(0x04u);
            m_isTransSpace = reader->getInt32() != 0;
            return true;
        case 71: {
            const int value = reader->getInt32();
            if (value < 0 || value > std::numeric_limits<std::uint8_t>::max())
                return false;
            noteBodyField(0x08u);
            m_rotatedDimensionType = static_cast<std::uint8_t>(value);
            return true;
        }
        case 1: { // opens a new osnap reference block
            if (m_osnapRefs.size() >= dwgSafety::MaxOwnedObjectCount)
                return false;
            if (!m_osnapRefs.empty()) {
                const DRW_DimensionAssociationOsnapRef& previous =
                    m_osnapRefs.back();
                if (previous.m_dxfPointComponentMask != 0
                    && previous.m_dxfPointComponentMask != 0x07u)
                    m_hasUnrepresentableDetail = true;
            }
            DRW_DimensionAssociationOsnapRef ref;
            if (!replaceDxfRetainedStringField(
                    reader, ref.m_dxfRetainedClassNameBytes,
                    ref.m_className, reader->getUtf8String()))
                return false;
            if (ref.m_className != "AcDbOsnapPointRef")
                m_hasUnrepresentableDetail = true;
            m_osnapRefs.push_back(ref);
            return true;
        }
        case 72:
            if (!m_osnapRefs.empty()) {
                const int value = reader->getInt32();
                if (value < 0
                    || value > std::numeric_limits<std::uint8_t>::max())
                    return false;
                DRW_DimensionAssociationOsnapRef& ref = m_osnapRefs.back();
                if (ref.m_hasObjectOsnapType)
                    m_hasUnrepresentableDetail = true;
                ref.m_hasObjectOsnapType = true;
                ref.m_objectOsnapType = static_cast<std::uint8_t>(value);
                if (value > 13)
                    m_hasUnrepresentableDetail = true;
            } else {
                reader->getInt32();
                m_hasUnrepresentableDetail = true;
            }
            return true;
        case 331:
            if (!m_osnapRefs.empty()) {
                DRW_DimensionAssociationOsnapRef& ref = m_osnapRefs.back();
                if (ref.m_objectHandles.size()
                    >= dwgSafety::MaxOwnedObjectCount)
                    return false;
                const std::uint32_t handle = reader->getHandleString();
                ref.m_objectHandles.push_back(handle);
                if (ref.m_objectHandles.size() == 1)
                    ref.m_objectHandle = handle;
            } else {
                (void)reader->getHandleString();
                m_hasUnrepresentableDetail = true;
            }
            return true;
        case 73:
            if (m_osnapRefs.empty()) {
                reader->getInt32();
                m_hasUnrepresentableDetail = true;
                return true;
            }
            if (m_osnapRefs.back().m_hasSubentType)
                m_hasUnrepresentableDetail = true;
            m_osnapRefs.back().m_subentType = reader->getInt32();
            m_osnapRefs.back().m_hasSubentType = true;
            return true;
        case 91:
            if (m_osnapRefs.empty()) {
                reader->getInt32();
                m_hasUnrepresentableDetail = true;
                return true;
            }
            if (m_osnapRefs.back().m_hasGsMarker)
                m_hasUnrepresentableDetail = true;
            m_osnapRefs.back().m_gsMarker = reader->getInt32();
            m_osnapRefs.back().m_hasGsMarker = true;
            return true;
        case 40:
            if (m_osnapRefs.empty()) {
                reader->getDouble();
                m_hasUnrepresentableDetail = true;
                return true;
            }
            if (m_osnapRefs.back().m_hasNearParameter)
                m_hasUnrepresentableDetail = true;
            m_osnapRefs.back().m_nearParameter = reader->getDouble();
            m_osnapRefs.back().m_hasNearParameter = true;
            return true;
        case 10:
        case 20:
        case 30: {
            if (m_osnapRefs.empty()) {
                reader->getDouble();
                m_hasUnrepresentableDetail = true;
                return true;
            }
            DRW_DimensionAssociationOsnapRef& ref = m_osnapRefs.back();
            const std::uint8_t component = code == 10 ? 0x01u
                : code == 20 ? 0x02u : 0x04u;
            if ((ref.m_dxfPointComponentMask & component) != 0)
                m_hasUnrepresentableDetail = true;
            const double value = reader->getDouble();
            if (code == 10)
                ref.m_osnapPoint.x = value;
            else if (code == 20)
                ref.m_osnapPoint.y = value;
            else
                ref.m_osnapPoint.z = value;
            ref.m_dxfPointComponentMask |= component;
            ref.m_hasOsnapPoint =
                ref.m_dxfPointComponentMask == 0x07u;
            return true;
        }
        case 75:
            if (m_osnapRefs.empty()) {
                reader->getInt32();
                m_hasUnrepresentableDetail = true;
                return true;
            }
            if (m_osnapRefs.back().m_hasLastPointRef)
                m_hasUnrepresentableDetail = true;
            m_osnapRefs.back().m_lastPointRef = reader->getInt32();
            m_osnapRefs.back().m_hasLastPointRef = true;
            return true;
        case 74:
            if (m_osnapRefs.empty()) {
                reader->getInt32();
                m_hasUnrepresentableDetail = true;
                return true;
            }
            if (m_osnapRefs.back().m_hasIntersectionSubentType)
                m_hasUnrepresentableDetail = true;
            m_osnapRefs.back().m_intersectionSubentType =
                reader->getInt32();
            m_osnapRefs.back().m_hasIntersectionSubentType = true;
            return true;
        case 92:
            if (m_osnapRefs.empty()) {
                reader->getInt32();
                m_hasUnrepresentableDetail = true;
                return true;
            }
            if (m_osnapRefs.back().m_hasIntersectionGsMarker)
                m_hasUnrepresentableDetail = true;
            m_osnapRefs.back().m_intersectionGsMarker =
                reader->getInt32();
            m_osnapRefs.back().m_hasIntersectionGsMarker = true;
            return true;
        case 332:
            if (m_osnapRefs.empty()) {
                (void)reader->getHandleString();
                m_hasUnrepresentableDetail = true;
                return true;
            }
            if (m_osnapRefs.back().m_hasIntersectionObjectHandle)
                m_hasUnrepresentableDetail = true;
            m_osnapRefs.back().m_intersectionObjectHandle =
                reader->getHandleString();
            m_osnapRefs.back().m_hasIntersectionObjectHandle = true;
            return true;
        // XREF handle strings identify objects in the external database. Keep
        // their serialized text opaque: it is not a host-DWG handle and must
        // not be parsed or remapped through the local handle graph.
        case 301:
        case 302: {
            if (m_osnapRefs.empty()) {
                // This XREF has no owning osnap-reference node. Mark the
                // detail unrepresentable without materializing a discarded
                // string copy; the outer record loop advances the reader.
                m_hasUnrepresentableDetail = true;
                return true;
            }
            DRW_DimensionAssociationOsnapRef& ref = m_osnapRefs.back();
            if (code == 301) {
                if (ref.m_hasXrefObjectHandleString)
                    m_hasUnrepresentableDetail = true;
                if (!replaceDxfRetainedStringField(
                        reader, ref.m_dxfRetainedXrefObjectHandleStringBytes,
                        ref.m_xrefObjectHandleString, reader->takeString()))
                    return false;
                ref.m_hasXrefObjectHandleString = true;
            } else {
                if (ref.m_hasIntersectionXrefObjectHandleString)
                    m_hasUnrepresentableDetail = true;
                if (!replaceDxfRetainedStringField(
                        reader,
                        ref.m_dxfRetainedIntersectionXrefObjectHandleStringBytes,
                        ref.m_intersectionXrefObjectHandleString,
                        reader->takeString()))
                    return false;
                ref.m_hasIntersectionXrefObjectHandleString = true;
            }
            return true;
        }
        default:
            // Common table-entry application groups and XDATA remain modeled
            // by DRW_TableEntry. Unknown fields inside AcDbDimAssoc must not
            // disappear on a typed rewrite.
            if (code == 102 || (code >= 1000 && code <= 1005)
                || (code >= 1010 && code <= 1013)
                || (code >= 1020 && code <= 1023)
                || (code >= 1030 && code <= 1033)
                || (code >= 1040 && code <= 1042)
                || (code >= 1070 && code <= 1071))
                return DRW_TableEntry::parseCode(code, reader);
            m_hasUnrepresentableDetail = true;
            return true;
        }
    }
    return DRW_TableEntry::parseCode(code, reader);
}

bool DRW_EvaluationGraph::parseCode(int code,
                                    const std::unique_ptr<dxfReader>& reader){
    if (code == 100) {
        if (reader->getStringView() == "AcDbEvalGraph") {
            if (m_dxfInBody)
                m_dxfMalformed = true;
            m_dxfInBody = true;
            m_dxfEdges = false;
            m_dxfHasValue96 = false;
            m_dxfHasValue97 = false;
            m_dxfNodeHasFlags = false;
            m_dxfNodeHasNextNodeIndex = false;
            m_dxfNodeHasExpressionHandle = false;
            m_dxfEdgeHasValue93 = false;
            m_dxfEdgeHasValue94 = false;
            m_dxfNodeDataCount = 0;
            m_dxfEdgeDataCount = 0;
            m_dxfEdge91Count = 0;
            m_nodes.clear();
            m_edges.clear();
            m_value96 = 0;
            m_value97 = 0;
        }
        return true;
    }
    if (!m_dxfInBody)
        return DRW_TableEntry::parseCode(code, reader);

    const auto nodeComplete = [this]() {
        return m_dxfNodeHasFlags && m_dxfNodeHasNextNodeIndex
            && m_dxfNodeHasExpressionHandle && m_dxfNodeDataCount == 4;
    };
    const auto edgeComplete = [this]() {
        return m_dxfEdgeHasValue93 && m_dxfEdgeHasValue94
            && m_dxfEdge91Count == 2 && m_dxfEdgeDataCount == 5;
    };

    switch (code) {
    case 96:
        if (m_dxfHasValue96 || m_dxfHasValue97 || !m_nodes.empty()
            || !m_edges.empty()) {
            (void)reader->getInt32();
            m_dxfMalformed = true;
        } else {
            m_value96 = reader->getInt32();
            m_dxfHasValue96 = true;
        }
        return true;
    case 97:
        if (!m_dxfHasValue96 || m_dxfHasValue97 || !m_nodes.empty()
            || !m_edges.empty()) {
            (void)reader->getInt32();
            m_dxfMalformed = true;
        } else {
            m_value97 = reader->getInt32();
            m_dxfHasValue97 = true;
        }
        return true;
    case 91:
        if (!m_dxfEdges) {
            const std::int32_t value = reader->getInt32();
            if (!m_dxfHasValue96 || !m_dxfHasValue97
                || (!m_nodes.empty() && !nodeComplete())
                || m_nodes.size() >= kMaxEntries) {
                m_dxfMalformed = true;
                return true;
            }
            DRW_EvaluationGraphNode node;
            node.m_index = value;
            m_nodes.push_back(node);
            m_dxfNodeHasFlags = false;
            m_dxfNodeHasNextNodeIndex = false;
            m_dxfNodeHasExpressionHandle = false;
            m_dxfNodeDataCount = 0;
        } else if (!m_edges.empty()) {
            const std::int32_t value = reader->getInt32();
            if (!m_dxfEdgeHasValue93 || !m_dxfEdgeHasValue94
                || m_dxfEdgeDataCount != 0 || m_dxfEdge91Count >= 2) {
                m_dxfMalformed = true;
            } else if (m_dxfEdge91Count++ == 0) {
                m_edges.back().m_value91a = value;
            } else {
                m_edges.back().m_value91b = value;
            }
        } else {
            (void)reader->getInt32();
            m_dxfMalformed = true;
        }
        return true;
    case 93:
        if (!m_dxfEdges && !m_nodes.empty()
            && !m_dxfNodeHasFlags && !m_dxfNodeHasNextNodeIndex
            && !m_dxfNodeHasExpressionHandle && m_dxfNodeDataCount == 0) {
            m_nodes.back().m_flags = reader->getInt32();
            m_dxfNodeHasFlags = true;
        } else if (m_dxfEdges && !m_edges.empty()
                   && !m_dxfEdgeHasValue93 && !m_dxfEdgeHasValue94
                   && m_dxfEdge91Count == 0 && m_dxfEdgeDataCount == 0) {
            m_edges.back().m_value93 = reader->getInt32();
            m_dxfEdgeHasValue93 = true;
        }
        else {
            (void)reader->getInt32();
            m_dxfMalformed = true;
        }
        return true;
    case 95:
        if (!m_dxfEdges && !m_nodes.empty() && m_dxfNodeHasFlags
            && !m_dxfNodeHasNextNodeIndex && !m_dxfNodeHasExpressionHandle
            && m_dxfNodeDataCount == 0) {
            m_nodes.back().m_nextNodeIndex = reader->getInt32();
            m_dxfNodeHasNextNodeIndex = true;
        } else {
            (void)reader->getInt32();
            m_dxfMalformed = true;
        }
        return true;
    case 360:
        if (!m_dxfEdges && !m_nodes.empty() && m_dxfNodeHasFlags
            && m_dxfNodeHasNextNodeIndex && !m_dxfNodeHasExpressionHandle
            && m_dxfNodeDataCount == 0) {
            m_nodes.back().m_expressionHandle = reader->getHandleString();
            m_dxfNodeHasExpressionHandle = true;
        } else {
            (void)reader->getHandleString();
            m_dxfMalformed = true;
        }
        return true;
    case 92: {
        const std::int32_t value = reader->getInt32();
        if (!m_dxfEdges && !m_nodes.empty()
            && m_dxfNodeDataCount < 4) {
            if (!m_dxfNodeHasFlags || !m_dxfNodeHasNextNodeIndex
                || !m_dxfNodeHasExpressionHandle) {
                m_dxfMalformed = true;
            } else {
                switch (m_dxfNodeDataCount++) {
                case 0: m_nodes.back().m_data1 = value; break;
                case 1: m_nodes.back().m_data2 = value; break;
                case 2: m_nodes.back().m_data3 = value; break;
                default: m_nodes.back().m_data4 = value; break;
                }
            }
            return true;
        }
        if (!m_dxfEdges) {
            if (!m_dxfHasValue96 || !m_dxfHasValue97
                || (!m_nodes.empty() && !nodeComplete())
                || m_edges.size() >= kMaxEntries) {
                m_dxfMalformed = true;
                return true;
            }
            m_dxfEdges = true;
            DRW_EvaluationGraphEdge edge;
            edge.m_value92 = value;
            m_edges.push_back(edge);
            m_dxfEdgeHasValue93 = false;
            m_dxfEdgeHasValue94 = false;
            m_dxfEdgeDataCount = 0;
            m_dxfEdge91Count = 0;
            return true;
        }
        if (m_edges.empty()) {
            m_dxfMalformed = true;
            return true;
        }
        if (m_dxfEdgeDataCount < 5) {
            if (!m_dxfEdgeHasValue93 || !m_dxfEdgeHasValue94
                || m_dxfEdge91Count != 2) {
                m_dxfMalformed = true;
                return true;
            }
            switch (m_dxfEdgeDataCount++) {
            case 0: m_edges.back().m_value92a = value; break;
            case 1: m_edges.back().m_value92b = value; break;
            case 2: m_edges.back().m_value92c = value; break;
            case 3: m_edges.back().m_value92d = value; break;
            default: m_edges.back().m_value92e = value; break;
            }
            return true;
        }
        if (!edgeComplete() || m_edges.size() >= kMaxEntries) {
            m_dxfMalformed = true;
            return true;
        }
        {
            DRW_EvaluationGraphEdge edge;
            edge.m_value92 = value;
            m_edges.push_back(edge);
            m_dxfEdgeHasValue93 = false;
            m_dxfEdgeHasValue94 = false;
            m_dxfEdgeDataCount = 0;
            m_dxfEdge91Count = 0;
            return true;
        }
    }
    case 94:
        if (m_dxfEdges && !m_edges.empty() && m_dxfEdgeHasValue93
            && !m_dxfEdgeHasValue94 && m_dxfEdge91Count == 0
            && m_dxfEdgeDataCount == 0) {
            m_edges.back().m_value94 = reader->getInt32();
            m_dxfEdgeHasValue94 = true;
        } else {
            (void)reader->getInt32();
            m_dxfMalformed = true;
        }
        return true;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

bool DRW_EvaluationGraph::finalizeDxf() {
    if (!m_dxfInBody || !m_dxfHasValue96 || !m_dxfHasValue97)
        m_dxfMalformed = true;
    if (!m_nodes.empty()
        && (!m_dxfNodeHasFlags || !m_dxfNodeHasNextNodeIndex
            || !m_dxfNodeHasExpressionHandle || m_dxfNodeDataCount != 4))
        m_dxfMalformed = true;
    if (!m_edges.empty()
        && (!m_dxfEdgeHasValue93 || !m_dxfEdgeHasValue94
            || m_dxfEdgeDataCount != 5 || m_dxfEdge91Count != 2))
        m_dxfMalformed = true;
    return !m_dxfMalformed;
}
