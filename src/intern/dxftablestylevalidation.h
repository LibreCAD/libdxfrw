#ifndef DXFTABLESTYLEVALIDATION_H
#define DXFTABLESTYLEVALIDATION_H

#include "drw_objects.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace drw_detail {

bool isSafeDxfRecordText(std::string_view text);

inline bool validTableStyleDxfColor(int index, const DRW_TableStyleCmcColor& cmc) {
    const std::uint8_t nameFlags = static_cast<std::uint8_t>(
        (cmc.m_name.empty() ? 0u : 0x01u)
        | (cmc.m_bookName.empty() ? 0u : 0x02u));
    constexpr std::size_t maxColorNameBytes = 1024u * 1024u;
    const bool combinedNameFits = cmc.m_bookName.empty()
        || (!cmc.m_name.empty()
            && cmc.m_bookName.size() < maxColorNameBytes
            && cmc.m_name.size() <= maxColorNameBytes
                - cmc.m_bookName.size() - 1u);
    if (index < 0 || index > 256 || cmc.m_rgb < -1
        || cmc.m_rgb > 0xFFFFFF || cmc.m_reservedIndex != 0u
        || !isSafeDxfRecordText(cmc.m_name) || !isSafeDxfRecordText(cmc.m_bookName)
        || cmc.m_name.size() > 1024u * 1024u
        || cmc.m_bookName.size() > 1024u * 1024u
        || cmc.m_name.find('$') != std::string::npos
        || cmc.m_bookName.find('$') != std::string::npos
        || !combinedNameFits
        || (cmc.m_flags != 0u && cmc.m_flags != nameFlags))
        return false;
    switch (cmc.m_method) {
    case 0:
        // DXF has no CMC method byte; RGB output normalizes to C2 on
        // readback. Reject only name/book extensions with no RGB base.
        return cmc.m_rgb >= 0
            || (cmc.m_name.empty() && cmc.m_bookName.empty());
    case 0xC1:
        return cmc.m_rgb < 0 && cmc.m_name.empty()
            && cmc.m_bookName.empty() && index == 0;
    case 0xC2:
        return cmc.m_rgb >= 0;
    case 0xC3:
        return cmc.m_rgb < 0 && cmc.m_name.empty()
            && cmc.m_bookName.empty() && index > 0 && index < 256;
    default:
        return false;
    }
}



inline bool tableStyleMarginsAreValid(const DRW_TableStyleCellStyle& style) {
    if (style.m_marginOverrideFlags == 0)
        return style.m_verticalMargin == 0.0
            && style.m_horizontalMargin == 0.0
            && style.m_bottomMargin == 0.0 && style.m_rightMargin == 0.0
            && style.m_marginHorizontalSpacing == 0.0
            && style.m_marginVerticalSpacing == 0.0;
    const auto valid = [](double value) {
        return std::isfinite(value) && value >= 0.0;
    };
    return style.m_marginOverrideFlags == 1
        && valid(style.m_verticalMargin) && valid(style.m_horizontalMargin)
        && valid(style.m_bottomMargin) && valid(style.m_rightMargin)
        && valid(style.m_marginHorizontalSpacing)
        && valid(style.m_marginVerticalSpacing);
}

inline bool tableStyleCmcIsDefault(const DRW_TableStyleCmcColor& color) {
    return color.m_rgb == -1 && color.m_name.empty()
        && color.m_bookName.empty() && color.m_method == 0u
        && color.m_flags == 0u && color.m_reservedIndex == 0u;
}

inline bool tableStyleContentFormatIsDefault(
        const DRW_TableStyleContentFormat& format) {
    return format.m_propertyOverrideFlags == 0u
        && format.m_propertyFlags == 0u && format.m_valueDataType == 0
        && format.m_valueUnitType == 0 && format.m_valueFormatString.empty()
        && format.m_rotation == 0.0 && format.m_blockScale == 1.0
        && format.m_cellAlignment == 0 && format.m_contentColor == 0
        && tableStyleCmcIsDefault(format.m_contentColorCmc)
        && format.m_textStyleHandle == 0u && format.m_textHeight == 0.0;
}

inline bool validTableStyleValueDataType(int value) {
    switch (value) {
    case 0: case 1: case 2: case 4: case 8: case 16:
    case 32: case 64: case 128: case 256: case 512:
        return true;
    default:
        return false;
    }
}

inline bool validTableStyleValueUnitType(int value) {
    return value == 0 || value == 1 || value == 2 || value == 4
        || value == 8 || value == 0x10 || value == 0x20 || value == 0x10000;
}

inline bool validTableStyleLineWeight(int value) {
    static constexpr std::array<int, 27> weights{{
        -3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40,
        50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211
    }};
    return std::find(weights.begin(), weights.end(), value) != weights.end();
}

} // namespace drw_detail

#endif
