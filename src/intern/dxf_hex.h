// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LIBDXFRW_DXF_HEX_H
#define LIBDXFRW_DXF_HEX_H

#include <limits>
#include <type_traits>

// Private hexadecimal conversion for DXF handles. The caller owns any
// field-specific width or semantic limits. Input need not be terminated.
namespace DxfHex {
// Return the end of the parsed prefix and publish its value. No digits or
// overflow return nullptr without changing the output.
template <typename UInt>
const char* parsePrefix(const char* first, const char* last, UInt& output) noexcept {
    static_assert(std::is_integral<UInt>::value && std::is_unsigned<UInt>::value
                      && std::numeric_limits<UInt>::digits >= 4,
                  "DXF hexadecimal handles require an unsigned integer");
    UInt value = 0;
    const UInt maximum = (std::numeric_limits<UInt>::max)();
    const char* cursor = first;
    for (; cursor != last; ++cursor) {
        const unsigned char c = static_cast<unsigned char>(*cursor);
        unsigned digit;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10u;
        else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10u;
        else break;
        if (value > (maximum - static_cast<UInt>(digit)) / 16u)
            return nullptr;
        value = static_cast<UInt>(value * 16u + digit);
    }
    if (cursor == first)
        return nullptr;
    output = value;
    return cursor;
}

// Publish only a complete, representable token.
template <typename UInt>
bool parse(const char* first, const char* last, UInt& output) noexcept {
    UInt value = 0;
    if (first == last || parsePrefix(first, last, value) != last)
        return false;
    output = value;
    return true;
}
} // namespace DxfHex
#endif
