#include <axiontela/math/Mat4.hpp>

#include <cmath>
#include <utility>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {
namespace {

using Rows = std::array<std::array<f32, 8>, 4>; // [A | I] 확대 행렬, 행 우선

} // namespace

f32 determinant(const Mat4& m) noexcept {
    // 부분 피벗 가우스 소거 — 대각 곱 × 행 교환 부호
    std::array<std::array<f32, 4>, 4> a{};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            a[static_cast<usize>(r)][static_cast<usize>(c)] = m.at(r, c);
        }
    }
    f32 det = 1.f;
    for (usize col = 0; col < 4; ++col) {
        usize pivot = col;
        for (usize r = col + 1; r < 4; ++r) {
            if (std::abs(a[r][col]) > std::abs(a[pivot][col])) {
                pivot = r;
            }
        }
        if (a[pivot][col] == 0.f) {
            return 0.f;
        }
        if (pivot != col) {
            std::swap(a[pivot], a[col]);
            det = -det;
        }
        det *= a[col][col];
        for (usize r = col + 1; r < 4; ++r) {
            const f32 factor = a[r][col] / a[col][col];
            for (usize c = col; c < 4; ++c) {
                a[r][c] -= factor * a[col][c];
            }
        }
    }
    return det;
}

std::optional<Mat4> inverse(const Mat4& m, f32 epsilon) noexcept {
    // 부분 피벗 가우스-조던 소거. 피벗 크기가 epsilon 이하면 특이 행렬로 본다.
    Rows a{};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            const f32 v = m.at(r, c);
            if (!std::isfinite(v)) {
                return std::nullopt;
            }
            a[static_cast<usize>(r)][static_cast<usize>(c)] = v;
        }
        a[static_cast<usize>(r)][static_cast<usize>(4 + r)] = 1.f;
    }
    for (usize col = 0; col < 4; ++col) {
        usize pivot = col;
        for (usize r = col + 1; r < 4; ++r) {
            if (std::abs(a[r][col]) > std::abs(a[pivot][col])) {
                pivot = r;
            }
        }
        if (!std::isfinite(a[pivot][col]) || !(std::abs(a[pivot][col]) > epsilon)) {
            return std::nullopt;
        }
        std::swap(a[pivot], a[col]);
        const f32 inv = 1.f / a[col][col];
        for (f32& v : a[col]) {
            v *= inv;
        }
        for (usize r = 0; r < 4; ++r) {
            if (r == col) {
                continue;
            }
            const f32 factor = a[r][col];
            for (usize c = 0; c < 8; ++c) {
                a[r][c] -= factor * a[col][c];
            }
        }
    }
    Mat4 out;
    for (usize c = 0; c < 4; ++c) {
        out.columns[c] = {a[0][4 + c], a[1][4 + c], a[2][4 + c], a[3][4 + c]};
    }
    return out;
}

} // namespace axiontela
