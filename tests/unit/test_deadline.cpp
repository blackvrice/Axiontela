// Axiontela v0.4.0 단위 테스트: Deadline
#include <doctest/doctest.h>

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

} // TEST_SUITE
