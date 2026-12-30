// Axiontela v0.5.0 단위 테스트: RingBufferLogSink
#include <doctest/doctest.h>

#include <thread>
#include <vector>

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

    TEST_CASE("RingBufferLogSink v1.0.2 regression: capacity 0/1 and concurrent producers + snapshot") {
        // capacity = 0 -> 최소 1로 클램핑
        axiontela::log::RingBufferLogSink s0(0);
        s0.append(axiontela::log::Level::Info, "c", "m1");
        s0.append(axiontela::log::Level::Info, "c", "m2");
        CHECK(s0.size() == 1u);
        CHECK(s0.totalCount() == 2u);
        auto snap0 = s0.snapshot();
        REQUIRE(snap0.size() == 1u);
        CHECK(snap0[0].message == "m2");

        // 다중 생산자 + 동시 snapshot 순서 보장
        axiontela::log::RingBufferLogSink concurrent(64);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&concurrent, t] {
                for (int i = 0; i < 100; ++i) {
                    concurrent.append(axiontela::log::Level::Info, "mt", "msg-" + std::to_string(t) + "-" + std::to_string(i));
                    if ((i % 20) == 0) {
                        auto snap = concurrent.snapshot();
                        for (axiontela::usize k = 1; k < snap.size(); ++k) {
                            CHECK(snap[k].sequence > snap[k - 1].sequence);
                        }
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
        CHECK(concurrent.totalCount() == 400u);
        CHECK(concurrent.size() == 64u);
    }

} // TEST_SUITE
