#pragma once
// 쿼터니언 (Math 모듈). 단위 쿼터니언으로 회전을 표현한다. (x, y, z) = 벡터부, w = 스칼라부.
// 오른손 좌표계, 양의 각도 = 축을 바라볼 때 반시계 방향.
// 스레드 안전: 값 타입.
//
//   Quat q = Quat::fromAxisAngle({0, 1, 0}, radians(90.f));
//   Vec3 v = rotate(q, {1, 0, 0});           // ≈ (0, 0, -1)
//   Quat m = slerp(a, b, 0.5f);

#include <cmath>

#include <axiontela/math/Vec3.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

struct Quat {
    f32 x = 0.f;
    f32 y = 0.f;
    f32 z = 0.f;
    f32 w = 1.f;

    friend constexpr bool operator==(const Quat&, const Quat&) noexcept = default;

    [[nodiscard]] static constexpr Quat identity() noexcept { return {}; }

    // axis 는 정규화되어 있어야 한다
    [[nodiscard]] static Quat fromAxisAngle(Vec3 axis, f32 angleRadians) noexcept {
        const f32 half = angleRadians * 0.5f;
        const f32 s = std::sin(half);
        return {axis.x * s, axis.y * s, axis.z * s, std::cos(half)};
    }

    // 해밀턴 곱: (a * b) 는 b 를 먼저, a 를 나중에 적용한다
    constexpr Quat operator*(Quat b) const noexcept {
        return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x,
                w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z};
    }
};

[[nodiscard]] constexpr Quat conjugate(Quat q) noexcept {
    return {-q.x, -q.y, -q.z, q.w};
}
[[nodiscard]] constexpr f32 dot(Quat a, Quat b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}
[[nodiscard]] inline Quat normalize(Quat q) noexcept {
    const f32 len = std::sqrt(dot(q, q));
    if (!std::isfinite(len) || len <= 0.f) {
        return Quat::identity();
    }
    return {q.x / len, q.y / len, q.z / len, q.w / len};
}
// 단위 쿼터니언으로 벡터 회전: v' = q v q*
[[nodiscard]] constexpr Vec3 rotate(Quat q, Vec3 v) noexcept {
    const Vec3 u{q.x, q.y, q.z};
    const Vec3 t = 2.f * cross(u, v);
    return v + q.w * t + cross(u, t);
}
// 구면 선형 보간 (최단 경로). t ∈ [0, 1]. 거의 같은 방향이면 정규화 선형 보간
[[nodiscard]] inline Quat slerp(Quat a, Quat b, f32 t) noexcept {
    f32 cosTheta = dot(a, b);
    if (cosTheta < 0.f) {
        b = {-b.x, -b.y, -b.z, -b.w};
        cosTheta = -cosTheta;
    }
    if (cosTheta > 0.9995f) {
        return normalize(Quat{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t,
                              a.w + (b.w - a.w) * t});
    }
    const f32 theta = std::acos(cosTheta);
    const f32 sinTheta = std::sin(theta);
    const f32 wa = std::sin((1.f - t) * theta) / sinTheta;
    const f32 wb = std::sin(t * theta) / sinTheta;
    return {a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb};
}

} // namespace axiontela
