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





DRW_MTextLegacyColumnXDataStatus DRW_MText::getLegacyColumnXData(
    DRW_MTextLegacyColumnXData& data) const {
    data = DRW_MTextLegacyColumnXData{};
    DRW_MTextLegacyColumnXData parsed;
    bool recognized = false;
    bool malformed = false;

    struct Bracket {
        bool present = false;
        std::size_t begin = 0;
        std::size_t end = 0;
    };
    const auto stringIs = [](const DRW_Variant* value, int code,
                             std::string_view text) {
        return value != nullptr && value->code() == code
            && value->type() == DRW_Variant::STRING
            && value->content.s != nullptr
            && std::string_view(*value->content.s) == text;
    };
    const auto integerIs = [](const DRW_Variant* value, int& result) {
        if (value == nullptr || value->code() != 1070
            || value->type() != DRW_Variant::INTEGER)
            return false;
        result = value->i_val();
        return result >= std::numeric_limits<std::int16_t>::min()
            && result <= std::numeric_limits<std::int16_t>::max();
    };
    const auto doubleIs = [](const DRW_Variant* value, double& result) {
        if (value == nullptr || value->code() != 1040
            || value->type() != DRW_Variant::DOUBLE)
            return false;
        result = value->d_val();
        return std::isfinite(result);
    };
    const auto findBracket = [this, &stringIs](
            std::size_t appBegin, std::size_t appEnd,
            std::string_view beginName, std::string_view endName,
            Bracket& bracket) {
        std::size_t beginCount = 0;
        std::size_t endCount = 0;
        for (std::size_t index = appBegin; index < appEnd; ++index) {
            const DRW_Variant* value = extData[index].get();
            if (stringIs(value, 1000, beginName)) {
                ++beginCount;
                bracket.begin = index;
            }
            if (stringIs(value, 1000, endName)) {
                ++endCount;
                bracket.end = index;
            }
        }
        if (beginCount == 0 && endCount == 0)
            return true;
        if (beginCount != 1 || endCount != 1
            || bracket.begin >= bracket.end)
            return false;
        bracket.present = true;
        return true;
    };
    const auto parseHexHandle = [](const char* text, std::uint32_t& handle) {
        if (text == nullptr || *text == '\0')
            return false;
        std::uint32_t value = 0;
        for (const unsigned char character : std::string_view(text)) {
            unsigned int digit = 0;
            if (character >= '0' && character <= '9')
                digit = character - '0';
            else if (character >= 'A' && character <= 'F')
                digit = character - 'A' + 10u;
            else if (character >= 'a' && character <= 'f')
                digit = character - 'a' + 10u;
            else
                return false;
            if (value > (std::numeric_limits<std::uint32_t>::max() - digit)
                            / 16u)
                return false;
            value = value * 16u + digit;
        }
        handle = value;
        return true;
    };

    const auto parseColumnInfo = [this, &parsed, &integerIs, &doubleIs](
            const Bracket& bracket) {
        if (parsed.columnInfoPresent)
            return false;
        bool typeSeen = false;
        bool autoHeightSeen = false;
        bool countSeen = false;
        bool flowReversedSeen = false;
        bool widthSeen = false;
        bool gutterSeen = false;
        std::size_t index = bracket.begin + 1u;
        while (index < bracket.end) {
            int key = 0;
            if (!integerIs(extData[index].get(), key)
                || index + 1u >= bracket.end)
                return false;
            ++index;
            int integer = 0;
            double real = 0.0;
            switch (key) {
            case 75:
                if (typeSeen || !integerIs(extData[index].get(), integer)
                    || integer < 0 || integer > 2)
                    return false;
                parsed.columnType = static_cast<std::uint16_t>(integer);
                typeSeen = true;
                ++index;
                break;
            case 79:
                if (autoHeightSeen
                    || !integerIs(extData[index].get(), integer)
                    || (integer != 0 && integer != 1))
                    return false;
                parsed.autoHeight = integer != 0;
                autoHeightSeen = true;
                ++index;
                break;
            case 76:
                if (countSeen || !integerIs(extData[index].get(), integer)
                    || integer < 0 || integer > 4096)
                    return false;
                parsed.declaredColumnCount = integer;
                countSeen = true;
                ++index;
                break;
            case 78:
                if (flowReversedSeen
                    || !integerIs(extData[index].get(), integer)
                    || (integer != 0 && integer != 1))
                    return false;
                parsed.flowReversed = integer != 0;
                flowReversedSeen = true;
                ++index;
                break;
            case 48:
                if (widthSeen || !doubleIs(extData[index].get(), real))
                    return false;
                parsed.columnWidth = real;
                widthSeen = true;
                ++index;
                break;
            case 49:
                if (gutterSeen || !doubleIs(extData[index].get(), real))
                    return false;
                parsed.columnGutter = real;
                gutterSeen = true;
                ++index;
                break;
            case 50: {
                if (parsed.heightListPresent
                    || !integerIs(extData[index].get(), integer)
                    || integer < 0 || integer > 4096
                    || static_cast<std::size_t>(integer)
                        > bracket.end - index - 1u)
                    return false;
                parsed.heightListPresent = true;
                parsed.declaredHeightCount = integer;
                ++index;
                for (int heightIndex = 0; heightIndex < integer;
                     ++heightIndex, ++index) {
                    if (!doubleIs(extData[index].get(), real))
                        return false;
                    parsed.columnHeights.push_back(real);
                }
                break;
            }
            default:
                // Unknown keyed values remain in extData in their original
                // order. This view skips one typed value without interpreting
                // or normalizing its payload.
                ++index;
                break;
            }
        }
        if (!typeSeen || !autoHeightSeen || !countSeen
            || !flowReversedSeen || !widthSeen || !gutterSeen)
            return false;
        if ((parsed.columnType == 0
                && (parsed.autoHeight || parsed.heightListPresent))
            || (parsed.columnType == 1
                && (parsed.declaredColumnCount == 0 || parsed.autoHeight
                    || parsed.heightListPresent))
            || (parsed.columnType == 2 && parsed.autoHeight
                && parsed.heightListPresent)
            || (parsed.columnType == 2 && !parsed.autoHeight
                && (!parsed.heightListPresent
                    || parsed.declaredHeightCount == 0)))
            return false;
        parsed.columnInfoPresent = true;
        return true;
    };
    const auto parseLinks = [this, &parsed, &integerIs, &parseHexHandle](
            const Bracket& bracket) {
        if (parsed.linkedColumnsPresent
            || bracket.begin + 2u >= bracket.end)
            return false;
        int key = 0;
        int count = 0;
        if (!integerIs(extData[bracket.begin + 1u].get(), key)
            || key != 47
            || !integerIs(extData[bracket.begin + 2u].get(), count)
            || count < 0 || count > 4096)
            return false;
        for (std::size_t index = bracket.begin + 3u;
             index < bracket.end; ++index) {
            if (parsed.linkedColumnHandles.size() >= 4096u)
                return false;
            const DRW_Variant* value = extData[index].get();
            if (value == nullptr || value->code() != 1005
                || value->type() != DRW_Variant::STRING
                || value->content.s == nullptr)
                return false;
            std::uint32_t handle = 0;
            if (!parseHexHandle(value->content.s->c_str(), handle))
                return false;
            parsed.linkedColumnHandles.push_back(handle);
        }
        parsed.declaredLinkedColumnCount = count;
        parsed.linkedColumnsPresent = true;
        return true;
    };
    const auto parseDefinedHeight = [this, &parsed, &integerIs, &doubleIs](
            const Bracket& bracket) {
        if (parsed.definedHeightPresent
            || bracket.begin + 3u != bracket.end)
            return false;
        int key = 0;
        double height = 0.0;
        if (!integerIs(extData[bracket.begin + 1u].get(), key)
            || key != 46
            || !doubleIs(extData[bracket.begin + 2u].get(), height))
            return false;
        parsed.definedHeight = height;
        parsed.definedHeightPresent = true;
        return true;
    };

    for (std::size_t index = 0; index < extData.size();) {
        const DRW_Variant* appId = extData[index].get();
        if (appId == nullptr || appId->code() != 1001) {
            ++index;
            continue;
        }
        if (appId->type() != DRW_Variant::STRING
            || appId->content.s == nullptr)
            return DRW_MTextLegacyColumnXDataStatus::Malformed;
        std::size_t appEnd = index + 1u;
        while (appEnd < extData.size()
               && (extData[appEnd] == nullptr
                   || extData[appEnd]->code() != 1001))
            ++appEnd;
        if (std::string_view(*appId->content.s) == "ACAD") {
            Bracket columnInfo;
            Bracket linkedColumns;
            Bracket definedHeight;
            const std::size_t valuesBegin = index + 1u;
            if (!findBracket(valuesBegin, appEnd,
                    "ACAD_MTEXT_COLUMN_INFO_BEGIN",
                    "ACAD_MTEXT_COLUMN_INFO_END", columnInfo)
                || !findBracket(valuesBegin, appEnd,
                    "ACAD_MTEXT_COLUMNS_BEGIN",
                    "ACAD_MTEXT_COLUMNS_END", linkedColumns)
                || !findBracket(valuesBegin, appEnd,
                    "ACAD_MTEXT_DEFINED_HEIGHT_BEGIN",
                    "ACAD_MTEXT_DEFINED_HEIGHT_END", definedHeight))
                return DRW_MTextLegacyColumnXDataStatus::Malformed;
            if (columnInfo.present || linkedColumns.present
                || definedHeight.present)
                recognized = true;
            if ((columnInfo.present && !parseColumnInfo(columnInfo))
                || (linkedColumns.present && !parseLinks(linkedColumns))
                || (definedHeight.present
                    && !parseDefinedHeight(definedHeight)))
                malformed = true;
        }
        index = appEnd;
    }

    if (malformed)
        return DRW_MTextLegacyColumnXDataStatus::Malformed;
    if (!recognized)
        return DRW_MTextLegacyColumnXDataStatus::NotPresent;
    data = std::move(parsed);
    return DRW_MTextLegacyColumnXDataStatus::Valid;
}

