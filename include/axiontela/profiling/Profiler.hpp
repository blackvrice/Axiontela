#pragma once
// CPU 구간 측정 (Profiling 모듈). 스레드별 버퍼에 (이름, 시작, 길이) 를 기록하고 Chrome Trace 형식 (chrome://tracing ·
// Perfetto) JSON 으로 내보낸다.
//
//   axiontela::profiling::setEnabled(true);
//   void update() {
//       AXIONTELA_PROFILE_SCOPE("update");          // 이 블록이 끝날 때 기록
//       ...
//   }
//   std::string json = axiontela::profiling::exportChromeTrace();
//   axiontela::profiling::clear();
//
// 규칙
// - 이름은 정적 수명 문자열 (리터럴) 이어야 한다 — 포인터만 저장한다.
// - 꺼져 있으면 (기본) 스코프 비용은 atomic load 하나. 컴파일 시 완전히 빼려면 AXIONTELA_PROFILING=0 으로 빌드한다.
// - 스레드당 최대 kMaxEventsPerThread 개 — 넘치면 버리고 droppedEvents() 를 늘린다.
// 스레드 안전: 기록은 스레드마다 독립 (잠금 없음 — 스레드 버퍼 등록 때만 잠금). export/clear 는 기록이 멈춘 뒤 부른다.

#include <string>

#include <axiontela/base/Types.hpp>

#ifndef AXIONTELA_PROFILING
#define AXIONTELA_PROFILING 1
#endif

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::profiling {

inline constexpr usize kMaxEventsPerThread = 1u << 16;

void setEnabled(bool enabled) noexcept;
[[nodiscard]] bool enabled() noexcept;

[[nodiscard]] u64 nowNanoseconds() noexcept;
void record(const char* name, u64 startNs, u64 durationNs) noexcept;

[[nodiscard]] std::string exportChromeTrace();
[[nodiscard]] usize eventCount();
[[nodiscard]] u64 droppedEvents() noexcept;
void clear();

class Scope {
public:
    explicit Scope(const char* name) noexcept : m_name(name), m_start(enabled() ? nowNanoseconds() : 0) {}
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
    ~Scope() {
        if (m_start != 0) {
            record(m_name, m_start, nowNanoseconds() - m_start);
        }
    }

private:
    const char* m_name;
    u64 m_start;
};

} // namespace axiontela::profiling

#define AXIONTELA_PROFILE_CONCAT_INNER(a, b) a##b
#define AXIONTELA_PROFILE_CONCAT(a, b) AXIONTELA_PROFILE_CONCAT_INNER(a, b)
#if AXIONTELA_PROFILING
#define AXIONTELA_PROFILE_SCOPE(name)                                                                                  \
    ::axiontela::profiling::Scope AXIONTELA_PROFILE_CONCAT(axiontelaProfileScope, __LINE__)(name)
#else
#define AXIONTELA_PROFILE_SCOPE(name) ((void)0)
#endif
