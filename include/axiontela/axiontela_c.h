#ifndef AXIONTELA_C_H
#define AXIONTELA_C_H
/*
 * Axiontela C11 ABI 공개 헤더 (v0.6.0+).
 * 순수 C11 환경 및 FFI(C#, Python, Rust, Nova)에서 Axiontela의 버전·에러·메모리·해시·UUID·로깅 기능을 사용한다.
 */

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#  if defined(AXIONTELA_C_BUILDING_DLL)
#    define AXIONTELA_C_API __declspec(dllexport)
#  elif defined(AXIONTELA_C_STATIC)
#    define AXIONTELA_C_API
#  else
#    define AXIONTELA_C_API __declspec(dllimport)
#  endif
#else
#  define AXIONTELA_C_API __attribute__((visibility("default")))
#endif

#define AXIONTELA_C_ABI_VERSION 1u

#ifdef __cplusplus
extern "C" {
#endif

/* --- 버전 및 ABI 쿼리 --- */
AXIONTELA_C_API uint32_t axiontela_c_abi_version(void);
AXIONTELA_C_API int32_t axiontela_version_major(void);
AXIONTELA_C_API int32_t axiontela_version_minor(void);
AXIONTELA_C_API int32_t axiontela_version_patch(void);
AXIONTELA_C_API const char* axiontela_version_string(void);

/* --- 에러 코드 문자열 --- */
AXIONTELA_C_API const char* axiontela_error_string(int32_t error_code);

/* --- 정렬 메모리 할당/해제 브리지 (크로스-DLL 힙 안전성) --- */
AXIONTELA_C_API void* axiontela_alloc(size_t size, size_t alignment);
AXIONTELA_C_API void axiontela_free(void* ptr, size_t alignment);

/* --- 결정론 해시 및 체크섬 --- */
AXIONTELA_C_API uint64_t axiontela_fnv1a64(const void* data, size_t length);
AXIONTELA_C_API uint32_t axiontela_crc32(const void* data, size_t length);
AXIONTELA_C_API uint32_t axiontela_crc32c(const void* data, size_t length);

/* --- UUID v4 생성 (out_buf는 최소 37바이트: 36자 + NUL). 성공 시 0, 실패 시 -1 --- */
AXIONTELA_C_API int32_t axiontela_uuid_v4(char* out_buf, size_t out_buf_size);

/* --- 로깅 콜백 등록 --- */
typedef void (*axiontela_log_callback_fn)(uint8_t level, const char* category, const char* message, void* user_data);
AXIONTELA_C_API void axiontela_set_log_callback(axiontela_log_callback_fn fn, void* user_data);
AXIONTELA_C_API void axiontela_log_write(uint8_t level, const char* category, const char* message);

#ifdef __cplusplus
}
#endif

#endif /* AXIONTELA_C_H */
