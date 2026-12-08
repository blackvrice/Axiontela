#pragma once
// 스레드 도구 (Threading 모듈). 표준 <thread> <mutex> <condition_variable> <atomic> 에 없는 것만 담는다.
//
//   axiontela::threading::setCurrentThreadName("worker-3");     // 디버거 · 프로파일러에 보이는 이름
//   auto name = axiontela::threading::currentThreadName();      // Result<std::string>
//   unsigned n = axiontela::threading::hardwareThreads();       // 0 대신 최소 1
//
// 이름 길이: Linux 는 15 바이트까지 (넘으면 잘라서 설정한다 — 오류가 아니다). macOS 63, Windows 제한 없음.
// 스레드 안전: 모든 함수가 호출한 스레드 자신에만 작용한다.

#include <string>
#include <string_view>

#include <axiontela/base/Error.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::threading {

[[nodiscard]] Result<void> setCurrentThreadName(std::string_view name);
[[nodiscard]] Result<std::string> currentThreadName();
[[nodiscard]] unsigned hardwareThreads() noexcept;
// CPU 에 양보 (스핀 대기 루프 안에서). x86 PAUSE · ARM YIELD
void cpuRelax() noexcept;

} // namespace axiontela::threading
