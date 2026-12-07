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

using drw_detail::countFitsObjectBody;
using drw_detail::currentObjectDwgBit;
using drw_detail::hasDwgHandleReferenceRole;
using drw_detail::makeObjectSubrecordRange;
using drw_detail::makeRefW;
using drw_detail::objectBodyFitsSize;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readBoundedObjectHandle;
using drw_detail::readCmColorWithinBounds;
using drw_detail::readRawCharWithinBody;
using drw_detail::readSBitShortWithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;
using drw_detail::validTableStyleValueDataType;
using drw_detail::validTableStyleValueUnitType;

namespace {

bool validCellStyleMapCellStyle(
    DRW::Version version, const DRW_TableStyleCellStyle& style) noexcept;

constexpr std::uint32_t kMaxTableStyleItems = 100000;

bool readObjectHandleRefWithRoleTransactional(
    dwgBuffer *hdlBuf, std::uint32_t& value, std::uint8_t expectedRole,
    std::uint64_t endBit = std::numeric_limits<std::uint64_t>::max()) {
    if (hdlBuf == nullptr || !hdlBuf->isGood())
        return false;
    dwgBuffer probe = hdlBuf->forkIndependent();
    dwgHandle parsed;
    if (!readBoundedObjectHandle(probe, 0, false, parsed, endBit))
        return false;
    if (!hasDwgHandleReferenceRole(parsed, expectedRole))
        return false;
    value = parsed.ref;
    *hdlBuf = probe;
    return true;
}

bool validTableStyleDwgUnitType(DRW::Version version,
                                std::int32_t value) noexcept {
    // ODA §20.4.99 enumerates the serialized R2007+ DWG values. Autodesk's
    // AcValue::UnitType API additionally defines Currency, Percentage, and
    // AngleNotTransformed, but that API enum does not prove those values occur
    // in this DWG field. Keep the wire reader and writer fail-closed until a
    // producer-backed DWG witness establishes an extension.
    return version >= DRW::AC1021
        && (value == 0 || value == 1 || value == 2
            || value == 4 || value == 8);
}

bool readTableStyleContentFormat(DRW::Version version, dwgBuffer *buf,
                                 dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                                 std::uint32_t bodySize,
                                 std::uint32_t stringSize,
                                 DRW_TableStyleContentFormat& format,
                                 std::vector<DRW_DwgSubrecordRange> *ranges = nullptr,
                                 std::uint64_t handleEndBit =
                                     std::numeric_limits<std::uint64_t>::max(),
                                 bool legacyCellStyleMap = false) {
    const std::uint64_t startBit = currentObjectDwgBit(buf);
    dwgBuffer *textBuf = strBuf ? strBuf : buf;
    const auto readLong = [buf, version, bodySize](std::uint32_t& value) {
        std::int32_t parsed = 0;
        if (!readBitLongWithinBody(buf, version, bodySize, parsed))
            return false;
        value = static_cast<std::uint32_t>(parsed);
        return true;
    };
    const auto readInt = [buf, version, bodySize](int& value) {
        std::int32_t parsed = 0;
        if (!readBitLongWithinBody(buf, version, bodySize, parsed))
            return false;
        value = parsed;
        return true;
    };
    const auto readDouble = [buf, version, bodySize](double& value) {
        return readBitDoubleWithinBody(buf, version, bodySize, value)
            && std::isfinite(value);
    };
    // TABLESTYLE row colors are the true-color CMC form even in AC1015.
    // This is a type-specific exception; ordinary AC1015 CMC fields remain
    // index-only and must continue using the file version.
    const DRW::Version colorVersion =
        version < DRW::AC1018 ? DRW::AC1018 : version;
    const auto readColor = [buf, textBuf, colorVersion, bodySize,
                            stringSize](int& value,
                                        DRW_TableStyleCmcColor& cmc) {
        std::uint32_t parsed = 0;
        std::int32_t rgb = -1;
        bool hasRgb = false;
        UTF8STRING name, bookName;
        std::uint8_t method = 0, flags = 0;
        std::uint16_t reservedIndex = 0;
        std::uint32_t packedDwgColor = 0u;
        if (!readCmColorWithinBounds(buf, textBuf, colorVersion, bodySize,
                                     stringSize, parsed, &rgb, &name,
                                     &bookName, &hasRgb, &method, &flags,
                                     &reservedIndex, &packedDwgColor))
            return false;
        value = static_cast<int>(parsed);
        cmc.m_rgb = hasRgb ? rgb : -1;
        cmc.m_name = std::move(name);
        cmc.m_bookName = std::move(bookName);
        cmc.m_method = method;
        cmc.m_flags = flags;
        cmc.m_reservedIndex = reservedIndex;
        if (method == dwgColor::NONE)
            cmc.setRawDwgPackedValue(packedDwgColor);
        return true;
    };
    if (!readLong(format.m_propertyOverrideFlags)
        || (format.m_propertyOverrideFlags & ~std::uint32_t{0x7FFFFu}) != 0u
        || !readLong(format.m_propertyFlags)
        || (format.m_propertyFlags & ~std::uint32_t{0x100u}) != 0u
        || !readInt(format.m_valueDataType)
        || !(legacyCellStyleMap
                ? format.m_valueDataType == 4
                : validTableStyleValueDataType(version, format.m_valueDataType))
        || !readInt(format.m_valueUnitType)
        || !(legacyCellStyleMap
                ? format.m_valueUnitType == 0
                : validTableStyleDwgUnitType(version, format.m_valueUnitType)))
        return false;
    if (!readVariableTextWithinBounds(buf, textBuf, version, bodySize,
                                      stringSize, format.m_valueFormatString))
        return false;
    if (!readDouble(format.m_rotation)
        || !readDouble(format.m_blockScale)
        || !readInt(format.m_cellAlignment)
        || format.m_cellAlignment < 1 || format.m_cellAlignment > 9
        || !readColor(format.m_contentColor, format.m_contentColorCmc))
        return false;
    if (hdlBuf != nullptr) {
        const std::uint64_t handleStartBit = currentObjectDwgBit(hdlBuf);
        const bool handleRead = readObjectHandleRefWithRoleTransactional(
            hdlBuf, format.m_textStyleHandle, DRW::DwgHardPointer,
            handleEndBit);
        if (ranges != nullptr) {
            ranges->push_back(makeObjectSubrecordRange(
                "table-style-handle-text-style", handleStartBit,
                currentObjectDwgBit(hdlBuf), version, 1u, handleRead));
        }
        if (!handleRead)
            return false;
    }
    if (!readDouble(format.m_textHeight))
        return false;
    const bool good = buf->isGood() && textBuf->isGood()
        && (!hdlBuf || hdlBuf->isGood())
        && objectBodyFitsSize(currentObjectDwgBit(buf), bodySize)
        && objectBodyFitsSize(currentObjectDwgBit(textBuf), stringSize);
    if (ranges != nullptr) {
        ranges->push_back(makeObjectSubrecordRange(
            "table-style-content-format", startBit, currentObjectDwgBit(buf),
            version, 1, good));
    }
    return good;
}

bool readTableStyleCellStyle(DRW::Version version, dwgBuffer *buf,
                             dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                             std::uint32_t bodySize,
                             std::uint32_t stringSize,
                             DRW_TableStyleCellStyle& style,
                             std::vector<DRW_DwgSubrecordRange> *ranges = nullptr,
                             std::uint64_t handleEndBit =
                                 std::numeric_limits<std::uint64_t>::max(),
                             bool legacyCellStyleMap = false) {
    const std::uint64_t startBit = currentObjectDwgBit(buf);
    const auto readLong = [buf, version, bodySize](std::uint32_t& value) {
        std::int32_t parsed = 0;
        if (!readBitLongWithinBody(buf, version, bodySize, parsed))
            return false;
        value = static_cast<std::uint32_t>(parsed);
        return true;
    };
    const auto readInt = [buf, version, bodySize](int& value) {
        std::int32_t parsed = 0;
        if (!readBitLongWithinBody(buf, version, bodySize, parsed))
            return false;
        value = parsed;
        return true;
    };
    const auto readShort = [buf, version, bodySize](int& value) {
        std::int32_t parsed = 0;
        if (!readBitShortWithinBody(buf, version, bodySize, parsed))
            return false;
        value = parsed;
        return true;
    };
    const auto readDouble = [buf, version, bodySize](double& value) {
        return readBitDoubleWithinBody(buf, version, bodySize, value)
            && std::isfinite(value);
    };
    // The separately checked legacy CELLSTYLEMAP backsave profile carries
    // the later packed CMC form; ordinary legacy objects keep their own form.
    const DRW::Version colorVersion = legacyCellStyleMap && version < DRW::AC1018
        ? DRW::AC1018 : version;
    const auto readColor = [buf, strBuf, colorVersion, bodySize, stringSize](
            int& value, DRW_TableStyleCmcColor& cmc) {
        std::uint32_t parsed = 0;
        std::int32_t rgb = -1;
        bool hasRgb = false;
        UTF8STRING name, bookName;
        std::uint8_t method = 0, flags = 0;
        std::uint16_t reservedIndex = 0;
        std::uint32_t packedDwgColor = 0u;
        if (!readCmColorWithinBounds(buf, strBuf ? strBuf : buf, colorVersion,
                                     bodySize, stringSize, parsed, &rgb,
                                     &name, &bookName, &hasRgb, &method,
                                     &flags, &reservedIndex,
                                     &packedDwgColor))
            return false;
        value = static_cast<int>(parsed);
        cmc.m_rgb = hasRgb ? rgb : -1;
        cmc.m_name = std::move(name);
        cmc.m_bookName = std::move(bookName);
        cmc.m_method = method;
        cmc.m_flags = flags;
        cmc.m_reservedIndex = reservedIndex;
        if (method == dwgColor::NONE)
            cmc.setRawDwgPackedValue(packedDwgColor);
        return true;
    };
    std::int32_t parsedType = 0;
    std::int32_t parsedHasData = 0;
    if (!readBitLongWithinBody(buf, version, bodySize, parsedType)
        || parsedType < 1 || parsedType > 5
        || !readBitShortWithinBody(buf, version, bodySize, parsedHasData)
        || parsedHasData < 0 || parsedHasData > 1) {
        DRW_DBG("TABLESTYLE cell-style type/data header invalid\n");
        return false;
    }
    style.m_type = parsedType;
    style.m_hasData = parsedHasData != 0;
    if (!style.m_hasData) {
        const bool good = buf->isGood()
            && (!strBuf || strBuf->isGood())
            && (!hdlBuf || hdlBuf->isGood())
            && objectBodyFitsSize(currentObjectDwgBit(buf), bodySize)
            && (!strBuf || objectBodyFitsSize(currentObjectDwgBit(strBuf),
                                              stringSize));
        if (ranges != nullptr) {
            ranges->push_back(makeObjectSubrecordRange(
                "table-style-cell-style", startBit, currentObjectDwgBit(buf),
                version, 0, good));
        }
        return good;
    }

    if (!readLong(style.m_propertyOverrideFlags)
        || (style.m_propertyOverrideFlags & ~std::uint32_t{0x7FFFFu}) != 0u
        || !readLong(style.m_mergeFlags)
        || (style.m_mergeFlags & ~std::uint32_t{0x18000u}) != 0u
        || !readColor(style.m_backgroundColor,
                      style.m_backgroundColorCmc)
        || !readLong(style.m_contentLayout)
        || (style.m_contentLayout & ~std::uint32_t{0x7u}) != 0u) {
        DRW_DBG("TABLESTYLE cell-style data header invalid\n");
        return false;
    }
    if (!readTableStyleContentFormat(version, buf, strBuf, hdlBuf,
                                     bodySize, stringSize,
                                     style.m_contentFormat, ranges,
                                     handleEndBit, legacyCellStyleMap)) {
        DRW_DBG("TABLESTYLE cell-style content format invalid\n");
        return false;
    }

    if (!readShort(style.m_marginOverrideFlags)
        || style.m_marginOverrideFlags < 0
        || (style.m_marginOverrideFlags & ~0x1) != 0) {
        DRW_DBG("TABLESTYLE cell-style margin flags invalid\n");
        return false;
    }
    if (style.m_marginOverrideFlags != 0) {
        if (!readDouble(style.m_verticalMargin)
            || !readDouble(style.m_horizontalMargin)
            || !readDouble(style.m_bottomMargin)
            || !readDouble(style.m_rightMargin)
            || !readDouble(style.m_marginHorizontalSpacing)
            || !readDouble(style.m_marginVerticalSpacing)) {
            DRW_DBG("TABLESTYLE cell-style margins invalid\n");
            return false;
        }
    }

    std::int32_t parsedBorderCount = 0;
    if (!readBitLongWithinBody(buf, version, bodySize, parsedBorderCount)
        || parsedBorderCount < 0
        || parsedBorderCount > 6) {
        if (ranges != nullptr) {
            ranges->push_back(makeObjectSubrecordRange(
                "table-style-cell-style", startBit, currentObjectDwgBit(buf),
                version, parsedBorderCount < 0 ? 0
                                               : static_cast<std::uint32_t>(parsedBorderCount),
                false));
        }
        return false;
    }
    const std::uint32_t borderCount = static_cast<std::uint32_t>(parsedBorderCount);
    style.m_borders.clear();
    if (!DRW::reserve(style.m_borders, static_cast<int>(borderCount)))
        return false;
    for (std::uint32_t i = 0; i < borderCount; ++i) {
        DRW_TableStyleBorder border;
        if (!readInt(border.m_edgeFlags)
            || (static_cast<std::uint32_t>(border.m_edgeFlags)
                & ~std::uint32_t{0x3Fu}) != 0u)
            return false;
        if (border.m_edgeFlags != 0) {
            if (!readInt(border.m_propertyOverrideFlags)
                || (static_cast<std::uint32_t>(border.m_propertyOverrideFlags)
                    & ~std::uint32_t{0x3Fu}) != 0u
                || !readInt(border.m_borderType)
                || !readColor(border.m_color, border.m_colorCmc)
                || !readInt(border.m_lineWeight)) {
                DRW_DBG("TABLESTYLE cell-style border data invalid\n");
                return false;
            }
            if (hdlBuf != nullptr) {
                const std::uint64_t handleStartBit =
                    currentObjectDwgBit(hdlBuf);
                const bool handleRead =
                    readObjectHandleRefWithRoleTransactional(
                        hdlBuf, border.m_lineTypeHandle,
                        DRW::DwgHardPointer, handleEndBit);
                if (ranges != nullptr) {
                    const UTF8STRING rangeName =
                        "table-style-handle-border-line-type["
                        + std::to_string(i) + "]";
                    ranges->push_back(makeObjectSubrecordRange(
                        rangeName.c_str(), handleStartBit,
                        currentObjectDwgBit(hdlBuf), version, 1u, handleRead));
                }
                if (!handleRead) {
                    DRW_DBG("TABLESTYLE cell-style border handle invalid\n");
                    return false;
                }
            }
            if (!readInt(border.m_visible)
                || !readDouble(border.m_doubleLineSpacing)) {
                DRW_DBG("TABLESTYLE cell-style border data invalid\n");
                return false;
            }
            if (((border.m_propertyOverrideFlags & 0x1) != 0
                 && (border.m_borderType < 1 || border.m_borderType > 2))
                || ((border.m_propertyOverrideFlags & 0x10) != 0
                    && (border.m_visible < 0 || border.m_visible > 1))) {
                DRW_DBG("TABLESTYLE cell-style border enum invalid\n");
                return false;
            }
        }
        style.m_borders.push_back(border);
    }

    const bool good = buf->isGood() && (!strBuf || strBuf->isGood())
        && (!hdlBuf || hdlBuf->isGood())
        && objectBodyFitsSize(currentObjectDwgBit(buf), bodySize)
        && (!strBuf || objectBodyFitsSize(currentObjectDwgBit(strBuf),
                                          stringSize));
    if (ranges != nullptr) {
        ranges->push_back(makeObjectSubrecordRange(
            "table-style-cell-style", startBit, currentObjectDwgBit(buf),
            version, borderCount, good));
    }
    return good;
}

bool readLegacyTableStyleRowStyle(DRW::Version version, dwgBuffer *buf,
                                  dwgBuffer *strBuf, dwgBuffer *hdlBuf,
                                  std::uint32_t bodySize,
                                  std::uint32_t stringSize,
                                  DRW_TableStyleRowStyle& rowStyle,
                                  std::uint64_t handleEndBit =
                                      std::numeric_limits<std::uint64_t>::max()) {
    dwgBuffer *textBuf = strBuf ? strBuf : buf;
    const auto readShort = [buf, version, bodySize](int& value) {
        std::int32_t parsed = 0;
        if (!readBitShortWithinBody(buf, version, bodySize, parsed))
            return false;
        value = parsed;
        return true;
    };
    const auto readLineWeight = [buf, version, bodySize](int& value) {
        std::int32_t parsed = 0;
        if (!readSBitShortWithinBody(buf, version, bodySize, parsed))
            return false;
        value = parsed;
        return true;
    };
    const auto readDouble = [buf, version, bodySize](double& value) {
        return readBitDoubleWithinBody(buf, version, bodySize, value)
            && std::isfinite(value);
    };
    // TABLESTYLE row colors use the full CMC form even in AC1015. This is a
    // type-specific exception; ordinary AC1015 CMC fields remain index-only.
    const DRW::Version colorVersion =
        version < DRW::AC1018 ? DRW::AC1018 : version;
    const auto readColor = [buf, textBuf, colorVersion, bodySize,
                            stringSize](int& value,
                                        DRW_TableStyleCmcColor& cmc) {
        std::uint32_t parsed = 0;
        std::int32_t rgb = -1;
        bool hasRgb = false;
        UTF8STRING name, bookName;
        std::uint8_t method = 0, flags = 0;
        std::uint16_t reservedIndex = 0;
        std::uint32_t packedDwgColor = 0u;
        if (!readCmColorWithinBounds(buf, textBuf, colorVersion, bodySize,
                                     stringSize, parsed, &rgb, &name,
                                     &bookName, &hasRgb, &method, &flags,
                                     &reservedIndex, &packedDwgColor))
            return false;
        value = static_cast<int>(parsed);
        cmc.m_rgb = hasRgb ? rgb : -1;
        cmc.m_name = std::move(name);
        cmc.m_bookName = std::move(bookName);
        cmc.m_method = method;
        cmc.m_flags = flags;
        cmc.m_reservedIndex = reservedIndex;
        if (method == dwgColor::NONE)
            cmc.setRawDwgPackedValue(packedDwgColor);
        return true;
    };
    if (hdlBuf != nullptr
        && !readObjectHandleRefWithRoleTransactional(
            hdlBuf, rowStyle.m_textStyleHandle, DRW::DwgHardPointer,
            handleEndBit))
        return false;
    if (!readDouble(rowStyle.m_textHeight)
        || !readShort(rowStyle.m_textAlignment)
        || !readColor(rowStyle.m_textColor, rowStyle.m_textColorCmc)
        || !readColor(rowStyle.m_fillColor, rowStyle.m_fillColorCmc))
        return false;
    bool hasBackgroundColor = false;
    if (!readBitWithinBody(buf, version, bodySize, hasBackgroundColor))
        return false;
    rowStyle.m_hasBackgroundColor = hasBackgroundColor;

    rowStyle.m_borders.clear();
    rowStyle.m_borders.reserve(6);
    for (int i = 0; i < 6; ++i) {
        DRW_TableStyleBorder border;
        border.m_edgeFlags = 1 << i;
        // Preserve signed DXF lineweight sentinels (for example, ByBlock -2)
        // from the 16-bit DWG slot. Other legacy TABLESTYLE BS fields remain
        // unsigned bit shorts.
        if (!readLineWeight(border.m_lineWeight)
            || !readBitWithinBody(buf, version, bodySize, hasBackgroundColor)
            || !readColor(border.m_color, border.m_colorCmc))
            return false;
        border.m_visible = hasBackgroundColor;
        rowStyle.m_borders.push_back(border);
    }

    if (version > DRW::AC1018) {
        std::int32_t valueDataType = 0;
        std::int32_t valueUnitType = 0;
        if (!readBitLongWithinBody(buf, version, bodySize, valueDataType)
            || !validTableStyleValueDataType(version, valueDataType)
            || !readBitLongWithinBody(buf, version, bodySize, valueUnitType)
            || !validTableStyleDwgUnitType(version, valueUnitType))
            return false;
        rowStyle.m_valueDataType = valueDataType;
        rowStyle.m_valueUnitType = valueUnitType;
        if (!readVariableTextWithinBounds(buf, textBuf, version, bodySize,
                                          stringSize,
                                          rowStyle.m_valueFormatString))
            return false;
    }

    return buf->isGood() && textBuf->isGood() && (!hdlBuf || hdlBuf->isGood())
        && objectBodyFitsSize(currentObjectDwgBit(buf), bodySize)
        && objectBodyFitsSize(currentObjectDwgBit(textBuf), stringSize);
}

bool readTableStyleCellStyleHandles(
    dwgBuffer *buf, DRW_TableStyleCellStyle& style,
    std::uint64_t handleEndBit =
        std::numeric_limits<std::uint64_t>::max()) {
    if (buf == nullptr || !style.m_hasData)
        return buf != nullptr && buf->isGood();

    if (!readObjectHandleRefWithRoleTransactional(
            buf, style.m_contentFormat.m_textStyleHandle,
            DRW::DwgHardPointer, handleEndBit))
        return false;
    for (DRW_TableStyleBorder& border : style.m_borders) {
        if (border.m_edgeFlags != 0
            && !readObjectHandleRefWithRoleTransactional(
                buf, border.m_lineTypeHandle, DRW::DwgHardPointer,
                handleEndBit))
            return false;
    }
    return buf->isGood();
}

} // namespace

