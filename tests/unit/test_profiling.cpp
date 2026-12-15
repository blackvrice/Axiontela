#include <doctest/doctest.h>

#include <string>
#include <thread>

#include <axiontela/profiling/Profiler.hpp>

using namespace axiontela;

TEST_CASE("profiling is off by default and records nothing") {
    profiling::clear();
    CHECK_FALSE(profiling::enabled());
    {
        AXIONTELA_PROFILE_SCOPE("ignored");
    }
    CHECK(profiling::eventCount() == 0);
}

TEST_CASE("scopes are recorded and exported as Chrome trace JSON") {
    profiling::clear();
    profiling::setEnabled(true);
    {
        AXIONTELA_PROFILE_SCOPE("outer");
        {
            AXIONTELA_PROFILE_SCOPE("inner \"quoted\"");
        }
    }
    std::thread t([] { AXIONTELA_PROFILE_SCOPE("worker"); });
    t.join();
    profiling::setEnabled(false);

    CHECK(profiling::eventCount() == 3);
    const std::string json = profiling::exportChromeTrace();
    CHECK(json.starts_with("{\"traceEvents\":["));
    CHECK(json.find("\"name\":\"outer\"") != std::string::npos);
    CHECK(json.find("\"name\":\"inner \\\"quoted\\\"\"") != std::string::npos);
    CHECK(json.find("\"name\":\"worker\"") != std::string::npos);
    CHECK(json.find("\"ph\":\"X\"") != std::string::npos);
    CHECK(json.ends_with("],\"displayTimeUnit\":\"ms\"}"));

    profiling::clear();
    CHECK(profiling::eventCount() == 0);
    CHECK(profiling::droppedEvents() == 0);
}

TEST_CASE("manual record and timestamps are monotonic") {
    profiling::clear();
    const u64 a = profiling::nowNanoseconds();
    const u64 b = profiling::nowNanoseconds();
    CHECK(a >= 1);
    CHECK(b >= a);
    profiling::record("manual", a, b - a);
    CHECK(profiling::eventCount() == 1);
    profiling::record(nullptr, b, 10);
    CHECK(profiling::eventCount() == 2);
    const std::string json = profiling::exportChromeTrace();
    CHECK(json.find("\"name\":\"\"") != std::string::npos);
    profiling::clear();
}
