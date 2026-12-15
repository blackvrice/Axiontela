#include <axiontela/plugin/DynamicLibrary.hpp>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <system_error>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

Result<DynamicLibrary> DynamicLibrary::open(const std::filesystem::path& path) {
    if (path.empty()) {
        return makeError(ErrorCode::InvalidArgument, "library path is empty");
    }
    // LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR 은 백슬래시(\)만 허용하므로 preferred 구분자로 정규화한다.
    std::filesystem::path nativePath = path;
    nativePath.make_preferred();
    const DWORD flags =
        nativePath.is_absolute() ? (LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS) : 0;
    HMODULE module = LoadLibraryExW(nativePath.c_str(), nullptr, flags);
    if (module == nullptr) {
        const DWORD err = GetLastError();
        const std::error_code ec(static_cast<int>(err), std::system_category());
        if (err == ERROR_MOD_NOT_FOUND || err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
            return std::unexpected(Error{ErrorCode::NotFound, "cannot load library: " + ec.message(),
                                         path.generic_string(), static_cast<i32>(err)});
        }
        return makeSystemError(ec, "cannot load library", path.generic_string());
    }
    DynamicLibrary lib;
    lib.m_handle = module;
    lib.m_path = path;
    return lib;
}

std::string DynamicLibrary::fileName(std::string_view baseName) {
    return std::string(baseName) + ".dll";
}

Result<void*> DynamicLibrary::symbol(const char* name) const {
    if (name == nullptr || name[0] == '\0') {
        return makeError(ErrorCode::InvalidArgument, "symbol name is empty");
    }
    if (m_handle == nullptr) {
        return makeError(ErrorCode::InvalidArgument, "library is not open", name);
    }
    FARPROC p = GetProcAddress(static_cast<HMODULE>(m_handle), name);
    if (p == nullptr) {
        return makeError(ErrorCode::NotFound, "symbol not found", name);
    }
    return reinterpret_cast<void*>(p);
}

void DynamicLibrary::close() noexcept {
    if (m_handle != nullptr) {
        FreeLibrary(static_cast<HMODULE>(m_handle));
        m_handle = nullptr;
    }
    m_path.clear();
}

} // namespace axiontela
