#pragma once
// 경과 시간 측정 (Time 모듈). std::chrono::steady_clock 위의 얇은 도구 — 벽시계가 아니다.
// 결정론 시뮬레이션은 이 시간을 보지 않는다 (측정 · 진단 · 프레임 페이싱 전용).
// 스레드 안전: 없음 (객체 하나를 한 스레드가 쓴다). 서로 다른 객체는 자유롭게.
//
//   axiontela::Stopwatch sw;            // 만들자마자 잰다
//   work();
//   double ms = sw.elapsedMilliseconds();
//   sw.restart();

#include <chrono>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

using Clock = std::chrono::steady_clock;
using Duration = Clock::duration;
using TimePoint = Clock::time_point;

[[nodiscard]] inline TimePoint now() noexcept {
    return Clock::now();
}

class Stopwatch {
public:
    Stopwatch() noexcept : m_start(Clock::now()) {}

    void restart() noexcept { m_start = Clock::now(); }
    [[nodiscard]] Duration elapsed() const noexcept { return Clock::now() - m_start; }
    [[nodiscard]] i64 elapsedNanoseconds() const noexcept {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed()).count();
    }
    [[nodiscard]] f64 elapsedMilliseconds() const noexcept {
        return std::chrono::duration<f64, std::milli>(elapsed()).count();
    }
    [[nodiscard]] f64 elapsedSeconds() const noexcept { return std::chrono::duration<f64>(elapsed()).count(); }

    // 경과 시간을 돌려주고 다시 시작한다 (프레임 간격 측정)
    [[nodiscard]] Duration lap() noexcept {
        const TimePoint t = Clock::now();
        const Duration d = t - m_start;
        m_start = t;
        return d;
    }

private:
    TimePoint m_start;
};

} // namespace axiontela
