// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include "drw_base.h"

namespace dwgCountReferenceFixture {
inline dwgHandle makeReference(std::uint8_t role, std::uint32_t value,
                               std::uint8_t zeroRole) {
    dwgHandle result;
    result.code = value == 0u ? zeroRole : role;
    result.size = 0u;
    result.ref = value;
    result.ref64 = value;
    for (std::uint32_t remaining = value; remaining != 0u;
         remaining >>= 8u)
        ++result.size;
    return result;
}
} // namespace dwgCountReferenceFixture
