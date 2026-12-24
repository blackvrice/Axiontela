// POSIX: pthread_setname_np / pthread_getname_np, Linux pthread_setaffinity_np, priority (Linux nice, 그 외 pthread_setschedparam), thread id.
#include <axiontela/threading/Thread.hpp>

#include <pthread.h>
#include <sched.h>
#include <unistd.h>

#if defined(__linux__)
#include <sys/resource.h>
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
#if defined(__linux__)
    // Linux 의 nice 값은 스레드마다 따로다 (tid 로 지정한다)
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
    const auto tid = static_cast<id_t>(syscall(SYS_gettid));
    if (setpriority(PRIO_PROCESS, tid, niceVal) != 0) {
        return makeSystemError(std::error_code(errno, std::generic_category()), "setpriority failed");
    }
    return {};
#else
    // macOS 등: nice 는 프로세스 전체 값이라 쓰지 않는다. 지금 스케줄링 정책의 범위 안에서 이 스레드만 바꾼다.
    int policy = 0;
    sched_param param{};
    if (const int rc = pthread_getschedparam(pthread_self(), &policy, &param); rc != 0) {
        return makeSystemError(std::error_code(rc, std::generic_category()), "pthread_getschedparam failed");
    }
    const int low = sched_get_priority_min(policy);
    const int high = sched_get_priority_max(policy);
    const int middle = (low + high) / 2; // macOS SCHED_OTHER 의 기본값 (15..47 → 31)
    int value = middle;
    switch (priority) {
    case ThreadPriority::Lowest:
        value = low;
        break;
    case ThreadPriority::BelowNormal:
        value = (low + middle) / 2;
        break;
    case ThreadPriority::Normal:
        break;
    case ThreadPriority::AboveNormal:
        value = (middle + high) / 2;
        break;
    case ThreadPriority::Highest:
        value = high;
        break;
    }
    param.sched_priority = value;
    if (const int rc = pthread_setschedparam(pthread_self(), policy, &param); rc != 0) {
        return makeSystemError(std::error_code(rc, std::generic_category()), "pthread_setschedparam failed");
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
