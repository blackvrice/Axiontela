/* 순수 C11 외부 소비자 검증 (Axiontela::C, v1.0.2+) */
#include <axiontela/axiontela_c.h>

#include <stdio.h>
#include <string.h>

int main(void) {
    if (axiontela_c_abi_version() != AXIONTELA_C_ABI_VERSION) {
        fprintf(stderr, "consumer_c_abi: ABI version mismatch\n");
        return 1;
    }
    if (axiontela_version_major() != 1 || axiontela_version_string() == NULL) {
        fprintf(stderr, "consumer_c_abi: invalid version\n");
        return 1;
    }
    if (strcmp(axiontela_error_string(65537), "Unknown") != 0) {
        fprintf(stderr, "consumer_c_abi: out-of-range error_code did not return Unknown\n");
        return 1;
    }
    if (axiontela_crc32("123456789", 9u) != 0xCBF43926u) {
        fprintf(stderr, "consumer_c_abi: CRC32 mismatch\n");
        return 1;
    }
    printf("consumer_c_abi: Axiontela %s (C ABI v%u) OK\n",
           axiontela_version_string(), axiontela_c_abi_version());
    return 0;
}
