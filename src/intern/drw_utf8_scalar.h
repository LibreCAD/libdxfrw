// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LIBDXFRW_DRW_UTF8_SCALAR_H
#define LIBDXFRW_DRW_UTF8_SCALAR_H

#include <cstddef>
#include <cstdint>

// Shared private scalar mechanics; the public text codec owns policy.
namespace drw_utf8_scalar {
// Share the existing UTF8 scalar rules with input observations, without a
// substring allocation. Malformed input consumes one byte, as before.
template <typename Text>
static int decodeUtf8Scalar(const Text& text, int* consumed) noexcept {
    if (consumed == nullptr) return -1;
    *consumed = 1;
    if (text.empty()) return -1;
    const auto lead = static_cast<unsigned char>(text.front());
    std::size_t length = 0;
    std::uint32_t value = 0, minimum = 0;
    if (lead >= 0xC2u && lead <= 0xDFu) {
        length = 2; value = lead & 0x1Fu; minimum = 0x80u;
    } else if (lead >= 0xE0u && lead <= 0xEFu) {
        length = 3; value = lead & 0x0Fu; minimum = 0x800u;
    } else if (lead >= 0xF0u && lead <= 0xF4u) {
        length = 4; value = lead & 0x07u; minimum = 0x10000u;
    } else return -1;
    if (text.size() < length) return -1;
    for (std::size_t i = 1; i < length; ++i) {
        const auto next = static_cast<unsigned char>(text[i]);
        if ((next & 0xC0u) != 0x80u) return -1;
        value = (value << 6u) | (next & 0x3Fu);
    }
    if (value < minimum || value > 0x10FFFFu
        || (value >= 0xD800u && value <= 0xDFFFu)) return -1;
    *consumed = static_cast<int>(length);
    return static_cast<int>(value);
}

} // namespace drw_utf8_scalar

#endif // LIBDXFRW_DRW_UTF8_SCALAR_H
