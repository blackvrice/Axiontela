#pragma once
// 비동기 작업 핸들 · 취소 · 후속 작업(Continuation) · 타임아웃 · 의존성 그래프(DAG) (Task 모듈).
//
//   // 1) TaskHandle + Continuation + Timeout
//   axiontela::JobSystem jobs(4);
//   auto h1 = axiontela::scheduleTask(jobs, [] { return 21; });
//   auto h2 = h1.then(jobs, [](int v) { return v * 2; });
//   if (h2.waitFor(std::chrono::seconds(1))) {
//       auto res = h2.get(); // Result<int> == 42
//   }
//
//   // 2) Cancellation
//   axiontela::CancellationSource cancel;
//   auto h = axiontela::scheduleTask(jobs, [] { ... }, axiontela::TaskPriority::Normal, cancel.token());
//   cancel.requestCancel();
//
//   // 3) TaskGraph (DAG)
//   axiontela::TaskGraph g;
//   auto a = g.addNode([] { ... });
//   auto b = g.addNode([] { ... });
//   g.addDependency(a, b);
//   auto r = g.run(jobs);
//
// 스레드 안전: CancellationSource/Token, TaskHandle 은 멀티스레드 안전. TaskGraph 구성은 단일 스레드, run() 은 내부 병렬.

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include <axiontela/base/Error.hpp>
#include <axiontela/base/Types.hpp>
#include <axiontela/task/JobSystem.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

// --- Cancellation -----------------------------------------------------------

class CancellationToken {
public:
    CancellationToken() noexcept = default;
    explicit CancellationToken(std::shared_ptr<std::atomic<bool>> flag) noexcept : m_flag(std::move(flag)) {}

    [[nodiscard]] bool isCancelled() const noexcept {
        return m_flag != nullptr && m_flag->load(std::memory_order_acquire);
    }
    [[nodiscard]] bool canBeCancelled() const noexcept { return m_flag != nullptr; }

private:
    std::shared_ptr<std::atomic<bool>> m_flag;
};

class CancellationSource {
public:
    CancellationSource() : m_flag(std::make_shared<std::atomic<bool>>(false)) {}

    void requestCancel() noexcept {
        if (m_flag != nullptr) {
            m_flag->store(true, std::memory_order_release);
        }
    }
    [[nodiscard]] bool isCancelled() const noexcept {
        return m_flag != nullptr && m_flag->load(std::memory_order_acquire);
    }
    [[nodiscard]] CancellationToken token() const noexcept { return CancellationToken(m_flag); }

private:
    std::shared_ptr<std::atomic<bool>> m_flag;
};

// --- TaskHandle -------------------------------------------------------------

namespace detail {

template <class T>
struct TaskSharedState {
    std::mutex mutex;
    std::condition_variable cv;
    bool completed = false;
    bool cancelled = false;
    std::optional<Result<T>> result;
    std::vector<std::function<void()>> continuations;

    void finish(Result<T> value, bool wasCancelled = false) {
        std::vector<std::function<void()>> toRun;
        {
            std::lock_guard lock(mutex);
            if (completed) {
                return;
            }
            result.emplace(std::move(value));
            cancelled = wasCancelled;
            completed = true;
            toRun.swap(continuations);
        }
        cv.notify_all();
        for (auto& fn : toRun) {
            fn();
        }
    }

    void addContinuation(std::function<void()> fn) {
        bool alreadyDone = false;
        {
            std::lock_guard lock(mutex);
            if (completed) {
                alreadyDone = true;
            } else {
                continuations.push_back(std::move(fn));
            }
        }
        if (alreadyDone) {
            fn();
        }
    }
};

template <>
struct TaskSharedState<void> {
    std::mutex mutex;
    std::condition_variable cv;
    bool completed = false;
    bool cancelled = false;
    Result<void> result{};
    std::vector<std::function<void()>> continuations;

