#pragma once
// Work-Stealing 스레드 풀과 병렬 알고리즘 (Task 모듈).
//
//   JobSystem jobs(4);           // 0 또는 ExecutionMode::Deterministic 이면 제출 즉시 호출 스레드에서 실행
//   JobGroup group;
//   jobs.submit(group, [slot] { slot->result = compute(slot->input); }, TaskPriority::High);
//   group.wait();                // 그룹의 모든 Job 이 끝날 때까지
//
//   parallelFor(&jobs, n, 256, [&](usize b, usize e) { ... });
//   auto sum = parallelReduce(&jobs, n, 256, 0ull, mapFn, std::plus<>{});
//   parallelTransform(&jobs, srcSpan, dstSpan, 256, transformFn);
//
// 계약 (결정론은 호출자가 지킨다)
//   - Job 은 값으로 캡처한 입력과 불변 스냅샷만 읽고, 자기 결과 칸에만 쓴다 (공유 가변 상태 없음).
//   - 결과는 제출한 스레드가 wait() 뒤에 **제출 순서대로** 읽는다.
//   - parallelReduce 는 청크 인덱스 순으로 결합하므로 결합 법칙이 성립하면 워커 수와 무관하게 같은 결과.
//   - Job 안에서 예외를 던지지 않는다 (던지면 std::terminate).

#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <thread>
#include <vector>

#include <axiontela/base/Types.hpp>
#include <axiontela/diagnostics/Assert.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

enum class TaskPriority : u8 {
    High = 0,
    Normal = 1,
    Low = 2,
};

enum class ExecutionMode : u8 {
    Parallel = 0,
    Deterministic = 1, // 워커 수와 무관하게 제출 즉시 호출 스레드에서 결정론적 순서로 실행
};

// 같이 기다릴 Job 묶음. JobSystem 보다 먼저 사라지면 안 되고, 진행 중인 Job 이 있을 때 파괴하면 안 된다(단언).
class JobGroup {
public:
    JobGroup() = default;
    JobGroup(const JobGroup&) = delete;
    JobGroup& operator=(const JobGroup&) = delete;
    JobGroup(JobGroup&&) = delete;
    JobGroup& operator=(JobGroup&&) = delete;
    ~JobGroup();

    // 모든 Job 이 끝날 때까지 막는다
    void wait();
    [[nodiscard]] bool idle() const noexcept { return m_pending.load(std::memory_order_acquire) == 0; }

private:
    friend class JobSystem;
    void add() noexcept { m_pending.fetch_add(1, std::memory_order_relaxed); }
    void done();

    std::atomic<u32> m_pending{0};
    std::mutex m_mutex;
    std::condition_variable m_cv;
};

class JobSystem {
public:
    // workers = 0 또는 mode == Deterministic 이면 스레드를 만들지 않는다. 상한 64.
    explicit JobSystem(u32 workers, ExecutionMode mode = ExecutionMode::Parallel);
    JobSystem(const JobSystem&) = delete;
    JobSystem& operator=(const JobSystem&) = delete;
    JobSystem(JobSystem&&) = delete;
    JobSystem& operator=(JobSystem&&) = delete;
    ~JobSystem(); // 남은 Job 을 모두 실행한 뒤 스레드를 멈춘다 (shutdown 호출)

    [[nodiscard]] u32 workerCount() const noexcept { return static_cast<u32>(m_threads.size()); }
    [[nodiscard]] ExecutionMode executionMode() const noexcept { return m_mode; }
    [[nodiscard]] bool isShuttingDown() const noexcept { return m_stop.load(std::memory_order_acquire); }

    void submit(JobGroup& group, std::function<void()> job, TaskPriority priority = TaskPriority::Normal);
    void submitDetached(std::function<void()> job, TaskPriority priority = TaskPriority::Normal);

    // 우아한 종료: 큐에 남은 모든 작업을 완료한 뒤 워커 스레드를 join 한다 (중복 호출 안전).
    void shutdown();

    static constexpr u32 kMaxWorkers = 64;

private:
    struct Task {
        JobGroup* group = nullptr;
        std::function<void()> fn;
    };
    struct WorkerQueue {
        std::mutex mutex;
        std::deque<Task> deque;
    };

    void enqueueTask(Task task, TaskPriority priority);
    bool tryPopTask(u32 workerIndex, Task& out);
    bool runOneTask(u32 workerIndex);
    void workerLoop(u32 workerIndex);