bool DRW_MText::finalizeDxfColumnObject() const noexcept {
    if (!m_r2018DxfColumnContextPresent)
        return true;

    const DxfOrientationScope& scope = m_dxfOrientationScope;
    if (!scope.attachmentSeen || scope.directionComponents != 7u
        || scope.insertionComponents != 7u
        || !scope.rectangleWidthSeen || !scope.rectangleHeightSeen
        || !scope.totalWidthSeen || !scope.totalHeightSeen
        || !scope.columnTypeSeen || !scope.columnCountSeen
        || !scope.columnWidthSeen || !scope.columnGutterSeen
        || !scope.autoHeightSeen || !scope.flowReversedSeen
        || m_r2018ColumnType == 0 || m_r2018ColumnType > 2
        || m_r2018ColumnCount < 0
        || m_r2018ColumnCount > kMaxMTextColumnHeights
        || textgen < 1 || textgen > 9
        || !std::isfinite(m_r2018RectWidth)
        || !std::isfinite(m_r2018RectHeight)
        || !std::isfinite(m_r2018ExtentsWidth)
        || !std::isfinite(m_r2018ExtentsHeight)
        || !std::isfinite(m_r2018ColumnWidth)
        || !std::isfinite(m_r2018ColumnGutter)
        || std::hypot(m_r2018XAxisDir.x, m_r2018XAxisDir.y,
                      m_r2018XAxisDir.z) == 0.0)
        return false;

    if (m_r2018ColumnType == 1)
        return m_r2018ColumnCount > 0 && !m_r2018ColumnAutoHeight
            && m_r2018ColumnHeights.empty();
    if (m_r2018ColumnAutoHeight)
        return m_r2018ColumnCount == 0 && m_r2018ColumnHeights.empty();
    return m_r2018ColumnCount > 0
        && m_r2018ColumnHeights.size()
            == static_cast<std::size_t>(m_r2018ColumnCount);
}

void DRW_MText::resetDwgState() {
    DRW_Text::resetDwgState();
    interlin = 1.0;
    linespacingStyle = 1;
    m_definedHeight = 0.0;
    m_definedHeightPresent = false;
    m_backgroundFlags = 0;
    m_backgroundScale = 0.0;
    m_backgroundColor = 0;
    m_backgroundColorTrue = -1;
    m_backgroundTrueColor = -1;
    m_backgroundColorName.clear();
    m_backgroundColorDwgMethod = 0xFFu;
    m_backgroundColorDwgFlags = 0u;
    m_backgroundColorDwgIndex = 0u;
    m_backgroundColorDwgMetadataPresent = false;
    m_dxfRetainedBackgroundColorNameBytes = 0;
    m_backgroundTransparency = 0;
    hasXAxisVec = false;
    m_dxfOrientationSeen = false;
    m_dxfOrientationSnapshotValid = false;
    m_dxfAngleSnapshot = 0.0;
    m_dxfDirectionSnapshot = {};
    m_dxfOrientationScope.reset();
    m_r2018IsNotAnnotative = false;
    m_r2018ReallyLocked = false;
    m_r2018Version = 0;
    m_r2018DefaultFlag = false;
    m_r2018AppIdHandle = 0;
    m_r2018Attachment = 0;
    m_r2018XAxisDir = {};
    m_r2018InsertionPoint = {};
    m_r2018RectWidth = 0.0;
    m_r2018RectHeight = 0.0;
    m_r2018ExtentsHeight = 0.0;
    m_r2018ExtentsWidth = 0.0;
    m_r2018ColumnType = 0;
    m_r2018ColumnCount = 0;
    m_r2018ColumnWidth = 0.0;
    m_r2018ColumnGutter = 0.0;
    m_r2018ColumnAutoHeight = false;
    m_r2018ColumnFlowReversed = false;
    m_r2018ColumnHeights.clear();
    m_r2018DxfColumnContextPresent = false;
    m_r2018AnnotativeData.clear();
    m_r2018AnnotativeUnknown = 0;
    m_r2018AnnotativeAppHandle = 0;
    textgen = 1;
    alignV = static_cast<VAlign>(TopLeft);
}

