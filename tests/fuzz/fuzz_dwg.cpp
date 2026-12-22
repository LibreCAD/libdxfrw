// SPDX-License-Identifier: GPL-2.0-or-later
#include "fuzz_null_interface.h"

#include "libdwgr.h"

#include <cstddef>
#include <cstdint>

namespace {
constexpr std::size_t kMaxInputBytes = 1u << 20u;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                       std::size_t size) {
    if (size < 6u || size > kMaxInputBytes)
        return 0;

    FuzzNullInterface sink;
    dwgRW reader("libdxfrw-fuzz.dwg");
    (void)reader.readBuffer(data, static_cast<std::uint64_t>(size), &sink,
                            false);
    return 0;
}
