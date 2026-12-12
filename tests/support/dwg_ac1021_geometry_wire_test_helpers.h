// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgwriter21.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

class DwgBlockRecordXrefWireTestAccess {
public:
    static bool frame(dwgWriter21& writer, std::uint32_t handle,
                      std::vector<std::uint8_t>& body) {
        const auto it = std::find_if(
            writer.m_objectMap.cbegin(), writer.m_objectMap.cend(),
            [handle](const auto& item) { return item.first == handle; });
        if (it == writer.m_objectMap.cend())
            return false;
        const auto& bytes = writer.m_buf.data();
        if (it->second >= bytes.size())
            return false;
        dwgBuffer frameBytes(const_cast<std::uint8_t*>(
            bytes.data() + it->second), bytes.size() - it->second);
        const std::int32_t length = frameBytes.getModularShort();
        const std::size_t offset = frameBytes.getPosition();
        if (!frameBytes.isGood() || length <= 0
            || offset + static_cast<std::size_t>(length) + 2u
                > bytes.size() - it->second)
            return false;
        body.assign(bytes.begin() + static_cast<std::ptrdiff_t>(
                        it->second + offset),
                    bytes.begin() + static_cast<std::ptrdiff_t>(
                        it->second + offset + static_cast<std::size_t>(length)));
        return true;
    }
};

inline bool patchRawLong32(std::vector<std::uint8_t>& body,
                           std::uint64_t fieldStartBit,
                           std::uint32_t value) {
    dwgBufferW encoded;
    encoded.putRawLong32(value);
    if (!encoded.isGood() || encoded.bitCount() != 32u
        || fieldStartBit + 32u > body.size() * 8u)
        return false;
    dwgBuffer bits(encoded.data().data(), encoded.data().size());
    for (std::uint64_t i = 0u; i < 32u; ++i) {
        const std::uint64_t targetBit = fieldStartBit + i;
        const std::size_t byteIndex = static_cast<std::size_t>(targetBit / 8u);
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(targetBit & 7u)));
        if (bits.getBit() != 0u)
            body[byteIndex] = static_cast<std::uint8_t>(body[byteIndex] | mask);
        else
            body[byteIndex] = static_cast<std::uint8_t>(body[byteIndex] & ~mask);
    }
    return bits.isGood();
}

// Read the patched field independently of the fixture encoder.
inline bool objectSizeEquals(const std::vector<std::uint8_t>& body,
                             std::uint64_t fieldStartBit,
                             std::uint32_t expected) {
    dwgBuffer input(body.data(), body.size());
    if (!input.setPosition(fieldStartBit / 8u))
        return false;
    input.setBitPos(static_cast<std::uint8_t>(fieldStartBit % 8u));
    const std::uint32_t actual = input.getRawLong32();
    return input.isGood() && actual == expected;
}

inline bool onlyObjectSizeChanged(const std::vector<std::uint8_t>& original,
                                  const std::vector<std::uint8_t>& changed,
                                  std::uint64_t fieldStartBit) {
    if (original.size() != changed.size())
        return false;
    for (std::uint64_t bit = 0u; bit < original.size() * 8u; ++bit) {
        if (bit >= fieldStartBit && bit < fieldStartBit + 32u)
            continue;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        if ((original[static_cast<std::size_t>(bit / 8u)] & mask)
            != (changed[static_cast<std::size_t>(bit / 8u)] & mask))
            return false;
    }
    return true;
}

inline bool replaceBitDouble(std::vector<std::uint8_t>& body, double from,
                             double to) {
    dwgBufferW source;
    dwgBufferW replacement;
    source.putBitDouble(from);
    replacement.putBitDouble(to);
    if (!source.isGood() || !replacement.isGood()
        || source.bitCount() != replacement.bitCount())
        return false;
    const std::size_t fieldBits = source.bitCount();
    const auto bitAt = [](const std::vector<std::uint8_t>& bytes,
                          std::size_t bit) {
        return (bytes[bit / 8u] >> (7u - bit % 8u)) & 1u;
    };
    for (std::size_t start = 0; start + fieldBits <= body.size() * 8u;
         ++start) {
        bool matches = true;
        for (std::size_t offset = 0; offset < fieldBits; ++offset) {
            if (bitAt(body, start + offset) != bitAt(source.data(), offset)) {
                matches = false;
                break;
            }
        }
        if (!matches)
            continue;
        for (std::size_t offset = 0; offset < fieldBits; ++offset) {
            const std::size_t target = start + offset;
            const auto mask = static_cast<std::uint8_t>(
                0x80u >> (target % 8u));
            if (bitAt(replacement.data(), offset) != 0u)
                body[target / 8u] |= mask;
            else
                body[target / 8u] &= static_cast<std::uint8_t>(~mask);
        }
        return true;
    }
    return false;
}