bool DRW_MText::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    // A reader may reuse an entity carrier while walking a compound stream.
    // R2018 context data is version-gated, so clear it before parsing an
    // older MTEXT or stale column/annotative state can leak into the result.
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
    DRW_DBG("\n***************************** parsing mtext *********************************************\n");

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t stringStartBit = bodyEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1018) {
        if (!buf->getR2007StringStreamBounds(objSize, stringStartBit,
                                             stringEndBit)
            || currentDwgBit(sBuf) > stringEndBit)
            return fail();
    }

    const bool hasStringStream = stringStartBit < stringEndBit;
    const auto readText = [&](UTF8STRING& value) {
        if (version > DRW::AC1018 && !hasStringStream) {
            value.clear();
            return true;
        }
        const std::uint64_t endBit = version > DRW::AC1018
            ? stringEndBit : bodyEndBit;
        return readBoundedVariableText(*sBuf, endBit, version, value);
    };

    DRW_Coord parsedBasePoint;
    DRW_Coord parsedExtrusion;
    DRW_Coord parsedXAxisDirection;
    double parsedWidthScale = 0.0;
    double parsedRectangleHeight = 0.0;
    double parsedHeight = 0.0;
    std::uint16_t parsedAttachment = 1;
    std::uint16_t parsedDrawingDirection = 0;
    double ignoredExtentsHeight = 0.0;
    double ignoredExtentsWidth = 0.0;
    UTF8STRING parsedText;
    std::uint16_t parsedLineSpacingStyle = 1;
    double parsedInterlin = 1.0;
    std::int32_t parsedBackgroundFlags = 0;
    double parsedBackgroundScale = 0.0;
    std::uint32_t parsedBackgroundColor = 0;
    std::int32_t parsedBackgroundColorRgb = -1;
    bool parsedBackgroundColorHasRgb = false;
    std::uint8_t parsedBackgroundColorMethod = 0xFFu;
    std::uint8_t parsedBackgroundColorFlags = 0u;
    std::uint16_t parsedBackgroundColorIndex = 0u;
    UTF8STRING parsedBackgroundColorName;
    UTF8STRING parsedBackgroundColorBookName;
    std::int32_t parsedBackgroundTransparency = 0;
    bool parsedIsNotAnnotative = false;
    std::uint16_t parsedR2018Version = 0;
    bool parsedDefaultFlag = false;
    std::int32_t parsedR2018Attachment = 0;
    DRW_Coord parsedR2018XAxisDirection;
    DRW_Coord parsedR2018InsertionPoint;
    double parsedR2018RectangleWidth = 0.0;
    double parsedR2018RectangleHeight = 0.0;
    double parsedR2018ExtentsHeight = 0.0;
    double parsedR2018ExtentsWidth = 0.0;
    std::uint16_t parsedColumnType = 0;
    std::int32_t parsedColumnCount = 0;
    double parsedColumnWidth = 0.0;
    double parsedColumnGutter = 0.0;
    bool parsedColumnAutoHeight = false;
    bool parsedColumnFlowReversed = false;
    std::vector<double> parsedColumnHeights;

    if (!readBoundedBitCoord(*buf, bodyEndBit, parsedBasePoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedExtrusion)
        || !readBoundedBitCoord(*buf, bodyEndBit, parsedXAxisDirection)
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedWidthScale)
        || (version > DRW::AC1018
            && !readBoundedBitDouble(*buf, bodyEndBit,
                                     parsedRectangleHeight))
        || !readBoundedBitDouble(*buf, bodyEndBit, parsedHeight)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedAttachment)
        || !readBoundedBitShort(*buf, bodyEndBit, parsedDrawingDirection)
        || !readBoundedBitDouble(*buf, bodyEndBit, ignoredExtentsHeight)
        || !readBoundedBitDouble(*buf, bodyEndBit, ignoredExtentsWidth)
        || !readText(parsedText))
        return fail();

    if (version > DRW::AC1014
        && (!readBoundedBitShort(*buf, bodyEndBit, parsedLineSpacingStyle)
            || !readBoundedBitDouble(*buf, bodyEndBit, parsedInterlin)))
        return fail();
    bool ignoredBit = false;
    if (version > DRW::AC1014 && !readBoundedBit(*buf, bodyEndBit,
                                                 ignoredBit))
        return fail();

    if (version > DRW::AC1015) {
        if (!readBoundedBitLong(*buf, bodyEndBit, parsedBackgroundFlags))
            return fail();
        const bool hasBackgroundDetails = (parsedBackgroundFlags & 0x01) != 0
            || (version >= DRW::AC1032
                && (parsedBackgroundFlags & 0x10) != 0);
        if (hasBackgroundDetails
            && (!readBoundedBitDouble(*buf, bodyEndBit,
                                      parsedBackgroundScale)
                || !readBoundedCmColor(*buf, sBuf, bodyEndBit, version,
                                       parsedBackgroundColor,
                                       &parsedBackgroundColorRgb,
                                       &parsedBackgroundColorHasRgb,
                                       &parsedBackgroundColorName,
                                       &parsedBackgroundColorBookName,
                                       stringEndBit,
                                       &parsedBackgroundColorMethod,
                                       &parsedBackgroundColorFlags,
                                       &parsedBackgroundColorIndex)
                || !readBoundedBitLong(*buf, bodyEndBit,
                                       parsedBackgroundTransparency)))
            return fail();
    }

    bool hasR2018AppId = false;
    if (version >= DRW::AC1032) {
        if (!readBoundedBit(*buf, bodyEndBit, parsedIsNotAnnotative))
            return fail();
        if (parsedIsNotAnnotative) {
            hasR2018AppId = true;
            if (!readBoundedBitShort(*buf, bodyEndBit, parsedR2018Version)
                || !readBoundedBit(*buf, bodyEndBit, parsedDefaultFlag)
                || !readBoundedBitLong(*buf, bodyEndBit,
                                       parsedR2018Attachment)
                || !readBoundedBitCoord(*buf, bodyEndBit,
                                        parsedR2018XAxisDirection)
                || !readBoundedBitCoord(*buf, bodyEndBit,
                                        parsedR2018InsertionPoint)
                || !readBoundedBitDouble(*buf, bodyEndBit,
                                         parsedR2018RectangleWidth)
                || !readBoundedBitDouble(*buf, bodyEndBit,
                                         parsedR2018RectangleHeight)
                // ODA 20.4.46 redundant fields are group 42 (width),
                // then group 43 (height). The earlier common fields are
                // height then width and are a separate pair.
                || !readBoundedBitDouble(*buf, bodyEndBit,
                                         parsedR2018ExtentsWidth)
                || !readBoundedBitDouble(*buf, bodyEndBit,
                                         parsedR2018ExtentsHeight)
                || !readBoundedBitShort(*buf, bodyEndBit, parsedColumnType)
                || parsedColumnType > 2)
                return fail();
            if (parsedColumnType != 0) {
                if (!readBoundedBitLong(*buf, bodyEndBit, parsedColumnCount)
                    || !isValidCount(parsedColumnCount,
                                     kMaxMTextColumnHeights)
                    || !readBoundedBitDouble(*buf, bodyEndBit,
                                             parsedColumnWidth)
                    || !readBoundedBitDouble(*buf, bodyEndBit,
                                             parsedColumnGutter)
                    || !readBoundedBit(*buf, bodyEndBit,
                                       parsedColumnAutoHeight)
                    || !readBoundedBit(*buf, bodyEndBit,
                                       parsedColumnFlowReversed))
                    return fail();
                if (!parsedColumnAutoHeight && parsedColumnType == 2
                    && parsedColumnCount > 0) {
                    if (!DRW::reserve(parsedColumnHeights,
                                      parsedColumnCount))
                        return fail();
                    for (std::int32_t i = 0; i < parsedColumnCount; ++i) {
                        double columnHeight = 0.0;
                        if (!readBoundedBitDouble(*buf, bodyEndBit,
                                                  columnHeight)
                            || !std::isfinite(columnHeight))
                            return fail();
                        parsedColumnHeights.push_back(columnHeight);
                    }
                }
            }
        }
    }

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!buf->isGood() || !sBuf->isGood()
        || !finite(parsedBasePoint) || !finite(parsedExtrusion)
        || !finite(parsedXAxisDirection)
        || !std::isfinite(parsedWidthScale)
        || !std::isfinite(parsedRectangleHeight)
        || !std::isfinite(parsedHeight)
        || !std::isfinite(ignoredExtentsHeight)
        || !std::isfinite(ignoredExtentsWidth)
        || !std::isfinite(parsedInterlin)
        || !finite(parsedR2018XAxisDirection)
        || !finite(parsedR2018InsertionPoint)
        || !std::isfinite(parsedR2018RectangleWidth)
        || !std::isfinite(parsedR2018RectangleHeight)
        || !std::isfinite(parsedR2018ExtentsHeight)
        || !std::isfinite(parsedR2018ExtentsWidth))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = buf->forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit))
        return fail();

    dwgHandle parsedStyleH;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                              parsedStyleH))
        return fail();
    dwgHandle parsedAppIdH;
    if (hasR2018AppId
        && !readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                                  parsedAppIdH))
        return fail();
    if (!handleProbe.isGood() || !sBuf->isGood())
        return fail();

    *sourceBuf = handleProbe;
    basePoint = parsedBasePoint;
    extPoint = parsedExtrusion;
    secPoint = parsedXAxisDirection;
    hasXAxisVec = true;
    widthscale = parsedWidthScale;
    m_definedHeight = parsedRectangleHeight;
    m_definedHeightPresent = version > DRW::AC1018;
    height = parsedHeight;
    angle = atan2(secPoint.y, secPoint.x) * ARAD;
    textgen = parsedAttachment;
    alignH = static_cast<HAlign>(parsedDrawingDirection);
    text = std::move(parsedText);
    linespacingStyle = parsedLineSpacingStyle;
    interlin = parsedInterlin;
    m_backgroundFlags = parsedBackgroundFlags;
    m_backgroundScale = parsedBackgroundScale;
    m_backgroundColor = static_cast<int>(parsedBackgroundColor);
    m_backgroundColorTrue = parsedBackgroundColorHasRgb
        ? parsedBackgroundColorRgb : -1;
    m_backgroundTrueColor = m_backgroundColorTrue;
    m_backgroundColorName = parsedBackgroundColorBookName.empty()
        ? std::move(parsedBackgroundColorName)
        : parsedBackgroundColorBookName + "$" + parsedBackgroundColorName;
    m_backgroundColorDwgMethod = version >= DRW::AC1018
        ? parsedBackgroundColorMethod : 0xFFu;
    m_backgroundColorDwgFlags = parsedBackgroundColorFlags;
    m_backgroundColorDwgIndex = parsedBackgroundColorIndex;
    m_backgroundColorDwgMetadataPresent = version >= DRW::AC1018;
    m_backgroundTransparency = parsedBackgroundTransparency;
    m_r2018IsNotAnnotative = parsedIsNotAnnotative;
    m_r2018Version = parsedR2018Version;
    m_r2018DefaultFlag = parsedDefaultFlag;
    m_r2018AppIdHandle = hasR2018AppId ? parsedAppIdH.ref : 0;
    m_r2018Attachment = parsedR2018Attachment;
    m_r2018XAxisDir = parsedR2018XAxisDirection;
    m_r2018InsertionPoint = parsedR2018InsertionPoint;
    m_r2018RectWidth = parsedR2018RectangleWidth;
    m_r2018RectHeight = parsedR2018RectangleHeight;
    m_r2018ExtentsHeight = parsedR2018ExtentsHeight;
    m_r2018ExtentsWidth = parsedR2018ExtentsWidth;
    m_r2018ColumnType = parsedColumnType;
    m_r2018ColumnCount = parsedColumnCount;
    m_r2018ColumnWidth = parsedColumnWidth;
    m_r2018ColumnGutter = parsedColumnGutter;
    m_r2018ColumnAutoHeight = parsedColumnAutoHeight;
    m_r2018ColumnFlowReversed = parsedColumnFlowReversed;
    m_r2018ColumnHeights = std::move(parsedColumnHeights);
    styleH = parsedStyleH;
    DRW_DBG("text style Handle: "); DRW_DBG(styleH.code); DRW_DBG(".");
    DRW_DBG(styleH.size); DRW_DBG("."); DRW_DBG(styleH.ref); DRW_DBG("\n");
    return true;
}

void DRW_MText::updateAngle() {
    if (hasXAxisVec) {
        angle = atan2(secPoint.y, secPoint.x) * ARAD;
    }
    if (m_dxfOrientationSeen) {
        m_dxfAngleSnapshot = angle;
        m_dxfDirectionSnapshot = secPoint;
        m_dxfOrientationSnapshotValid = true;
    }
}

DRW_MText::DxfOrientationMode DRW_MText::dxfOrientationForOutput() const {
    if (!m_dxfOrientationSeen)
        return DxfOrientationMode::LegacyApi;
    const bool nonzeroDirection = secPoint.x != 0.0 || secPoint.y != 0.0 || secPoint.z != 0.0;
    if (!nonzeroDirection)
        return DxfOrientationMode::Rotation;
    if (m_dxfOrientationSnapshotValid) {
        // Exact comparisons detect direct public-field edits, not geometric
        // approximation. If both are edited, retain legacy vector priority.
        if (secPoint.x != m_dxfDirectionSnapshot.x
            || secPoint.y != m_dxfDirectionSnapshot.y
            || secPoint.z != m_dxfDirectionSnapshot.z)
            return DxfOrientationMode::Direction;
        if (angle != m_dxfAngleSnapshot)
            return DxfOrientationMode::Rotation;
    }
    return hasXAxisVec ? DxfOrientationMode::Direction : DxfOrientationMode::Rotation;
}

bool DRW_Polyline::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 70:
        flags = reader->getInt32();
        break;
    case 40:
        defstawidth = reader->getDouble();
        break;
    case 41:
        defendwidth = reader->getDouble();
        break;
    case 71:
        vertexcount = reader->getInt32();
        break;
    case 72:
        facecount = reader->getInt32();
        break;
    case 73:
        smoothM = reader->getInt32();
        break;
    case 74:
        smoothN = reader->getInt32();
        break;
    case 75:
        curvetype = reader->getInt32();
        break;
    default:
        return DRW_Point::parseCode(code, reader);
    }

    return true;
}

void DRW_Polyline::applyExtrusion() {
    // 3D polylines, polygon meshes, and polyface meshes use WCS vertices.
    // Only the ordinary 2D POLYLINE family stores vertices in OCS.
    if (!haveExtrusion || (flags & (8 | 16 | 64)) != 0)
        return;

    const double elevation = basePoint.z;
    calculateAxis(extPoint);
    for (const auto& vertex : vertlist) {
        if (vertex == nullptr)
            continue;
        // A 2D VERTEX's Z is not the plane elevation; the owning POLYLINE's
        // elevation supplies OCS Z (AcDb2dVertex::Position contract).
        DRW_Coord point(vertex->basePoint.x, vertex->basePoint.y, elevation);
        extrudePoint(extPoint, &point);
        vertex->basePoint = point;
    }
    // The POLYLINE header's point is the OCS elevation anchor as well.
    extrudePoint(extPoint, &basePoint);
}

void DRW_Polyline::resetDwgState() {
    DRW_Point::resetDwgState();
    flags = 0;
    defstawidth = 0.0;
    defendwidth = 0.0;
    vertexcount = 0;
    facecount = 0;
    smoothM = 0;
    smoothN = 0;
    curvetype = 0;
    vertlist.clear();
    seqEndEntity.reset();
    hadlesList.clear();
    firstEH = 0;
    lastEH = 0;
    seqEndH = dwgHandle{};
}

