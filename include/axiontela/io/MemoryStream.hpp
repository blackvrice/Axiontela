#pragma once
// 경량 메모리 스트림 및 버퍼드 라이터 (IO 모듈, v0.3.2 / v1.0.2 안정화).
//
// - Thin Core 정책에 따라 예외 없이 Result<T> / usize 기반으로 동작한다.
// - seek()는 오버플로 없는 부호 없는 범위 계산(detail::checkedSeek)을 사용한다.
// - MemoryWriter::write()는 오버플로 및 자기 버퍼 중첩 쓰기를 안전하게 처리한다.
// - BufferedWriter는 빈 SinkFn 및 콜백 예외를 Result<void> 오류로 변환하며, flush 실패 시 내부 버퍼를 보존한다.

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <exception>
#include <functional>
#include <limits>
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

namespace detail {

// 부호 있는 정수 오버플로 및 INT64_MIN 부호 반전 UB 없이 안전한 seek 대상 위치를 계산한다.
[[nodiscard]] inline Result<usize> checkedSeek(
    usize currentPos, usize totalSize, i64 offset, SeekOrigin origin, const char* owner) noexcept {
    usize base = 0;
    switch (origin) {
        case SeekOrigin::Begin:   base = 0; break;
        case SeekOrigin::Current: base = currentPos; break;
        case SeekOrigin::End:     base = totalSize; break;
        default:
            return makeError(ErrorCode::InvalidArgument, std::string(owner) + ": invalid seek origin");
    }

    if (offset >= 0) {
        const u64 delta = static_cast<u64>(offset);
        const u64 maxAdvance = static_cast<u64>(totalSize - base);
        if (delta > maxAdvance) {
            return makeError(ErrorCode::OutOfRange, std::string(owner) + ": seek out of range");
        }
        return static_cast<usize>(static_cast<u64>(base) + delta);
    }

    // INT64_MIN을 안전하게 양수 크기로 변환 (-(offset + 1) + 1)
    const u64 mag = static_cast<u64>(-(offset + 1)) + 1u;
    if (mag > static_cast<u64>(base)) {
        return makeError(ErrorCode::OutOfRange, std::string(owner) + ": seek out of range");
    }
    return static_cast<usize>(static_cast<u64>(base) - mag);
}

} // namespace detail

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
            return makeError(ErrorCode::IoError, "MemoryReader: unexpected EOF");
        }
        (void)read(dst);
        return {};
    }

    [[nodiscard]] Result<usize> seek(i64 offset, SeekOrigin origin = SeekOrigin::Begin) noexcept {
        auto next = detail::checkedSeek(m_pos, m_source.size(), offset, origin, "MemoryReader");
        if (!next) {
            return std::unexpected(next.error());
        }
        m_pos = *next;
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

    // 쓰기 실패(오버플로, max_size 초과, 메모리 할당 실패) 시 기존 버퍼와 위치를 보존하고 0을 반환한다.
    usize write(std::span<const std::byte> src) {
        if (src.empty()) return 0;
        if (src.size() > std::numeric_limits<usize>::max() - m_pos) {
            return 0;
        }
        const usize endPos = m_pos + src.size();
        if (endPos > m_buf.max_size()) {
            return 0;
        }

        // 자기 내부 버퍼를 입력으로 전달한 경우 재할당에 따른 포인터 무효화 및 영역 중첩을 방어한다.
        const std::byte* const bufBegin = m_buf.data();
        const std::byte* const bufEnd = bufBegin + m_buf.size();
        const std::byte* const srcPtr = src.data();
        const bool selfAliased = !m_buf.empty()
            && std::greater_equal<const std::byte*>{}(srcPtr, bufBegin)
            && std::less<const std::byte*>{}(srcPtr, bufEnd);
        const usize srcOffset = selfAliased ? static_cast<usize>(srcPtr - bufBegin) : 0u;

        try {
            if (endPos > m_buf.size()) {
                m_buf.resize(endPos);
            }
        } catch (...) {
            return 0;
        }

        if (selfAliased) {
            std::memmove(m_buf.data() + m_pos, m_buf.data() + srcOffset, src.size());
        } else {
            std::memcpy(m_buf.data() + m_pos, srcPtr, src.size());
        }
        m_pos = endPos;
        return src.size();
    }

    [[nodiscard]] Result<usize> seek(i64 offset, SeekOrigin origin = SeekOrigin::Begin) noexcept {
        auto next = detail::checkedSeek(m_pos, m_buf.size(), offset, origin, "MemoryWriter");
        if (!next) {
            return std::unexpected(next.error());
        }
        m_pos = *next;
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
        if (!m_sink) {
            return makeError(ErrorCode::InvalidArgument, "BufferedWriter: null sink");
        }
        if (data.empty()) return {};
        if (data.size() <= m_capacity - m_buf.size()) {
            m_buf.insert(m_buf.end(), data.begin(), data.end());
            return {};
        }
        if (auto f = flush(); !f) return f;
        if (data.size() >= m_capacity) {
            return invokeSink(data);
        }
        m_buf.insert(m_buf.end(), data.begin(), data.end());
        return {};
    }

    [[nodiscard]] Result<void> flush() {
        if (!m_sink) {
            return makeError(ErrorCode::InvalidArgument, "BufferedWriter: null sink");
        }
        if (m_buf.empty()) return {};
        auto s = invokeSink(m_buf);
        if (!s) return s;
        m_buf.clear();
        return {};
    }

    [[nodiscard]] usize bufferedBytes() const noexcept { return m_buf.size(); }

private:
    [[nodiscard]] Result<void> invokeSink(std::span<const std::byte> chunk) {
        try {
            return m_sink(chunk);
        } catch (const std::exception& e) {
            return makeError(ErrorCode::IoError, std::string("BufferedWriter: sink threw: ") + e.what());
        } catch (...) {
            return makeError(ErrorCode::IoError, "BufferedWriter: sink threw unknown exception");
        }
    }

    SinkFn m_sink;
    usize m_capacity;
    std::vector<std::byte> m_buf;
};

} // namespace axiontela
