// POSIX: pthread_setname_np / pthread_getname_np (Linux 는 15 바이트 + NUL 제한, macOS 는 자기 스레드만 설정 가능).
#include <axiontela/threading/Thread.hpp>

#include <pthread.h>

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

} // namespace axiontela::threading