bool DRW_Polyline::validatePayloadFields() const {
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto validBitShort = [](int value) {
        return value >= 0
            && value <= std::numeric_limits<std::uint16_t>::max();
    };
    return flags >= 0 && flags <= std::numeric_limits<std::uint8_t>::max()
        && validBitShort(curvetype) && validBitShort(vertexcount)
        && validBitShort(facecount) && validBitShort(smoothM)
        && validBitShort(smoothN) && finite(basePoint)
        && finite(extPoint) && std::isfinite(defstawidth)
        && std::isfinite(defendwidth) && std::isfinite(thickness)
        && vertlist.size() <= dwgSafety::MaxOwnedObjectCount
        && vertlist.size()
               <= static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())
        && std::all_of(vertlist.cbegin(), vertlist.cend(),
                       [](const auto& vertex) { return vertex != nullptr; });
}

DRW_Polyline::PolyfaceVertexRole DRW_Polyline::polyfaceVertexRole(
        const DRW_Vertex& vertex) noexcept {
    switch (vertex.dwgSubtype()) {
    case DRW_Vertex::DwgSubtype::Polyface:
        return PolyfaceVertexRole::Coordinate;
    case DRW_Vertex::DwgSubtype::PolyfaceFace:
        return PolyfaceVertexRole::Face;
    case DRW_Vertex::DwgSubtype::Auto:
        if ((vertex.flags & 128) != 0)
            return (vertex.flags & 64) != 0
                ? PolyfaceVertexRole::Coordinate : PolyfaceVertexRole::Face;
        return PolyfaceVertexRole::Invalid;
    default:
        return PolyfaceVertexRole::Invalid;
    }
}

bool DRW_Polyline::validateVertexTypesDxf() const noexcept {
    const unsigned topologyFlags = static_cast<unsigned>(flags & (8 | 16 | 64));
    if (topologyFlags != 0u
        && (topologyFlags & (topologyFlags - 1u)) != 0u)
        return false;
    // Bit 32 closes a polygon mesh in the N direction; it is a modifier for
    // the polygon-mesh topology (bit 16), not an independent vertex family.
    // Without bit 16 the writer would mark child VERTEX records as mesh while
    // emitting an AcDb2dPolyline parent.
    if ((flags & 32) != 0 && (flags & 16) == 0)
        return false;

    if ((flags & 64) == 0) {
        const int expectedRole = (flags & 8) != 0 ? 32
            : (flags & 16) != 0 ? 64 : 0;
        for (const auto& vertex : vertlist) {
            if (!vertex)
                return false;
            const int actualRole = vertex->flags & (32 | 64 | 128);
            // A missing role bit can be restored from the parent topology at
            // output. A different role is contradictory and must not be
            // serialized under the parent's type-specific subclass marker.
            if (actualRole != 0 && actualRole != expectedRole)
                return false;
        }
        return true;
    }
    std::size_t coordinateCount = 0;
    for (const auto& vertex : vertlist) {
        if (!vertex)
            return false;
        const auto role = polyfaceVertexRole(*vertex);
        if (role == PolyfaceVertexRole::Invalid)
            return false;
        if (role == PolyfaceVertexRole::Coordinate)
            ++coordinateCount;
    }
    // Header 71/72 counts are advisory. Resolve against the completed actual
    // pool, tolerating interleaving and resolvable forward faces as a reader
    // robustness policy. Coordinate record order defines the one-based IDs.
    for (const auto& vertex : vertlist) {
        if (polyfaceVertexRole(*vertex) != PolyfaceVertexRole::Face)
            continue;
        const std::array<int, 4> indices {{vertex->vindex1, vertex->vindex2,
                                          vertex->vindex3, vertex->vindex4}};
        for (int index : indices) {
            if (index == 0)
                break; // The first zero ends the face; later tags are inactive.
            const std::int64_t signedIndex = index;
            const std::uint64_t magnitude = signedIndex < 0
                ? static_cast<std::uint64_t>(-signedIndex)
                : static_cast<std::uint64_t>(signedIndex);
            if (magnitude > coordinateCount)
                return false;
        }
    }
    // One-/two-index records are legal point/wireframe primitives. No
    // manifoldness, closed-solid or three-corner requirement belongs here.
    return true;
}

bool DRW_Polyline::isDwgVertexCompatible(
    const DRW_Vertex& vertex) const noexcept {
    if ((flags & 64) != 0) {
        return vertex.dwgSubtype() == DRW_Vertex::DwgSubtype::Polyface
            || vertex.dwgSubtype() == DRW_Vertex::DwgSubtype::PolyfaceFace;
    }
    if ((flags & 16) != 0)
        return vertex.dwgSubtype() == DRW_Vertex::DwgSubtype::Mesh;
    if ((flags & 8) != 0)
        return vertex.dwgSubtype() == DRW_Vertex::DwgSubtype::Vertex3D;
    return vertex.dwgSubtype() == DRW_Vertex::DwgSubtype::Vertex2D;
}

bool DRW_Polyline::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    if (!DRW_Entity::parseDwgCommon(version, &bodyProbe, bs)
        || !bodyProbe.isGood())
        return fail();
    DRW_DBG("\n***************************** parsing polyline *********************************************\n");

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    int parsedFlags = 0;
    double parsedDefStartWidth = 0.0;
    double parsedDefEndWidth = 0.0;
    int parsedVertexCount = 0;
    int parsedFaceCount = 0;
    int parsedSmoothM = 0;
    int parsedSmoothN = 0;
    int parsedCurveType = 0;
    double parsedThickness = 0.0;
    DRW_Coord parsedBasePoint;
    // Only the 2D POLYLINE wire body carries an extrusion vector. The 3D,
    // mesh, and polyface bodies are WCS-based and omit it (ODA §§20.4.17,
    // 20.4.33–34); retain the DXF default instead of publishing (0,0,0).
    DRW_Coord parsedExtrusion{0.0, 0.0, 1.0};
    std::int32_t ooCount = 0;
    if (oType == 0x0F) { //pline 2D
        std::uint16_t value = 0;
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, value))
            return fail();
        parsedFlags = value;
        DRW_DBG("flags value: "); DRW_DBG(parsedFlags);
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, value))
            return fail();
        parsedCurveType = value;
        if (!readBoundedBitDouble(bodyProbe, bodyEndBit, parsedDefStartWidth)
            || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedDefEndWidth)
            || !readBoundedThickness(bodyProbe, bodyEndBit,
                                      version > DRW::AC1014, parsedThickness)
            || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedBasePoint.z)
            || !readBoundedExtrusion(bodyProbe, bodyEndBit,
                                     version > DRW::AC1014, parsedExtrusion))
            return fail();
    } else if (oType == 0x10) { //pline 3D
        std::uint8_t tmpFlag = 0;
        if (!readBoundedRawChar8(bodyProbe, bodyEndBit, tmpFlag))
            return fail();
        DRW_DBG("flags 1 value: "); DRW_DBG(tmpFlag);
        if (tmpFlag & 1)
            parsedCurveType = 5;       // quadratic B-spline
        else if (tmpFlag & 2)
            parsedCurveType = 6;       // cubic B-spline
        if (tmpFlag & 3)
            parsedFlags |= 4;          // splined (bit 2); do NOT overwrite curvetype to 8
        if (!readBoundedRawChar8(bodyProbe, bodyEndBit, tmpFlag))
            return fail();
        if (tmpFlag & 1)
            parsedFlags |= 1;
        parsedFlags |= 8; //indicate 3DPOL
        DRW_DBG("flags 2 value: "); DRW_DBG(tmpFlag);
    } else if (oType == 0x1D) { //PFACE
        std::uint16_t vertexValue = 0;
        std::uint16_t faceValue = 0;
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, vertexValue)
            || !readBoundedBitShort(bodyProbe, bodyEndBit, faceValue))
            return fail();
        parsedFlags = 64;
        parsedVertexCount = vertexValue;
        parsedFaceCount = faceValue;
        DRW_DBG("vertex count: "); DRW_DBG(parsedVertexCount);
        DRW_DBG("face count: "); DRW_DBG(parsedFaceCount);
        DRW_DBG("flags value: "); DRW_DBG(parsedFlags);
    } else if (oType == 0x1E) { //POLYLINE_MESH per ODA spec sec 19.4.31
        std::uint16_t value = 0;
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, value))
            return fail();
        parsedFlags = value | 16; //bit 4 = 3D polygon mesh
        DRW_DBG("flags value: "); DRW_DBG(parsedFlags);
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, value))
            return fail();
        parsedCurveType = value;
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, value))
            return fail();
        parsedVertexCount = value; //M-count
        DRW_DBG(" M count: "); DRW_DBG(parsedVertexCount);
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, value))
            return fail();
        parsedFaceCount = value; //N-count
        DRW_DBG(" N count: "); DRW_DBG(parsedFaceCount);
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, value))
            return fail();
        parsedSmoothM = value; //M smooth-surface density, DXF 73
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, value))
            return fail();
        parsedSmoothN = value; //N smooth-surface density, DXF 74
        DRW_DBG(" M/N density: "); DRW_DBG(parsedSmoothM); DRW_DBG("/"); DRW_DBG(parsedSmoothN);
    } else {
        return fail();
    }
    if (version > DRW::AC1015){ //2004+
        if (!readBoundedBitLong(bodyProbe, bodyEndBit, ooCount)
            || !dwgSafety::validOwnedObjectCount(
                ooCount, bodyProbe.numRemainingBytes())) {
            DRW_DBG("\nWARNING: Invalid POLYLINE owned-object count\n");
            return fail();
        }
    }

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();

    std::list<std::uint32_t> parsedHandles;
    std::uint32_t parsedFirstEH = 0;
    std::uint32_t parsedLastEH = 0;

    if (version < DRW::AC1018){ //2000-
        dwgHandle objectH;
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, true,
                                  objectH))
            return fail();
        parsedFirstEH = objectH.ref;
        DRW_DBG(" first Vertex Handle: "); DRW_DBGHL(objectH.code, objectH.size, objectH.ref); DRW_DBG("\n");
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, true,
                                  objectH))
            return fail();
        parsedLastEH = objectH.ref;
        DRW_DBG(" last Vertex Handle: "); DRW_DBGHL(objectH.code, objectH.size, objectH.ref); DRW_DBG("\n");
        DRW_DBG("Remaining bytes: "); DRW_DBG(handleProbe.numRemainingBytes()); DRW_DBG("\n");
    } else {
        for (std::int32_t i = 0; i < ooCount; ++i){
                dwgHandle objectH;
                if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle,
                                          true, objectH))
                    return fail();
                try {
                    parsedHandles.push_back(objectH.ref);
                } catch (...) {
                    return fail();
                }
                DRW_DBG(" Vertex Handle: "); DRW_DBGHL(objectH.code, objectH.size, objectH.ref); DRW_DBG("\n");
                DRW_DBG("Remaining bytes: "); DRW_DBG(handleProbe.numRemainingBytes()); DRW_DBG("\n");
        }
    }
    dwgHandle parsedSeqEndH;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, true,
                              parsedSeqEndH))
        return fail();
    if (!handleProbe.isGood())
        return fail();
    *sourceBuf = handleProbe;
    flags = parsedFlags;
    defstawidth = parsedDefStartWidth;
    defendwidth = parsedDefEndWidth;
    vertexcount = parsedVertexCount;
    facecount = parsedFaceCount;
    smoothM = parsedSmoothM;
    smoothN = parsedSmoothN;
    curvetype = parsedCurveType;
    thickness = parsedThickness;
    basePoint = parsedBasePoint;
    extPoint = parsedExtrusion;
    firstEH = parsedFirstEH;
    lastEH = parsedLastEH;
    seqEndH = parsedSeqEndH;
    hadlesList = std::move(parsedHandles);
    DRW_DBG(" SEQEND Handle: "); DRW_DBGHL(seqEndH.code, seqEndH.size, seqEndH.ref); DRW_DBG("\n");
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");

