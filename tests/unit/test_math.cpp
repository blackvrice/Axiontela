#include <doctest/doctest.h>

#include <limits>

#include <axiontela/math/Mat4.hpp>
#include <axiontela/math/MathUtil.hpp>
#include <axiontela/math/Quat.hpp>
#include <axiontela/math/Vec2.hpp>
#include <axiontela/math/Vec3.hpp>

using namespace axiontela;

namespace {
bool near(Vec3 a, Vec3 b, f32 eps = 1e-5f) {
    return approxEqual(a.x, b.x, eps) && approxEqual(a.y, b.y, eps) && approxEqual(a.z, b.z, eps);
}
bool nearIdentity(const Mat4& m, f32 eps = 1e-4f) {
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            if (!approxEqual(m.at(r, c), r == c ? 1.f : 0.f, eps)) {
                return false;
            }
        }
    }
    return true;
}
} // namespace

TEST_SUITE("math") {

    TEST_CASE("vec2: arithmetic, dot and length") {
        constexpr Vec2 a{3.f, 4.f};
        static_assert((a + Vec2{1.f, 1.f}) == Vec2{4.f, 5.f});
        static_assert(a.dot({1.f, 0.f}) == 3.f);
        CHECK(a.length() == doctest::Approx(5.f));
        CHECK((2.f * a) == Vec2{6.f, 8.f});
        Vec2 b = a;
        b -= Vec2{3.f, 4.f};
        CHECK(b == Vec2{});
    }

    TEST_CASE("vec2i: ordering is x first") {
        CHECK(Vec2i{1, 9} < Vec2i{2, 0});
        CHECK((Vec2i{1, 2} + Vec2i{3, 4}) == Vec2i{4, 6});
    }

    TEST_CASE("vec3: cross, dot, normalize") {
        static_assert(cross(Vec3{1, 0, 0}, Vec3{0, 1, 0}) == Vec3{0, 0, 1});
        static_assert(dot(Vec3{1, 2, 3}, Vec3{4, 5, 6}) == 32.f);
        CHECK(length(normalize(Vec3{3, 4, 12})) == doctest::Approx(1.f));
        CHECK(normalize(Vec3{}) == Vec3{});
        CHECK(lerp(Vec3{0, 0, 0}, Vec3{2, 4, 6}, 0.5f) == Vec3{1, 2, 3});
    }

    TEST_CASE("math util: angles and smoothstep") {
        CHECK(radians(180.f) == doctest::Approx(kPi));
        CHECK(degrees(kPi / 2.f) == doctest::Approx(90.f));
        CHECK(smoothstep(0.f, 1.f, -1.f) == 0.f);
        CHECK(smoothstep(0.f, 1.f, 2.f) == 1.f);
        CHECK(smoothstep(0.f, 1.f, 0.5f) == doctest::Approx(0.5f));
    }

    TEST_CASE("quat: axis-angle rotation follows the right-hand rule") {
        const Quat q = Quat::fromAxisAngle({0, 0, 1}, radians(90.f));
        CHECK(near(rotate(q, {1, 0, 0}), {0, 1, 0}));
        const Quat y = Quat::fromAxisAngle({0, 1, 0}, radians(90.f));
        CHECK(near(rotate(y, {1, 0, 0}), {0, 0, -1}));
        // 합성: (y * q) 는 q 를 먼저
        CHECK(near(rotate(y * q, {1, 0, 0}), rotate(y, rotate(q, {1, 0, 0}))));
        CHECK(near(rotate(conjugate(q), rotate(q, {0.3f, -2.f, 5.f})), {0.3f, -2.f, 5.f}));
    }

    TEST_CASE("quat: slerp endpoints and midpoint") {
        const Quat a = Quat::identity();
        const Quat b = Quat::fromAxisAngle({0, 0, 1}, radians(90.f));
        CHECK(near(rotate(slerp(a, b, 0.f), {1, 0, 0}), {1, 0, 0}));
        CHECK(near(rotate(slerp(a, b, 1.f), {1, 0, 0}), {0, 1, 0}));
        const f32 h = std::sqrt(0.5f);
        CHECK(near(rotate(slerp(a, b, 0.5f), {1, 0, 0}), {h, h, 0}));
    }

    TEST_CASE("mat4: TRS composition matches step-by-step transforms") {
        const Quat q = Quat::fromAxisAngle({0, 0, 1}, radians(90.f));
        const Mat4 world = Mat4::translation({1, 2, 3}) * Mat4::rotation(q) * Mat4::scale({2, 2, 2});
        CHECK(near(transformPoint(world, {1, 0, 0}), {1, 4, 3}));
        CHECK(near(transformVector(world, {1, 0, 0}), {0, 2, 0}));
        CHECK(near(transformPoint(Mat4::rotation(q), {1, 0, 0}), rotate(q, {1, 0, 0})));
    }

    TEST_CASE("mat4: inverse, determinant and transpose") {
        const Quat q = normalize(Quat{0.1f, 0.7f, -0.2f, 0.6f});
        const Mat4 m = Mat4::translation({4, -1, 2}) * Mat4::rotation(q) * Mat4::scale({1, 3, 0.5f});
        const auto inv = inverse(m);
        REQUIRE(inv.has_value());
        CHECK(nearIdentity(*inv * m));
        CHECK(nearIdentity(m * *inv));
        CHECK(determinant(m) == doctest::Approx(1.5f).epsilon(1e-4));
        CHECK(determinant(Mat4::identity()) == 1.f);
        CHECK_FALSE(inverse(Mat4::scale({1, 0, 1})).has_value());
        const Mat4 t = transpose(m);
        CHECK(t.at(0, 3) == m.at(3, 0));
        CHECK(transpose(t) == m);
    }

    TEST_CASE("math: degenerate and non-finite inputs do not produce NaN") {
        const f32 inf = std::numeric_limits<f32>::infinity();
        const f32 nan = std::numeric_limits<f32>::quiet_NaN();
        CHECK(smoothstep(1.f, 1.f, 0.5f) == 0.f);
        CHECK(smoothstep(1.f, 1.f, 1.f) == 1.f);
        CHECK(normalize(Vec3{inf, 0.f, 0.f}) == Vec3{});
        CHECK(normalize(Vec3{nan, 1.f, 0.f}) == Vec3{});
        CHECK(normalize(Quat{inf, 0.f, 0.f, 1.f}) == Quat::identity());
        CHECK(normalize(Quat{nan, 0.f, 0.f, 1.f}) == Quat::identity());

        Mat4 withNan = Mat4::identity();
        withNan.columns[0].x = nan;
        CHECK_FALSE(inverse(withNan).has_value());
        Mat4 withInf = Mat4::identity();
        withInf.columns[1].y = inf;
        CHECK_FALSE(inverse(withInf).has_value());
    }

} // TEST_SUITE
