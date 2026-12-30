#include <doctest/doctest.h>

#include <axiontela/io/MemoryStream.hpp>

#include <array>
#include <limits>
#include <string>

using namespace axiontela;

TEST_CASE("MemoryStream: MemoryWriter, MemoryReader, seek, and BufferedWriter") {
    MemoryWriter writer;
    const std::string hello = "Axiontela-0.3.2";
    const auto written = writer.write({reinterpret_cast<const std::byte*>(hello.data()), hello.size()});
    CHECK(written == hello.size());
    CHECK(writer.size() == hello.size());
    CHECK(writer.tell() == hello.size());

    // seek 후 덮어쓰기
    REQUIRE(writer.seek(0, SeekOrigin::Begin).has_value());
    const std::string tag = "AX";
    (void)writer.write({reinterpret_cast<const std::byte*>(tag.data()), tag.size()});

    const auto buf = writer.takeBytes();
    MemoryReader reader(buf);
    std::array<std::byte, 2> head{};
    REQUIRE(reader.readExact(head).has_value());
    CHECK(std::string(reinterpret_cast<const char*>(head.data()), 2) == "AX");
    REQUIRE(reader.seek(-5, SeekOrigin::End).has_value());
    std::array<std::byte, 5> tail{};
    REQUIRE(reader.readExact(tail).has_value());
    CHECK(std::string(reinterpret_cast<const char*>(tail.data()), 5) == "0.3.2");
    CHECK(reader.eof());

    // BufferedWriter flush 검증
    std::vector<std::byte> sinkOut;
    usize flushCalls = 0;
    BufferedWriter bw([&](std::span<const std::byte> chunk) -> Result<void> {
        ++flushCalls;
        sinkOut.insert(sinkOut.end(), chunk.begin(), chunk.end());
        return {};
    }, 8u);

    const std::string p1 = "abcd";
    const std::string p2 = "efgh";
    const std::string p3 = "ij";
    REQUIRE(bw.write({reinterpret_cast<const std::byte*>(p1.data()), p1.size()}).has_value());
    REQUIRE(bw.write({reinterpret_cast<const std::byte*>(p2.data()), p2.size()}).has_value());
    CHECK(flushCalls == 0u);
    REQUIRE(bw.write({reinterpret_cast<const std::byte*>(p3.data()), p3.size()}).has_value());
    CHECK(flushCalls == 1u);
    REQUIRE(bw.flush().has_value());
    CHECK(flushCalls == 2u);
    CHECK(std::string(reinterpret_cast<const char*>(sinkOut.data()), sinkOut.size()) == "abcdefghij");
}

