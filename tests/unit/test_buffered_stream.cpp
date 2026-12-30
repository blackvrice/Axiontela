// Axiontela v0.4.0 단위 테스트: BufferedReader / BufferedWriter
#include <doctest/doctest.h>

#include <cstring>
#include <memory>
#include <stdexcept>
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

    TEST_CASE("BufferedReader v1.0.2 regression: empty source, CRLF maxBytes, boundary, invalid length, callback exception") {
        // 1. 빈 SourceFn -> read / readExact / readLine 모두 InvalidArgument (bad_function_call 없음)
        {
            axiontela::BufferedReader reader({});
            std::byte buf[4]{};
            auto r1 = reader.read(buf);
            REQUIRE_FALSE(r1.has_value());
            CHECK(r1.error().code == axiontela::ErrorCode::InvalidArgument);

            auto r2 = reader.readExact(buf);
            REQUIRE_FALSE(r2.has_value());
            CHECK(r2.error().code == axiontela::ErrorCode::InvalidArgument);

            std::string line;
            auto r3 = reader.readLine(line);
            REQUIRE_FALSE(r3.has_value());
            CHECK(r3.error().code == axiontela::ErrorCode::InvalidArgument);
        }

        // 2. LF vs CRLF maxBytes 일치 (본문 길이 기준, 개행 제외) + bufferCapacity = 1 + 빈 줄 + maxBytes = 0
        auto makeReader = [](const std::string& data, axiontela::usize cap) {
            auto off = std::make_shared<axiontela::usize>(0);
            return axiontela::BufferedReader(
                [data, off](std::span<std::byte> dst) -> axiontela::Result<axiontela::usize> {
                    const axiontela::usize remain = data.size() - *off;
                    const axiontela::usize n = std::min(remain, dst.size());
                    if (n > 0) {
                        std::memcpy(dst.data(), data.data() + *off, n);
                        *off += n;
                    }
                    return n;
                },
                cap);
        };

        {
            auto rLf = makeReader("abc\n", 1);
            std::string line;
            auto res = rLf.readLine(line, 3);
            REQUIRE(res.has_value());
            CHECK(*res == true);
            CHECK(line == "abc");
        }
        {
            // 핵심 회귀: "abc\r\n" + maxBytes=3, bufferCapacity=1 (CR과 LF가 버퍼 경계에서 분리됨)
            auto rCrlf = makeReader("abc\r\n", 1);
            std::string line;
            auto res = rCrlf.readLine(line, 3);
            REQUIRE(res.has_value());
            CHECK(*res == true);
            CHECK(line == "abc");
        }
        {
            // maxBytes = 0: 빈 줄(LF / CRLF)은 성공, 비어있지 않은 줄은 OutOfRange
            auto rEmpty = makeReader("\r\n\nx", 1);
            std::string line;
            auto r1 = rEmpty.readLine(line, 0);
            REQUIRE(r1.has_value());
            CHECK(*r1 == true);
            CHECK(line.empty());

            auto r2 = rEmpty.readLine(line, 0);
            REQUIRE(r2.has_value());
            CHECK(*r2 == true);
            CHECK(line.empty());

            auto r3 = rEmpty.readLine(line, 0);
            REQUIRE_FALSE(r3.has_value());
            CHECK(r3.error().code == axiontela::ErrorCode::OutOfRange);
        }
        {
            // maxBytes + 1 초과
            auto rOver = makeReader("abcd\r\n", 2);
            std::string line;
            auto res = rOver.readLine(line, 3);
            REQUIRE_FALSE(res.has_value());
            CHECK(res.error().code == axiontela::ErrorCode::OutOfRange);
        }
        {
            // 단독 '\r'이 본문 문자로 포함된 경우 길이 계산 및 보존
            auto rCrBody = makeReader("a\rb\n", 1);
            std::string line;
            auto res = rCrBody.readLine(line, 3);
            REQUIRE(res.has_value());
            CHECK(*res == true);
            CHECK(line == "a\rb");
        }

        // 3. 잘못된 읽기 길이(> dst.size()) 반환 SourceFn 거부
        {
            axiontela::BufferedReader badReader(
                [](std::span<std::byte> dst) -> axiontela::Result<axiontela::usize> {
                    return dst.size() + 10u;
                },
                4);
            std::byte out[4]{};
            auto res = badReader.read(out);
            REQUIRE_FALSE(res.has_value());
            CHECK(res.error().code == axiontela::ErrorCode::IoError);
        }

        // 4. 예외를 던지는 SourceFn -> Result<Error>로 안전하게 변환
        {
            axiontela::BufferedReader throwingReader(
                [](std::span<std::byte>) -> axiontela::Result<axiontela::usize> {
                    throw std::runtime_error("boom");
                },
                4);
            std::string line;
            auto res = throwingReader.readLine(line);
            REQUIRE_FALSE(res.has_value());
            CHECK(res.error().code == axiontela::ErrorCode::IoError);
        }
    }

} // TEST_SUITE
