#pragma once
// 플러그인 규약 (Plugin 모듈). 플러그인은 C 진입점 하나로 자기 정보를 알린다 — 호스트는 API 버전을 확인한 뒤 쓴다.
//
//   // 플러그인 쪽 (.dll · .so · .dylib 로 빌드)
//   #include <axiontela/plugin/Plugin.hpp>
//   AXIONTELA_PLUGIN_EXPORT const axiontela::PluginDescriptor* axiontela_plugin_descriptor() {
//       static const axiontela::PluginDescriptor d{axiontela::kPluginAbiVersion, 3, "physics-ext", "1.2.0"};
//       return &d;
//   }
//
//   // 호스트 쪽
//   auto plugin = axiontela::loadPlugin(path, /*hostApiVersion=*/3);   // Result<LoadedPlugin>
//   auto init = plugin->library.function<void()>("physics_init");
//
// 규칙
// - kPluginAbiVersion: PluginDescriptor 구조체 자체의 버전 (Axiontela 가 바꾼다). 다르면 VersionMismatch.
// - apiVersion: 호스트 앱이 정의하는 플러그인 API 버전. 호스트가 기대하는 값과 다르면 VersionMismatch.
// - 문자열은 플러그인 수명 동안 유효해야 한다 (정적 문자열). LoadedPlugin 은 복사본을 가진다.
// 스레드 안전: loadPlugin 은 재진입 가능. LoadedPlugin 객체 하나는 한 스레드.

#include <filesystem>
#include <string>

#include <axiontela/base/Error.hpp>
#include <axiontela/base/Types.hpp>
#include <axiontela/plugin/DynamicLibrary.hpp>

#if defined(_WIN32)
#define AXIONTELA_PLUGIN_EXPORT extern "C" __declspec(dllexport)
#else
#define AXIONTELA_PLUGIN_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

inline constexpr u32 kPluginAbiVersion = 1;
inline constexpr const char* kPluginDescriptorSymbol = "axiontela_plugin_descriptor";

// C 레이아웃 — 필드를 끝에만 추가하고, 그때 kPluginAbiVersion 을 올린다
struct PluginDescriptor {
    u32 abiVersion;   // = kPluginAbiVersion
    u32 apiVersion;   // 호스트 정의
    const char* name;
    const char* version;
};

using PluginDescriptorFn = const PluginDescriptor*();

struct LoadedPlugin {
    DynamicLibrary library;
    std::string name;
    std::string version;
    u32 apiVersion = 0;
};

[[nodiscard]] Result<LoadedPlugin> loadPlugin(const std::filesystem::path& path, u32 expectedApiVersion);

} // namespace axiontela
