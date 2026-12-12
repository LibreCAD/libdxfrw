// SPDX-License-Identifier: GPL-2.0-or-later
#include "intern/dxf_hex.h"
#include "intern/dxfnumber.h"

#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#if (defined(_MSVC_LANG) && _MSVC_LANG >= 201703L) || __cplusplus >= 201703L
#include <charconv>
#include <system_error>
#include <sstream>
#include "drw_header.h"
#include "intern/dxf_staged_output.h"
#include "intern/dxfreader.h"
#define LIBDXFRW_TEST_HAS_CHARCONV 1
#endif

namespace {
template <typename UInt>
bool expect(const std::string& text, bool valid, UInt expected) {
    const UInt sentinel = static_cast<UInt>(37);
    UInt actual = sentinel;
    const bool success = DxfHex::parse(text.data(), text.data() + text.size(), actual);
    if (success != valid || actual != (valid ? expected : sentinel)) {
        std::cerr << "hex parse mismatch: input size=" << text.size() << '\n';
        return false;
    }
    return true;
}

template <typename UInt>
bool expectPrefix(const std::string& text, std::size_t digits, UInt expected) {
    const UInt sentinel = static_cast<UInt>(37);
    UInt actual = sentinel;
    const char* first = text.data();
    const char* parsed = DxfHex::parsePrefix(first, first + text.size(), actual);
    return parsed == (digits != 0u ? first + digits : nullptr)
        && actual == (digits != 0u ? expected : sentinel);
}

template <typename Int>
bool expectSignedDecimal(const std::string& text, std::size_t consumed, Int expected) {
    const Int sentinel = static_cast<Int>(37);
    Int actual = sentinel;
    const char* begin = text.data();
    const char* end = DxfNumeric::parseSignedDecimalPrefix(begin, begin + text.size(), actual);
    return end == (consumed != 0u ? begin + consumed : nullptr)
        && actual == (consumed != 0u ? expected : sentinel);
}

#ifdef LIBDXFRW_TEST_HAS_CHARCONV
template <typename UInt>
bool compare(const std::string& text) {
    const UInt sentinel = static_cast<UInt>(37);
    UInt actual = sentinel;
    UInt reference = sentinel;
    const char* first = text.data();
    const char* last = first + text.size();
    const auto parsed = std::from_chars(first, last, reference, 16);
    const bool prefixExpected = parsed.ec == std::errc{};
    const bool expected = prefixExpected && parsed.ptr == last;
    const bool success = DxfHex::parse(first, last, actual);
    UInt prefix = sentinel;
    const char* consumed = DxfHex::parsePrefix(first, last, prefix);
    return success == expected && (expected ? actual == reference : actual == sentinel)
        && consumed == (prefixExpected ? parsed.ptr : nullptr)
        && prefix == reference;
}

template <typename Int>
bool compareSignedDecimal(const std::string& text) {
    Int reference = 37;
    Int actual = 37;
    const char* first = text.data();
    const char* last = first + text.size();
    const auto parsed = std::from_chars(first, last, reference);
    const char* consumed = DxfNumeric::parseSignedDecimalPrefix(first, last, actual);
    return consumed == (parsed.ec == std::errc{} ? parsed.ptr : nullptr)
        && actual == reference;
}

bool checkGroupCodeState(const std::string& code, bool valid, int expected) {
    const auto bytes = code + "\nvalue\n";
    const dxfRW::DxfObjectsWriteView view{bytes, DRW::AC1027, false, "UTF-8",
        dxfRW::DxfCompatibilityProfile::StandaloneSafe};
    dx_standard_output::RecordCursor cursor(bytes, view);
    dx_standard_output::RecordCursor::Token token;
    return cursor.next(token) == valid && token.code == expected
        && token.text == (valid ? "value" : "")
        && cursor.position() == (valid ? bytes.size() : code.size() + 1u);
}


// Exercise the index through the same staged framing used by production.
// The view and index are kept alive together: stored bodies are borrowed.
bool checkSelectedRecordIndex(bool binary) {
    using Index = dx_standard_output::SelectedRecordIndex;
    auto token = [binary](int code, std::string_view value) {
        if (!binary) return std::to_string(code) + "\n" + std::string(value) + "\n";
        std::string bytes;
        bytes.push_back(static_cast<char>(code & 0xff));
        bytes.push_back(static_cast<char>((code >> 8) & 0xff));
        if (code == 280 || code == 281) {
            // Only the modeled DICTIONARY below uses these fields.
            // Binary DICTIONARY 280/281 values occupy one byte.
            bytes.push_back(value == "1" ? '\1' : '\0');
            return bytes;
        }
        bytes.append(value.data(), value.size());
        bytes.push_back('\0');
        return bytes;
    };
    if (binary && (token(280, "1") != std::string("\x18\x01\x01", 3)
        || token(281, "1") != std::string("\x19\x01\x01", 3)))
        return false;
    auto record = [&](std::string_view name, std::string_view handle,
                      std::string_view value, bool reorder) {
        std::string bytes = token(0, name);
        if (reorder) bytes += token(330, "A");
        bytes += token(5, handle);
        if (!reorder) bytes += token(330, "A");
        bytes += token(100, "AcDbSymbolTableRecord") + token(2, value);
        return bytes;
    };
    const auto app = record("APPID", "11", "APP", false);
    const auto ltype = record("LTYPE", "22", "LINE", true);
    const auto other = record("LAYER", "33", "OTHER", false);
    // Duplicate unrelated records remain outside this index's selection.
    const std::string original = app + other + other + ltype;
    const std::string reordered = ltype + other + app + other;
    const std::string duplicate = original + app;
    const std::string missing = app + other;
    const std::string truncated = original.substr(0u, original.size() - 1u);
    const auto makeView = [&](const std::string& bytes) {
        return dxfRW::DxfObjectsWriteView{bytes, DRW::AC1027, binary, "UTF-8",
            dxfRW::DxfCompatibilityProfile::StandaloneSafe};
    };
    const std::vector<Index::Key> keys{{"APPID", 0x11u}, {"LTYPE", 0x22u}};
    auto check = [&](const Index& index) {
        const auto visit = [](std::uint32_t expected, std::string_view value) {
            return [=](const dx_standard_output::Shape& shape, std::string_view body) {
                return shape.handle == expected && body.find(value) != std::string_view::npos;
            };
        };
        return index.visit("APPID", 0x11u, visit(0x11u, "APP"))
            && index.visit("LTYPE", 0x22u, visit(0x22u, "LINE"))
            && !index.visit("LAYER", 0x33u, visit(0x33u, "OTHER"));
    };
    Index index;
    if (!index.build(makeView(original), keys) || !check(index)
        || index.build(makeView(duplicate), keys) || !check(index)
        || index.build(makeView(missing), keys) || !check(index)
        || index.build(makeView(truncated), keys) || !check(index)
        || index.build(makeView(original), {{"APPID", 0x11u}, {"APPID", 0x11u}}) || !check(index)
        || index.build(makeView(original), {{std::string(Index::maxNameBytes + 1u, 'A'), 1u}}) || !check(index))
        return false;
    std::vector<Index::Key> overflow(Index::maxRecords + 1u, {"APPID", 0x11u});
    if (index.build(makeView(original), overflow) || !check(index)
        || !index.build(makeView(reordered), keys) || !check(index)) return false;
    // Corrected retry succeeds and uses the new view, not the former bodies.
    if (!index.build(makeView(original), keys) || !check(index)) return false;
    const std::string dictionary = token(0, "DICTIONARY") + token(5, "44")
        + token(330, "1") + token(100, "AcDbDictionary")
        + token(280, "1") + token(281, "1");
    Index modeled;
    return modeled.build(makeView(dictionary), {{"DICTIONARY", 0x44u}})
        && modeled.visit("DICTIONARY", 0x44u, [](const auto& shape, std::string_view) {
            return shape.kind == dx_standard_output::Family::Dictionary
                && shape.valid && shape.handle == 0x44u && shape.self == 1u
                && shape.owner == 1u && shape.subclass == 1u
                && shape.hardOwner == 1u && shape.cloning == 1u;
        });
}

bool checkReader(const std::string& text, bool typed, bool raw,
                 std::uint32_t expected) {
    // Group 1 is a text carrier so the reader does not prevalidate it as a
    // handle before the two independently scoped handle queries below.
    std::istringstream stream("1\n" + text + "\n");
    dxfReaderAscii reader(&stream);
    int code = 0;
    return reader.readRec(&code) && code == 1 &&
        reader.isValidHandleString() == typed &&
        reader.isValidHandleLexeme() == raw &&
        reader.getHandleString() == (typed ? expected : 0u);
}

bool checkHeader(const std::string& text, bool valid, std::uint32_t expected) {
    DRW_Header header;
    header.addStr("$INTERFEREOBJVS", text, 345);
    std::uint32_t handle = 77;
    bool present = false;
    const bool success = header.getDxfVisualStyleReferenceHandle(
        "$INTERFEREOBJVS", handle, present);
    return success == valid && (valid ? present && handle == expected : !present && handle == 0u);
}

struct HeaderReference {
    bool valid;
    bool present;
    std::uint64_t handle;
};

bool checkHeaderHandleQueries(const std::string& text, const HeaderReference& material,
                              const HeaderReference& plot) {
    DRW_Header header;
    header.addStr("$CMATERIAL", text, 347);
    header.addStr("$CEPSNID", text, 390);
    std::uint32_t materialHandle = 77u;
    std::uint64_t plotHandle = 77u;
    bool materialPresent = false;
    bool plotPresent = false;
    return header.getDxfMaterialReferenceHandle(materialHandle, materialPresent) == material.valid
        && materialPresent == material.present && materialHandle == material.handle
        && header.getDxfPlotStyleIdHandle(plotHandle, plotPresent) == plot.valid
        && plotPresent == plot.present && plotHandle == plot.handle;
}
#endif
}