bool DRW_TableStyle::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    bool nestedHandled = false;
    if (!parseDxfR24NestedStyle(code, reader, nestedHandled))
        return false;
    if (nestedHandled)
        return true;
    constexpr std::uint16_t kDescription = 1u << 0;
    constexpr std::uint16_t kFlowDirection = 1u << 1;
    constexpr std::uint16_t kFlags = 1u << 2;
    constexpr std::uint16_t kHorizontalMargin = 1u << 3;
    constexpr std::uint16_t kVerticalMargin = 1u << 4;
    constexpr std::uint16_t kTitleSuppressed = 1u << 5;
    constexpr std::uint16_t kHeaderSuppressed = 1u << 6;
    constexpr std::uint16_t kClassVersion = 1u << 7;
    constexpr std::uint16_t kTextStyleName = 1u << 0;
    constexpr std::uint16_t kTextHeight = 1u << 1;
    constexpr std::uint16_t kTextAlignment = 1u << 2;
    constexpr std::uint16_t kTextColor = 1u << 3;
    constexpr std::uint16_t kFillColor = 1u << 4;
    constexpr std::uint16_t kBackgroundEnabled = 1u << 5;
    static constexpr std::uint16_t kValueDataType = 1u << 6;
    static constexpr std::uint16_t kValueUnitType = 1u << 7;
    static constexpr std::uint16_t kRequiredRowFields = kTextStyleName | kTextHeight
        | kTextAlignment | kTextColor | kFillColor | kBackgroundEnabled;
    const auto rowComplete = [](
            const DRW_TableStyleRowStyle& row) {
        const bool hasDataType = (row.m_dxfFieldsPresent & kValueDataType) != 0;
        const bool hasUnitType = (row.m_dxfFieldsPresent & kValueUnitType) != 0;
        return (row.m_dxfFieldsPresent & kRequiredRowFields)
                == kRequiredRowFields
            && hasDataType == hasUnitType;
    };
    const auto markCoreField = [this](std::uint16_t field) {
        if ((m_dxfCoreFieldsPresent & field) != 0u) {
            m_dxfNestedRowsValid = false;
            return false;
        }
        m_dxfCoreFieldsPresent |= field;
        return true;
    };
    const DRW::Version dxfVersion =
        static_cast<DRW::Version>(reader->getVersion());
    const auto activeRow = [this]() -> DRW_TableStyleRowStyle* {
        if (m_dxfCurrentRowStyle < 0
            || static_cast<std::size_t>(m_dxfCurrentRowStyle)
                   >= m_rowStyles.size())
            return nullptr;
        return &m_rowStyles[static_cast<std::size_t>(m_dxfCurrentRowStyle)];
    };
    if (code != 420 && code != 430 && code != 431)
        m_dxfColorTarget = DxfColorTarget::None;

    switch (code) {
    case 3: {
        std::string rawDescription = reader->getRawValue();
        std::string description = reader->getUtf8String();
        if (!markCoreField(kDescription))
            break;
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTableStyleNameBytes, m_name,
                std::move(description)))
            return false;
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTableStyleOriginalNameBytes,
                m_dxfOriginalName, m_name)
            || !replaceDxfRetainedStringField(
                reader, m_dxfRetainedTableStyleRawNameBytes,
                m_dxfOriginalNameRaw, std::move(rawDescription)))
            return false;
        m_dxfHasDescriptionBaseline = true;
        m_dxfSawTableStyleBody = true;
        break;
    }
    case 7: {
        if (!m_dxfSawTableStyleBody || !m_dxfSawTableStyleHeader)
            return DRW_TableEntry::parseCode(code, reader);
        if (const DRW_TableStyleRowStyle* previous = activeRow();
            previous != nullptr && !rowComplete(*previous))
            m_dxfNestedRowsValid = false;
        if (m_rowStyles.size() >= 3u) {
            m_dxfNestedRowsValid = false;
            m_dxfCurrentRowStyle = -1;
            break;
        }
        DRW_TableStyleRowStyle row;
        row.m_borders.resize(6u);
        for (std::size_t index = 0; index < row.m_borders.size(); ++index)
            row.m_borders[index].m_edgeFlags = 1 << index;
        m_rowStyles.push_back(std::move(row));
        m_dxfCurrentRowStyle = static_cast<int>(m_rowStyles.size() - 1u);
        DRW_TableStyleRowStyle& current = m_rowStyles.back();
        if (!replaceDxfRetainedStringField(
                reader, current.m_dxfRetainedTextStyleNameBytes,
                current.m_textStyleName, reader->getUtf8String()))
            return false;
        current.m_dxfFieldsPresent |= kTextStyleName;
        m_dxfColorTarget = DxfColorTarget::None;
        break;
    }
    case 70: {
        const int value = reader->getInt32();
        m_dxfSawTableStyleBody = true;
        if (!markCoreField(kFlowDirection) || (value != 0 && value != 1)) {
            m_dxfNestedRowsValid = false;
            break;
        }
        m_flowDirection = value;
        break;
    }
    case 71: {
        const int value = reader->getInt32();
        m_dxfSawTableStyleBody = true;
        if (!markCoreField(kFlags))
            break;
        m_flags = value;
        break;
    }
    case 40: {
        const double value = reader->getDouble();
        m_dxfSawTableStyleBody = true;
        if (!markCoreField(kHorizontalMargin) || !std::isfinite(value)) {
            m_dxfNestedRowsValid = false;
            break;
        }
        m_horizontalCellMargin = value;
        break;
    }
    case 41: {
        const double value = reader->getDouble();
        m_dxfSawTableStyleBody = true;
        if (!markCoreField(kVerticalMargin) || !std::isfinite(value)) {
            m_dxfNestedRowsValid = false;
            break;
        }
        m_verticalCellMargin = value;
        break;
    }
    case 280: {
        const int value = reader->getInt32();
        // The first group 280 is the class version. The later group 280 is
        // the title-suppression flag, after the scalar table-style fields.
        if (m_dxfSawTableStyleBody) {
            if (!markCoreField(kTitleSuppressed)
                || (value != 0 && value != 1)) {
                m_dxfNestedRowsValid = false;
                break;
            }
            m_titleSuppressed = value != 0;
        } else if (!markCoreField(kClassVersion) || value != 0) {
            // Autodesk documents 0 as the TABLESTYLE class version. Keep an
            // unknown/future value in raw DXF, but don't project it as known.
            m_dxfNestedRowsValid = false;
        }
        break;
    }
    case 281: {
        const int value = reader->getInt32();
        if (!markCoreField(kHeaderSuppressed) || (value != 0 && value != 1)) {
            m_dxfNestedRowsValid = false;
            break;
        }
        m_headerSuppressed = value != 0;
        m_dxfSawTableStyleBody = true;
        m_dxfSawTableStyleHeader = true;
        break;
    }
    case 140: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row == nullptr)
            return DRW_TableEntry::parseCode(code, reader);
        const double value = reader->getDouble();
        if (!std::isfinite(value)
            || (row->m_dxfFieldsPresent & kTextHeight) != 0u) {
            m_dxfNestedRowsValid = false;
            break;
        }
        row->m_textHeight = value;
        row->m_dxfFieldsPresent |= kTextHeight;
        break;
    }
    case 170: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row == nullptr)
            return DRW_TableEntry::parseCode(code, reader);
        if ((row->m_dxfFieldsPresent & kTextAlignment) != 0u) {
            m_dxfNestedRowsValid = false;
            break;
        }
        row->m_textAlignment = reader->getInt32();
        row->m_dxfFieldsPresent |= kTextAlignment;
        break;
    }
    case 62:
    case 63: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row == nullptr)
            return DRW_TableEntry::parseCode(code, reader);
        const std::uint16_t field = code == 62 ? kTextColor : kFillColor;
        if ((row->m_dxfFieldsPresent & field) != 0u) {
            m_dxfNestedRowsValid = false;
            break;
        }
        if (code == 62) {
            row->m_textColor = reader->getInt32();
            m_dxfColorTarget = DxfColorTarget::Text;
        } else {
            row->m_fillColor = reader->getInt32();
            m_dxfColorTarget = DxfColorTarget::Fill;
        }
        row->m_dxfFieldsPresent |= field;
        break;
    }
    case 283: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row == nullptr)
            return DRW_TableEntry::parseCode(code, reader);
        const int value = reader->getInt32();
        if ((row->m_dxfFieldsPresent & kBackgroundEnabled) != 0u
            || (value != 0 && value != 1)) {
            m_dxfNestedRowsValid = false;
            break;
        }
        row->m_hasBackgroundColor = value != 0;
        row->m_dxfFieldsPresent |= kBackgroundEnabled;
        break;
    }
    case 90:
    case 91: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row == nullptr)
            return DRW_TableEntry::parseCode(code, reader);
        const std::uint16_t field = code == 90 ? kValueDataType : kValueUnitType;
        if ((row->m_dxfFieldsPresent & field) != 0u) {
            m_dxfNestedRowsValid = false;
            break;
        }
        const int value = reader->getInt32();
        if (code == 90) {
            if (!validTableStyleValueDataType(dxfVersion, value)) {
                m_dxfNestedRowsValid = false;
                break;
            }
            row->m_valueDataType = value;
        } else {
            if (!validTableStyleValueUnitType(dxfVersion, value)) {
                m_dxfNestedRowsValid = false;
                break;
            }
            row->m_valueUnitType = value;
        }
        row->m_dxfFieldsPresent |= field;
        break;
    }
    case 420:
    case 430:
    case 431: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row == nullptr || m_dxfColorTarget == DxfColorTarget::None) {
            m_dxfNestedRowsValid = false;
            break;
        }
        DRW_TableStyleCmcColor* color = nullptr;
        if (m_dxfColorTarget == DxfColorTarget::Text)
            color = &row->m_textColorCmc;
        else if (m_dxfColorTarget == DxfColorTarget::Fill)
            color = &row->m_fillColorCmc;
        else if (m_dxfColorTarget == DxfColorTarget::Border
                 && m_dxfCurrentBorder >= 0
                 && static_cast<std::size_t>(m_dxfCurrentBorder)
                        < row->m_borders.size())
            color = &row->m_borders[
                static_cast<std::size_t>(m_dxfCurrentBorder)].m_colorCmc;
        if (color == nullptr) {
            m_dxfNestedRowsValid = false;
            break;
        }
        if (code == 420) {
            const int value = reader->getInt32();
            if (value < 0 || value > 0xFFFFFF || color->m_rgb >= 0) {
                m_dxfNestedRowsValid = false;
                break;
            }
            color->m_rgb = value;
            break;
        }
        std::size_t& ownerBytes = code == 430
            ? color->m_dxfRetainedNameBytes
            : color->m_dxfRetainedBookNameBytes;
        std::string& destination = code == 430
            ? color->m_name : color->m_bookName;
        bool& fieldPresent = code == 430
            ? color->m_dxfNamePresent : color->m_dxfBookNamePresent;
        if (fieldPresent) {
            m_dxfNestedRowsValid = false;
            break;
        }
        if (!replaceDxfRetainedStringField(
                reader, ownerBytes, destination, reader->getUtf8String()))
            return false;
        fieldPresent = true;
        break;
    }
    default: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row != nullptr && code >= 274 && code <= 279) {
            const std::size_t index = static_cast<std::size_t>(code - 274);
            const std::uint8_t mask = static_cast<std::uint8_t>(1u << index);
            if ((row->m_dxfLineWeightMask & mask) != 0u) {
                m_dxfNestedRowsValid = false;
                break;
            }
            row->m_borders[index].m_lineWeight = reader->getInt32();
            row->m_dxfLineWeightMask |= mask;
            break;
        }
        if (row != nullptr && code >= 284 && code <= 289) {
            const std::size_t index = static_cast<std::size_t>(code - 284);
            const std::uint8_t mask = static_cast<std::uint8_t>(1u << index);
            const int value = reader->getInt32();
            if ((row->m_dxfVisibilityMask & mask) != 0u
                || (value != 0 && value != 1)) {
                m_dxfNestedRowsValid = false;
                break;
            }
            row->m_borders[index].m_visible = value;
            row->m_dxfVisibilityMask |= mask;
            break;
        }
        if (row != nullptr && code >= 64 && code <= 69) {
            const std::size_t index = static_cast<std::size_t>(code - 64);
            const std::uint8_t mask = static_cast<std::uint8_t>(1u << index);
            if ((row->m_dxfBorderColorMask & mask) != 0u) {
                m_dxfNestedRowsValid = false;
                break;
            }
            row->m_borders[index].m_color = reader->getInt32();
            row->m_dxfBorderColorMask |= mask;
            m_dxfCurrentBorder = static_cast<int>(index);
            m_dxfColorTarget = DxfColorTarget::Border;
            break;
        }
        if (code != 420 && code != 430 && code != 431)
            m_dxfCurrentBorder = -1;
        return DRW_TableEntry::parseCode(code, reader);
    }
    }
    return true;
}

