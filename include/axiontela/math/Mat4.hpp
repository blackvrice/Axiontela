#pragma once
// 4x4 행렬 (Math 모듈). 열 우선 저장 (column-major: m[col][row]), 열 벡터 규약 (v' = M * v).
// 그래픽 API 별 투영 행렬 (깊이 범위 · Y 방향) 은 Core SDK 범위 밖이다 — 그래픽스 SDK 가 만든다.
// 스레드 안전: 값 타입.
//
//   Mat4 world = Mat4::translation({1, 2, 3}) * Mat4::rotation(q) * Mat4::scale({2, 2, 2});
//   Vec3 p = transformPoint(world, {0, 0, 0});
//   auto inv = inverse(world);                 // std::optional — 특이 행렬이면 nullopt

#include <array>
#include <cmath>
#include <optional>

#include <axiontela/math/Quat.hpp>
#include <axiontela/math/Vec3.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

struct Mat4 {
    std::array<Vec4, 4> columns{Vec4{1.f, 0.f, 0.f, 0.f}, Vec4{0.f, 1.f, 0.f, 0.f}, Vec4{0.f, 0.f, 1.f, 0.f},
                                Vec4{0.f, 0.f, 0.f, 1.f}};

    friend constexpr bool operator==(const Mat4&, const Mat4&) noexcept = default;

    [[nodiscard]] static constexpr Mat4 identity() noexcept { return {}; }

    [[nodiscard]] static constexpr Mat4 translation(Vec3 t) noexcept {
        Mat4 m;
        m.columns[3] = {t.x, t.y, t.z, 1.f};
        return m;
    }
    [[nodiscard]] static constexpr Mat4 scale(Vec3 s) noexcept {
        Mat4 m;
        m.columns[0].x = s.x;
        m.columns[1].y = s.y;
        m.columns[2].z = s.z;
        return m;
    }
    // 단위 쿼터니언 → 회전 행렬
    [[nodiscard]] static constexpr Mat4 rotation(Quat q) noexcept {
        const f32 xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
        const f32 xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
        const f32 wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
        Mat4 m;
        m.columns[0] = {1.f - 2.f * (yy + zz), 2.f * (xy + wz), 2.f * (xz - wy), 0.f};
        m.columns[1] = {2.f * (xy - wz), 1.f - 2.f * (xx + zz), 2.f * (yz + wx), 0.f};
        m.columns[2] = {2.f * (xz + wy), 2.f * (yz - wx), 1.f - 2.f * (xx + yy), 0.f};
        return m;
    }

    // (row, col) 원소
    [[nodiscard]] constexpr f32 at(int row, int col) const noexcept {
        const Vec4& c = columns[static_cast<usize>(col)];
        return row == 0 ? c.x : row == 1 ? c.y : row == 2 ? c.z : c.w;
    }

    constexpr Vec4 operator*(Vec4 v) const noexcept {
        return columns[0] * v.x + columns[1] * v.y + columns[2] * v.z + columns[3] * v.w;
    }
    constexpr Mat4 operator*(const Mat4& b) const noexcept {
        Mat4 r;
        for (usize c = 0; c < 4; ++c) {
            r.columns[c] = (*this) * b.columns[c];
        }
        return r;
    }
};

[[nodiscard]] constexpr Vec3 transformPoint(const Mat4& m, Vec3 p) noexcept {
    return (m * Vec4{p.x, p.y, p.z, 1.f}).xyz();
}
[[nodiscard]] constexpr Vec3 transformVector(const Mat4& m, Vec3 v) noexcept {
    return (m * Vec4{v.x, v.y, v.z, 0.f}).xyz();
}

[[nodiscard]] constexpr Mat4 transpose(const Mat4& m) noexcept {
    Mat4 r;
    for (int c = 0; c < 4; ++c) {
        r.columns[static_cast<usize>(c)] = {m.at(c, 0), m.at(c, 1), m.at(c, 2), m.at(c, 3)};
    }
    return r;
}

// 부분 피벗 가우스-조던 소거. 피벗 크기 <= epsilon 이거나 비유한 원소(NaN/Inf)이면 nullopt
[[nodiscard]] std::optional<Mat4> inverse(const Mat4& m, f32 epsilon = 1e-12f) noexcept;
[[nodiscard]] f32 determinant(const Mat4& m) noexcept;

} // namespace axiontela
