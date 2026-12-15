#pragma once
// 3D · 4D 벡터 (Math 모듈). f32, 값 타입, constexpr 산술.
// 스레드 안전: 값 타입.
//
//   axiontela::Vec3 n = axiontela::normalize(axiontela::cross(a, b));
//   float d = axiontela::dot(n, p);

#include <cmath>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

struct Vec3 {
    f32 x = 0.f;
    f32 y = 0.f;
    f32 z = 0.f;

    friend constexpr bool operator==(const Vec3&, const Vec3&) noexcept = default;

    constexpr Vec3 operator+(Vec3 o) const noexcept { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(Vec3 o) const noexcept { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(f32 s) const noexcept { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator/(f32 s) const noexcept { return {x / s, y / s, z / s}; }
    constexpr Vec3 operator-() const noexcept { return {-x, -y, -z}; }
    constexpr Vec3& operator+=(Vec3 o) noexcept {
        x += o.x;
        y += o.y;
        z += o.z;
        return *this;
    }
    constexpr Vec3& operator-=(Vec3 o) noexcept {
        x -= o.x;
        y -= o.y;
        z -= o.z;
        return *this;
    }
    constexpr Vec3& operator*=(f32 s) noexcept {
        x *= s;
        y *= s;
        z *= s;
        return *this;
    }
};

constexpr Vec3 operator*(f32 s, Vec3 v) noexcept {
    return v * s;
}
[[nodiscard]] constexpr f32 dot(Vec3 a, Vec3 b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
[[nodiscard]] constexpr Vec3 cross(Vec3 a, Vec3 b) noexcept {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
[[nodiscard]] constexpr f32 lengthSquared(Vec3 v) noexcept {
    return dot(v, v);
}
[[nodiscard]] inline f32 length(Vec3 v) noexcept {
    return std::sqrt(lengthSquared(v));
}
// 길이 0 또는 비유한(Inf/NaN)이면 0 벡터를 돌려준다 (NaN 을 만들지 않는다)
[[nodiscard]] inline Vec3 normalize(Vec3 v) noexcept {
    const f32 len = length(v);
    return (std::isfinite(len) && len > 0.f) ? v / len : Vec3{};
}
[[nodiscard]] constexpr Vec3 lerp(Vec3 a, Vec3 b, f32 t) noexcept {
    return a + (b - a) * t;
}

struct Vec4 {
    f32 x = 0.f;
    f32 y = 0.f;
    f32 z = 0.f;
    f32 w = 0.f;

    friend constexpr bool operator==(const Vec4&, const Vec4&) noexcept = default;

    constexpr Vec4 operator+(Vec4 o) const noexcept { return {x + o.x, y + o.y, z + o.z, w + o.w}; }
    constexpr Vec4 operator-(Vec4 o) const noexcept { return {x - o.x, y - o.y, z - o.z, w - o.w}; }
    constexpr Vec4 operator*(f32 s) const noexcept { return {x * s, y * s, z * s, w * s}; }
    constexpr Vec4 operator/(f32 s) const noexcept { return {x / s, y / s, z / s, w / s}; }
    constexpr Vec4 operator-() const noexcept { return {-x, -y, -z, -w}; }
    [[nodiscard]] constexpr Vec3 xyz() const noexcept { return {x, y, z}; }
};

[[nodiscard]] constexpr f32 dot(Vec4 a, Vec4 b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}
[[nodiscard]] constexpr Vec4 lerp(Vec4 a, Vec4 b, f32 t) noexcept {
    return a + (b - a) * t;
}

} // namespace axiontela
