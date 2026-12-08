#pragma once
// 실행 파일 · 데이터 · 사용자 설정 폴더 (Platform 모듈). docs/API.md "Platform".
//
//   executablePath()                      Windows GetModuleFileNameW, Linux /proc/self/exe, macOS _NSGetExecutablePath.
//                                         얻지 못하면 빈 경로.
//   dataDir("content", buildDefault)      <실행 파일 폴더>/content 가 폴더면 그것, 아니면 buildDefault (개발 빌드)
//   userConfigDir("myapp", "MYAPP_CONFIG_DIR")
//       overrideEnv 환경 변수가 있으면 그것, Windows %APPDATA%/<app>, macOS ~/Library/Application Support/<app>,
//       그 밖 $XDG_CONFIG_HOME/<app> · ~/.config/<app>, 모두 없으면 <임시 폴더>/<app>-config. 폴더를 만들지는 않는다.
//
// 스레드 안전: 모든 함수가 재진입 가능하다 (환경 변수를 다른 스레드가 동시에 바꾸지 않는다면).

#include <filesystem>
#include <string_view>

#include <axiontela/base/Version.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::platform {

[[nodiscard]] std::filesystem::path executablePath();

[[nodiscard]] std::filesystem::path dataDir(std::string_view name, const std::filesystem::path& buildDefault);

[[nodiscard]] std::filesystem::path userConfigDir(std::string_view appName, std::string_view overrideEnv = {});

} // namespace axiontela::platform
