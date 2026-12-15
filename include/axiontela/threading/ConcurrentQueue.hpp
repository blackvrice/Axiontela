#pragma once
// 동시성 큐 모음 (Threading 모듈): MpscQueue · MpmcQueue · BoundedQueue.
//
//   // 1) MpscQueue<T>: 잠금 없는 다중 생산자 · 단일 소비자 무제한 큐
//   axiontela::threading::MpscQueue<Msg> inbox;
//   inbox.push(msg);                          // 여러 스레드에서 호출
//   while (auto m = inbox.tryPop()) { ... }   // 소비자 스레드 1개에서만 호출
//
//   // 2) MpmcQueue<T>: 잠금 없는 유계 다중 생산자 · 다중 소비자 큐 (Vyukov 시퀀스 링)
//   axiontela::threading::MpmcQueue<Job> ring(1024); // 2 의 거듭제곱 용량
//   ring.tryPush(job);
//   auto item = ring.tryPop();
//
//   // 3) BoundedQueue<T>: 블로킹 · 타임아웃 · close 지원 유계 큐 (Busy Waiting 없음)
//   axiontela::threading::BoundedQueue<Task> bq(64);
//   bq.push(task);
//   auto t = bq.pop(); // 닫히고 비면 std::nullopt
//
// 스레드 안전: 각 큐의 계약에 명시된 다중 스레드 접근이 안전하다.

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

#include <axiontela/base/Types.hpp>
#include <axiontela/threading/SpscQueue.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::threading {

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4324) // 캐시 라인 정렬로 생기는 패딩은 의도한 것
#endif

// 잠금 없는 다중 생산자 · 단일 소비자(MPSC) 무제한 연결 리스트 큐 (Vyukov 패턴).
template <class T>
class MpscQueue {
public:
    MpscQueue() {
        Node* stub = new Node{};
        m_head.store(stub, std::memory_order_relaxed);
        m_tail = stub;
    }

    MpscQueue(const MpscQueue&) = delete;
    MpscQueue& operator=(const MpscQueue&) = delete;

    ~MpscQueue() {
        while (tryPop().has_value()) {
        }
        delete m_tail;
    }

    template <class... Args>
    void emplace(Args&&... args) {
        Node* node = new Node{};
        node->value.emplace(std::forward<Args>(args)...);
        Node* prev = m_head.exchange(node, std::memory_order_acq_rel);
        prev->next.store(node, std::memory_order_release);
    }

    void push(const T& v) { emplace(v); }
    void push(T&& v) { emplace(std::move(v)); }

    // 소비자 스레드 1개에서만 호출해야 한다.
    [[nodiscard]] std::optional<T> tryPop() {
        Node* tail = m_tail;
        Node* next = tail->next.load(std::memory_order_acquire);
        if (next == nullptr) {
            return std::nullopt;
        }
        std::optional<T> out = std::move(next->value);
        next->value.reset();
        m_tail = next;
        delete tail;
        return out;
    }

    [[nodiscard]] bool emptyApprox() const noexcept { return m_tail->next.load(std::memory_order_acquire) == nullptr; }

private:
    struct Node {
        std::atomic<Node*> next{nullptr};
        std::optional<T> value;
    };

    alignas(kCacheLineSize) std::atomic<Node*> m_head{nullptr};
    alignas(kCacheLineSize) Node* m_tail = nullptr;
};

// 잠금 없는 유계 다중 생산자 · 다중 소비자(MPMC) 링 큐 (Vyukov 시퀀스 슬롯 패턴).
// capacity 는 2 이상의 2 의 거듭제곱이어야 한다 (아니면 다음 2 의 거듭제곱으로 올림).
template <class T>
class MpmcQueue {
public:
    explicit MpmcQueue(usize requestedCapacity) : m_capacity(roundUpPow2(requestedCapacity)), m_mask(m_capacity - 1),
                                                  m_cells(m_capacity) {
        for (usize i = 0; i < m_capacity; ++i) {
            m_cells[i].sequence.store(i, std::memory_order_relaxed);
        }
    }

    MpmcQueue(const MpmcQueue&) = delete;
    MpmcQueue& operator=(const MpmcQueue&) = delete;

    [[nodiscard]] usize capacity() const noexcept { return m_capacity; }

    template <class... Args>
    bool tryEmplace(Args&&... args) {
        Cell* cell = nullptr;
        usize pos = m_enqueuePos.load(std::memory_order_relaxed);
        for (;;) {
            cell = &m_cells[pos & m_mask];
            const usize seq = cell->sequence.load(std::memory_order_acquire);
            const auto diff = static_cast<std::ptrdiff_t>(seq) - static_cast<std::ptrdiff_t>(pos);
            if (diff == 0) {
                if (m_enqueuePos.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed)) {
                    break;
                }
            } else if (diff < 0) {
                return false; // 가득 참
            } else {
                pos = m_enqueuePos.load(std::memory_order_relaxed);
            }
        }
        cell->value.emplace(std::forward<Args>(args)...);
        cell->sequence.store(pos + 1, std::memory_order_release);
        return true;
    }

    bool tryPush(const T& v) { return tryEmplace(v); }
    bool tryPush(T&& v) { return tryEmplace(std::move(v)); }

    [[nodiscard]] std::optional<T> tryPop() {
        Cell* cell = nullptr;
        usize pos = m_dequeuePos.load(std::memory_order_relaxed);
        for (;;) {
            cell = &m_cells[pos & m_mask];
            const usize seq = cell->sequence.load(std::memory_order_acquire);
            const auto diff = static_cast<std::ptrdiff_t>(seq) - static_cast<std::ptrdiff_t>(pos + 1);
            if (diff == 0) {
                if (m_dequeuePos.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed)) {
                    break;
                }
            } else if (diff < 0) {
                return std::nullopt; // 비었음
            } else {
                pos = m_dequeuePos.load(std::memory_order_relaxed);
            }
        }
        std::optional<T> out = std::move(cell->value);
        cell->value.reset();
        cell->sequence.store(pos + m_mask + 1, std::memory_order_release);
        return out;
    }

    [[nodiscard]] usize sizeApprox() const noexcept {
        const usize enq = m_enqueuePos.load(std::memory_order_acquire);
        const usize deq = m_dequeuePos.load(std::memory_order_acquire);
        return enq >= deq ? (enq - deq) : 0;
    }
    [[nodiscard]] bool emptyApprox() const noexcept { return sizeApprox() == 0; }

