#pragma once
// 스핀락 (Threading 모듈). 아주 짧은 임계 구역 (포인터 몇 개 교체) 전용 — 그 밖에는 std::mutex 를 쓴다.
// BasicLockable · Lockable 을 만족하므로 std::lock_guard / std::unique_lock 과 함께 쓴다.
//
//   axiontela::threading::SpinLock lock;
//   { std::lock_guard guard(lock); ... }
//
// 공정하지 않다 (기아 가능). 재귀 잠금 금지. 스레드 안전: 예 (그것이 목적).

#include <atomic>

#include <axiontela/threading/Thread.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::threading {

class SpinLock {
public:
    void lock() noexcept {
        for (;;) {
            if (!m_locked.exchange(true, std::memory_order_acquire)) {
                return;
            }
            // 읽기만 하며 기다린다 (캐시 줄을 계속 빼앗지 않게)
            while (m_locked.load(std::memory_order_relaxed)) {
                cpuRelax();
            }
        }
    }
    [[nodiscard]] bool try_lock() noexcept {
        return !m_locked.load(std::memory_order_relaxed) && !m_locked.exchange(true, std::memory_order_acquire);
    }
    void unlock() noexcept { m_locked.store(false, std::memory_order_release); }

private:
    std::atomic<bool> m_locked{false};
};

} // namespace axiontela::threading