    friend class JobGroup;

    ExecutionMode m_mode = ExecutionMode::Parallel;
    std::vector<std::unique_ptr<WorkerQueue>> m_workerQueues;
    std::vector<std::thread> m_threads;
    std::array<std::deque<Task>, 3> m_globalQueues; // High(0), Normal(1), Low(2)
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::atomic<bool> m_stop{false};
    std::atomic<usize> m_queuedCount{0};
};

// [0, count) 를 조각으로 나눠 fn(begin, end) 를 Worker 와 호출 스레드가 나눠 실행하고 모두 끝날 때까지 기다린다.
template <class Fn>
void parallelFor(JobSystem* jobs, usize count, usize minPerChunk, Fn&& fn) {
    if (minPerChunk == 0) {
        minPerChunk = 1;
    }
    const u32 workers = jobs != nullptr ? jobs->workerCount() : 0u;
    if (workers == 0 || count / 2 < minPerChunk) {
        fn(usize{0}, count);
        return;
    }
    const usize chunks = std::min<usize>(static_cast<usize>(workers) + 1, count / minPerChunk);
    const usize per = (count - 1) / chunks + 1;
    JobGroup group;
    // 제출 도중이나 호출 스레드 조각에서 예외가 나더라도 이미 제출된 워커가 끝날 때까지 기다려 UAF 를 막는다.
    struct WaitGuard {
        JobGroup& g;
        ~WaitGuard() { g.wait(); }
    } waitGuard{group};
    for (usize c = 1; c < chunks; ++c) { // 조각 0 은 호출 스레드가
        const usize b = c * per;
        if (b >= count) {
            break;
        }
        const usize e = (count - b < per) ? count : (b + per);
        jobs->submit(group, [&fn, b, e] { fn(b, e); });
    }
    fn(usize{0}, std::min(count, per));
}

// [0, count) 범위를 청크별로 mapFn(begin, end) 으로 축약한 뒤, 청크 순서대로 reduceFn 으로 결합한다.
template <class T, class MapFn, class ReduceFn>
[[nodiscard]] T parallelReduce(JobSystem* jobs, usize count, usize minPerChunk, T identity, MapFn&& mapFn,
                               ReduceFn&& reduceFn) {
    if (count == 0) {
        return identity;
    }
    if (minPerChunk == 0) {
        minPerChunk = 1;
    }
    const u32 workers = jobs != nullptr ? jobs->workerCount() : 0u;
    if (workers == 0 || count / 2 < minPerChunk) {
        return reduceFn(std::move(identity), mapFn(usize{0}, count));
    }
    const usize chunks = std::min<usize>(static_cast<usize>(workers) + 1, count / minPerChunk);
    const usize per = (count - 1) / chunks + 1;
    std::vector<T> partials(chunks, identity);
    usize activeChunks = 0;
    {
        JobGroup group;
        struct WaitGuard {
            JobGroup& g;
            ~WaitGuard() { g.wait(); }
        } waitGuard{group};
        for (usize c = 1; c < chunks; ++c) {
            const usize b = c * per;
            if (b >= count) {
                break;
            }
            const usize e = (count - b < per) ? count : (b + per);
            activeChunks = c + 1;
            jobs->submit(group, [&mapFn, &partials, c, b, e] { partials[c] = mapFn(b, e); });
        }
        partials[0] = mapFn(usize{0}, std::min(count, per));
        if (activeChunks == 0) {
            activeChunks = 1;
        }
    }
    T acc = std::move(identity);
    for (usize c = 0; c < activeChunks; ++c) {
        acc = reduceFn(std::move(acc), std::move(partials[c]));
    }
    return acc;
}

// input[i] → output[i] 를 병렬 변환한다. input.size() == output.size() 여야 한다.
template <class In, class Out, class Fn>
void parallelTransform(JobSystem* jobs, std::span<const In> input, std::span<Out> output, usize minPerChunk, Fn&& fn) {
    AXIONTELA_ASSERT(input.size() == output.size(), "parallelTransform input/output size mismatch");
    const usize count = std::min(input.size(), output.size());
    parallelFor(jobs, count, minPerChunk, [&](usize b, usize e) {
        for (usize i = b; i < e; ++i) {
            output[i] = fn(input[i]);
        }
    });
}

} // namespace axiontela