bool DRW_TableStyle::finalizeDxfNestedStyles() noexcept {
    if (m_dxfR24NestedStylesSeen) {
        if (!m_dxfR24NestedStylesValid || !m_dxfR24NestedStylesComplete
            || m_dxfR24Section != DxfR24Section::None
            || m_dxfR24StyleCount != 4u || m_cellStyles.size() != 3u
            || !m_rowStyles.empty()
            || m_dxfR24SourceVersion < DRW::AC1024
            || m_tableCellStyle.m_id != 4
            || m_tableCellStyle.m_styleClass != 2
            || m_tableCellStyle.m_name != "Table"
            || m_cellStyles[0].m_id != 1
            || m_cellStyles[0].m_styleClass != 1
            || m_cellStyles[0].m_name != "_TITLE"
            || m_cellStyles[1].m_id != 2
            || m_cellStyles[1].m_styleClass != 1
            || m_cellStyles[1].m_name != "_HEADER"
            || m_cellStyles[2].m_id != 3
            || m_cellStyles[2].m_styleClass != 2
            || m_cellStyles[2].m_name != "_DATA")
            return false;
        if (!m_tableCellStyle.m_hasData
            || !validCellStyleMapCellStyle(m_dxfR24SourceVersion,
                                           m_tableCellStyle))
            return false;
        for (const DRW_TableStyleCellStyle& style : m_cellStyles) {
            if (!style.m_hasData
                || !validCellStyleMapCellStyle(m_dxfR24SourceVersion,
                                               style))
                return false;
        }
        return true;
    }
    if (!m_dxfNestedRowsValid)
        return false;
    constexpr std::uint16_t kRequired = (1u << 0) | (1u << 1) | (1u << 2)
        | (1u << 3) | (1u << 4) | (1u << 5);
    constexpr std::uint16_t kValueDataType = 1u << 6;
    constexpr std::uint16_t kValueUnitType = 1u << 7;
    for (const DRW_TableStyleRowStyle& row : m_rowStyles) {
        const bool hasDataType = (row.m_dxfFieldsPresent & kValueDataType) != 0u;
        const bool hasUnitType = (row.m_dxfFieldsPresent & kValueUnitType) != 0u;
        if ((row.m_dxfFieldsPresent & kRequired) != kRequired
            || hasDataType != hasUnitType)
            return false;
    }
    return true;
}

