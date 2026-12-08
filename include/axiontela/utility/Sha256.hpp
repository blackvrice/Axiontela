#pragma once
// SHA-256 (FIPS 180-4) — 파일 · 패키지 무결성 확인용 다이제스트 (Utility 모듈). 출처: Sandbox foundation/hash.
// 보안 경계가 아니다 (서명 · 암호 기능은 Axiontela 범위 밖 — 향후 Security SDK). 결정론 지문에는 FNV-1a 를 쓴다.
//
//   Sha256 h;  h.update(bytes);  h.update(more);  const Sha256Digest d = h.finish();   toHex(d) = 소문자 64 글자

#include <array>
#include <span>
#include <string>
#include <string_view>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

using Sha256Digest = std::array<u8, 32>;

class Sha256 {
public:
    Sha256() noexcept;
    void update(std::span<const u8> bytes) noexcept;
    void update(std::string_view text) noexcept;
    // 끝낸다 — 그 뒤 update · finish 는 쓰지 않는다 (새로 만든다)
    [[nodiscard]] Sha256Digest finish() noexcept;

private:
    void block(const u8* p) noexcept;
    std::array<u32, 8> m_state{};
    std::array<u8, 64> m_buffer{};
    usize m_buffered = 0;
    u64 m_length = 0; // 바이트
};

[[nodiscard]] Sha256Digest sha256(std::span<const u8> bytes) noexcept;
[[nodiscard]] Sha256Digest sha256(std::string_view text) noexcept;
[[nodiscard]] std::string toHex(const Sha256Digest& d);
// 64 글자 소문자 16진 문자열인가
[[nodiscard]] bool isSha256Hex(std::string_view text) noexcept;

} // namespace axiontela
