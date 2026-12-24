#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include <axiontela/task/JobSystem.hpp>
#include <axiontela/task/TaskScheduler.hpp>

using namespace axiontela;
using namespace std::chrono_literals;

TEST_SUITE("task_v3") {

    TEST_CASE("JobSystem: work stealing nested submit, deterministic mode, graceful shutdown") {
        {
            JobSystem det(4, ExecutionMode::Deterministic);
            CHECK(det.workerCount() == 0);
            CHECK(det.executionMode() == ExecutionMode::Deterministic);
            std::vector<int> order;
            JobGroup g;
            for (int i = 0; i < 10; ++i) {
                det.submit(g, [&order, i] { order.push_back(i); });
            }
            g.wait();
            CHECK(order == std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
        }

        // 워커 내부 중첩 제출로 로컬 큐 + Work Stealing 경로 실행
        JobSystem jobs(4);
        std::atomic<int> done{0};
        JobGroup outer;
        for (int i = 0; i < 16; ++i) {
            jobs.submit(outer, [&] {
                JobGroup inner;
                for (int k = 0; k < 16; ++k) {
                    jobs.submit(inner, [&] { done.fetch_add(1, std::memory_order_relaxed); });
                }
                inner.wait();
            });
        }
        outer.wait();
        CHECK(done.load() == 256);

        jobs.shutdown();
        CHECK(jobs.isShuttingDown());
        jobs.shutdown(); // 중복 호출 안전
    }

    // The waiter destroys the group / graph state right after waiting. Repeated so that ASan and TSan catch
    // a worker that still touches it.
    TEST_CASE("state is not touched after a nested wait or a graph run returns") {
        JobSystem jobs(4);
        std::atomic<int> done{0};
        JobGroup outer;
        for (int i = 0; i < 2000; ++i) {
            jobs.submit(outer, [&] {
                JobGroup inner;
                for (int k = 0; k < 3; ++k) {
                    jobs.submit(inner, [&] { done.fetch_add(1, std::memory_order_relaxed); });
                }
                inner.wait();
            });
        }
        outer.wait();
        CHECK(done.load() == 6000);

        done = 0;
        TaskGraph graph;
        for (int k = 0; k < 3; ++k) {
            (void)graph.addNode([&] { done.fetch_add(1, std::memory_order_relaxed); });
        }
        int succeeded = 0;
        for (int i = 0; i < 1000; ++i) {
            succeeded += graph.run(jobs).has_value() ? 1 : 0;
        }
        CHECK(succeeded == 1000);
        CHECK(done.load() == 3000);
    }

    TEST_CASE("parallelReduce and parallelTransform produce deterministic results") {
        constexpr usize kN = 10000;
        std::vector<u64> input(kN);
        for (usize i = 0; i < kN; ++i) {
            input[i] = i + 1;
        }

        for (u32 w : {0u, 1u, 4u}) {
            JobSystem jobs(w);
            const u64 sum = parallelReduce(
                &jobs, kN, 128, u64{0},
                [&](usize b, usize e) {
                    u64 s = 0;
                    for (usize i = b; i < e; ++i) {
                        s += input[i];
                    }
                    return s;
                },
                std::plus<u64>{});
            CHECK(sum == kN * (kN + 1) / 2);

            std::vector<u64> out(kN, 0);
            parallelTransform<u64, u64>(&jobs, input, out, 128, [](u64 v) { return v * 3; });
            CHECK(out[0] == 3);
            CHECK(out[kN - 1] == kN * 3);
        }
    }

    TEST_CASE("TaskHandle: async result, continuation chain, cancellation, timeout") {
        JobSystem jobs(4);
        auto h1 = scheduleTask(jobs, [] { return 21; }, TaskPriority::High);
        auto h2 = h1.then(jobs, [](int v) { return v * 2; });
        auto h3 = h2.then(jobs, [](int v) { return v + 8; });
        CHECK(h3.waitFor(2s));
        auto res = h3.get();
        REQUIRE(res.has_value());
        CHECK(*res == 50);

        // 취소 전파
        CancellationSource cancel;
        cancel.requestCancel();
        auto hc = scheduleTask(jobs, [] { return 123; }, TaskPriority::Normal, cancel.token());
        auto hcRes = hc.get();
        REQUIRE_FALSE(hcRes.has_value());
        CHECK(hcRes.error().code == ErrorCode::Cancelled);
        CHECK(hc.isCancelled());

        // 타임아웃 확인
        auto slow = scheduleTask(jobs, [] { std::this_thread::sleep_for(40ms); });
        CHECK_FALSE(slow.waitFor(5ms));
        CHECK(slow.waitFor(2s));
        CHECK(slow.get().has_value());
    }

    TEST_CASE("TaskGraph: DAG dependency order and cycle detection") {
        TaskGraph graph;
        std::mutex m;
        std::vector<int> trace;
        auto push = [&](int id) {
            std::lock_guard g(m);
            trace.push_back(id);
        };

        const auto a = graph.addNode([&] { push(1); });
        const auto b = graph.addNode([&] { push(2); });
        const auto c = graph.addNode([&] { push(3); });
        const auto d = graph.addNode([&] { push(4); });
        REQUIRE(graph.addDependency(a, b).has_value());
        REQUIRE(graph.addDependency(a, c).has_value());
        REQUIRE(graph.addDependency(b, d).has_value());
        REQUIRE(graph.addDependency(c, d).has_value());
        CHECK(graph.validate().has_value());

        for (u32 w : {0u, 4u}) {
            trace.clear();
            JobSystem jobs(w);
            REQUIRE(graph.run(jobs).has_value());
            REQUIRE(trace.size() == 4);
            CHECK(trace.front() == 1);
            CHECK(trace.back() == 4);
        }

        // 순환 의존성 검출
        TaskGraph cyclic;
        const auto n0 = cyclic.addNode([] {});
        const auto n1 = cyclic.addNode([] {});
        CHECK(cyclic.addDependency(n0, n0).error().code == ErrorCode::InvalidArgument);
        REQUIRE(cyclic.addDependency(n0, n1).has_value());
        REQUIRE(cyclic.addDependency(n1, n0).has_value());
        CHECK(cyclic.validate().error().code == ErrorCode::ValidationFailed);
        JobSystem jobs(2);
        CHECK(cyclic.run(jobs).error().code == ErrorCode::ValidationFailed);
    }

} // TEST_SUITE
