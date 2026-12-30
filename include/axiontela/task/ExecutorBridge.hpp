#pragma once
// 외부 실행기(IExecutor) 상호운용 브리지 (Task 모듈, v0.5.0).
// Taskoryta::IExecutor 등 외부 워커 풀과 Axiontela::JobSystem 간 단일 스레드풀 공유를 표준화한다.

#include <functional>

#include <axiontela/base/Types.hpp>
#include <axiontela/task/JobSystem.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

/// 외부 스레드풀/실행기(예: Taskoryta)가 구현할 수 있는 최소 추상 실행기 인터페이스.
class IExecutorHook {
public:
    virtual ~IExecutorHook() = default;
    virtual void enqueue(std::function<void()> task, TaskPriority priority = TaskPriority::Normal) = 0;
    [[nodiscard]] virtual usize workerCount() const noexcept = 0;
};

/// Axiontela::JobSystem을 IExecutorHook으로 노출하는 경량 어댑터.
/// 내부 JobGroup을 통해 소멸 전 제출된 모든 작업의 완료를 보장한다.
class JobSystemExecutorAdapter final : public IExecutorHook {
public:
    explicit JobSystemExecutorAdapter(JobSystem& jobs) noexcept : m_jobs(jobs) {}

    ~JobSystemExecutorAdapter() override { waitIdle(); }

    void enqueue(std::function<void()> task, TaskPriority priority = TaskPriority::Normal) override {
        if (!task) return;
        m_jobs.submit(m_group, std::move(task), priority);
    }

    [[nodiscard]] usize workerCount() const noexcept override {
        return m_jobs.workerCount();
    }

    void waitIdle() { m_group.wait(); }

private:
    JobSystem& m_jobs;
    JobGroup m_group;
};

} // namespace axiontela
