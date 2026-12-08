#include <doctest/doctest.h>

#include <axiontela/collections/FixedString.hpp>

using namespace axiontela;

TEST_SUITE("collections") {

    TEST_CASE("fixed string: overflow is rejected and leaves content unchanged") {
        FixedString<8> s;
        CHECK(s.assign("abc"));
        CHECK(s == "abc");
        CHECK_FALSE(s.assign("too long!"));
        CHECK(s.view() == "abc");
        CHECK(FixedString<8>::kCapacity == 7);
        constexpr auto c = FixedString<16>::from("eco.rabbit");
        static_assert(c.size() == 10);
    }

} // TEST_SUITE
