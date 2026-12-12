#ifndef DX_RASTER_OUTPUT_H
#define DX_RASTER_OUTPUT_H

// Independent DXF token observer. No dxfReader, parseCode, writer, codec or
// production classifier. Borrowed spans expire with the staged section view.
// Text comparison qualifies literal ASCII (without escape-looking slashes)
// and modern UTF-8 bytes only; it is not an independent text decoder.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <locale>
#include <sstream>
#include <string_view>
#include <type_traits>

namespace dx_raster_output {
enum class Kind { Text, Double, Integer, Bytes, Invalid };
enum class Profile { StandaloneSafe, LibreCadMasterLegacy, Invalid };
inline bool valid(Profile profile) {
    return profile == Profile::StandaloneSafe || profile == Profile::LibreCadMasterLegacy;
}
inline Kind kind(int c, Profile profile = Profile::StandaloneSafe) {
    if (!valid(profile)) return Kind::Invalid;
    // Explicit compatibility transport only: these disputed widths are not
    // standalone assignments or independent application/native semantics.
    if (profile == Profile::LibreCadMasterLegacy) {
        if ((c >= 80 && c <= 89) || (c >= 150 && c <= 159)
            || (c >= 180 && c <= 209) || (c >= 1006 && c <= 1008)) return Kind::Text;
        if ((c >= 240 && c <= 259) || (c >= 482 && c <= 998) || c == 1009) return Kind::Double;
        if (c >= 260 && c <= 269) return Kind::Integer;
    }
    // The standalone/LibreCAD compatible 100..109 string transport includes
    // ordinary XRECORD application strings, not only the named markers.
    // This independent width table must not call the production classifier.
    if ((c >= 0 && c <= 9) || (c >= 100 && c <= 109)
        || (c >= 300 && c <= 309) || (c >= 320 && c <= 369)
        || (c >= 390 && c <= 399) || (c >= 410 && c <= 419)
        || (c >= 430 && c <= 439) || (c >= 470 && c <= 481)
        || c == 999 || (c >= 1000 && c <= 1003) || c == 1005) return Kind::Text;
    if ((c >= 10 && c <= 59) || (c >= 110 && c <= 149)
        || (c >= 210 && c <= 239) || (c >= 460 && c <= 469)
        || (c >= 1010 && c <= 1059)) return Kind::Double;
    if ((c >= 310 && c <= 319) || c == 1004) return Kind::Bytes;
    if ((c >= 60 && c <= 79) || (c >= 90 && c <= 99) || (c >= 160 && c <= 179)
        || (c >= 270 && c <= 299) || (c >= 370 && c <= 389)
        || (c >= 400 && c <= 409) || (c >= 420 && c <= 429)
        || (c >= 440 && c <= 459) || (c >= 1060 && c <= 1071)) return Kind::Integer;
    return Kind::Invalid;
}
inline std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}
template<class I> bool integer(std::string_view s, I& value, int base = 10) {
    s = trim(s);
    // Decimal DXF integers permit a leading plus. Hexadecimal handles do not.
    // Strip only one sign and require a digit, never accept "+-1" or "++1".
    if (base == 10 && !s.empty() && s.front() == '+') {
        s.remove_prefix(1);
        if (s.empty() || s.front() < '0' || s.front() > '9') return false;
    }
    // Keep this observer independent of the library's production numeric
    // parsers. Publish a representable prefix even when trailing characters
    // make the full-token check fail, as the previous conversion did.
    static_assert(std::is_integral<I>::value && !std::is_same<I, bool>::value,
                  "DXF integers require a non-bool integral type");
    if (base < 2 || base > 36 || s.empty()) return false;
    using U = typename std::make_unsigned<I>::type;
    const bool negative = std::is_signed<I>::value && s.front() == '-';
    std::size_t at = negative ? 1u : 0u;
    const std::size_t firstDigit = at;
    U limit = static_cast<U>((std::numeric_limits<I>::max)());
    if (negative) ++limit;
    U magnitude = 0;
    for (; at < s.size(); ++at) {
        const unsigned char c = static_cast<unsigned char>(s[at]);
        unsigned digit;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'a' && c <= 'z') digit = c - 'a' + 10u;
        else if (c >= 'A' && c <= 'Z') digit = c - 'A' + 10u;
        else break;
        if (digit >= static_cast<unsigned>(base)) break;
        if (magnitude > (limit - static_cast<U>(digit)) / static_cast<U>(base))
            return false;
        magnitude = static_cast<U>(magnitude * static_cast<U>(base) + static_cast<U>(digit));
    }
    if (at == firstDigit) return false;
    if (negative && magnitude == limit)
        value = (std::numeric_limits<I>::min)();
    else if (negative)
        value = static_cast<I>(-static_cast<I>(magnitude));
    else
        value = static_cast<I>(magnitude);
    return at == s.size();
}
struct Token {
    int code{-1};
    Kind type{Kind::Invalid};
    std::string_view text;
    double real{0};
    std::int64_t number{0};
};
inline bool finiteReal(std::string_view text, double& value) {
    if (text.size() > 128u) return false;
    // Preserve the token's borrowed spelling, but validate decimal syntax
    // after surrounding ASCII whitespace, as the ordinary DXF reader does.
    const auto space=[](char c){return c==' '||c=='\t'||c=='\r'||c=='\v'||c=='\f';};
    while(!text.empty()&&space(text.front()))text.remove_prefix(1);
    while(!text.empty()&&space(text.back()))text.remove_suffix(1);
    std::size_t at = 0u;
    while (at < text.size() && (text[at] == ' ' || text[at] == '\t' || text[at] == '\r' || text[at] == '\v' || text[at] == '\f')) ++at;
    if (at < text.size() && (text[at] == '+' || text[at] == '-')) ++at;
    const auto digits = [&]() {
        const auto begin = at;
        while (at < text.size() && text[at] >= '0' && text[at] <= '9') ++at;
        return at - begin;
    };
    auto count = digits();
    if (at < text.size() && text[at] == '.') { ++at; count += digits(); }
    if (!count) return false;
    if (at < text.size() && (text[at] == 'e' || text[at] == 'E')) {
        ++at;
        if (at < text.size() && (text[at] == '+' || text[at] == '-')) ++at;
        if (!digits()) return false;
    }
    if (at != text.size()) return false;
    value = 0.0;
    std::istringstream input{std::string(text)}; input.imbue(std::locale::classic()); input >> value;
    // Some standard libraries set failbit for a representable subnormal.
    // The complete decimal grammar above prevents clearing a syntax failure;
    // overflow and underflow-to-zero remain refused, without shared parsers.
    if (input.fail()) {
        if (std::fpclassify(value) != FP_SUBNORMAL) return false;
        input.clear();
    }
    return input.peek() == std::char_traits<char>::eof() && std::isfinite(value);
}
class Cursor {
public:
    Cursor(std::string_view bytes, bool binary, Profile profile = Profile::StandaloneSafe)
        : bytes(bytes), binary(binary), profile(profile) {}
    std::size_t position() const { return at; }
    bool done() const { return at == bytes.size(); }
    void setRecordContext(std::string_view name) noexcept {
        dictionaryContext = nameEquals(name, "DICTIONARY");
        xrecordContext = nameEquals(name, "XRECORD");
    }
    bool next(Token& t) {
        t = {};
        if (!valid(profile) || ++tokens > 4000000u) return false;
        std::uint64_t raw = 0;
        if (binary) {
            if (!word(2, raw)) return false;
            t.code = static_cast<int>(raw);
        } else {
            std::string_view line;
            if (!readLine(line) || !integer(line, t.code)) return false;
        }
        t.type = kind(t.code,profile);
        // ASCII can carry opaque application codes whose binary widths are
        // deliberately unqualified. They remain visible to exact matching.
        if (!binary && t.type == Kind::Invalid && t.code >= 0 && t.code <= 1071) t.type = Kind::Text;
        if (t.type == Kind::Invalid) return false;
        if (!binary) {
            if (!readLine(t.text)) return false;
            bool valid = true;
            if (t.type == Kind::Integer) valid = integer(t.text, t.number);
            else if (t.type == Kind::Double) valid = finiteReal(t.text,t.real);
            if (valid && t.code == 0) setRecordContext(t.text);
            return valid;
        }
        if (t.type == Kind::Text) {
            const auto end = bytes.find('\0', at);
            if (end == std::string_view::npos) return false;
            t.text = bytes.substr(at, end - at); at = end + 1u;
            if (t.code == 0) setRecordContext(t.text);
            return true;
        }
        if (t.type == Kind::Bytes) {
            if (!word(1, raw) || raw > bytes.size() - at) return false;
            t.text = bytes.substr(at, static_cast<std::size_t>(raw)); at += raw; return true;
        }
        const bool byteField = (dictionaryContext
                                && (t.code == 280 || t.code == 281))
            || (xrecordContext && t.code >= 280 && t.code <= 289);
        const unsigned width = byteField ? 1u
            : t.type == Kind::Double || (t.code >= 160 && t.code <= 169) ? 8u
            : ((t.code >= 290 && t.code <= 299)
                || (profile == Profile::LibreCadMasterLegacy && t.code >= 260 && t.code <= 269)) ? 1u
            : (t.code >= 90 && t.code <= 99) || (t.code >= 420 && t.code <= 459) || t.code == 1071 ? 4u : 2u;
        if (!word(width, raw)) return false;
        if (t.type == Kind::Double) { std::memcpy(&t.real, &raw, 8); return std::isfinite(t.real); }
        if (width == 8u) std::memcpy(&t.number, &raw, 8);
        else if (width == 4u) t.number = static_cast<std::int32_t>(raw);
        else if (width == 2u) t.number = static_cast<std::int16_t>(raw);
        else t.number = static_cast<std::int64_t>(raw);
        return true;
    }
private:
    static bool nameEquals(std::string_view actual,
                           std::string_view expected) noexcept {
        if (actual.size() != expected.size()) return false;
        for (std::size_t index = 0; index < actual.size(); ++index) {
            const unsigned char ch = static_cast<unsigned char>(actual[index]);
            const char upper = ch >= 'a' && ch <= 'z'
                ? static_cast<char>(ch - ('a' - 'A')) : static_cast<char>(ch);
            if (upper != expected[index]) return false;
        }
        return true;
    }
    bool readLine(std::string_view& line) {
        const auto end = bytes.find('\n', at);
        if (end == std::string_view::npos) return false;
        line = bytes.substr(at, end - at); at = end + 1;
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        return true;
    }
    bool word(unsigned width, std::uint64_t& v) {
        if (width > bytes.size() - at) return false;
        v = 0;
        for (unsigned i = 0; i < width; ++i) v |= std::uint64_t(static_cast<unsigned char>(bytes[at++])) << (i * 8);
        return true;
    }
    std::string_view bytes;
    bool binary;
    Profile profile;
    std::size_t at{0}, tokens{0};
    bool dictionaryContext{false}, xrecordContext{false};
};

