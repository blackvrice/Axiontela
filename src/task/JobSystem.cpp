#include <axiontela/task/JobSystem.hpp>

#include <algorithm>
#include <utility>

#include <axiontela/diagnostics/Assert.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {
namespace {

thread_local JobSystem* g_currentSystem = nullptr;
thread_local u32 g_currentWorkerIndex = 0;

constexpr usize priorityIndex(TaskPriority p) noexcept {
    const auto v = static_cast<usize>(p);
    return v < 3 ? v : 1;
}

} // namespace

JobGroup::~JobGroup() {
    AXIONTELA_ASSERT(idle(), "진행 중인 Job 이 있는 JobGroup 을 파괴했다 (wait() 를 먼저)");
}

void JobGroup::wait() {
    // 워커 스레드 내부에서 중첩 wait() 를 호출하면 스레드 풀 기아 데드락을 막기 위해 대기 중인 작업을 직접 도와 실행한다.
    if (g_currentSystem != nullptr) {
        while (!idle()) {
            if (!g_currentSystem->runOneTask(g_currentWorkerIndex)) {
                std::this_thread::yield();
            }
        }
        // 카운트가 0 이어도 마지막 done() 은 아직 잠금을 쥐고 있을 수 있다. 호출자가 곧 그룹을 파괴하므로 풀릴 때까지 기다린다.
        std::lock_guard lock(m_mutex);
        return;
    }
    std::unique_lock lock(m_mutex);
    m_cv.wait(lock, [this] { return m_pending.load(std::memory_order_acquire) == 0; });
}

void JobGroup::done() {
    // 마지막 Job 이 끝났을 때만 깨운다. 잠금 안에서 줄여야 wait() 가 검사와 잠들기 사이에 신호를 놓치지 않는다.
    std::lock_guard lock(m_mutex);
    if (m_pending.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        m_cv.notify_all();
    }
}

JobSystem::JobSystem(u32 workers, ExecutionMode mode) : m_mode(mode) {
    const u32 n = (mode == ExecutionMode::Deterministic) ? 0u : std::min(workers, kMaxWorkers);
    m_workerQueues.reserve(n);
    for (u32 i = 0; i < n; ++i) {
        m_workerQueues.push_back(std::make_unique<WorkerQueue>());
    }
    m_threads.reserve(n);
    try {
        for (u32 i = 0; i < n; ++i) {
            m_threads.emplace_back([this, i] { workerLoop(i); });
        }
    } catch (...) {
        shutdown();
        throw;
    }
}

JobSystem::~JobSystem() {
    shutdown();
}

