#include <doctest/doctest.h>

#include <axiontela/text/TextUtil.hpp>

using namespace axiontela;

TEST_CASE("TextUtil: trim, split, join, case conversion, and numeric parsing") {
    CHECK(trim("  \t hello \r\n ") == "hello");
    CHECK(trimLeft("  abc") == "abc");
    CHECK(trimRight("abc  ") == "abc");
    CHECK(startsWith("axiontela", "axion"));
    CHECK(endsWith("axiontela", "tela"));

    const auto parts = split("a,,b,c", ',', true);
    REQUIRE(parts.size() == 3u);
    CHECK(parts[0] == "a");
    CHECK(parts[1] == "b");
    CHECK(parts[2] == "c");
    CHECK(join(parts, "-") == "a-b-c");

    CHECK(toLowerAscii("AxionTELA-0.3.2") == "axiontela-0.3.2");
    CHECK(toUpperAscii("AxionTELA-0.3.2") == "AXIONTELA-0.3.2");

    CHECK(parseInt<i32>(" -42 ") == -42);
    CHECK(parseInt<u32>("FF", 16) == 255u);
    CHECK_FALSE(parseInt<i32>("12abc").has_value());

    const auto d = parseDouble(" 3.14159 ");
    REQUIRE(d.has_value());
    CHECK(*d == doctest::Approx(3.14159));
    CHECK_FALSE(parseDouble("not-a-number").has_value());
}
