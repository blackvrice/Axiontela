#pragma once
// OS 암호학적 안전 난수(CSPRNG) 래퍼 (Random 모듈, v0.4.0).
// 동결된 결정론 난수(CounterRng)와 완전히 분리되며, 토큰·세션 ID·솔트 생성 등에 사용한다.
// Windows: BCryptGenRandom, macOS/BSD: arc4random_buf, Linux: getrandom(2).

#include <cstddef>
#include <span>

#include <axiontela/base/Error.hpp>
#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

/// OS CSPRNG로 out 버퍼 전체를 암호학적으로 안전한 난수 바이트로 채운다.
[[nodiscard]] Result<void> fillSecureBytes(std::span<std::byte> out);

/// 암호학적으로 안전한 64비트 부호 없는 정수를 생성한다.
[[nodiscard]] Result<u64> secureU64();

/// 암호학적으로 안전한 32비트 부호 없는 정수를 생성한다.
[[nodiscard]] Result<u32> secureU32();

} // namespace axiontela