bool DRW_TableStyle::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    DRW_DBG("\n***************************** parsing TableStyle *****************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuff = *buf;
    dwgBuffer bodyStringBuff = sBuff;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuff : buf;
    dwgBuffer *bodySBuf = version > DRW::AC1018 ? &bodyStringBuff : sBuf;

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuff, objSize, bodyEnd, stringEnd))
        return fail();

    // The body cursor reaches the inline handle stream for R2000/R2004;
    // R2007+ uses the separate absolute objSize boundary.
    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *hBuf, handleEndBit))
        return fail();
    if (version > DRW::AC1018) {
        seekObjectHandleStream(version, hBuf, objSize);
        if (!this->readDwgObjectCommonHandles(version, hBuf, &parentHandle, &reactorHandles, &xDictHandle)) {
            return fail();
        }
    }

    m_rowStyles.clear();
    m_cellStyles.clear();

    if (version > DRW::AC1021) {
        std::uint8_t ignoredClassVersion = 0;
        UTF8STRING parsedName;
        std::int32_t ignoredValue1 = 0;
        std::int32_t ignoredValue2 = 0;
        if (!readRawCharWithinBody(bodyBuf, version, bodyEnd,
                                   ignoredClassVersion)
            || !readVariableTextWithinBounds(bodyBuf, bodySBuf, version,
                                             bodyEnd, stringEnd, parsedName)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      ignoredValue1)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                      ignoredValue2))
        {
            DRW_DBG("TABLESTYLE R24 prefix incomplete\n");
            return fail();
        }
        const std::uint64_t tableCellOwnerStartBit = currentObjectDwgBit(hBuf);
        dwgHandle unknownHandle;
        if (!readDwgObjectHandleWithinFrame(version, *hBuf, false, unknownHandle)
            || unknownHandle.code != DRW::DwgHardOwnership) {
            DRW_DBG("TABLESTYLE R24 owner handle incomplete\n");
            return fail();
        }
        m_subrecordRanges.push_back(makeObjectSubrecordRange(
            "table-style-handle-table-cell-style-owner",
            tableCellOwnerStartBit, currentObjectDwgBit(hBuf), version, 1u,
            true));
        DRW_TableStyleCellStyle parsedTableCellStyle;
        const std::uint64_t tableCellRecordStartBit =
            currentObjectDwgBit(bodyBuf);
        if (!readTableStyleCellStyle(version, bodyBuf, bodySBuf, hBuf,
                                     bodyEnd, stringEnd,
                                     parsedTableCellStyle,
                                     &m_subrecordRanges, handleEndBit)) {
            DRW_DBG("TABLESTYLE table cell style parse incomplete\n");
            return fail();
        }
        const std::uint64_t tableCellIdStartBit =
            currentObjectDwgBit(bodyBuf);
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                   parsedTableCellStyle.m_id)
            || (parsedTableCellStyle.m_id < 1
                || (parsedTableCellStyle.m_id > 4
                    && parsedTableCellStyle.m_id < 101))) {
            DRW_DBG("TABLESTYLE R24 table identity invalid\n");
            return fail();
        }
        m_subrecordRanges.push_back(makeObjectSubrecordRange(
            "table-style-body-table-cell-id", tableCellIdStartBit,
            currentObjectDwgBit(bodyBuf), version,
            static_cast<std::uint32_t>(parsedTableCellStyle.m_id), true));
        const std::uint64_t tableCellClassStartBit =
            currentObjectDwgBit(bodyBuf);
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                   parsedTableCellStyle.m_styleClass)
            || (parsedTableCellStyle.m_styleClass != 1
                && parsedTableCellStyle.m_styleClass != 2)) {
            DRW_DBG("TABLESTYLE R24 table identity invalid\n");
            return fail();
        }
        m_subrecordRanges.push_back(makeObjectSubrecordRange(
            "table-style-body-table-cell-class", tableCellClassStartBit,
            currentObjectDwgBit(bodyBuf), version,
            static_cast<std::uint32_t>(parsedTableCellStyle.m_styleClass),
            true));
        const std::uint64_t tableCellNameStartBit =
            currentObjectDwgBit(bodySBuf);
        if (!readVariableTextWithinBounds(
                bodyBuf, bodySBuf, version, bodyEnd, stringEnd,
                parsedTableCellStyle.m_name)) {
            DRW_DBG("TABLESTYLE R24 table identity invalid\n");
            return fail();
        }
        m_subrecordRanges.push_back(makeObjectSubrecordRange(
            "table-style-string-table-cell-name", tableCellNameStartBit,
            currentObjectDwgBit(bodySBuf), version, 1u, true));
        m_subrecordRanges.push_back(makeObjectSubrecordRange(
            "table-style-body-table-cell-record", tableCellRecordStartBit,
            currentObjectDwgBit(bodyBuf), version,
            static_cast<std::uint32_t>(parsedTableCellStyle.m_id), true));

        std::int32_t declaredCellStyleCount = 0;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                   declaredCellStyleCount)
            || !countFitsObjectBody(bodyBuf, version, bodyEnd,
                                    declaredCellStyleCount, 2)
            || !bodySBuf->isGood() || !hBuf->isGood()
            || static_cast<std::uint32_t>(declaredCellStyleCount)
                > kMaxTableStyleItems) {
            DRW_DBG("TABLESTYLE cell style count invalid\n");
            return fail();
        }
        const std::uint32_t cellStyleCount =
            static_cast<std::uint32_t>(declaredCellStyleCount);
        std::vector<DRW_TableStyleCellStyle> parsedCellStyles;
        if (!DRW::reserve(parsedCellStyles, static_cast<int>(cellStyleCount)))
            return fail();
        for (std::uint32_t i = 0; i < cellStyleCount; ++i) {
            const std::uint64_t cellRecordStartBit =
                currentObjectDwgBit(bodyBuf);
            std::int32_t ignoredStyleIndex = 0;
            if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                       ignoredStyleIndex)) {
                DRW_DBG("TABLESTYLE custom cell-style index incomplete\n");
                return fail();
            }
            m_subrecordRanges.push_back(makeObjectSubrecordRange(
                "table-style-body-cell-index", cellRecordStartBit,
                currentObjectDwgBit(bodyBuf), version,
                ignoredStyleIndex < 0 ? 0u
                    : static_cast<std::uint32_t>(ignoredStyleIndex), true));
            DRW_TableStyleCellStyle style;
            if (!readTableStyleCellStyle(version, bodyBuf, bodySBuf, hBuf,
                                         bodyEnd, stringEnd,
                                         style, &m_subrecordRanges,
                                         handleEndBit)) {
                DRW_DBG("TABLESTYLE custom cell style parse incomplete\n");
                return fail();
            }
            const std::uint64_t cellIdStartBit =
                currentObjectDwgBit(bodyBuf);
            if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                       style.m_id)
                || (style.m_id < 1
                    || (style.m_id > 4 && style.m_id < 101))) {
                DRW_DBG("TABLESTYLE repeated cell-style identity invalid id/class=");
                DRW_DBG(style.m_id); DRW_DBG("/");
                DRW_DBG(style.m_styleClass); DRW_DBG("\n");
                return fail();
            }
            m_subrecordRanges.push_back(makeObjectSubrecordRange(
                "table-style-body-cell-id", cellIdStartBit,
                currentObjectDwgBit(bodyBuf), version,
                static_cast<std::uint32_t>(style.m_id), true));
            const std::uint64_t cellClassStartBit =
                currentObjectDwgBit(bodyBuf);
            if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                                       style.m_styleClass)
                // The ODA profile documents classes 1/2, but existing R24
                // input contains 0. Preserve it as an observed raw value
                // without assigning it data/label semantics.
                || style.m_styleClass < 0 || style.m_styleClass > 2) {
                DRW_DBG("TABLESTYLE repeated cell-style identity invalid id/class=");
                DRW_DBG(style.m_id); DRW_DBG("/");
                DRW_DBG(style.m_styleClass); DRW_DBG("\n");
                return fail();
            }
            m_subrecordRanges.push_back(makeObjectSubrecordRange(
                "table-style-body-cell-class", cellClassStartBit,
                currentObjectDwgBit(bodyBuf), version,
                static_cast<std::uint32_t>(style.m_styleClass), true));
            const std::uint64_t cellNameStartBit =
                currentObjectDwgBit(bodySBuf);
            if (!readVariableTextWithinBounds(
                    bodyBuf, bodySBuf, version, bodyEnd, stringEnd,
                    style.m_name)) {
                DRW_DBG("TABLESTYLE repeated cell-style name invalid id/class/index/stringBit/end=");
                DRW_DBG(style.m_id); DRW_DBG("/");
                DRW_DBG(style.m_styleClass); DRW_DBG("/");
                DRW_DBG(ignoredStyleIndex); DRW_DBG("/");
                DRW_DBG(static_cast<unsigned long long>(
                    currentObjectDwgBit(bodySBuf))); DRW_DBG("/");
                DRW_DBG(stringEnd); DRW_DBG("\n");
                return fail();
            }
            m_subrecordRanges.push_back(makeObjectSubrecordRange(
                "table-style-string-cell-name", cellNameStartBit,
                currentObjectDwgBit(bodySBuf), version, 1u, true));
            if (ignoredStyleIndex != style.m_id) {
                DRW_DBG("TABLESTYLE R24 style index does not match style ID\n");
                return fail();
            }
            m_subrecordRanges.push_back(makeObjectSubrecordRange(
                "table-style-body-repeated-cell-record", cellRecordStartBit,
                currentObjectDwgBit(bodyBuf), version,
                static_cast<std::uint32_t>(style.m_id), true));
            parsedCellStyles.push_back(std::move(style));
        }

        const std::uint64_t bodyBitOffset =
            bodyBuf->getPosition() * 8u + bodyBuf->getBitPos();
        if (!bodyBuf->isGood() || !bodySBuf->isGood() || !hBuf->isGood()
            || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
            || !objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd)) {
            DRW_DBG("TABLESTYLE R24 object bounds mismatch\n");
            return fail();
        }
        m_name = std::move(parsedName);
        m_r24PrefixPresent = true;
        m_r24ClassVersion = ignoredClassVersion;
        m_r24UnknownValue1 = ignoredValue1;
        m_r24UnknownValue2 = ignoredValue2;
        m_unknownHandle = unknownHandle.ref;
        m_tableCellStyle = std::move(parsedTableCellStyle);
        m_cellStyles = std::move(parsedCellStyles);
        DRW_DBG("table style name: "); DRW_DBG(m_name.c_str()); DRW_DBG("\n");
        return true;
    }

    UTF8STRING parsedName;
    if (!readVariableTextWithinBounds(bodyBuf, bodySBuf, version, bodyEnd,
                                      stringEnd, parsedName))
        return fail();
    if (version <= DRW::AC1021) {
        std::int32_t parsedFlowDirection = 0;
        std::int32_t parsedFlags = 0;
        double parsedHorizontalCellMargin = 0.0;
        double parsedVerticalCellMargin = 0.0;
        bool parsedTitleSuppressed = false;
        bool parsedHeaderSuppressed = false;
        if (!readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                    parsedFlowDirection)
            || !readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedFlags)
            || !readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                        parsedHorizontalCellMargin)
            || !std::isfinite(parsedHorizontalCellMargin)
            || !readBitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                        parsedVerticalCellMargin)
            || !std::isfinite(parsedVerticalCellMargin)
            || !readBitWithinBody(bodyBuf, version, bodyEnd,
                                  parsedTitleSuppressed)
            || !readBitWithinBody(bodyBuf, version, bodyEnd,
                                  parsedHeaderSuppressed))
            return fail();
        if (!DRW::reserve(m_rowStyles, 3))
            return fail();
        for (int i = 0; i < 3; ++i) {
            DRW_TableStyleRowStyle rowStyle;
            if (!readLegacyTableStyleRowStyle(
                    version, bodyBuf, bodySBuf,
                    version > DRW::AC1018 ? hBuf : nullptr,
                    bodyEnd, stringEnd, rowStyle, handleEndBit)) {
                DRW_DBG("TABLESTYLE row style parse incomplete\n");
                return fail();
            }
            m_rowStyles.push_back(rowStyle);
        }

        m_flowDirection = parsedFlowDirection;
        m_flags = parsedFlags;
        m_horizontalCellMargin = parsedHorizontalCellMargin;
        m_verticalCellMargin = parsedVerticalCellMargin;
        m_titleSuppressed = parsedTitleSuppressed;
        m_headerSuppressed = parsedHeaderSuppressed;

        if (version <= DRW::AC1018) {
            if (!this->readDwgObjectCommonHandles(version, bodyBuf, &parentHandle, &reactorHandles, &xDictHandle)) {
                return fail();
            }
            for (DRW_TableStyleRowStyle& rowStyle : m_rowStyles) {
                dwgHandle textStyleHandle;
                if (!readDwgObjectHandleWithinFrame(version, *bodyBuf, false, textStyleHandle))
                    return fail();
                if (!hasDwgHandleReferenceRole(
                        textStyleHandle, DRW::DwgHardPointer)) {
                    DRW_DBG("TABLESTYLE inline row text-style handle role mismatch\n");
                    return fail();
                }
                rowStyle.m_textStyleHandle = textStyleHandle.ref;
            }
        }
    }

    const bool splitBodyFits = version <= DRW::AC1018
        || (objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(bodySBuf), stringEnd));
    if (!bodyBuf->isGood() || !bodySBuf->isGood()
        || (hBuf != nullptr && !hBuf->isGood())
        || !splitBodyFits) {
        return fail();
    }
    m_name = std::move(parsedName);
    DRW_DBG("table style name: "); DRW_DBG(m_name.c_str()); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

