#include <doctest/doctest.h>

#include <string>

#include <axiontela/base/Version.hpp>

TEST_SUITE("base") {

    TEST_CASE("version: generated constants agree with each other") {
        const std::string expected = std::to_string(axiontela::kSdkVersion.major) + "." +
                                     std::to_string(axiontela::kSdkVersion.minor) + "." +
                                     std::to_string(axiontela::kSdkVersion.patch);
        CHECK(expected == axiontela::kSdkVersionString);
        CHECK(std::string(axiontela::kSdkGitCommit).size() > 0);
    }

} // TEST_SUITE