//    RS crc;   //RS */
    return buf->isGood();
}

bool DRW_Vertex::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 70:
        flags = reader->getInt32();
        break;
    case 40:
        stawidth = reader->getDouble();
        break;
    case 41:
        endwidth = reader->getDouble();
        break;
    case 42:
        bulge = reader->getDouble();
        break;
    case 50:
        tgdir = reader->getDouble();
        break;
    case 71:
        vindex1 = reader->getInt32();
        break;
    case 72:
        vindex2 = reader->getInt32();
        break;
    case 73:
        vindex3 = reader->getInt32();
        break;
    case 74:
        vindex4 = reader->getInt32();
        break;
    case 91:
        identifier = reader->getInt32();
        break;
    default:
        return DRW_Point::parseCode(code, reader);
    }

    return true;
}

void DRW_Vertex::resetDwgState() {
    DRW_Point::resetDwgState();
    stawidth = 0.0;
    endwidth = 0.0;
    bulge = 0.0;
    flags = 0;
    tgdir = 0.0;
    vindex1 = vindex2 = vindex3 = vindex4 = 0;
    identifier = 0;
    m_dwgSubtype = DwgSubtype::Auto;
}

bool DRW_Vertex::validatePayloadFields() const {
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto validFaceIndex = [](int value) {
        return value >= std::numeric_limits<std::int16_t>::min()
            && value <= std::numeric_limits<std::int16_t>::max();
    };
    const auto validInt32 = [](int value) {
        return value >= std::numeric_limits<std::int32_t>::min()
            && value <= std::numeric_limits<std::int32_t>::max();
    };
    return flags >= 0 && flags <= std::numeric_limits<std::uint8_t>::max()
        && validFaceIndex(vindex1) && validFaceIndex(vindex2)
        && validFaceIndex(vindex3) && validFaceIndex(vindex4)
        && validInt32(identifier) && finite(basePoint)
        && std::isfinite(stawidth) && std::isfinite(endwidth)
        && std::isfinite(bulge) && std::isfinite(tgdir);
}

bool DRW_Vertex::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs, double el){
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
    if (!DRW_Entity::parseDwgCommon(version, &bodyProbe, bs)
        || !bodyProbe.isGood())
        return fail();
    DRW_DBG("\n***************************** parsing pline Vertex *********************************************\n");

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Vertex::DwgSubtype parsedSubtype = DRW_Vertex::DwgSubtype::Auto;
    std::uint8_t parsedFlags = 0;
    DRW_Coord parsedBasePoint;
    double parsedStartWidth = 0.0;
    double parsedEndWidth = 0.0;
    double parsedBulge = 0.0;
    double parsedTangentDirection = 0.0;
    int parsedIndex1 = 0;
    int parsedIndex2 = 0;
    int parsedIndex3 = 0;
    int parsedIndex4 = 0;
    int parsedIdentifier = 0;
    if (oType == 0x0A) { //pline 2D, needed example
        parsedSubtype = DwgSubtype::Vertex2D;
        if (!readBoundedRawChar8(bodyProbe, bodyEndBit, parsedFlags)
            || !readBoundedBitCoord(bodyProbe, bodyEndBit, parsedBasePoint)
            || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedStartWidth))
            return fail();
        parsedBasePoint.z = el;
        DRW_DBG("flags value: "); DRW_DBG(parsedFlags);
        DRW_DBG("basePoint: "); DRW_DBGPT(parsedBasePoint.x, parsedBasePoint.y, parsedBasePoint.z);
        if (parsedStartWidth < 0.0) {
            parsedEndWidth = parsedStartWidth = std::fabs(parsedStartWidth);
        } else if (!readBoundedBitDouble(bodyProbe, bodyEndBit,
                                         parsedEndWidth)) {
            return fail();
        }
        if (!readBoundedBitDouble(bodyProbe, bodyEndBit, parsedBulge))
            return fail();
        if (version > DRW::AC1021) { //2010+
            if (!readBoundedBitLong(bodyProbe, bodyEndBit, parsedIdentifier))
                return fail();
            DRW_DBG("Vertex ID: "); DRW_DBG(parsedIdentifier);
        }
        if (!readBoundedBitDouble(bodyProbe, bodyEndBit,
                                  parsedTangentDirection))
            return fail();
        // DXF group 50 and the long-standing public tgdir field use degrees;
        // the DWG VERTEX angle is stored in radians.
        parsedTangentDirection *= ARAD;
    } else if (oType == 0x0B || oType == 0x0C || oType == 0x0D) { //PFACE
        if (oType == 0x0B)
            parsedSubtype = DwgSubtype::Vertex3D;
        else if (oType == 0x0C)
            parsedSubtype = DwgSubtype::Mesh;
        else
            parsedSubtype = DwgSubtype::Polyface;
        if (!readBoundedRawChar8(bodyProbe, bodyEndBit, parsedFlags)
            || !readBoundedBitCoord(bodyProbe, bodyEndBit, parsedBasePoint))
            return fail();
        DRW_DBG("flags value: "); DRW_DBG(parsedFlags);
        DRW_DBG("basePoint: "); DRW_DBGPT(parsedBasePoint.x, parsedBasePoint.y, parsedBasePoint.z);
    } else if (oType == 0x0E) { //PFACE FACE
        parsedSubtype = DwgSubtype::PolyfaceFace;
        auto signedIndex = [](std::uint16_t value) {
            return value > 32767 ? value - 65536 : value;
        };
        std::uint16_t value = 0;
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, value))
            return fail();
        parsedIndex1 = signedIndex(value);
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, value))
            return fail();
        parsedIndex2 = signedIndex(value);
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, value))
            return fail();
        parsedIndex3 = signedIndex(value);
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, value))
            return fail();
        parsedIndex4 = signedIndex(value);
    } else {
        return fail();
    }

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!finite(parsedBasePoint) || !std::isfinite(parsedStartWidth)
        || !std::isfinite(parsedEndWidth) || !std::isfinite(parsedBulge)
        || !std::isfinite(parsedTangentDirection)
        || !std::isfinite(el))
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
    //    RS crc;   //RS */
    *sourceBuf = handleProbe;
    m_dwgSubtype = parsedSubtype;
    flags = parsedFlags;
    basePoint = parsedBasePoint;
    stawidth = parsedStartWidth;
    endwidth = parsedEndWidth;
    bulge = parsedBulge;
    tgdir = parsedTangentDirection;
    vindex1 = parsedIndex1;
    vindex2 = parsedIndex2;
    vindex3 = parsedIndex3;
    vindex4 = parsedIndex4;
    identifier = parsedIdentifier;
    return true;
}

