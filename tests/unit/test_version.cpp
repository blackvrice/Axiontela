#include <doctest/doctest.h>

#include <string>

#include <string_view>
#include <type_traits>

#include <axiontela/base/Error.hpp>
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

TEST_CASE("declarations live in the versioned inline ABI namespace") {
    static_assert(std::is_same_v<axiontela::SdkVersion, axiontela::AXIONTELA_ABI_NAMESPACE::SdkVersion>);
    static_assert(std::is_same_v<axiontela::Error, axiontela::AXIONTELA_ABI_NAMESPACE::Error>);
#if AXIONTELA_VERSION_MAJOR >= 1
    CHECK(std::string_view(AXIONTELA_ABI_TAG) == std::to_string(AXIONTELA_VERSION_MAJOR));
#else
    CHECK(std::string_view(AXIONTELA_ABI_TAG) ==
          std::to_string(AXIONTELA_VERSION_MAJOR) + "." + std::to_string(AXIONTELA_VERSION_MINOR));
#endif
}
