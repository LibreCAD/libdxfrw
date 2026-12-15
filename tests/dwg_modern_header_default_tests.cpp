// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include <array>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>

class HeaderProbe final : public DRW_Header {
public:
    using DRW_Header::encodeDwg;
    using DRW_Header::parseCode;
};

static bool containsUniqueBits(const dwgBufferW& body, const dwgBufferW& expected) {
    const auto bit = [](const std::vector<std::uint8_t>& bytes, std::size_t i) {
        return (bytes[i / 8u] >> (7u - i % 8u)) & 1u;
    };
    unsigned matches = 0;
    for (std::size_t pos = 0; pos + expected.bitCount() <= body.bitCount(); ++pos) {
        std::size_t i = 0;
        while (i < expected.bitCount()
               && bit(body.data(), pos + i) == bit(expected.data(), i)) ++i;
        if (i == expected.bitCount()) ++matches;
    }
    return matches == 1u;
}

// ODA header variables: four BL pairs, with three reserved BLs after
// TDUPDATE in R2004+. The expected integers are independent of split().
static bool dateWireControl(DRW::Version version) {
    HeaderProbe source;
    source.addDouble("TDCREATE", 2451545.25, 40);
    source.addDouble("TDUPDATE", 2451546.5, 40);
    source.addDouble("TDINDWG", 17.125, 40);
    source.addDouble("TDUSRTIMER", 3.75, 40);
    dwgBufferW body, handles, strings, expected;
    if (!source.encodeDwg(version, &body, &handles, &strings))
        return false;
    expected.putBitLong(2451545);
    expected.putBitLong(21600000);
    expected.putBitLong(2451546);
    expected.putBitLong(43200000);
    if (version > DRW::AC1015)
        for (unsigned i = 0; i < 3; ++i) expected.putBitLong(0);
    expected.putBitLong(17);
    expected.putBitLong(10800000);
    expected.putBitLong(3);
    expected.putBitLong(64800000);

    return containsUniqueBits(body, expected);
}

static bool headerDxfControl(DRW::Version version, bool binary) {
    constexpr std::array<const char*, 6> keys{{
        "TDCREATE", "TDUPDATE", "TDINDWG", "TDUSRTIMER", "DIMTFAC", "DIMGAP"
    }};
    constexpr std::array<double, 6> values{{
        2451545.25, 2451546.5, 17.125, 3.75, 1.375, 0.3125
    }};
    DRW_Header source;
    for (std::size_t i = 0; i < keys.size(); ++i)
        source.addDouble(keys[i], values[i], 40);

    std::stringstream stream(std::ios::in | std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer;
    if (binary) writer.reset(new dxfWriterBinary(&stream));
    else writer.reset(new dxfWriterAscii(&stream));
    source.write(writer, version);
    if (writer->hasWriteError()) return false;
    stream.seekg(0);
    std::unique_ptr<dxfReader> reader;
    if (binary) reader.reset(new dxfReaderBinary(&stream));
    else reader.reset(new dxfReaderAscii(&stream));
    HeaderProbe decoded;
    std::size_t field = keys.size();
    unsigned seen = 0;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 9) {
            field = keys.size();
            const std::string name = reader->getString();
            for (std::size_t i = 0; i < keys.size(); ++i)
                if (name == std::string("$") + keys[i]) field = i;
        }
        if (field == keys.size()) continue;
        if ((code != 9 && (code != 40 || reader->getDouble() != values[field]))
            || !decoded.parseCode(code, reader)) return false;
        if (code == 40) { ++seen; field = keys.size(); }
    }
    if (seen != keys.size()) return false;
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const auto found = decoded.vars.find(std::string("$") + keys[i]);
        if (found == decoded.vars.end() || found->second == nullptr
            || found->second->type() != DRW_Variant::DOUBLE
            || found->second->d_val() != values[i]) return false;
    }
    return true;
}

// ODA section 9 places DIMTFAC immediately before DIMGAP in the
// dimension header sequence. The asymmetric values detect a swapped field.
static bool dimensionWireControl(DRW::Version version) {
    HeaderProbe source;
    source.addDouble("DIMTFAC", 1.375, 40);
    source.addDouble("DIMGAP", 0.3125, 40);
    dwgBufferW body, handles, strings, expected;
    if (!source.encodeDwg(version, &body, &handles, &strings)) return false;
    expected.putBitDouble(1.375);
    expected.putBitDouble(0.3125);
    return containsUniqueBits(body, expected);
}

int main() {
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        if (!headerDxfControl(version, false) || !headerDxfControl(version, true)
            || !dimensionWireControl(version)) {
            std::cerr << "header projection failed " << static_cast<int>(version) << '\n';
            return 1;
        }
        if (!dateWireControl(version)) {
            std::cerr << "date wire order failed " << static_cast<int>(version) << '\n';
            return 1;
        }
        HeaderProbe header;
        header.addInt("$DIMASO", 1, 70);
        header.addInt("$DIMSHO", 0, 70);
        header.addDouble("$TDCREATE", std::numeric_limits<double>::quiet_NaN(), 40);
        dwgBufferW body, handles, strings;
        body.putRawChar8(0xA5u); handles.putRawChar8(0x5Au); strings.putRawChar8(0x3Cu);
        body.putBit(1u); handles.putBit(0u); strings.putBit(1u);
        const auto oldBody=body.data(), oldHandles=handles.data(), oldStrings=strings.data();
        const auto oldBodyPos=body.bitPos(), oldHandlesPos=handles.bitPos(), oldStringsPos=strings.bitPos();
        if (header.encodeDwg(version,&body,&handles,&strings)
            || body.data()!=oldBody || handles.data()!=oldHandles || strings.data()!=oldStrings
            || body.bitPos()!=oldBodyPos || handles.bitPos()!=oldHandlesPos || strings.bitPos()!=oldStringsPos) {
            std::cerr << "invalid-time rollback failed " << static_cast<int>(version) << '\n';return 1;
        }
        header.addDouble("$TDCREATE", 0.0, 40);
        body.reset(); handles.reset(); strings.reset();
        if (!header.encodeDwg(version,&body,&handles,&strings)) {
            std::cerr << "encode/retry failed " << static_cast<int>(version) << '\n';return 1;
        }
        dwgBuffer in(body.data().data(),body.data().size());
        if (version >= DRW::AC1027 && in.getBitLongLong()!=0u) return 1;
        const bool modern=version>=DRW::AC1027;
        if (in.getBitDouble()!=(modern?412148564080.0:0.0)
            || in.getBitDouble()!=(modern?1.0:0.0)
            || in.getBitDouble()!=(modern?1.0:0.0)
            || in.getBitDouble()!=(modern?1.0:0.0)) {
            std::cerr << "opening defaults failed " << static_cast<int>(version) << '\n';return 1;
        }
        if (version < DRW::AC1021)
            for (unsigned i=0;i<4;++i) if (!in.getCP8Text().empty()) return 1;
        if (in.getBitLong()!=24 || in.getBitLong()!=0 || in.getBit()!=1u || in.getBit()!=0u || !in.isGood()) {
            std::cerr << "following fields failed " << static_cast<int>(version) << '\n';return 1;
        }
    }
    return 0;
}
