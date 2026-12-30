// Axiontela v0.4.0 단위 테스트: Deadline
#include <doctest/doctest.h>

#include <limits>
#include <axiontela/time/Deadline.hpp>

TEST_SUITE("time") {

    TEST_CASE("Deadline: infinite, expired, and remaining time") {
        const auto inf = axiontela::Deadline::infinite();
        CHECK(inf.isInfinite());
        CHECK_FALSE(inf.expired());
        CHECK(inf.remaining() == axiontela::Duration::max());

        const auto nowTp = axiontela::now();
        const auto past = axiontela::Deadline::fromMilliseconds(-50);
        CHECK(past.expired());
        CHECK(past.remaining() == axiontela::Duration::zero());
        CHECK(past.remainingMilliseconds() == 0);

        const auto future = axiontela::Deadline::fromMilliseconds(500);
        CHECK_FALSE(future.expired(nowTp));
        CHECK(future.remaining(nowTp) > axiontela::Duration::zero());
        CHECK(future.expired(nowTp + std::chrono::seconds(2)));
    }

    TEST_CASE("Deadline v1.0.2 regression: saturation without signed overflow") {
        constexpr axiontela::i64 kMax = std::numeric_limits<axiontela::i64>::max();
        constexpr axiontela::i64 kMin = std::numeric_limits<axiontela::i64>::min();

        const auto dMax = axiontela::Deadline::fromNow(axiontela::Duration::max());
        CHECK_FALSE(dMax.expired());
        CHECK(dMax.target() == axiontela::TimePoint::max());
        CHECK(dMax.remaining() > axiontela::Duration::zero());

        const auto dMin = axiontela::Deadline::fromNow(axiontela::Duration::min());
        CHECK(dMin.expired());
        CHECK(dMin.remaining() == axiontela::Duration::zero());

        const auto msMax = axiontela::Deadline::fromMilliseconds(kMax);
        CHECK_FALSE(msMax.expired());
        CHECK(msMax.target() == axiontela::TimePoint::max());

        const auto msMin = axiontela::Deadline::fromMilliseconds(kMin);
        CHECK(msMin.expired());
        CHECK(msMin.remaining() == axiontela::Duration::zero());
    }

} // TEST_SUITE
