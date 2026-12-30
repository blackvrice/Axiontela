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

} // TEST_SUITE
