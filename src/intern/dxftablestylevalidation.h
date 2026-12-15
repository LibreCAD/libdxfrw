#ifndef DXFTABLESTYLEVALIDATION_H
#define DXFTABLESTYLEVALIDATION_H

#include "drw_objects.h"

#include <algorithm>
#include <array>

namespace drw_detail {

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
