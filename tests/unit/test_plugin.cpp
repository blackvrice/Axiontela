#include <doctest/doctest.h>

#include <filesystem>

#include <axiontela/plugin/DynamicLibrary.hpp>
#include <axiontela/plugin/Plugin.hpp>

using namespace axiontela;

namespace {
const std::filesystem::path kPluginPath = AXIONTELA_TEST_PLUGIN_PATH;
}

TEST_CASE("fileName follows platform convention") {
    const std::string name = DynamicLibrary::fileName("foo");
#if defined(_WIN32)
    CHECK(name == "foo.dll");
#elif defined(__APPLE__)
    CHECK(name == "libfoo.dylib");
#else
    CHECK(name == "libfoo.so");
#endif
}

TEST_CASE("open, resolve and call a function") {
    auto lib = DynamicLibrary::open(kPluginPath);
    REQUIRE_MESSAGE(lib.has_value(), (lib ? "" : lib.error().describe()));
    CHECK(lib->isOpen());
    auto add = lib->function<int(int, int)>("axiontela_test_add");
    REQUIRE(add.has_value());
    CHECK((*add)(2, 3) == 5);

    auto missing = lib->symbol("does_not_exist");
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().code == ErrorCode::NotFound);

    DynamicLibrary moved = std::move(*lib);
    CHECK(moved.isOpen());
    CHECK_FALSE(lib->isOpen()); // NOLINT(bugprone-use-after-move)
    moved.close();
    CHECK_FALSE(moved.isOpen());
    CHECK(moved.path().empty());
    CHECK(moved.symbol("axiontela_test_add").error().code == ErrorCode::InvalidArgument);
    CHECK(moved.symbol(nullptr).error().code == ErrorCode::InvalidArgument);
    CHECK(moved.symbol("").error().code == ErrorCode::InvalidArgument);
    CHECK(DynamicLibrary::open({}).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("missing library is NotFound") {
    auto lib = DynamicLibrary::open(kPluginPath.parent_path() / DynamicLibrary::fileName("axiontela_no_such_lib"));
    REQUIRE_FALSE(lib.has_value());
    CHECK(lib.error().code == ErrorCode::NotFound);
}

TEST_CASE("loadPlugin checks descriptor versions") {
    auto plugin = loadPlugin(kPluginPath, 7);
    REQUIRE_MESSAGE(plugin.has_value(), (plugin ? "" : plugin.error().describe()));
    CHECK(plugin->name == "test-plugin");
    CHECK(plugin->version == "1.2.3");
    CHECK(plugin->apiVersion == 7);
    CHECK(plugin->library.isOpen());

    auto wrong = loadPlugin(kPluginPath, 8);
    REQUIRE_FALSE(wrong.has_value());
    CHECK(wrong.error().code == ErrorCode::VersionMismatch);
}
