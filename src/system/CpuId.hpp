#pragma once
// x86 · x64 CPUID 로 vendor · brand 를 읽는다 (모든 운영체제 공통). 다른 아키텍처에서는 false.

#include <array>
#include <cstring>
#include <string>

#include <axiontela/base/Types.hpp>

#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <intrin.h>
#define AXIONTELA_HAS_CPUID 1
#elif (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
#include <cpuid.h>
#define AXIONTELA_HAS_CPUID 1
#else
#define AXIONTELA_HAS_CPUID 0
#endif

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::system::detail {

#if AXIONTELA_HAS_CPUID
inline std::array<u32, 4> cpuid(u32 leaf) noexcept {
    std::array<u32, 4> r{};
#if defined(_MSC_VER)
    int regs[4] = {};
    __cpuid(regs, static_cast<int>(leaf));
    for (usize i = 0; i < 4; ++i) {
        r[i] = static_cast<u32>(regs[i]);
    }
#else
    __cpuid(leaf, r[0], r[1], r[2], r[3]);
#endif
    return r;
}
#endif

inline std::string trimmed(std::string s) {
    const auto first = s.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\n\r");
    return s.substr(first, last - first + 1);
}

// vendor · brand 를 채울 수 있으면 true
inline bool readCpuid(std::string& vendor, std::string& brand) {
#if AXIONTELA_HAS_CPUID
    const auto v = cpuid(0);
    char vendorText[13] = {};
    std::memcpy(vendorText + 0, &v[1], 4); // EBX
    std::memcpy(vendorText + 4, &v[3], 4); // EDX
    std::memcpy(vendorText + 8, &v[2], 4); // ECX
    vendor = vendorText;

    const auto ext = cpuid(0x80000000u);
    if (ext[0] >= 0x80000004u) {
        char brandText[49] = {};
        for (u32 i = 0; i < 3; ++i) {
            const auto part = cpuid(0x80000002u + i);
            std::memcpy(brandText + i * 16, part.data(), 16);
        }
        brand = trimmed(brandText);
    }
    return true;
#else
    (void)vendor;
    (void)brand;
    return false;
#endif
}

} // namespace axiontela::system::detail
