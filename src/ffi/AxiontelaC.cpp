// Axiontela C11 ABI 구현 (v0.6.0).
// 모든 공개 C 함수는 예외가 C 경계를 넘지 않도록 noexcept / try-catch로 보호한다.

#include <axiontela/axiontela_c.h>

#include <cstring>
#include <span>
#include <string>

#include <axiontela/base/Error.hpp>
#include <axiontela/base/Version.hpp>
#include <axiontela/diagnostics/Log.hpp>
#include <axiontela/memory/Alignment.hpp>
#include <axiontela/utility/Crc32.hpp>
#include <axiontela/utility/Fnv1a.hpp>
#include <axiontela/utility/Uuid.hpp>

extern "C" {

uint32_t axiontela_c_abi_version(void) {
    return AXIONTELA_C_ABI_VERSION;
}

int32_t axiontela_version_major(void) {
    return AXIONTELA_VERSION_MAJOR;
}

int32_t axiontela_version_minor(void) {
    return AXIONTELA_VERSION_MINOR;
}

int32_t axiontela_version_patch(void) {
    return AXIONTELA_VERSION_PATCH;
}

const char* axiontela_version_string(void) {
    return AXIONTELA_VERSION_STRING;
}

const char* axiontela_error_string(int32_t error_code) {
    if (error_code < 0 || error_code > static_cast<int32_t>(axiontela::kLastErrorCode)) {
        return "Unknown";
    }
    const auto sv = axiontela::errorCodeName(static_cast<axiontela::ErrorCode>(error_code));
    return sv.data();
}

void* axiontela_alloc(size_t size, size_t alignment) {
    try {
        if (size == 0) {
            return nullptr;
        }
        const size_t align = alignment == 0 ? alignof(std::max_align_t) : alignment;
        if (!axiontela::isPowerOfTwo(align)) {
            return nullptr;
        }
        return axiontela::alignedAlloc(size, align);
    } catch (...) {
        return nullptr;
    }
}

void axiontela_free(void* ptr, size_t alignment) {
    if (!ptr) {
        return;
    }
    try {
        const size_t align = alignment == 0 ? alignof(std::max_align_t) : alignment;
        if (!axiontela::isPowerOfTwo(align)) {
            return;
        }
        axiontela::alignedFree(ptr, align);
    } catch (...) {
    }
}

uint64_t axiontela_fnv1a64(const void* data, size_t length) {
    if (!data && length > 0) {
        return 0;
    }
    return axiontela::fnv1a64(std::string_view(static_cast<const char*>(data), length));
}

uint32_t axiontela_crc32(const void* data, size_t length) {
    if (!data && length > 0) {
        return 0;
    }
    return axiontela::crc32(std::span<const std::byte>(static_cast<const std::byte*>(data), length));
}

uint32_t axiontela_crc32c(const void* data, size_t length) {
    if (!data && length > 0) {
        return 0;
    }
    return axiontela::crc32c(std::span<const std::byte>(static_cast<const std::byte*>(data), length));
}

int32_t axiontela_uuid_v4(char* out_buf, size_t out_buf_size) {
    if (!out_buf || out_buf_size < 37u) {
        return -1;
    }
    try {
        const std::string s = axiontela::Uuid::generateV4().toString();
        if (s.size() >= out_buf_size) {
            return -1;
        }
        std::memcpy(out_buf, s.data(), s.size() + 1u);
        return 0;
    } catch (...) {
        return -1;
    }
}

void axiontela_set_log_callback(axiontela_log_callback_fn fn, void* user_data) {
    try {
        if (!fn) {
            axiontela::log::setSink(nullptr);
            return;
        }
        axiontela::log::setSink([fn, user_data](axiontela::log::Level lv,
                                                std::string_view cat,
                                                std::string_view msg) {
            std::string catStr(cat);
            std::string msgStr(msg);
            fn(static_cast<uint8_t>(lv), catStr.c_str(), msgStr.c_str(), user_data);
        });
    } catch (...) {
    }
}

void axiontela_log_write(uint8_t level, const char* category, const char* message) {
    if (level > static_cast<uint8_t>(axiontela::log::Level::Off)) {
        return;
    }
    try {
        axiontela::log::write(
            static_cast<axiontela::log::Level>(level),
            category ? std::string_view(category) : std::string_view("c_api"),
            message ? std::string_view(message) : std::string_view(""));
    } catch (...) {
    }
}

} // extern "C"
