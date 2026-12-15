#pragma once
// 스칼라 수학 도구 (Math 모듈). 표준에 있는 것 (std::clamp · std::lerp · std::abs · <numbers>) 은 그대로 쓴다.
// 스레드 안전: 순수 함수.
//
//   float r = axiontela::radians(90.f);
//   float t = axiontela::smoothstep(0.f, 1.f, x);
//   bool same = axiontela::approxEqual(a, b, 1e-5f);

#include <cmath>
#include <numbers>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

inline constexpr f32 kPi = std::numbers::pi_v<f32>;
inline constexpr f32 kTwoPi = 2.f * std::numbers::pi_v<f32>;

[[nodiscard]] constexpr f32 radians(f32 degrees) noexcept {
    return degrees * (kPi / 180.f);
}
[[nodiscard]] constexpr f32 degrees(f32 radians) noexcept {
    return radians * (180.f / kPi);
}

// 에르미트 보간: x <= e0 → 0, x >= e1 → 1 (edge0 == edge1 이면 계단 함수)
[[nodiscard]] constexpr f32 smoothstep(f32 edge0, f32 edge1, f32 x) noexcept {
    if (edge0 == edge1) {
        return x < edge0 ? 0.f : 1.f;
    }
    f32 t = (x - edge0) / (edge1 - edge0);
    t = t < 0.f ? 0.f : (t > 1.f ? 1.f : t);
    return t * t * (3.f - 2.f * t);
}

// 절대 오차 비교 (작은 값) — 상대 비교가 필요하면 tolerance 를 크기에 맞게 넘긴다
[[nodiscard]] inline bool approxEqual(f32 a, f32 b, f32 tolerance = 1e-5f) noexcept {
    return std::abs(a - b) <= tolerance;
}

} // namespace axiontela