TEST_CASE("MemoryStream v1.0.2 regression: seek boundaries, overflow, self-write, and BufferedWriter errors") {
    constexpr i64 kMax = std::numeric_limits<i64>::max();
    constexpr i64 kMin = std::numeric_limits<i64>::min();
    const auto kBadOrigin = static_cast<SeekOrigin>(99);

    // 1. 빈 버퍼 경계값 (Reader / Writer 동일 조건)
    {
        std::array<std::byte, 0> empty{};
        MemoryReader r(empty);
        MemoryWriter w;

        CHECK(r.seek(0, SeekOrigin::Begin).value() == 0u);
        CHECK(w.seek(0, SeekOrigin::Begin).value() == 0u);
        CHECK(r.seek(0, SeekOrigin::Current).value() == 0u);
        CHECK(w.seek(0, SeekOrigin::Current).value() == 0u);
        CHECK(r.seek(0, SeekOrigin::End).value() == 0u);
        CHECK(w.seek(0, SeekOrigin::End).value() == 0u);

        CHECK(r.seek(1, SeekOrigin::Begin).error().code == ErrorCode::OutOfRange);
        CHECK(w.seek(1, SeekOrigin::Begin).error().code == ErrorCode::OutOfRange);
        CHECK(r.seek(-1, SeekOrigin::Begin).error().code == ErrorCode::OutOfRange);
        CHECK(w.seek(-1, SeekOrigin::Begin).error().code == ErrorCode::OutOfRange);
        CHECK(r.seek(kMax, SeekOrigin::Current).error().code == ErrorCode::OutOfRange);
        CHECK(w.seek(kMax, SeekOrigin::Current).error().code == ErrorCode::OutOfRange);
        CHECK(r.seek(kMin, SeekOrigin::End).error().code == ErrorCode::OutOfRange);
        CHECK(w.seek(kMin, SeekOrigin::End).error().code == ErrorCode::OutOfRange);
        CHECK(r.seek(0, kBadOrigin).error().code == ErrorCode::InvalidArgument);
        CHECK(w.seek(0, kBadOrigin).error().code == ErrorCode::InvalidArgument);
    }

    // 2. 길이 1 버퍼 + signed overflow 경계값 + 실패 시 위치 보존
    {
        std::array<std::byte, 1> one{std::byte{0x41}};
        MemoryReader r(one);
        MemoryWriter w;
        CHECK(w.write(one) == 1u);

        REQUIRE(r.seek(1, SeekOrigin::Begin).value() == 1u);
        REQUIRE(w.seek(1, SeekOrigin::Begin).value() == 1u);

        // Current(1) + INT64_MAX -> signed overflow 없이 OutOfRange, 위치 1 유지
        CHECK(r.seek(kMax, SeekOrigin::Current).error().code == ErrorCode::OutOfRange);
        CHECK(w.seek(kMax, SeekOrigin::Current).error().code == ErrorCode::OutOfRange);
        CHECK(r.tell() == 1u);
        CHECK(w.tell() == 1u);

        // End(1) + INT64_MAX -> signed overflow 없이 OutOfRange, 위치 1 유지
        CHECK(r.seek(kMax, SeekOrigin::End).error().code == ErrorCode::OutOfRange);
        CHECK(w.seek(kMax, SeekOrigin::End).error().code == ErrorCode::OutOfRange);
        CHECK(r.tell() == 1u);
        CHECK(w.tell() == 1u);

        // INT64_MIN (직접 부호 반전 금지)
        CHECK(r.seek(kMin, SeekOrigin::Begin).error().code == ErrorCode::OutOfRange);
        CHECK(r.seek(kMin, SeekOrigin::Current).error().code == ErrorCode::OutOfRange);
        CHECK(r.seek(kMin, SeekOrigin::End).error().code == ErrorCode::OutOfRange);
        CHECK(w.seek(kMin, SeekOrigin::Current).error().code == ErrorCode::OutOfRange);
        CHECK(w.seek(kMin, SeekOrigin::End).error().code == ErrorCode::OutOfRange);
        CHECK(r.tell() == 1u);
        CHECK(w.tell() == 1u);

        // 끝 + 1 / 시작 - 1
        CHECK(r.seek(2, SeekOrigin::Begin).error().code == ErrorCode::OutOfRange);
        CHECK(r.seek(-2, SeekOrigin::Current).error().code == ErrorCode::OutOfRange);
        CHECK(r.tell() == 1u);

        // 잘못된 SeekOrigin -> 위치 유지
        CHECK(r.seek(0, kBadOrigin).error().code == ErrorCode::InvalidArgument);
        CHECK(w.seek(0, kBadOrigin).error().code == ErrorCode::InvalidArgument);
        CHECK(r.tell() == 1u);
        CHECK(w.tell() == 1u);
    }

    // 3. 자기 버퍼를 입력으로 전달하는 write() (재할당 및 중첩 안전성)
    {
        MemoryWriter w;
        const std::string init = "ABCD1234";
        CHECK(w.write(std::as_bytes(std::span<const char>(init))) == init.size());
        // 끝에 자기 전체를 이어 붙임 (재할당 유발 가능)
        for (int i = 0; i < 6; ++i) {
            const usize prev = w.size();
            const usize n = w.write(w.bytes());
            CHECK(n == prev);
            CHECK(w.size() == prev * 2u);
        }
        // 중간 위치로 seek 후 자기 버퍼 일부를 겹쳐 쓰기 (memmove 안전성)
        REQUIRE(w.seek(2, SeekOrigin::Begin).has_value());
        const auto sub = w.bytes().subspan(0, 8);
        CHECK(w.write(sub) == 8u);
        const auto resultBytes = w.bytes();
        CHECK(std::string(reinterpret_cast<const char*>(resultBytes.data() + 2), 8) == "ABCD1234");
    }

    // 4. BufferedWriter: 빈 SinkFn, flush 실패 후 재시도
    {
        BufferedWriter emptyWriter({});
        const std::string payload = "hello";
        auto wr = emptyWriter.write(std::as_bytes(std::span<const char>(payload)));
        REQUIRE_FALSE(wr.has_value());
        CHECK(wr.error().code == ErrorCode::InvalidArgument);
        auto fl = emptyWriter.flush();
        REQUIRE_FALSE(fl.has_value());
        CHECK(fl.error().code == ErrorCode::InvalidArgument);
    }
    {
        bool failOnce = true;
        std::string out;
        BufferedWriter bw([&](std::span<const std::byte> chunk) -> Result<void> {
            if (failOnce) {
                failOnce = false;
                return makeError(ErrorCode::IoError, "transient failure");
            }
            out.append(reinterpret_cast<const char*>(chunk.data()), chunk.size());
            return {};
        }, 4u);
        const std::string s = "abc";
        REQUIRE(bw.write(std::as_bytes(std::span<const char>(s))).has_value());
        auto f1 = bw.flush();
        REQUIRE_FALSE(f1.has_value());
        CHECK(f1.error().code == ErrorCode::IoError);
        CHECK(bw.bufferedBytes() == 3u); // 실패 시 버퍼 보존
        REQUIRE(bw.flush().has_value()); // 재시도 성공
        CHECK(bw.bufferedBytes() == 0u);
        CHECK(out == "abc");
    }
}
