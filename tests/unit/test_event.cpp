#include <doctest/doctest.h>

#include <string>
#include <thread>
#include <vector>

#include <axiontela/event/EventQueue.hpp>
#include <axiontela/event/Signal.hpp>

using namespace axiontela;

TEST_CASE("Signal calls slots in connection order") {
    Signal<int> s;
    std::vector<int> calls;
    ScopedConnection a = s.connect([&](int v) { calls.push_back(v * 10); });
    ScopedConnection b = s.connect([&](int v) { calls.push_back(v * 100); });
    s.emit(2);
    CHECK(calls == std::vector<int>{20, 200});
    CHECK(s.slotCount() == 2);
}

TEST_CASE("ScopedConnection disconnects on destruction") {
    Signal<> s;
    int hits = 0;
    {
        ScopedConnection c = s.connect([&] { ++hits; });
        s.emit();
        CHECK(c.connected());
    }
    s.emit();
    CHECK(hits == 1);
    CHECK(s.slotCount() == 0);
}

TEST_CASE("release keeps the connection alive") {
    Signal<> s;
    int hits = 0;
    Connection raw;
    {
        ScopedConnection c = s.connect([&] { ++hits; });
        raw = c.release();
    }
    s.emit();
    CHECK(hits == 1);
    raw.disconnect();
    s.emit();
    CHECK(hits == 1);
    CHECK_FALSE(raw.connected());
}

TEST_CASE("disconnect during emit skips later slot, connect during emit is deferred") {
    Signal<> s;
    std::vector<std::string> log;
    Connection second;
    ScopedConnection extra;
    ScopedConnection first = s.connect([&] {
        log.emplace_back("first");
        second.disconnect();
        extra = s.connect([&] { log.emplace_back("extra"); });
    });
    second = s.connect([&] { log.emplace_back("second"); });
    s.emit();
    CHECK(log == std::vector<std::string>{"first"});
    log.clear();
    extra.disconnect(); // 두 번째 emit 에서 다시 연결되지 않도록 첫 슬롯을 끊는다
    first.disconnect();
    CHECK(s.slotCount() == 0);
}

TEST_CASE("connections outlive their signal safely") {
    ScopedConnection c;
    {
        Signal<int> s;
        c = s.connect([](int) {});
        CHECK(c.connected());
    }
    CHECK_FALSE(c.connected());
    c.disconnect(); // 아무 일도 하지 않는다
}

TEST_CASE("disconnectAll") {
    Signal<> s;
    int hits = 0;
    Connection a = s.connect([&] { ++hits; });
    Connection b = s.connect([&] { ++hits; });
    s.disconnectAll();
    s.emit();
    CHECK(hits == 0);
    CHECK(s.slotCount() == 0);
}

namespace {
struct Resized {
    int width;
    int height;
};
struct Closed {};
} // namespace

TEST_CASE("EventQueue publishes by type") {
    EventQueue q;
    int area = 0;
    int closed = 0;
    auto c1 = q.subscribe<Resized>([&](const Resized& e) { area = e.width * e.height; });
    auto c2 = q.subscribe<Closed>([&](const Closed&) { ++closed; });
    q.publish(Resized{4, 5});
    CHECK(area == 20);
    CHECK(closed == 0);
    q.publish(Closed{});
    CHECK(closed == 1);
}

TEST_CASE("EventQueue defers queued events until dispatch") {
    EventQueue q;
    std::vector<int> widths;
    auto c = q.subscribe<Resized>([&](const Resized& e) { widths.push_back(e.width); });
    q.enqueue(Resized{1, 1});
    q.enqueue(Resized{2, 1});
    CHECK(widths.empty());
    CHECK(q.pendingCount() == 2);
    CHECK(q.dispatchQueued() == 2);
    CHECK(widths == std::vector<int>{1, 2});
    CHECK(q.dispatchQueued() == 0);
}

TEST_CASE("EventQueue enqueue from other threads") {
    EventQueue q;
    int total = 0;
    auto c = q.subscribe<Resized>([&](const Resized& e) { total += e.width; });
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&q] {
            for (int i = 0; i < 250; ++i) {
                q.enqueue(Resized{1, 0});
            }
        });
    }
    for (auto& t : threads) {
        t.join();
    }
    CHECK(q.dispatchQueued() == 1000);
    CHECK(total == 1000);
}

TEST_CASE("Signal survives destruction during emit, moved-from calls, and empty slots") {
    auto sig = std::make_unique<Signal<int>>();
    int seen = 0;
    ScopedConnection c = sig->connect([&](int v) {
        seen = v;
        sig.reset(); // emit 도중 Signal 파괴
    });
    sig->emit(42);
    CHECK(seen == 42);

    Signal<int> a;
    CHECK_FALSE(a.connect(nullptr).connected());
    CHECK(a.slotCount() == 0);

    Signal<int> b = std::move(a);
    a.emit(1); // NOLINT(bugprone-use-after-move): moved-from 방어 확인
    a.disconnectAll();
    CHECK(a.slotCount() == 0);
    CHECK(b.slotCount() == 0);
}

TEST_CASE("EventQueue normalizes cv-qualified event types") {
    EventQueue q;
    int got = 0;
    auto c = q.subscribe<int>([&](const int& v) { got += v; });
    q.publish<const int>(7);
    q.enqueue<const int>(3);
    CHECK(q.dispatchQueued() == 1);
    CHECK(got == 10);
}
