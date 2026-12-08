#include <doctest/doctest.h>

#include <thread>

#include <axiontela/time/Stopwatch.hpp>

using namespace axiontela;

TEST_SUITE("time") {

    TEST_CASE("stopwatch: elapsed time is monotonic and lap restarts") {
        Stopwatch sw;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        const i64 a = sw.elapsedNanoseconds();
        CHECK(a >= 1'000'000);
        CHECK(sw.elapsedNanoseconds() >= a);
        const Duration lap = sw.lap();
        CHECK(lap.count() > 0);
        CHECK(sw.elapsed() <= lap + std::chrono::seconds(1));
    }

} // TEST_SUITE
