#include <doctest/doctest.h>

#include <axiontela/io/MemoryStream.hpp>

#include <array>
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
