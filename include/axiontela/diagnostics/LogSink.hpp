#pragma once
// 구조화 로그 링버퍼 싱크 (Diagnostics 모듈, v0.5.0).
// log::setSink()와 결합해 최근 N건의 구조화 로그 항목을 스레드 안전하게 보관/필터링한다.

#include <deque>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include <axiontela/base/Types.hpp>
#include <axiontela/diagnostics/Log.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::log {

/// 구조화된 단일 로그 항목.
struct LogRecord {
    u64 sequence = 0;
    Level level = Level::Info;
    std::string category;
    std::string message;
};

/// 최근 capacity건의 구조화 로그를 스레드 안전하게 보관하는 링버퍼 싱크.
class RingBufferLogSink {
public:
    explicit RingBufferLogSink(usize capacity = 256) noexcept
        : m_capacity(capacity > 0 ? capacity : 1) {}

    /// log::Sink 콜백으로 직접 연결할 수 있는 기록 메서드.
    void append(Level level, std::string_view category, std::string_view message) {
        std::lock_guard lock(m_mutex);
        if (m_records.size() >= m_capacity) {
            m_records.pop_front();
        }
        m_records.push_back(LogRecord{++m_seq, level, std::string(category), std::string(message)});
    }

    /// log::setSink(sink.asSink()) 형태로 연결할 래퍼를 반환한다.
    /// 주의: sink 객체는 setSink(nullptr) 호출 전까지 살아 있어야 한다.
    [[nodiscard]] Sink asSink() {
        return [this](Level lv, std::string_view cat, std::string_view msg) {
            append(lv, cat, msg);
        };
    }

    /// minLevel 이상인 로그 항목만 오래된 순서대로 복사해 반환한다.
    [[nodiscard]] std::vector<LogRecord> snapshot(Level minLevel = Level::Trace) const {
        std::lock_guard lock(m_mutex);
        std::vector<LogRecord> out;
        out.reserve(m_records.size());
        for (const auto& rec : m_records) {
            if (rec.level >= minLevel) {
                out.push_back(rec);
            }
        }
        return out;
    }

    [[nodiscard]] usize size() const {
        std::lock_guard lock(m_mutex);
        return m_records.size();
    }

    [[nodiscard]] u64 totalCount() const {
        std::lock_guard lock(m_mutex);
        return m_seq;
    }

    void clear() {
        std::lock_guard lock(m_mutex);
        m_records.clear();
    }

private:
    usize m_capacity = 256;
    mutable std::mutex m_mutex;
    std::deque<LogRecord> m_records;
    u64 m_seq = 0;
};

} // namespace axiontela::log
