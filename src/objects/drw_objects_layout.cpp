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

using drw_detail::canonicalDwgCmcColor;
using drw_detail::captureRawBits;
using drw_detail::currentObjectDwgBit;
using drw_detail::hasDwgHandleReferenceRole;
using drw_detail::hasLegacyPlotViewName;
using drw_detail::kMaxCadValueBytes;
using drw_detail::makeObjectSubrecordRange;
using drw_detail::makeRefW;
using drw_detail::minimumHandleCountBudgetWithin;
using drw_detail::minimumObjectRecordBudget;
using drw_detail::objectBodyFitsSize;
using drw_detail::objectCurrentBit;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::read3BitDoubleWithinBody;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readBoundedObjectHandle;
using drw_detail::readCmColorWithinBounds;
using drw_detail::readObjectCommonHandles;
using drw_detail::readRawCharWithinBody;
using drw_detail::readRawDoubleWithinBody;
using drw_detail::readSBitShortWithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;
using drw_detail::validUnsignedBitShort;

#if defined(DRW_DWG_MLINESTYLE_SPAN_TRACE)
using drw_detail::traceAc1021MLineStyleSpan;
using drw_detail::traceAc1021MLineStyleState;
#elif defined(DRW_DWG_MLINESTYLE_AC1027_SPAN_TRACE)
using drw_detail::traceAc1027MLineStyleSpan;
using drw_detail::traceAc1027MLineStyleState;
#endif

namespace {

constexpr double kMLineRadiansToDegrees =
    57.295779513082320876798154814105;

constexpr double kMLineDegreesToRadians =
    0.017453292519943295769236907684886;

bool decodeDxfTimeBll(double value, std::uint32_t& days,
                      std::uint32_t& milliseconds) {
    if (!std::isfinite(value) || value < 0.0)
        return false;
    double wholeDays = std::floor(value);
    constexpr double millisecondsPerDay = 86400000.0;
    double millis = std::round((value - wholeDays) * millisecondsPerDay);
    if (millis >= millisecondsPerDay) {
        wholeDays += 1.0;
        millis -= millisecondsPerDay;
    }
    if (wholeDays < 0.0
        || wholeDays > static_cast<double>(std::numeric_limits<std::uint32_t>::max())
        || millis < 0.0
        || millis > static_cast<double>(std::numeric_limits<std::uint32_t>::max()))
        return false;
    days = static_cast<std::uint32_t>(wholeDays);
    milliseconds = static_cast<std::uint32_t>(millis);
    return true;
}

} // namespace