namespace {

std::uint8_t tableStyleCmcCanonicalMethod(
    int color, const DRW_TableStyleCmcColor& cmc) noexcept {
    if (cmc.m_rgb >= 0)
        return dwgColor::RGB;
    if (color == 256)
        return dwgColor::BYLAYER;
    if (color == 0)
        return dwgColor::BYBLOCK;
    if (color >= 1 && color <= 255)
        return dwgColor::ACIS;
    return 0;
}

bool tableStyleCmcValid(int color,
                        const DRW_TableStyleCmcColor& cmc) noexcept {
    if (color < 0 || color > 256 || cmc.m_rgb < -1
        || cmc.m_rgb > 0x00FFFFFF
        || (cmc.m_rgb >= 0 && color != 256)
        || cmc.m_reservedIndex != 0)
        return false;
    const std::uint8_t canonical = tableStyleCmcCanonicalMethod(color, cmc);
    if (canonical == 0)
        return false;
    const std::uint8_t nameFlags = static_cast<std::uint8_t>(
        (cmc.m_name.empty() ? 0u : 1u)
        | (cmc.m_bookName.empty() ? 0u : 2u));
    if (cmc.m_method == dwgColor::NONE) {
        return color == 256 && cmc.m_flags == nameFlags
            && cmc.hasRawDwgPackedValue()
            && (cmc.rawDwgPackedValue() >> 24u) == dwgColor::NONE;
    }
    if (cmc.m_method == 0)
        return cmc.m_flags == 0;
    return cmc.m_method == canonical && cmc.m_flags == nameFlags;
}

void putTableStyleCmcColor(DRW::Version version, dwgBufferW& body,
                           dwgBufferW* stringBuffer, int color,
                           const DRW_TableStyleCmcColor& cmc) {
    const DRW::Version colorVersion =
        version < DRW::AC1018 ? DRW::AC1018 : version;
    if (cmc.m_method == dwgColor::NONE) {
        // Preserve the complete method-tagged word. ODA §2.11 describes the
        // CMC slots but does not define 0xC8 semantics; do not reinterpret it.
        const std::uint32_t packed = cmc.rawDwgPackedValue();
        std::int32_t packedAsSigned = 0;
        static_assert(sizeof(packedAsSigned) == sizeof(packed));
        std::memcpy(&packedAsSigned, &packed, sizeof(packedAsSigned));
        body.putBitShort(cmc.m_reservedIndex);
        body.putBitLong(packedAsSigned);
        body.putRawChar8(cmc.m_flags);
        dwgBufferW* names = stringBuffer ? stringBuffer : &body;
        if ((cmc.m_flags & 1u) != 0u)
            names->putVariableText(colorVersion, cmc.m_name);
        if ((cmc.m_flags & 2u) != 0u)
            names->putVariableText(colorVersion, cmc.m_bookName);
        return;
    }
    const std::uint8_t method = cmc.m_method != 0
        ? cmc.m_method : tableStyleCmcCanonicalMethod(color, cmc);
    body.putCmColor(colorVersion, method,
                    static_cast<std::uint16_t>(color), cmc.m_rgb,
                    cmc.m_name, cmc.m_bookName, stringBuffer);
}

bool validCellStyleMapIdentity(DRW::Version version,
                               const DRW_TableStyleCellStyle& style) noexcept {
    const bool validId = style.m_id == 1 || style.m_id == 2
        || style.m_id == 3
        || (version >= DRW::AC1024 && style.m_id == 4)
        || style.m_id >= 101;
    return validId && style.m_styleClass >= 0 && style.m_styleClass <= 2;
}

bool validCellStyleMapContentFormat(
        DRW::Version version,
        const DRW_TableStyleContentFormat& format) noexcept {
    return (format.m_propertyOverrideFlags & ~std::uint32_t{0x7FFFFu}) == 0u
        && (format.m_propertyFlags & ~std::uint32_t{0x100u}) == 0u
        && (format.m_propertyFlags
            & ~format.m_propertyOverrideFlags) == 0u
        && validTableStyleValueDataType(version, format.m_valueDataType)
        && validTableStyleDwgUnitType(version, format.m_valueUnitType)
        && std::isfinite(format.m_rotation)
        && std::isfinite(format.m_blockScale)
        && format.m_cellAlignment >= 1 && format.m_cellAlignment <= 9
        && tableStyleCmcValid(format.m_contentColor,
                              format.m_contentColorCmc)
        && std::isfinite(format.m_textHeight);
}

bool emptyCellStyleColor(const DRW_TableStyleCmcColor& color) noexcept {
    return color.m_rgb == -1 && color.m_name.empty()
        && color.m_bookName.empty() && color.m_method == 0u
        && color.m_flags == 0u && color.m_reservedIndex == 0u;
}

bool emptyCellStyleFormat(const DRW_TableStyleContentFormat& format) noexcept {
    return format.m_propertyOverrideFlags == 0u && format.m_propertyFlags == 0u
        && format.m_valueDataType == 0 && format.m_valueUnitType == 0
        && format.m_valueFormatString.empty() && format.m_rotation == 0.0
        && format.m_blockScale == 1.0 && format.m_cellAlignment == 0
        && format.m_contentColor == 0 && emptyCellStyleColor(format.m_contentColorCmc)
        && format.m_textStyleHandle == 0u && format.m_textHeight == 0.0;
}

bool emptyCellStyleMargins(const DRW_TableStyleCellStyle& style) noexcept {
    return style.m_verticalMargin == 0.0 && style.m_horizontalMargin == 0.0
        && style.m_bottomMargin == 0.0 && style.m_rightMargin == 0.0
        && style.m_marginHorizontalSpacing == 0.0
        && style.m_marginVerticalSpacing == 0.0;
}

bool emptyCellStyleBorder(const DRW_TableStyleBorder& border) noexcept {
    return border.m_propertyOverrideFlags == 0 && border.m_borderType == 0
        && border.m_color == 0 && emptyCellStyleColor(border.m_colorCmc)
        && border.m_lineWeight == 0 && border.m_lineTypeHandle == 0u
        && border.m_visible == 0 && border.m_doubleLineSpacing == 0.0;
}

bool validCellStyleMapCellStyle(
        DRW::Version version,
        const DRW_TableStyleCellStyle& style) noexcept {
    if (style.m_type < 1 || style.m_type > 5
        || !validCellStyleMapIdentity(version, style))
        return false;
    // ODA §20.4.101.4 omits these members when the corresponding presence
    // marker is clear. Refuse payload that would be lost on readback.
    if (!style.m_hasData)
        return style.m_propertyOverrideFlags == 0u && style.m_mergeFlags == 0u
            && style.m_backgroundColor == 0
            && emptyCellStyleColor(style.m_backgroundColorCmc)
            && style.m_contentLayout == 0u
            && emptyCellStyleFormat(style.m_contentFormat)
            && style.m_marginOverrideFlags == 0 && emptyCellStyleMargins(style)
            && style.m_borders.empty();
    if ((style.m_propertyOverrideFlags & ~std::uint32_t{0x7FFFFu}) != 0u
        || (style.m_mergeFlags & ~std::uint32_t{0x18000u}) != 0u
        || !tableStyleCmcValid(style.m_backgroundColor,
                               style.m_backgroundColorCmc)
        || (style.m_contentLayout & ~std::uint32_t{0x7u}) != 0u
        || !validCellStyleMapContentFormat(version, style.m_contentFormat)
        || style.m_marginOverrideFlags < 0
        || (style.m_marginOverrideFlags & ~0x1) != 0
        || style.m_borders.size() > 6u)
        return false;
    if (style.m_marginOverrideFlags == 0 && !emptyCellStyleMargins(style))
        return false;
    if (style.m_marginOverrideFlags != 0
        && (!std::isfinite(style.m_verticalMargin)
            || !std::isfinite(style.m_horizontalMargin)
            || !std::isfinite(style.m_bottomMargin)
            || !std::isfinite(style.m_rightMargin)
            || !std::isfinite(style.m_marginHorizontalSpacing)
            || !std::isfinite(style.m_marginVerticalSpacing)))
        return false;
    for (const DRW_TableStyleBorder& border : style.m_borders) {
        if ((static_cast<std::uint32_t>(border.m_edgeFlags)
                & ~std::uint32_t{0x3Fu}) != 0u)
            return false;
        if (border.m_edgeFlags == 0 && !emptyCellStyleBorder(border))
            return false;
        if (border.m_edgeFlags == 0)
            continue;
        if ((static_cast<std::uint32_t>(border.m_propertyOverrideFlags)
                & ~std::uint32_t{0x3Fu}) != 0u
            || !tableStyleCmcValid(border.m_color, border.m_colorCmc)
            || !std::isfinite(border.m_doubleLineSpacing)
            || ((border.m_propertyOverrideFlags & 0x1) != 0
                && (border.m_borderType < 1 || border.m_borderType > 2))
            || ((border.m_propertyOverrideFlags & 0x10) != 0
                && (border.m_visible < 0 || border.m_visible > 1)))
            return false;
    }
    return true;
}

bool isR24TableStyleVersion(DRW::Version version) noexcept {
    // R24 TABLESTYLE field layout is specified for R2010 and later observed
    // unchanged in the AC1032 source profile. Keep this explicit so earlier
    // revisions cannot enter the R24 encoder accidentally.
    return version == DRW::AC1024 || version == DRW::AC1027
        || version == DRW::AC1032;
}

void putCellStyleMapContentFormat(
        DRW::Version version, dwgBufferW& body, dwgBufferW& stringBuffer,
        const DRW_TableStyleContentFormat& format) {
    body.putBitLong(static_cast<std::int32_t>(
        format.m_propertyOverrideFlags));
    body.putBitLong(static_cast<std::int32_t>(format.m_propertyFlags));
    body.putBitLong(format.m_valueDataType);
    body.putBitLong(format.m_valueUnitType);
    stringBuffer.putVariableText(version, format.m_valueFormatString);
    body.putBitDouble(format.m_rotation);
    body.putBitDouble(format.m_blockScale);
    body.putBitLong(format.m_cellAlignment);
    putTableStyleCmcColor(version, body, &stringBuffer,
                          format.m_contentColor,
                          format.m_contentColorCmc);
    body.putBitDouble(format.m_textHeight);
}

void putCellStyleMapCellStyle(DRW::Version version, dwgBufferW& body,
                              dwgBufferW& stringBuffer,
                              const DRW_TableStyleCellStyle& style) {
    body.putBitLong(style.m_type);
    body.putBitShort(style.m_hasData ? 1u : 0u);
    if (style.m_hasData) {
        body.putBitLong(static_cast<std::int32_t>(
            style.m_propertyOverrideFlags));
        body.putBitLong(static_cast<std::int32_t>(style.m_mergeFlags));
        putTableStyleCmcColor(version, body, &stringBuffer,
                              style.m_backgroundColor,
                              style.m_backgroundColorCmc);
        body.putBitLong(static_cast<std::int32_t>(style.m_contentLayout));
        putCellStyleMapContentFormat(version, body, stringBuffer,
                                     style.m_contentFormat);
        body.putBitShort(static_cast<std::uint16_t>(
            style.m_marginOverrideFlags));
        if (style.m_marginOverrideFlags != 0) {
            body.putBitDouble(style.m_verticalMargin);
            body.putBitDouble(style.m_horizontalMargin);
            body.putBitDouble(style.m_bottomMargin);
            body.putBitDouble(style.m_rightMargin);
            body.putBitDouble(style.m_marginHorizontalSpacing);
            body.putBitDouble(style.m_marginVerticalSpacing);
        }
        body.putBitLong(static_cast<std::int32_t>(style.m_borders.size()));
        for (const DRW_TableStyleBorder& border : style.m_borders) {
            body.putBitLong(border.m_edgeFlags);
            if (border.m_edgeFlags == 0)
                continue;
            body.putBitLong(border.m_propertyOverrideFlags);
            body.putBitLong(border.m_borderType);
            putTableStyleCmcColor(version, body, &stringBuffer,
                                  border.m_color, border.m_colorCmc);
            body.putBitLong(border.m_lineWeight);
            body.putBitLong(border.m_visible);
            body.putBitDouble(border.m_doubleLineSpacing);
        }
    }
    body.putBitLong(style.m_id);
    body.putBitLong(style.m_styleClass);
    stringBuffer.putVariableText(version, style.m_name);
}

} // namespace

bool DRW_TableStyle::validateDwgPayload(DRW::Version version) const {
    if (isR24TableStyleVersion(version)) {
        if (!m_r24PrefixPresent
            || reactorHandles.size() > dwgSafety::MaxReactorCount
            || extensionDictionaryFlag() > 1u || !m_rowStyles.empty()
            || m_cellStyles.size() != 3u
            || !validCellStyleMapCellStyle(version, m_tableCellStyle)
            || m_tableCellStyle.m_type != 5 || m_tableCellStyle.m_id != 4
            || m_tableCellStyle.m_styleClass < 0
            || m_tableCellStyle.m_styleClass > 2)
            return false;
        constexpr int expectedIds[] = {1, 2, 3};
        for (std::size_t index = 0u; index < m_cellStyles.size(); ++index) {
            const DRW_TableStyleCellStyle& style = m_cellStyles[index];
            if (!validCellStyleMapCellStyle(version, style)
                || style.m_type != 5 || style.m_id != expectedIds[index])
                return false;
        }
        return true;
    }
    // The legacy TABLESTYLE layout is stable through R2007. The R2010+
    // branch has a different body and is intentionally still preserved via
    // the validated raw carrier.
    if (version < DRW::AC1015 || version > DRW::AC1021
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1
        || m_rowStyles.size() != 3
        || !m_cellStyles.empty()
        || m_tableCellStyle.m_hasData)
        return false;

    const auto validBitShort = [](int value) {
        return value >= 0
            && value <= std::numeric_limits<std::uint16_t>::max();
    };
    const auto validSignedBitShort = [](int value) {
        return value >= std::numeric_limits<std::int16_t>::min()
            && value <= std::numeric_limits<std::uint16_t>::max();
    };
    const auto validFinite = [](double value) {
        return std::isfinite(value);
    };
    const auto validColor = [&validBitShort, version](
            int value, const DRW_TableStyleCmcColor& cmc) {
        return validBitShort(value)
            && !(version < DRW::AC1018
                 && cmc.m_method == dwgColor::NONE)
            && tableStyleCmcValid(value, cmc);
    };
    for (const DRW_TableStyleRowStyle& row : m_rowStyles) {
        if (!validFinite(row.m_textHeight)
            || !validBitShort(row.m_textAlignment)
            || !validColor(row.m_textColor, row.m_textColorCmc)
            || !validColor(row.m_fillColor, row.m_fillColorCmc)
            || row.m_borders.size() != 6)
            return false;
        if (version > DRW::AC1018
            && (!validFinite(row.m_textHeight)
                || !validTableStyleValueDataType(
                    version, row.m_valueDataType)
                || !validTableStyleDwgUnitType(
                    version, row.m_valueUnitType)
                || row.m_valueDataType < std::numeric_limits<std::int32_t>::min()
                || row.m_valueDataType > std::numeric_limits<std::int32_t>::max()
                || row.m_valueUnitType < std::numeric_limits<std::int32_t>::min()
                || row.m_valueUnitType > std::numeric_limits<std::int32_t>::max()))
            return false;
        for (const DRW_TableStyleBorder& border : row.m_borders) {
            if (!validSignedBitShort(border.m_lineWeight)
                || !validColor(border.m_color, border.m_colorCmc)
                || !validFinite(border.m_doubleLineSpacing))
                return false;
        }
    }
    if (!validBitShort(m_flowDirection) || !validBitShort(m_flags)
        || !validFinite(m_horizontalCellMargin)
        || !validFinite(m_verticalCellMargin))
        return false;
    return true;
}