void JobSystem::shutdown() {
    if (m_stop.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    {
        std::lock_guard lock(m_mutex);
    }
    m_cv.notify_all();
    for (std::thread& t : m_threads) {
        if (t.joinable()) {
            t.join();
        }
    }
    m_threads.clear();
}

void JobSystem::enqueueTask(Task task, TaskPriority priority) {
    // 워커 내부에서 Normal 우선순위 작업을 제출하면 자신의 로컬 큐에 넣어 캐시 지역성과 Work Stealing 효율을 높인다.
    if (priority == TaskPriority::Normal && g_currentSystem == this && g_currentWorkerIndex < m_workerQueues.size()) {
        auto& q = *m_workerQueues[g_currentWorkerIndex];
        {
            std::lock_guard lock(q.mutex);
            q.deque.push_back(std::move(task));
        }
        {
            // lost wakeup 을 막기 위해 m_mutex 보호 하에 카운트를 올리고 깨운다.
            std::lock_guard lock(m_mutex);
            m_queuedCount.fetch_add(1, std::memory_order_release);
        }
        m_cv.notify_one();
        return;
    }

    {
        std::lock_guard lock(m_mutex);
        m_globalQueues[priorityIndex(priority)].push_back(std::move(task));
        m_queuedCount.fetch_add(1, std::memory_order_release);
    }
    m_cv.notify_one();
}

void JobSystem::submit(JobGroup& group, std::function<void()> job, TaskPriority priority) {
    if (!job) {
        return;
    }
    if (m_threads.empty() || m_stop.load(std::memory_order_acquire)) {
        job(); // Worker 0 개 또는 종료 중: 그 자리에서 실행
        return;
    }
    // group.add() 는 워커가 먼저 실행해 done() 을 부르지 않도록 큐 삽입 전에 증가하되,
    // 예외(bad_alloc) 시 롤백한다.
    group.add();
    try {
        enqueueTask(Task{&group, std::move(job)}, priority);
    } catch (...) {
        group.done();
        throw;
    }
}

void JobSystem::submitDetached(std::function<void()> job, TaskPriority priority) {
    if (!job) {
        return;
    }
    if (m_threads.empty() || m_stop.load(std::memory_order_acquire)) {
        job();
        return;
    }
    enqueueTask(Task{nullptr, std::move(job)}, priority);
}

bool JobSystem::tryPopTask(u32 workerIndex, Task& out) {
    // 1) 글로벌 High 우선순위 확인
    {
        std::lock_guard lock(m_mutex);
        auto& high = m_globalQueues[0];
        if (!high.empty()) {
            out = std::move(high.front());
            high.pop_front();
            return true;
        }
    }
    // 2) 자신의 로컬 큐 (LIFO — 최근 생성한 작업이 캐시에 따뜻하다)
    {
        auto& local = *m_workerQueues[workerIndex];
        std::lock_guard lock(local.mutex);
        if (!local.deque.empty()) {
            out = std::move(local.deque.back());
            local.deque.pop_back();
            return true;
        }
    }
    // 3) 글로벌 Normal 우선순위 확인
    {
        std::lock_guard lock(m_mutex);
        auto& normal = m_globalQueues[1];
        if (!normal.empty()) {
            out = std::move(normal.front());
            normal.pop_front();
            return true;
        }
    }
    // 4) Work Stealing: 다른 워커의 로컬 큐 front 에서 훔치기 (FIFO)
    const usize totalWorkers = m_workerQueues.size();
    for (usize offset = 1; offset < totalWorkers; ++offset) {
        const usize victim = (static_cast<usize>(workerIndex) + offset) % totalWorkers;
        auto& vq = *m_workerQueues[victim];
        std::unique_lock lock(vq.mutex, std::try_to_lock);
        if (lock.owns_lock() && !vq.deque.empty()) {
            out = std::move(vq.deque.front());
            vq.deque.pop_front();
            return true;
        }
    }
    // 5) 글로벌 Low 우선순위 확인
    {
        std::lock_guard lock(m_mutex);
        auto& low = m_globalQueues[2];
        if (!low.empty()) {
            out = std::move(low.front());
            low.pop_front();
            return true;
        }
    }
    return false;
}

bool JobSystem::runOneTask(u32 workerIndex) {
    Task task{nullptr, {}};
    if (!tryPopTask(workerIndex, task)) {
        return false;
    }
    m_queuedCount.fetch_sub(1, std::memory_order_acq_rel);
    struct GroupDoneGuard {
        JobGroup* group;
        ~GroupDoneGuard() {
            if (group != nullptr) {
                group->done();
            }
        }
    } guard{task.group};
    if (task.fn) {
        task.fn();
    }
    return true;
}

void JobSystem::workerLoop(u32 workerIndex) {
    g_currentSystem = this;
    g_currentWorkerIndex = workerIndex;

    for (;;) {
        if (runOneTask(workerIndex)) {
            continue;
        }

        std::unique_lock lock(m_mutex);
        m_cv.wait(lock, [this] {
            return m_stop.load(std::memory_order_acquire) || m_queuedCount.load(std::memory_order_acquire) > 0;
        });
        if (m_stop.load(std::memory_order_acquire) && m_queuedCount.load(std::memory_order_acquire) == 0) {
            break;
        }
    }

    g_currentSystem = nullptr;
    g_currentWorkerIndex = 0;
}

} // namespace axiontela
