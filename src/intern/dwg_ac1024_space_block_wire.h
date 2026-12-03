// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DWG_AC1024_SPACE_BLOCK_WIRE_H
#define DWG_AC1024_SPACE_BLOCK_WIRE_H

#include <cstdint>

// Exact observed scalar prefixes only. Callers separately validate self,
// string, handle and graph identities and choose their own admission policy.
namespace dwg_ac1024_space_block_wire {
inline bool matchesPrefix(const std::uint8_t* bytes, std::uint32_t bits,
                          bool model, bool explicitXdict,
                          bool ignoreSelf) noexcept {
    static constexpr std::uint8_t modelExplicit[] =
        {0x0c,0x40,0x45,0xe9,0x01,0x01,0xa8,0x02,0x80,0x08};
    static constexpr std::uint8_t paperExplicit[] =
        {0x0c,0x40,0x46,0x29,0x02,0xa8,0x02,0x80,0x08};
    static constexpr std::uint8_t modelMissing[] =
        {0x0c,0x40,0x45,0xeb,0x01,0x01,0xa8,0x02,0x80,0x08};
    static constexpr std::uint8_t paperMissing[] =
        {0x0c,0x40,0x46,0x2b,0x02,0xa8,0x02,0x80,0x08};
    if (!bytes || bits != (model ? 75u : 67u)) return false;
    const auto *expected = model ? (explicitXdict ? modelExplicit : modelMissing)
                                 : (explicitXdict ? paperExplicit : paperMissing);
    for (std::uint32_t bit = 0; bit < bits; ++bit) {
        if (ignoreSelf && bit >= 18u && bit < 26u) continue;
        const auto mask = static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        if ((bytes[bit / 8u] & mask) != (expected[bit / 8u] & mask)) return false;
    }
    return true;
}
} // namespace dwg_ac1024_space_block_wire
#endif
