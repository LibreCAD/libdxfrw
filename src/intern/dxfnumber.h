// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DXFNUMBER_H
#define DXFNUMBER_H

#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <locale>
#include <locale.h>
#include <limits>
#include <sstream>
#include <string>
#include <type_traits>
#if defined(__APPLE__)
#include <xlocale.h>
#endif

// Private numeric conversions for drawing syntax. No operation changes the
// process/thread locale or a caller stream's locale. Callers retain their
// existing full-token, finite and ERANGE acceptance policies.
namespace DxfNumeric {

class ClassicCLocale final {
public:
#if defined(_WIN32)
    ClassicCLocale() : m_locale(_create_locale(LC_NUMERIC, "C")) {}
    ~ClassicCLocale() { if (m_locale != nullptr) _free_locale(m_locale); }
#else
    ClassicCLocale() : m_locale(newlocale(LC_NUMERIC_MASK, "C", nullptr)) {}
    ~ClassicCLocale() { if (m_locale != nullptr) freelocale(m_locale); }
#endif
    ClassicCLocale(const ClassicCLocale&) = delete;
    ClassicCLocale& operator=(const ClassicCLocale&) = delete;

    double parse(const char* text, char** end) const {
        if (!prepare(text, end)) return 0.0;
#if defined(_WIN32)
        return _strtod_l(text, end, m_locale);
#else
        return strtod_l(text, end, m_locale);
#endif
    }
    long parseLong(const char* text, char** end) const {
        if (!prepare(text, end)) return 0;
#if defined(_WIN32)
        return _strtol_l(text, end, 10, m_locale);
#else
        return strtol_l(text, end, 10, m_locale);
#endif
    }
    long long parseLongLong(const char* text, char** end) const {
        if (!prepare(text, end)) return 0;
#if defined(_WIN32)
        return _strtoll_l(text, end, 10, m_locale);
#else
        return strtoll_l(text, end, 10, m_locale);
#endif
    }
private:
    bool prepare(const char* text, char** end) const {
        errno = 0;
        if (m_locale == nullptr) {
            *end = const_cast<char*>(text);
            errno = ENOMEM;
            return false;
        }
        return true;
    }
#if defined(_WIN32)
    _locale_t m_locale;
#else
    locale_t m_locale;
#endif
};

inline const ClassicCLocale& classicCLocale() {
    static const ClassicCLocale locale;
    return locale;
}

inline double strtodC(const char* text, char** end) {
    return classicCLocale().parse(text, end);
}

inline long strtolC(const char* text, char** end) {
    return classicCLocale().parseLong(text, end);
}

inline long long strtollC(const char* text, char** end) {
    return classicCLocale().parseLongLong(text, end);
}

inline bool isSpace(char value) {
    return value == ' ' || value == '\t' || value == '\r'
        || value == '\n' || value == '\v' || value == '\f';
}

// Publish a representable signed decimal prefix and return its end. The
// caller handles whitespace, plus signs and token boundaries. No digits or
// overflow return nullptr and leave output unchanged.
template <typename Int>
const char* parseSignedDecimalPrefix(const char* first, const char* last,
                                     Int& output) noexcept {
    static_assert(std::is_integral<Int>::value && std::is_signed<Int>::value,
                  "Decimal prefix requires a signed integer");
    using UInt = typename std::make_unsigned<Int>::type;
    if (first == last)
        return nullptr;
    const bool negative = *first == '-';
    const char* const digits = first + (negative ? 1u : 0u);
    const Int minimum = (std::numeric_limits<Int>::min)();
    const UInt limit = negative ? static_cast<UInt>(-(minimum + Int{1})) + UInt{1}
        : static_cast<UInt>((std::numeric_limits<Int>::max)());
    UInt magnitude = 0;
    const char* cursor = digits;
    for (; cursor != last && *cursor >= '0' && *cursor <= '9'; ++cursor) {
        const UInt digit = static_cast<UInt>(*cursor - '0');
        if (magnitude > (limit - digit) / 10u)
            return nullptr;
        magnitude = static_cast<UInt>(magnitude * 10u + digit);
    }
    if (cursor == digits)
        return nullptr;
    if (negative && magnitude == limit)
        output = minimum;
    else if (negative)
        output = -static_cast<Int>(magnitude);
    else
        output = static_cast<Int>(magnitude);
    return cursor;
}

// ARCALIGNEDTEXT D2T fields become binary64 DXF values. Preserve representable
// nonzero subnormals even when strtod reports ERANGE; refuse overflow and
// nonzero source values that underflow all the way to zero, which strict
// output cannot represent without silently changing the value.
inline bool parseFinitePrefix(const std::string& text, double& value) {
    char* end = nullptr;
    value = strtodC(text.c_str(), &end);
    const int conversionError = errno;
    return end != text.c_str() && conversionError != ENOMEM
        && std::isfinite(value)
        && !(conversionError == ERANGE && value == 0.0);
}

// Strict writers must not turn a numeric prefix into a different value by
// silently discarding trailing source text. Keep the prefix helper available
// to tolerant/read-only projections whose compatibility contract permits it.
inline bool parseFiniteToken(const std::string& text, double& value) {
    char* end = nullptr;
    const double parsed = strtodC(text.c_str(), &end);
    const int conversionError = errno;
    if (end == text.c_str() || conversionError == ENOMEM
        || !std::isfinite(parsed)
        || (conversionError == ERANGE && parsed == 0.0))
        return false;
    const char* const limit = text.c_str() + text.size();
    while (end < limit && isSpace(*end))
        ++end;
    if (end != limit)
        return false;
    value = parsed;
    return true;
}

// Numeric tags must recover the input double; 16 digits can collapse adjacent values.
inline std::string formatDouble(
    double value, int precision = std::numeric_limits<double>::max_digits10) {
    struct Formatter {
        Formatter() { stream.imbue(std::locale::classic()); }
        std::ostringstream stream;
    };
    // Reuse the classic facet setup per thread, not per coordinate. The
    // returned spelling is owned by the caller before the next conversion.
    static thread_local Formatter formatter;
    formatter.stream.str(std::string{});
    formatter.stream.clear();
    formatter.stream.precision(precision);
    formatter.stream << value;
    return formatter.stream.str();
}

inline std::string formatHex(std::uint64_t value) {
    char buffer[16];
    char* const end = buffer + sizeof buffer;
    char* current = end;
    constexpr char digits[] = "0123456789ABCDEF";
    do {
        *--current = digits[value & 0xFu];
        value >>= 4;
    } while (value != 0);
    return std::string(current, end);
}

} // namespace DxfNumeric

#endif // DXFNUMBER_H
