#pragma once
// 엄격한 RFC 3629 UTF-8 검증 및 UTF-8 <-> UTF-32 변환 유틸리티 (Text 모듈, v0.4.0).

#include <string>
#include <string_view>

#include <axiontela/base/Error.hpp>
#include <axiontela/base/Types.hpp>
#include <axiontela/text/Utf8.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::utf32 {

/// 문자열이 RFC 3629 UTF-8 규격을 엄격히 준수하는지 검사한다 (과잉 인코딩 · 서로게이트 · 절단 거부).
[[nodiscard]] inline bool isValidUtf8(std::string_view s) noexcept {
    usize i = 0;
    const usize n = s.size();
    while (i < n) {
        const u8 b0 = static_cast<u8>(s[i]);
        if (b0 < 0x80u) {
            ++i;
            continue;
        }
        usize len = 0;
        char32_t cp = 0;
        if ((b0 & 0xE0u) == 0xC0u) {
            len = 2;
            cp = b0 & 0x1Fu;
        } else if ((b0 & 0xF0u) == 0xE0u) {
            len = 3;
            cp = b0 & 0x0Fu;
        } else if ((b0 & 0xF8u) == 0xF0u) {
            len = 4;
            cp = b0 & 0x07u;
        } else {
            return false;
        }
        if (i + len > n) {
            return false;
        }
        for (usize k = 1; k < len; ++k) {
            const u8 bk = static_cast<u8>(s[i + k]);
            if ((bk & 0xC0u) != 0x80u) {
                return false;
            }
            cp = (cp << 6) | (bk & 0x3Fu);
        }
        constexpr char32_t kMin[5] = {0, 0, 0x80, 0x800, 0x10000};
        if (cp < kMin[len] || !utf8::validCodepoint(cp)) {
            return false;
        }
        i += len;
    }
    return true;
}

/// 엄격한 UTF-8 문자열을 UTF-32 코드포인트 시퀀스로 변환한다.
[[nodiscard]] inline Result<std::u32string> fromUtf8(std::string_view s) {
    if (!isValidUtf8(s)) {
        return std::unexpected(Error{ErrorCode::InvalidArgument, "utf32::fromUtf8: invalid UTF-8 sequence"});
    }
    std::u32string out;
    out.reserve(s.size());
    usize pos = 0;
    while (pos < s.size()) {
        out.push_back(utf8::decodeNext(s, pos));
    }
    return out;
}

/// UTF-32 코드포인트 시퀀스를 엄격한 UTF-8 문자열로 변환한다 (유효하지 않은 코드포인트는 InvalidArgument).
[[nodiscard]] inline Result<std::string> toUtf8(std::u32string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char32_t cp : s) {
        if (!utf8::validCodepoint(cp)) {
            return std::unexpected(Error{ErrorCode::InvalidArgument, "utf32::toUtf8: invalid Unicode codepoint"});
        }
        utf8::append(out, cp);
    }
    return out;
}

} // namespace axiontela::utf32
