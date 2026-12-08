#include <axiontela/plugin/DynamicLibrary.hpp>

#include <dlfcn.h>

#include <system_error>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

Result<DynamicLibrary> DynamicLibrary::open(const std::filesystem::path& path) {
    std::error_code ec;
    if (path.has_parent_path() && !std::filesystem::exists(path, ec)) {
        return makeError(ErrorCode::NotFound, "library file does not exist", path.generic_string());
    }
    // RTLD_LOCAL: 플러그인끼리 심볼이 섞이지 않게 한다
    void* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) {
        const char* why = dlerror();
        return makeError(ErrorCode::SystemError, std::string("cannot load library: ") + (why != nullptr ? why : "?"),
                         path.generic_string());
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
    if (m_handle == nullptr) {
        return makeError(ErrorCode::InvalidArgument, "library is not open", name);
    }
    dlerror(); // 이전 오류 지우기 — 심볼 값이 정당하게 nullptr 일 수 있다
    void* p = dlsym(m_handle, name);
    if (const char* why = dlerror(); why != nullptr) {
        return makeError(ErrorCode::NotFound, std::string("symbol not found: ") + why, name);
    }
    return p;
}

void DynamicLibrary::close() noexcept {
    if (m_handle != nullptr) {
        dlclose(m_handle);
        m_handle = nullptr;
    }
}

} // namespace axiontela
