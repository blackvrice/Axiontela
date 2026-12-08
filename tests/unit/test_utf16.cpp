#include <doctest/doctest.h>

#include <axiontela/text/Utf16.hpp>

using namespace axiontela;

TEST_SUITE("text") {

    TEST_CASE("utf16: round trip including astral plane") {
        const std::string s = "a한\xF0\x9F\x98\x80"; // a 한 😀
        const std::u16string w = utf16::fromUtf8(s);
        REQUIRE(w.size() == 4); // 😀 은 서로게이트 쌍
        CHECK(w[0] == u'a');
        CHECK(w[1] == u'한');
        CHECK(w[2] == 0xD83D);
        CHECK(w[3] == 0xDE00);
        CHECK(utf16::toUtf8(w) == s);
    }

    TEST_CASE("utf16: lone surrogate becomes U+FFFD") {
        const char16_t lone[] = {0xD800, u'x'};
        CHECK(utf16::toUtf8(std::u16string_view(lone, 2)) == "\xEF\xBF\xBDx");
    }

} // TEST_SUITE
