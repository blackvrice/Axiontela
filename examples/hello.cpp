// Axiontela 최소 예제: 버전 · 플랫폼 · 로그 · 결정론 난수 · 작업 시스템 · 파일 쓰기.
#include <atomic>
#include <filesystem>

#include <axiontela/base/Version.hpp>
#include <axiontela/diagnostics/Log.hpp>
#include <axiontela/io/FileIo.hpp>
#include <axiontela/platform/PlatformInfo.hpp>
#include <axiontela/random/CounterRng.hpp>
#include <axiontela/task/JobSystem.hpp>
#include <axiontela/time/Stopwatch.hpp>

int main() {
    using namespace axiontela;
    const Stopwatch sw;
    const platform::PlatformInfo info = platform::currentPlatform();
    log::info("example", "Axiontela {} on {}-{} ({} threads)", kSdkVersionString, platform::operatingSystemName(info.os),
              platform::architectureName(info.architecture), info.logicalProcessors);

    random::CounterRng rng(42);
    log::info("example", "deterministic roll: {}", rng.below(6) + 1);

    JobSystem jobs(4);
    std::atomic<u64> sum{0};
    parallelFor(&jobs, 1000, 64, [&](usize begin, usize end) {
        u64 local = 0;
        for (usize i = begin; i < end; ++i) {
            local += i;
        }
        sum += local;
    });
    log::info("example", "parallel sum = {}", sum.load());

    const auto path = std::filesystem::temp_directory_path() / "axiontela-example.txt";
    if (auto written = io::writeFileAtomic(path, "hello"); !written) {
        log::error("example", "{}", written.error().describe());
        return 1;
    }
    log::info("example", "done in {:.3f} ms", sw.elapsedMilliseconds());
    return 0;
}
