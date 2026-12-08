// windows 구현 — CMake 가 windows 대상에서만 컴파일한다 (src/platform/windows/).
#include <axiontela/platform/AppPaths.hpp>

#include <cstdint>
#include <cstdlib>
#include <string>
#include <system_error>
#include <vector>

// windows.h 를 끌어오지 않으려고 (Foundation 경계) 필요한 함수만 선언한다. kernel32
extern "C" {
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameW(void* module, wchar_t* fileName, unsigned long size);
}

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::platform {

namespace fs = std::filesystem;

namespace {

std::string env(const char* name) {
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996) // getenv — 읽기만
#endif
    const char* v = std::getenv(name);
#ifdef _MSC_VER
#pragma warning(pop)
#endif
    return v != nullptr ? std::string(v) : std::string();
}

} // namespace

fs::path userConfigDir(std::string_view appName, std::string_view overrideEnv) {
    const fs::path app = fs::path(std::u8string(appName.begin(), appName.end()));
    if (!overrideEnv.empty()) {
        if (const std::string d = env(std::string(overrideEnv).c_str()); !d.empty()) {
            return fs::path(d);
        }
    }
    if (const std::string d = env("APPDATA"); !d.empty()) {
        return fs::path(d) / app;
    }
    std::error_code ec;
    fs::path fallback = app;
    fallback += "-config";
    return fs::temp_directory_path(ec) / fallback;
}

fs::path executablePath() {
    std::vector<wchar_t> buf(1024);
    for (int attempt = 0; attempt < 6; ++attempt) {
        const unsigned long n = GetModuleFileNameW(nullptr, buf.data(), static_cast<unsigned long>(buf.size()));
        if (n == 0) {
            return {};
        }
        if (n < buf.size()) { // 잘리지 않았다 (잘리면 n == size)
            return fs::path(std::wstring(buf.data(), n));
        }
        buf.resize(buf.size() * 2);
    }
    return {};
}

fs::path dataDir(std::string_view name, const fs::path& buildDefault) {
    const fs::path exe = executablePath();
    if (!exe.empty()) {
        const fs::path beside = exe.parent_path() / fs::path(std::u8string(name.begin(), name.end()));
        std::error_code ec;
        if (fs::is_directory(beside, ec)) {
            return beside;
        }
    }
    return buildDefault;
}

} // namespace axiontela::platform
