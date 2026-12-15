#include <axiontela/diagnostics/Log.hpp>

#include <array>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>
#include <utility>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::log {
namespace {

std::atomic<Level> g_level{Level::Info};

// 정적 소멸 순서(SDOF)로 인한 Use-After-Free 를 막기 위해 의도적 비파괴 싱글턴으로 보관한다.
struct LoggerState {
    std::mutex mutex; // owner: 모든 스레드. 싱크 호출과 교체를 직렬화한다.
    Sink sink;        // 비어 있으면 기본 싱크

    // 최근 줄 고리 (mutex 아래). next = 다음에 쓸 자리, count = 찬 칸 수
    std::array<std::string, kRecentLines> recent;
    std::size_t next = 0;
    std::size_t count = 0;
    std::uint64_t total = 0; // 남긴 줄의 누계 (recentTotal)
};

LoggerState& state() {
    static auto* s = new LoggerState{};
    return *s;
}

void remember(LoggerState& s, Level level, std::string_view category, std::string_view message) {
    std::string line = std::format("[{}] [{}] {}", levelName(level), category, message);
    if (line.size() > kRecentLineBytes) {
        line.resize(kRecentLineBytes);
    }
    s.recent[s.next] = std::move(line);
    s.next = (s.next + 1) % kRecentLines;
    s.count = s.count < kRecentLines ? s.count + 1 : kRecentLines;
    ++s.total;
}

std::vector<std::string> copyRecent(const LoggerState& s) {
    std::vector<std::string> out;
    out.reserve(s.count);
    const std::size_t first = (s.next + kRecentLines - s.count) % kRecentLines;
    for (std::size_t i = 0; i < s.count; ++i) {
        out.push_back(s.recent[(first + i) % kRecentLines]);
    }
    return out;
}

void defaultSink(Level level, std::string_view category, std::string_view message) {
    const std::string line = std::format("[{}] [{}] {}\n", levelName(level), category, message);
    std::fwrite(line.data(), 1, line.size(), stderr);
    // Windows CRT 는 파일·파이프로 넘긴 stderr 를 버퍼링한다 — 강제 종료·크래시 직전 줄을 잃지 않게 (Phase 6, GUI
    // 클라이언트)
    std::fflush(stderr);
}

} // namespace

std::string_view levelName(Level level) noexcept {
    switch (level) {
    case Level::Trace:
        return "trace";
    case Level::Debug:
        return "debug";
    case Level::Info:
        return "info";
    case Level::Warn:
        return "warn";
    case Level::Error:
        return "error";
    case Level::Fatal:
        return "fatal";
    case Level::Off:
        return "off";
    }
    return "?";
}

void setLevel(Level level) noexcept {
    g_level.store(level, std::memory_order_relaxed);
}

Level level() noexcept {
    return g_level.load(std::memory_order_relaxed);
}

void setSink(Sink sink) {
    // 이전 Sink 가 캡처한 객체의 소멸자에서 다시 log 를 호출할 때 재진입 데드락이 나지 않게 락 밖에서 파괴한다.
    Sink previous;
    {
        auto& s = state();
        std::lock_guard lock(s.mutex);
        previous = std::exchange(s.sink, std::move(sink));
    }
}

void write(Level level, std::string_view category, std::string_view message) {
    auto& s = state();
    std::lock_guard lock(s.mutex);
    remember(s, level, category, message);
    if (s.sink) {
        s.sink(level, category, message);
    } else {
        defaultSink(level, category, message);
    }
}

std::vector<std::string> recentLines() {
    auto& s = state();
    std::lock_guard lock(s.mutex);
    return copyRecent(s);
}

std::uint64_t recentTotal() {
    auto& s = state();
    std::lock_guard lock(s.mutex);
    return s.total;
}

std::vector<std::string> recentLinesForCrash() {
    auto& s = state();
    std::unique_lock lock(s.mutex, std::try_to_lock);
    if (!lock.owns_lock()) {
        // 락을 잡지 못한 상태에서 std::string 버퍼를 읽으면 데이터 레이스(UB)가 되므로 안전하게 비워서 반환한다.
        return {};
    }
    return copyRecent(s);
}

} // namespace axiontela::log
