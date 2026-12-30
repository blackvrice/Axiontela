// Axiontela v0.5.0 단위 테스트: Aabb2/Aabb3 및 Mat3
#include <doctest/doctest.h>

#include <axiontela/math/Aabb.hpp>
#include <axiontela/math/Mat3.hpp>

TEST_SUITE("math") {

    TEST_CASE("Aabb2 and Aabb3: expand, contains, intersects, merged") {
        axiontela::Aabb2 box;
        CHECK(box.empty());
        box.expand({0.f, 0.f});
        box.expand({4.f, 6.f});
        CHECK_FALSE(box.empty());
        CHECK(box.center() == axiontela::Vec2{2.f, 3.f});
        CHECK(box.size() == axiontela::Vec2{4.f, 6.f});
        CHECK(box.contains({2.f, 3.f}));
        CHECK_FALSE(box.contains({5.f, 3.f}));

        axiontela::Aabb2 other{{3.f, 5.f}, {8.f, 9.f}};
        CHECK(box.intersects(other));
        auto merged = box.merged(other);
        CHECK(merged.min == axiontela::Vec2{0.f, 0.f});
        CHECK(merged.max == axiontela::Vec2{8.f, 9.f});

        axiontela::Aabb3 b3;
        b3.expand({-1.f, -2.f, -3.f});
        b3.expand({1.f, 2.f, 3.f});
        CHECK(b3.contains({0.f, 0.f, 0.f}));
        CHECK(b3.size() == axiontela::Vec3{2.f, 4.f, 6.f});
    }

    TEST_CASE("Mat3: identity, scale, transpose, determinant, multiplication") {
        const auto s = axiontela::Mat3::scale(2.f, 3.f, 4.f);
        CHECK(s.determinant() == doctest::Approx(24.f));
        const axiontela::Vec3 v = s * axiontela::Vec3{1.f, 2.f, 3.f};
        CHECK(v == axiontela::Vec3{2.f, 6.f, 12.f});

        const auto rot = axiontela::Mat3::rotationZ(1.57079632679f);
        const axiontela::Vec3 r = rot * axiontela::Vec3{1.f, 0.f, 0.f};
        CHECK(r.x == doctest::Approx(0.f).epsilon(1e-5f));
        CHECK(r.y == doctest::Approx(1.f).epsilon(1e-5f));

        // 직교 행렬이므로 R^T * R == I
        const auto eye = rot.transpose() * rot;
        CHECK(eye.determinant() == doctest::Approx(1.f).epsilon(1e-5f));
    }

} // TEST_SUITE
