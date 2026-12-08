#include <atomic>
#include <cstdio>
#include <filesystem>

#include <axiontela/io/FileIo.hpp>
#include <axiontela/task/JobSystem.hpp>

int main() {
    axiontela::JobSystem jobs(2);
    std::atomic<int> n{0};
    axiontela::parallelFor(&jobs, 256, 16, [&](axiontela::usize b, axiontela::usize e) { n += static_cast<int>(e - b); });
    const auto path = std::filesystem::temp_directory_path() / "axiontela-consumer.txt";
    const auto written = axiontela::io::writeFileAtomic(path, "ok");
    const auto read = axiontela::io::readFile(path);
    const bool ok = n == 256 && written && read && *read == "ok";
    std::printf("consumer_modules: %s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}