int main() {
    using U32 = std::uint32_t;
    using U64 = std::uint64_t;
    if (DxfNumeric::formatHex(0u) != "0" ||
        DxfNumeric::formatHex(0xAu) != "A" ||
        DxfNumeric::formatHex(0x10u) != "10" ||
        DxfNumeric::formatHex(0xFFFFFFFFu) != "FFFFFFFF" ||
        DxfNumeric::formatHex((std::numeric_limits<U64>::max)()) !=
            "FFFFFFFFFFFFFFFF") {
        std::cerr << "hex formatting boundary mismatch\n";
        return 5;
    }
    // Exhaust the short domain for both strict C++14 and C++17 builds.
    for (std::uint32_t number = 0; number <= 0xFFFFu; ++number) {
        const std::string text = DxfNumeric::formatHex(number);
        U32 parsed = 0;
        if (!DxfHex::parse(text.data(), text.data() + text.size(), parsed) ||
            parsed != number || (text.size() > 1 && text[0] == '0')) {
            std::cerr << "hex formatting round-trip mismatch\n";
            return 6;
        }
    }
    if (!expect<U32>("", false, 0) || !expect<U32>("0", true, 0) ||
        !expect<U32>("aB3", true, 0xAB3u) ||
        !expect<U32>("FFFFFFFF", true, (std::numeric_limits<U32>::max)()) ||
        !expect<U32>("100000000", false, 0) ||
        !expect<U32>("0000000000000000000001", true, 1) ||
        !expect<U64>("FFFFFFFFFFFFFFFF", true, (std::numeric_limits<U64>::max)()) ||
        !expect<U64>("10000000000000000", false, 0) ||
        !expect<U64>("0000000000000000000000000001", true, 1) ||
        !expect<U64>("+1", false, 0) || !expect<U64>("-1", false, 0) ||
        !expect<U64>(" 1", false, 0) || !expect<U64>("0x1", false, 0) ||
        !expect<U64>("1G", false, 0) ||
        !expect<U64>(std::string("12\0A", 4), false, 0))
        return 1;
    if (!expectPrefix<U32>("", 0, 0) ||
        !expectPrefix<U32>("+1", 0, 0) ||
        !expectPrefix<U32>("000ABG", 5, 0xABu) ||
        !expectPrefix<U32>("000FFFFFFFF!", 11, 0xFFFFFFFFu) ||
        !expectPrefix<U32>("100000000!", 0, 0) ||
        !expectPrefix<U64>(std::string("12\0A", 4), 2, 0x12u) ||
        !expectPrefix<U64>("FFFFFFFFFFFFFFFFZ", 16, (std::numeric_limits<U64>::max)()) ||
        !expectPrefix<U64>("10000000000000000Z", 0, 0))
        return 8;
    using I32 = std::int32_t;
    using I64 = std::int64_t;
    if (!expectSignedDecimal<I32>("", 0, 0) ||
        !expectSignedDecimal<I32>("+1", 0, 0) ||
        !expectSignedDecimal<I32>(" 1", 0, 0) ||
        !expectSignedDecimal<I32>("-", 0, 0) ||
        !expectSignedDecimal<I32>("0000000000000000000000000012x", 28, 12) ||
        !expectSignedDecimal<I32>("-0x", 2, 0) ||
        !expectSignedDecimal<I32>("2147483647!", 10, (std::numeric_limits<I32>::max)()) ||
        !expectSignedDecimal<I32>("-2147483648!", 11, (std::numeric_limits<I32>::min)()) ||
        !expectSignedDecimal<I32>("2147483648", 0, 0) ||
        !expectSignedDecimal<I32>("-2147483649", 0, 0) ||
        !expectSignedDecimal<I64>("9223372036854775807!", 19, (std::numeric_limits<I64>::max)()) ||
        !expectSignedDecimal<I64>("-9223372036854775808!", 20, (std::numeric_limits<I64>::min)()) ||
        !expectSignedDecimal<I64>("9223372036854775808", 0, 0) ||
        !expectSignedDecimal<I64>("-9223372036854775809", 0, 0)) {
        std::cerr << "signed decimal prefix boundary mismatch\n";
        return 11;
    }

    // The buffer is intentionally not null-terminated at the selected end.
    const char bounded[] = {'A', '1', 'f', 'G'};
    U32 value = 0;
    if (!DxfHex::parse(bounded, bounded + 3, value) || value != 0xA1Fu)
        return 2;

#ifdef LIBDXFRW_TEST_HAS_CHARCONV
    // Compare the previous C++17 formatter with the new C++14 spelling for
    // deterministic full-width values, including every possible high nibble.
    U64 formatSeed = 0x9E3779B97F4A7C15ULL;
    for (unsigned sample = 0; sample < 100000; ++sample) {
        formatSeed ^= formatSeed << 13;
        formatSeed ^= formatSeed >> 7;
        formatSeed ^= formatSeed << 17;
        char buffer[16];
        const auto result = std::to_chars(buffer, buffer + sizeof buffer, formatSeed, 16);
        for (char* it = buffer; it != result.ptr; ++it)
            if (*it >= 'a' && *it <= 'f')
                *it = static_cast<char>(*it - 'a' + 'A');
        if (result.ec != std::errc{} ||
            DxfNumeric::formatHex(formatSeed) != std::string(buffer, result.ptr)) {
            std::cerr << "hex formatting differential mismatch\n";
            return 7;
        }
    }
    // Reader 32-bit projection and raw 64-bit lexeme deliberately use
    // different width policies. Header target references narrow only after
    // a complete 64-bit parse and an independent model-width check.
    if (!checkReader("FFFFFFFF", true, true, 0xFFFFFFFFu) ||
        !checkReader("100000000", false, true, 0) ||
        !checkReader("FFFFFFFFFFFFFFFF", false, true, 0) ||
        !checkReader("00000000000000001", true, false, 1) ||
        !checkReader("0x1", false, false, 0) ||
        !checkReader("1G", false, false, 0) ||
        !checkHeader("FFFFFFFF", true, 0xFFFFFFFFu) ||
        !checkHeader("100000000", false, 0) ||
        !checkHeader("00000000000000001", false, 0) ||
        !checkHeader("0x1", false, 0)) {
        std::cerr << "DXF reader or HEADER handle policy mismatch\n";
        return 4;
    }
    if (!checkHeaderHandleQueries("00000000FFFFFFFF",
            {true, true, 0xFFFFFFFFu}, {true, true, 0xFFFFFFFFu}) ||
        !checkHeaderHandleQueries("FFFFFFFFFFFFFFFF",
            {false, true, 0u}, {true, true, (std::numeric_limits<U64>::max)()}) ||
        !checkHeaderHandleQueries("0x1", {false, true, 0u}, {false, false, 0u}) ||
        !checkHeaderHandleQueries("Ab3G", {false, true, 0xAB3u}, {false, false, 0xAB3u}) ||
        !checkHeaderHandleQueries(std::string("12\0A", 4),
            {false, true, 0x12u}, {true, true, 0x12u}) ||
        !checkHeaderHandleQueries("00000000000000001", {false, true, 0u}, {false, false, 0u})) {
        std::cerr << "DXF HEADER material or plot handle state mismatch\n";
        return 9;
    }
    std::uint64_t handle = 77u;
    if (dx_standard_output::handleValue(DRW_Variant(330, std::string("ab!")), handle)
        || handle != 0xABu)
        return 10;
    if (!checkSelectedRecordIndex(false) || !checkSelectedRecordIndex(true)) {
        std::cerr << "staged selected-record index mismatch\n";
        return 14;
    }
    if (!checkGroupCodeState("\t+-0\t", true, 0)
        || !checkGroupCodeState("+12x", false, 12)
        || !checkGroupCodeState("2147483648", false, -1)
        || !checkGroupCodeState("1072", false, 1072))
        return 12;

    // Compare successful prefix output and consumption with from_chars.
    // Complete-token failure must still leave the caller's output untouched.
    std::uint32_t seed = 0x41D3E5F7u;
    std::uint32_t decimalSeed = 0xA1935BD7u;
    for (std::size_t size = 0; size <= 32; ++size) {
        for (unsigned sample = 0; sample < 4000; ++sample) {
            std::string text(size, '\0');
            for (char& c : text) {
                seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
                // Mix valid hexadecimal characters with arbitrary bytes.
                const char* hex = "0123456789abcdefABCDEF";
                c = (seed & 3u) ? hex[seed % 22u] : static_cast<char>(seed >> 24);
            }
            if (!compare<U32>(text) || !compare<U64>(text)) {
                std::cerr << "hex differential mismatch: size=" << size
                          << " sample=" << sample << '\n';
                return 3;
            }
            for (char& c : text) {
                decimalSeed ^= decimalSeed << 13;
                decimalSeed ^= decimalSeed >> 17;
                decimalSeed ^= decimalSeed << 5;
                c = (decimalSeed & 7u)
                    ? static_cast<char>('0' + decimalSeed % 10u)
                    : static_cast<char>(decimalSeed >> 24);
            }
            if (!text.empty() && (decimalSeed & 1u)) text[0] = '-';
            if (!compareSignedDecimal<I32>(text) || !compareSignedDecimal<I64>(text)) {
                std::cerr << "signed decimal differential mismatch: size=" << size
                          << " sample=" << sample << '\n';
                return 13;
            }
        }
    }
#endif
    return 0;
}
