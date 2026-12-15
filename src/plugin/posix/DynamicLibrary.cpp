#include <axiontela/plugin/DynamicLibrary.hpp>

#include <dlfcn.h>

#include <mutex>
#include <system_error>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {
namespace {

// POSIX dlerror() 는 스레드 안전이 보장되지 않으므로 dlopen/dlsym + dlerror 구간을 직렬화한다.
std::mutex& dlMutex() {
    static auto* m = new std::mutex{};
    return *m;
}

} // namespace

Result<DynamicLibrary> DynamicLibrary::open(const std::filesystem::path& path) {
    if (path.empty()) {
        return makeError(ErrorCode::InvalidArgument, "library path is empty");
    }
    std::error_code ec;
    if (path.has_parent_path()) {
        const bool exists = std::filesystem::exists(path, ec);
        if (ec) {
            return makeSystemError(ec, "cannot stat library", path.generic_string());
        }
        if (!exists) {
            return makeError(ErrorCode::NotFound, "library file does not exist", path.generic_string());
        }
    }
    void* handle = nullptr;
    std::string errMsg;
    {
        std::lock_guard lock(dlMutex());
        // RTLD_LOCAL: 플러그인끼리 심볼이 섞이지 않게 한다
        handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (handle == nullptr) {
            const char* why = dlerror();
            errMsg = why != nullptr ? why : "?";
        }
    }
    if (handle == nullptr) {
        return makeError(ErrorCode::SystemError, "cannot load library: " + errMsg, path.generic_string());
    }
    DynamicLibrary lib;
    lib.m_handle = handle;
    lib.m_path = path;
    return lib;
}

std::string DynamicLibrary::fileName(std::string_view baseName) {
#if defined(__APPLE__)
    return "lib" + std::string(baseName) + ".dylib";
#else
    return "lib" + std::string(baseName) + ".so";
#endif
}

Result<void*> DynamicLibrary::symbol(const char* name) const {
    if (name == nullptr || name[0] == '\0') {
        return makeError(ErrorCode::InvalidArgument, "symbol name is empty");
    }
    if (m_handle == nullptr) {
        return makeError(ErrorCode::InvalidArgument, "library is not open", name);
    }
    void* p = nullptr;
    std::string errMsg;
    bool failed = false;
    {
        std::lock_guard lock(dlMutex());
        dlerror(); // 이전 오류 지우기 — 심볼 값이 정당하게 nullptr 일 수 있다
        p = dlsym(m_handle, name);
        if (const char* why = dlerror(); why != nullptr) {
            failed = true;
            errMsg = why;
        }
    }
    if (failed) {
        return makeError(ErrorCode::NotFound, "symbol not found: " + errMsg, name);
    }
    return p;
}

void DynamicLibrary::close() noexcept {
    if (m_handle != nullptr) {
        dlclose(m_handle);
        m_handle = nullptr;
    }
    m_path.clear();
}

} // namespace axiontela
