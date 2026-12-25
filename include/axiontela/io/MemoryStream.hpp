#pragma once
// 경량 메모리 스트림 및 버퍼드 라이터 (IO 모듈, v0.3.2).
//
// - Thin Core 정책에 따라 예외 없이 Result<T> / usize 기반으로 동작한다.
// - 헤더 전용으로 abi_v0_3 바이너리 호환성을 유지한다.

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <functional>
#include <span>
#include <vector>

#include <axiontela/base/Error.hpp>
#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

enum class SeekOrigin : u8 {
    Begin = 0,
    Current = 1,
    End = 2,
};

// 비소유 메모리 읽기 스트림
class MemoryReader {
public:
    explicit MemoryReader(std::span<const std::byte> source) noexcept : m_source(source) {}

    [[nodiscard]] usize read(std::span<std::byte> dst) noexcept {
        const usize avail = remaining();
        const usize toCopy = std::min(avail, dst.size());
        if (toCopy > 0) {
            std::memcpy(dst.data(), m_source.data() + m_pos, toCopy);
            m_pos += toCopy;
        }
        return toCopy;
    }

    [[nodiscard]] Result<void> readExact(std::span<std::byte> dst) noexcept {
        if (remaining() < dst.size()) {
            return std::unexpected(Error{ErrorCode::IoError, "MemoryReader: unexpected EOF"});
        }
        (void)read(dst);
        return {};
    }

    [[nodiscard]] Result<usize> seek(i64 offset, SeekOrigin origin = SeekOrigin::Begin) noexcept {
        i64 target = 0;
        switch (origin) {
            case SeekOrigin::Begin:   target = offset; break;
            case SeekOrigin::Current: target = static_cast<i64>(m_pos) + offset; break;
            case SeekOrigin::End:     target = static_cast<i64>(m_source.size()) + offset; break;
        }
        if (target < 0 || static_cast<usize>(target) > m_source.size()) {
            return std::unexpected(Error{ErrorCode::OutOfRange, "MemoryReader: seek out of range"});
        }
        m_pos = static_cast<usize>(target);
        return m_pos;
    }

    [[nodiscard]] usize tell() const noexcept { return m_pos; }
    [[nodiscard]] usize size() const noexcept { return m_source.size(); }
    [[nodiscard]] usize remaining() const noexcept { return m_source.size() - m_pos; }
    [[nodiscard]] bool eof() const noexcept { return m_pos >= m_source.size(); }

private:
    std::span<const std::byte> m_source;
    usize m_pos = 0;
};

// 소유 메모리 쓰기 스트림
class MemoryWriter {
public:
    MemoryWriter() = default;
    explicit MemoryWriter(usize reserveBytes) { m_buf.reserve(reserveBytes); }

    usize write(std::span<const std::byte> src) {
        if (src.empty()) return 0;
        const usize endPos = m_pos + src.size();
        if (endPos > m_buf.size()) {
            m_buf.resize(endPos);
        }
        std::memcpy(m_buf.data() + m_pos, src.data(), src.size());
        m_pos = endPos;
        return src.size();
    }

    [[nodiscard]] Result<usize> seek(i64 offset, SeekOrigin origin = SeekOrigin::Begin) noexcept {
        i64 target = 0;
        switch (origin) {
            case SeekOrigin::Begin:   target = offset; break;
            case SeekOrigin::Current: target = static_cast<i64>(m_pos) + offset; break;
            case SeekOrigin::End:     target = static_cast<i64>(m_buf.size()) + offset; break;
        }
        if (target < 0 || static_cast<usize>(target) > m_buf.size()) {
            return std::unexpected(Error{ErrorCode::OutOfRange, "MemoryWriter: seek out of range"});
        }
        m_pos = static_cast<usize>(target);
        return m_pos;
    }

    [[nodiscard]] usize tell() const noexcept { return m_pos; }
    [[nodiscard]] usize size() const noexcept { return m_buf.size(); }
    [[nodiscard]] std::span<const std::byte> bytes() const noexcept { return m_buf; }
    [[nodiscard]] std::vector<std::byte> takeBytes() noexcept {
        m_pos = 0;
        return std::move(m_buf);
    }
    void clear() noexcept {
        m_buf.clear();
        m_pos = 0;
    }

private:
    std::vector<std::byte> m_buf;
    usize m_pos = 0;
};

// 고정 용량 내부 버퍼를 통해 싱크 호출 횟수를 줄이는 BufferedWriter
class BufferedWriter {
public:
    using SinkFn = std::function<Result<void>(std::span<const std::byte>)>;

    BufferedWriter(SinkFn sink, usize bufferCapacity = 4096u)
        : m_sink(std::move(sink)), m_capacity(bufferCapacity > 0 ? bufferCapacity : 4096u) {
        m_buf.reserve(m_capacity);
    }

    [[nodiscard]] Result<void> write(std::span<const std::byte> data) {
        if (data.empty()) return {};
        if (m_buf.size() + data.size() <= m_capacity) {
            m_buf.insert(m_buf.end(), data.begin(), data.end());
            return {};
        }
        if (auto f = flush(); !f) return f;
        if (data.size() >= m_capacity) {
            return m_sink(data);
        }
        m_buf.insert(m_buf.end(), data.begin(), data.end());
        return {};
    }

    [[nodiscard]] Result<void> flush() {
        if (m_buf.empty()) return {};
        auto s = m_sink(m_buf);
        if (!s) return s;
        m_buf.clear();
        return {};
    }

    [[nodiscard]] usize bufferedBytes() const noexcept { return m_buf.size(); }

private:
    SinkFn m_sink;
    usize m_capacity;
    std::vector<std::byte> m_buf;
};

} // namespace axiontela
