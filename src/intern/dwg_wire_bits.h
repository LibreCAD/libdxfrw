// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DWG_WIRE_BITS_H
#define DWG_WIRE_BITS_H

// Allocation-free bit cursor over an already bounded DWG wire window.
// The caller owns the backing bytes and supplies valid window bounds.
#include <cstdint>

namespace dwg_wire {
struct Bits {
    const std::uint8_t* bytes;
    std::uint32_t pos, end;
    bool good{true};
    std::uint64_t take(unsigned count) noexcept {
        if (!good || count > 64u || pos > end || count > end - pos) {
            good = false; return 0u;
        }
        std::uint64_t value = 0u;
        for (unsigned n = 0; n < count; ++n, ++pos)
            value = (value << 1u) | ((bytes[pos / 8u] >> (7u - pos % 8u)) & 1u);
        return value;
    }
    std::uint64_t little(unsigned count) noexcept {
        if (count > 8u) { good = false; return 0u; }
        std::uint64_t value = 0u;
        for (unsigned n = 0; n < count; ++n) value |= take(8u) << (8u * n);
        return value;
    }
    std::uint32_t shortValue() noexcept {
        switch (take(2u)) {
        case 0: return static_cast<std::uint32_t>(little(2u));
        case 1: return static_cast<std::uint32_t>(take(8u));
        case 2: return 0u;
        default: return 256u;
        }
    }
    std::uint32_t longValue() noexcept {
        switch (take(2u)) {
        case 0: return static_cast<std::uint32_t>(little(4u));
        case 1: return static_cast<std::uint32_t>(take(8u));
        case 2: return 0u;
        default: good = false; return 0u; // BL tag11 is unused, not BS's256
        }
    }
    bool skip(std::uint32_t count) noexcept {
        if (!good || pos > end || count > end - pos) { good = false; return false; }
        pos += count; return true;
    }
};
} // namespace dwg_wire

#endif // DWG_WIRE_BITS_H