    void finish(Result<void> value, bool wasCancelled = false) {
        std::vector<std::function<void()>> toRun;
        {
            std::lock_guard lock(mutex);
            if (completed) {
                return;
            }
            result = std::move(value);
            cancelled = wasCancelled;
            completed = true;
            toRun.swap(continuations);
        }
        cv.notify_all();
        for (auto& fn : toRun) {
            fn();
        }
    }

    void addContinuation(std::function<void()> fn) {
        bool alreadyDone = false;
        {
            std::lock_guard lock(mutex);
            if (completed) {
                alreadyDone = true;
            } else {
                continuations.push_back(std::move(fn));
            }
        }
        if (alreadyDone) {
            fn();
        }
    }
};

} // namespace detail

template <class T>
class TaskHandle {
public:
    TaskHandle() noexcept = default;
    explicit TaskHandle(std::shared_ptr<detail::TaskSharedState<T>> state) noexcept : m_state(std::move(state)) {}

    [[nodiscard]] bool valid() const noexcept { return m_state != nullptr; }

    [[nodiscard]] bool isReady() const {
        if (!m_state) {
            return false;
        }
        std::lock_guard lock(m_state->mutex);
        return m_state->completed;
    }

    [[nodiscard]] bool isCancelled() const {
        if (!m_state) {
            return false;
        }
        std::lock_guard lock(m_state->mutex);
        return m_state->cancelled;
    }

    void wait() const {
        if (!m_state) {
            return;
        }
        std::unique_lock lock(m_state->mutex);
        m_state->cv.wait(lock, [this] { return m_state->completed; });
    }

    template <class Rep, class Period>
    [[nodiscard]] bool waitFor(std::chrono::duration<Rep, Period> timeout) const {
        if (!m_state) {
            return false;
        }
        std::unique_lock lock(m_state->mutex);
        return m_state->cv.wait_for(lock, timeout, [this] { return m_state->completed; });
    }

    [[nodiscard]] Result<T> get() const {
        if (!m_state) {
            return makeError(ErrorCode::InvalidArgument, "TaskHandle is empty");
        }
        wait();
        if constexpr (std::is_void_v<T>) {
            return m_state->result;
        } else {
            return *m_state->result;
        }
    }

    // 선행 작업 완료 후 후속 작업(Continuation)을 예약한다. 선행 작업이 실패/취소되면 오류를 전파한다.
    template <class Fn>
    auto then(JobSystem& jobs, Fn&& fn, TaskPriority priority = TaskPriority::Normal,
              CancellationToken cancel = {}) const {
        if constexpr (std::is_void_v<T>) {
            using R = std::invoke_result_t<Fn>;
            auto nextState = std::make_shared<detail::TaskSharedState<R>>();
            if (!m_state) {
                nextState->finish(makeError(ErrorCode::InvalidArgument, "predecessor TaskHandle is empty"));
                return TaskHandle<R>(std::move(nextState));
            }
            auto prevState = m_state;
            auto sharedFn = std::make_shared<std::decay_t<Fn>>(std::forward<Fn>(fn));
            prevState->addContinuation([&jobs, prevState, nextState, sharedFn, priority, cancel]() {
                jobs.submitDetached(
                    [prevState, nextState, sharedFn, cancel]() {
                        if (cancel.isCancelled()) {
                            nextState->finish(makeError(ErrorCode::Cancelled, "task cancelled"), true);
                            return;
                        }
                        if (!prevState->result.has_value()) {
                            nextState->finish(std::unexpected(prevState->result.error()), prevState->cancelled);
                            return;
                        }
                        if constexpr (std::is_void_v<R>) {
                            (*sharedFn)();
                            nextState->finish({});
                        } else {
                            nextState->finish((*sharedFn)());
                        }
                    },
                    priority);
            });
            return TaskHandle<R>(std::move(nextState));
        } else {
            using R = std::invoke_result_t<Fn, const T&>;
            auto nextState = std::make_shared<detail::TaskSharedState<R>>();
            if (!m_state) {
                nextState->finish(makeError(ErrorCode::InvalidArgument, "predecessor TaskHandle is empty"));
                return TaskHandle<R>(std::move(nextState));
            }
            auto prevState = m_state;
            auto sharedFn = std::make_shared<std::decay_t<Fn>>(std::forward<Fn>(fn));
            prevState->addContinuation([&jobs, prevState, nextState, sharedFn, priority, cancel]() {
                jobs.submitDetached(
                    [prevState, nextState, sharedFn, cancel]() {
                        if (cancel.isCancelled()) {
                            nextState->finish(makeError(ErrorCode::Cancelled, "task cancelled"), true);
                            return;
                        }
                        if (!prevState->result->has_value()) {
                            nextState->finish(std::unexpected(prevState->result->error()), prevState->cancelled);
                            return;
                        }
                        if constexpr (std::is_void_v<R>) {
                            (*sharedFn)(**prevState->result);
                            nextState->finish({});
                        } else {
                            nextState->finish((*sharedFn)(**prevState->result));
                        }
                    },
                    priority);
            });
            return TaskHandle<R>(std::move(nextState));
        }
    }

private:
    std::shared_ptr<detail::TaskSharedState<T>> m_state;
};

