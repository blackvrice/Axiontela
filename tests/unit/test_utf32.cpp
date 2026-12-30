// Axiontela v0.4.0 단위 테스트: 엄격한 RFC 3629 UTF-8 검증 및 UTF-32 변환
#include <doctest/doctest.h>

#include <axiontela/text/Utf32.hpp>

TEST_SUITE("text") {

    TEST_CASE("utf32: round-trip ASCII, Korean, and emoji") {
        const std::string sample = "Hello \xED\x95\x9C\xEA\xB8\x80 \xF0\x9F\x9A\x80"; // "Hello 한글 🚀"
        CHECK(axiontela::utf32::isValidUtf8(sample));

        auto u32 = axiontela::utf32::fromUtf8(sample);
        REQUIRE(u32.has_value());
        CHECK(u32->size() == 10);

        auto back = axiontela::utf32::toUtf8(*u32);
        REQUIRE(back.has_value());
        CHECK(*back == sample);
    }

    TEST_CASE("utf32: rejects overlong, surrogate, and truncated UTF-8") {
        CHECK_FALSE(axiontela::utf32::isValidUtf8(std::string_view("\xC0\xAF", 2)));          // overlong '/'
        CHECK_FALSE(axiontela::utf32::isValidUtf8(std::string_view("\xED\xA0\x80", 3)));      // U+D800 surrogate
        CHECK_FALSE(axiontela::utf32::isValidUtf8(std::string_view("\xF0\x9F\x9A", 3)));      // truncated 4-byte
        CHECK_FALSE(axiontela::utf32::fromUtf8(std::string_view("\xFF", 1)).has_value());

        const std::u32string badCp{0xD800u};
        CHECK_FALSE(axiontela::utf32::toUtf8(badCp).has_value());
    }

} // TEST_SUITE
