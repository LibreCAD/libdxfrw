// SPDX-License-Identifier: GPL-2.0-or-later
#include "fuzz_null_interface.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace {
constexpr char kBinaryDxfSentinel[] = "AutoCAD Binary DXF\r\n\x1a\0";
constexpr std::size_t kSentinelBytes = sizeof(kBinaryDxfSentinel) - 1u;
constexpr std::size_t kMaxInputBytes = (1u << 20u) - kSentinelBytes;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                       std::size_t size) {
    if (size > kMaxInputBytes)
        return 0;

    std::string content(kBinaryDxfSentinel, kSentinelBytes);
    if (size != 0u)
        content.append(reinterpret_cast<const char*>(data), size);

    FuzzNullInterface sink;
    dxfRW reader("libdxfrw-fuzz-binary.dxf");
    (void)reader.readBuffer(&sink, false, content);
    return 0;
}
