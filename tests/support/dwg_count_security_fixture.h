// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include "intern/dwgbufferw.h"

namespace {
dwgHandle reference(std::uint8_t role, std::uint32_t value) {
    dwgHandle result;
    result.code = value == 0u ? 0u : role;
    result.size = 0u;
    result.ref = value;
    result.ref64 = value;
    for (std::uint32_t remaining = value; remaining != 0u;
         remaining >>= 8u)
        ++result.size;
    return result;
}

void appendStringStream(dwgBufferW& body, const dwgBufferW& strings) {
    const std::uint64_t stringBits = strings.bitCount();
    for (std::uint64_t bit = 0u; bit < stringBits; ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (strings.data()[static_cast<std::size_t>(bit / 8u)]
             >> (7u - bit % 8u)) & 1u);
        body.putBit(value);
    }
    std::uint64_t encodedStringBits = stringBits;
    while ((encodedStringBits & 7u) != 7u) {
        body.putBit(0u);
        ++encodedStringBits;
    }
    body.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    body.putBit(1u);
    body.alignToByte();
}
} // namespace
