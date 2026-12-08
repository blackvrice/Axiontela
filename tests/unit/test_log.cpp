#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <axiontela/diagnostics/Log.hpp>

namespace {
struct Captured {
    axiontela::log::Level level;
    std::string category;
    std::string message;
};

// 싱크와 레벨을 바꾸고, 범위를 벗어나면 기본값으로 되돌린다.
struct ScopedCapture {
    std::vector<Captured> lines;
    axiontela::log::Level previousLevel = axiontela::log::level();
    ScopedCapture() {
        axiontela::log::setSink([this](axiontela::log::Level l, std::string_view c, std::string_view m) {
            lines.push_back({l, std::string(c), std::string(m)});
        });
    }
    ~ScopedCapture() {
        axiontela::log::setSink(nullptr);
        axiontela::log::setLevel(previousLevel);
    }
};
} // namespace

TEST_SUITE("log") {

    TEST_CASE("log: formats message and passes category") {
        ScopedCapture cap;
        axiontela::log::setLevel(axiontela::log::Level::Info);
        axiontela::log::info("net", "client {} connected from {}", 7, "127.0.0.1");
        REQUIRE(cap.lines.size() == 1);
        CHECK(cap.lines[0].level == axiontela::log::Level::Info);
        CHECK(cap.lines[0].category == "net");
        CHECK(cap.lines[0].message == "client 7 connected from 127.0.0.1");
    }

    TEST_CASE("log: messages below level are dropped") {
        ScopedCapture cap;
        axiontela::log::setLevel(axiontela::log::Level::Warn);
        axiontela::log::debug("core", "hidden");
        axiontela::log::info("core", "hidden");
        axiontela::log::warn("core", "shown");
        axiontela::log::error("core", "shown");
        CHECK(cap.lines.size() == 2);
    }

    TEST_CASE("log: Off disables everything") {
        ScopedCapture cap;
        axiontela::log::setLevel(axiontela::log::Level::Off);
        axiontela::log::error("core", "hidden");
        CHECK(cap.lines.empty());
    }

} // TEST_SUITE