class Match {
public:
    Match(std::string_view body, bool binary, Profile profile = Profile::StandaloneSafe)
        : cursor(body,binary,profile), binary(binary) {}
    bool text(int code, std::string_view value) {
        Token t; return cursor.next(t) && t.code == code && t.type == Kind::Text && t.text == value;
    }
    bool number(int code, std::int64_t value) {
        Token t; return cursor.next(t) && t.code == code && t.type == Kind::Integer && t.number == value;
    }
    bool real(int code, double value) {
        Token t; return cursor.next(t) && t.code == code && t.type == Kind::Double
            && std::memcmp(&t.real, &value, sizeof(value)) == 0;
    }
    bool handle(int code, std::uint32_t value) {
        Token t; std::uint32_t actual = 0;
        return cursor.next(t) && t.code == code && t.type == Kind::Text
            && integer(t.text, actual, 16) && actual == value;
    }
    bool bytes(int code, std::string_view value) {
        Token t;
        if (!cursor.next(t) || t.code != code || t.type != Kind::Bytes) return false;
        if (binary) return t.text == value;
        if (t.text.size() != value.size() * 2u) return false;
        for (std::size_t i = 0; i < value.size(); ++i) {
            unsigned byte = 0;
            if (!integer(t.text.substr(2u * i, 2u), byte, 16)
                || byte != static_cast<unsigned char>(value[i])) return false;
        }
        return true;
    }
    bool done() const { return cursor.done(); }
private:
    Cursor cursor;
    bool binary;
};

