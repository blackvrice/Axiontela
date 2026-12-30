#pragma once
// 2D / 3D 축 정렬 경계 상자 (Math 모듈, v0.5.0).
// 스레드 안전: 값 타입.

#include <algorithm>
#include <limits>

#include <axiontela/base/Types.hpp>
#include <axiontela/math/Vec2.hpp>
#include <axiontela/math/Vec3.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

/// 2D 축 정렬 경계 상자 (Axis-Aligned Bounding Box).
struct Aabb2 {
    Vec2 min{std::numeric_limits<f32>::infinity(), std::numeric_limits<f32>::infinity()};
    Vec2 max{-std::numeric_limits<f32>::infinity(), -std::numeric_limits<f32>::infinity()};

    [[nodiscard]] constexpr bool empty() const noexcept {
        return min.x > max.x || min.y > max.y;
    }

    [[nodiscard]] constexpr Vec2 center() const noexcept {
        return (min + max) * 0.5f;
    }

    [[nodiscard]] constexpr Vec2 size() const noexcept {
        return empty() ? Vec2{} : (max - min);
    }

    constexpr void expand(Vec2 p) noexcept {
        min.x = std::min(min.x, p.x);
        min.y = std::min(min.y, p.y);
        max.x = std::max(max.x, p.x);
        max.y = std::max(max.y, p.y);
    }

    [[nodiscard]] constexpr bool contains(Vec2 p) const noexcept {
        return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y;
    }

    [[nodiscard]] constexpr bool intersects(const Aabb2& o) const noexcept {
        if (empty() || o.empty()) return false;
        return min.x <= o.max.x && max.x >= o.min.x && min.y <= o.max.y && max.y >= o.min.y;
    }

    [[nodiscard]] constexpr Aabb2 merged(const Aabb2& o) const noexcept {
        if (empty()) return o;
        if (o.empty()) return *this;
        return {
            {std::min(min.x, o.min.x), std::min(min.y, o.min.y)},
            {std::max(max.x, o.max.x), std::max(max.y, o.max.y)},
        };
    }

    friend constexpr bool operator==(const Aabb2&, const Aabb2&) noexcept = default;
};

/// 3D 축 정렬 경계 상자 (Axis-Aligned Bounding Box).
struct Aabb3 {
    Vec3 min{std::numeric_limits<f32>::infinity(),
             std::numeric_limits<f32>::infinity(),
             std::numeric_limits<f32>::infinity()};
    Vec3 max{-std::numeric_limits<f32>::infinity(),
             -std::numeric_limits<f32>::infinity(),
             -std::numeric_limits<f32>::infinity()};

    [[nodiscard]] constexpr bool empty() const noexcept {
        return min.x > max.x || min.y > max.y || min.z > max.z;
    }

    [[nodiscard]] constexpr Vec3 center() const noexcept {
        return (min + max) * 0.5f;
    }

    [[nodiscard]] constexpr Vec3 size() const noexcept {
        return empty() ? Vec3{} : (max - min);
    }

    constexpr void expand(Vec3 p) noexcept {
        min.x = std::min(min.x, p.x);
        min.y = std::min(min.y, p.y);
        min.z = std::min(min.z, p.z);
        max.x = std::max(max.x, p.x);
        max.y = std::max(max.y, p.y);
        max.z = std::max(max.z, p.z);
    }

    [[nodiscard]] constexpr bool contains(Vec3 p) const noexcept {
        return p.x >= min.x && p.x <= max.x
            && p.y >= min.y && p.y <= max.y
            && p.z >= min.z && p.z <= max.z;
    }

    [[nodiscard]] constexpr bool intersects(const Aabb3& o) const noexcept {
        if (empty() || o.empty()) return false;
        return min.x <= o.max.x && max.x >= o.min.x
            && min.y <= o.max.y && max.y >= o.min.y
            && min.z <= o.max.z && max.z >= o.min.z;
    }

    [[nodiscard]] constexpr Aabb3 merged(const Aabb3& o) const noexcept {
        if (empty()) return o;
        if (o.empty()) return *this;
        return {
            {std::min(min.x, o.min.x), std::min(min.y, o.min.y), std::min(min.z, o.min.z)},
            {std::max(max.x, o.max.x), std::max(max.y, o.max.y), std::max(max.z, o.max.z)},
        };
    }

    friend constexpr bool operator==(const Aabb3&, const Aabb3&) noexcept = default;
};

} // namespace axiontela
