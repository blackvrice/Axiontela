#pragma once
// 복구 가능한 실패의 표현 (Base 모듈). docs/API.md "Base".
//
// - 프로그래머 오류(불변식 위반)는 AXIONTELA_ASSERT (Diagnostics) 로.
// - 외부 입력(파일, 네트워크, 콘텐츠)·운영체제 호출의 실패는 Result<T> 로 돌려준다.
// - SDK 코드는 예외를 밖으로 던지지 않는다. 서드파티·표준 라이브러리 예외는 경계에서 잡아 Error 로 바꾼다.
// - 지원하지 않는 기능은 성공처럼 처리하지 않고 ErrorCode::Unsupported 를 돌려준다.
//
// 스레드 안전: 값 타입. 서로 다른 객체는 동시에 써도 된다.
//
//   axiontela::Result<int> parse(std::string_view s) {
//       if (s.empty()) return axiontela::makeError(axiontela::ErrorCode::InvalidArgument, "empty");
//       return 42;
//   }

#include <expected>
#include <string>
#include <string_view>
#include <system_error>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

// ★ 값은 바꾸거나 재사용하지 않는다 — 끝에 추가만 한다 (Sandbox 와이어 형식이 숫자로 싣는다).
enum class ErrorCode : u16 {
    Unknown = 0,
    InvalidArgument,
    NotFound,
    AlreadyExists,
    ParseError,
    ValidationFailed,
    VersionMismatch,
    IoError,
    Unsupported,
    OutOfRange,
    PermissionDenied,
    RateLimited,
    // --- Axiontela 0.1 에서 추가 ---
    Timeout,
    Cancelled,
    OutOfMemory,
    SystemError, // 다른 코드로 옮길 수 없는 운영체제 오류 (Error::systemCode 에 원래 값)
};
// 마지막 값 (외부에서 받은 코드의 범위 검사용). 새 코드는 끝에 붙이고 이것을 바꾼다
inline constexpr ErrorCode kLastErrorCode = ErrorCode::SystemError;

[[nodiscard]] std::string_view errorCodeName(ErrorCode code) noexcept;

struct Error {
    ErrorCode code = ErrorCode::Unknown;
    std::string message; // 사람이 읽는 원인
    std::string context; // 위치: 파일 경로, "line 12" 등. 없으면 빈 문자열
    i32 systemCode = 0;  // 운영체제 오류 번호 (errno · GetLastError). 없으면 0

    // "ParseError: <message> [<context>]"
    [[nodiscard]] std::string describe() const;
};

template <class T>
using Result = std::expected<T, Error>;

// Sandbox foundation 과의 호환 이름. 새 코드는 Result 를 쓴다.
template <class T>
using Expected = Result<T>;

[[nodiscard]] inline std::unexpected<Error> makeError(ErrorCode code, std::string message, std::string context = {}) {
    return std::unexpected<Error>(Error{code, std::move(message), std::move(context), 0});
}

// std::error_code (std::filesystem · <system_error>) 를 ErrorCode 로 옮긴다.
// 알려진 errc 는 해당 코드로, 나머지는 SystemError. 오류가 없으면 Unknown.
[[nodiscard]] ErrorCode errorCodeFrom(std::error_code ec) noexcept;

// 운영체제 오류를 Error 로: code = errorCodeFrom(ec), systemCode = ec.value(), message 끝에 ec.message() 를 붙인다
[[nodiscard]] std::unexpected<Error> makeSystemError(std::error_code ec, std::string message,
                                                     std::string context = {});

} // namespace axiontela
