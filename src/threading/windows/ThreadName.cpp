// Windows: SetThreadDescription / GetThreadDescription (Windows 10 1607+, kernel32).
#include <axiontela/threading/Thread.hpp>

#include <memory>

#include <axiontela/text/Utf16.hpp>

extern "C" {
__declspec(dllimport) void* __stdcall GetCurrentThread();
__declspec(dllimport) long __stdcall SetThreadDescription(void* thread, const wchar_t* description);
__declspec(dllimport) long __stdcall GetThreadDescription(void* thread, wchar_t** description);
__declspec(dllimport) void* __stdcall LocalFree(void* mem);
}

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::threading {

Result<void> setCurrentThreadName(std::string_view name) {
    const std::wstring wide = utf16::toWide(name);
    const long hr = SetThreadDescription(GetCurrentThread(), wide.c_str());
    if (hr < 0) {
        return std::unexpected(Error{ErrorCode::SystemError, "SetThreadDescription failed", std::string(name), hr});
    }
    return {};
}

Result<std::string> currentThreadName() {
    wchar_t* description = nullptr;
    const long hr = GetThreadDescription(GetCurrentThread(), &description);
    if (hr < 0 || description == nullptr) {
        return std::unexpected(Error{ErrorCode::SystemError, "GetThreadDescription failed", {}, hr});
    }
    struct LocalFreeDeleter {
        void operator()(wchar_t* p) const noexcept { (void)LocalFree(p); }
    };
    const std::unique_ptr<wchar_t, LocalFreeDeleter> guard(description);
    return utf16::fromWide(guard.get());
}

} // namespace axiontela::threading
