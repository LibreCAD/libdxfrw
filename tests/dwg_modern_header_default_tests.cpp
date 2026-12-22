// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_header.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgwriter24.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include <array>
#include <memory>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <fstream>
#include <limits>

class HeaderProbe final : public DRW_Header {
public:
    using DRW_Header::encodeDwg;
    using DRW_Header::parseCode;
    using DRW_Header::parseDwgBody;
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

template <typename T, std::size_t N>
static bool headerDxfControl(DRW::Version version, bool binary,
                             const std::array<const char*, N>& keys,
                             const std::array<T, N>& values, int valueCode) {
    constexpr bool floating = std::is_same<T, double>::value;
    DRW_Header source;
    for (std::size_t i = 0; i < N; ++i) {
        if constexpr (floating) source.addDouble(keys[i], values[i], valueCode);
        else source.addInt(keys[i], values[i], valueCode);
    }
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
    std::size_t field = N, seen = 0;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 9) {
            field = N;
            const std::string name = reader->getString();
            for (std::size_t i = 0; i < N; ++i)
                if (name == std::string("$") + keys[i]) field = i;
        }
        if (field == N) continue;
        const T value = code == valueCode
            ? (floating ? static_cast<T>(reader->getDouble())
                        : static_cast<T>(reader->getInt32())) : T{};
        if ((code != 9 && (code != valueCode || value != values[field]))
            || !decoded.parseCode(code, reader)) return false;
        if (code == valueCode) { ++seen; field = N; }
    }
    if (seen != N) return false;
    for (std::size_t i = 0; i < N; ++i) {
        const auto found = decoded.vars.find(std::string("$") + keys[i]);
        if (found == decoded.vars.end() || !found->second) return false;
        const auto& value = *found->second;
        if constexpr (floating) {
            if (value.type() != DRW_Variant::DOUBLE || value.d_val() != values[i]) return false;
        } else {
            if (value.type() != DRW_Variant::INTEGER || value.i_val() != values[i]) return false;
        }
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

// ODA section 9: TREEDEPTH, LUNITS, LUPREC, AUNITS, AUPREC, ATTMODE.
static bool unitsWireControl(DRW::Version version) {
    HeaderProbe source;
    source.addInt("TREEDEPTH", 3020, 70);
    source.addInt("LUNITS", 4, 70);
    source.addInt("LUPREC", 7, 70);
    source.addInt("AUNITS", 3, 70);
    source.addInt("AUPREC", 5, 70);
    source.addInt("ATTMODE", 2, 70);
    dwgBufferW body, handles, strings, expected;
    if (!source.encodeDwg(version, &body, &handles, &strings)) return false;
    for (const auto value : {3020, 4, 7, 3, 5, 2})
        expected.putBitShort(static_cast<std::uint16_t>(value));
    return containsUniqueBits(body, expected);
}


class HeaderStringStreamProbe : public dwgWriter24 {
public:
    using dwgWriter24::appendR2007StringStream;
};

// Build a bounded HEADER body with independent hard-pointer tokens in the
// final three slots. ODA §9 orders these as INTERFEREOBJVS, INTERFEREVPVS,
// DRAGVS. The ordinary encoder cannot supply unqualified nonnull targets.
static bool visualStyleReferenceControl(DRW::Version version, int mode) {
    constexpr std::array<const char*, 3> names{{
        "$INTERFEREOBJVS", "$INTERFEREVPVS", "$DRAGVS"}};
    constexpr std::array<int, 3> codes{{345, 346, 349}};
    constexpr std::array<std::uint64_t, 3> refs{{0x1111u, 0x2222u, 0x3333u}};
    HeaderProbe source;
    source.addInt("CEPSNTYPE", 3, 380);
    dwgBufferW data, handles, strings;
    if (!source.encodeDwg(version, &data, &handles, &strings)) return false;
    const auto& tokens = handles.handleOccurrences();
    if (tokens.size() < 9u) return false;
    const auto first = tokens.size() - 3u;
    dwgBufferW patched;
    std::uint64_t cursor = 0;
    const auto copyBits = [&](std::uint64_t end) {
        while (cursor < end) {
            patched.putBit((handles.data()[cursor / 8u] >> (7u - cursor % 8u)) & 1u);
            ++cursor;
        }
    };
    // Five model/paper space and linetype handles follow CPSNID.
    const auto& plotToken = tokens[first - 6u];
    constexpr std::array<std::uint64_t, 5> following{{0x18u, 0x17u, 0x10u, 0x0Fu, 0x11u}};
    for (std::size_t i = 0; i < following.size(); ++i)
        if (tokens[first - 5u + i].reference != following[i]) return false;
    if (plotToken.code != 5u || plotToken.reference != 0u) return false;
    copyBits(plotToken.startBit);
    patched.putFixedHandle(5u, 2u, 0x4444u);
    cursor = plotToken.endBit;
    for (std::size_t i = 0; i < 3u; ++i) {
        const auto& token = tokens[first + i];
        if (token.code != 5u || token.reference != 0u) return false;
        copyBits(token.startBit);
        const bool wide = mode == 1 && i == 1u;
        const bool wrongRole = mode == 2 && i == 2u;
        patched.putFixedHandle(wrongRole ? 4u : 5u, wide ? 5u : 2u,
                               wide ? UINT64_C(0x100000001) : refs[i]);
        cursor = token.endBit;
    }
    copyBits(handles.bitCount());
    data.alignToByte();
    strings.alignToByte();
    patched.alignToByte();
    if (!HeaderStringStreamProbe::appendR2007StringStream(data, strings, true))
        return false;
    dwgBufferW section;
    for (int i = 0; i < 16; ++i) section.putRawChar8(0);
    section.putRawLong32(0);
    const bool highSize = version >= DRW::AC1027;
    if (highSize) section.putRawLong32(0);
    section.putRawLong32(32u + static_cast<std::uint32_t>(data.size() * 8u));
    section.putBytes(data.data().data(), data.size());
    section.putBytes(patched.data().data(), patched.size());
    section.patchRawLong32(16u, static_cast<std::uint32_t>(section.size() - 20u));
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBuffer input(section.data().data(), section.size(), &codec);
    if (!input.setPosition(16u)) return false;
    dwgBuffer handleInput(section.data().data(), section.size(), &codec);
    HeaderProbe decoded;
    if (!decoded.parseDwgBody(version, &input, &handleInput, highSize ? 6u : 0u, false))
        return false;
    std::uint64_t plotStyle = 0;
    bool hasPlotStyle = false;
    if (!decoded.getDxfPlotStyleIdHandle(plotStyle, hasPlotStyle)
        || !hasPlotStyle || plotStyle != 0x4444u) return false;
    for (std::size_t i = 0; i < names.size(); ++i) {
        const auto it = decoded.vars.find(names[i]);
        if (it == decoded.vars.end() || !it->second || it->second->code() != codes[i])
            return false;
        std::uint32_t handle = 0;
        bool present = false;
        const bool valid = decoded.getDxfVisualStyleReferenceHandle(names[i], handle, present);
        const bool invalid = (mode == 1 && i == 1u) || (mode == 2 && i == 2u);
        if (invalid) {
            const std::string expected = mode == 1 ? "100000001" : "-1";
            if (valid || it->second->type() != DRW_Variant::STRING
                || std::string(it->second->c_str()) != expected)
                return false;
        } else if (!valid || !present || handle != refs[i]) {
            return false;
        }
    }
    if (mode == 0) {
        for (bool binary : {false, true}) {
            std::stringstream stream(std::ios::in | std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer;
            if (binary) writer.reset(new dxfWriterBinary(&stream));
            else writer.reset(new dxfWriterAscii(&stream));
            decoded.write(writer, version);
            if (writer->hasWriteError()) return false;
            stream.seekg(0);
            std::unique_ptr<dxfReader> reader;
            if (binary) reader.reset(new dxfReaderBinary(&stream));
            else reader.reset(new dxfReaderAscii(&stream));
            std::size_t seen = 0;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code != 9) continue;
                const std::string name = reader->getString();
                for (std::size_t i = 0; i < names.size(); ++i) {
                    if (name != names[i]) continue;
                    int valueCode = 0;
                    if (!reader->readRec(&valueCode) || valueCode != codes[i]
                        || reader->getString() != std::array<const char*, 3>{{"1111", "2222", "3333"}}[i])
                        return false;
                    ++seen;
                }
            }
            if (seen != names.size()) return false;
        }
    }
    dwgBufferW out, outHandles, outStrings;
    out.putRawChar8(0xA5u); outHandles.putRawChar8(0x5Au); outStrings.putRawChar8(0x3Cu);
    const auto oldBody = out.data(), oldHandles = outHandles.data(), oldStrings = outStrings.data();
    if (decoded.encodeDwg(version, &out, &outHandles, &outStrings)
        || out.data() != oldBody || outHandles.data() != oldHandles || outStrings.data() != oldStrings)
        return false;
    for (std::size_t i = 0; i < names.size(); ++i)
        decoded.addStr(names[i], "0", codes[i]);
    // The plot style reference alone must still refuse without changing output.
    if (decoded.encodeDwg(version, &out, &outHandles, &outStrings)
        || out.data() != oldBody || outHandles.data() != oldHandles || outStrings.data() != oldStrings)
        return false;
    decoded.addStr("$CEPSNID", "0", 390);
    return decoded.encodeDwg(version, &out, &outHandles, &outStrings);
}


