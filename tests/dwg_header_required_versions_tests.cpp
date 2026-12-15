// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgwriter27.h"
#include "intern/dwgwriter32.h"

#include <cstdint>
#include <iostream>
#include <limits>
#include <vector>

namespace {
struct Header : DRW_Header {
    using DRW_Header::encodeDwg;
    using DRW_Header::parseDwg;
};

// Replace the initial zero BLL in an independently assembled HEADER section.
// The added byte shifts the remaining fields; update both size fields and CRC.
template<class Writer>
bool readValue(DRW::Version version, std::uint8_t maintenance,
               std::uint64_t value) {
    Header source;
    source.addInt("$TREEDEPTH", 1234, 70);
    Writer writer(nullptr, &source);
    if (!writer.writeDwgHeader()) return false;
    const auto bytes = writer.buffer();
    if (bytes.size() < 46u || (bytes[28] & 0xE0u) != 0u) return false;
    unsigned count = 0u;
    for (auto n = value; n; n >>= 8u) ++count;
    if (count > 7u) return false;
    dwgBufferW patched;
    patched.putBytes(bytes.data(), 28u);
    patched.put3Bits(static_cast<std::uint8_t>(count));
    for (unsigned i = 0; i < count; ++i)
        patched.putRawChar8(static_cast<std::uint8_t>(value >> (8u * i)));
    for (std::size_t bit = 28u * 8u + 3u; bit < (bytes.size() - 18u) * 8u; ++bit)
        patched.putBit((bytes[bit / 8u] >> (7u - bit % 8u)) & 1u);
    if (!patched.isGood()) return false;
    patched.patchRawLong32(16u, static_cast<std::uint32_t>(patched.size() - 24u));
    const std::uint32_t bits = std::uint32_t(bytes[24]) | (std::uint32_t(bytes[25]) << 8u)
        | (std::uint32_t(bytes[26]) << 16u) | (std::uint32_t(bytes[27]) << 24u);
    patched.patchRawLong32(24u, bits + 8u * count);
    const auto crc = patched.crc16(0xC0C1u, 16u, patched.size());
    patched.putRawShort16(crc);
    patched.putBytes(bytes.data() + bytes.size() - 16u, 16u);
    const auto& section = patched.data();
    dwgBuffer data(section.data(), section.size()), handles(section.data(), section.size());
    if (!data.setPosition(16u) || !handles.setPosition(16u)) return false;
    Header decoded;
    if (!decoded.parseDwg(version, &data, &handles, maintenance)) return false;
    const auto required = decoded.vars.find("$REQUIREDVERSIONS");
    const auto tree = decoded.vars.find("TREEDEPTH");
    return required != decoded.vars.end() && required->second
        && required->second->type() == DRW_Variant::INTEGER64
        && required->second->code() == 160
        && static_cast<std::uint64_t>(required->second->i64_val()) == value
        && tree != decoded.vars.end() && tree->second && tree->second->i_val() == 1234;
}

bool writeControls() {
    for (const auto version : {DRW::AC1015, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (unsigned scenario = 0; scenario < 7u; ++scenario) {
            Header h;
            if (scenario == 1u) h.addInt64("$REQUIREDVERSIONS", 7, 160);
            if (scenario == 2u) h.addInt64("REQUIREDVERSIONS", (std::int64_t(1) << 56u), 160);
            if (scenario == 3u) h.addInt("$REQUIREDVERSIONS", 0, 160);
            if (scenario == 4u) h.addInt64("$REQUIREDVERSIONS", 0, 160);
            if (scenario == 5u) h.addInt64("$REQUIREDVERSIONS", -1, 160);
            if (scenario == 6u) h.addInt64("$REQUIREDVERSIONS", 0, 159);
            dwgBufferW data, handles, strings;
            data.putRawChar8(0xA5u);
            handles.putRawChar8(0x5Au);
            strings.putRawChar8(0x33u);
            const auto d = data.data(), r = handles.data(), s = strings.data();
            const bool accepted = h.encodeDwg(version, &data, &handles, &strings);
            if (scenario == 0u || scenario == 4u) {
                if (!accepted) return false;
            } else {
                if (accepted || data.data() != d || handles.data() != r || strings.data() != s)
                    return false;
                h.addInt64("$REQUIREDVERSIONS", 0, 160);
                h.addInt64("REQUIREDVERSIONS", 0, 160);
                if (!h.encodeDwg(version, &data, &handles, &strings)) return false;
            }
        }
    }
    return true;
}
}

int main() {
    for (const auto value : {std::uint64_t(0), std::uint64_t(7),
                             (std::uint64_t(1) << 56u) - 1u}) {
        if (!readValue<dwgWriter27>(DRW::AC1027, 6u, value)
            || !readValue<dwgWriter32>(DRW::AC1032, 0u, value)) {
            std::cerr << "REQUIREDVERSIONS source field or following sentinel lost\n";
            return 1;
        }
    }
    if (!writeControls()) {
        std::cerr << "REQUIREDVERSIONS write admission or atomic retry failed\n";
        return 1;
    }
    return 0;
}
