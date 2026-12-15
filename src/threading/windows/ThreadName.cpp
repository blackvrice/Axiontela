// Windows: SetThreadDescription / GetThreadDescription, SetThreadAffinityMask, SetThreadPriority, GetCurrentThreadId.
#include <axiontela/threading/Thread.hpp>

#include <cstdint>
#include <memory>
#include <system_error>

#include <axiontela/text/Utf16.hpp>

extern "C" {
__declspec(dllimport) void* __stdcall GetCurrentThread();
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId();
__declspec(dllimport) unsigned long __stdcall GetLastError();
__declspec(dllimport) long __stdcall SetThreadDescription(void* thread, const wchar_t* description);
__declspec(dllimport) long __stdcall GetThreadDescription(void* thread, wchar_t** description);
__declspec(dllimport) void* __stdcall LocalFree(void* mem);
__declspec(dllimport) std::uintptr_t __stdcall SetThreadAffinityMask(void* thread, std::uintptr_t threadAffinityMask);
__declspec(dllimport) int __stdcall SetThreadPriority(void* thread, int priority);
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

Result<void> setCurrentThreadAffinity(u64 cpuMask) {
    if (cpuMask == 0) {
        return makeError(ErrorCode::InvalidArgument, "CPU affinity mask must be non-zero");
    }
    const auto mask = static_cast<std::uintptr_t>(cpuMask);
    if (SetThreadAffinityMask(GetCurrentThread(), mask) == 0) {
        const std::error_code ec(static_cast<int>(GetLastError()), std::system_category());
        return makeSystemError(ec, "SetThreadAffinityMask failed");
    }
    return {};
}

Result<void> setCurrentThreadPriority(ThreadPriority priority) {
    int winPrio = 0; // THREAD_PRIORITY_NORMAL
    switch (priority) {
    case ThreadPriority::Lowest:
        winPrio = -2; // THREAD_PRIORITY_LOWEST
        break;
    case ThreadPriority::BelowNormal:
        winPrio = -1; // THREAD_PRIORITY_BELOW_NORMAL
        break;
    case ThreadPriority::Normal:
        winPrio = 0; // THREAD_PRIORITY_NORMAL
        break;
    case ThreadPriority::AboveNormal:
        winPrio = 1; // THREAD_PRIORITY_ABOVE_NORMAL
        break;
    case ThreadPriority::Highest:
        winPrio = 2; // THREAD_PRIORITY_HIGHEST
        break;
    }
    if (SetThreadPriority(GetCurrentThread(), winPrio) == 0) {
        const std::error_code ec(static_cast<int>(GetLastError()), std::system_category());
        return makeSystemError(ec, "SetThreadPriority failed");
    }
    return {};
}

u64 currentThreadId() noexcept {
    return static_cast<u64>(GetCurrentThreadId());
}

} // namespace axiontela::threading