bool DRW_Hatch::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    try {
    const bool isCoordinateX = code >= 10 && code <= 13;
    if (!isValidDxfCoordinateTransition(code))
        return false;
    const bool isSplinePointComponent = spline
        && (code == 10 || code == 20 || code == 11 || code == 21);
    const auto commitCoordinateTransition = [this, code, isCoordinateX,
                                               isSplinePointComponent]() {
        if (isCoordinateX && !isSplinePointComponent)
            m_dxfPendingCoordinateGroup = code;
        else if (m_dxfPendingCoordinateGroup != 0)
            m_dxfPendingCoordinateGroup = 0;
    };

    const auto splinePointAt = [](
            std::vector<std::shared_ptr<DRW_Coord>>& points,
            std::uint32_t index, int expectedCount)
            -> std::shared_ptr<DRW_Coord> {
        if (index >= static_cast<std::uint32_t>(kMaxHatchItems)
            || (expectedCount >= 0
                && index >= static_cast<std::uint32_t>(expectedCount)))
            return nullptr;
        const std::size_t required = static_cast<std::size_t>(index) + 1u;
        if (required > points.size()) {
            if (static_cast<std::size_t>(index) != points.size()
                || !DRW::reserve(points, static_cast<int>(required)))
                return nullptr;
            std::shared_ptr<DRW_Coord> point = makeCoordNoThrow();
            if (!point)
                return nullptr;
            points.push_back(point);
        }
        return points[index];
    };

    switch (code) {
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedNameBytes, name,
                reader->getUtf8String()))
            return false;
        break;
    case 70:
        {
            const int value = reader->getInt32();
            if (value != 0 && value != 1)
                return false;
            solid = value;
        }
        break;
    case 71:
        {
            const int value = reader->getInt32();
            if (value != 0 && value != 1)
                return false;
            associative = value;
        }
        break;
    case 72: {      /*edge type*/
        if (ispol){ // polyline path: 72 is the has-bulge flag. Do NOT fold it
            // into pline->flags — bit 0 there is the *closed* flag (set by code
            // 73), and the per-vertex bulges arrive via code 42 regardless. Some
            // writers (e.g. ezdxf MPOLYGON) emit 73 before 72; the old code let
            // 72 clear the closed bit 73 had just set, leaving the boundary open
            // so RS_Hatch::validate() rejected the area.
            break;
        }
        if (spline && !validateCurrentSplineDxf())
            return false;
        if (!loop
            || loop->objlist.size() >= static_cast<std::size_t>(kMaxHatchItems)
            || (m_dxfLoopEdgeCountExpected >= 0
                && loop->objlist.size()
                    >= static_cast<std::size_t>(m_dxfLoopEdgeCountExpected)))
            return false;
        const int edgeType = reader->getInt32();
        if (edgeType < 1 || edgeType > 4)
            return false;

        const std::size_t required = loop->objlist.size() + 1u;
        if (!DRW::reserve(loop->objlist, static_cast<int>(required)))
            return false;
        if (edgeType == 1) { // line
            const auto next = std::make_shared<DRW_Line>();
            loop->objlist.push_back(next);
            clearEntities();
            line = next;
            pt = next;
        } else if (edgeType == 2) { // arc
            const auto next = std::make_shared<DRW_Arc>();
            loop->objlist.push_back(next);
            clearEntities();
            arc = next;
            pt = next;
        } else if (edgeType == 3) { // elliptic arc
            const auto next = std::make_shared<DRW_Ellipse>();
            loop->objlist.push_back(next);
            clearEntities();
            ellipse = next;
            pt = next;
        } else { // spline
            const auto next = std::make_shared<DRW_Spline>();
            loop->objlist.push_back(next);
            clearEntities();
            spline = next;
        }
        break;
    }
    case 10:
        // Spline edge: 10 is a control-point x-coord.
        if (spline) {
            if (m_dxfSplineControlXCount
                    >= static_cast<std::uint32_t>(kMaxHatchItems)
                || (m_dxfSplineControlCountExpected >= 0
                    && m_dxfSplineControlXCount
                        >= static_cast<std::uint32_t>(m_dxfSplineControlCountExpected)))
                return false;
            const std::uint32_t index = m_dxfSplineControlXCount;
            const auto point = splinePointAt(
                spline->controllist, index, m_dxfSplineControlCountExpected);
            if (!point)
                return false;
            point->x = reader->getDouble();
            ++m_dxfSplineControlXCount;
            break;
        }
        if (pt) pt->basePoint.x = reader->getDouble();
        else if (pline) {
            if (pline->vertlist.size() >= static_cast<std::size_t>(kMaxHatchItems)
                || (m_dxfPolylineVertexCountExpected >= 0
                    && pline->vertlist.size()
                        >= static_cast<std::size_t>(m_dxfPolylineVertexCountExpected)))
                return false;
            const std::size_t required = pline->vertlist.size() + 1u;
            if (!DRW::reserve(pline->vertlist, static_cast<int>(required)))
                return false;
            plvert = pline->addVertex();
            plvert->x = reader->getDouble();
        } else if (m_dxfSeedPointsExpected < 0) {
            const bool parsed = DRW_Point::parseCode(code, reader);
            if (parsed)
                commitCoordinateTransition();
            return parsed;
        } else {
            // After group 98 the boundary path is closed; seed-point
            // coords arrive as group-10/20 pairs.
            if (seedPoints.size() >= static_cast<std::size_t>(m_dxfSeedPointsExpected))
                return false;
            const std::size_t required = seedPoints.size() + 1u;
            if (!DRW::reserve(seedPoints, static_cast<int>(required)))
                return false;
            DRW_Coord seed;
            seed.x = reader->getDouble();
            seedPoints.push_back(seed);
        }
        break;
    case 20:
        if (spline) {
            if (m_dxfSplineControlYCount
                    >= static_cast<std::uint32_t>(kMaxHatchItems)
                || (m_dxfSplineControlCountExpected >= 0
                    && m_dxfSplineControlYCount
                        >= static_cast<std::uint32_t>(m_dxfSplineControlCountExpected)))
                return false;
            const std::uint32_t index = m_dxfSplineControlYCount;
            const auto point = splinePointAt(
                spline->controllist, index, m_dxfSplineControlCountExpected);
            if (!point)
                return false;
            point->y = reader->getDouble();
            ++m_dxfSplineControlYCount;
            break;
        }
        if (pt) pt->basePoint.y = reader->getDouble();
        else if (plvert) plvert ->y = reader->getDouble();
        else if (m_dxfSeedPointsExpected >= 0) {
            if (seedPoints.empty())
                return false;
            seedPoints.back().y = reader->getDouble();
        } else {
            const bool parsed = DRW_Point::parseCode(code, reader);
            if (parsed)
                commitCoordinateTransition();
            return parsed;
        }
        break;
    case 11:
        // Spline edge: 11 is a fit-point x-coord.
        if (spline) {
            if (m_dxfSplineFitXCount
                    >= static_cast<std::uint32_t>(kMaxHatchItems)
                || (m_dxfSplineFitCountExpected >= 0
                    && m_dxfSplineFitXCount
                        >= static_cast<std::uint32_t>(m_dxfSplineFitCountExpected)))
                return false;
            const std::uint32_t index = m_dxfSplineFitXCount;
            const auto point = splinePointAt(
                spline->fitlist, index, m_dxfSplineFitCountExpected);
            if (!point)
                return false;
            point->x = reader->getDouble();
            ++m_dxfSplineFitXCount;
            break;
        }
        if (line) line->secPoint.x = reader->getDouble();
        else if (ellipse) ellipse->secPoint.x = reader->getDouble();
        break;
    case 21:
        if (spline) {
            if (m_dxfSplineFitYCount
                    >= static_cast<std::uint32_t>(kMaxHatchItems)
                || (m_dxfSplineFitCountExpected >= 0
                    && m_dxfSplineFitYCount
                        >= static_cast<std::uint32_t>(m_dxfSplineFitCountExpected)))
                return false;
            const std::uint32_t index = m_dxfSplineFitYCount;
            const auto point = splinePointAt(
                spline->fitlist, index, m_dxfSplineFitCountExpected);
            if (!point)
                return false;
            point->y = reader->getDouble();
            ++m_dxfSplineFitYCount;
            break;
        }
        if (line) line->secPoint.y = reader->getDouble();
        else if (ellipse) ellipse->secPoint.y = reader->getDouble();
        break;
    case 12:
        if (spline) { spline->tgStart.x = reader->getDouble(); break; }
        break;
    case 22:
        if (spline) { spline->tgStart.y = reader->getDouble(); break; }
        break;
    case 13:
        if (spline) { spline->tgEnd.x = reader->getDouble(); break; }
        break;
    case 23:
        if (spline) { spline->tgEnd.y = reader->getDouble(); break; }
        break;
    case 40:
        // Spline edge: 40 is a knot value (occurs nknots times).
        if (spline) {
            if (spline->knotslist.size() >= static_cast<std::size_t>(kMaxHatchItems)
                || (m_dxfSplineKnotCountExpected >= 0
                    && spline->knotslist.size()
                        >= static_cast<std::size_t>(m_dxfSplineKnotCountExpected)))
                return false;
            const std::size_t required = spline->knotslist.size() + 1u;
            if (!DRW::reserve(spline->knotslist,
                              static_cast<int>(required)))
                return false;
            spline->knotslist.push_back(reader->getDouble());
            break;
        }
        if (arc) arc->radious = reader->getDouble();
        else if (ellipse) ellipse->ratio = reader->getDouble();
        break;
    case 41:
        scale = reader->getDouble();
        break;
    case 42:
        // Spline edge: 42 is a per-control-point weight.
        if (spline) {
            if (spline->weightlist.size() >= static_cast<std::size_t>(kMaxHatchItems)
                || (m_dxfSplineControlCountExpected >= 0
                    && spline->weightlist.size()
                        >= static_cast<std::size_t>(m_dxfSplineControlCountExpected)))
                return false;
            const std::size_t required = spline->weightlist.size() + 1u;
            if (!DRW::reserve(spline->weightlist,
                              static_cast<int>(required)))
                return false;
            spline->weightlist.push_back(reader->getDouble());
            break;
        }
        if (plvert) plvert ->bulge = reader->getDouble();
        break;
    case 50:
        if (arc) arc->staangle = reader->getDouble()/ARAD;
        else if (ellipse) ellipse->staparam = reader->getDouble()/ARAD;
        break;
    case 51:
        if (arc) arc->endangle = reader->getDouble()/ARAD;
        else if (ellipse) ellipse->endparam = reader->getDouble()/ARAD;
        break;
    case 47:
        pixelSize = reader->getDouble();
        break;
    case 52:
        angle = reader->getDouble() / ARAD;
        break;
    case 53: // pattern line angle — starts a new PatternLine record
        if (!validateCurrentPatternLineDxf())
            return false;
        if (m_dxfPatternLineCountExpected >= 0
            && patternLines.size() >= static_cast<std::size_t>(m_dxfPatternLineCountExpected))
            return false;
        if (patternLines.size() >= static_cast<std::size_t>(kMaxHatchItems))
            return false;
        patternLines.push_back(PatternLine());
        patternLines.back().angle = reader->getDouble() / ARAD;
        m_dxfPatternDashCountExpected = -1;
        m_dxfPatternDashCountSeen = false;
        break;
    case 43:
        if (!patternLines.empty()) patternLines.back().baseX = reader->getDouble();
        break;
    case 44:
        if (!patternLines.empty()) patternLines.back().baseY = reader->getDouble();
        break;
    case 45:
        if (!patternLines.empty()) patternLines.back().offsetX = reader->getDouble();
        break;
    case 46:
        if (!patternLines.empty()) patternLines.back().offsetY = reader->getDouble();
        break;
    case 79: // dash count — the 49s that follow will accumulate
        if (patternLines.empty() || m_dxfPatternDashCountSeen)
            return false;
        {
            const int count = reader->getInt32();
            auto& dashes = patternLines.back().dashList;
            if (!isValidCount(count, kMaxHatchItems)
                || dashes.size() > static_cast<std::size_t>(count)
                || !DRW::reserve(dashes, count))
                return false;
            m_dxfPatternDashCountExpected = count;
            m_dxfPatternDashCountSeen = true;
        }
        return true;
    case 49:
        if (patternLines.empty()
            || patternLines.back().dashList.size() >= static_cast<std::size_t>(kMaxHatchItems)
            || (m_dxfPatternDashCountExpected >= 0
                && patternLines.back().dashList.size()
                    >= static_cast<std::size_t>(m_dxfPatternDashCountExpected)))
            return false;
        patternLines.back().dashList.push_back(reader->getDouble());
        break;
    case 73:
        // Spline edge: 73 is the rational flag (1 = rational).
        if (spline) {
            if (reader->getInt32()) spline->flags |= 0x4;
            break;
        }
        if (arc) arc->isccw = reader->getInt32();
        else if (ellipse) ellipse->isccw = reader->getInt32();
        // polyline path: 73 is the is-closed flag -> set bit 0 only, leaving the
        // rest of pline->flags untouched (order-independent vs code 72).
        else if (pline) pline->flags = (pline->flags & ~1) | (reader->getInt32() ? 1 : 0);
        break;
    case 74:
        // Spline edge: 74 is the periodic flag (1 = periodic/closed).
        if (spline) {
            if (reader->getInt32()) spline->flags |= 0x2;
        }
        break;
    case 94:
        // Spline edge degree.
        if (spline) {
            spline->degree = reader->getInt32();
            return isValidCount(spline->degree, kMaxSplineDegree)
                && spline->degree != 0;
        }
        break;
    case 95:
        // Spline edge number of knots.
        if (spline) {
            if (m_dxfSplineKnotCountExpected >= 0)
                return false;
            const int count = reader->getInt32();
            if (!isValidCount(count, kMaxHatchItems)
                || spline->knotslist.size()
                    > static_cast<std::size_t>(count)
                || !DRW::reserve(spline->knotslist, count))
                return false;
            spline->nknots = count;
            m_dxfSplineKnotCountExpected = count;
            return true;
        }
        break;
    case 96:
        // Spline edge number of control points.
        if (spline) {
            if (m_dxfSplineControlCountExpected >= 0)
                return false;
            const int count = reader->getInt32();
            if (!isValidCount(count, kMaxHatchItems))
                return false;
            if (m_dxfSplineControlXCount
                    > static_cast<std::uint32_t>(count)
                || m_dxfSplineControlYCount
                    > static_cast<std::uint32_t>(count)
                || spline->controllist.size()
                    > static_cast<std::size_t>(count)
                || spline->weightlist.size()
                    > static_cast<std::size_t>(count)
                || !DRW::reserve(spline->controllist, count))
                return false;
            spline->ncontrol = count;
            m_dxfSplineControlCountExpected = count;
            return true;
        }
        break;
    case 97:
        if (spline) {
            if (!m_splineNfitSet) {
                // First 97 in this spline edge = fit-point count (nfit).
                const int count = reader->getInt32();
                if (!isValidCount(count, kMaxHatchItems))
                    return false;
                if (m_dxfSplineFitCountExpected >= 0)
                    return false;
                if (m_dxfSplineFitXCount
                        > static_cast<std::uint32_t>(count)
                    || m_dxfSplineFitYCount
                        > static_cast<std::uint32_t>(count)
                    || spline->fitlist.size()
                        > static_cast<std::size_t>(count)
                    || !DRW::reserve(spline->fitlist, count))
                    return false;
                spline->nfit = count;
                m_dxfSplineFitCountExpected = count;
                // Fit-count consumption is independent of edge lifetime.
                // Optional tangents may follow even when nfit is zero. Keep
                // the spline active until a new edge or the second group 97
                // ends it, then validate the completed control/fit payload.
                m_splineNfitSet = true;
            } else {
                // Second 97 while spline is active = loop boundary handle count.
                if (!validateCurrentSplineDxf())
                    return false;
                const int count = reader->getInt32();
                if (!isValidCount(count, kMaxHatchItems)
                    || m_dxfBoundaryHandleCountSeen
                    || (count > 0 && loop
                        && !DRW::reserve(loop->m_boundaryHandles, count)))
                    return false;
                spline.reset();
                m_splineNfitSet = false;
                m_boundaryHandleCount = count;
                m_dxfBoundaryHandleCountSeen = true;
            }
            break;
        }
        // No active spline: this is the loop boundary handle count.
        if (m_dxfBoundaryHandleCountSeen)
            return false;
        {
            const int count = reader->getInt32();
            if (!isValidCount(count, kMaxHatchItems)
                || (count > 0 && loop
                    && !DRW::reserve(loop->m_boundaryHandles, count)))
                return false;
            m_splineNfitSet = false;
            m_boundaryHandleCount = count;
        }
        m_dxfBoundaryHandleCountSeen = true;
        break;
    case 330:
        if (m_boundaryHandleCount > 0 && loop) {
            // getHandleString() converts the hex string to int for us.
            loop->m_boundaryHandles.push_back(
                static_cast<std::uint32_t>(reader->getHandleString()));
            --m_boundaryHandleCount;
            break;
        }
        if (m_dxfBoundaryHandleCountSeen)
            return false;
        return DRW_Point::parseCode(code, reader);
    case 75:
        {
            const int value = reader->getInt32();
            if (value < 0 || value > 2)
                return false;
            hstyle = value;
        }
        break;
    case 76:
        {
            const int value = reader->getInt32();
            if (value < 0 || value > 2)
                return false;
            hpattern = value;
        }
        m_dxfPatternTypeSeen = true;
        break;
    case 77:
        {
            const int value = reader->getInt32();
            if (value != 0 && value != 1)
                return false;
            doubleflag = value;
        }
        break;
    case 78:
        if (m_dxfPatternLineCountSeen)
            return false;
        {
            const int count = reader->getInt32();
            if (!isValidCount(count, kMaxHatchItems)
                || patternLines.size() > static_cast<std::size_t>(count))
                return false;
            deflines = count;
            m_dxfPatternLineCountExpected = count;
            m_dxfPatternLineCountSeen = true;
        }
        break;
    case 91:
        if (m_dxfLoopCountSeen)
            return false;
        {
            const int count = reader->getInt32();
            if (!isValidCount(count, kMaxHatchItems)
                || looplist.size() > static_cast<std::size_t>(count)
                || !DRW::reserve(looplist, count))
                return false;
            loopsnum = count;
            m_dxfLoopCountExpected = count;
            m_dxfLoopCountSeen = true;
        }
        break;
    case 92: {
        if (!validateCurrentBoundaryPathDxf())
            return false;
        if (m_dxfLoopCountExpected >= 0
            && looplist.size() >= static_cast<std::size_t>(m_dxfLoopCountExpected))
            return false;
        if (looplist.size() >= static_cast<std::size_t>(kMaxHatchItems))
            return false;
        const int loopType = reader->getInt32();
        std::shared_ptr<DRW_HatchLoop> nextLoop =
            std::make_shared<DRW_HatchLoop>(loopType);
        std::shared_ptr<DRW_LWPolyline> nextPolyline;
        if (loopType & 2) {
            nextPolyline = std::make_shared<DRW_LWPolyline>();
            if (!DRW::reserve(nextLoop->objlist, 1))
                return false;
            nextLoop->objlist.push_back(nextPolyline);
        }
        const std::size_t requiredLoopCount = looplist.size() + 1u;
        if (!DRW::reserve(looplist, static_cast<int>(requiredLoopCount)))
            return false;

        clearEntities();
        m_dxfLoopEdgeCountExpected = -1;
        m_dxfLoopEdgeCountSeen = false;
        m_dxfPolylineVertexCountExpected = -1;
        m_dxfPolylineVertexCountSeen = false;
        m_dxfBoundaryHandleCountSeen = false;
        m_boundaryHandleCount = 0;
        looplist.push_back(nextLoop);
        loop = std::move(nextLoop);
        pline = std::move(nextPolyline);
        ispol = (loopType & 2) != 0;
        break;
    }
    case 93:
        if (pline) {
            if (m_dxfPolylineVertexCountSeen)
                return false;
            const int count = reader->getInt32();
            if (!isValidCount(count, kMaxHatchItems)
                || pline->vertlist.size() > static_cast<std::size_t>(count)
                || !DRW::reserve(pline->vertlist, count))
                return false;
            pline->vertexnum = count;
            m_dxfPolylineVertexCountExpected = count;
            m_dxfPolylineVertexCountSeen = true;
        } else if (loop) {
            if (m_dxfLoopEdgeCountSeen)
                return false;
            const int count = reader->getInt32();
            if (!isValidCount(count, kMaxHatchItems))
                return false;
            if (loop->objlist.size() > static_cast<std::size_t>(count)
                || !DRW::reserve(loop->objlist, count))
                return false;
            loop->numedges = count;
            m_dxfLoopEdgeCountExpected = count;
            m_dxfLoopEdgeCountSeen = true;
        }
        break;
    case 98: { // seed-point count; coords follow as group-10/20 pairs
        if (!validateCurrentBoundaryPathDxf() || !validateCurrentPatternLineDxf())
            return false;
        if (m_dxfSeedPointCountSeen)
            return false;
        const int count = reader->getInt32();
        if (!isValidCount(count, kMaxHatchItems)
            || seedPoints.size() > static_cast<std::size_t>(count)
            || !DRW::reserve(seedPoints, count))
            return false;
        clearEntities();
        m_dxfSeedPointsExpected = count;
        m_dxfSeedPointCountSeen = true;
        break;
    }
    case 450:
        if (!noteDxfGradientField(DxfGradient450))
            return false;
        isGradient = reader->getInt32();
        break;
    case 451:
        if (!noteDxfGradientField(DxfGradient451))
            return false;
        gradReserved = reader->getInt32();
        break;
    case 452:
        if (!noteDxfGradientField(DxfGradient452))
            return false;
        singleColor = reader->getInt32();
        break;
    case 453: {
        const std::uint16_t field = static_cast<std::uint16_t>(
            DxfGradient453);
        if ((m_dxfGradientFieldsSeen & field) != 0u)
            return false;
        const int n = reader->getInt32();
        if (!isValidCount(n, kMaxHatchItems)
            || gradColors.size() > static_cast<std::size_t>(n)
            || !DRW::reserve(gradColors, n))
            return false;
        m_dxfGradientColorCountExpected = n;
        m_dxfGradientFieldsSeen = static_cast<std::uint16_t>(
            m_dxfGradientFieldsSeen | field);
        break;
    }
    case 460:
        if (!noteDxfGradientField(DxfGradient460))
            return false;
        gradAngle = reader->getDouble();
        break;
    case 461:
        if (!noteDxfGradientField(DxfGradient461))
            return false;
        gradShift = reader->getDouble();
        break;
    case 462:
        if (!noteDxfGradientField(DxfGradient462))
            return false;
        gradTint = reader->getDouble();
        break;
    case 463: {
        if (m_dxfGradientColorCountExpected >= 0
            && gradColors.size() >= static_cast<std::size_t>(m_dxfGradientColorCountExpected))
            return false;
        if (gradColors.size() >= static_cast<std::size_t>(kMaxHatchItems))
            return false;
        const std::size_t required = gradColors.size() + 1u;
        if (!DRW::reserve(gradColors, static_cast<int>(required)))
            return false;
        DRW_Hatch::GradientStop stop;
        stop.value = reader->getDouble();
        gradColors.push_back(stop);
        m_dxfGradientFieldsSeen = static_cast<std::uint16_t>(
            m_dxfGradientFieldsSeen | DxfGradient463);
        break;
    }
    case 421:
        if (!gradColors.empty()) {
            const int rgb = reader->getInt32();
            if (rgb < 0 || rgb > 0x00FFFFFF)
                return false;
            gradColors.back().rgb = rgb;
            gradColors.back().colorMethod = 0xC2u;
        }
        break;
    case 63:
        if (!gradColors.empty()) {
            const int colorIndex = reader->getInt32();
            if (colorIndex < 0 || colorIndex > 256)
                return false;
            gradColors.back().aciColor = colorIndex;
            gradColors.back().colorMethod = colorIndex == 0 ? 0xC1u
                : colorIndex == 256 ? 0xC0u : 0xC3u;
        } else {
            return DRW_Point::parseCode(code, reader);
        }
        break;
    case 432:
        if (gradColors.empty())
            return false;
        if (!replaceDxfRetainedStringField(
                reader, gradColors.back().m_dxfRetainedColorNameBytes,
                gradColors.back().colorName, reader->getUtf8String()))
            return false;
        break;
    case 433:
        if (gradColors.empty())
            return false;
        if (!replaceDxfRetainedStringField(
                reader, gradColors.back().m_dxfRetainedColorBookNameBytes,
                gradColors.back().colorBookName, reader->getUtf8String()))
            return false;
        break;
    case 470:
        // Preserve the existing last-value-wins behavior for this retained
        // text field. The Autodesk contract establishes presence when group
        // 450 is present, but does not define duplicate handling; rejecting a
        // later 470 would also bypass the transactional retained-text budget
        // replacement path used by this parser.
        m_dxfGradientFieldsSeen = static_cast<std::uint16_t>(
            m_dxfGradientFieldsSeen | DxfGradient470);
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedGradientNameBytes, gradName,
                reader->getUtf8String()))
            return false;
        break;
    default:
        return DRW_Point::parseCode(code, reader);
    }

    commitCoordinateTransition();
    return true;
    }
    catch (...) {
        return false;
    }
}

