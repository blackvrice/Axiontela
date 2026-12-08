#include <axiontela/base/Error.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

std::string_view errorCodeName(ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::Unknown:
        return "Unknown";
    case ErrorCode::InvalidArgument:
        return "InvalidArgument";
    case ErrorCode::NotFound:
        return "NotFound";
    case ErrorCode::AlreadyExists:
        return "AlreadyExists";
    case ErrorCode::ParseError:
        return "ParseError";
    case ErrorCode::ValidationFailed:
        return "ValidationFailed";
    case ErrorCode::VersionMismatch:
        return "VersionMismatch";
    case ErrorCode::IoError:
        return "IoError";
    case ErrorCode::Unsupported:
        return "Unsupported";
    case ErrorCode::OutOfRange:
        return "OutOfRange";
    case ErrorCode::PermissionDenied:
        return "PermissionDenied";
    case ErrorCode::RateLimited:
        return "RateLimited";
    case ErrorCode::Timeout:
        return "Timeout";
    case ErrorCode::Cancelled:
        return "Cancelled";
    case ErrorCode::OutOfMemory:
        return "OutOfMemory";
    case ErrorCode::SystemError:
        return "SystemError";
    }
    return "Unknown";
}

std::string Error::describe() const {
    std::string out{errorCodeName(code)};
    out += ": ";
    out += message;
    if (!context.empty()) {
        out += " [";
        out += context;
        out += ']';
    }
    return out;
}

} // namespace axiontela

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

ErrorCode errorCodeFrom(std::error_code ec) noexcept {
    if (!ec) {
        return ErrorCode::Unknown;
    }
    const std::error_condition cond = ec.default_error_condition();
    if (cond.category() != std::generic_category()) {
        return ErrorCode::SystemError;
    }
    // ENOTSUP 와 EOPNOTSUPP 는 Linux 에서 같은 값이다 — switch 의 중복 case 를 피해 먼저 본다
    if (cond == std::errc::operation_not_supported) {
        return ErrorCode::Unsupported;
    }
    switch (static_cast<std::errc>(cond.value())) {
    case std::errc::no_such_file_or_directory:
    case std::errc::no_such_device:
    case std::errc::no_such_process:
        return ErrorCode::NotFound;
    case std::errc::file_exists:
        return ErrorCode::AlreadyExists;
    case std::errc::permission_denied:
    case std::errc::operation_not_permitted:
    case std::errc::read_only_file_system:
        return ErrorCode::PermissionDenied;
    case std::errc::invalid_argument:
    case std::errc::filename_too_long:
    case std::errc::not_a_directory:
    case std::errc::is_a_directory:
        return ErrorCode::InvalidArgument;
    case std::errc::not_enough_memory:
        return ErrorCode::OutOfMemory;
    case std::errc::timed_out:
        return ErrorCode::Timeout;
    case std::errc::operation_canceled:
        return ErrorCode::Cancelled;
    case std::errc::function_not_supported:
    case std::errc::not_supported:
        return ErrorCode::Unsupported;
    case std::errc::io_error:
    case std::errc::no_space_on_device:
    case std::errc::directory_not_empty:
    case std::errc::device_or_resource_busy:
    case std::errc::too_many_files_open:
        return ErrorCode::IoError;
    default:
        return ErrorCode::SystemError;
    }
}

std::unexpected<Error> makeSystemError(std::error_code ec, std::string message, std::string context) {
    if (ec) {
        message += ": ";
        message += ec.message();
    }
    return std::unexpected<Error>(Error{errorCodeFrom(ec), std::move(message), std::move(context), ec.value()});
}

} // namespace axiontela
