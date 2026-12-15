#include <doctest/doctest.h>

#include <set>
#include <string>

#include <axiontela/utility/Uuid.hpp>

using namespace axiontela;

TEST_CASE("fromRandomBits sets version and variant") {
    const Uuid u = Uuid::fromRandomBits(0x0123456789abcdefull, 0xfedcba9876543210ull);
    CHECK(u.version() == 4);
    CHECK((u.bytes[8] & 0xC0) == 0x80);
    CHECK(u.toString() == "01234567-89ab-4def-bedc-ba9876543210");
}

TEST_CASE("parse round-trips and accepts braces and upper case") {
    const std::string text = "01234567-89ab-4def-bedc-ba9876543210";
    auto a = Uuid::parse(text);
    REQUIRE(a.has_value());
    CHECK(a->toString() == text);
    auto b = Uuid::parse("{01234567-89AB-4DEF-BEDC-BA9876543210}");
    REQUIRE(b.has_value());
    CHECK(*a == *b);
}

TEST_CASE("parse rejects malformed text") {
    CHECK_FALSE(Uuid::parse("").has_value());
    CHECK_FALSE(Uuid::parse("01234567-89ab-4def-bedc-ba987654321").has_value());
    CHECK_FALSE(Uuid::parse("01234567x89ab-4def-bedc-ba9876543210").has_value());
    // 잘못된 위치의 하이픈 · 하이픈만으로 구성된 문자열 거부 (OOB 방지 회귀)
    CHECK_FALSE(Uuid::parse("------------------------------------").has_value());
    CHECK_FALSE(Uuid::parse("00000000-0000-0000-0000-00000000-000").has_value());
    CHECK_FALSE(Uuid::parse("00--0000-0000-0000-0000-000000000000").has_value());
    auto bad = Uuid::parse("0123456g-89ab-4def-bedc-ba9876543210");
    REQUIRE_FALSE(bad.has_value());
    CHECK(bad.error().code == ErrorCode::ParseError);
}

TEST_CASE("nil and ordering") {
    Uuid nil;
    CHECK(nil.isNil());
    CHECK(nil.toString() == "00000000-0000-0000-0000-000000000000");
    CHECK(nil < Uuid::fromRandomBits(0, 0));
}

TEST_CASE("generateV4 produces distinct v4 ids") {
    std::set<Uuid> seen;
    for (int i = 0; i < 1000; ++i) {
        const Uuid u = Uuid::generateV4();
        CHECK(u.version() == 4);
        seen.insert(u);
    }
    CHECK(seen.size() == 1000);
}
