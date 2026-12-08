#pragma once
// 정렬 도구 (Memory 모듈). 스레드 안전: 순수 함수.

#include <cstdint>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

[[nodiscard]] constexpr bool isPowerOfTwo(usize v) noexcept {
    return v != 0 && (v & (v - 1)) == 0;
}
// alignment 는 2 의 거듭제곱
[[nodiscard]] constexpr usize alignUp(usize value, usize alignment) noexcept {
    return (value + alignment - 1) & ~(alignment - 1);
}
[[nodiscard]] inline bool isAligned(const void* p, usize alignment) noexcept {
    return (reinterpret_cast<std::uintptr_t>(p) & (alignment - 1)) == 0;
}

} // namespace axiontela
