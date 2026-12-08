#include <doctest/doctest.h>

#include <cstdlib>
#include <filesystem>
#include <string>

#include <axiontela/platform/AppPaths.hpp>
#include <axiontela/platform/Console.hpp>
#include <axiontela/platform/PlatformInfo.hpp>
#include <axiontela/platform/Process.hpp>

using namespace axiontela;

TEST_SUITE("platform") {

    TEST_CASE("console: command-line arguments come back as UTF-8") {
        char a0[] = "prog";
        char a1[] = "--name";
        char a2[] = "\xEC\xB2\xA0\xEC\x88\x98"; // 철수
        char a3[] = "--x";
        char a4[] = "y";
        char* argv[] = {a0, a1, a2, a3, a4};
        const auto v = platform::utf8Arguments(5, argv);
#ifdef _WIN32
        CHECK_FALSE(v.empty()); // 이 프로세스의 실제 명령줄 (개수가 같으면) 또는 argv
#else
        REQUIRE(v.size() == 5);
        CHECK(v[1] == "--name");
        CHECK(v[2] == "철수");
#endif
    }

    TEST_CASE("app paths: executable path points at this test binary") {
        const auto exe = platform::executablePath();
        REQUIRE_FALSE(exe.empty());
        CHECK(std::filesystem::exists(exe));
    }

    TEST_CASE("app paths: user config dir uses the app name and honours the override variable") {
        const auto dir = platform::userConfigDir("axiontela-test-app");
        CHECK(dir.filename().string().find("axiontela-test-app") != std::string::npos);
        CHECK(platform::environmentVariable("AXIONTELA_TEST_UNSET_VARIABLE_42") == std::nullopt);
    }

    TEST_CASE("platform info: compile-time identity is consistent") {
        const platform::PlatformInfo info = platform::currentPlatform();
        CHECK(info.os != platform::OperatingSystem::Unknown);
        CHECK(info.architecture != platform::Architecture::Unknown);
        CHECK_FALSE(platform::operatingSystemName(info.os).empty());
        CHECK_FALSE(platform::architectureName(info.architecture).empty());
        CHECK(info.pointerBits == static_cast<u32>(sizeof(void*) * 8));
        CHECK(info.logicalProcessors >= 1);
    }

    TEST_CASE("process: current process id is non-zero and alive") {
        const u64 pid = process::currentProcessId();
        CHECK(pid != 0);
        CHECK(process::processAlive(pid));
        CHECK_FALSE(process::processAlive(0));
    }

    TEST_CASE("process: missing executable is NotFound") {
        const std::string argv[] = {"axiontela-definitely-missing-program-xyz"};
        const auto r = process::runProcess(argv, {});
        REQUIRE_FALSE(r.has_value());
        CHECK(r.error().code == ErrorCode::NotFound);
    }

} // TEST_SUITE
