// posix 구현 — CMake 가 posix 대상에서만 컴파일한다 (src/platform/posix/).
#include <axiontela/platform/Console.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::platform {

void useUtf8Output() noexcept {
}

std::vector<std::string> utf8Arguments(int argc, char** argv) {
    if (argc <= 0 || argv == nullptr) {
        return {};
    }
    return {argv, argv + argc};
}

} // namespace axiontela::platform
