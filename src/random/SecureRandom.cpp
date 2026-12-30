// OS CSPRNG 구현 (Random 모듈, v0.4.0).
#include <axiontela/random/SecureRandom.hpp>

#include <cstring>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
#include <stdlib.h>
#elif defined(__linux__)
#include <cerrno>
#include <sys/random.h>
#endif

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

Result<void> fillSecureBytes(std::span<std::byte> out) {
    if (out.empty()) {
        return {};
    }

#if defined(_WIN32)
    usize offset = 0;
    while (offset < out.size()) {
        const usize remain = out.size() - offset;
        const ULONG chunk = remain > 0x7FFF'FFFFu ? 0x7FFF'FFFFu : static_cast<ULONG>(remain);
        const NTSTATUS st = BCryptGenRandom(
            nullptr,
            reinterpret_cast<PUCHAR>(out.data() + offset),
            chunk,
            BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        if (st < 0) {
            return std::unexpected(Error{ErrorCode::IoError, "BCryptGenRandom failed"});
        }
        offset += chunk;
    }
    return {};
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
    arc4random_buf(out.data(), out.size());
    return {};
#elif defined(__linux__)
    usize offset = 0;
    while (offset < out.size()) {
        const ssize_t n = ::getrandom(out.data() + offset, out.size() - offset, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return std::unexpected(Error{ErrorCode::IoError, "getrandom failed"});
        }
        offset += static_cast<usize>(n);
    }
    return {};
#else
    return std::unexpected(Error{ErrorCode::Unsupported, "OS CSPRNG not available on this platform"});
#endif
}

Result<u64> secureU64() {
    std::byte buf[sizeof(u64)]{};
    auto r = fillSecureBytes(buf);
    if (!r) {
        return std::unexpected(r.error());
    }
    u64 val = 0;
    std::memcpy(&val, buf, sizeof(val));
    return val;
}

Result<u32> secureU32() {
    std::byte buf[sizeof(u32)]{};
    auto r = fillSecureBytes(buf);
    if (!r) {
        return std::unexpected(r.error());
    }
    u32 val = 0;
    std::memcpy(&val, buf, sizeof(val));
    return val;
}

} // namespace axiontela