bool DRW_TableStyle::encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf,
                               dwgBufferW *handleBuf) const {
    if (buf == nullptr || !validateDwgPayload(version))
        return false;

    dwgBufferW *stringBuffer = isR24TableStyleVersion(version)
        ? (strBuf != nullptr ? strBuf : buf)
        : (version > DRW::AC1018 && strBuf != nullptr ? strBuf : buf);
    dwgBufferW *handleBuffer = isR24TableStyleVersion(version)
        ? (handleBuf != nullptr ? handleBuf : buf)
        : (version > DRW::AC1014 && handleBuf != nullptr ? handleBuf : buf);

    try {
        // Preserve intentional stream aliases while keeping allocation
        // failures from publishing a partial TABLESTYLE body or handle list.
        dwgBufferW bodyStage = *buf;
        DwgBufferStage stringStageStorage;
        dwgBufferW *stringStage = &bodyStage;
        if (stringBuffer != buf) {
            stringStageStorage.emplace(*stringBuffer);
            stringStage = &*stringStageStorage;
        }
        DwgBufferStage handleStageStorage;
        dwgBufferW *handleStage = &bodyStage;
        if (handleBuffer == buf) {
            handleStage = &bodyStage;
        } else if (handleBuffer == stringBuffer) {
            handleStage = stringStage;
        } else {
            handleStageStorage.emplace(*handleBuffer);
            handleStage = &*handleStageStorage;
        }

        if (isR24TableStyleVersion(version)) {
            bodyStage.putRawChar8(m_r24ClassVersion);
            stringStage->putVariableText(version, m_name);
            bodyStage.putBitLong(m_r24UnknownValue1);
            bodyStage.putBitLong(m_r24UnknownValue2);
            putCellStyleMapCellStyle(version, bodyStage, *stringStage,
                                     m_tableCellStyle);
            bodyStage.putBitLong(static_cast<std::int32_t>(m_cellStyles.size()));
            for (const DRW_TableStyleCellStyle& style : m_cellStyles) {
                bodyStage.putBitLong(style.m_id);
                putCellStyleMapCellStyle(version, bodyStage, *stringStage,
                                         style);
            }
            putCommonObjectHandlePrefix(
                handleStage, static_cast<std::uint32_t>(parentHandle),
                static_cast<std::int32_t>(reactorHandles.size()),
                extensionDictionaryFlag(), &reactorHandles, xDictHandle);
            dwgHandle tableCellOwner = makeRefW(
                m_unknownHandle, DRW::DwgHardOwnership);
            // ODA 20.4.101.2 assigns this slot the hard-owner role even
            // when its reference is null; makeRefW otherwise uses code zero.
            if (m_unknownHandle == 0u)
                tableCellOwner.code = DRW::DwgHardOwnership;
            handleStage->putHandle(tableCellOwner);
            const auto writeCellStyleHandles = [handleStage](
                    const DRW_TableStyleCellStyle& style) {
                if (!style.m_hasData)
                    return;
                handleStage->putHandle(makeRefW(
                    style.m_contentFormat.m_textStyleHandle,
                    DRW::DwgHardPointer));
                for (const DRW_TableStyleBorder& border : style.m_borders) {
                    if (border.m_edgeFlags != 0)
                        handleStage->putHandle(makeRefW(
                            border.m_lineTypeHandle, DRW::DwgHardPointer));
                }
            };
            writeCellStyleHandles(m_tableCellStyle);
            for (const DRW_TableStyleCellStyle& style : m_cellStyles)
                writeCellStyleHandles(style);
        } else {
            stringStage->putVariableText(version, m_name);
            bodyStage.putBitShort(static_cast<std::uint16_t>(m_flowDirection));
            bodyStage.putBitShort(static_cast<std::uint16_t>(m_flags));
            bodyStage.putBitDouble(m_horizontalCellMargin);
            bodyStage.putBitDouble(m_verticalCellMargin);
            bodyStage.putBit(m_titleSuppressed ? 1 : 0);
            bodyStage.putBit(m_headerSuppressed ? 1 : 0);

            for (const DRW_TableStyleRowStyle& row : m_rowStyles) {
                bodyStage.putBitDouble(row.m_textHeight);
                bodyStage.putBitShort(
                    static_cast<std::uint16_t>(row.m_textAlignment));
                // TABLESTYLE row colors use the full CMC form even in AC1015.
                putTableStyleCmcColor(version, bodyStage, stringStage,
                                      row.m_textColor, row.m_textColorCmc);
                putTableStyleCmcColor(version, bodyStage, stringStage,
                                      row.m_fillColor, row.m_fillColorCmc);
                bodyStage.putBit(row.m_hasBackgroundColor ? 1 : 0);
                for (const DRW_TableStyleBorder& border : row.m_borders) {
                    bodyStage.putSBitShort(
                        static_cast<std::int16_t>(border.m_lineWeight));
                    bodyStage.putBit(border.m_visible != 0 ? 1 : 0);
                    putTableStyleCmcColor(version, bodyStage, stringStage,
                                          border.m_color, border.m_colorCmc);
                }
                if (version > DRW::AC1018) {
                    bodyStage.putBitLong(row.m_valueDataType);
                    bodyStage.putBitLong(row.m_valueUnitType);
                    stringStage->putVariableText(
                        version, row.m_valueFormatString);
                }
            }

            // AC1015/AC1018 keep this handle stream physically adjacent to
            // the body; AC1021 uses the shared R2007+ scratch stream.
            putCommonObjectHandlePrefix(
                handleStage, static_cast<std::uint32_t>(parentHandle),
                static_cast<std::int32_t>(reactorHandles.size()),
                extensionDictionaryFlag(), &reactorHandles, xDictHandle);
            for (const DRW_TableStyleRowStyle& row : m_rowStyles)
                handleStage->putHandle(makeRefW(
                    row.m_textStyleHandle, DRW::DwgHardPointer));
        }

        if (!bodyStage.isGood() || !stringStage->isGood()
            || !handleStage->isGood())
            return false;
        buf->swap(bodyStage);
        if (stringBuffer != buf)
            stringBuffer->swap(*stringStageStorage);
        if (handleBuffer != buf && handleBuffer != stringBuffer)
            handleBuffer->swap(*handleStageStorage);
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}

bool DRW_CellStyleMap::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    constexpr std::uint16_t kTableBegin = 1u << 0;
    constexpr std::uint16_t kTableType = 1u << 1;
    constexpr std::uint16_t kTableHasData = 1u << 2;
    constexpr std::uint16_t kTablePropertyFlags = 1u << 3;
    constexpr std::uint16_t kTableMergeFlags = 1u << 4;
    constexpr std::uint16_t kTableBackgroundColor = 1u << 5;
    constexpr std::uint16_t kTableContentLayout = 1u << 6;
    constexpr std::uint16_t kTableContentFormat = 1u << 7;
    constexpr std::uint16_t kTableMarginFlags = 1u << 8;
    constexpr std::uint16_t kTableBorderCount = 1u << 9;
    constexpr std::uint16_t kContentPropertyOverride = 1u << 0;
    constexpr std::uint16_t kContentPropertyFlags = 1u << 1;
    constexpr std::uint16_t kContentDataType = 1u << 2;
    constexpr std::uint16_t kContentUnitType = 1u << 3;
    constexpr std::uint16_t kContentValueFormat = 1u << 4;
    constexpr std::uint16_t kContentRotation = 1u << 5;
    constexpr std::uint16_t kContentBlockScale = 1u << 6;
    constexpr std::uint16_t kContentAlignment = 1u << 7;
    constexpr std::uint16_t kContentColor = 1u << 8;
    constexpr std::uint16_t kContentTextStyle = 1u << 9;
    constexpr std::uint16_t kContentTextHeight = 1u << 10;
    constexpr std::uint16_t kContentRequired = (1u << 11) - 1u;
    constexpr std::uint16_t kGridPropertyFlags = 1u << 0;
    constexpr std::uint16_t kGridBorderType = 1u << 1;
    constexpr std::uint16_t kGridColor = 1u << 2;
    constexpr std::uint16_t kGridLineWeight = 1u << 3;
    constexpr std::uint16_t kGridLineType = 1u << 4;
    constexpr std::uint16_t kGridVisible = 1u << 5;
    constexpr std::uint16_t kGridSpacing = 1u << 6;
    constexpr std::uint16_t kGridRequired = (1u << 7) - 1u;
    constexpr std::uint8_t kIdentityId = 1u << 0;
    constexpr std::uint8_t kIdentityClass = 1u << 1;
    constexpr std::uint8_t kIdentityName = 1u << 2;
    constexpr std::uint8_t kColorRgb = 1u << 0;
    constexpr std::uint8_t kColorName = 1u << 1;
    constexpr std::uint8_t kColorBookName = 1u << 2;
    constexpr std::uint8_t kColorKnown = kColorRgb | kColorName
        | kColorBookName;

    if (reader == nullptr)
        return false;
    // TextCodec::getVersion() is the wire/text compatibility tier (all modern
    // DXF is AC1021), not the declared source revision used by R24 style IDs.
    const DRW::Version sourceVersion = reader->hasSourceVersion()
        ? reader->getSourceVersion()
        : static_cast<DRW::Version>(reader->getVersion());
    const auto invalid = [this]() {
        m_dxfValid = false;
        return true;
    };
    const auto mark = [&invalid](auto& fields, auto field) {
        if ((fields & field) != 0u)
            return invalid();
        fields |= field;
        return true;
    };
    const auto styleAt = [this]() -> DRW_TableStyleCellStyle* {
        if (m_dxfCurrentStyle < 0
            || static_cast<std::size_t>(m_dxfCurrentStyle)
                >= m_cellStyles.size())
            return nullptr;
        return &m_cellStyles[static_cast<std::size_t>(m_dxfCurrentStyle)];
    };
    const auto borderAt = [&styleAt, this]() -> DRW_TableStyleBorder* {
        DRW_TableStyleCellStyle* style = styleAt();
        if (style == nullptr || m_dxfCurrentBorder < 0
            || static_cast<std::size_t>(m_dxfCurrentBorder)
                >= style->m_borders.size())
            return nullptr;
        return &style->m_borders[static_cast<std::size_t>(m_dxfCurrentBorder)];
    };
    const auto currentColor = [&]() -> DRW_TableStyleCmcColor* {
        DRW_TableStyleCellStyle* style = styleAt();
        if (style == nullptr)
            return nullptr;
        if (m_dxfColorTarget == DxfColorTarget::Background)
            return &style->m_backgroundColorCmc;
        if (m_dxfColorTarget == DxfColorTarget::Content)
            return &style->m_contentFormat.m_contentColorCmc;
        if (m_dxfColorTarget == DxfColorTarget::Border) {
            DRW_TableStyleBorder* border = borderAt();
            return border == nullptr ? nullptr : &border->m_colorCmc;
        }
        return nullptr;
    };
    const auto finishContent = [&]() {
        if (m_dxfContentFieldsPresent != kContentRequired)
            return invalid();
        m_dxfTableFieldsPresent |= kTableContentFormat;
        m_dxfSection = DxfSection::Table;
        m_dxfColorTarget = DxfColorTarget::None;
        return true;
    };
    const auto finishGrid = [&]() {
        if (m_dxfGridFieldsPresent != kGridRequired)
            return invalid();
        m_dxfSection = DxfSection::Table;
        m_dxfCurrentBorder = -1;
        m_dxfColorTarget = DxfColorTarget::None;
        return true;
    };

    if (code != 420 && code != 430 && code != 431) {
        m_dxfColorTarget = DxfColorTarget::None;
        m_dxfColorFieldsPresent = 0;
    }

    try {
        switch (code) {
        case 100: {
            const std::string_view subclass = reader->getStringView();
            if (subclass == "AcDbCellStyleMap") {
                if (m_dxfSawSubclass)
                    return invalid();
                m_dxfSawSubclass = true;
                return true;
            }
            if (m_dxfSawSubclass)
                return invalid();
            return DRW_TableEntry::parseCode(code, reader);
        }
        case 1: {
            const std::string_view marker = reader->getStringView();
            if (marker == "TABLEFORMAT_BEGIN") {
                DRW_TableStyleCellStyle* style = styleAt();
                if (!m_dxfSawSubclass || style == nullptr
                    || m_dxfSection != DxfSection::None
                    || m_dxfSawTableEnd)
                    return invalid();
                m_dxfSection = DxfSection::Table;
                return mark(m_dxfTableFieldsPresent, kTableBegin);
            }
            if (marker == "CONTENTFORMAT_BEGIN") {
                if (m_dxfSection != DxfSection::Table || styleAt() == nullptr
                    || !m_dxfSawContentMarker)
                    return invalid();
                m_dxfSawContentMarker = false;
                m_dxfContentFieldsPresent = 0;
                m_dxfSection = DxfSection::Content;
                return true;
            }
            if (marker == "CELLMARGIN_BEGIN") {
                DRW_TableStyleCellStyle* style = styleAt();
                if (m_dxfSection != DxfSection::Table || style == nullptr
                    || !m_dxfSawMarginMarker
                    || style->m_marginOverrideFlags == 0)
                    return invalid();
                m_dxfSawMarginMarker = false;
                m_dxfMarginsRead = 0;
                m_dxfSection = DxfSection::Margin;
                return true;
            }
            if (marker == "GRIDFORMAT_BEGIN") {
                DRW_TableStyleBorder* border = borderAt();
                if (m_dxfSection != DxfSection::Table || border == nullptr
                    || !m_dxfSawGridMarker || border->m_edgeFlags == 0)
                    return invalid();
                m_dxfSawGridMarker = false;
                m_dxfGridFieldsPresent = 0;
                m_dxfSection = DxfSection::Grid;
                return true;
            }
            if (marker == "CELLSTYLE_BEGIN") {
                if (m_dxfSection != DxfSection::None || !m_dxfSawTableEnd
                    || styleAt() == nullptr)
                    return invalid();
                m_dxfSawTableEnd = false;
                m_dxfIdentityFieldsPresent = 0;
                m_dxfSection = DxfSection::Identity;
                return true;
            }
            return invalid();
        }
        case 300: {
            const std::string_view marker = reader->getStringView();
            if (marker == "CELLSTYLE"
                && m_dxfSection == DxfSection::None) {
                if (!m_dxfSawSubclass || !m_dxfSawCount
                    || m_dxfSection != DxfSection::None
                    || m_dxfSawTableEnd
                    || m_cellStyles.size() >= m_dxfDeclaredCount
                    || m_dxfCompletedCount != m_cellStyles.size())
                    return invalid();
                m_cellStyles.emplace_back();
                m_dxfCurrentStyle = static_cast<int>(m_cellStyles.size() - 1u);
                m_dxfCurrentBorder = -1;
                m_dxfTableFieldsPresent = 0;
                m_dxfContentFieldsPresent = 0;
                m_dxfGridFieldsPresent = 0;
                m_dxfIdentityFieldsPresent = 0;
                m_dxfMarginsRead = 0;
                m_dxfDeclaredBorderCount = 0;
                m_dxfBorderSlotsRead = 0;
                m_dxfSawContentMarker = false;
                m_dxfSawMarginMarker = false;
                m_dxfSawGridMarker = false;
                return true;
            }
            if (marker == "CONTENTFORMAT"
                && m_dxfSection == DxfSection::Table
                && styleAt() != nullptr
                && !m_dxfSawContentMarker
                && (m_dxfTableFieldsPresent & kTableContentFormat) == 0u) {
                m_dxfSawContentMarker = true;
                return true;
            }
            if (m_dxfSection == DxfSection::Content) {
                DRW_TableStyleCellStyle* style = styleAt();
                if (style == nullptr
                    || !mark(m_dxfContentFieldsPresent,
                             kContentValueFormat))
                    return style == nullptr ? invalid() : true;
                UTF8STRING value = reader->getUtf8String();
                return replaceDxfRetainedStringField(
                    reader,
                    style->m_contentFormat.m_dxfRetainedValueFormatBytes,
                    style->m_contentFormat.m_valueFormatString,
                    std::move(value));
            }
            if (m_dxfSection == DxfSection::Identity) {
                DRW_TableStyleCellStyle* style = styleAt();
                if (style == nullptr
                    || !mark(m_dxfIdentityFieldsPresent, kIdentityName))
                    return style == nullptr ? invalid() : true;
                UTF8STRING value = reader->getUtf8String();
                return replaceDxfRetainedStringField(
                    reader, style->m_dxfRetainedNameBytes,
                    style->m_name, std::move(value));
            }
            return invalid();
        }
        case 301:
            if (reader->getStringView() != "MARGIN"
                || m_dxfSection != DxfSection::Table
                || styleAt() == nullptr || m_dxfSawMarginMarker)
                return invalid();
            m_dxfSawMarginMarker = true;
            return true;
        case 302:
            if (reader->getStringView() != "GRIDFORMAT"
                || m_dxfSection != DxfSection::Table
                || borderAt() == nullptr || m_dxfSawGridMarker)
                return invalid();
            m_dxfSawGridMarker = true;
            return true;
        case 309: {
            const std::string_view marker = reader->getStringView();
            if (m_dxfSection == DxfSection::Content) {
                if (marker != "CONTENTFORMAT_END")
                    return invalid();
                return finishContent();
            }
            if (m_dxfSection == DxfSection::Margin) {
                if (marker != "CELLMARGIN_END" || m_dxfMarginsRead != 6u)
                    return invalid();
                m_dxfSection = DxfSection::Table;
                return true;
            }
            if (m_dxfSection == DxfSection::Grid) {
                if (marker != "GRIDFORMAT_END")
                    return invalid();
                return finishGrid();
            }
            if (m_dxfSection == DxfSection::Table) {
                if (marker == "GRIDFORMAT_END" && m_dxfZeroGridEndExpected) {
                    m_dxfZeroGridEndExpected = false;
                    return true;
                }
                if (marker != "TABLEFORMAT_END" || styleAt() == nullptr)
                    return invalid();
                DRW_TableStyleCellStyle& style = *styleAt();
                const std::uint16_t required = kTableBegin | kTableType
                    | kTableHasData;
                if ((m_dxfTableFieldsPresent & required) != required)
                    return invalid();
                if (style.m_hasData) {
                    const std::uint16_t dataRequired = kTablePropertyFlags
                        | kTableMergeFlags | kTableBackgroundColor
                        | kTableContentLayout | kTableContentFormat
                        | kTableMarginFlags | kTableBorderCount;
                    if ((m_dxfTableFieldsPresent & dataRequired)
                            != dataRequired
                        || m_dxfBorderSlotsRead
                            != m_dxfDeclaredBorderCount
                        || (style.m_marginOverrideFlags != 0
                            ? (m_dxfMarginsRead != 6u
                                || m_dxfSawMarginMarker)
                            : (m_dxfMarginsRead != 0u
                                || m_dxfSawMarginMarker)))
                        return invalid();
                } else if (m_dxfTableFieldsPresent
                           != (required | kTableBegin)) {
                    return invalid();
                }
                m_dxfSection = DxfSection::None;
                m_dxfSawTableEnd = true;
                return true;
            }
            if (m_dxfSection == DxfSection::Identity) {
                if (marker != "CELLSTYLE_END" || styleAt() == nullptr
                    || m_dxfIdentityFieldsPresent
                        != (kIdentityId | kIdentityClass | kIdentityName))
                    return invalid();
                const DRW_TableStyleCellStyle& style = *styleAt();
                const bool validId = style.m_id == 1 || style.m_id == 2
                    || style.m_id == 3
                    || (sourceVersion >= DRW::AC1024 && style.m_id == 4)
                    || style.m_id >= 101;
                if (!validId || style.m_styleClass < 0
                    || style.m_styleClass > 2
                    || !m_dxfCellStyleIds.insert(style.m_id).second)
                    m_dxfValid = false;
                ++m_dxfCompletedCount;
                m_dxfCurrentStyle = -1;
                m_dxfCurrentBorder = -1;
                m_dxfIdentityFieldsPresent = 0;
                m_dxfSection = DxfSection::None;
                return true;
            }
            return invalid();
        }
        case 90: {
            const int value = reader->getInt32();
            if (!m_dxfSawCount) {
                if (!m_dxfSawSubclass || m_dxfSection != DxfSection::None
                    || value < 0
                    || static_cast<std::uint32_t>(value)
                        > kMaxTableStyleItems) {
                    m_dxfValid = false;
                    m_dxfSawCount = true;
                    return true;
                }
                m_dxfDeclaredCount = static_cast<std::size_t>(value);
                m_dxfSawCount = true;
                m_cellStyles.reserve(m_dxfDeclaredCount);
                return true;
            }
            DRW_TableStyleCellStyle* style = styleAt();
            if (style == nullptr)
                return invalid();
            if (m_dxfSection == DxfSection::Table) {
                if (!mark(m_dxfTableFieldsPresent, kTableType))
                    return true;
                if (value < 1 || value > 5)
                    m_dxfValid = false;
                style->m_type = value;
                return true;
            }
            if (m_dxfSection == DxfSection::Content) {
                if (!mark(m_dxfContentFieldsPresent,
                          kContentPropertyOverride))
                    return true;
                if (value < 0 || (value & ~0x7FFFF) != 0)
                    m_dxfValid = false;
                style->m_contentFormat.m_propertyOverrideFlags =
                    static_cast<std::uint32_t>(value);
                return true;
            }
            if (m_dxfSection == DxfSection::Grid) {
                if (!mark(m_dxfGridFieldsPresent, kGridPropertyFlags))
                    return true;
                if (value < 0 || (value & ~0x3F) != 0)
                    m_dxfValid = false;
                borderAt()->m_propertyOverrideFlags = value;
                return true;
            }
            if (m_dxfSection == DxfSection::Identity) {
                if (!mark(m_dxfIdentityFieldsPresent, kIdentityId))
                    return true;
                style->m_id = value;
                return true;
            }
            return invalid();
        }
        case 91: {
            const int value = reader->getInt32();
            DRW_TableStyleCellStyle* style = styleAt();
            if (style == nullptr)
                return invalid();
            if (m_dxfSection == DxfSection::Table) {
                if (!style->m_hasData
                    || !mark(m_dxfTableFieldsPresent,
                             kTablePropertyFlags))
                    return invalid();
                if (value < 0 || (value & ~0x7FFFF) != 0)
                    m_dxfValid = false;
                style->m_propertyOverrideFlags =
                    static_cast<std::uint32_t>(value);
                return true;
            }
            if (m_dxfSection == DxfSection::Content) {
                if (!mark(m_dxfContentFieldsPresent, kContentPropertyFlags))
                    return true;
                if (value < 0 || (value & ~0x100) != 0)
                    m_dxfValid = false;
                style->m_contentFormat.m_propertyFlags =
                    static_cast<std::uint32_t>(value);
                return true;
            }
            if (m_dxfSection == DxfSection::Grid) {
                if (!mark(m_dxfGridFieldsPresent, kGridBorderType))
                    return true;
                if (value < 0 || value > 2)
                    m_dxfValid = false;
                borderAt()->m_borderType = value;
                return true;
            }
            if (m_dxfSection == DxfSection::Identity) {
                if (!mark(m_dxfIdentityFieldsPresent, kIdentityClass))
                    return true;
                style->m_styleClass = value;
                return true;
            }
            return invalid();
        }
        case 92: {
            const int value = reader->getInt32();
            DRW_TableStyleCellStyle* style = styleAt();
            if (style == nullptr)
                return invalid();
            if (m_dxfSection == DxfSection::Table) {
                if (!style->m_hasData
                    || !mark(m_dxfTableFieldsPresent, kTableMergeFlags))
                    return invalid();
                if (value < 0 || (value & ~0x18000) != 0)
                    m_dxfValid = false;
                style->m_mergeFlags = static_cast<std::uint32_t>(value);
                return true;
            }
            if (m_dxfSection == DxfSection::Content) {
                if (!mark(m_dxfContentFieldsPresent, kContentDataType))
                    return true;
                if (!validTableStyleValueDataType(sourceVersion, value))
                    m_dxfValid = false;
                style->m_contentFormat.m_valueDataType = value;
                return true;
            }
            if (m_dxfSection == DxfSection::Grid) {
                if (!mark(m_dxfGridFieldsPresent, kGridLineWeight))
                    return true;
                borderAt()->m_lineWeight = value;
                return true;
            }
            return invalid();
        }
        case 93: {
            const int value = reader->getInt32();
            DRW_TableStyleCellStyle* style = styleAt();
            if (style == nullptr)
                return invalid();
            if (m_dxfSection == DxfSection::Table) {
                if (!style->m_hasData
                    || !mark(m_dxfTableFieldsPresent,
                             kTableContentLayout))
                    return invalid();
                if (value < 0 || (value & ~0x7) != 0)
                    m_dxfValid = false;
                style->m_contentLayout = static_cast<std::uint32_t>(value);
                return true;
            }
            if (m_dxfSection == DxfSection::Content) {
                if (!mark(m_dxfContentFieldsPresent, kContentUnitType))
                    return true;
                if (!validTableStyleValueUnitType(sourceVersion, value))
                    m_dxfValid = false;
                style->m_contentFormat.m_valueUnitType = value;
                return true;
            }
            if (m_dxfSection == DxfSection::Grid) {
                if (!mark(m_dxfGridFieldsPresent, kGridVisible))
                    return true;
                if (value < 0 || value > 1)
                    m_dxfValid = false;
                borderAt()->m_visible = value;
                return true;
            }
            return invalid();
        }
        case 94: {
            const int value = reader->getInt32();
            DRW_TableStyleCellStyle* style = styleAt();
            if (style == nullptr)
                return invalid();
            if (m_dxfSection == DxfSection::Content) {
                if (!mark(m_dxfContentFieldsPresent, kContentAlignment))
                    return true;
                if (value < 1 || value > 9)
                    m_dxfValid = false;
                style->m_contentFormat.m_cellAlignment = value;
                return true;
            }
            if (m_dxfSection == DxfSection::Table) {
                if (!style->m_hasData
                    || !mark(m_dxfTableFieldsPresent, kTableBorderCount)
                    || value < 0 || value > 6
                    || (style->m_marginOverrideFlags != 0
                        && m_dxfMarginsRead != 6u))
                    return invalid();
                m_dxfDeclaredBorderCount = static_cast<std::size_t>(value);
                style->m_borders.reserve(m_dxfDeclaredBorderCount);
                return true;
            }
            return invalid();
        }
        case 95: {
            const int value = reader->getInt32();
            DRW_TableStyleCellStyle* style = styleAt();
            if (m_dxfSection != DxfSection::Table || style == nullptr
                || (m_dxfTableFieldsPresent & kTableBorderCount) == 0u
                || m_dxfBorderSlotsRead >= m_dxfDeclaredBorderCount
                || value < 0 || value > 0x3F)
                return invalid();
            DRW_TableStyleBorder border;
            border.m_edgeFlags = value;
            style->m_borders.push_back(border);
            m_dxfCurrentBorder = static_cast<int>(style->m_borders.size() - 1u);
            ++m_dxfBorderSlotsRead;
            if (value == 0)
                m_dxfZeroGridEndExpected = true;
            return true;
        }
        case 170: {
            const int value = reader->getInt32();
            DRW_TableStyleCellStyle* style = styleAt();
            if (m_dxfSection != DxfSection::Table || style == nullptr
                || !mark(m_dxfTableFieldsPresent, kTableHasData)
                || (value != 0 && value != 1))
                return invalid();
            style->m_hasData = value != 0;
            return true;
        }
        case 171: {
            const int value = reader->getInt32();
            DRW_TableStyleCellStyle* style = styleAt();
            if (m_dxfSection != DxfSection::Table || style == nullptr
                || !style->m_hasData
                || !mark(m_dxfTableFieldsPresent, kTableMarginFlags)
                || value < 0 || (value & ~0x1) != 0)
                return invalid();
            style->m_marginOverrideFlags = value;
            return true;
        }
        case 40: {
            const double value = reader->getDouble();
            DRW_TableStyleCellStyle* style = styleAt();
            if (style == nullptr || !std::isfinite(value))
                return invalid();
            if (m_dxfSection == DxfSection::Content) {
                if (!mark(m_dxfContentFieldsPresent, kContentRotation))
                    return true;
                style->m_contentFormat.m_rotation = value;
                return true;
            }
            if (m_dxfSection == DxfSection::Margin) {
                if (m_dxfMarginsRead >= 6u)
                    return invalid();
                double* fields[] = {&style->m_verticalMargin,
                                    &style->m_horizontalMargin,
                                    &style->m_bottomMargin,
                                    &style->m_rightMargin,
                                    &style->m_marginHorizontalSpacing,
                                    &style->m_marginVerticalSpacing};
                *fields[m_dxfMarginsRead++] = value;
                return true;
            }
            if (m_dxfSection == DxfSection::Grid) {
                if (!mark(m_dxfGridFieldsPresent, kGridSpacing))
                    return true;
                borderAt()->m_doubleLineSpacing = value;
                return true;
            }
            return invalid();
        }
        case 140: {
            const double value = reader->getDouble();
            DRW_TableStyleCellStyle* style = styleAt();
            if (m_dxfSection != DxfSection::Content || style == nullptr
                || !mark(m_dxfContentFieldsPresent, kContentBlockScale)
                || !std::isfinite(value))
                return invalid();
            style->m_contentFormat.m_blockScale = value;
            return true;
        }
        case 144: {
            const double value = reader->getDouble();
            DRW_TableStyleCellStyle* style = styleAt();
            if (m_dxfSection != DxfSection::Content || style == nullptr
                || !mark(m_dxfContentFieldsPresent, kContentTextHeight)
                || !std::isfinite(value))
                return invalid();
            style->m_contentFormat.m_textHeight = value;
            return true;
        }
        case 62: {
            const int value = reader->getInt32();
            DRW_TableStyleCellStyle* style = styleAt();
            // Witnessed rich maps use 257 (no color) for the background.
            // This DXF source profile does not broaden native CMC emission or
            // infer the same sentinel for content/border colors.
            const int maximum = m_dxfSection == DxfSection::Table ? 257 : 256;
            if (style == nullptr || value < 0 || value > maximum)
                return invalid();
            if (m_dxfSection == DxfSection::Table) {
                if (!style->m_hasData
                    || !mark(m_dxfTableFieldsPresent,
                             kTableBackgroundColor))
                    return invalid();
                style->m_backgroundColor = value;
                m_dxfColorTarget = DxfColorTarget::Background;
            } else if (m_dxfSection == DxfSection::Content) {
                if (!mark(m_dxfContentFieldsPresent, kContentColor))
                    return true;
                style->m_contentFormat.m_contentColor = value;
                m_dxfColorTarget = DxfColorTarget::Content;
            } else if (m_dxfSection == DxfSection::Grid) {
                if (!mark(m_dxfGridFieldsPresent, kGridColor))
                    return true;
                borderAt()->m_color = value;
                m_dxfColorTarget = DxfColorTarget::Border;
            } else {
                return invalid();
            }
            m_dxfColorFieldsPresent = 0;
            return true;
        }
        case 420:
        case 430:
        case 431: {
            DRW_TableStyleCmcColor* color = currentColor();
            const std::uint8_t bit = code == 420 ? kColorRgb
                : code == 430 ? kColorName : kColorBookName;
            if (color == nullptr
                || (m_dxfColorTarget == DxfColorTarget::Background
                    && styleAt()->m_backgroundColor == 257)
                || (m_dxfColorFieldsPresent & bit) != 0u)
                return invalid();
            if (code == 420) {
                const int value = reader->getInt32();
                if (value < 0 || value > 0xFFFFFF)
                    return invalid();
                color->m_rgb = value;
                color->m_method = 0xC2u;
            } else if (code == 430) {
                // DXF color-book names use BOOK$ENTRY in one group 430.
                // The following branch still accepts this library's prior
                // split group-430/group-431 representation.
                const std::string value = reader->getUtf8String();
                const std::size_t separator = value.find('$');
                if (value.empty()
                    || (separator != std::string::npos
                        && (separator == 0u || separator + 1u >= value.size()
                            || value.find('$', separator + 1u)
                                != std::string::npos))
                    || color->m_dxfNamePresent
                    || (m_dxfColorFieldsPresent & kColorName) != 0u)
                    return invalid();
                if (separator == std::string::npos) {
                    if (!replaceDxfRetainedStringField(
                            reader, color->m_dxfRetainedNameBytes,
                            color->m_name, value))
                        return false;
                    color->m_dxfNamePresent = true;
                    color->m_flags = static_cast<std::uint8_t>(
                        color->m_flags | 0x01u);
                    m_dxfColorFieldsPresent |= kColorName;
                } else {
                    if (color->m_dxfBookNamePresent
                        || (m_dxfColorFieldsPresent & kColorBookName) != 0u)
                        return invalid();
                    std::string bookName = value.substr(0u, separator);
                    std::string name = value.substr(separator + 1u);
                    if (!replaceDxfRetainedStringField(
                            reader, color->m_dxfRetainedNameBytes,
                            color->m_name, std::move(name))
                        || !replaceDxfRetainedStringField(
                            reader, color->m_dxfRetainedBookNameBytes,
                            color->m_bookName, std::move(bookName)))
                        return false;
                    color->m_dxfNamePresent = true;
                    color->m_dxfBookNamePresent = true;
                    color->m_flags = static_cast<std::uint8_t>(
                        color->m_flags | 0x03u);
                    m_dxfColorFieldsPresent |= kColorName | kColorBookName;
                }
            } else {
                std::size_t& bytes = color->m_dxfRetainedBookNameBytes;
                std::string& destination = color->m_bookName;
                bool& present = color->m_dxfBookNamePresent;
                if (present || !replaceDxfRetainedStringField(
                        reader, bytes, destination, reader->getUtf8String()))
                    return false;
                present = true;
                color->m_flags = static_cast<std::uint8_t>(
                    color->m_flags | 0x02u);
                m_dxfColorFieldsPresent |= kColorBookName;
            }
            if (code == 420)
                m_dxfColorFieldsPresent |= bit;
            if ((m_dxfColorFieldsPresent & ~kColorKnown) != 0u)
                return invalid();
            return true;
        }
        case 340: {
            const std::uint32_t handle = reader->getHandleString();
            DRW_TableStyleCellStyle* style = styleAt();
            if (style == nullptr)
                return invalid();
            if (m_dxfSection == DxfSection::Content) {
                if (!mark(m_dxfContentFieldsPresent, kContentTextStyle))
                    return true;
                style->m_contentFormat.m_textStyleHandle = handle;
                return true;
            }
            if (m_dxfSection == DxfSection::Grid) {
                if (!mark(m_dxfGridFieldsPresent, kGridLineType))
                    return true;
                borderAt()->m_lineTypeHandle = handle;
                return true;
            }
            return invalid();
        }
        default:
            if (m_dxfSawSubclass && code != 5 && code != 330 && code != 331
                && code != 360 && code != 102
                && (code < 1000 || code > 1071))
                m_dxfValid = false;
            return DRW_TableEntry::parseCode(code, reader);
        }
    } catch (...) {
        return false;
    }
}

