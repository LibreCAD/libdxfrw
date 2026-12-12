// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <vector>

#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"

namespace dwg_unsigned_count_patch_fixture {

inline bool patchBitLong(std::vector<std::uint8_t>& bytes,
                         std::uint64_t startBit, std::uint32_t value,
                         std::uint64_t expectedEndBit) {
    dwgBufferW encoded;
    encoded.putBitLong(static_cast<std::int32_t>(value));
    if (!encoded.isGood() || encoded.bitCount() != expectedEndBit - startBit)
        return false;
    dwgBuffer bits(encoded.data().data(), encoded.data().size());
    for (std::uint64_t i = 0u; i < encoded.bitCount(); ++i) {
        const std::uint64_t targetBit = startBit + i;
        const std::size_t byteIndex = static_cast<std::size_t>(targetBit / 8u);
        if (byteIndex >= bytes.size())
            return false;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(targetBit & 7u)));
        if (bits.getBit() != 0u)
            bytes[byteIndex] = static_cast<std::uint8_t>(bytes[byteIndex] | mask);
        else
            bytes[byteIndex] = static_cast<std::uint8_t>(bytes[byteIndex] & ~mask);
    }
    return bits.isGood();
}

} // namespace dwg_unsigned_count_patch_fixture
