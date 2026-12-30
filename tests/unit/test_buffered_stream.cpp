// Axiontela v0.4.0 단위 테스트: BufferedReader / BufferedWriter
#include <doctest/doctest.h>

#include <cstring>
#include <string>
#include <vector>

#include <axiontela/io/BufferedStream.hpp>

TEST_SUITE("io") {

    TEST_CASE("BufferedReader: readExact and readLine across small buffer boundaries") {
        const std::string data = "alpha\r\nbeta\ngamma";
        axiontela::usize offset = 0;
        axiontela::BufferedReader reader(
            [&](std::span<std::byte> dst) -> axiontela::Result<axiontela::usize> {
                const axiontela::usize remain = data.size() - offset;
                const axiontela::usize n = std::min(remain, dst.size());
                if (n > 0) {
                    std::memcpy(dst.data(), data.data() + offset, n);
                    offset += n;
                }
                return n;
            },
            4); // 4바이트 아주 작은 내부 버퍼로 경계 분할 검증

        std::string line;
        auto r1 = reader.readLine(line);
        REQUIRE(r1.has_value());
        CHECK(*r1 == true);
        CHECK(line == "alpha");

        auto r2 = reader.readLine(line);
        REQUIRE(r2.has_value());
        CHECK(*r2 == true);
        CHECK(line == "beta");

        auto r3 = reader.readLine(line);
        REQUIRE(r3.has_value());
        CHECK(*r3 == true);
        CHECK(line == "gamma");

        auto r4 = reader.readLine(line);
        REQUIRE(r4.has_value());
        CHECK(*r4 == false);
    }

    TEST_CASE("BufferedWriter: batches small writes and flushes on demand/destruction") {
        std::string out;
        int sinkCalls = 0;
        {
            axiontela::BufferedWriter writer(
                [&](std::span<const std::byte> src) -> axiontela::Result<void> {
                    ++sinkCalls;
                    out.append(reinterpret_cast<const char*>(src.data()), src.size());
                    return {};
                },
                8);

            const std::string a = "abc";
            const std::string b = "def";
            CHECK(writer.write(std::as_bytes(std::span<const char>(a))).has_value());
            CHECK(writer.write(std::as_bytes(std::span<const char>(b))).has_value());
            CHECK(sinkCalls == 0);
            CHECK(writer.bufferedBytes() == 6);

            const std::string c = "1234"; // 6 + 4 > 8 -> flush(6), buffer(4)
            CHECK(writer.write(std::as_bytes(std::span<const char>(c))).has_value());
            CHECK(sinkCalls == 1);
            CHECK(out == "abcdef");
            CHECK(writer.flush().has_value());
        }
        CHECK(sinkCalls == 2);
        CHECK(out == "abcdef1234");
    }

} // TEST_SUITE