bool DRW_Layout::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    //LAYOUT embeds an AcDbPlotSettings prefix then an AcDbLayout body; codes
    //1/70/76/330 occur in both, disambiguated by the current 100-subclass.
    switch (code) {
    case 100: {
        const std::string_view sub = reader->getStringView();
        if (sub == "AcDbLayout")
            m_dxfSubclass = 1;
        else if (sub == "AcDbPlotSettings")
            m_dxfSubclass = 0;
        return true;
    }
    // ---- codes shared between the two subclasses ----
    case 1:
        if (m_dxfSubclass == 1) {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedTextBytes[5], name,
                    reader->getUtf8String()))
                return false;
        } else if (!replaceDxfRetainedStringField(
                       reader, m_dxfRetainedTextBytes[0], pageSetupName,
                       reader->getUtf8String())) {
            return false;
        }
        break;
    case 70:
        if (m_dxfSubclass == 1) layoutFlags = reader->getInt32();
        else plotLayoutFlags = reader->getInt32();
        break;
    case 76:
        if (m_dxfSubclass == 1) orthoViewType = reader->getInt32();
        else shadePlotMode = reader->getInt32();
        break;
    case 330:
        if (m_dxfSubclass == 1) paperSpaceBlockRecordHandle.ref = reader->getHandleString();
        else parentHandle = reader->getHandleString();   //structural owner
        break;
    // ---- AcDbPlotSettings prefix (unambiguous) ----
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
    case 40: marginLeft = reader->getDouble(); break;
    case 41: marginBottom = reader->getDouble(); break;
    case 42: marginRight = reader->getDouble(); break;
    case 43: marginTop = reader->getDouble(); break;
    case 44: paperWidth = reader->getDouble(); break;
    case 45: paperHeight = reader->getDouble(); break;
    case 46: plotOriginX = reader->getDouble(); break;
    case 47: plotOriginY = reader->getDouble(); break;
    case 48: windowMinX = reader->getDouble(); break;
    case 49: windowMinY = reader->getDouble(); break;
    case 140: windowMaxX = reader->getDouble(); break;
    case 141: windowMaxY = reader->getDouble(); break;
    case 142: realWorldUnits = reader->getDouble(); break;
    case 143: drawingUnits = reader->getDouble(); break;
    case 72: paperUnits = reader->getInt32(); break;
    case 73: plotRotation = reader->getInt32(); break;
    case 74: plotType = reader->getInt32(); break;
    case 75: scaleType = reader->getInt32(); break;
    case 77: shadePlotResLevel = reader->getInt32(); break;
    case 78: shadePlotCustomDPI = reader->getInt32(); break;
    case 147: scaleFactor = reader->getDouble(); break;
    case 148: paperImageOriginX = reader->getDouble(); break;
    case 149: paperImageOriginY = reader->getDouble(); break;
    // ---- AcDbLayout body (unambiguous) ----
    case 71: tabOrder = reader->getInt32(); break;
    case 10: limMinX = reader->getDouble(); break;
    case 20: limMinY = reader->getDouble(); break;
    case 11: limMaxX = reader->getDouble(); break;
    case 21: limMaxY = reader->getDouble(); break;
    case 12: insPoint.x = reader->getDouble(); break;
    case 22: insPoint.y = reader->getDouble(); break;
    case 32: insPoint.z = reader->getDouble(); break;
    case 13: ucsOrigin.x = reader->getDouble(); break;
    case 23: ucsOrigin.y = reader->getDouble(); break;
    case 33: ucsOrigin.z = reader->getDouble(); break;
    case 14: extMin.x = reader->getDouble(); break;
    case 24: extMin.y = reader->getDouble(); break;
    case 34: extMin.z = reader->getDouble(); break;
    case 15: extMax.x = reader->getDouble(); break;
    case 25: extMax.y = reader->getDouble(); break;
    case 35: extMax.z = reader->getDouble(); break;
    case 16: ucsXAxis.x = reader->getDouble(); break;
    case 26: ucsXAxis.y = reader->getDouble(); break;
    case 36: ucsXAxis.z = reader->getDouble(); break;
    case 17: ucsYAxis.x = reader->getDouble(); break;
    case 27: ucsYAxis.y = reader->getDouble(); break;
    case 37: ucsYAxis.z = reader->getDouble(); break;
    case 146: elevation = reader->getDouble(); break;
    case 331: lastActiveViewportHandle.ref = reader->getHandleString(); break;
    case 345: namedUcsHandle.ref = reader->getHandleString(); break;
    case 346: baseUcsHandle.ref = reader->getHandleString(); break;
    case 333:
        if (!reader->isValidHandleString())
            return false;
        shadePlotHandle.ref = reader->getHandleString();
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_Layout::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
        sBuf = &sBuff;
    }
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing Layout *******************************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuff = *buf;
    dwgBuffer bodyStringBuff = *sBuf;
    dwgBuffer *bodyBuf = &bodyBuff;
    dwgBuffer *bodySBuf = version > DRW::AC1018 ? &bodyStringBuff
                                                : &bodyBuff;

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuff, objSize, bodyEnd, stringEnd))
        return fail();

    const auto readShort = [&](std::int32_t& value) {
        return readBitShortWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readLong = [&](std::int32_t& value) {
        return readBitLongWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto finiteCoord = [](const DRW_Coord& value) {
        return std::isfinite(value.x) && std::isfinite(value.y)
            && std::isfinite(value.z);
    };
    const auto readDouble = [&](double& value) {
        return readBitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && std::isfinite(value);
    };
    const auto readRawDouble = [&](double& value) {
        return readRawDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && std::isfinite(value);
    };
    const auto readPoint = [&](DRW_Coord& value) {
        return read3BitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && finiteCoord(value);
    };
    const auto readText = [&](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodySBuf, version,
                                            bodyEnd, stringEnd, value);
    };

    UTF8STRING parsedPageSetupName;
    UTF8STRING parsedPrinterConfig;
    std::int32_t parsedPlotLayoutFlags = 0;
    double parsedMarginLeft = 0.0;
    double parsedMarginBottom = 0.0;
    double parsedMarginRight = 0.0;
    double parsedMarginTop = 0.0;
    double parsedPaperWidth = 0.0;
    double parsedPaperHeight = 0.0;
    UTF8STRING parsedPaperSize;
    double parsedPlotOriginX = 0.0;
    double parsedPlotOriginY = 0.0;
    std::int32_t parsedPaperUnits = 0;
    std::int32_t parsedPlotRotation = 0;
    std::int32_t parsedPlotType = 0;
    double parsedWindowMinX = 0.0;
    double parsedWindowMinY = 0.0;
    double parsedWindowMaxX = 0.0;
    double parsedWindowMaxY = 0.0;
    UTF8STRING parsedPlotViewName;
    double parsedRealWorldUnits = 0.0;
    double parsedDrawingUnits = 0.0;
    UTF8STRING parsedCurrentStyleSheet;
    std::int32_t parsedScaleType = 0;
    double parsedScaleFactor = 0.0;
    double parsedPaperImageOriginX = 0.0;
    double parsedPaperImageOriginY = 0.0;
    std::int32_t parsedShadePlotMode = 0;
    std::int32_t parsedShadePlotResLevel = 0;
    std::int32_t parsedShadePlotCustomDPI = 0;
    UTF8STRING parsedName;
    std::int32_t parsedTabOrder = 0;
    std::int32_t parsedLayoutFlags = 0;
    DRW_Coord parsedUcsOrigin;
    double parsedLimMinX = 0.0;
    double parsedLimMinY = 0.0;
    double parsedLimMaxX = 0.0;
    double parsedLimMaxY = 0.0;
    DRW_Coord parsedInsPoint;
    DRW_Coord parsedUcsXAxis;
    DRW_Coord parsedUcsYAxis;
    double parsedElevation = 0.0;
    std::int32_t parsedOrthoViewType = 0;
    DRW_Coord parsedExtMin;
    DRW_Coord parsedExtMax;
    std::int32_t parsedViewportCount = 0;

    // ODA §20.4.84: LAYOUT body embeds the PLOTSETTINGS prefix inline,
    // then layout-specific fields, then a common handle tail.

    // --- PLOTSETTINGS prefix ---
    if (!readText(parsedPageSetupName) || !readText(parsedPrinterConfig)
        || !readShort(parsedPlotLayoutFlags)
        || !readDouble(parsedMarginLeft) || !readDouble(parsedMarginBottom)
        || !readDouble(parsedMarginRight) || !readDouble(parsedMarginTop)
        || !readDouble(parsedPaperWidth) || !readDouble(parsedPaperHeight)
        || !readText(parsedPaperSize) || !readDouble(parsedPlotOriginX)
        || !readDouble(parsedPlotOriginY) || !readShort(parsedPaperUnits)
        || !readShort(parsedPlotRotation) || !readShort(parsedPlotType)
        || !readDouble(parsedWindowMinX) || !readDouble(parsedWindowMinY)
        || !readDouble(parsedWindowMaxX) || !readDouble(parsedWindowMaxY))
        return fail();

    if (hasLegacyPlotViewName(version)) {
        // R13-R2000: plotViewName precedes scale fields.
        if (!readText(parsedPlotViewName))
            return fail();
    }

    if (!readDouble(parsedRealWorldUnits) || !readDouble(parsedDrawingUnits)
        || !readText(parsedCurrentStyleSheet)
        || !readShort(parsedScaleType) || !readDouble(parsedScaleFactor)
        || !readDouble(parsedPaperImageOriginX)
        || !readDouble(parsedPaperImageOriginY))
        return fail();

    if (version >= DRW::AC1018) { // R2004+
        if (!readShort(parsedShadePlotMode)
            || !readShort(parsedShadePlotResLevel)
            || !readShort(parsedShadePlotCustomDPI))
            return fail();
    }

    // --- LAYOUT-specific fields ---
    if (!readText(parsedName) || !readLong(parsedTabOrder)
        || !readShort(parsedLayoutFlags) || !readPoint(parsedUcsOrigin)
        || !readRawDouble(parsedLimMinX) || !readRawDouble(parsedLimMinY)
        || !readRawDouble(parsedLimMaxX) || !readRawDouble(parsedLimMaxY)
        || !readPoint(parsedInsPoint) || !readPoint(parsedUcsXAxis)
        || !readPoint(parsedUcsYAxis) || !readDouble(parsedElevation)
        || !readShort(parsedOrthoViewType) || !readPoint(parsedExtMin)
        || !readPoint(parsedExtMax))
        return fail();

    if (version >= DRW::AC1018) {
        // The AC1024 source-sample bit trace confirms a BL count: probing the
        // same field as RL yields 276669504 for the two-viewport Layout1, while
        // BL yields 2 and ends at the expected object-body bit. LibreDWG's
        // dwg.spec also declares FIELD_BL. ODA v5.4.1 §20.4.84 labels the field
        // RL, which conflicts with these observed bytes; keep this discrepancy
        // explicit rather than attributing BL to that table.
        if (!readLong(parsedViewportCount))
            return fail();
        // Bound a corrupt/hostile count before the reserve() below — mirrors the
        // file-wide guard convention (SortEntsTable numEntries, IDBUFFER numIds).
        // An unbounded viewportCount (e.g. 0x7FFFFFFF) would reserve() ~8.5 GB.
        if (parsedViewportCount < 0
            || parsedViewportCount > kMaxViewportCount) {
            DRW_DBG("LAYOUT viewportCount out of range: ");
            DRW_DBG(parsedViewportCount); DRW_DBG("\n");
            return fail();
        }
    }

    const std::uint64_t bodyBitOffset = currentObjectDwgBit(bodyBuf);
    if (!bodyBuf->isGood() || !bodySBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd))
        return fail();

    *buf = *bodyBuf;
    if (sBuf != buf)
        *sBuf = *bodySBuf;

    // --- Handle stream ---
    // The LAYOUT record uses object common handles: only the owner is
    // relative to the object handle; reactors and xdictionary are raw
    // references.  The object-size boundary also applies to AC1018, where
    // the handle stream follows the data stream in the same buffer.
    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *hBuf, handleEndBit))
        return fail();
    seekObjectHandleStream(version, hBuf, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactorHandles;
    std::uint32_t parsedXDictHandle = 0;
    const bool legacyLayout = version == DRW::AC1012 || version == DRW::AC1014;
    if (!hBuf->isGood()
        || !readObjectCommonHandles(hBuf, version, handle, numReactors,
                                    xDictFlag, &parsedParentHandle,
                                    &parsedReactorHandles, &parsedXDictHandle,
                                    handleEndBit, legacyLayout, false,
                                    oType == DRW::DwgDimStyleObjectType,
                                    legacyLayout))
        return fail();

    dwgHandle parsedPlotViewHandle;
    dwgHandle parsedShadePlotHandle;
    dwgHandle parsedPaperSpaceBlockRecordHandle;
    dwgHandle parsedLastActiveViewportHandle;
    dwgHandle parsedBaseUcsHandle;
    dwgHandle parsedNamedUcsHandle;
    const auto readLayoutHandle = [&](dwgHandle& value, std::uint8_t role) {
        if (!readDwgObjectHandleWithinFrame(version, *hBuf, false, value))
            return false;
        // R13/R14 LAYOUT has typed inline references (ODA 20.4.84).
        // Never publish a truncated target or a different handle role.
        return !legacyLayout
            || (value.ref64 <= std::numeric_limits<std::uint32_t>::max()
                && hasDwgHandleReferenceRole(value, role));
    };
    if ((version >= DRW::AC1018
         && !readDwgObjectHandleWithinFrame(version, *hBuf, false, parsedPlotViewHandle))
        || (version > DRW::AC1018
            && !readDwgObjectHandleWithinFrame(version, *hBuf, false, parsedShadePlotHandle))
        || !readLayoutHandle(parsedPaperSpaceBlockRecordHandle, DRW::DwgSoftPointer)
        || !readLayoutHandle(parsedLastActiveViewportHandle, DRW::DwgSoftPointer)
        || !readLayoutHandle(parsedBaseUcsHandle, DRW::DwgHardPointer)
        || !readLayoutHandle(parsedNamedUcsHandle, DRW::DwgHardPointer))
        return fail();

    std::vector<std::uint32_t> parsedViewportHandles;
    if (version >= DRW::AC1018) {
        if (static_cast<std::uint64_t>(parsedViewportCount)
                > minimumHandleCountBudgetWithin(hBuf, handleEndBit))
            return fail();
        if (!DRW::reserve(parsedViewportHandles,
                          parsedViewportCount > 0 ? parsedViewportCount : 0))
            return fail();
        for (std::int32_t i = 0; i < parsedViewportCount; ++i) {
            dwgHandle viewportHandle;
            if (!readDwgObjectHandleWithinFrame(version, *hBuf, false, viewportHandle))
                return fail();
            parsedViewportHandles.push_back(viewportHandle.ref);
        }
    }

    if (!hBuf->isGood())
        return fail();
    pageSetupName = std::move(parsedPageSetupName);
    printerConfig = std::move(parsedPrinterConfig);
    plotLayoutFlags = parsedPlotLayoutFlags;
    marginLeft = parsedMarginLeft;
    marginBottom = parsedMarginBottom;
    marginRight = parsedMarginRight;
    marginTop = parsedMarginTop;
    paperWidth = parsedPaperWidth;
    paperHeight = parsedPaperHeight;
    paperSize = std::move(parsedPaperSize);
    plotOriginX = parsedPlotOriginX;
    plotOriginY = parsedPlotOriginY;
    paperUnits = parsedPaperUnits;
    plotRotation = parsedPlotRotation;
    plotType = parsedPlotType;
    windowMinX = parsedWindowMinX;
    windowMinY = parsedWindowMinY;
    windowMaxX = parsedWindowMaxX;
    windowMaxY = parsedWindowMaxY;
    plotViewName = std::move(parsedPlotViewName);
    realWorldUnits = parsedRealWorldUnits;
    drawingUnits = parsedDrawingUnits;
    currentStyleSheet = std::move(parsedCurrentStyleSheet);
    scaleType = parsedScaleType;
    scaleFactor = parsedScaleFactor;
    paperImageOriginX = parsedPaperImageOriginX;
    paperImageOriginY = parsedPaperImageOriginY;
    shadePlotMode = parsedShadePlotMode;
    shadePlotResLevel = parsedShadePlotResLevel;
    shadePlotCustomDPI = parsedShadePlotCustomDPI;
    name = std::move(parsedName);
    tabOrder = parsedTabOrder;
    layoutFlags = parsedLayoutFlags;
    ucsOrigin = parsedUcsOrigin;
    limMinX = parsedLimMinX;
    limMinY = parsedLimMinY;
    limMaxX = parsedLimMaxX;
    limMaxY = parsedLimMaxY;
    insPoint = parsedInsPoint;
    ucsXAxis = parsedUcsXAxis;
    ucsYAxis = parsedUcsYAxis;
    elevation = parsedElevation;
    orthoViewType = parsedOrthoViewType;
    extMin = parsedExtMin;
    extMax = parsedExtMax;
    viewportCount = parsedViewportCount;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactorHandles);
    xDictHandle = parsedXDictHandle;
    plotViewHandle = parsedPlotViewHandle;
    shadePlotHandle = parsedShadePlotHandle;
    paperSpaceBlockRecordHandle = parsedPaperSpaceBlockRecordHandle;
    lastActiveViewportHandle = parsedLastActiveViewportHandle;
    baseUcsHandle = parsedBaseUcsHandle;
    namedUcsHandle = parsedNamedUcsHandle;
    viewportHandles = std::move(parsedViewportHandles);

    DRW_DBG("layout name: "); DRW_DBG(name);
    DRW_DBG(" tabOrder: "); DRW_DBG(tabOrder);
    DRW_DBG(" viewportCount: "); DRW_DBG(viewportCount); DRW_DBG("\n");

    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_MLineStyle::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    constexpr std::uint8_t flagsField = 0x01u;
    constexpr std::uint8_t descriptionField = 0x02u;
    constexpr std::uint8_t fillColorField = 0x04u;
    constexpr std::uint8_t startAngleField = 0x08u;
    constexpr std::uint8_t endAngleField = 0x10u;
    switch (code) {
    case 70:
        if ((dxfStyleFieldsSeen & flagsField) != 0u)
            return false;
        flags = reader->getInt32();
        dxfStyleFieldsSeen |= flagsField;
        break;
    case 3:
        if ((dxfStyleFieldsSeen & descriptionField) != 0u)
            return false;
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedDescriptionBytes, description,
                reader->getUtf8String()))
            return false;
        dxfStyleFieldsSeen |= descriptionField;
        break;
    case 62:
        //Before the first element (no 49 seen) 62 is the style fill color;
        //after a 49 it is the current element's color.
        if (elements.empty()) {
            if ((dxfStyleFieldsSeen & fillColorField) != 0u)
                return false;
            dxfStyleFieldsSeen |= fillColorField;
            fillColor = reader->getInt32();
            fillColor24 = -1;
            fillColorMethod = 0;
            fillColorName.clear();
            fillColorBookName.clear();
        } else {
            std::uint8_t& fields = dxfElementFieldMasks.back();
            if ((fields & 0x02u) != 0)
                return false;
            elements.back().color = reader->getInt32();
            fields |= 0x02u;
            elements.back().color24 = -1;
            elements.back().colorMethod = 0;
            elements.back().colorName.clear();
            elements.back().colorBookName.clear();
        }
        break;
    case 51:
        if ((dxfStyleFieldsSeen & startAngleField) != 0u)
            return false;
        startAngle = reader->getDouble();
        dxfStyleFieldsSeen |= startAngleField;
        break;
    case 52:
        if ((dxfStyleFieldsSeen & endAngleField) != 0u)
            return false;
        endAngle = reader->getDouble();
        dxfStyleFieldsSeen |= endAngleField;
        break;
    case 71:
        if (dxfElementCountSeen)
            return false;
        dxfDeclaredElementCount = reader->getInt32();
        if (dxfDeclaredElementCount < 0
            || dxfDeclaredElementCount
                > std::numeric_limits<std::uint8_t>::max())
            return false;
        dxfElementCountSeen = true;
        break;
    case 49: {
        DRW_MLineElement element;
        element.offset = reader->getDouble();
        elements.push_back(element);
        dxfElementFieldMasks.push_back(0x01u);
        break;
    }
    case 6:
        if (elements.empty())
            return false;
        if ((dxfElementFieldMasks.back() & 0x04u) != 0)
            return false;
        if (!replaceDxfRetainedStringField(
                reader, elements.back().m_dxfRetainedLinetypeBytes,
                elements.back().linetype, reader->getUtf8String()))
            return false;
        dxfElementFieldMasks.back() |= 0x04u;
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_MLineStyle::validateDxfRecord() const noexcept {
    return dxfElementCountSeen && dxfDeclaredElementCount >= 0
        && static_cast<std::size_t>(dxfDeclaredElementCount) == elements.size()
        && dxfElementFieldMasks.size() == elements.size()
        && std::all_of(dxfElementFieldMasks.cbegin(), dxfElementFieldMasks.cend(),
            [](std::uint8_t fields) { return fields == 0x07u; });
}

