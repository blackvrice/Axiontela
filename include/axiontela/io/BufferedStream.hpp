#pragma once
// 버퍼링 스트림 리더 (IO 모듈, v0.4.0).
// MemoryStream.hpp의 BufferedWriter와 짝을 이루며, 작은 단위 반복 읽기를 내부 버퍼로 모은다.

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <functional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <axiontela/base/Error.hpp>
#include <axiontela/base/Types.hpp>
#include <axiontela/io/MemoryStream.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

/// 내부 버퍼를 사용하는 범용 스트림 리더.
/// SourceFn은 요청 버퍼에 최대 dst.size() 바이트를 채우고 읽은 바이트 수(0 = EOF)를 반환한다.
class BufferedReader {
public:
    using SourceFn = std::function<Result<usize>(std::span<std::byte>)>;

    explicit BufferedReader(SourceFn source, usize bufferCapacity = 4096)
        : m_source(std::move(source)),
          m_buf(bufferCapacity > 0 ? bufferCapacity : 4096) {}

    /// 최대 dst.size() 바이트를 읽고 읽은 바이트 수를 반환한다 (0 = EOF).
    [[nodiscard]] Result<usize> read(std::span<std::byte> dst) {
        if (!m_source) {
            return std::unexpected(Error{ErrorCode::InvalidArgument, "BufferedReader: null source"});
        }
        usize total = 0;
        while (total < dst.size()) {
            if (m_pos == m_len) {
                auto refilled = refill();
                if (!refilled) {
                    return std::unexpected(refilled.error());
                }
                if (*refilled == 0) {
                    break; // EOF
                }
            }
            const usize avail = m_len - m_pos;
            const usize take = std::min(avail, dst.size() - total);
            std::memcpy(dst.data() + total, m_buf.data() + m_pos, take);
            m_pos += take;
            total += take;
        }
        return total;
    }

    /// 정확히 dst.size() 바이트를 읽는다. 부족하면 IoError.
    [[nodiscard]] Result<void> readExact(std::span<std::byte> dst) {
        auto r = read(dst);
        if (!r) {
            return std::unexpected(r.error());
        }
        if (*r != dst.size()) {
            return std::unexpected(Error{ErrorCode::IoError, "BufferedReader: unexpected EOF"});
        }
        return {};
    }

    /// 개행('\n')까지의 한 줄을 읽는다 (CR/LF 제거, maxBytes 초과 시 OutOfRange).
    /// EOF에서 읽은 내용이 없으면 false를 반환한다.
    [[nodiscard]] Result<bool> readLine(std::string& outLine, usize maxBytes = 64u * 1024u) {
        outLine.clear();
        bool any = false;
        while (true) {
            if (m_pos == m_len) {
                auto refilled = refill();
                if (!refilled) {
                    return std::unexpected(refilled.error());
                }
                if (*refilled == 0) {
                    break;
                }
            }
            const char ch = static_cast<char>(m_buf[m_pos++]);
            any = true;
            if (ch == '\n') {
                if (!outLine.empty() && outLine.back() == '\r') {
                    outLine.pop_back();
                }
                return true;
            }
            if (outLine.size() >= maxBytes) {
                return std::unexpected(Error{ErrorCode::OutOfRange, "BufferedReader: line exceeds maxBytes"});
            }
            outLine.push_back(ch);
        }
        if (any && !outLine.empty() && outLine.back() == '\r') {
            outLine.pop_back();
        }
        return any;
    }

    [[nodiscard]] usize bufferedBytes() const noexcept { return m_len - m_pos; }

private:
    [[nodiscard]] Result<usize> refill() {
        m_pos = 0;
        m_len = 0;
        auto r = m_source(std::span<std::byte>(m_buf));
        if (!r) {
            return std::unexpected(r.error());
        }
        m_len = std::min(*r, m_buf.size());
        return m_len;
    }

    SourceFn m_source;
    std::vector<std::byte> m_buf;
    usize m_pos = 0;
    usize m_len = 0;
};

} // namespace axiontela
