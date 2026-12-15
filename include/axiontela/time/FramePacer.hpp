#pragma once
// 프레임 페이싱 · 고정 시간 간격 (Time 모듈).
//
//   // 1) 렌더 루프를 목표 주기로 맞춘다 (sleep 뒤 짧게 spin — 운영체제 타이머 해상도 보정)
//   axiontela::FramePacer pacer(std::chrono::microseconds(16'667));   // 60 Hz
//   while (running) { update(); render(); pacer.waitForNextFrame(); }
//
//   // 2) 가변 프레임에서 고정 틱 시뮬레이션 (결정론 시뮬레이션은 틱 수만 본다)
//   axiontela::FixedTimestep step(std::chrono::milliseconds(50));     // 20 Hz
//   for (int n = step.advance(frameTime); n > 0; --n) simulateTick();
//   float alpha = step.interpolationAlpha();                           // 렌더 보간
//
//   // 3) 카운트다운
//   axiontela::Timer t(std::chrono::seconds(3));  if (t.expired()) { ... }
//
// 스레드 안전: 없음 — 객체 하나를 한 스레드가 쓴다.

#include <algorithm>
#include <chrono>
#include <thread>

#include <axiontela/base/Types.hpp>
#include <axiontela/time/Stopwatch.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

class FramePacer {
public:
    // spinThreshold: 마감 직전 이만큼은 sleep 대신 바쁜 대기 (sleep 의 지각 보정). 0 이하이면 sleep 만
    explicit FramePacer(Duration target, Duration spinThreshold = std::chrono::microseconds(1500)) noexcept
        : m_target(std::max(target, Duration::zero())), m_spin(std::max(spinThreshold, Duration::zero())),
          m_next(Clock::now() + m_target), m_last(m_next - m_target) {}

    // 다음 프레임 경계까지 기다린다. 이미 지났으면 기다리지 않고, 한 프레임 넘게 밀렸으면 기준을 지금으로 다시 잡는다
    // (밀린 프레임을 몰아서 따라잡지 않는다). 지난 프레임 길이를 돌려준다.
    Duration waitForNextFrame() {
        TimePoint t = Clock::now();
        if (t < m_next) {
            if (m_next - t > m_spin) {
                std::this_thread::sleep_until(m_next - m_spin);
            }
            while ((t = Clock::now()) < m_next) {
                std::this_thread::yield();
            }
        }
        m_next = (t - m_next > m_target) ? t + m_target : m_next + m_target;
        const Duration frame = t - m_last;
        m_last = t;
        return frame;
    }

    void setTarget(Duration target) noexcept { m_target = std::max(target, Duration::zero()); }
    [[nodiscard]] Duration target() const noexcept { return m_target; }
    // 기준을 지금으로 다시 잡는다 (로딩 · 일시 정지 뒤)
    void reset() noexcept {
        m_last = Clock::now();
        m_next = m_last + m_target;
    }

private:
    Duration m_target;
    Duration m_spin;
    TimePoint m_next;
    TimePoint m_last;
};

class FixedTimestep {
public:
    // maxStepsPerAdvance: 한 번에 최대 틱 수 (느린 기계의 죽음의 나선 방지 — 넘친 시간은 버린다)
    explicit FixedTimestep(Duration step, u32 maxStepsPerAdvance = 8) noexcept
        : m_step(std::max(step, Duration::zero())), m_maxSteps(maxStepsPerAdvance) {}

    // 경과 시간을 더하고 이번에 돌릴 틱 수를 돌려준다 (step <= 0 이면 0 을 반환한다)
    [[nodiscard]] u32 advance(Duration elapsed) noexcept {
        if (m_step <= Duration::zero()) {
            return 0;
        }
        const Duration clamped = std::max(elapsed, Duration::zero());
        if (Duration::max() - m_accumulator < clamped) {
            m_accumulator = Duration::max();
        } else {
            m_accumulator += clamped;
        }
        u32 steps = 0;
        while (m_accumulator >= m_step && steps < m_maxSteps) {
            m_accumulator -= m_step;
            ++steps;
        }
        if (steps == m_maxSteps && m_accumulator >= m_step) {
            const Duration drop = m_accumulator - (m_accumulator % m_step);
            m_dropped = (Duration::max() - m_dropped < drop) ? Duration::max() : (m_dropped + drop);
            m_accumulator %= m_step;
        }
        m_totalSteps += steps;
        return steps;
    }

    // 남은 시간 / 틱 길이 — [0, 1) (step <= 0 이면 0.0)
    [[nodiscard]] f64 interpolationAlpha() const noexcept {
        if (m_step <= Duration::zero()) {
            return 0.0;
        }
        return std::chrono::duration<f64>(m_accumulator) / std::chrono::duration<f64>(m_step);
    }
    [[nodiscard]] Duration step() const noexcept { return m_step; }
    [[nodiscard]] u64 totalSteps() const noexcept { return m_totalSteps; }
    [[nodiscard]] Duration droppedTime() const noexcept { return m_dropped; }
    void reset() noexcept {
        m_accumulator = Duration::zero();
        m_totalSteps = 0;
        m_dropped = Duration::zero();
    }

private:
    Duration m_step;
    u32 m_maxSteps;
    Duration m_accumulator = Duration::zero();
    Duration m_dropped = Duration::zero();
    u64 m_totalSteps = 0;
};

class Timer {
public:
    explicit Timer(Duration length) noexcept : m_length(length), m_deadline(Clock::now() + length) {}

    [[nodiscard]] bool expired() const noexcept { return Clock::now() >= m_deadline; }
    [[nodiscard]] Duration remaining() const noexcept {
        return std::max(m_deadline - Clock::now(), Duration::zero());
    }
    [[nodiscard]] Duration length() const noexcept { return m_length; }
    void restart() noexcept { m_deadline = Clock::now() + m_length; }
    void restart(Duration length) noexcept {
        m_length = length;
        restart();
    }

private:
    Duration m_length;
    TimePoint m_deadline;
};

} // namespace axiontela