bool DRW_MLineStyle::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    DRW_MLineStyle parsed;
    parsed.reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {//2007+
        sBuf = &sBuff;
    }
    bool ret = parsed.DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing MLineStyle ***************************************\n");
    if (!ret)
        return fail();
    // Per ODA spec §20.4.73 / LibreDWG dwg_decode_MLINESTYLE:
    //   TV name, TV description, BS flags, CMC fill_color, BD start_angle,
    //   BD end_angle, RC num_lines, then per-line: BD offset, CMC color,
    //   BS lt_index OR H lt_handle (handle in handle stream R2007+).
    dwgBuffer bodyBuff = *buf;
    dwgBuffer bodyStringBuff = sBuff;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuff : buf;
    dwgBuffer *bodySBuf = version > DRW::AC1018 ? &bodyStringBuff : sBuf;

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuff, parsed.objSize, bodyEnd, stringEnd))
        return fail();

    const auto readText = [version, bodyBuf, bodySBuf, bodyEnd,
                           stringEnd](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodySBuf, version,
                                            bodyEnd, stringEnd, value);
    };
    const auto readShort = [bodyBuf, version, bodyEnd](int& value) {
        std::int32_t parsedValue = 0;
        if (!readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                    parsedValue))
            return false;
        value = static_cast<int>(parsedValue);
        return true;
    };
    const auto readDouble = [bodyBuf, version, bodyEnd](double& value) {
        return readBitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && std::isfinite(value);
    };
    DRW_MLINESTYLE_TRACE_BEGIN(nameStartBit, bodySBuf);
    if (!readText(parsed.name))
        return fail();
    DRW_MLINESTYLE_TRACE_SPAN(parsed.handle, version, "string", "name",
                              nameStartBit, currentObjectDwgBit(bodySBuf));
    DRW_MLINESTYLE_TRACE_BEGIN(descriptionStartBit, bodySBuf);
    if (!readText(parsed.description))
        return fail();
    DRW_MLINESTYLE_TRACE_SPAN(parsed.handle, version, "string", "description",
                              descriptionStartBit,
                              currentObjectDwgBit(bodySBuf));
    DRW_MLINESTYLE_TRACE_BEGIN(flagsStartBit, bodyBuf);
    if (!readShort(parsed.flags))
        return fail();
    DRW_MLINESTYLE_TRACE_SPAN(parsed.handle, version, "body", "flags",
                              flagsStartBit, currentObjectDwgBit(bodyBuf));

    std::int32_t fillRgb = -1;
    UTF8STRING fillName, fillBook;
    std::uint8_t fillMethod = 0;
    std::uint8_t fillFlags = 0;
    std::uint16_t fillIndex = 0;
    std::uint32_t parsedFillColorValue = 0;
    DRW_MLINESTYLE_TRACE_BEGIN(fillBodyStartBit, bodyBuf);
    DRW_MLINESTYLE_TRACE_BEGIN(fillStringStartBit, bodySBuf);
    if (!readCmColorWithinBounds(bodyBuf, bodySBuf, version, bodyEnd, stringEnd,
                               parsedFillColorValue, &fillRgb, &fillName,
                               &fillBook, nullptr, &fillMethod, &fillFlags,
                               &fillIndex))
        return fail();
    DRW_MLINESTYLE_TRACE_SPAN(parsed.handle, version, "body", "fill_color",
                              fillBodyStartBit, currentObjectDwgBit(bodyBuf));
    DRW_MLINESTYLE_TRACE_SPAN(parsed.handle, version, "string",
                              "fill_color.embedded", fillStringStartBit,
                              currentObjectDwgBit(bodySBuf));
    const int parsedFillColor = static_cast<int>(parsedFillColorValue);
    double parsedStartAngle = 0.0;
    double parsedEndAngle = 0.0;
    std::uint8_t numLines = 0;
    DRW_MLINESTYLE_TRACE_BEGIN(startAngleStartBit, bodyBuf);
    if (!readDouble(parsedStartAngle))
        return fail();
    DRW_MLINESTYLE_TRACE_SPAN(parsed.handle, version, "body", "start_angle",
                              startAngleStartBit, currentObjectDwgBit(bodyBuf));
    DRW_MLINESTYLE_TRACE_BEGIN(endAngleStartBit, bodyBuf);
    if (!readDouble(parsedEndAngle))
        return fail();
    DRW_MLINESTYLE_TRACE_SPAN(parsed.handle, version, "body", "end_angle",
                              endAngleStartBit, currentObjectDwgBit(bodyBuf));
    DRW_MLINESTYLE_TRACE_BEGIN(numLinesStartBit, bodyBuf);
    if (!readRawCharWithinBody(bodyBuf, version, bodyEnd, numLines))
        return fail();
    DRW_MLINESTYLE_TRACE_SPAN(parsed.handle, version, "body", "num_lines",
                              numLinesStartBit, currentObjectDwgBit(bodyBuf));
    DRW_DBG("mlinestyle name: "); DRW_DBG(parsed.name);
    DRW_DBG(" desc: "); DRW_DBG(parsed.description);
    DRW_DBG(" flags: "); DRW_DBG(parsed.flags);
    DRW_DBG(" fill: "); DRW_DBG(parsedFillColor);
    DRW_DBG(" lines: "); DRW_DBG(numLines); DRW_DBG("\n");
    std::vector<DRW_MLineElement> parsedElements;
    if (!DRW::reserve(parsedElements, static_cast<int>(numLines)))
        return fail();
    for (std::uint32_t i = 0; i < numLines; ++i) {
        DRW_MLineElement e;
        DRW_MLINESTYLE_TRACE_BEGIN(elementOffsetStartBit, bodyBuf);
        if (!readDouble(e.offset))
            return fail();
#if defined(DRW_DWG_MLINESTYLE_SPAN_TRACE) || defined(DRW_DWG_MLINESTYLE_AC1027_SPAN_TRACE)
        const std::string elementField =
            "element[" + std::to_string(i) + "].offset";
#endif
        DRW_MLINESTYLE_TRACE_SPAN(parsed.handle, version, "body",
                                  elementField.c_str(), elementOffsetStartBit,
                                  currentObjectDwgBit(bodyBuf));
        std::int32_t elRgb = -1;
        UTF8STRING colorName, colorBookName;
        std::uint8_t colorMethod = 0;
        std::uint8_t colorFlags = 0;
        std::uint16_t colorIndex = 0;
        std::uint32_t elementColorValue = 0;
        DRW_MLINESTYLE_TRACE_BEGIN(colorBodyStartBit, bodyBuf);
        DRW_MLINESTYLE_TRACE_BEGIN(colorStringStartBit, bodySBuf);
        if (!readCmColorWithinBounds(bodyBuf, bodySBuf, version, bodyEnd,
                                     stringEnd,
                                   elementColorValue, &elRgb, &colorName,
                                   &colorBookName, nullptr, &colorMethod,
                                   &colorFlags, &colorIndex))
            return fail();
#if defined(DRW_DWG_MLINESTYLE_SPAN_TRACE) || defined(DRW_DWG_MLINESTYLE_AC1027_SPAN_TRACE)
        const std::string colorField =
            "element[" + std::to_string(i) + "].color";
        const std::string colorStringField = colorField + ".embedded";
#endif
        DRW_MLINESTYLE_TRACE_SPAN(parsed.handle, version, "body",
                                  colorField.c_str(), colorBodyStartBit,
                                  currentObjectDwgBit(bodyBuf));
        DRW_MLINESTYLE_TRACE_SPAN(parsed.handle, version, "string",
                                  colorStringField.c_str(), colorStringStartBit,
                                  currentObjectDwgBit(bodySBuf));
        e.color = static_cast<int>(elementColorValue);
        e.color24 = elRgb;
        e.colorMethod = colorMethod;
        e.colorFlags = colorFlags;
        e.colorName = std::move(colorName);
        e.colorBookName = std::move(colorBookName);
        if (version >= DRW::AC1018)
            e.colorDwgIndex = colorIndex;
        // Per ODA/libreDWG (dwg.spec MLINESTYLE): PRE-R2018 stores the
        // per-element linetype as an inline signed BS index (SUB_FIELD_BSd
        // lt.index); R2018+ uses a linetype HANDLE in the object handle
        // stream instead. The previous gate was INVERTED — it read the BS
        // only for R2018+ and skipped it pre-R2018, desyncing every element
        // by one BS for the common R2000-R2013 case. Read the signed inline
        // index pre-R2018; getSBitShort preserves the negative BYLAYER(32767)/
        // BYBLOCK(32766)-style sentinels. The R2018+ handle read is 0B.4b.
        if (version < DRW::AC1032) {  // pre-R2018
            std::int32_t parsedLinetypeIndex = 0;
            DRW_MLINESTYLE_TRACE_BEGIN(linetypeIndexStartBit, bodyBuf);
            if (!readSBitShortWithinBody(bodyBuf, version, bodyEnd,
                                         parsedLinetypeIndex))
                return fail();
            e.linetypeIndex = static_cast<int>(parsedLinetypeIndex);
#if defined(DRW_DWG_MLINESTYLE_SPAN_TRACE) || defined(DRW_DWG_MLINESTYLE_AC1027_SPAN_TRACE)
            const std::string linetypeField =
                "element[" + std::to_string(i) + "].lt.index";
#endif
            DRW_MLINESTYLE_TRACE_SPAN(parsed.handle, version, "body",
                                      linetypeField.c_str(),
                                      linetypeIndexStartBit,
                                      currentObjectDwgBit(bodyBuf));
        }
        parsedElements.push_back(std::move(e));
    }
    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!bodyBuf->isGood() || !bodySBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd))
        return fail();

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = version > DRW::AC1018 ? &hBuff : buf;
    seekObjectHandleStream(version, hBuf, parsed.objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuf->isGood()
        || !parsed.readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();
    DRW_MLINESTYLE_TRACE_STATE(parsed.handle, version, "xdictionary_missing",
                               static_cast<std::uint32_t>(parsed.xDictFlag));
    std::vector<DRW_DwgSubrecordRange> parsedLinetypeHandleSpans;
    if (version >= DRW::AC1032) {  // R2018+: linetypes are handles
        if (!DRW::reserve(parsedLinetypeHandleSpans,
                          static_cast<int>(parsedElements.size())))
            return fail();
        for (DRW_MLineElement& e : parsedElements) {
            std::uint64_t startBit = 0u;
            if (!objectCurrentBit(*hBuf, startBit))
                return fail();
            dwgHandle linetypeHandle;
            if (!parsed.readDwgObjectHandleWithinFrame(version, *hBuf, false, linetypeHandle))
                return fail();
            std::uint64_t endBit = 0u;
            if (!objectCurrentBit(*hBuf, endBit) || endBit < startBit)
                return fail();
            const bool canonicalNull = linetypeHandle.ref == 0u
                && linetypeHandle.rawCode == DRW::DwgNullReference;
            if (linetypeHandle.rawCode != DRW::DwgHardPointer
                && !canonicalNull) {
                DRW_DBG("MLINESTYLE element linetype handle role mismatch: ");
                DRW_DBG(static_cast<unsigned int>(linetypeHandle.rawCode));
                DRW_DBG(" target "); DRW_DBG(linetypeHandle.ref);
                DRW_DBG("\n");
                return fail();
            }
            DRW_DwgSubrecordRange span;
            span.m_name = "element["
                + std::to_string(parsedLinetypeHandleSpans.size())
                + "].linetypeHandle";
            span.m_startBit = startBit;
            span.m_bitSize = endBit - startBit;
            span.m_version = version;
            span.m_rawHandleCode = linetypeHandle.rawCode;
            span.m_parseComplete = true;
            parsedLinetypeHandleSpans.push_back(std::move(span));
            e.linetypeHandle = linetypeHandle.ref;
            DRW_DBG(" mlinestyle element linetype Handle: ");
            DRW_DBG(e.linetypeHandle); DRW_DBG("\n");
        }
    }
    if (!buf->isGood() || !sBuf->isGood() || !hBuf->isGood())
        return fail();

    parsed.fillColor = parsedFillColor;
    parsed.fillColor24 = fillRgb;
    parsed.fillColorMethod = fillMethod;
    parsed.fillColorFlags = fillFlags;
    parsed.fillColorName = std::move(fillName);
    parsed.fillColorBookName = std::move(fillBook);
    if (version >= DRW::AC1018)
        parsed.fillColorDwgIndex = fillIndex;
    parsed.startAngle = parsedStartAngle * kMLineRadiansToDegrees;
    parsed.endAngle = parsedEndAngle * kMLineRadiansToDegrees;
    if (!std::isfinite(parsed.startAngle) || !std::isfinite(parsed.endAngle))
        return fail();
    parsed.elements = std::move(parsedElements);
    parsed.m_linetypeHandleSpans = std::move(parsedLinetypeHandleSpans);
    parsed.parentHandle = parsedParentHandle;
    parsed.reactorHandles = std::move(parsedReactors);
    parsed.xDictHandle = parsedXDictHandle;
    *this = std::move(parsed);
    return true;
    } catch (...) {
        return fail();
    }
}

