#pragma once
// 실행 환경 식별 (Platform 모듈). docs/API.md "Platform".
//
//   auto info = axiontela::platform::currentPlatform();
//   if (info.os == axiontela::platform::OperatingSystem::Windows) { ... }
//   auto home = axiontela::platform::environmentVariable("HOME");   // 없으면 nullopt
//
// os · architecture · pointerBits 는 컴파일 시점 값이다 (이 바이너리가 빌드된 대상).
// logicalProcessors 는 실행 시점 값 (std::thread::hardware_concurrency, 알 수 없으면 1).
// 스레드 안전: 모든 함수가 재진입 가능하다.

#include <optional>
#include <string>
#include <string_view>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::platform {

enum class OperatingSystem : u8 { Unknown, Windows, Linux, MacOS };
enum class Architecture : u8 { Unknown, X64, Arm64, X86, Arm32 };

struct PlatformInfo {
    OperatingSystem os = OperatingSystem::Unknown;
    Architecture architecture = Architecture::Unknown;
    u32 pointerBits = 0;
    u32 logicalProcessors = 1;
};

[[nodiscard]] PlatformInfo currentPlatform() noexcept;
[[nodiscard]] std::string_view operatingSystemName(OperatingSystem os) noexcept;   // "windows" · "linux" · "macos"
[[nodiscard]] std::string_view architectureName(Architecture arch) noexcept;       // "x64" · "arm64" …

// 환경 변수 (UTF-8). 없으면 nullopt — 빈 값과 없는 것을 구별한다
[[nodiscard]] std::optional<std::string> environmentVariable(std::string_view name);

} // namespace axiontela::platform
