#pragma once
// UUID (RFC 9562) 값 · 텍스트 변환 · 버전 4 생성 (Utility 모듈). 식별자 용도 — 보안 토큰으로 쓰지 않는다.
//
//   axiontela::Uuid id = axiontela::Uuid::generateV4();                 // 운영체제 난수 (std::random_device)
//   std::string s = id.toString();                                     // "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx" 소문자
//   auto parsed = axiontela::Uuid::parse(s);                           // Result<Uuid> — 대소문자 무관, 중괄호 허용
//   axiontela::Uuid det = axiontela::Uuid::fromRandomBits(hi, lo);     // 결정론: 호출자가 준 비트로 v4 형식
//
// 스레드 안전: Uuid 는 값 타입. generateV4 는 여러 스레드에서 호출 가능 (스레드별 생성기).

#include <array>
#include <compare>
#include <string>
#include <string_view>

#include <axiontela/base/Error.hpp>
#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

struct Uuid {
    std::array<u8, 16> bytes{};

    [[nodiscard]] static Uuid generateV4();
    [[nodiscard]] static Uuid fromRandomBits(u64 high, u64 low) noexcept;
    [[nodiscard]] static Result<Uuid> parse(std::string_view text);

    [[nodiscard]] std::string toString() const;
    [[nodiscard]] bool isNil() const noexcept;
    [[nodiscard]] u8 version() const noexcept { return static_cast<u8>(bytes[6] >> 4); }

    friend auto operator<=>(const Uuid&, const Uuid&) = default;
};

} // namespace axiontela
