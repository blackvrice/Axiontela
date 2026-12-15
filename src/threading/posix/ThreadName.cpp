// POSIX: pthread_setname_np / pthread_getname_np, Linux pthread_setaffinity_np, nice/sched priority, thread id.
#include <axiontela/threading/Thread.hpp>

#include <pthread.h>
#include <sys/resource.h>
#include <unistd.h>

#if defined(__linux__)
#include <sched.h>
#include <sys/syscall.h>
#endif

#include <array>
#include <cerrno>
#include <system_error>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::threading {

Result<void> setCurrentThreadName(std::string_view name) {
#if defined(__APPLE__)
    constexpr std::size_t kMax = 63;
#else
    constexpr std::size_t kMax = 15;
#endif
    // 넘치면 UTF-8 글자 중간에서 자르지 않게 뒤로 물린다
    std::size_t length = name.size() < kMax ? name.size() : kMax;
    while (length > 0 && length < name.size() && (static_cast<unsigned char>(name[length]) & 0xC0u) == 0x80u) {
        --length;
    }
    const std::string truncated(name.substr(0, length));
#if defined(__APPLE__)
    const int rc = pthread_setname_np(truncated.c_str());
#else
    const int rc = pthread_setname_np(pthread_self(), truncated.c_str());
#endif
    if (rc != 0) {
        return makeSystemError(std::error_code(rc, std::generic_category()), "pthread_setname_np failed",
                               std::string(name));
    }
    return {};
}

Result<std::string> currentThreadName() {
    std::array<char, 64> buffer{};
    const int rc = pthread_getname_np(pthread_self(), buffer.data(), buffer.size());
    if (rc != 0) {
        return makeSystemError(std::error_code(rc, std::generic_category()), "pthread_getname_np failed");
    }
    return std::string(buffer.data());
}

Result<void> setCurrentThreadAffinity(u64 cpuMask) {
    if (cpuMask == 0) {
        return makeError(ErrorCode::InvalidArgument, "CPU affinity mask must be non-zero");
    }
#if defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    for (unsigned i = 0; i < 64; ++i) {
        if ((cpuMask & (u64{1} << i)) != 0) {
            CPU_SET(i, &set);
        }
    }
    const int rc = pthread_setaffinity_np(pthread_self(), sizeof(set), &set);
    if (rc != 0) {
        return makeSystemError(std::error_code(rc, std::generic_category()), "pthread_setaffinity_np failed");
    }
    return {};
#else
    (void)cpuMask;
    return makeError(ErrorCode::Unsupported, "CPU affinity pinning is not supported on this platform");
#endif
}

Result<void> setCurrentThreadPriority(ThreadPriority priority) {
    int niceVal = 0;
    switch (priority) {
    case ThreadPriority::Lowest:
        niceVal = 10;
        break;
    case ThreadPriority::BelowNormal:
        niceVal = 5;
        break;
    case ThreadPriority::Normal:
        niceVal = 0;
        break;
    case ThreadPriority::AboveNormal:
        niceVal = -5;
        break;
    case ThreadPriority::Highest:
        niceVal = -10;
        break;
    }
#if defined(__linux__)
    const auto tid = static_cast<id_t>(syscall(SYS_gettid));
    if (setpriority(PRIO_PROCESS, tid, niceVal) != 0) {
        return makeSystemError(std::error_code(errno, std::generic_category()), "setpriority failed");
    }
    return {};
#else
    if (setpriority(PRIO_PROCESS, 0, niceVal) != 0) {
        return makeSystemError(std::error_code(errno, std::generic_category()), "setpriority failed");
    }
    return {};
#endif
}

u64 currentThreadId() noexcept {
#if defined(__linux__)
    return static_cast<u64>(syscall(SYS_gettid));
#elif defined(__APPLE__)
    u64 tid = 0;
    (void)pthread_threadid_np(nullptr, &tid);
    return tid;
#else
    return static_cast<u64>(reinterpret_cast<std::uintptr_t>(pthread_self()));
#endif
}

} // namespace axiontela::threading