template <class Fn>
[[nodiscard]] auto scheduleTask(JobSystem& jobs, Fn&& fn, TaskPriority priority = TaskPriority::Normal,
                                CancellationToken cancel = {}) {
    using R = std::invoke_result_t<Fn>;
    auto state = std::make_shared<detail::TaskSharedState<R>>();
    auto sharedFn = std::make_shared<std::decay_t<Fn>>(std::forward<Fn>(fn));
    jobs.submitDetached(
        [state, sharedFn, cancel]() {
            if (cancel.isCancelled()) {
                state->finish(makeError(ErrorCode::Cancelled, "task cancelled"), true);
                return;
            }
            if constexpr (std::is_void_v<R>) {
                (*sharedFn)();
                state->finish({});
            } else {
                state->finish((*sharedFn)());
            }
        },
        priority);
    return TaskHandle<R>(std::move(state));
}

// --- TaskGraph (DAG) --------------------------------------------------------

using TaskNodeId = u32;

class TaskGraph {
public:
    TaskNodeId addNode(std::function<void()> fn, TaskPriority priority = TaskPriority::Normal) {
        const auto id = static_cast<TaskNodeId>(m_nodes.size());
        m_nodes.push_back(Node{std::move(fn), priority, {}, 0});
        return id;
    }

    // before 가 완료된 뒤에 after 가 실행되도록 의존 간선을 추가한다.
    Result<void> addDependency(TaskNodeId before, TaskNodeId after) {
        if (before >= m_nodes.size() || after >= m_nodes.size()) {
            return makeError(ErrorCode::InvalidArgument, "TaskGraph node id out of range");
        }
        if (before == after) {
            return makeError(ErrorCode::InvalidArgument, "TaskGraph self-dependency is not allowed");
        }
        m_nodes[before].dependents.push_back(after);
        ++m_nodes[after].inDegree;
        return {};
    }

    [[nodiscard]] usize nodeCount() const noexcept { return m_nodes.size(); }

    // Kahn 위상 정렬로 순환 의존성을 검사한다.
    [[nodiscard]] Result<void> validate() const {
        const usize n = m_nodes.size();
        std::vector<u32> indeg(n);
        std::vector<TaskNodeId> ready;
        ready.reserve(n);
        for (usize i = 0; i < n; ++i) {
            indeg[i] = m_nodes[i].inDegree;
            if (indeg[i] == 0) {
                ready.push_back(static_cast<TaskNodeId>(i));
            }
        }
        usize visited = 0;
        while (!ready.empty()) {
            const TaskNodeId u = ready.back();
            ready.pop_back();
            ++visited;
            for (const TaskNodeId v : m_nodes[u].dependents) {
                if (--indeg[v] == 0) {
                    ready.push_back(v);
                }
            }
        }
        if (visited != n) {
            return makeError(ErrorCode::ValidationFailed, "TaskGraph contains a dependency cycle");
        }
        return {};
    }

