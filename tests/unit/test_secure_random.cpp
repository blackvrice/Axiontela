// Axiontela v0.4.0 단위 테스트: OS CSPRNG SecureRandom
#include <doctest/doctest.h>

#include <algorithm>
#include <array>

#include <axiontela/random/SecureRandom.hpp>

TEST_SUITE("random") {

    TEST_CASE("SecureRandom: fills non-zero entropy and produces distinct 64-bit values") {
        std::array<std::byte, 32> buf{};
        auto r = axiontela::fillSecureBytes(buf);
        REQUIRE(r.has_value());
        const bool anyNonZero = std::any_of(buf.begin(), buf.end(), [](std::byte b) { return b != std::byte{0}; });
        CHECK(anyNonZero);

        auto a = axiontela::secureU64();
        auto b = axiontela::secureU64();
        REQUIRE(a.has_value());
        REQUIRE(b.has_value());
        CHECK(*a != *b);

        auto u = axiontela::secureU32();
        REQUIRE(u.has_value());
    }

} // TEST_SUITE
