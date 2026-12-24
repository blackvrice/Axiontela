#pragma once
// 스레드 도구 (Threading 모듈). 표준 <thread> <mutex> <condition_variable> <atomic> 에 없는 것만 담는다.
//
//   axiontela::threading::setCurrentThreadName("worker-3");     // 디버거 · 프로파일러에 보이는 이름
//   auto name = axiontela::threading::currentThreadName();      // Result<std::string>
//   auto aff  = axiontela::threading::setCurrentThreadAffinity(1ull << 0);
//   auto prio = axiontela::threading::setCurrentThreadPriority(axiontela::threading::ThreadPriority::AboveNormal);
//   unsigned n = axiontela::threading::hardwareThreads();       // 0 대신 최소 1
//
// 이름 길이: Linux 는 15 바이트까지 (넘으면 잘라서 설정한다 — 오류가 아니다). macOS 63, Windows 제한 없음.
// Affinity: Windows · Linux 지원, macOS 는 OS 정책상 코어 핀닝 미지원(ErrorCode::Unsupported).
// Priority: Windows SetThreadPriority, Linux 스레드별 nice (올리려면 권한 필요 — 없으면 오류), macOS pthread_setschedparam
//           (macOS 에서는 그 스레드가 QoS 클래스 관리에서 빠진다).
// 스레드 안전: 모든 함수가 호출한 스레드 자신에만 작용한다.

#include <string>
#include <string_view>

#include <axiontela/base/Error.hpp>
#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::threading {

enum class ThreadPriority : u8 {
    Lowest = 0,
    BelowNormal = 1,
    Normal = 2,
    AboveNormal = 3,
    Highest = 4,
};

[[nodiscard]] Result<void> setCurrentThreadName(std::string_view name);
[[nodiscard]] Result<std::string> currentThreadName();
[[nodiscard]] Result<void> setCurrentThreadAffinity(u64 cpuMask);
[[nodiscard]] Result<void> setCurrentThreadPriority(ThreadPriority priority);
[[nodiscard]] u64 currentThreadId() noexcept;
[[nodiscard]] unsigned hardwareThreads() noexcept;
// CPU 에 양보 (스핀 대기 루프 안에서). x86 PAUSE · ARM YIELD
void cpuRelax() noexcept;

} // namespace axiontela::threading
