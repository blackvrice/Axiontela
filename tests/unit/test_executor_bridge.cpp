// Axiontela v0.5.0 단위 테스트: JobSystemExecutorAdapter (IExecutorHook 브리지)
#include <doctest/doctest.h>

#include <atomic>

#include <axiontela/task/ExecutorBridge.hpp>

TEST_SUITE("task") {

    TEST_CASE("JobSystemExecutorAdapter: enqueues tasks and waits cleanly") {
        axiontela::JobSystem jobs(2);
        axiontela::JobSystemExecutorAdapter adapter(jobs);
        CHECK(adapter.workerCount() == 2);

        std::atomic<int> sum{0};
        for (int i = 1; i <= 20; ++i) {
            adapter.enqueue([&sum, i] { sum.fetch_add(i, std::memory_order_relaxed); });
        }
        adapter.waitIdle();
        CHECK(sum.load() == 210);
    }

    TEST_CASE("JobSystemExecutorAdapter v1.0.2 regression: empty task, nested waitIdle, post-shutdown enqueue") {
        axiontela::JobSystem jobs(2);
        axiontela::JobSystemExecutorAdapter adapter(jobs);

        // 빈 작업 제출 안전 무시 (JobSystem 직접 + Adapter)
        axiontela::JobGroup g;
        jobs.submit(g, {});
        jobs.submitDetached({});
        g.wait();
        adapter.enqueue({});

        // 워커 내부 중첩 waitIdle (work-helping으로 데드락 없음)
        std::atomic<int> nestedDone{0};
        adapter.enqueue([&] {
            axiontela::JobSystemExecutorAdapter inner(jobs);
            for (int i = 0; i < 4; ++i) {
                inner.enqueue([&nestedDone] { nestedDone.fetch_add(1, std::memory_order_relaxed); });
            }
            inner.waitIdle();
        });
        adapter.waitIdle();
        CHECK(nestedDone.load() == 4);

        // shutdown 이후 enqueue -> 호출 스레드에서 인라인 실행, 데드락 없음
        jobs.shutdown();
        std::atomic<int> afterStop{0};
        adapter.enqueue([&afterStop] { afterStop.fetch_add(1, std::memory_order_relaxed); });
        adapter.waitIdle();
        CHECK(afterStop.load() == 1);
    }

} // TEST_SUITE
