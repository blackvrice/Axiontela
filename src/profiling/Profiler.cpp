#include <axiontela/profiling/Profiler.hpp>

#include <atomic>
#include <chrono>
#include <format>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::profiling {
namespace {

struct Event {
    const char* name;
    u64 start;
    u64 duration;
};

struct ThreadBuffer {
    u64 threadId = 0;
    std::mutex mutex; // record() 와 exportChromeTrace()/clear()/eventCount() 간 데이터 레이스 방지
    std::vector<Event> events;
};

struct Registry {
    std::mutex mutex;                                     // owner: 모든 스레드 — 버퍼 등록 · export · clear
    std::vector<std::shared_ptr<ThreadBuffer>> buffers;   // 스레드가 끝나도 기록을 남기려고 공유 소유
};

std::atomic<bool> g_enabled{false};
std::atomic<u64> g_dropped{0};
std::atomic<u64> g_nextThreadId{1};

// 정적 소멸 순서(SDOF) UAF 를 막기 위해 의도적 비파괴 싱글턴으로 보관한다.
Registry& registry() {
    static auto* r = new Registry{};
    return *r;
}

// 프로세스 시작 기준 — 0 은 "꺼짐" 표시라 1 부터 시작한다 (SIOF 방지)
std::chrono::steady_clock::time_point originTime() noexcept {
    static const auto kOrigin = std::chrono::steady_clock::now();
    return kOrigin;
}

ThreadBuffer& localBuffer() {
    thread_local std::shared_ptr<ThreadBuffer> buffer = [] {
        auto b = std::make_shared<ThreadBuffer>();
        b->threadId = g_nextThreadId.fetch_add(1, std::memory_order_relaxed);
        b->events.reserve(1024);
        auto& reg = registry();
        std::lock_guard lock(reg.mutex);
        reg.buffers.push_back(b);
        return b;
    }();
    return *buffer;
}

void appendEscaped(std::string& out, const char* s) {
    if (s == nullptr) {
        return;
    }
    for (; *s != '\0'; ++s) {
        const char c = *s;
        if (c == '"' || c == '\\') {
            out.push_back('\\');
            out.push_back(c);
        } else if (static_cast<unsigned char>(c) < 0x20) {
            out += std::format("\\u{:04x}", static_cast<unsigned>(static_cast<unsigned char>(c)));
        } else {
            out.push_back(c);
        }
    }
}

} // namespace

void setEnabled(bool on) noexcept {
    g_enabled.store(on, std::memory_order_relaxed);
}

bool enabled() noexcept {
    return g_enabled.load(std::memory_order_relaxed);
}

u64 nowNanoseconds() noexcept {
    const auto d = std::chrono::steady_clock::now() - originTime();
    return static_cast<u64>(std::chrono::duration_cast<std::chrono::nanoseconds>(d).count()) + 1;
}

void record(const char* name, u64 startNs, u64 durationNs) noexcept {
    ThreadBuffer* buffer = nullptr;
    try {
        buffer = &localBuffer();
    } catch (...) {
        g_dropped.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    std::lock_guard lock(buffer->mutex);
    if (buffer->events.size() >= kMaxEventsPerThread) {
        g_dropped.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    try {
        buffer->events.push_back({name != nullptr ? name : "", startNs, durationNs});
    } catch (...) {
        g_dropped.fetch_add(1, std::memory_order_relaxed);
    }
}

std::string exportChromeTrace() {
    auto& reg = registry();
    std::lock_guard lock(reg.mutex);
    std::string out = "{\"traceEvents\":[";
    bool first = true;
    for (const auto& b : reg.buffers) {
        std::lock_guard bLock(b->mutex);
        for (const Event& e : b->events) {
            if (!first) {
                out.push_back(',');
            }
            first = false;
            out += "{\"name\":\"";
            appendEscaped(out, e.name);
            // Chrome Trace 시간 단위는 마이크로초 (소수 허용)
            out += std::format("\",\"ph\":\"X\",\"pid\":1,\"tid\":{},\"ts\":{:.3f},\"dur\":{:.3f}}}", b->threadId,
                               static_cast<double>(e.start) / 1000.0, static_cast<double>(e.duration) / 1000.0);
        }
    }
    out += "],\"displayTimeUnit\":\"ms\"}";
    return out;
}

usize eventCount() {
    auto& reg = registry();
    std::lock_guard lock(reg.mutex);
    usize n = 0;
    for (const auto& b : reg.buffers) {
        std::lock_guard bLock(b->mutex);
        n += b->events.size();
    }
    return n;
}

u64 droppedEvents() noexcept {
    return g_dropped.load(std::memory_order_relaxed);
}

void clear() {
    auto& reg = registry();
    std::lock_guard lock(reg.mutex);
    // 이미 종료된 스레드(레지스트리만 단독 소유)의 버퍼는 정리해 메모리 누적을 막는다.
    std::erase_if(reg.buffers, [](const std::shared_ptr<ThreadBuffer>& b) { return b.use_count() == 1; });
    for (const auto& b : reg.buffers) {
        std::lock_guard bLock(b->mutex);
        b->events.clear();
    }
    g_dropped.store(0, std::memory_order_relaxed);
}

} // namespace axiontela::profiling
