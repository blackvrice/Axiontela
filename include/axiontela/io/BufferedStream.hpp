#pragma once
// 버퍼링 스트림 리더 (IO 모듈, v0.4.0 / v1.0.2 안정화).
// MemoryStream.hpp의 BufferedWriter와 짝을 이루며, 작은 단위 반복 읽기를 내부 버퍼로 모은다.
//
// 오류 및 상태 일관성 정책:
// - 빈 SourceFn은 read()/readExact()/readLine() 모두 ErrorCode::InvalidArgument를 반환한다.
// - SourceFn이 버퍼 용량을 초과하는 길이를 반환하거나 예외를 던지면 ErrorCode::IoError로 변환한다.
// - readLine()은 LF('\n')와 CRLF("\r\n") 모두 개행 문자를 제외한 본문 길이 기준으로 maxBytes를 검사한다.
// - readLine()에서 maxBytes 초과 오류가 발생하면 초과 직전 바이트까지 소비된 상태로 오류를 반환하며,
//   이후 호출은 남은 스트림에서 계속 읽을 수 있다.

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <exception>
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
            return makeError(ErrorCode::InvalidArgument, "BufferedReader: null source");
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
        if (!m_source) {
            return makeError(ErrorCode::InvalidArgument, "BufferedReader: null source");
        }
        auto r = read(dst);
        if (!r) {
            return std::unexpected(r.error());
        }
        if (*r != dst.size()) {
            return makeError(ErrorCode::IoError, "BufferedReader: unexpected EOF");
        }
        return {};
    }

    /// 개행('\n' 또는 "\r\n")까지의 한 줄을 읽는다 (개행 문자는 maxBytes 계산에서 제외).
    /// EOF에서 읽은 내용이 없으면 false를 반환한다.
    [[nodiscard]] Result<bool> readLine(std::string& outLine, usize maxBytes = 64u * 1024u) {
        if (!m_source) {
            return makeError(ErrorCode::InvalidArgument, "BufferedReader: null source");
        }
        outLine.clear();
        bool any = false;
        bool pendingCr = false;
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
                // 직전 '\r'이 있었다면 CRLF의 일부로 소비(길이 계산 제외)
                return true;
            }
            if (pendingCr) {
                // 직전 '\r' 뒤에 '\n'이 오지 않았으므로 본문 문자로 확정
                if (outLine.size() >= maxBytes) {
                    return makeError(ErrorCode::OutOfRange, "BufferedReader: line exceeds maxBytes");
                }
                outLine.push_back('\r');
                pendingCr = false;
            }
            if (ch == '\r') {
                // 다음 바이트가 '\n'인지 확인하기 전까지 보류
                pendingCr = true;
                continue;
            }
            if (outLine.size() >= maxBytes) {
                return makeError(ErrorCode::OutOfRange, "BufferedReader: line exceeds maxBytes");
            }
            outLine.push_back(ch);
        }
        return any;
    }

    [[nodiscard]] usize bufferedBytes() const noexcept { return m_len - m_pos; }

private:
    [[nodiscard]] Result<usize> refill() {
        if (!m_source) {
            return makeError(ErrorCode::InvalidArgument, "BufferedReader: null source");
        }
        m_pos = 0;
        m_len = 0;
        Result<usize> r;
        try {
            r = m_source(std::span<std::byte>(m_buf));
        } catch (const std::exception& e) {
            return makeError(ErrorCode::IoError, std::string("BufferedReader: source threw: ") + e.what());
        } catch (...) {
            return makeError(ErrorCode::IoError, "BufferedReader: source threw unknown exception");
        }
        if (!r) {
            return std::unexpected(r.error());
        }
        if (*r > m_buf.size()) {
            return makeError(ErrorCode::IoError, "BufferedReader: source returned length exceeding buffer capacity");
        }
        m_len = *r;
        return m_len;
    }

    SourceFn m_source;
    std::vector<std::byte> m_buf;
    usize m_pos = 0;
    usize m_len = 0;
};

} // namespace axiontela
