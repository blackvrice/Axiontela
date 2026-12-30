// Axiontela v0.5.0 단위 테스트: PluginRegistry 위상 정렬 및 순환/버전 검사
#include <doctest/doctest.h>

#include <axiontela/plugin/PluginRegistry.hpp>

TEST_SUITE("plugin") {

    TEST_CASE("PluginRegistry: topological load order and error checks") {
        axiontela::PluginRegistry reg(2);
        CHECK_FALSE(reg.registerPlugin({"bad_api", "1.0.0", 1, {}}).has_value());

        CHECK(reg.registerPlugin({"app", "1.0.0", 2, {"render", "audio"}}).has_value());
        CHECK(reg.registerPlugin({"render", "1.0.0", 2, {"core"}}).has_value());
        CHECK(reg.registerPlugin({"audio", "1.0.0", 2, {"core"}}).has_value());
        CHECK(reg.registerPlugin({"core", "1.0.0", 2, {}}).has_value());
        CHECK_FALSE(reg.registerPlugin({"core", "1.0.0", 2, {}}).has_value()); // duplicate

        auto order = reg.resolveLoadOrder();
        REQUIRE(order.has_value());
        REQUIRE(order->size() == 4);
        CHECK((*order)[0] == "core");
        CHECK((*order)[3] == "app");

        // 순환 의존성 검출
        axiontela::PluginRegistry cyclic(1);
        CHECK(cyclic.registerPlugin({"a", "1.0", 1, {"b"}}).has_value());
        CHECK(cyclic.registerPlugin({"b", "1.0", 1, {"a"}}).has_value());
        CHECK_FALSE(cyclic.resolveLoadOrder().has_value());
    }

} // TEST_SUITE
