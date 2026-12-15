#pragma once
// 잠금 없는 단일 생산자 · 단일 소비자 큐 (Threading 모듈). 용량 N - 1 (빈 칸 하나로 가득 참을 구별), N 은 2 의 거듭제곱.
// 로그 · 오디오 · 입력처럼 한 스레드가 넣고 다른 한 스레드가 빼는 경로에 쓴다.
//
//   axiontela::threading::SpscQueue<Event, 1024> q;
//   // 생산자 스레드:  if (!q.tryPush(e)) { /* 가득 참 */ }
//   // 소비자 스레드:  while (auto e = q.tryPop()) handle(*e);
//
// 스레드 안전: 정확히 한 스레드만 tryPush, 정확히 한 (다른) 스레드만 tryPop 을 부른다. 그 밖의 조합은 미정의.
// T 는 기본 생성 · 이동 대입이 가능해야 한다 (칸을 미리 만들어 둔다).

#include <array>
#include <atomic>
#include <cstddef>
#include <new>
#include <optional>
#include <utility>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::threading {

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4324) // 캐시 라인 정렬로 생기는 채움은 의도한 것
#endif

// false sharing 방지 정렬 (std::hardware_destructive_interference_size 는 ABI 경고가 있어 고정값을 쓴다)
inline constexpr usize kCacheLineSize = 64;

template <class T, usize N>
class SpscQueue {
    static_assert(N >= 2 && (N & (N - 1)) == 0, "SpscQueue capacity must be a power of two >= 2");

public:
    [[nodiscard]] static constexpr usize capacity() noexcept { return N - 1; }

    template <class U>
    bool tryPush(U&& value) {
        const usize head = m_head.load(std::memory_order_relaxed);
        const usize next = (head + 1) & (N - 1);
        if (next == m_tail.load(std::memory_order_acquire)) {
            return false;
        }
        m_slots[head] = std::forward<U>(value);
        m_head.store(next, std::memory_order_release);
        return true;
    }

    template <class... Args>
    bool tryEmplace(Args&&... args) {
        const usize head = m_head.load(std::memory_order_relaxed);
        const usize next = (head + 1) & (N - 1);
        if (next == m_tail.load(std::memory_order_acquire)) {
            return false;
        }
        m_slots[head] = T(std::forward<Args>(args)...);
        m_head.store(next, std::memory_order_release);
        return true;
    }

    [[nodiscard]] std::optional<T> tryPop() {
        const usize tail = m_tail.load(std::memory_order_relaxed);
        if (tail == m_head.load(std::memory_order_acquire)) {
            return std::nullopt;
        }
        std::optional<T> out(std::move(m_slots[tail]));
        m_tail.store((tail + 1) & (N - 1), std::memory_order_release);
        return out;
    }

    // 근삿값 (다른 스레드가 동시에 바꾼다)
    [[nodiscard]] usize sizeApprox() const noexcept {
        const usize head = m_head.load(std::memory_order_acquire);
        const usize tail = m_tail.load(std::memory_order_acquire);
        return (head - tail) & (N - 1);
    }
    [[nodiscard]] bool emptyApprox() const noexcept { return sizeApprox() == 0; }
    [[nodiscard]] bool fullApprox() const noexcept { return sizeApprox() == capacity(); }

private:
    alignas(kCacheLineSize) std::atomic<usize> m_head{0}; // 생산자가 쓴다
    alignas(kCacheLineSize) std::atomic<usize> m_tail{0}; // 소비자가 쓴다
    alignas(kCacheLineSize) std::array<T, N> m_slots{};
};

#if defined(_MSC_VER)
#pragma warning(pop)
#endif

} // namespace axiontela::threading
