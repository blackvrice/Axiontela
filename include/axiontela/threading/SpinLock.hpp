#pragma once
// 스핀락 및 C++20 Atomic Wait 기반 경량 동기화 도구 (Threading 모듈).
//
//   axiontela::threading::SpinLock lock;
//   { std::lock_guard guard(lock); ... }
//
//   axiontela::threading::AtomicEvent ev;
//   // 스레드 A: ev.wait();
//   // 스레드 B: ev.notifyOne();
//
// 스핀락은 짧은 스핀(cpuRelax) 후 yield/wait 백오프를 수행해 불필요한 CPU 점유를 줄인다.
// 재귀 잠금 금지. 스레드 안전: 예.

#include <atomic>
#include <thread>

#include <axiontela/base/Types.hpp>
#include <axiontela/threading/Thread.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::threading {

class SpinLock {
public:
    void lock() noexcept {
        for (;;) {
            if (!m_locked.exchange(true, std::memory_order_acquire)) {
                return;
            }
            // 짧은 스핀 후 yield 및 atomic::wait 로 CPU 점유를 최소화한다.
            for (u32 spins = 0; m_locked.load(std::memory_order_relaxed); ++spins) {
                if (spins < 16) {
                    cpuRelax();
                } else if (spins < 32) {
                    std::this_thread::yield();
                } else {
                    m_locked.wait(true, std::memory_order_relaxed);
                    break;
                }
            }
        }
    }

    [[nodiscard]] bool try_lock() noexcept {
        return !m_locked.load(std::memory_order_relaxed) && !m_locked.exchange(true, std::memory_order_acquire);
    }

    void unlock() noexcept {
        m_locked.store(false, std::memory_order_release);
        m_locked.notify_one();
    }

private:
    std::atomic<bool> m_locked{false};
};

// C++20 std::atomic::wait/notify 기반 경량 수동 리셋 이벤트 (mutex/condvar 없음).
class AtomicEvent {
public:
    explicit AtomicEvent(bool initiallySignaled = false) noexcept : m_state(initiallySignaled ? 1u : 0u) {}

    void signal() noexcept {
        m_state.store(1u, std::memory_order_release);
        m_state.notify_all();
    }

    void reset() noexcept { m_state.store(0u, std::memory_order_release); }

    [[nodiscard]] bool isSignaled() const noexcept { return m_state.load(std::memory_order_acquire) != 0u; }

    void wait() const noexcept {
        while (m_state.load(std::memory_order_acquire) == 0u) {
            m_state.wait(0u, std::memory_order_relaxed);
        }
    }

private:
    std::atomic<u32> m_state{0u};
};

} // namespace axiontela::threading
