#pragma once
// 정렬 · 정렬 할당 도구 (Memory 모듈). 스레드 안전: 순수 함수 및 스레드 안전 전역 할당기.
//
//   usize aligned = axiontela::alignUp(13, 16);        // 16
//   void* p = axiontela::alignedAlloc(256, 64);        // 64 바이트 정렬, 실패 시 nullptr
//   axiontela::alignedFree(p, 64);

#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

[[nodiscard]] constexpr bool isPowerOfTwo(usize v) noexcept {
    return v != 0 && (v & (v - 1)) == 0;
}

// alignment 는 2 의 거듭제곱이어야 하며, value <= SIZE_MAX - (alignment - 1) 이어야 한다.
[[nodiscard]] constexpr usize alignUp(usize value, usize alignment) noexcept {
    return (value + alignment - 1) & ~(alignment - 1);
}

// alignment 는 2 의 거듭제곱이어야 한다.
[[nodiscard]] constexpr usize alignDown(usize value, usize alignment) noexcept {
    return value & ~(alignment - 1);
}

// value 를 alignment 배수로 올리기 위해 필요한 패딩 바이트 수.
[[nodiscard]] constexpr usize alignOffset(usize value, usize alignment) noexcept {
    return (alignment - (value & (alignment - 1))) & (alignment - 1);
}

[[nodiscard]] inline bool isAligned(const void* p, usize alignment) noexcept {
    return isPowerOfTwo(alignment) && (reinterpret_cast<std::uintptr_t>(p) & (alignment - 1)) == 0;
}

// alignment (2 의 거듭제곱) 로 정렬된 메모리 할당. 실패하거나 인자가 잘못되면 nullptr (예외 없음).
[[nodiscard]] inline void* alignedAlloc(usize bytes, usize alignment) noexcept {
    if (!isPowerOfTwo(alignment)) {
        return nullptr;
    }
    if (bytes == 0) {
        bytes = 1;
    }
    if (bytes > std::numeric_limits<usize>::max() - alignment) {
        return nullptr;
    }
    return ::operator new(bytes, std::align_val_t{alignment}, std::nothrow);
}

// alignedAlloc 으로 할당한 메모리를 해제한다. p == nullptr 이면 아무 것도 하지 않는다.
inline void alignedFree(void* p, usize alignment) noexcept {
    if (p != nullptr && isPowerOfTwo(alignment)) {
        ::operator delete(p, std::align_val_t{alignment});
    }
}

} // namespace axiontela