bool DRW_CellStyleMap::finalizeDxf() const noexcept {
    return m_dxfValid && m_dxfSawSubclass && m_dxfSawCount
        && m_dxfSection == DxfSection::None && !m_dxfSawContentMarker
        && !m_dxfSawMarginMarker && !m_dxfSawGridMarker
        && !m_dxfSawTableEnd && !m_dxfZeroGridEndExpected
        && m_dxfCurrentStyle == -1
        && m_dxfCompletedCount == m_dxfDeclaredCount
        && m_cellStyles.size() == m_dxfDeclaredCount;
}

bool DRW_CellStyleMap::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    return parseDwgImpl(version, buf, bs, false);
}

bool DRW_CellStyleMap::parseDwgImpl(DRW::Version version, dwgBuffer *buf,
                                    std::uint32_t bs, bool legacyCandidate){
    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr || (legacyCandidate && version != DRW::AC1012
                                         && version != DRW::AC1014))
        return fail();

    try {
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018)
        sBuf = &sBuff;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing CellStyleMap ***************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuff = *buf;
    dwgBuffer bodyStringBuff = sBuff;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuff : buf;
    dwgBuffer *bodySBuf = version > DRW::AC1018 ? &bodyStringBuff : sBuf;

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuff, objSize, bodyEnd, stringEnd))
        return fail();

    // The body cursor reaches the inline handle stream for R2000/R2004;
    // R2007+ uses the separate absolute objSize boundary.
    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *hBuf, handleEndBit))
        return fail();
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (version > DRW::AC1018) {
        seekObjectHandleStream(version, hBuf, objSize);
        if (!this->readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
            return fail();
    }

    std::int32_t declaredCellStyleCount = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd,
                               declaredCellStyleCount)
        || !countFitsObjectBody(bodyBuf, version, bodyEnd,
                                declaredCellStyleCount, 2)
        || !bodySBuf->isGood() || !hBuf->isGood()
        || static_cast<std::uint32_t>(declaredCellStyleCount)
            > kMaxTableStyleItems) {
        DRW_DBG("CELLSTYLEMAP cell style count too large\n");
        return fail();
    }

    const std::uint32_t cellStyleCount =
        static_cast<std::uint32_t>(declaredCellStyleCount);
    std::vector<DRW_TableStyleCellStyle> cellStyles;
    std::vector<DRW_DwgSubrecordRange> subrecordRanges;
    if (!DRW::reserve(cellStyles, static_cast<int>(cellStyleCount)))
        return fail();
    for (std::uint32_t i = 0; i < cellStyleCount; ++i) {
        DRW_TableStyleCellStyle style;
        // ODA 27.1 AC1018 back-saves retain a CELLSTYLEMAP containing
        // string-valued content formats with no units. Keep this compatibility
        // profile local to this class; later-format fields remain gated.
        if (!readTableStyleCellStyle(
                version, bodyBuf, bodySBuf,
                version > DRW::AC1018 ? hBuf : nullptr,
                bodyEnd, stringEnd,
                style, &subrecordRanges, handleEndBit,
                version == DRW::AC1018 || legacyCandidate)) {
            DRW_DBG("CELLSTYLEMAP cell style parse incomplete\n");
            return fail();
        }
        std::int32_t styleId = 0;
        std::int32_t styleClass = 0;
        UTF8STRING styleName;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, styleId)
            || (styleId != 1 && styleId != 2 && styleId != 3
                && !(version >= DRW::AC1024 && styleId == 4)
                && styleId < 101)
            || !readBitLongWithinBody(bodyBuf, version, bodyEnd, styleClass)
            // ODA defines data/label as 1/2. Keep observed zero opaque, as the
            // R24 TABLESTYLE reader does, but reject other unrecognized values.
            || styleClass < 0 || styleClass > 2
            || !readVariableTextWithinBounds(bodyBuf, bodySBuf, version,
                                              bodyEnd, stringEnd, styleName)
            || !bodyBuf->isGood() || !bodySBuf->isGood()
            || !hBuf->isGood()) {
            DRW_DBG("CELLSTYLEMAP cell style identity invalid id/class=");
            DRW_DBG(styleId); DRW_DBG("/"); DRW_DBG(styleClass); DRW_DBG("\n");
            return fail();
        }
        style.m_id = styleId;
        style.m_styleClass = styleClass;
        style.m_name = std::move(styleName);
        cellStyles.push_back(std::move(style));
    }

    // In AC1018 the body and handle streams share a cursor. Capture the
    // end of each body stream before consuming common and style handles.
    const std::uint64_t bodyBitOffset = currentObjectDwgBit(bodyBuf);
    const std::uint64_t stringBitOffset = currentObjectDwgBit(bodySBuf);
    if (version <= DRW::AC1018) {
        if (!this->readDwgObjectCommonHandles(version, bodyBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
            return fail();
        for (DRW_TableStyleCellStyle& style : cellStyles) {
            if (!readTableStyleCellStyleHandles(bodyBuf, style, handleEndBit))
                return fail();
        }
    }

    if (!bodyBuf->isGood() || !bodySBuf->isGood() || !hBuf->isGood()
        || !objectBodyFitsSize(bodyBitOffset, bodyEnd)
        || !objectBodyFitsSize(stringBitOffset, stringEnd))
        return fail();

    m_cellStyles = std::move(cellStyles);
    m_subrecordRanges = std::move(subrecordRanges);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    DRW_DBG("cell style map entries: "); DRW_DBG(static_cast<int>(m_cellStyles.size())); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_CellStyleMap::validateDwgPayload(DRW::Version version) const {
    // ODA v5.4.1 §20.4.102 introduces CELLSTYLEMAP in R2007. Keep the
    // encoder on that version until the later TABLESTYLE/CELLSTYLEMAP object
    // graph has its own producer-backed version boundary evidence.
    if (version != DRW::AC1021
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1u
        || m_cellStyles.size() > kMaxTableStyleItems
        || m_cellStyles.size() > static_cast<std::size_t>(
               std::numeric_limits<std::int32_t>::max()))
        return false;
    return std::all_of(
        m_cellStyles.begin(), m_cellStyles.end(),
        [version](const DRW_TableStyleCellStyle& style) {
            return validCellStyleMapCellStyle(version, style);
        });
}

bool DRW_CellStyleMap::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                 dwgBufferW *strBuf,
                                 dwgBufferW *handleBuf) const {
    if (buf == nullptr || !validateDwgPayload(version))
        return false;

    dwgBufferW *stringBuffer = version > DRW::AC1018 && strBuf != nullptr
        ? strBuf : buf;
    dwgBufferW *hBuf = version > DRW::AC1014 && handleBuf != nullptr
        ? handleBuf : buf;
    try {
        // Keep aliases shared between staged streams: callers may legally
        // direct multiple output categories to the same buffer.
        dwgBufferW bodyStage = *buf;
        DwgBufferStage stringStageStorage;
        dwgBufferW *stringStage = &bodyStage;
        if (stringBuffer != buf) {
            stringStageStorage.emplace(*stringBuffer);
            stringStage = &*stringStageStorage;
        }
        DwgBufferStage handleStageStorage;
        dwgBufferW *handleStage = &bodyStage;
        if (hBuf == buf) {
            handleStage = &bodyStage;
        } else if (hBuf == stringBuffer) {
            handleStage = stringStage;
        } else {
            handleStageStorage.emplace(*hBuf);
            handleStage = &*handleStageStorage;
        }

        bodyStage.putBitLong(static_cast<std::int32_t>(m_cellStyles.size()));
        for (const DRW_TableStyleCellStyle& style : m_cellStyles)
            putCellStyleMapCellStyle(version, bodyStage, *stringStage, style);

        putCommonObjectHandlePrefix(
            handleStage, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            extensionDictionaryFlag(), &reactorHandles, xDictHandle);
        for (const DRW_TableStyleCellStyle& style : m_cellStyles) {
            if (!style.m_hasData)
                continue;
            handleStage->putHandle(makeRefW(
                style.m_contentFormat.m_textStyleHandle,
                DRW::DwgHardPointer));
            for (const DRW_TableStyleBorder& border : style.m_borders) {
                if (border.m_edgeFlags != 0) {
                    handleStage->putHandle(makeRefW(
                        border.m_lineTypeHandle, DRW::DwgHardPointer));
                }
            }
        }
        if (!bodyStage.isGood() || !stringStage->isGood()
            || !handleStage->isGood())
            return false;

        buf->swap(bodyStage);
        if (stringBuffer != buf)
            stringBuffer->swap(*stringStageStorage);
        if (hBuf != buf && hBuf != stringBuffer)
            hBuf->swap(*handleStageStorage);
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}
