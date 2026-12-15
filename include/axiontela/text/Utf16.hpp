#pragma once
// UTF-8 ↔ UTF-16 변환 (Text 모듈). 운영체제 API (Win32 W 함수) · LSP 위치 경계에서 쓴다.
// 잘못된 입력(짝 없는 서로게이트 · 잘못된 UTF-8)은 U+FFFD 로 바꾼다 — 실패를 돌려주지 않는다.
// 스레드 안전: 순수 함수.
//
//   std::u16string w = axiontela::utf16::fromUtf8("한글");
//   std::string    s = axiontela::utf16::toUtf8(w);

#include <string>
#include <string_view>

#include <axiontela/text/Utf8.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::utf16 {

[[nodiscard]] inline std::u16string fromUtf8(std::string_view s) {
    std::u16string out;
    out.reserve(s.size());
    for (usize pos = 0; pos < s.size();) {
        const char32_t cp = utf8::decodeNext(s, pos);
        if (cp >= 0x10000) {
            const char32_t v = cp - 0x10000u;
            out.push_back(static_cast<char16_t>(0xD800u + (v >> 10)));
            out.push_back(static_cast<char16_t>(0xDC00u + (v & 0x3FFu)));
        } else {
            out.push_back(static_cast<char16_t>(cp));
        }
    }
    return out;
}

namespace detail {

template <class CharT>
[[nodiscard]] inline std::string toUtf8Units(std::basic_string_view<CharT> s) {
    std::string out;
    out.reserve(s.size());
    for (usize i = 0; i < s.size(); ++i) {
        const auto u = static_cast<char16_t>(s[i]);
        if (u >= 0xD800 && u <= 0xDBFF) {
            if (i + 1 < s.size()) {
                const auto u2 = static_cast<char16_t>(s[i + 1]);
                if (u2 >= 0xDC00 && u2 <= 0xDFFF) {
                    const char32_t hi = static_cast<char32_t>(u) - 0xD800u;
                    const char32_t lo = static_cast<char32_t>(u2) - 0xDC00u;
                    const char32_t cp = 0x10000u + (hi << 10) + lo;
                    utf8::append(out, cp);
                    ++i;
                    continue;
                }
            }
            utf8::append(out, utf8::kReplacement);
        } else if (u >= 0xDC00 && u <= 0xDFFF) {
            utf8::append(out, utf8::kReplacement);
        } else {
            utf8::append(out, u);
        }
    }
    return out;
}

} // namespace detail

[[nodiscard]] inline std::string toUtf8(std::u16string_view s) {
    return detail::toUtf8Units(s);
}

#if defined(_WIN32)
// Windows 의 wchar_t 는 UTF-16 이다 (엄격 별칭을 지키기 위해 wchar_t 원소를 직접 변환한다)
[[nodiscard]] inline std::wstring toWide(std::string_view s) {
    const std::u16string u = fromUtf8(s);
    return std::wstring(u.begin(), u.end());
}
[[nodiscard]] inline std::string fromWide(std::wstring_view w) {
    return detail::toUtf8Units(w);
}
#endif

} // namespace axiontela::utf16
