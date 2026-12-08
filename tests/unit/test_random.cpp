#include <doctest/doctest.h>

#include <set>

#include <axiontela/random/CounterRng.hpp>

using namespace axiontela;
using namespace axiontela::random;

TEST_SUITE("random") {

    TEST_CASE("rng: frozen output values") {
        // ★ 동결 단언. 이 값이 바뀌면 모든 골든 해시가 바뀐다 → kSimVersion++ (CounterRng.hpp 머리말)
        CHECK(splitMix64(0) == 0xe220a8397b1dcdafull);
        CounterRng r(42);
        const u64 a = r.nextU64();
        const u64 b = r.nextU64();
        CHECK(a == splitMix64(42));
        CHECK(b == splitMix64(42 + 0x9e3779b97f4a7c15ull));
        CHECK(r.counter() == 2);
    }

    TEST_CASE("rng: same seed same sequence, different seed different sequence") {
        CounterRng a(7);
        CounterRng b(7);
        CounterRng c(8);
        bool anyDiff = false;
        for (int i = 0; i < 100; ++i) {
            const u64 x = a.nextU64();
            CHECK(x == b.nextU64());
            anyDiff = anyDiff || x != c.nextU64();
        }
        CHECK(anyDiff);
    }

    TEST_CASE("rng: below and unit stay in range") {
        CounterRng r(123);
        std::set<u32> seen;
        for (int i = 0; i < 10000; ++i) {
            const u32 v = r.below(10);
            REQUIRE(v < 10);
            seen.insert(v);
            const f32 u = r.unitF32();
            REQUIRE(u >= 0.f);
            REQUIRE(u < 1.f);
            const f32 g = r.rangeF32(-2.f, 3.f);
            REQUIRE(g >= -2.f);
            REQUIRE(g < 3.f);
        }
        CHECK(seen.size() == 10);
        CHECK(r.below(0) == 0);
    }

    TEST_CASE("rng: mixSeed is order sensitive") {
        CHECK(mixSeed(1, 2) != mixSeed(2, 1));
        CHECK(mixSeed(1, 2) == mixSeed(1, 2));
    }

} // TEST_SUITE