bool DRW_Hatch::validateCurrentSplineDxf() const {
    if (!spline)
        return true;
    if (m_dxfSplineControlXCount != spline->controllist.size()
        || m_dxfSplineControlYCount != spline->controllist.size()
        || m_dxfSplineFitXCount != spline->fitlist.size()
        || m_dxfSplineFitYCount != spline->fitlist.size())
        return false;
    if (m_dxfSplineKnotCountExpected >= 0
        && spline->knotslist.size()
            != static_cast<std::size_t>(m_dxfSplineKnotCountExpected))
        return false;
    if (m_dxfSplineControlCountExpected >= 0
        && spline->controllist.size()
            != static_cast<std::size_t>(m_dxfSplineControlCountExpected))
        return false;
    if (m_dxfSplineFitCountExpected >= 0
        && spline->fitlist.size()
            != static_cast<std::size_t>(m_dxfSplineFitCountExpected))
        return false;
    // This is called only at an edge/path boundary, after legitimately
    // interleaved control points, weights, knots and optional fit data have
    // arrived. Reuse the complete spline layout/finite-value checks, including
    // rejection of nonempty partial weight arrays. HATCH group 42 can be
    // omitted even for rational edges: all missing weights then mean 1.
    return spline->validateHatchBoundaryDxf()
        && ((spline->flags & 0x4) != 0 || spline->weightlist.empty());
}