#undef DRW_MLINESTYLE_TRACE_BEGIN
#undef DRW_MLINESTYLE_TRACE_SPAN
#undef DRW_MLINESTYLE_TRACE_STATE

// MLINESTYLE fixed object type 73. Inverse of parseDwg above:
// name/description strings, scalar fields, element bodies, common object
// handles, then R2018+ per-element linetype handles.
bool DRW_MLineStyle::encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf, dwgBufferW *hdlBuf) const {
    struct EncodedCmcColor {
        std::uint8_t method = 0u;
        std::uint8_t flags = 0u;
        std::uint16_t index = 0u;
        const UTF8STRING *name = nullptr;
        const UTF8STRING *bookName = nullptr;
    };
    const auto prepareCmcColor = [version, buf, strBuf](
            int color, int rgb24, std::uint8_t sourceMethod,
            std::uint8_t sourceFlags, const UTF8STRING& name,
            const UTF8STRING& bookName, std::uint16_t sourceRawIndex,
            EncodedCmcColor& output) {
        // The R2004+ CMC index is specified as reserved zero. Keep anomalous
        // parsed values available to callers, but never normalize them away
        // when writing any target version.
        if (color < 0 || rgb24 < -1 || sourceRawIndex != 0u)
            return false;
        std::uint8_t canonicalMethod = 0u;
        std::uint16_t colorIndex = 0u;
        if (!canonicalDwgCmcColor(static_cast<std::uint32_t>(color), rgb24,
                                  canonicalMethod, colorIndex)
            || (sourceMethod != 0u && sourceMethod != canonicalMethod))
            return false;

        std::uint8_t flags = sourceFlags;
        if (flags == 0u && (!name.empty() || !bookName.empty())) {
            flags = static_cast<std::uint8_t>(
                (name.empty() ? 0u : 1u) | (bookName.empty() ? 0u : 2u));
        }
        if ((flags & ~0x03u) != 0u
            || ((flags & 0x01u) == 0u && !name.empty())
            || ((flags & 0x02u) == 0u && !bookName.empty())
            || name.size() > kMaxCadValueBytes
            || bookName.size() > kMaxCadValueBytes - name.size())
            return false;

        if (version < DRW::AC1018
            && (rgb24 >= 0 || flags != 0u || !name.empty()
                || !bookName.empty()))
            return false;
        if (version > DRW::AC1018 && flags != 0u
            && (strBuf == nullptr || strBuf == buf))
            return false;

        output.method = sourceMethod != 0u ? sourceMethod : canonicalMethod;
        output.flags = flags;
        output.index = colorIndex;
        output.name = &name;
        output.bookName = &bookName;
        return true;
    };
    EncodedCmcColor encodedFillColor;
    if (buf == nullptr || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1
        || elements.size() > std::numeric_limits<std::uint8_t>::max()
        || !validUnsignedBitShort(flags)
        || !std::isfinite(startAngle) || !std::isfinite(endAngle)
        || !prepareCmcColor(fillColor, fillColor24, fillColorMethod,
                            fillColorFlags, fillColorName,
                            fillColorBookName, fillColorDwgIndex,
                            encodedFillColor))
        return false;
    for (const DRW_MLineElement& element : elements) {
        EncodedCmcColor elementColor;
        if (!std::isfinite(element.offset)
            || !prepareCmcColor(element.color, element.color24,
                                element.colorMethod, element.colorFlags,
                                element.colorName, element.colorBookName,
                                element.colorDwgIndex,
                                elementColor))
            return false;
    }
    if (version < DRW::AC1032) {
        const auto invalidLinetypeIndex = [](const DRW_MLineElement& element) {
            return element.linetypeIndex < std::numeric_limits<std::int16_t>::min()
                || element.linetypeIndex > std::numeric_limits<std::int16_t>::max();
        };
        if (std::any_of(elements.begin(), elements.end(), invalidLinetypeIndex))
            return false;
    }
    try {
        dwgBufferW *const callerBody = buf;
        dwgBufferW *const callerStringDest =
            (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
        dwgBufferW *const callerHandleDest =
            (hdlBuf != nullptr && version > DRW::AC1014)
                ? hdlBuf : callerBody;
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
        strBuf = separateStrings ? &stagedStrings : buf;
        hdlBuf = separateHandles ? &stagedHandles
            : callerHandleDest == callerStringDest && separateStrings
                ? &stagedStrings : buf;
        dwgBufferW *sb = (strBuf != nullptr && version > DRW::AC1018)
            ? strBuf : buf;
        dwgBufferW *hb = (hdlBuf != nullptr && version > DRW::AC1014)
            ? hdlBuf : buf;

        sb->putVariableText(version, name);
        sb->putVariableText(version, description);
        buf->putBitShort(static_cast<std::uint16_t>(flags));
        const auto writeColor = [version, buf, sb](
                const EncodedCmcColor& color, int rgb24) {
            if (version >= DRW::AC1018) {
                buf->putCmColorWithFlags(version, color.method, color.index,
                                         rgb24, *color.name, *color.bookName,
                                         color.flags, sb);
            } else {
                buf->putCmColor(version, color.index);
            }
        };
        writeColor(encodedFillColor, fillColor24);
        buf->putBitDouble(startAngle * kMLineDegreesToRadians);
        buf->putBitDouble(endAngle * kMLineDegreesToRadians);

        const std::size_t numLines = elements.size();
        buf->putRawChar8(static_cast<std::uint8_t>(numLines));
        for (std::size_t i = 0; i < numLines; ++i) {
            const DRW_MLineElement& e = elements[i];
            buf->putBitDouble(e.offset);
            EncodedCmcColor elementColor;
            if (!prepareCmcColor(e.color, e.color24, e.colorMethod,
                                 e.colorFlags, e.colorName, e.colorBookName,
                                 e.colorDwgIndex, elementColor))
                return false;
            writeColor(elementColor, e.color24);
            if (version < DRW::AC1032)
                buf->putSBitShort(static_cast<std::int16_t>(e.linetypeIndex));
        }
        const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
            ? extensionDictionaryFlag() : 0;
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            effectiveXDictFlag, &reactorHandles, xDictHandle);
        if (version >= DRW::AC1032) {
            for (std::size_t i = 0; i < numLines; ++i)
                hb->putHandle(makeRefW(
                    elements[i].linetypeHandle, DRW::DwgHardPointer));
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

// MLEADERSTYLE per ODA spec. Defensive parser following the MLEADER
// convention: bound-check counts and treat misalignment as non-fatal so the
// OBJECTS-section scan stays aligned even if a particular style record drifts.
bool DRW_MLeaderStyle::isValidDxfIntegerValue(
        int code, std::int32_t value) noexcept {
    if (code == 90)
        return value == -1 || value == 0 || value >= 2;
    if (code == 92) {
        constexpr std::array<std::int32_t, 27> lineWeights{{
            -3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40,
            50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211
        }};
        return std::find(lineWeights.begin(), lineWeights.end(), value)
            != lineWeights.end();
    }
    struct Domain {
        int code;
        std::int32_t minimum;
        std::int32_t maximum;
        bool includeDefaultZero;
    };
    constexpr std::array<Domain, 10> domains{{
        {170, 0, 3, false}, // content type
        {171, 0, 1, false}, // draw MLeader order
        {172, 0, 1, false}, // draw leader order
        {173, 0, 2, false}, // leader type
        {175, 0, 2, false}, // text angle type
        {176, 0, 2, false}, // text alignment type
        {177, 0, 1, false}, // block connection type
        {271, 0, 1, false}, // MText attachment direction
        {272, 9, 10, true}, // bottom attachment; zero is the local default
        {273, 9, 10, true}, // top attachment; zero is the local default
    }};
    const auto domain = std::find_if(domains.begin(), domains.end(),
        [code](const Domain& candidate) { return candidate.code == code; });
    return domain != domains.end()
        && ((domain->includeDefaultZero && value == 0)
            || (value >= domain->minimum && value <= domain->maximum));
}

bool DRW_MLeaderStyle::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // AcDbMLeaderStyle DXF.  All-scalar record (handles via 340-343); code map
    // matches the per-field comments on the class + dwgTs's MLEADERSTYLE decode.
    const auto readBoolean = [&reader](bool& value) {
        const int raw = reader->getInt32();
        if (raw < 0 || raw > 1)
            return false;
        value = raw == 1;
        return true;
    };
    const auto readDomainInteger = [&reader, code](std::uint16_t& value) {
        const std::int32_t raw = reader->getInt32();
        if (!DRW_MLeaderStyle::isValidDxfIntegerValue(code, raw))
            return false;
        value = static_cast<std::uint16_t>(raw);
        return true;
    };
    const auto readDomainInt32 = [&reader, code](std::int32_t& value) {
        const std::int32_t raw = reader->getInt32();
        if (!DRW_MLeaderStyle::isValidDxfIntegerValue(code, raw))
            return false;
        value = raw;
        return true;
    };
    const auto readColor = [&reader](int& color,
                                           std::int32_t& rgb24,
                                           std::uint8_t& method,
                                           std::uint8_t& flags,
                                           std::uint16_t& index,
                                           bool& metadataPresent,
                                           UTF8STRING& name,
                                           UTF8STRING& bookName) {
        dxfMLeaderColor::Value parsed;
        if (!dxfMLeaderColor::decodeDxf(reader->getInt32(), parsed))
            return false;
        color = parsed.index;
        rgb24 = parsed.rgb24;
        method = parsed.method;
        flags = 0u;
        index = 0u;
        metadataPresent = false;
        name.clear();
        bookName.clear();
        return true;
    };
    switch (code) {
    case 179: styleVersion = reader->getInt32(); break;
    case 170: return readDomainInteger(contentType);
    case 171: return readDomainInteger(drawMLeaderOrder);
    case 172: return readDomainInteger(drawLeaderOrder);
    case 90:  return readDomainInt32(maxLeaderPoints);
    case 40:  firstSegmentAngle = reader->getDouble(); break;
    case 41:  secondSegmentAngle = reader->getDouble(); break;
    case 173: return readDomainInteger(leaderType);
    case 91:
        return readColor(leaderColor, leaderColorRgb,
                         leaderColorDwgMethod, leaderColorDwgFlags,
                         leaderColorDwgIndex, leaderColorDwgMetadataPresent,
                         leaderColorName, leaderColorBookName);
    case 92:  return readDomainInt32(leaderLineWeight);
    case 290: return readBoolean(landingEnabled);
    case 42:  landingGap = reader->getDouble(); break;
    case 291: return readBoolean(autoIncludeLanding);
    case 43:  landingDistance = reader->getDouble(); break;
    case 3:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[0], description,
                reader->getUtf8String()))
            return false;
        break;
    case 44:  arrowHeadSize = reader->getDouble(); break;
    case 300:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[1], textDefault,
                reader->getUtf8String()))
            return false;
        break;
    case 174: leftAttachment = reader->getInt32(); break;
    case 178: rightAttachment = reader->getInt32(); break;
    case 175: return readDomainInteger(textAngleType);
    case 176: return readDomainInteger(textAlignmentType);
    case 93:
        return readColor(textColor, textColorRgb, textColorDwgMethod,
                         textColorDwgFlags, textColorDwgIndex,
                         textColorDwgMetadataPresent, textColorName,
                         textColorBookName);
    case 45:  textHeight = reader->getDouble(); break;
    case 292: return readBoolean(textFrameEnabled);
    case 297: return readBoolean(alwaysAlignTextLeft);
    case 46:  alignSpace = reader->getDouble(); break;
    case 94:
        return readColor(blockColor, blockColorRgb, blockColorDwgMethod,
                         blockColorDwgFlags, blockColorDwgIndex,
                         blockColorDwgMetadataPresent, blockColorName,
                         blockColorBookName);
    case 47:  blockScale.x = reader->getDouble(); break;
    case 49:  blockScale.y = reader->getDouble(); break;
    case 140: blockScale.z = reader->getDouble(); break;
    case 293: return readBoolean(blockScaleEnabled);
    case 141: blockRotation = reader->getDouble(); break;
    case 294: return readBoolean(blockRotationEnabled);
    case 177: return readDomainInteger(blockConnectionType);
    case 142: scaleFactor = reader->getDouble(); break;
    case 295: return readBoolean(propertyChanged);
    case 296: return readBoolean(isAnnotative);
    case 143: breakSize = reader->getDouble(); break;
    case 271: return readDomainInteger(attachmentDirection);
    case 273: return readDomainInteger(topAttachment);
    case 272: return readDomainInteger(bottomAttachment);
    case 298: return readBoolean(textExtended);
    case 340: leaderLineTypeHandle.ref = reader->getHandleString(); break;
    case 341: arrowHeadBlockHandle.ref = reader->getHandleString(); break;
    case 342: textStyleHandle.ref = reader->getHandleString(); break;
    case 343: blockHandle.ref = reader->getHandleString(); break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_MLeaderStyle::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    DRW_MLeaderStyle parsed;
    parsed.reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {  // 2007+
        sBuf = &sBuff;
    }
    bool ret = parsed.DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing MLeaderStyle ***************\n");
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

    const auto readText = [version, bodyBuf, bodySBuf, bodyEnd,
                           stringEnd](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodySBuf, version,
                                            bodyEnd, stringEnd, value);
    };
    const auto readShort = [bodyBuf, version, bodyEnd](std::uint16_t& value) {
        std::int32_t parsedValue = 0;
        if (!readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                    parsedValue))
            return false;
        value = static_cast<std::uint16_t>(parsedValue);
        return true;
    };
    const auto readLong = [bodyBuf, version, bodyEnd](std::int32_t& value) {
        return readBitLongWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readDouble = [bodyBuf, version, bodyEnd](double& value) {
        return readBitDoubleWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readFiniteDouble = [&readDouble](double& value) {
        return readDouble(value) && std::isfinite(value);
    };
    const auto readFlag = [bodyBuf, version, bodyEnd](bool& value) {
        return readBitWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readColor = [bodyBuf, bodySBuf, version, bodyEnd,
                            stringEnd](int& value, std::int32_t& rgb24,
                                       UTF8STRING& name,
                                       UTF8STRING& bookName,
                                       std::uint8_t& method,
                                       std::uint8_t& flags,
                                       std::uint16_t& reservedIndex) {
        std::uint32_t parsedValue = 0;
        std::int32_t parsedRgb = -1;
        bool hasRgbColor = false;
        std::uint8_t parsedMethod = 0;
        std::uint8_t parsedFlags = 0;
        std::uint16_t parsedIndex = 0;
        if (!readCmColorWithinBounds(bodyBuf, bodySBuf, version, bodyEnd,
                                     stringEnd, parsedValue, &parsedRgb,
                                     &name, &bookName, &hasRgbColor,
                                     &parsedMethod, &parsedFlags,
                                     &parsedIndex))
            return false;
        value = static_cast<int>(parsedValue);
        rgb24 = hasRgbColor ? parsedRgb : -1;
        method = parsedMethod;
        flags = parsedFlags;
        reservedIndex = parsedIndex;
        return true;
    };
    const auto readCoord = [bodyBuf, version, bodyEnd](DRW_Coord& value) {
        return read3BitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && std::isfinite(value.x) && std::isfinite(value.y)
            && std::isfinite(value.z);
    };

    std::uint16_t parsedStyleVersion = 2;
    std::uint16_t parsedContentType = 0;
    std::uint16_t parsedDrawMLeaderOrder = 0;
    std::uint16_t parsedDrawLeaderOrder = 0;
    std::int32_t parsedMaxLeaderPoints = 0;
    double parsedFirstSegmentAngle = 0.0;
    double parsedSecondSegmentAngle = 0.0;
    std::uint16_t parsedLeaderType = 0;
    int parsedLeaderColor = 0;
    std::int32_t parsedLeaderColorRgb = -1;
    std::uint8_t parsedLeaderColorDwgMethod = 0;
    std::uint8_t parsedLeaderColorDwgFlags = 0;
    std::uint16_t parsedLeaderColorDwgIndex = 0;
    UTF8STRING parsedLeaderColorName;
    UTF8STRING parsedLeaderColorBookName;
    std::int32_t parsedLeaderLineWeight = 0;
    bool parsedLandingEnabled = false;
    double parsedLandingGap = 0.0;
    bool parsedAutoIncludeLanding = false;
    double parsedLandingDistance = 0.0;
    UTF8STRING parsedDescription;
    double parsedArrowHeadSize = 0.0;
    UTF8STRING parsedTextDefault;
    std::uint16_t parsedLeftAttachment = 0;
    std::uint16_t parsedRightAttachment = 0;
    std::uint16_t parsedTextAngleType = 0;
    std::uint16_t parsedTextAlignmentType = 0;
    int parsedTextColor = 0;
    std::int32_t parsedTextColorRgb = -1;
    std::uint8_t parsedTextColorDwgMethod = 0;
    std::uint8_t parsedTextColorDwgFlags = 0;
    std::uint16_t parsedTextColorDwgIndex = 0;
    UTF8STRING parsedTextColorName;
    UTF8STRING parsedTextColorBookName;
    double parsedTextHeight = 0.0;
    bool parsedTextFrameEnabled = false;
    bool parsedAlwaysAlignTextLeft = false;
    double parsedAlignSpace = 0.0;
    int parsedBlockColor = 0;
    std::int32_t parsedBlockColorRgb = -1;
    std::uint8_t parsedBlockColorDwgMethod = 0;
    std::uint8_t parsedBlockColorDwgFlags = 0;
    std::uint16_t parsedBlockColorDwgIndex = 0;
    UTF8STRING parsedBlockColorName;
    UTF8STRING parsedBlockColorBookName;
    DRW_Coord parsedBlockScale(1, 1, 1);
    bool parsedBlockScaleEnabled = false;
    double parsedBlockRotation = 0.0;
    bool parsedBlockRotationEnabled = false;
    std::uint16_t parsedBlockConnectionType = 0;
    double parsedScaleFactor = 1.0;
    bool parsedPropertyChanged = false;
    bool parsedIsAnnotative = false;
    double parsedBreakSize = 0.0;
    std::uint16_t parsedAttachmentDirection = 0;
    std::uint16_t parsedTopAttachment = 0;
    std::uint16_t parsedBottomAttachment = 0;
    bool parsedTextExtended = false;

    // Per spec page 217: R2010 adds a leading style version (BS 179, expected
    // value 2).  Earlier files don't write it.  The IsNewFormat predicate the
    // spec mentions also flips on with an ACAD_MLEADERVER appid extension —
    // that's read via EED, which is already consumed by the entity preamble.
    if (version >= DRW::AC1024
        && !readShort(parsedStyleVersion))
        return fail();
    if (!readShort(parsedContentType)
        || !readShort(parsedDrawMLeaderOrder)
        || !readShort(parsedDrawLeaderOrder)
        || !readLong(parsedMaxLeaderPoints)
        || !readFiniteDouble(parsedFirstSegmentAngle)
        || !readFiniteDouble(parsedSecondSegmentAngle)
        || !readShort(parsedLeaderType)
        || !readColor(parsedLeaderColor, parsedLeaderColorRgb,
                      parsedLeaderColorName, parsedLeaderColorBookName,
                      parsedLeaderColorDwgMethod,
                      parsedLeaderColorDwgFlags,
                      parsedLeaderColorDwgIndex))
        return fail();
    // leaderLineTypeHandle 340 — handle stream
    if (!readLong(parsedLeaderLineWeight)
        || !readFlag(parsedLandingEnabled)
        || !readFiniteDouble(parsedLandingGap)
        || !readFlag(parsedAutoIncludeLanding)
        || !readFiniteDouble(parsedLandingDistance)
        || !readText(parsedDescription))
        return fail();
    // arrowHeadBlockHandle 341 — handle stream
    if (!readFiniteDouble(parsedArrowHeadSize)
        || !readText(parsedTextDefault))
        return fail();
    // textStyleHandle 342 — handle stream
    if (!readShort(parsedLeftAttachment)
        || !readShort(parsedRightAttachment))
        return fail();
    // textAngleType(175) + alwaysAlignTextLeft(297) are gated on the object's
    // own class_version >= 2, NOT the file version. libreDWG (dwg2.spec
    // MLEADERSTYLE): R2010+ reads class_version (179) from the stream, while
    // R2007 (AC1021) does NOT write it but forces class_version = 2 — so these
    // fields ARE present on R2007. styleVersion defaults to 2 (drw_objects.h),
    // so styleVersion>=2 is true for both AC1021 and AC1024+. The old
    // `version>=AC1024` gate dropped them on AC1021 → whole-record desync for
    // ODA/AutoCAD. (write-review #21)
    if (parsedStyleVersion >= 2) {
        if (!readShort(parsedTextAngleType))
            return fail();
    }
    if (!readShort(parsedTextAlignmentType)
        || !readColor(parsedTextColor, parsedTextColorRgb,
                      parsedTextColorName, parsedTextColorBookName,
                      parsedTextColorDwgMethod,
                      parsedTextColorDwgFlags,
                      parsedTextColorDwgIndex)
        || !readFiniteDouble(parsedTextHeight)
        || !readFlag(parsedTextFrameEnabled))
        return fail();
    if (parsedStyleVersion >= 2) {
        if (!readFlag(parsedAlwaysAlignTextLeft))
            return fail();
    }
    if (!readFiniteDouble(parsedAlignSpace)
        || !readColor(parsedBlockColor, parsedBlockColorRgb,
                      parsedBlockColorName, parsedBlockColorBookName,
                      parsedBlockColorDwgMethod,
                      parsedBlockColorDwgFlags,
                      parsedBlockColorDwgIndex)
        || !readCoord(parsedBlockScale)
        || !readFlag(parsedBlockScaleEnabled)
        || !readFiniteDouble(parsedBlockRotation)
        || !readFlag(parsedBlockRotationEnabled)
        || !readShort(parsedBlockConnectionType)
        || !readFiniteDouble(parsedScaleFactor)
        || !readFlag(parsedPropertyChanged)
        || !readFlag(parsedIsAnnotative)
        || !readFiniteDouble(parsedBreakSize))
        return fail();
    // blockHandle 343 — handle stream
    if (version >= DRW::AC1024) {
        if (!readShort(parsedAttachmentDirection)
            || !readShort(parsedTopAttachment)
            || !readShort(parsedBottomAttachment))
            return fail();
    }
    if (version >= DRW::AC1027) {
        if (!readFlag(parsedTextExtended))
            return fail();
    }

    const std::uint64_t bodyBitOffset =
        bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
    if (!bodyBuf->isGood() || !bodySBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd))
        return fail();

    // Common handle stream: parentHandle + reactors + xdic must be read
    // unconditionally — seekObjectHandleStream is a no-op pre-R2007+ but
    // the inline handle prefix still needs consuming.
    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!parsed.getDwgHandleEndBit(version, *hBuf, handleEndBit))
        return fail();
    seekObjectHandleStream(version, hBuf, parsed.objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    dwgHandle parsedLeaderLineTypeHandle;
    dwgHandle parsedArrowHeadBlockHandle;
    dwgHandle parsedTextStyleHandle;
    dwgHandle parsedBlockHandle;
    if (!hBuf->isGood()
        || !parsed.readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();
    const auto readHardPointerField = [&parsed, version, hBuf]
        (const char *name, dwgHandle& field) {
        const std::uint64_t startBit = currentObjectDwgBit(hBuf);
        const bool read = parsed.readDwgObjectHandleWithinFrame(
            version, *hBuf, false, field);
        const bool roleValid = read
            && (field.ref == 0
                ? field.code == 0 || field.code == DRW::DwgHardPointer
                : field.code == DRW::DwgHardPointer);
        parsed.m_dwgHandleFieldSpans.push_back(makeObjectSubrecordRange(
            name, startBit, currentObjectDwgBit(hBuf), version, 1u,
            roleValid));
        return roleValid;
    };
    if (!readHardPointerField("mleader-style-handle-line-type",
                              parsedLeaderLineTypeHandle)
        || !readHardPointerField("mleader-style-handle-arrow-head",
                                 parsedArrowHeadBlockHandle)
        || !readHardPointerField("mleader-style-handle-text-style",
                                 parsedTextStyleHandle)
        || !readHardPointerField("mleader-style-handle-block",
                                 parsedBlockHandle))
        return fail();

    if (!hBuf->isGood())
        return fail();

    parsed.styleVersion = parsedStyleVersion;
    parsed.contentType = parsedContentType;
    parsed.drawMLeaderOrder = parsedDrawMLeaderOrder;
    parsed.drawLeaderOrder = parsedDrawLeaderOrder;
    parsed.maxLeaderPoints = parsedMaxLeaderPoints;
    parsed.firstSegmentAngle = parsedFirstSegmentAngle;
    parsed.secondSegmentAngle = parsedSecondSegmentAngle;
    parsed.leaderType = parsedLeaderType;
    parsed.leaderColor = parsedLeaderColor;
    parsed.leaderColorRgb = parsedLeaderColorRgb;
    parsed.leaderColorName = std::move(parsedLeaderColorName);
    parsed.leaderColorBookName = std::move(parsedLeaderColorBookName);
    parsed.leaderColorDwgMethod = parsedLeaderColorDwgMethod;
    parsed.leaderColorDwgFlags = parsedLeaderColorDwgFlags;
    parsed.leaderColorDwgIndex = parsedLeaderColorDwgIndex;
    parsed.leaderColorDwgMetadataPresent = version >= DRW::AC1018;
    parsed.leaderLineWeight = parsedLeaderLineWeight;
    parsed.landingEnabled = parsedLandingEnabled;
    parsed.landingGap = parsedLandingGap;
    parsed.autoIncludeLanding = parsedAutoIncludeLanding;
    parsed.landingDistance = parsedLandingDistance;
    parsed.description = std::move(parsedDescription);
    parsed.arrowHeadSize = parsedArrowHeadSize;
    parsed.textDefault = std::move(parsedTextDefault);
    parsed.leftAttachment = parsedLeftAttachment;
    parsed.rightAttachment = parsedRightAttachment;
    parsed.textAngleType = parsedTextAngleType;
    parsed.textAlignmentType = parsedTextAlignmentType;
    parsed.textColor = parsedTextColor;
    parsed.textColorRgb = parsedTextColorRgb;
    parsed.textColorName = std::move(parsedTextColorName);
    parsed.textColorBookName = std::move(parsedTextColorBookName);
    parsed.textColorDwgMethod = parsedTextColorDwgMethod;
    parsed.textColorDwgFlags = parsedTextColorDwgFlags;
    parsed.textColorDwgIndex = parsedTextColorDwgIndex;
    parsed.textColorDwgMetadataPresent = version >= DRW::AC1018;
    parsed.textHeight = parsedTextHeight;
    parsed.textFrameEnabled = parsedTextFrameEnabled;
    parsed.alwaysAlignTextLeft = parsedAlwaysAlignTextLeft;
    parsed.alignSpace = parsedAlignSpace;
    parsed.blockColor = parsedBlockColor;
    parsed.blockColorRgb = parsedBlockColorRgb;
    parsed.blockColorName = std::move(parsedBlockColorName);
    parsed.blockColorBookName = std::move(parsedBlockColorBookName);
    parsed.blockColorDwgMethod = parsedBlockColorDwgMethod;
    parsed.blockColorDwgFlags = parsedBlockColorDwgFlags;
    parsed.blockColorDwgIndex = parsedBlockColorDwgIndex;
    parsed.blockColorDwgMetadataPresent = version >= DRW::AC1018;
    parsed.blockScale = parsedBlockScale;
    parsed.blockScaleEnabled = parsedBlockScaleEnabled;
    parsed.blockRotation = parsedBlockRotation;
    parsed.blockRotationEnabled = parsedBlockRotationEnabled;
    parsed.blockConnectionType = parsedBlockConnectionType;
    parsed.scaleFactor = parsedScaleFactor;
    parsed.propertyChanged = parsedPropertyChanged;
    parsed.isAnnotative = parsedIsAnnotative;
    parsed.breakSize = parsedBreakSize;
    parsed.attachmentDirection = parsedAttachmentDirection;
    parsed.topAttachment = parsedTopAttachment;
    parsed.bottomAttachment = parsedBottomAttachment;
    parsed.textExtended = parsedTextExtended;
    parsed.parentHandle = parsedParentHandle;
    parsed.reactorHandles = std::move(parsedReactors);
    parsed.xDictHandle = parsedXDictHandle;
    parsed.leaderLineTypeHandle = parsedLeaderLineTypeHandle;
    parsed.arrowHeadBlockHandle = parsedArrowHeadBlockHandle;
    parsed.textStyleHandle = parsedTextStyleHandle;
    parsed.blockHandle = parsedBlockHandle;

    *this = std::move(parsed);

    DRW_DBG("mleader style version: "); DRW_DBG(styleVersion);
    DRW_DBG(" contentType: "); DRW_DBG(contentType);
    DRW_DBG(" name: "); DRW_DBG(name); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_Index::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 40) {
        if (m_dxfTimestampSeen)
            return false;
        const double value = reader->getDouble();
        std::uint32_t days = 0;
        std::uint32_t milliseconds = 0;
        if (!decodeDxfTimeBll(value, days, milliseconds))
            return false;
        timestamp1 = days;
        timestamp2 = milliseconds;
        m_dxfTimestampSeen = true;
        return true;
    }
    return DRW_TableEntry::parseCode(code, reader);
}

bool DRW_Index::parseDwg(DRW::Version version, dwgBuffer *buf,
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

    std::int32_t parsedDays = 0;
    std::int32_t parsedMilliseconds = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedDays)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                  parsedMilliseconds)
        || !bodyBuf->isGood()
        || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd)
        || parsedDays < 0 || parsedMilliseconds < 0)
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    timestamp1 = static_cast<std::uint32_t>(parsedDays);
    timestamp2 = static_cast<std::uint32_t>(parsedMilliseconds);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return buf->isGood() && bodyStringBuf->isGood() && handleBuf->isGood()
        ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_IDBuffer::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 100: {
        const std::string_view subclass = reader->getStringView();
        if (subclass == "AcDbIdBuffer")
            m_dxfBodySeen = true;
        return true;
    }
    case 70:
        if (!m_dxfBodySeen)
            return DRW_TableEntry::parseCode(code, reader);
        classVersion = reader->getInt32();
        return true;
    case 330:
        if (!m_dxfBodySeen)
            return DRW_TableEntry::parseCode(code, reader);
        if (objIds.size() >= kMaxObjectIds)
            return false;
        objIds.push_back(reader->getHandleString());
        return objIds.back() != 0;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

