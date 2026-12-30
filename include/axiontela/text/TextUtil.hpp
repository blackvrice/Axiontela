#pragma once
// 경량 ASCII/UTF-8 문자열 보조 유틸리티 (Text 모듈, v0.3.2).
//
// - trim, split, join, startsWith/endsWith, ASCII 대소문자 변환, 예외 없는 숫자 파싱(from_chars).
// - 헤더 전용으로 abi_v0_3 바이너리 호환성을 유지한다.

#include <cerrno>
#include <charconv>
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
    return s.starts_with(prefix);
}

[[nodiscard]] constexpr bool endsWith(std::string_view s, std::string_view suffix) noexcept {
    return s.ends_with(suffix);
}

[[nodiscard]] inline std::vector<std::string_view> split(std::string_view s, char delimiter,
                                                         bool skipEmpty = false) {
    std::vector<std::string_view> parts;
    usize start = 0;
    while (start <= s.size()) {
        const usize pos = s.find(delimiter, start);
        const std::string_view token = (pos == std::string_view::npos)
                                           ? s.substr(start)
                                           : s.substr(start, pos - start);
        if (!skipEmpty || !token.empty()) {
            parts.push_back(token);
        }
        if (pos == std::string_view::npos) break;
        start = pos + 1;
    }
    return parts;
}

[[nodiscard]] inline std::string join(std::span<const std::string_view> parts, std::string_view separator) {
    if (parts.empty()) return {};
    usize total = separator.size() * (parts.size() - 1u);
    for (auto p : parts) total += p.size();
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

[[nodiscard]] inline std::optional<f64> parseDouble(std::string_view s) noexcept {
    s = trim(s);
    if (s.empty()) return std::nullopt;
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L && !defined(__APPLE__)
    f64 value = 0.0;
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), value);
    if (ec != std::errc{} || ptr != s.data() + s.size()) return std::nullopt;
    return value;
#else
    // AppleClang libc++ 등 부동소수점 std::from_chars 미지원 환경용 무할당 fallback
    if (s.size() >= 128u) return std::nullopt;
    char buf[128];
    std::memcpy(buf, s.data(), s.size());
    buf[s.size()] = '\0';
    errno = 0;
    char* end = nullptr;
    const f64 value = std::strtod(buf, &end);
    if (errno == ERANGE || end != buf + s.size()) return std::nullopt;
    return value;
#endif
}

} // namespace axiontela
