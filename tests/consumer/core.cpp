#include <cstdio>
#include <string>

#include <axiontela/base/Version.hpp>
#include <axiontela/platform/PlatformInfo.hpp>
#include <axiontela/random/CounterRng.hpp>
#include <axiontela/utility/Fnv1a.hpp>
#include <axiontela/utility/Sha256.hpp>

int main() {
    // 결정론 값이 패키지에서도 같아야 한다 (★ 동결 값)
    const bool rngOk = axiontela::random::splitMix64(0) == 0xe220a8397b1dcdafull;
    const bool shaOk = axiontela::toHex(axiontela::sha256("abc")) ==
                       "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    const bool fnvOk = axiontela::fnv1a64("") == axiontela::kFnv1a64Offset;
    const auto info = axiontela::platform::currentPlatform();
    std::printf("consumer_core: Axiontela %s (%s) on %s\n", axiontela::kSdkVersionString, axiontela::kSdkGitCommit,
                std::string(axiontela::platform::operatingSystemName(info.os)).c_str());
    return rngOk && shaOk && fnvOk ? 0 : 1;
}
