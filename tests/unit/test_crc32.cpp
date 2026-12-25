#include <doctest/doctest.h>

#include <axiontela/utility/Crc32.hpp>

using namespace axiontela;

TEST_CASE("Crc32: standard check values for IEEE 802.3 and Castagnoli") {
    // 표준 테스트 벡터 "123456789"
    CHECK(crc32("123456789") == 0xCBF43926u);
    CHECK(crc32c("123456789") == 0xE3069283u);

    // 스트리밍 분할 업데이트 일치 검증
    Crc32 s1;
    s1.update("1234");
    s1.update("56789");
    CHECK(s1.value() == 0xCBF43926u);

    Crc32c s2;
    s2.update("123");
    s2.update("456");
    s2.update("789");
    CHECK(s2.value() == 0xE3069283u);
    s2.reset();
    CHECK(s2.value() == 0u);
}