// The independent oracle supplies a bounded HEADER section. Report the
// decoded values before write() consumes them, then emit a complete section.
static int convertUnitHeader(int argc, char** argv) {
    if (argc != 7) return 2;
    constexpr std::array<const char*, 6> names{{"AC1015", "AC1018", "AC1021",
        "AC1024", "AC1027", "AC1032"}};
    constexpr std::array<DRW::Version, 6> versions{{DRW::AC1015, DRW::AC1018,
        DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    std::size_t index = 0;
    while (index < names.size() && std::string(argv[2]) != names[index]) ++index;
    if (index == names.size()) return 2;
    const bool binaryInput = std::string(argv[3]) == "binary";
    const bool binaryOutput = std::string(argv[4]) == "binary";
    std::ifstream input(argv[5], std::ios::binary);
    if (!input) return 3;
    if (binaryInput) input.seekg(22);
    std::unique_ptr<dxfReader> reader;
    if (binaryInput) reader.reset(new dxfReaderBinary(&input));
    else reader.reset(new dxfReaderAscii(&input));
    HeaderProbe header;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0 && reader->getString() == "ENDSEC") break;
        if ((code == 9 || code == 70 || code == 1) && !header.parseCode(code, reader)) return 4;
    }
    const std::vector<const char*> keys = std::string(argv[1]) == "--convert-more-header"
        ? std::vector<const char*>{"$PLINEGEN", "$PSLTSCALE", "$USRTIMER", "$SKPOLY",
                                  "$ANGDIR", "$SPLFRAME", "$PLIMCHECK", "$VISRETAIN", "$DISPSILH"}
        : std::string(argv[1]) == "--convert-flag-header" ? std::vector<const char*>{"$ORTHOMODE", "$REGENMODE", "$FILLMODE", "$QTEXTMODE",
                                  "$MIRRTEXT", "$LIMCHECK", "$ATTMODE"}
        : std::vector<const char*>{"$LUNITS", "$LUPREC", "$AUNITS", "$AUPREC"};
    for (const char* key : keys) {
        const auto found = header.vars.find(key);
        if (found == header.vars.end() || !found->second
            || found->second->type() != DRW_Variant::INTEGER) return 5;
        std::cout << key << "=" << found->second->i_val() << "\n";
    }
    std::ofstream output(argv[6], std::ios::binary);
    if (!output) return 6;
    if (binaryOutput) {
        output.write("AutoCAD Binary DXF\r\n\x1a", 21);
        output.put('\0');
    }
    std::unique_ptr<dxfWriter> writer;
    if (binaryOutput) writer.reset(new dxfWriterBinary(&output));
    else writer.reset(new dxfWriterAscii(&output));
    writer->writeString(0, "SECTION");
    header.write(writer, versions[index]);
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return writer->hasWriteError() || !output ? 7 : 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && (std::string(argv[1]) == "--convert-unit-header"
                     || std::string(argv[1]) == "--convert-flag-header"
                     || std::string(argv[1]) == "--convert-more-header"))
        return convertUnitHeader(argc, argv);
    constexpr std::array<const char*, 6> realKeys{{
        "TDCREATE", "TDUPDATE", "TDINDWG", "TDUSRTIMER", "DIMTFAC", "DIMGAP"}};
    constexpr std::array<double, 6> realValues{{
        2451545.25, 2451546.5, 17.125, 3.75, 1.375, 0.3125}};
    constexpr std::array<const char*, 4> unitKeys{{"LUNITS", "LUPREC", "AUNITS", "AUPREC"}};
    constexpr std::array<int, 4> unitValues{{4, 7, 3, 5}};
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        if (!headerDxfControl(version, false, realKeys, realValues, 40)
            || !headerDxfControl(version, true, realKeys, realValues, 40)
            || !headerDxfControl(version, false, unitKeys, unitValues, 70)
            || !headerDxfControl(version, true, unitKeys, unitValues, 70)
            || !dimensionWireControl(version) || !unitsWireControl(version)) {
            std::cerr << "header projection failed " << static_cast<int>(version) << '\n';
            return 1;
        }
        if (version >= DRW::AC1021) {
            for (int mode = 0; mode < 3; ++mode) {
                if (!visualStyleReferenceControl(version, mode)) {
                    std::cerr << "visual style reference control failed "
                              << static_cast<int>(version) << " mode " << mode << '\n';
                    return 1;
                }
            }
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
