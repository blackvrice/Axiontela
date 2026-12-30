#pragma once
// 단조 시계 기반 마감 시각(Deadline) 및 타임아웃 유틸리티 (Time 모듈, v0.4.0).
// 시뮬레이션 결정론 로직에서는 사용하지 않으며, IO/네트워크/대기 타임아웃 전용이다.

#include <chrono>

#include <axiontela/base/Types.hpp>
#include <axiontela/time/Stopwatch.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

/// 단조 시계(steady_clock) 기준 마감 시각을 표현하는 값 타입.
class Deadline {
public:
    constexpr Deadline() noexcept = default;

    /// 현재 시각으로부터 duration 이후의 마감 시각을 생성한다 (음수면 즉시 만료, 범위 초과 시 포화).
    [[nodiscard]] static Deadline fromNow(Duration d) noexcept {
        const TimePoint now = Clock::now();
        if (d >= Duration::zero()) {
            const Duration headroom = TimePoint::max() - now;
            return Deadline(d >= headroom ? TimePoint::max() : (now + d), false);
        }
        const Duration negHeadroom = TimePoint::min() - now;
        return Deadline(d <= negHeadroom ? TimePoint::min() : (now + d), false);
    }

    /// 현재 시각으로부터 ms 밀리초 이후의 마감 시각을 생성한다 (오버플로 방지 포화 변환).
    [[nodiscard]] static Deadline fromMilliseconds(i64 ms) noexcept {
        constexpr i64 kMaxMs = std::chrono::duration_cast<std::chrono::milliseconds>(Duration::max()).count();
        constexpr i64 kMinMs = std::chrono::duration_cast<std::chrono::milliseconds>(Duration::min()).count();
        if (ms >= kMaxMs) {
            return fromNow(Duration::max());
        }
        if (ms <= kMinMs) {
            return fromNow(Duration::min());
        }
        return fromNow(std::chrono::milliseconds(ms));
    }

    /// 절대 만료되지 않는 무한 마감 시각을 생성한다.
    [[nodiscard]] static constexpr Deadline infinite() noexcept {
        return Deadline(TimePoint::max(), true);
    }

    /// 이미 만료된 마감 시각을 생성한다.
    [[nodiscard]] static Deadline expiredNow() noexcept {
        return Deadline(Clock::now(), false);
    }

    [[nodiscard]] constexpr bool isInfinite() const noexcept { return m_infinite; }

    /// 현재 시각 기준으로 만료되었으면 true.
    [[nodiscard]] bool expired(TimePoint ref = Clock::now()) const noexcept {
        if (m_infinite) {
            return false;
        }
        return ref >= m_target;
    }

    /// 남은 시간을 반환한다 (이미 만료되었으면 0, 무한이면 Duration::max()).
    [[nodiscard]] Duration remaining(TimePoint ref = Clock::now()) const noexcept {
        if (m_infinite) {
            return Duration::max();
        }
        if (ref >= m_target) {
            return Duration::zero();
        }
        return m_target - ref;
    }

    /// 남은 시간을 밀리초(정수, 올림/버림 없는 내림)로 반환한다.
    [[nodiscard]] i64 remainingMilliseconds(TimePoint ref = Clock::now()) const noexcept {
        if (m_infinite) {
            return std::chrono::duration_cast<std::chrono::milliseconds>(Duration::max()).count();
        }
        return std::chrono::duration_cast<std::chrono::milliseconds>(remaining(ref)).count();
    }

    [[nodiscard]] constexpr TimePoint target() const noexcept { return m_target; }

private:
    constexpr Deadline(TimePoint target, bool infinite) noexcept : m_target(target), m_infinite(infinite) {}

    TimePoint m_target{};
    bool m_infinite = false;
};

} // namespace axiontela
