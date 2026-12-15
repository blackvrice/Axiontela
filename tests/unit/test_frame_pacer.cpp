#include <doctest/doctest.h>

#include <chrono>
#include <thread>

#include <axiontela/time/FramePacer.hpp>

using namespace axiontela;
using namespace std::chrono_literals;

TEST_CASE("FixedTimestep counts whole steps and keeps the remainder") {
    FixedTimestep step(10ms);
    CHECK(step.advance(25ms) == 2);
    CHECK(step.interpolationAlpha() == doctest::Approx(0.5));
    CHECK(step.advance(5ms) == 1);
    CHECK(step.interpolationAlpha() == doctest::Approx(0.0));
    CHECK(step.totalSteps() == 3);
    CHECK(step.advance(-5ms) == 0); // 음수는 무시
}

TEST_CASE("FixedTimestep caps steps and drops the excess") {
    FixedTimestep step(10ms, 4);
    CHECK(step.advance(1000ms) == 4);
    CHECK(step.droppedTime() == 960ms);
    CHECK(step.interpolationAlpha() < 1.0);
    step.reset();
    CHECK(step.totalSteps() == 0);
}

TEST_CASE("Timer expires") {
    Timer t(20ms);
    CHECK_FALSE(t.expired());
    CHECK(t.remaining() <= 20ms);
    std::this_thread::sleep_for(30ms);
    CHECK(t.expired());
    CHECK(t.remaining() == Duration::zero());
    t.restart(1h);
    CHECK_FALSE(t.expired());
}

TEST_CASE("FramePacer waits roughly one target per frame") {
    FramePacer pacer(5ms);
    pacer.reset();
    Stopwatch sw;
    for (int i = 0; i < 10; ++i) {
        pacer.waitForNextFrame();
    }
    const auto elapsed = sw.elapsed();
    CHECK(elapsed >= 45ms);   // 10 프레임 × 5ms (첫 경계는 reset 기준)
    CHECK(elapsed < 1000ms);  // CI 부하 여유
}

TEST_CASE("FixedTimestep and FramePacer handle non-positive durations safely") {
    FixedTimestep zeroStep(Duration::zero());
    CHECK(zeroStep.advance(16ms) == 0);
    CHECK(zeroStep.interpolationAlpha() == 0.0);

    FixedTimestep negStep(-10ms);
    CHECK(negStep.advance(16ms) == 0);
    CHECK(negStep.interpolationAlpha() == 0.0);

    FramePacer negPacer(-5ms, -100ms);
    CHECK(negPacer.target() == Duration::zero());
    (void)negPacer.waitForNextFrame();
}