// IDBUFFER (AcDbIdBuffer) — ODA §20.4.79.
bool DRW_IDBuffer::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    bool typedComplete = false;
    if (parseDwgWithDisposition(version, buf, bs, typedComplete) && typedComplete)
        return true;
    if (buf != nullptr)
        buf->invalidate();
    reset();
    return false;
}

bool DRW_IDBuffer::parseDwgWithDisposition(DRW::Version version, dwgBuffer *buf,
                                           std::uint32_t bs, bool &typedComplete){
    typedComplete = false;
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
    if (version > DRW::AC1018) sBuf = &sBuff;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing IDBUFFER ***************\n");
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

    std::uint8_t parsedClassVersion = 0;
    std::int32_t parsedIdCount = 0;
    if (!readRawCharWithinBody(bodyBuf, version, bodyEnd, parsedClassVersion)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedIdCount)
        || !bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd)
        || parsedIdCount < 0
        || parsedIdCount > static_cast<std::int32_t>(kMaxObjectIds)) {
        DRW_DBG("IDBUFFER numIds too large: ");
        DRW_DBG(parsedIdCount); DRW_DBG("\n");
        return fail();
    }
    const auto numIds = static_cast<std::uint32_t>(parsedIdCount);
    if (!objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd))
        return fail();

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *hBuf, handleEndBit))
        return fail();
    seekObjectHandleStream(version, hBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!buf->isGood()
        || !this->readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    // Every object handle has at least one header byte. Reject an admitted
    // count that cannot fit the physical stream before reserving the vector.
    if (static_cast<std::uint64_t>(numIds)
            > minimumHandleCountBudgetWithin(hBuf, handleEndBit))
        return fail();

    std::vector<std::uint32_t> parsedIds;
    if (!DRW::reserve(parsedIds, static_cast<int>(numIds)))
        return fail();
    bool qualified = true;
    dwgBuffer idBuffer = hBuf->forkIndependent();
    for (std::uint32_t i = 0; i < numIds; ++i) {
        dwgHandle h;
        if (!readDwgObjectHandleWithinFrame(version, idBuffer, false, h))
            return fail();
        const bool canonicalNull = h.rawCode == DRW::DwgNullReference
            && h.size == 0u && h.ref64 == 0u;
        if ((h.rawCode != DRW::DwgSoftPointer && !canonicalNull)
            || h.ref64 > std::numeric_limits<std::uint32_t>::max()) {
            qualified = false;
        } else {
            parsedIds.push_back(h.ref);
        }
    }

    if (!buf->isGood() || !bodyStringBuf->isGood() || !idBuffer.isGood())
        return fail();
    if (!qualified)
        return true; // structurally bounded, but only raw publication is safe
    *hBuf = idBuffer;
    classVersion = parsedClassVersion;
    objIds = std::move(parsedIds);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    typedComplete = true;

    DRW_DBG("IDBUFFER count: "); DRW_DBG(static_cast<int>(objIds.size()));
    DRW_DBG("\n");
    return buf->isGood() && bodyStringBuf->isGood() && hBuf->isGood()
        ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_LayerIndex::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 40: {
        if (m_dxfTimestampSeen)
            return false;
        std::uint32_t days = 0;
        std::uint32_t milliseconds = 0;
        if (!decodeDxfTimeBll(reader->getDouble(), days, milliseconds))
            return false;
        timestamp1 = days;
        timestamp2 = milliseconds;
        m_dxfTimestampSeen = true;
        return true;
    }
    case 90: {
        const int count = reader->getInt32();
        if (count < 0)
            return false;
        // Autodesk writes the IDBUFFER count after the name and handle.
        if (m_dxfPendingEntry && m_dxfPendingIndex == -1
            && m_dxfPendingName.empty() && !entries.empty()
            && entries.back().indexLong == -1) {
            entries.back().indexLong = count;
            m_dxfPendingEntry = false;
            return true;
        }
        if (m_dxfPendingEntry)
            return false;
        // Also accept the historical count/name/handle ordering.
        m_dxfPendingEntry = true;
        m_dxfPendingIndex = count;
        m_dxfPendingName.clear();
        return true;
    }
    case 8:
        if (!m_dxfPendingEntry) {
            m_dxfPendingEntry = true;
            m_dxfPendingIndex = -1;
        } else if (!m_dxfPendingName.empty()
                   || (m_dxfPendingIndex == -1 && !entries.empty()
                       && entries.back().indexLong == -1)) {
            return false;
        }
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedPendingNameBytes, m_dxfPendingName,
                reader->getUtf8String()))
            return false;
        return !m_dxfPendingName.empty();
    case 360: {
        if (!m_dxfPendingEntry || m_dxfPendingName.empty())
            return false;
        const std::uint32_t entryHandle = reader->getHandleString();
        if (entryHandle == 0)
            return false;
        if (entries.size() >= kMaxEntries)
            return false;
        if (m_dxfRetainedPendingNameBytes
            > (std::numeric_limits<std::size_t>::max)()
                - m_dxfRetainedEntryNameBytes) {
            const auto budget = reader->retainedByteBudget();
            if (budget != nullptr)
                budget->reject();
            return false;
        }
        if (entries.size() == entries.capacity()
            && !DRW::reserve(entries, static_cast<int>(entries.size() + 1u)))
            return false;
        DRW_LayerIndexEntry entry;
        entry.indexLong = m_dxfPendingIndex;
        entry.name = std::move(m_dxfPendingName);
        entry.entryHandle = entryHandle;
        entries.push_back(std::move(entry));
        m_dxfRetainedEntryNameBytes += m_dxfRetainedPendingNameBytes;
        m_dxfRetainedPendingNameBytes = 0u;
        m_dxfPendingEntry = m_dxfPendingIndex == -1;
        m_dxfPendingName.clear();
        return true;
    }
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

