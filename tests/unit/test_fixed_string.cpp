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

        // 자기 버퍼 참조(aliasing) 대입에서도 원본이 보존되어야 한다
        FixedString<16> self;
        REQUIRE(self.assign("hello"));
        REQUIRE(self.assign(self.view()));
        CHECK(self.view() == "hello");
        REQUIRE(self.assign(self.view().substr(1, 3)));
        CHECK(self.view() == "ell");
    }

} // TEST_SUITE
