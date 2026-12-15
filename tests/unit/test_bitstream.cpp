#include <doctest/doctest.h>

#include <vector>

#include <axiontela/serialization/BitStream.hpp>

using namespace axiontela;

TEST_CASE("bit layout is LSB-first and stable") {
    std::vector<u8> buf;
    {
        BitWriter w(buf);
        w.write(0b101, 3);
        w.writeBool(true);
        w.write(0xABC, 12);
    }
    // bits: 101 | 1 | 0xABC → byte0 = 1101 + low 4 of 0xABC(1100) → 0xCD, byte1 = 0xAB
    REQUIRE(buf.size() == 2);
    CHECK(buf[0] == 0xCD);
    CHECK(buf[1] == 0xAB);
}

TEST_CASE("round trip of mixed widths") {
    std::vector<u8> buf;
    BitWriter w(buf);
    w.write(5, 3);
    w.writeBool(false);
    w.write(1000, 10);
    w.writeSigned(-17, 7);
    w.write(0xFFFFFFFFFFFFFFFFull, 64);
    w.write(0, 0);
    w.flush();
    CHECK(w.bitsWritten() == 88); // 3+1+10+7+64 = 85 → 바이트 경계 88
    CHECK(buf.size() == 11);

    BitReader r(buf);
    CHECK(r.read(3) == 5);
    CHECK_FALSE(r.readBool());
    CHECK(r.read(10) == 1000);
    CHECK(r.readSigned(7) == -17);
    CHECK(r.read(64) == 0xFFFFFFFFFFFFFFFFull);
    CHECK_FALSE(r.error());
    CHECK(r.bitsRemaining() == 3);
}

TEST_CASE("alignToByte") {
    std::vector<u8> buf;
    BitWriter w(buf);
    w.write(1, 1);
    w.alignToByte();
    w.write(0x7F, 8);
    w.flush();
    REQUIRE(buf.size() == 2);
    BitReader r(buf);
    CHECK(r.read(1) == 1);
    r.alignToByte();
    CHECK(r.read(8) == 0x7F);
}

TEST_CASE("reading past the end sets the error flag") {
    const std::vector<u8> buf{0xFF};
    BitReader r(buf);
    CHECK(r.read(6) == 0x3F);
    CHECK(r.read(3) == 0);
    CHECK(r.error());
    CHECK(r.read(1) == 0); // 오류 뒤에는 0
}

TEST_CASE("too many bits is an error") {
    std::vector<u8> buf;
    BitWriter w(buf);
    w.write(1, 65);
    CHECK(w.error());
    // 오류 상태가 된 뒤에는 추가 쓰기 · 정렬이 버퍼를 바꾸지 않아야 한다
    w.write(0xFF, 8);
    w.alignToByte();
    CHECK(buf.empty());

    const std::vector<u8> data(16, 0);
    BitReader r(data);
    CHECK(r.read(65) == 0);
    CHECK(r.error());
    const u64 posAfterError = r.position();
    r.alignToByte();
    CHECK(r.position() == posAfterError);
}