private:
    struct alignas(kCacheLineSize) Cell {
        std::atomic<usize> sequence{0};
        std::optional<T> value;
    };

    static usize roundUpPow2(usize v) noexcept {
        usize n = 2;
        while (n < v && n <= (static_cast<usize>(1) << (sizeof(usize) * 8 - 2))) {
            n <<= 1;
        }
        return n;
    }

    usize m_capacity;
    usize m_mask;
    std::vector<Cell> m_cells;
    alignas(kCacheLineSize) std::atomic<usize> m_enqueuePos{0};
    alignas(kCacheLineSize) std::atomic<usize> m_dequeuePos{0};
};

// 블로킹 · 타임아웃 · 우아한 닫기(close)를 지원하는 유계 동시성 큐 (Busy Waiting 없음).
template <class T>
class BoundedQueue {
public:
    explicit BoundedQueue(usize capacity) : m_capacity(capacity == 0 ? 1 : capacity) {}

    BoundedQueue(const BoundedQueue&) = delete;
    BoundedQueue& operator=(const BoundedQueue&) = delete;

    // 큐가 닫혔으면 false 반환. 가득 차면 빈 자리가 생길 때까지 대기한다.
    template <class U>
    bool push(U&& value) {
        std::unique_lock lock(m_mutex);
        m_notFull.wait(lock, [this] { return m_closed || m_queue.size() < m_capacity; });
        if (m_closed) {
            return false;
        }
        m_queue.push_back(std::forward<U>(value));
        lock.unlock();
        m_notEmpty.notify_one();
        return true;
    }

    template <class U>
    bool tryPush(U&& value) {
        std::unique_lock lock(m_mutex);
        if (m_closed || m_queue.size() >= m_capacity) {
            return false;
        }
        m_queue.push_back(std::forward<U>(value));
        lock.unlock();
        m_notEmpty.notify_one();
        return true;
    }

    template <class U, class Rep, class Period>
    bool tryPushFor(U&& value, std::chrono::duration<Rep, Period> timeout) {
        std::unique_lock lock(m_mutex);
        if (!m_notFull.wait_for(lock, timeout, [this] { return m_closed || m_queue.size() < m_capacity; })) {
            return false;
        }
        if (m_closed) {
            return false;
        }
        m_queue.push_back(std::forward<U>(value));
        lock.unlock();
        m_notEmpty.notify_one();
        return true;
    }

    // 비어 있으면 원소가 들어오거나 큐가 닫힐 때까지 대기한다. 닫히고 비면 nullopt.
    [[nodiscard]] std::optional<T> pop() {
        std::unique_lock lock(m_mutex);
        m_notEmpty.wait(lock, [this] { return m_closed || !m_queue.empty(); });
        if (m_queue.empty()) {
            return std::nullopt;
        }
        std::optional<T> out(std::move(m_queue.front()));
        m_queue.pop_front();
        lock.unlock();
        m_notFull.notify_one();
        return out;
    }

    [[nodiscard]] std::optional<T> tryPop() {
        std::unique_lock lock(m_mutex);
        if (m_queue.empty()) {
            return std::nullopt;
        }
        std::optional<T> out(std::move(m_queue.front()));
        m_queue.pop_front();
        lock.unlock();
        m_notFull.notify_one();
        return out;
    }

    template <class Rep, class Period>
    [[nodiscard]] std::optional<T> tryPopFor(std::chrono::duration<Rep, Period> timeout) {
        std::unique_lock lock(m_mutex);
        if (!m_notEmpty.wait_for(lock, timeout, [this] { return m_closed || !m_queue.empty(); })) {
            return std::nullopt;
        }
        if (m_queue.empty()) {
            return std::nullopt;
        }
        std::optional<T> out(std::move(m_queue.front()));
        m_queue.pop_front();
        lock.unlock();
        m_notFull.notify_one();
        return out;
    }

    void close() {
        {
            std::lock_guard lock(m_mutex);
            m_closed = true;
        }
        m_notEmpty.notify_all();
        m_notFull.notify_all();
    }

    [[nodiscard]] bool closed() const {
        std::lock_guard lock(m_mutex);
        return m_closed;
    }

    [[nodiscard]] usize size() const {
        std::lock_guard lock(m_mutex);
        return m_queue.size();
    }

    [[nodiscard]] usize capacity() const noexcept { return m_capacity; }

private:
    usize m_capacity;
    mutable std::mutex m_mutex;
    std::condition_variable m_notEmpty;
    std::condition_variable m_notFull;
    std::deque<T> m_queue;
    bool m_closed = false;
};

#if defined(_MSC_VER)
#pragma warning(pop)
#endif

} // namespace axiontela::threading
