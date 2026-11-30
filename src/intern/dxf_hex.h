// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LIBDXFRW_DXF_HEX_H
#define LIBDXFRW_DXF_HEX_H

#include <limits>
#include <type_traits>

// Private full-token hexadecimal conversion for DXF handles. The caller
// owns any field-specific lexical width or semantic limits. Failure leaves
// the output untouched; input is a bounded range and need not be terminated.
namespace DxfHex {
template <typename UInt>
bool parse(const char* first, const char* last, UInt& output) noexcept {
    static_assert(std::is_integral<UInt>::value && std::is_unsigned<UInt>::value
                      && std::numeric_limits<UInt>::digits >= 4,
                  "DXF hexadecimal handles require an unsigned integer");
    if (first == last)
        return false;
    UInt value = 0;
    const UInt maximum = (std::numeric_limits<UInt>::max)();
    for (const char* cursor = first; cursor != last; ++cursor) {
        const unsigned char c = static_cast<unsigned char>(*cursor);
        unsigned digit;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10u;
        else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10u;
        else return false;
        if (value > (maximum - static_cast<UInt>(digit)) / 16u)
            return false;
        value = static_cast<UInt>(value * 16u + digit);
    }
    output = value;
    return true;
}
} // namespace DxfHex
#endif
