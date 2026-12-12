// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include "intern/dwgbufferw.h"

namespace {
void appendBits(dwgBufferW& destination, const dwgBufferW& source) {
    for (std::uint64_t bit = 0u; bit < source.bitCount(); ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (source.data()[static_cast<std::size_t>(bit / 8u)]
             >> (7u - bit % 8u)) & 1u);
        destination.putBit(value);
    }
}

dwgHandle reference(std::uint8_t role, std::uint32_t value) {
    dwgHandle result;
    result.code = role;
    result.ref = value;
    result.ref64 = value;
    for (std::uint32_t remaining = value; remaining != 0u;
         remaining >>= 8u)
        ++result.size;
    return result;
}

template <typename Result>
bool appendExtendedStringStream(dwgBufferW& object, dwgBufferW& strings, Result& result) {
    strings.alignToByte();
    result.stringStartBit = object.bitCount();
    if (!strings.data().empty())
        object.putBytes(strings.data().data(), strings.size());
    std::uint64_t encodedStringBits = strings.bitCount();
    while ((encodedStringBits & 7u) != 7u) {
        object.putBit(0u);
        ++encodedStringBits;
    }
    result.stringEndBit = object.bitCount();
    const std::uint64_t highSize = encodedStringBits >> 15u;
    if (highSize > std::numeric_limits<std::uint16_t>::max())
        return false;
    if (highSize != 0u) {
        object.putRawShort16(static_cast<std::uint16_t>(highSize));
        object.putRawShort16(static_cast<std::uint16_t>(
            (encodedStringBits & 0x7FFFu) | 0x8000u));
    } else {
        object.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    }
    object.putBit(1u); // bounded R2007+ string stream.
    object.alignToByte();
    result.handleStartBit = object.bitCount();
    return true;
}
} // namespace
