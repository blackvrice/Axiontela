#include <doctest/doctest.h>

#include <mutex>
#include <string>
#include <thread>

#include <axiontela/threading/SpinLock.hpp>
#include <axiontela/threading/SpscQueue.hpp>
#include <axiontela/threading/Thread.hpp>

using namespace axiontela;
using namespace axiontela::threading;

TEST_CASE("hardwareThreads is at least one") {
    CHECK(hardwareThreads() >= 1);
    cpuRelax();
}

TEST_CASE("thread name round-trips") {
    std::thread t([] {
        auto set = setCurrentThreadName("axt-worker");
        REQUIRE(set.has_value());
        auto name = currentThreadName();
        REQUIRE(name.has_value());
        CHECK(*name == "axt-worker");
    });
    t.join();
}

TEST_CASE("long thread names are truncated, not rejected") {
    std::thread t([] {
        const std::string longName(100, 'x');
        auto set = setCurrentThreadName(longName);
        REQUIRE(set.has_value());
        auto name = currentThreadName();
        REQUIRE(name.has_value());
        CHECK_FALSE(name->empty());
        CHECK(longName.starts_with(*name));
    });
    t.join();
}

TEST_CASE("SpinLock provides mutual exclusion") {
    SpinLock lock;
    CHECK(lock.try_lock());
    CHECK_FALSE(lock.try_lock());
    lock.unlock();

    long counter = 0;
    auto work = [&] {
        for (int i = 0; i < 20000; ++i) {
            std::lock_guard guard(lock);
            ++counter;
        }
    };
    std::thread a(work);
    std::thread b(work);
    a.join();
    b.join();
    CHECK(counter == 40000);
}

TEST_CASE("SpscQueue capacity and order") {
    SpscQueue<int, 4> q;
    CHECK(SpscQueue<int, 4>::capacity() == 3);
    CHECK(q.tryPush(1));
    CHECK(q.tryPush(2));
    CHECK(q.tryPush(3));
    CHECK_FALSE(q.tryPush(4));
    CHECK(q.sizeApprox() == 3);
    CHECK(q.tryPop() == 1);
    CHECK(q.tryPush(4));
    CHECK(q.tryPop() == 2);
    CHECK(q.tryPop() == 3);
    CHECK(q.tryPop() == 4);
    CHECK_FALSE(q.tryPop().has_value());
}

TEST_CASE("SpscQueue transfers across threads in order") {
    SpscQueue<int, 64> q;
    constexpr int kCount = 100000;
    std::thread producer([&] {
        for (int i = 0; i < kCount; ++i) {
            while (!q.tryPush(i)) {
                cpuRelax();
            }
        }
    });
    int expected = 0;
    bool ordered = true;
    while (expected < kCount) {
        if (auto v = q.tryPop()) {
            ordered = ordered && *v == expected;
            ++expected;
        } else {
            cpuRelax();
        }
    }
    producer.join();
    CHECK(ordered);
}
