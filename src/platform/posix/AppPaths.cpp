// posix 구현 — CMake 가 posix 대상에서만 컴파일한다 (src/platform/posix/).
#include <axiontela/platform/AppPaths.hpp>

#include <cstdint>
#include <cstdlib>
#include <string>
#include <system_error>
#include <vector>

#if defined(__APPLE__)
// <mach-o/dyld.h> 대신 선언만 (libSystem)
extern "C" int _NSGetExecutablePath(char* buf, std::uint32_t* bufsize);
#endif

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
#if defined(__APPLE__)
    if (const std::string d = env("HOME"); !d.empty()) {
        return fs::path(d) / "Library" / "Application Support" / app;
    }
#else
    if (const std::string d = env("XDG_CONFIG_HOME"); !d.empty()) {
        return fs::path(d) / app;
    }
    if (const std::string d = env("HOME"); !d.empty()) {
        return fs::path(d) / ".config" / app;
    }
#endif
    std::error_code ec;
    fs::path fallback = app;
    fallback += "-config";
    return fs::temp_directory_path(ec) / fallback;
}

fs::path executablePath() {
#if defined(__APPLE__)
    std::uint32_t size = 0;
    (void)_NSGetExecutablePath(nullptr, &size); // 필요한 크기
    std::string buf(size, '\0');
    if (_NSGetExecutablePath(buf.data(), &size) != 0) {
        return {};
    }
    buf.resize(buf.find('\0') == std::string::npos ? buf.size() : buf.find('\0'));
    std::error_code ec;
    const fs::path p = fs::weakly_canonical(fs::path(buf), ec);
    return ec ? fs::path(buf) : p;
#else
    std::error_code ec;
    const fs::path p = fs::read_symlink("/proc/self/exe", ec);
    return ec ? fs::path() : p;
#endif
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
