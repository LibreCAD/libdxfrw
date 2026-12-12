// SPDX-License-Identifier: GPL-2.0-or-later
#include "fuzz_null_interface.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace {
constexpr std::size_t kMaxInputBytes = 1u << 20u;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                       std::size_t size) {
    if (size > kMaxInputBytes)
        return 0;

    std::string content;
    if (size != 0u)
        content.assign(reinterpret_cast<const char*>(data), size);

    FuzzNullInterface sink;
    dxfRW reader("libdxfrw-fuzz-ascii.dxf");
    (void)reader.readAscii(&sink, false, content);
    return 0;
}
