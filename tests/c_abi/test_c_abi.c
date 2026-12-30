/* Axiontela v0.6.0 순수 C11 ABI 검증 테스트 */
#include <axiontela/axiontela_c.h>

#include <limits.h>
#include <stdio.h>
#include <string.h>

static int g_log_called = 0;

static void on_log(uint8_t level, const char* category, const char* message, void* user_data) {
    (void)level;
    int* counter = (int*)user_data;
    if (category && message && strcmp(category, "c11") == 0) {
        (*counter)++;
        g_log_called++;
    }
}

int main(void) {
    if (axiontela_c_abi_version() != AXIONTELA_C_ABI_VERSION) {
        fprintf(stderr, "ABI version mismatch\n");
        return 1;
    }
    if (axiontela_version_major() < 0 || axiontela_version_string() == NULL) {
        fprintf(stderr, "Invalid version\n");
        return 1;
    }
    if (axiontela_error_string(0) == NULL) {
        fprintf(stderr, "Invalid error string\n");
        return 1;
    }

    /* v1.0.2 회귀: 범위 밖 ErrorCode는 반드시 "Unknown" 반환 (u16 truncation 방지) */
    {
        const int32_t bad_codes[] = {-1, INT32_MIN, 16, 65535, 65536, 65537, INT32_MAX};
        for (size_t i = 0; i < sizeof(bad_codes) / sizeof(bad_codes[0]); ++i) {
            const char* s = axiontela_error_string(bad_codes[i]);
            if (!s || strcmp(s, "Unknown") != 0) {
                fprintf(stderr, "Error string out-of-range failed for %d: got '%s'\n", bad_codes[i], s ? s : "(null)");
                return 1;
            }
        }
        /* 등록된 모든 ErrorCode (0..15)는 NULL이 아니어야 하며, 1..15는 Unknown이 아니어야 함 */
        if (strcmp(axiontela_error_string(0), "Unknown") != 0) {
            fprintf(stderr, "ErrorCode 0 must be Unknown\n");
            return 1;
        }
        for (int32_t code = 1; code <= 15; ++code) {
            const char* s = axiontela_error_string(code);
            if (!s || strcmp(s, "Unknown") == 0) {
                fprintf(stderr, "Valid ErrorCode %d returned Unknown\n", code);
                return 1;
            }
        }
    }

    /* 유효하지 않은 alignment (2의 거듭제곱 아님) 및 size=0 처리 */
    if (axiontela_alloc(64u, 3u) != NULL || axiontela_alloc(64u, 5u) != NULL || axiontela_alloc(0u, 16u) != NULL) {
        fprintf(stderr, "Invalid alloc parameters should return NULL\n");
        return 1;
    }
    axiontela_free(NULL, 16u);
    axiontela_free(NULL, 3u);

    /* 버퍼 크기 부족한 UUID 호출 및 NULL 포인터 */
    {
        char small_buf[10];
        if (axiontela_uuid_v4(NULL, 64u) == 0 || axiontela_uuid_v4(small_buf, sizeof(small_buf)) == 0) {
            fprintf(stderr, "Invalid uuid_v4 args should fail\n");
            return 1;
        }
    }

    /* 잘못된 로그 레벨(범위 밖) 안전 무시 확인 */
    axiontela_log_write(255u, "c11", "out-of-range level should not crash");

    /* 정렬 메모리 할당/해제 */
    void* mem = axiontela_alloc(256u, 64u);
    if (!mem || (((uintptr_t)mem) & 63u) != 0u) {
        fprintf(stderr, "Aligned alloc failed\n");
        return 1;
    }
    memset(mem, 0x5A, 256u);
    axiontela_free(mem, 64u);

    /* 해시 / 체크섬 */
    const char* sample = "123456789";
    if (axiontela_crc32(sample, 9u) != 0xCBF43926u) {
        fprintf(stderr, "CRC-32 mismatch\n");
        return 1;
    }
    if (axiontela_crc32c(sample, 9u) != 0xE3069283u) {
        fprintf(stderr, "CRC-32C mismatch\n");
        return 1;
    }
    if (axiontela_fnv1a64("axiontela", 9u) == 0u) {
        fprintf(stderr, "FNV-1a returned 0\n");
        return 1;
    }

    /* UUID v4 */
    char uuid[37];
    if (axiontela_uuid_v4(uuid, sizeof(uuid)) != 0 || strlen(uuid) != 36u || uuid[14] != '4') {
        fprintf(stderr, "UUID v4 failed: %s\n", uuid);
        return 1;
    }

    /* 로그 콜백 */
    int local_count = 0;
    axiontela_set_log_callback(on_log, &local_count);
    axiontela_log_write(2u, "c11", "hello from C11");
    axiontela_set_log_callback(NULL, NULL);
    if (local_count != 1 || g_log_called != 1) {
        fprintf(stderr, "Log callback failed\n");
        return 1;
    }

    printf("PASS Axiontela C11 ABI (%s, uuid=%s)\n", axiontela_version_string(), uuid);
    return 0;
}
