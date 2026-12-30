#pragma once
// 3x3 열 우선(Column-Major) 행렬 (Math 모듈, v0.5.0).
// Mat4와 동일한 열 우선 규약: col[c]가 c번째 열, m[c * 3 + r]이 (r행, c열) 원소.

#include <array>
#include <cmath>

#include <axiontela/base/Types.hpp>
#include <axiontela/math/Vec3.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

struct Mat3 {
    std::array<f32, 9> m{
        1.f, 0.f, 0.f,
        0.f, 1.f, 0.f,
        0.f, 0.f, 1.f,
    };

    [[nodiscard]] constexpr f32& at(usize row, usize col) noexcept { return m[col * 3 + row]; }
    [[nodiscard]] constexpr f32 at(usize row, usize col) const noexcept { return m[col * 3 + row]; }

    [[nodiscard]] static constexpr Mat3 identity() noexcept { return Mat3{}; }

    [[nodiscard]] static constexpr Mat3 scale(f32 sx, f32 sy, f32 sz) noexcept {
        Mat3 r{};
        r.m = {sx, 0.f, 0.f, 0.f, sy, 0.f, 0.f, 0.f, sz};
        return r;
    }

    [[nodiscard]] static inline Mat3 rotationZ(f32 radians) noexcept {
        const f32 c = std::cos(radians);
        const f32 s = std::sin(radians);
        Mat3 r{};
        r.m = {c, s, 0.f, -s, c, 0.f, 0.f, 0.f, 1.f};
        return r;
    }

    [[nodiscard]] constexpr Mat3 transpose() const noexcept {
        Mat3 r{};
        for (usize row = 0; row < 3; ++row) {
            for (usize col = 0; col < 3; ++col) {
                r.at(row, col) = at(col, row);
            }
        }
        return r;
    }

    [[nodiscard]] constexpr f32 determinant() const noexcept {
        return at(0, 0) * (at(1, 1) * at(2, 2) - at(1, 2) * at(2, 1))
             - at(0, 1) * (at(1, 0) * at(2, 2) - at(1, 2) * at(2, 0))
             + at(0, 2) * (at(1, 0) * at(2, 1) - at(1, 1) * at(2, 0));
    }

    [[nodiscard]] constexpr Vec3 operator*(Vec3 v) const noexcept {
        return {
            at(0, 0) * v.x + at(0, 1) * v.y + at(0, 2) * v.z,
            at(1, 0) * v.x + at(1, 1) * v.y + at(1, 2) * v.z,
            at(2, 0) * v.x + at(2, 1) * v.y + at(2, 2) * v.z,
        };
    }

    [[nodiscard]] constexpr Mat3 operator*(const Mat3& o) const noexcept {
        Mat3 r{};
        for (usize col = 0; col < 3; ++col) {
            for (usize row = 0; row < 3; ++row) {
                r.at(row, col) = at(row, 0) * o.at(0, col)
                               + at(row, 1) * o.at(1, col)
                               + at(row, 2) * o.at(2, col);
            }
        }
        return r;
    }

    friend constexpr bool operator==(const Mat3&, const Mat3&) noexcept = default;
};

} // namespace axiontela
