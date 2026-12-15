#include <axiontela/platform/PlatformInfo.hpp>

#include <cstdlib>
#include <thread>

#if defined(_WIN32)
#include <axiontela/text/Utf16.hpp>
// windows.h 없이 필요한 함수만 선언한다 (kernel32)
extern "C" __declspec(dllimport) unsigned long __stdcall GetEnvironmentVariableW(const wchar_t* name, wchar_t* buffer,
                                                                                  unsigned long size);
#endif

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::platform {

PlatformInfo currentPlatform() noexcept {
    PlatformInfo info;
#if defined(_WIN32)
    info.os = OperatingSystem::Windows;
#elif defined(__APPLE__)
    info.os = OperatingSystem::MacOS;
#elif defined(__linux__)
    info.os = OperatingSystem::Linux;
#endif
#if defined(_M_X64) || defined(__x86_64__)
    info.architecture = Architecture::X64;
#elif defined(_M_ARM64) || defined(__aarch64__)
    info.architecture = Architecture::Arm64;
#elif defined(_M_IX86) || defined(__i386__)
    info.architecture = Architecture::X86;
#elif defined(_M_ARM) || defined(__arm__)
    info.architecture = Architecture::Arm32;
#endif
    info.pointerBits = static_cast<u32>(sizeof(void*) * 8);
    const unsigned n = std::thread::hardware_concurrency();
    info.logicalProcessors = n == 0 ? 1u : n;
    return info;
}

std::string_view operatingSystemName(OperatingSystem os) noexcept {
    switch (os) {
    case OperatingSystem::Windows:
        return "windows";
    case OperatingSystem::Linux:
        return "linux";
    case OperatingSystem::MacOS:
        return "macos";
    case OperatingSystem::Unknown:
        break;
    }
    return "unknown";
}

std::string_view architectureName(Architecture arch) noexcept {
    switch (arch) {
    case Architecture::X64:
        return "x64";
    case Architecture::Arm64:
        return "arm64";
    case Architecture::X86:
        return "x86";
    case Architecture::Arm32:
        return "arm32";
    case Architecture::Unknown:
        break;
    }
    return "unknown";
}

std::optional<std::string> environmentVariable(std::string_view name) {
#if defined(_WIN32)
    // getenv 는 ANSI 코드 페이지라 한글 값이 깨진다 — W 함수로 읽는다.
    // 다른 스레드가 환경 변수를 동시에 바꿀 수 있으므로 버퍼가 부족하면 재시도한다.
    const std::wstring wname = utf16::toWide(name);
    unsigned long needed = GetEnvironmentVariableW(wname.c_str(), nullptr, 0);
    if (needed == 0) {
        return std::nullopt; // 없음 (빈 값이면 needed == 1)
    }
    for (int attempt = 0; attempt < 4; ++attempt) {
        std::wstring value(needed, L'\0');
        const unsigned long written = GetEnvironmentVariableW(wname.c_str(), value.data(), needed);
        if (written == 0) {
            return std::nullopt;
        }
        if (written < needed) {
            value.resize(written);
            return utf16::fromWide(value);
        }
        needed = written;
    }
    return std::nullopt;
#else
    const char* v = std::getenv(std::string(name).c_str());
    if (v == nullptr) {
        return std::nullopt;
    }
    return std::string(v);
#endif
}

} // namespace axiontela::platform