bool DRW_Hatch::validateCurrentPatternLineDxf() const {
    if (patternLines.empty() || m_dxfPatternDashCountExpected < 0)
        return true;
    return patternLines.back().dashList.size()
        == static_cast<std::size_t>(m_dxfPatternDashCountExpected);
}

bool DRW_Hatch::validateCurrentBoundaryPathDxf() const {
    if (m_boundaryHandleCount != 0 || m_dxfPendingCoordinateGroup != 0
        || !validateCurrentSplineDxf())
        return false;
    if (!loop)
        return true;
    if (ispol) {
        std::shared_ptr<DRW_LWPolyline> polyline = pline;
        if (!polyline && loop->objlist.size() == 1)
            polyline = std::dynamic_pointer_cast<DRW_LWPolyline>(loop->objlist.front());
        if (!polyline)
            return false;
        return !m_dxfPolylineVertexCountSeen
            || polyline->vertlist.size()
                == static_cast<std::size_t>(m_dxfPolylineVertexCountExpected);
    }
    return !m_dxfLoopEdgeCountSeen
        || loop->objlist.size()
            == static_cast<std::size_t>(m_dxfLoopEdgeCountExpected);
}

bool DRW_Hatch::validateDxf() const {
    // DXF HATCH/MPolygon stores only the OCS elevation in group 30. The
    // elevation point's group-10 X and group-20 Y components are fixed at
    // zero; boundary and seed-point group-10/20 pairs are handled separately
    // as two-dimensional OCS coordinates above.
    if (m_dxfPendingCoordinateGroup != 0
        || basePoint.x != 0.0 || basePoint.y != 0.0
        || !std::isfinite(basePoint.z)
        || !std::isfinite(extPoint.x) || !std::isfinite(extPoint.y)
        || !std::isfinite(extPoint.z)
        || (extPoint.x == 0.0 && extPoint.y == 0.0 && extPoint.z == 0.0))
        return false;
    if (!validateCurrentBoundaryPathDxf()
        || !validateCurrentPatternLineDxf())
        return false;
    for (const GradientStop& stop : gradColors) {
        if (stop.rgb < -1 || stop.rgb > 0x00FFFFFF
            || stop.aciColor < 0 || stop.aciColor > 256)
            return false;
    }
    // DWG stores gradient companions even when the fill flag is clear. DXF
    // permits those companion groups with a zero stop count, but cannot carry
    // color stops under a disabled gradient. Refuse rather than silently drop
    // those stops; callers can retry after explicitly resolving them.
    if (isGradient == 0 && !gradColors.empty())
        return false;
    if (m_dxfLoopCountExpected >= 0
        && looplist.size() != static_cast<std::size_t>(m_dxfLoopCountExpected))
        return false;
    if (m_dxfPatternLineCountExpected >= 0
        && patternLines.size()
            != static_cast<std::size_t>(m_dxfPatternLineCountExpected))
        return false;
    if (m_dxfGradientColorCountExpected >= 0
        && gradColors.size()
            != static_cast<std::size_t>(m_dxfGradientColorCountExpected))
        return false;
    if (m_dxfGradientFieldsSeen != 0u) {
        const std::uint16_t requiredGradientGroups = static_cast<std::uint16_t>(
            DxfGradient450 | DxfGradient451 | DxfGradient452 | DxfGradient453
            | DxfGradient460 | DxfGradient461 | DxfGradient462
            | DxfGradient470);
        const auto hasGradientField = [this](DxfGradientField field) {
            return (m_dxfGradientFieldsSeen
                    & static_cast<std::uint16_t>(field)) != 0u;
        };
        if (!hasGradientField(DxfGradient450)
            || (m_dxfGradientFieldsSeen & requiredGradientGroups)
                != requiredGradientGroups)
            return false;
        if (isGradient == 0) {
            // Autodesk says the remaining companion values are present but
            // ignored for a solid hatch. The color count is the exception:
            // it must be zero and no per-stop 463 records may follow.
            if (m_dxfGradientColorCountExpected != 0
                || !gradColors.empty()
                || hasGradientField(DxfGradient463))
                return false;
        } else if (isGradient == 1) {
            if (gradReserved != 0 || (singleColor != 0 && singleColor != 1)
                || m_dxfGradientColorCountExpected != 2
                || gradColors.size() != 2u
                || gradColors[0].value != 0.0
                || gradColors[1].value != 1.0
                || !std::isfinite(gradAngle) || !std::isfinite(gradShift)
                || !std::isfinite(gradTint)
                || (singleColor == 1
                    && (gradTint < 0.0 || gradTint > 1.0)))
                return false;
        } else {
            return false;
        }
    }
    return m_dxfSeedPointsExpected < 0
        || seedPoints.size() == static_cast<std::size_t>(m_dxfSeedPointsExpected);
}
