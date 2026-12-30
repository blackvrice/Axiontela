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

TEST_CASE("TextUtil v1.0.2 regression: parseDouble cross-platform consistency") {
    // 정상 십진 실수 표기
    CHECK(parseDouble("0").value() == 0.0);
    CHECK(parseDouble("-0").value() == 0.0);
    CHECK(parseDouble("1.5").value() == doctest::Approx(1.5));
    CHECK(parseDouble("-1.5").value() == doctest::Approx(-1.5));
    CHECK(parseDouble("+1.5").value() == doctest::Approx(1.5));
    CHECK(parseDouble(".5").value() == doctest::Approx(0.5));
    CHECK(parseDouble("1.").value() == doctest::Approx(1.0));
    CHECK(parseDouble("1e10").value() == doctest::Approx(1e10));
    CHECK(parseDouble("1e-10").value() == doctest::Approx(1e-10));
    CHECK(parseDouble("  -2.5E+3 \t").value() == doctest::Approx(-2500.0));

    // 플랫폼 간 차이를 유발하는 비십진/비유한/잘못된 입력은 일관되게 거부
    CHECK_FALSE(parseDouble("0x1p2").has_value());
    CHECK_FALSE(parseDouble("NaN").has_value());
    CHECK_FALSE(parseDouble("nan").has_value());
    CHECK_FALSE(parseDouble("Infinity").has_value());
    CHECK_FALSE(parseDouble("-inf").has_value());
    CHECK_FALSE(parseDouble("").has_value());
    CHECK_FALSE(parseDouble("   \t\r\n ").has_value());
    CHECK_FALSE(parseDouble("1 2").has_value());
    CHECK_FALSE(parseDouble("1.5abc").has_value());
    CHECK_FALSE(parseDouble(".").has_value());
    CHECK_FALSE(parseDouble("+").has_value());
    CHECK_FALSE(parseDouble("1e").has_value());

    // 127, 128, 129자 긴 입력 (앞쪽 0 패딩으로 표현 가능한 유효 실수)
    for (usize len : {usize{127}, usize{128}, usize{129}}) {
        std::string s(len - 3u, '0');
        s += "1.5";
        REQUIRE(s.size() == len);
        auto v = parseDouble(s);
        REQUIRE(v.has_value());
        CHECK(*v == doctest::Approx(1.5));
    }

    // 실수 표현 범위 초과 (overflow) -> 일관되게 nullopt
    CHECK_FALSE(parseDouble("1e400").has_value());
    CHECK_FALSE(parseDouble("-1e400").has_value());

    // 300자 이상 초대형 입력(스택 256B 초과 경로)도 두 구현이 동일하게 동작
    {
        std::string huge(297, '0');
        huge += "2.5";
        auto v = parseDouble(huge);
        REQUIRE(v.has_value());
        CHECK(*v == doctest::Approx(2.5));
    }

#if AXIONTELA_HAS_FLOAT_FROM_CHARS
    // 두 파싱 구현 경로(from_chars vs strtod fallback)의 전 케이스 1:1 동치 검증
    const std::string_view vectors[] = {
        "0", "-0", "1.5", "-1.5", "+1.5", ".5", "1.", "1e10", "1e-10",
        "  -2.5E+3 \t", "0x1p2", "NaN", "nan", "Infinity", "-inf",
        "", "   ", "1 2", "1.5abc", ".", "+", "1e", "1e400", "-1e400"
    };
    for (std::string_view s : vectors) {
        const auto a = detail::parseDoubleFromCharsImpl(s);
        const auto b = detail::parseDoubleStrtodImpl(s);
        CHECK(a.has_value() == b.has_value());
        if (a.has_value() && b.has_value()) {
            CHECK(*a == doctest::Approx(*b));
        }
    }
#endif
}
