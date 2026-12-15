#pragma once
// 바이트 단위 읽기 · 쓰기 (Serialization 모듈). Sandbox core/serialization/BinaryCodec.hpp 의 ByteWriter · ByteReader 를
// 옮겼다 — 와이어 · 세이브 바이트가 같아야 하므로 인코딩을 바꾸지 않는다 (★ 동결).
//
//   부호 없는 정수   LEB128 (varU)          부호 있는 정수  zigzag LEB128 (varI)
//   fixed32/64        리틀 엔디안            f32/f64          IEEE 비트 그대로 리틀 엔디안
//
// 읽기 오류(끝을 넘음 · 너무 긴 varint)는 플래그로 남는다 — 예외가 없다. 오류 뒤의 읽기는 모두 0 을 돌려준다.
// 스레드 안전: 없음 (객체 하나를 한 스레드가 쓴다).
//
//   std::vector<u8> buf;
//   axiontela::ByteWriter w(buf);  w.varU(300);  w.f32le(1.5f);
//   axiontela::ByteReader r(buf);  auto n = r.varU();  auto f = r.f32le();  if (r.error()) { ... }

#include <bit>
#include <span>
#include <string_view>
#include <vector>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

class ByteWriter {
public:
    explicit ByteWriter(std::vector<u8>& out) noexcept : m_out(out) {}

    void u8v(u8 v) { m_out.push_back(v); }
    void varU(u64 v) {
        while (v >= 0x80) {
            m_out.push_back(static_cast<u8>((v & 0x7F) | 0x80));
            v >>= 7;
        }
        m_out.push_back(static_cast<u8>(v));
    }
    void varI(i64 v) { varU((static_cast<u64>(v) << 1) ^ static_cast<u64>(v >> 63)); }
    void fixed32(u32 v) {
        for (int i = 0; i < 4; ++i) {
            m_out.push_back(static_cast<u8>(v >> (8 * i)));
        }
    }
    void fixed64(u64 v) {
        for (int i = 0; i < 8; ++i) {
            m_out.push_back(static_cast<u8>(v >> (8 * i)));
        }
    }
    void f32le(f32 v) { fixed32(std::bit_cast<u32>(v)); }
    void f64le(f64 v) { fixed64(std::bit_cast<u64>(v)); }
    void bytes(std::span<const u8> data) { m_out.insert(m_out.end(), data.begin(), data.end()); }
    void bytes(const char* p, usize n) { m_out.insert(m_out.end(), p, p + n); }
    // 길이 (varU) + 바이트
    void string(std::string_view s) {
        varU(s.size());
        bytes(s.data(), s.size());
    }

    [[nodiscard]] usize size() const noexcept { return m_out.size(); }

private:
    std::vector<u8>& m_out;
};

class ByteReader {
public:
    ByteReader(const u8* data, usize size) noexcept : m_data(data), m_size(size) {}
    explicit ByteReader(std::span<const u8> data) noexcept : m_data(data.data()), m_size(data.size()) {}

    [[nodiscard]] u8 u8v() noexcept {
        if (m_error || m_pos >= m_size) {
            m_error = true;
            return 0;
        }
        return m_data[m_pos++];
    }
    [[nodiscard]] u64 varU() noexcept {
        u64 v = 0;
        for (u32 shift = 0; shift < 64; shift += 7) {
            const u8 b = u8v();
            if (m_error) {
                return 0;
            }
            // 10 번째 바이트는 최하위 비트 하나만 쓸 수 있다 (64 비트를 넘는 값 거부)
            if (shift == 63 && (b & 0x7E) != 0) {
                break;
            }
            v |= static_cast<u64>(b & 0x7F) << shift;
            if ((b & 0x80) == 0) {
                return v;
            }
        }
        m_error = true;
        return 0;
    }
    [[nodiscard]] i64 varI() noexcept {
        const u64 z = varU();
        return static_cast<i64>(z >> 1) ^ -static_cast<i64>(z & 1);
    }
    [[nodiscard]] u32 fixed32() noexcept {
        u32 v = 0;
        for (int i = 0; i < 4; ++i) {
            v |= static_cast<u32>(u8v()) << (8 * i);
        }
        return m_error ? 0 : v;
    }
    [[nodiscard]] u64 fixed64() noexcept {
        u64 v = 0;
        for (int i = 0; i < 8; ++i) {
            v |= static_cast<u64>(u8v()) << (8 * i);
        }
        return m_error ? 0 : v;
    }
    [[nodiscard]] f32 f32le() noexcept { return std::bit_cast<f32>(fixed32()); }
    [[nodiscard]] f64 f64le() noexcept { return std::bit_cast<f64>(fixed64()); }
    // n 바이트를 가리킨다 (남은 것보다 많으면 오류 · nullptr)
    [[nodiscard]] const u8* take(usize n) noexcept {
        if (m_error || m_size - m_pos < n) {
            m_error = true;
            return nullptr;
        }
        const u8* p = m_data + m_pos;
        m_pos += n;
        return p;
    }
    // 길이 (varU) + 바이트. maxBytes 를 넘으면 오류
    [[nodiscard]] std::string_view string(usize maxBytes = usize{1} << 20) noexcept {
        const u64 n = varU();
        if (m_error || n > maxBytes) {
            m_error = true;
            return {};
        }
        const u8* p = take(static_cast<usize>(n));
        return p != nullptr ? std::string_view(reinterpret_cast<const char*>(p), static_cast<usize>(n)) : std::string_view{};
    }
    void fail() noexcept { m_error = true; }
    [[nodiscard]] bool error() const noexcept { return m_error; }
    [[nodiscard]] bool atEnd() const noexcept { return !m_error && m_pos == m_size; }
    [[nodiscard]] usize position() const noexcept { return m_pos; }
    [[nodiscard]] usize remaining() const noexcept { return m_size - m_pos; }

private:
    const u8* m_data;
    usize m_size;
    usize m_pos = 0;
    bool m_error = false;
};

} // namespace axiontela
