#pragma once
// 경량 ASCII/UTF-8 문자열 보조 유틸리티 (Text 모듈, v0.3.2 / v1.0.2 안정화).
//
// - trim, split, join, startsWith/endsWith, ASCII 대소문자 변환, 예외 없는 숫자 파싱.
// - parseDouble()은 모든 플랫폼/컴파일러에서 동일한 엄격한 ASCII 십진 실수 문법 정책을 적용한다:
//   * 앞뒤 ASCII 공백 허용, 중간 공백 및 미소비 잔여 문자 거부
//   * 선택적 선행 '+'/'-', 정수부/소수점/소수부(최소 1자리 숫자), 선택적 지수부('e'/'E' + 선택 부호 + 숫자)
//   * 16진수 실수("0x1p2"), NaN, Infinity, 로케일 의존 소수점(','), 실수 표현 범위 초과(overflow) 거부
//   * 길이 제한 없이 noexcept 보장

#include <cerrno>
#include <charconv>
#include <clocale>
#include <cmath>
#include <concepts>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

[[nodiscard]] constexpr bool isAsciiSpace(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';
}

[[nodiscard]] constexpr std::string_view trimLeft(std::string_view s) noexcept {
    while (!s.empty() && isAsciiSpace(s.front())) s.remove_prefix(1);
    return s;
}

[[nodiscard]] constexpr std::string_view trimRight(std::string_view s) noexcept {
    while (!s.empty() && isAsciiSpace(s.back())) s.remove_suffix(1);
    return s;
}

[[nodiscard]] constexpr std::string_view trim(std::string_view s) noexcept {
    return trimRight(trimLeft(s));
}

[[nodiscard]] constexpr bool startsWith(std::string_view s, std::string_view prefix) noexcept {
    return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
}

[[nodiscard]] constexpr bool endsWith(std::string_view s, std::string_view suffix) noexcept {
    return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}

[[nodiscard]] inline std::vector<std::string_view> split(
    std::string_view s, char delimiter, bool skipEmpty = false) {
    std::vector<std::string_view> out;
    usize start = 0;
    while (start <= s.size()) {
        const usize pos = s.find(delimiter, start);
        const std::string_view part = (pos == std::string_view::npos)
            ? s.substr(start)
            : s.substr(start, pos - start);
        if (!skipEmpty || !part.empty()) {
            out.push_back(part);
        }
        if (pos == std::string_view::npos) break;
        start = pos + 1;
    }
    return out;
}

[[nodiscard]] inline std::string join(std::span<const std::string_view> parts, std::string_view separator) {
    if (parts.empty()) return {};
    usize total = separator.size() * (parts.size() - 1);
    for (const auto p : parts) total += p.size();
    std::string out;
    out.reserve(total);
    for (usize i = 0; i < parts.size(); ++i) {
        if (i > 0) out.append(separator);
        out.append(parts[i]);
    }
    return out;
}

[[nodiscard]] inline std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

[[nodiscard]] inline std::string toUpperAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return out;
}

template <std::integral T>
[[nodiscard]] inline std::optional<T> parseInt(std::string_view s, int base = 10) noexcept {
    s = trim(s);
    if (s.empty()) return std::nullopt;
    T value{};
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), value, base);
    if (ec != std::errc{} || ptr != s.data() + s.size()) return std::nullopt;
    return value;
}

namespace detail {

[[nodiscard]] constexpr bool isAsciiDigit(char c) noexcept {
    return c >= '0' && c <= '9';
}

// 엄격한 ASCII 십진 실수 문법 검증 (0x1p2, NaN, Infinity, 중간 공백, 비ASCII 모두 거부)
[[nodiscard]] constexpr bool isValidDecimalFloat(std::string_view s) noexcept {
    if (s.empty()) return false;
    usize i = 0;
    const usize n = s.size();
    if (s[i] == '+' || s[i] == '-') {
        ++i;
        if (i == n) return false;
    }
    usize intDigits = 0;
    while (i < n && isAsciiDigit(s[i])) {
        ++intDigits;
        ++i;
    }
    usize fracDigits = 0;
    if (i < n && s[i] == '.') {
        ++i;
        while (i < n && isAsciiDigit(s[i])) {
            ++fracDigits;
            ++i;
        }
    }
    if (intDigits == 0 && fracDigits == 0) {
        return false;
    }
    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        if (i < n && (s[i] == '+' || s[i] == '-')) {
            ++i;
        }
        usize expDigits = 0;
        while (i < n && isAsciiDigit(s[i])) {
            ++expDigits;
            ++i;
        }
        if (expDigits == 0) {
            return false;
        }
    }
    return i == n;
}

// 로케일 독립 strtod 경로 (모든 플랫폼에서 동작하며, 테스트에서 from_chars 경로와 교차 검증 가능)
[[nodiscard]] inline std::optional<f64> parseDoubleStrtodImpl(std::string_view s) noexcept {
    s = trim(s);
    if (!isValidDecimalFloat(s)) return std::nullopt;

    auto parseBuffer = [](char* buf, usize len) noexcept -> std::optional<f64> {
        // 비-C 로케일(예: 소수점이 ',')에서도 ASCII '.'을 일관되게 처리한다.
        if (const std::lconv* lc = std::localeconv(); lc && lc->decimal_point && lc->decimal_point[0] != '.' && lc->decimal_point[1] == '\0') {
            for (usize i = 0; i < len; ++i) {
                if (buf[i] == '.') {
                    buf[i] = lc->decimal_point[0];
                    break;
                }
            }
        }
        errno = 0;
        char* end = nullptr;
        const f64 value = std::strtod(buf, &end);
        if (end != buf + len || !std::isfinite(value)) {
            return std::nullopt;
        }
        if (errno == ERANGE && value != 0.0) {
            return std::nullopt;
        }
        return value;
    };

    if (s.size() < 256u) {
        char buf[256];
        std::memcpy(buf, s.data(), s.size());
        buf[s.size()] = '\0';
        return parseBuffer(buf, s.size());
    }

    try {
        std::string dyn(s);
        return parseBuffer(dyn.data(), dyn.size());
    } catch (...) {
        return std::nullopt;
    }
}

#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L && !defined(__APPLE__)
#define AXIONTELA_HAS_FLOAT_FROM_CHARS 1
[[nodiscard]] inline std::optional<f64> parseDoubleFromCharsImpl(std::string_view s) noexcept {
    s = trim(s);
    if (!isValidDecimalFloat(s)) return std::nullopt;
    // std::from_chars는 선행 '+'를 거부하므로 문법 검증 후 제거하여 플랫폼 정책을 통일한다.
    if (!s.empty() && s.front() == '+') {
        s.remove_prefix(1);
    }
    f64 value = 0.0;
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), value, std::chars_format::general);
    if (ec != std::errc{} || ptr != s.data() + s.size() || !std::isfinite(value)) {
        return std::nullopt;
    }
    return value;
}
#else
#define AXIONTELA_HAS_FLOAT_FROM_CHARS 0
#endif

} // namespace detail

[[nodiscard]] inline std::optional<f64> parseDouble(std::string_view s) noexcept {
#if AXIONTELA_HAS_FLOAT_FROM_CHARS
    return detail::parseDoubleFromCharsImpl(s);
#else
    return detail::parseDoubleStrtodImpl(s);
#endif
}

} // namespace axiontela
