#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

#include <axiontela/threading/ConcurrentQueue.hpp>
#include <axiontela/threading/SpinLock.hpp>
#include <axiontela/threading/Thread.hpp>

#if !defined(_WIN32)
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>
#endif

using namespace axiontela;
using namespace axiontela::threading;
using namespace std::chrono_literals;

TEST_SUITE("threading_v3") {

    TEST_CASE("thread id, affinity, and priority") {
        const u64 mainId = currentThreadId();
        CHECK(mainId != 0);
        u64 workerId = 0;
        std::thread t([&] { workerId = currentThreadId(); });
        t.join();
        CHECK(workerId != 0);
        CHECK(workerId != mainId);

        CHECK(setCurrentThreadAffinity(0).error().code == ErrorCode::InvalidArgument);
        const auto aff = setCurrentThreadAffinity(1ull);
#if defined(__APPLE__)
        CHECK(aff.error().code == ErrorCode::Unsupported);
#else
        CHECK(aff.has_value());
#endif
        CHECK(setCurrentThreadPriority(ThreadPriority::Normal).has_value());
    }

#if !defined(_WIN32)
    TEST_CASE("lowering one thread's priority leaves the rest of the process alone") {
        const auto schedPriority = [] {
            int policy = 0;
            sched_param param{};
            CHECK(pthread_getschedparam(pthread_self(), &policy, &param) == 0);
            return param.sched_priority;
        };
        // Linux: nice value of the calling thread. macOS: nice value of the whole process.
        const int niceBefore = getpriority(PRIO_PROCESS, 0);
        const int schedBefore = schedPriority();

        bool ok = false;
        int workerNice = 0;
        int workerSched = 0;
        AtomicEvent lowered;
        AtomicEvent finish;
        std::thread worker([&] {
            ok = setCurrentThreadPriority(ThreadPriority::Lowest).has_value();
            workerNice = getpriority(PRIO_PROCESS, 0);
            workerSched = schedPriority();
            lowered.signal();
            finish.wait();
        });
        lowered.wait(); // compare while the worker is still alive
        CHECK(getpriority(PRIO_PROCESS, 0) == niceBefore);
        CHECK(schedPriority() == schedBefore);
        finish.signal();
        worker.join();

        CHECK(ok);
#if defined(__linux__)
        CHECK(workerNice == 10);
#else
        CHECK(workerNice == niceBefore);
        CHECK(workerSched < schedBefore);
#endif
    }
#endif

    TEST_CASE("SpinLock contention and AtomicEvent wait/signal") {
        SpinLock lock;
        int counter = 0;
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&] {
                for (int i = 0; i < 5000; ++i) {
                    std::lock_guard g(lock);
                    ++counter;
                }
            });
        }
        for (auto& th : threads) {
            th.join();
        }
        CHECK(counter == 20000);

        AtomicEvent ev;
        CHECK_FALSE(ev.isSignaled());
        std::atomic<bool> woken{false};
        std::thread waiter([&] {
            ev.wait();
            woken.store(true, std::memory_order_release);
        });
        std::this_thread::sleep_for(5ms);
        CHECK_FALSE(woken.load(std::memory_order_acquire));
        ev.signal();
        waiter.join();
        CHECK(woken.load(std::memory_order_acquire));
        ev.reset();
        CHECK_FALSE(ev.isSignaled());
    }

    TEST_CASE("MpscQueue: multi-producer single-consumer preserves all items") {
        MpscQueue<u64> q;
        constexpr int kProducers = 4;
        constexpr int kPerProducer = 5000;
        std::vector<std::thread> producers;
        for (int p = 0; p < kProducers; ++p) {
            producers.emplace_back([&, p] {
                for (int i = 0; i < kPerProducer; ++i) {
                    q.push(static_cast<u64>(p * kPerProducer + i));
                }
            });
        }

        u64 count = 0;
        u64 sum = 0;
        const u64 expectedCount = static_cast<u64>(kProducers) * kPerProducer;
        while (count < expectedCount) {
            if (auto v = q.tryPop()) {
                sum += *v;
                ++count;
            } else {
                std::this_thread::yield();
            }
        }
        for (auto& th : producers) {
            th.join();
        }
        CHECK(q.emptyApprox());
        CHECK(sum == expectedCount * (expectedCount - 1) / 2);
    }

    TEST_CASE("MpmcQueue: multi-producer multi-consumer preserves all items") {
        MpmcQueue<u64> q(256);
        constexpr int kProducers = 4;
        constexpr int kConsumers = 4;
        constexpr int kPerProducer = 4000;
        const u64 total = static_cast<u64>(kProducers) * kPerProducer;

        std::atomic<u64> consumedCount{0};
        std::atomic<u64> consumedSum{0};

        std::vector<std::thread> producers;
        for (int p = 0; p < kProducers; ++p) {
            producers.emplace_back([&, p] {
                for (int i = 0; i < kPerProducer; ++i) {
                    const u64 val = static_cast<u64>(p * kPerProducer + i);
                    while (!q.tryPush(val)) {
                        std::this_thread::yield();
                    }
                }
            });
        }

        std::vector<std::thread> consumers;
        for (int c = 0; c < kConsumers; ++c) {
            consumers.emplace_back([&] {
                while (consumedCount.load(std::memory_order_acquire) < total) {
                    if (auto v = q.tryPop()) {
                        consumedSum.fetch_add(*v, std::memory_order_relaxed);
                        consumedCount.fetch_add(1, std::memory_order_release);
                    } else {
                        std::this_thread::yield();
                    }
                }
            });
        }

        for (auto& th : producers) {
            th.join();
        }
        for (auto& th : consumers) {
            th.join();
        }
        CHECK(consumedCount.load() == total);
        CHECK(consumedSum.load() == total * (total - 1) / 2);
        CHECK(q.emptyApprox());
    }

    TEST_CASE("BoundedQueue: blocking, timeout, and graceful close") {
        BoundedQueue<int> q(2);
        CHECK(q.tryPush(1));
        CHECK(q.tryPush(2));
        CHECK_FALSE(q.tryPush(3));
        CHECK_FALSE(q.tryPushFor(3, 5ms));

        CHECK(q.pop() == 1);
        CHECK(q.tryPushFor(3, 50ms));
        q.close();
        CHECK(q.closed());
        CHECK_FALSE(q.push(4));
        CHECK(q.pop() == 2);
        CHECK(q.pop() == 3);
        CHECK_FALSE(q.pop().has_value());
        CHECK_FALSE(q.tryPopFor(5ms).has_value());
    }

} // TEST_SUITE
