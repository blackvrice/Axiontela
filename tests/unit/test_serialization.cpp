#include <doctest/doctest.h>

#include <vector>

#include <axiontela/serialization/ByteStream.hpp>

using namespace axiontela;

TEST_SUITE("serialization") {

    TEST_CASE("byte stream: frozen LEB128 and little-endian encodings") {
        // ★ 동결: Sandbox 와이어 · 세이브와 바이트 단위로 같아야 한다
        std::vector<u8> buf;
        ByteWriter w(buf);
        w.varU(300);
        w.varI(-1);
        w.fixed32(0x01020304u);
        CHECK(buf == std::vector<u8>{0xAC, 0x02, 0x01, 0x04, 0x03, 0x02, 0x01});
    }

    TEST_CASE("byte stream: round trip of every primitive") {
        std::vector<u8> buf;
        ByteWriter w(buf);
        w.u8v(7);
        w.varU(0xFFFF'FFFF'FFFF'FFFFull);
        w.varI(-123456789);
        w.fixed64(0x1122334455667788ull);
        w.f32le(1.5f);
        w.f64le(-0.25);
        w.string("한글");
        ByteReader r(buf);
        CHECK(r.u8v() == 7);
        CHECK(r.varU() == 0xFFFF'FFFF'FFFF'FFFFull);
        CHECK(r.varI() == -123456789);
        CHECK(r.fixed64() == 0x1122334455667788ull);
        CHECK(r.f32le() == 1.5f);
        CHECK(r.f64le() == -0.25);
        CHECK(r.string() == "한글");
        CHECK(r.atEnd());
    }

    TEST_CASE("byte stream: reading past the end sets the error flag") {
        const std::vector<u8> buf{0x80, 0x80}; // 끝나지 않은 varint
        ByteReader r(buf);
        CHECK(r.varU() == 0);
        CHECK(r.error());
        CHECK_FALSE(r.atEnd());
        CHECK(r.u8v() == 0);
    }

    TEST_CASE("byte stream: overlong varint is rejected") {
        const std::vector<u8> buf(11, 0xFF);
        ByteReader r(buf);
        (void)r.varU();
        CHECK(r.error());
    }

} // TEST_SUITE