// Scan all records without keeping a section-sized copy/model. Body includes
// the self/owner fields but excludes the opening group0. Visitors choose roots.
template<class Visitor> bool inspect(std::string_view bytes, bool binary, Visitor&& visit,
                                    Profile profile = Profile::StandaloneSafe) {
    if (!valid(profile) || bytes.size() > 256u * 1024u * 1024u) return false;
    Cursor input(bytes,binary,profile);
    Token t;
    std::string_view name;
    std::size_t begin = 0, records = 0;
    std::uint32_t handle = 0;
    unsigned self = 0, depth = 0;
    bool body = false, xrecordXdata = false;
    const auto complete = [&]() {
        if (name == "XRECORD" && depth != 0u) return false;
        return (name != "IMAGEDEF" && name != "IMAGEDEF_REACTOR" && name != "IMAGE")
            || (self == 1u && handle != 0u);
    };
    while (!input.done()) {
        const auto start = input.position();
        if (!input.next(t)) return false;
        if (t.code == 0) {
            if (!name.empty() && (!complete() || !visit(name, handle, bytes.substr(begin, start - begin)))) return false;
            if (t.text.empty() || ++records > 1000000u) return false;
            name = t.text; begin = input.position(); handle = 0; self = 0; depth = 0; body = false; xrecordXdata = false;
        } else if (name.empty()) return false;
        else if (name == "XRECORD" && body && t.code == 1001) xrecordXdata = true;
        else if (t.code == 102) {
            // After the outer XRECORD subclass, ordinary102 values belong to
            // application data, not common groups. Trailing XDATA ends that
            // application channel; it cannot be reopened by another102.
            if (name == "XRECORD" && body) {
                if (xrecordXdata) return false;
                continue;
            }
            if (!t.text.empty() && t.text.front() == '{') ++depth;
            else if (t.text == "}" && depth != 0u) --depth;
            else return false;
        } else if (depth == 0u && t.code == 100) body = true;
        else if (depth == 0u && !body && t.code == 5) {
            if (++self != 1u || !integer(t.text, handle, 16) || handle == 0u) return false;
        }
    }
    return (name.empty() && bytes.empty()) || (!name.empty() && complete() && visit(name, handle, bytes.substr(begin)));
}
} // namespace dx_raster_output