bool DRW_LayerIndex::finalizeDxf() {
    return !m_dxfPendingEntry;
}

bool DRW_SpatialIndex::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 40) {
        if (m_dxfTimestampSeen)
            return true;
        std::uint32_t days = 0;
        std::uint32_t milliseconds = 0;
        if (!decodeDxfTimeBll(reader->getDouble(), days, milliseconds))
            return false;
        timestamp1 = days;
        timestamp2 = milliseconds;
        m_dxfTimestampSeen = true;
        return true;
    }
    return DRW_TableEntry::parseCode(code, reader);
}

// LAYER_INDEX (AcDbLayerIndex) — ODA §20.4.83.
bool DRW_LayerIndex::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    bool typedComplete = false;
    if (parseDwgWithDisposition(version, buf, bs, typedComplete) && typedComplete)
        return true;
    if (buf != nullptr)
        buf->invalidate();
    reset();
    return false;
}

bool DRW_LayerIndex::parseDwgWithDisposition(DRW::Version version, dwgBuffer *buf,
                                              std::uint32_t bs, bool &typedComplete) {
    typedComplete = false;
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
    if (version > DRW::AC1018) sBuf = &sBuff;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing LAYER_INDEX ***********\n");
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
    std::int32_t parsedTimestamp1 = 0;
    std::int32_t parsedTimestamp2 = 0;
    std::int32_t parsedEntryCount = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedTimestamp1)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedTimestamp2)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedEntryCount)
        || !bodyStringBuf->isGood() || parsedEntryCount < 0
        || static_cast<std::uint32_t>(parsedEntryCount) > kMaxEntries
        || static_cast<std::uint64_t>(parsedEntryCount)
               > minimumObjectRecordBudget(bodyBuf, bodyEnd)) {
        DRW_DBG("LAYER_INDEX numEntries too large: ");
        DRW_DBG(parsedEntryCount); DRW_DBG("\n");
        return fail();
    }
    const auto numEntries = static_cast<std::uint32_t>(parsedEntryCount);

    std::vector<DRW_LayerIndexEntry> parsedEntries;
    if (!DRW::reserve(parsedEntries, static_cast<int>(numEntries)))
        return fail();
    for (std::uint32_t i = 0; i < numEntries; ++i) {
        DRW_LayerIndexEntry e;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, e.indexLong))
            return fail();
        if (!readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                          bodyEnd, stringEnd, e.name))
            return fail();
        if (!bodyBuf->isGood() || !bodyStringBuf->isGood())
            return fail();
        parsedEntries.push_back(std::move(e));
    }
    if (!bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *hBuf, handleEndBit))
        return fail();
    seekObjectHandleStream(version, hBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!buf->isGood()
        || !this->readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    if (static_cast<std::uint64_t>(numEntries)
            > minimumHandleCountBudgetWithin(hBuf, handleEndBit))
        return fail();
    // A wide reference is representable in DWG but not in the public 32-bit
    // projection. Continue scanning every reference before selecting raw-only:
    // malformed or truncated later tokens must remain failures.
    bool qualified = true;
    dwgBuffer handleProbe = hBuf->forkIndependent();
    for (auto& e : parsedEntries) {
        dwgHandle value;
        if (!readBoundedObjectHandle(handleProbe, 0, false, value, handleEndBit))
            return fail();
        const bool canonicalNull = value.rawCode == DRW::DwgNullReference
            && value.size == 0u && value.ref64 == 0u;
        if ((value.rawCode != DRW::DwgHardPointer && !canonicalNull)
            || value.ref64 > std::numeric_limits<std::uint32_t>::max())
            qualified = false;
        else
            e.entryHandle = value.ref;
    }
    if (!buf->isGood() || !bodyStringBuf->isGood() || !handleProbe.isGood())
        return fail();
    if (!qualified)
        return true; // bounded references; retain raw, never a partial typed list
    *hBuf = handleProbe;

    timestamp1 = static_cast<std::uint32_t>(parsedTimestamp1);
    timestamp2 = static_cast<std::uint32_t>(parsedTimestamp2);
    entries = std::move(parsedEntries);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    typedComplete = true;

    DRW_DBG("LAYER_INDEX entries: "); DRW_DBG(static_cast<int>(entries.size()));
    DRW_DBG("\n");
    return buf->isGood() && sBuf->isGood() && hBuf->isGood()
        ? true : fail();
    } catch (...) {
        return fail();
    }
}

