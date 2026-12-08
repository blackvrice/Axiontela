#include <ostream>
#include <string_view>
#include <type_traits>
#include <doctest/doctest.h>

#include <axiontela/base/Error.hpp>

using namespace axiontela;

namespace {
Expected<int> parsePositive(int v) {
    if (v <= 0) {
        return makeError(ErrorCode::InvalidArgument, "must be positive", "value");
    }
    return v;
}
} // namespace

TEST_SUITE("error") {

    TEST_CASE("error: expected carries value on success") {
        const auto r = parsePositive(5);
        REQUIRE(r.has_value());
        CHECK(*r == 5);
    }

    TEST_CASE("error: expected carries error on failure") {
        const auto r = parsePositive(-1);
        REQUIRE_FALSE(r.has_value());
        CHECK(r.error().code == ErrorCode::InvalidArgument);
        CHECK(r.error().describe() == "InvalidArgument: must be positive [value]");
    }

    TEST_CASE("error: describe omits empty context") {
        const Error e{ErrorCode::NotFound, "no such prefab", {}, 0};
        CHECK(e.describe() == "NotFound: no such prefab");
    }

    TEST_CASE("error: every code has a name") {
        for (u16 c = 0; c <= static_cast<u16>(kLastErrorCode); ++c) {
            CHECK_FALSE(errorCodeName(static_cast<ErrorCode>(c)).empty());
        }
        CHECK(errorCodeName(ErrorCode::VersionMismatch) == "VersionMismatch");
    }

} // TEST_SUITE

TEST_SUITE("error") {

    TEST_CASE("error: Result is the same type as Expected") {
        static_assert(std::is_same_v<Result<int>, Expected<int>>);
        const Result<int> r = parsePositive(3);
        CHECK(r.value() == 3);
    }

    TEST_CASE("error: system errors map to portable codes") {
        CHECK(errorCodeFrom({}) == ErrorCode::Unknown);
        CHECK(errorCodeFrom(std::make_error_code(std::errc::no_such_file_or_directory)) == ErrorCode::NotFound);
        CHECK(errorCodeFrom(std::make_error_code(std::errc::permission_denied)) == ErrorCode::PermissionDenied);
        CHECK(errorCodeFrom(std::make_error_code(std::errc::not_supported)) == ErrorCode::Unsupported);
        CHECK(errorCodeFrom(std::make_error_code(std::errc::bad_address)) == ErrorCode::SystemError);
        const auto e = makeSystemError(std::make_error_code(std::errc::file_exists), "create", "a.txt");
        CHECK(e.error().code == ErrorCode::AlreadyExists);
        CHECK(e.error().systemCode == std::make_error_code(std::errc::file_exists).value());
        CHECK(e.error().context == "a.txt");
    }

} // TEST_SUITE