    // 그래프의 모든 노드를 의존 순서에 따라 병렬(또는 Deterministic) 실행한다.
    Result<void> run(JobSystem& jobs, CancellationToken cancel = {}) const {
        if (auto v = validate(); !v) {
            return v;
        }
        const usize n = m_nodes.size();
        if (n == 0) {
            return {};
        }
        if (cancel.isCancelled()) {
            return makeError(ErrorCode::Cancelled, "TaskGraph cancelled before start");
        }

        // 결정론적 모드(또는 워커 0)에서는 위상 순서대로 단일 스레드 실행
        if (jobs.workerCount() == 0) {
            std::vector<u32> indeg(n);
            std::deque<TaskNodeId> ready;
            for (usize i = 0; i < n; ++i) {
                indeg[i] = m_nodes[i].inDegree;
                if (indeg[i] == 0) {
                    ready.push_back(static_cast<TaskNodeId>(i));
                }
            }
            while (!ready.empty()) {
                if (cancel.isCancelled()) {
                    return makeError(ErrorCode::Cancelled, "TaskGraph cancelled");
                }
                const TaskNodeId u = ready.front();
                ready.pop_front();
                if (m_nodes[u].fn) {
                    m_nodes[u].fn();
                }
                for (const TaskNodeId v : m_nodes[u].dependents) {
                    if (--indeg[v] == 0) {
                        ready.push_back(v);
                    }
                }
            }
            return {};
        }

        // 병렬 실행: 각 노드의 남은 선행 작업 수를 atomic 으로 감소시키며 0 이 되는 즉시 스케줄링한다.
        struct RunState {
            const std::vector<Node>* nodes = nullptr;
            std::vector<std::atomic<u32>> remainingDeps;
            std::atomic<usize> remainingNodes{0};
            std::atomic<bool> wasCancelled{false};
            std::mutex doneMutex;
            std::condition_variable doneCv;
            JobSystem* jobs = nullptr;
            CancellationToken cancel;

            explicit RunState(usize count) : remainingDeps(count) {}

            void scheduleNode(TaskNodeId id) {
                jobs->submitDetached(
                    [this, id]() {
                        if (cancel.isCancelled()) {
                            wasCancelled.store(true, std::memory_order_release);
                        } else if ((*nodes)[id].fn) {
                            (*nodes)[id].fn();
                        }
                        for (const TaskNodeId next : (*nodes)[id].dependents) {
                            if (remainingDeps[next].fetch_sub(1, std::memory_order_acq_rel) == 1) {
                                scheduleNode(next);
                            }
                        }
                        // 잠금 안에서 줄인다: 밖에서 줄이면 run() 이 먼저 돌아가 이 RunState 를 파괴할 수 있다
                        std::lock_guard lock(doneMutex);
                        if (remainingNodes.fetch_sub(1, std::memory_order_acq_rel) == 1) {
                            doneCv.notify_all();
                        }
                    },
                    (*nodes)[id].priority);
            }
        };

        RunState state(n);
        state.nodes = &m_nodes;
        state.remainingNodes.store(n, std::memory_order_relaxed);
        state.jobs = &jobs;
        state.cancel = cancel;
        std::vector<TaskNodeId> roots;
        for (usize i = 0; i < n; ++i) {
            state.remainingDeps[i].store(m_nodes[i].inDegree, std::memory_order_relaxed);
            if (m_nodes[i].inDegree == 0) {
                roots.push_back(static_cast<TaskNodeId>(i));
            }
        }
        for (const TaskNodeId r : roots) {
            state.scheduleNode(r);
        }
        {
            std::unique_lock lock(state.doneMutex);
            state.doneCv.wait(lock, [&state] { return state.remainingNodes.load(std::memory_order_acquire) == 0; });
        }
        if (state.wasCancelled.load(std::memory_order_acquire)) {
            return makeError(ErrorCode::Cancelled, "TaskGraph cancelled during execution");
        }
        return {};
    }

private:
    struct Node {
        std::function<void()> fn;
        TaskPriority priority = TaskPriority::Normal;
        std::vector<TaskNodeId> dependents;
        u32 inDegree = 0;
    };

    std::vector<Node> m_nodes;
};

} // namespace axiontela