// SPATIAL_INDEX (AcDbSpatialIndex) — ODA §20.4.95.  Body beyond timestamps
// is unspecified ("rest of bits to handles"). Preserve that bounded region
// and use the object-size delimiter for the common handle stream. A zero
// object size remains an inline synthetic/legacy carrier.
bool DRW_SpatialIndex::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    if (version > DRW::AC1018) sBuf = &sBuff;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing SPATIAL_INDEX *********\n");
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

    std::int32_t parsedTimestamp1 = 0;
    std::int32_t parsedTimestamp2 = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedTimestamp1)
        || !readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedTimestamp2)
        || !bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    const std::uint64_t tailStart = currentObjectDwgBit(bodyBuf);
    std::vector<std::uint8_t> parsedRawData;
    const bool hasBoundedBody = objSize != 0;
    if (hasBoundedBody
        && !captureRawBits(bodyBuf, tailStart, bodyEnd, parsedRawData))
        return fail();

    dwgBuffer hBuff = buf->forkIndependent();
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuff.isGood()
        || !this->readDwgObjectCommonHandles(version, &hBuff, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    timestamp1 = static_cast<std::uint32_t>(parsedTimestamp1);
    timestamp2 = static_cast<std::uint32_t>(parsedTimestamp2);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    if (hasBoundedBody) {
        m_rawData = std::move(parsedRawData);
        m_rawDataBitSize = static_cast<std::uint32_t>(bodyEnd - tailStart);
        m_rawDataValid = true;
        m_rawDataVersion = version;
    }
    DRW_DBG("SPATIAL_INDEX timestamps: "); DRW_DBG(timestamp1);
    DRW_DBG(" / "); DRW_DBG(timestamp2); DRW_DBG("\n");
    return buf->isGood() && bodyStringBuf->isGood() && hBuff.isGood()
        ? true : fail();
    } catch (...) {
        return fail();
    }
}

