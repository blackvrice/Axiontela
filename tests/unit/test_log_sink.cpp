// Axiontela v0.5.0 단위 테스트: RingBufferLogSink
#include <doctest/doctest.h>

#include <axiontela/diagnostics/LogSink.hpp>

TEST_SUITE("diagnostics") {

    TEST_CASE("RingBufferLogSink: bounded retention and level filtering") {
        axiontela::log::RingBufferLogSink sink(3);
        sink.append(axiontela::log::Level::Debug, "core", "d1");
        sink.append(axiontela::log::Level::Info, "core", "i1");
        sink.append(axiontela::log::Level::Warn, "net", "w1");
        sink.append(axiontela::log::Level::Error, "io", "e1"); // d1 밀려남

        CHECK(sink.size() == 3);
        CHECK(sink.totalCount() == 4);

        auto all = sink.snapshot();
        REQUIRE(all.size() == 3);
        CHECK(all[0].message == "i1");
        CHECK(all[2].message == "e1");

        auto errs = sink.snapshot(axiontela::log::Level::Warn);
        REQUIRE(errs.size() == 2);
        CHECK(errs[0].category == "net");
        CHECK(errs[1].category == "io");
    }

} // TEST_SUITE