namespace dx_ltype_output {
// Selected source profile: reference flag and descriptive text are checked
// exactly; the caller separately binds this expectation to the active source.
struct ContinuousSourceProjection {
    int flags{0};
    std::string_view description;
};
// Opt-in, private TABLES check for the selected, unextended solid CONTINUOUS
// provider. LTYPE rows must have no application groups and their names must
// be printable ASCII without DXF escapes; the selected record must have no
// XDATA or noncanonical pattern. The caller binds the borrowed view to its
// active output version, encoding and writer profile, and separately checks
// each entity reference.
// This does not establish source provenance, publication or native rendering.
inline bool inspectContinuous(std::string_view bytes, bool binary,
                              dx_raster_output::Profile profile,
                              std::uint32_t table, std::uint32_t provider,
                              const ContinuousSourceProjection* source = nullptr) noexcept {
    using namespace dx_raster_output;
    if (!table || !provider || table == provider
        || (source && (source->flags != 0x40 || !source->description.empty()))) return false;
    try {
        const auto nameEquals = [](std::string_view name, std::string_view wanted) {
            if (name.size() != wanted.size()) return false;
            for (std::size_t i = 0u; i < name.size(); ++i) {
                const unsigned char c = static_cast<unsigned char>(name[i]);
                if ((c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c)
                    != static_cast<unsigned char>(wanted[i])) return false;
            }
            return true;
        };
        bool inside = false, selected = false, tableSeen = false, providerSeen = false;
        std::uint64_t capacity = 0u, rows = 0u;
        const bool scanned = inspect(bytes, binary, [&](std::string_view record,
                std::uint32_t handle, std::string_view body) {
            if (record == "TABLE") {
                if (inside) return false;
                Cursor cursor(body, binary, profile); Token token;
                std::string_view name; unsigned names = 0u;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (token.code == 2) { if (++names != 1u || token.type != Kind::Text) return false; name = token.text; }
                }
                if (names != 1u) return false;
                inside = true; selected = name == "LTYPE";
                if (!selected) return handle != table && handle != provider;
                if (tableSeen || handle != table) return false;
                tableSeen = true;
                Cursor header(body, binary, profile); std::array<bool, 5> seen{};
                while (!header.done()) {
                    if (!header.next(token)) return false;
                    const auto mark = [&](unsigned n) { if (seen[n]) return false; seen[n] = true; return true; };
                    std::uint32_t value = 0u;
                    switch (token.code) {
                    case 2: if (!mark(0) || token.text != "LTYPE") return false; break;
                    case 5: if (!mark(1) || token.type != Kind::Text || !integer(token.text, value, 16) || value != table) return false; break;
                    case 330: if (!mark(2) || token.type != Kind::Text || !integer(token.text, value, 16) || value != 0u) return false; break;
                    case 100: if (!mark(3) || token.type != Kind::Text || token.text != "AcDbSymbolTable") return false; break;
                    case 70:
                        if (!mark(4) || token.type != Kind::Integer || token.number < 0) return false;
                        capacity = static_cast<std::uint64_t>(token.number);
                        break;
                    default: return false;
                    }
                }
                return std::all_of(seen.begin(), seen.end(), [](bool x) { return x; });
            }
            if (record == "ENDTAB") {
                if (!inside || !body.empty() || (selected && rows > capacity)) return false;
                inside = false; selected = false; return true;
            }
            if (!inside || handle == table || (handle == provider && (!selected || record != "LTYPE"))) return false;
            if (!selected) return record != "LTYPE";
            if (record != "LTYPE") return false;
            ++rows;
            Cursor cursor(body, binary, profile); Token token;
            std::string_view name; unsigned names = 0u;
            while (!cursor.done()) {
                if (!cursor.next(token) || token.code == 102) return false;
                if (token.code == 2) { if (++names != 1u || token.type != Kind::Text) return false; name = token.text; }
            }
            if (names != 1u || name.empty()) return false;
            for (const unsigned char c : name)
                if (c < 0x20u || c > 0x7eu || c == '\\') return false;
            const bool named = nameEquals(name, "CONTINUOUS");
            if (!named && handle != provider) return true;
            if (!named || handle != provider || providerSeen) return false;
            providerSeen = true;
            Cursor row(body, binary, profile); std::array<bool, 8> seen{};
            unsigned subclass = 0u;
            while (!row.done()) {
                if (!row.next(token)) return false;
                const auto mark = [&](unsigned n) { if (seen[n]) return false; seen[n] = true; return true; };
                std::uint32_t value = 0u;
                if (token.code == 100) {
                    if (subclass == 0u && token.text == "AcDbSymbolTableRecord") subclass = 1u;
                    else if (subclass == 1u && token.text == "AcDbLinetypeTableRecord") subclass = 2u;
                    else return false;
                } else if (subclass == 0u) {
                    if (token.code == 5) { if (!mark(0) || token.type != Kind::Text || !integer(token.text, value, 16) || value != provider) return false; }
                    else if (token.code == 330) { if (!mark(1) || token.type != Kind::Text || !integer(token.text, value, 16) || value != table) return false; }
                    else return false;
                } else if (subclass == 2u) {
                    switch (token.code) {
                    case 2: if (!mark(2) || token.type != Kind::Text || !nameEquals(token.text, "CONTINUOUS")) return false; break;
                    case 70:
                        if (!mark(3) || token.type != Kind::Integer
                            || token.number != (source ? source->flags : 0)) return false;
                        break;
                    case 3:
                        if (!mark(4) || token.type != Kind::Text
                            || (source && token.text != source->description)) return false;
                        break;
                    case 72: if (!mark(5) || token.type != Kind::Integer || token.number != 65) return false; break;
                    case 73: if (!mark(6) || token.type != Kind::Integer || token.number != 0) return false; break;
                    case 40: if (!mark(7) || token.type != Kind::Double || token.real != 0.0) return false; break;
                    default: return false;
                    }
                } else return false;
            }
            return subclass == 2u && std::all_of(seen.begin(), seen.end(), [](bool x) { return x; });
        }, profile);
        return scanned && !inside && tableSeen && providerSeen;
    } catch (...) { return false; }
}
} // namespace dx_ltype_output
#endif
