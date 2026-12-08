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
    std::vector<Event> events;
};

std::atomic<bool> g_enabled{false};
std::atomic<u64> g_dropped{0};
std::mutex g_registryMutex;                              // owner: 모든 스레드 — 버퍼 등록 · export · clear
std::vector<std::shared_ptr<ThreadBuffer>> g_buffers;    // 스레드가 끝나도 기록을 남기려고 공유 소유
std::atomic<u64> g_nextThreadId{1};

// 프로세스 시작 기준 — 0 은 "꺼짐" 표시라 1 부터 시작한다
const std::chrono::steady_clock::time_point g_origin = std::chrono::steady_clock::now();

ThreadBuffer& localBuffer() {
    thread_local std::shared_ptr<ThreadBuffer> buffer = [] {
        auto b = std::make_shared<ThreadBuffer>();
        b->threadId = g_nextThreadId.fetch_add(1, std::memory_order_relaxed);
        b->events.reserve(1024);
        std::lock_guard lock(g_registryMutex);
        g_buffers.push_back(b);
        return b;
    }();
    return *buffer;
}

void appendEscaped(std::string& out, const char* s) {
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
    const auto d = std::chrono::steady_clock::now() - g_origin;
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
    if (buffer->events.size() >= kMaxEventsPerThread) {
        g_dropped.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    try {
        buffer->events.push_back({name, startNs, durationNs});
    } catch (...) {
        g_dropped.fetch_add(1, std::memory_order_relaxed);
    }
}

std::string exportChromeTrace() {
    std::lock_guard lock(g_registryMutex);
    std::string out = "{\"traceEvents\":[";
    bool first = true;
    for (const auto& b : g_buffers) {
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
    std::lock_guard lock(g_registryMutex);
    usize n = 0;
    for (const auto& b : g_buffers) {
        n += b->events.size();
    }
    return n;
}

u64 droppedEvents() noexcept {
    return g_dropped.load(std::memory_order_relaxed);
}

void clear() {
    std::lock_guard lock(g_registryMutex);
    for (const auto& b : g_buffers) {
        b->events.clear();
    }
    g_dropped.store(0, std::memory_order_relaxed);
}

} // namespace axiontela::profiling