// SCALE (AcDbScale) encoder — ODA §20.4.92.  Body fields only; no handle
// stream (parser intentionally leaves the post-body handles to the caller).
bool DRW_Scale::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           dwgBufferW *strBuf) const {
    if (buf == nullptr || !std::isfinite(paperUnits)
        || !std::isfinite(drawingUnits) || paperUnits <= 0.0
        || drawingUnits <= 0.0)
        return false;
    const bool separateStrings = strBuf != nullptr && strBuf != buf
        && version > DRW::AC1018;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    try {
        stagedBody = *buf;
        if (separateStrings)
            stagedStrings = *strBuf;
        dwgBufferW *sb = separateStrings ? &stagedStrings : &stagedBody;
        stagedBody.putBitShort(flag);
        sb->putVariableText(version, name);
        stagedBody.putBitDouble(paperUnits);
        stagedBody.putBitDouble(drawingUnits);
        stagedBody.putBit(isUnitScale ? 1 : 0);
        if (!stagedBody.isGood() || !sb->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateStrings)
            strBuf->swap(stagedStrings);
        return true;
    } catch (...) {
        return false;
    }
}

// GROUP encoder — ODA §20.4.72. Body: one text value
// TV + isUnnamed BS + selectable BS + handleCount BL.  Handle stream:
// common prefix + entity handles. The source-backed TV is the description
// (DXF 300); named identity belongs to the owning ACAD_GROUP dictionary.
bool DRW_Group::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           dwgBufferW *strBuf,
                           dwgBufferW *handleBuf) const {
    if (buf == nullptr || m_entityHandles.size() > kMaxEntityHandles
        || m_description.find('\0') != UTF8STRING::npos
        || !DRW_TextCodec::isUtf8ScalarText(m_description)
        || std::find(m_entityHandles.cbegin(), m_entityHandles.cend(),
                     DRW::NoHandle) != m_entityHandles.cend()
        || !dwgSafety::validReactorCount(numReactors)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1)
        return false;
    const bool separateStrings = strBuf != nullptr && strBuf != buf
        && version > DRW::AC1018;
    // Keep the AC1015/AC1018 handle stream detached from the data body; only
    // the string stream remains inline for those versions.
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

        sb->putVariableText(version, m_description);
        stagedBody.putBitShort(m_isUnnamed ? 1 : 0);
        stagedBody.putBitShort(m_selectable ? 1 : 0);
        stagedBody.putBitLong(static_cast<std::int32_t>(m_entityHandles.size()));

        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), numReactors,
            xDictFlag, &reactorHandles, xDictHandle);
        for (std::uint32_t h : m_entityHandles) {
            hb->putHandle(makeRefW(
                h, DRW::DwgHardPointer));     // GROUP members
        }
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

// LAYOUT (AcDbLayout) encoder — ODA §20.4.84.  Inverts parseDwg above.
// Body lays out the PLOTSETTINGS prefix inline, then layout-specific
// fields, then the common handle prefix and type-specific handle tail.
// Handle ordering must match the parser: common prefix
// (parentHandle + reactors + xdic) comes FIRST, then the type-specific
// plotView/visualStyle/paperSpaceBlockRecord/lastActiveViewport/baseUcs/
// namedUcs handles, then per-viewport handles (R2004+).
