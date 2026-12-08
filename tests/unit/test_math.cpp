#include <doctest/doctest.h>

#include <axiontela/math/Vec2.hpp>

using namespace axiontela;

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

} // TEST_SUITE
