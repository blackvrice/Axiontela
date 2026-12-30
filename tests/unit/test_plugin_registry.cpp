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

    TEST_CASE("PluginRegistry v1.0.2 regression: self-dependency, missing dep, large graph, state invariance") {
        // 자기 자신 의존성 검출
        axiontela::PluginRegistry selfDep(1);
        REQUIRE(selfDep.registerPlugin({"self", "1.0", 1, {"self"}}).has_value());
        auto selfOrder = selfDep.resolveLoadOrder();
        REQUIRE_FALSE(selfOrder.has_value());
        CHECK(selfOrder.error().code == axiontela::ErrorCode::InvalidArgument);

        // 누락된 의존성 검출 + 실패 후 상태 불변성
        axiontela::PluginRegistry missing(1);
        REQUIRE(missing.registerPlugin({"a", "1.0", 1, {"ghost"}}).has_value());
        CHECK(missing.size() == 1u);
        auto missOrder = missing.resolveLoadOrder();
        REQUIRE_FALSE(missOrder.has_value());
        CHECK(missOrder.error().code == axiontela::ErrorCode::NotFound);
        CHECK(missing.size() == 1u);
        CHECK(missing.find("a") != nullptr);

        // 등록 실패 시 기존 상태 보존
        CHECK_FALSE(missing.registerPlugin({"", "1.0", 1, {}}).has_value());
        CHECK_FALSE(missing.registerPlugin({"bad", "1.0", 99, {}}).has_value());
        CHECK(missing.size() == 1u);

        // 대규모 의존성 체인 (256 노드)
        axiontela::PluginRegistry large(1);
        for (int i = 0; i < 256; ++i) {
            std::vector<std::string> deps;
            if (i > 0) deps.push_back("p" + std::to_string(i - 1));
            REQUIRE(large.registerPlugin({"p" + std::to_string(i), "1.0", 1, std::move(deps)}).has_value());
        }
        auto largeOrder = large.resolveLoadOrder();
        REQUIRE(largeOrder.has_value());
        REQUIRE(largeOrder->size() == 256u);
        CHECK((*largeOrder)[0] == "p0");
        CHECK((*largeOrder)[255] == "p255");
    }

} // TEST_SUITE
