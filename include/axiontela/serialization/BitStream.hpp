#pragma once
// 비트 단위 읽기 · 쓰기 (Serialization 모듈). 네트워크 스냅숏 · 압축 플래그처럼 바이트 경계가 아까운 곳에 쓴다.
// ByteStream (★ 동결) 과 별개의 새 형식이다 — 기존 세이브 · 와이어 바이트에 영향 없음.
//
// 형식: 바이트 안에서 LSB 부터 채운다 (첫 비트 = byte[0] 의 bit 0). 값은 낮은 비트부터 쓴다.
// 마지막 바이트의 남은 비트는 0. 플랫폼 · 엔디안과 무관하게 같은 바이트.
//
//   std::vector<u8> buf;
//   axiontela::BitWriter w(buf);  w.write(5, 3);  w.writeBool(true);  w.write(1000, 10);  w.flush();
//   axiontela::BitReader r(buf);  u64 a = r.read(3);  bool b = r.readBool();  u64 c = r.read(10);
//   if (r.error()) { /* 끝을 넘음 */ }
//
// 오류: 읽기가 끝을 넘으면 플래그를 세우고 이후 모든 읽기는 0. 예외 없음. bits 는 0..64 (넘으면 단언 대신 오류 플래그).
// 스레드 안전: 없음 — 객체 하나를 한 스레드가 쓴다.

#include <span>
#include <vector>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

class BitWriter {
public:
    explicit BitWriter(std::vector<u8>& out) noexcept : m_out(out) {}
    BitWriter(const BitWriter&) = delete;
    BitWriter& operator=(const BitWriter&) = delete;
    ~BitWriter() noexcept {
        try {
            flush();
        } catch (...) {
            m_error = true;
        }
    }

    // value 의 낮은 bits 비트를 쓴다 (bits ≤ 64). 위쪽 비트는 무시한다
    void write(u64 value, unsigned bits) {
        if (m_error) {
            return;
        }
        if (bits > 64) {
            m_error = true;
            return;
        }
        while (bits > 0) {
            const unsigned room = 8 - m_bitCount;
            const unsigned take = bits < room ? bits : room;
            const u64 mask = (take == 64) ? ~u64{0} : ((u64{1} << take) - 1);
            m_pending = static_cast<u8>(m_pending | ((value & mask) << m_bitCount));
            m_bitCount += take;
            value = take == 64 ? 0 : value >> take;
            bits -= take;
            m_totalBits += take;
            if (m_bitCount == 8) {
                m_out.push_back(m_pending);
                m_pending = 0;
                m_bitCount = 0;
            }
        }
    }
    void writeBool(bool v) { write(v ? 1u : 0u, 1); }
    // 부호 있는 값 — zigzag 후 bits 비트
    void writeSigned(i64 v, unsigned bits) {
        write((static_cast<u64>(v) << 1) ^ static_cast<u64>(v >> 63), bits);
    }
    // 다음 쓰기를 바이트 경계에서 시작한다
    void alignToByte() {
        if (m_error) {
            return;
        }
        if (m_bitCount != 0) {
            m_totalBits += 8 - m_bitCount;
            m_out.push_back(m_pending);
            m_pending = 0;
            m_bitCount = 0;
        }
    }
    // 남은 비트를 버퍼에 내보낸다 (소멸자도 부른다). 여러 번 불러도 된다
    void flush() { alignToByte(); }

    [[nodiscard]] u64 bitsWritten() const noexcept { return m_totalBits; }
    [[nodiscard]] bool error() const noexcept { return m_error; }

private:
    std::vector<u8>& m_out;
    u8 m_pending = 0;
    unsigned m_bitCount = 0;
    u64 m_totalBits = 0;
    bool m_error = false;
};

class BitReader {
public:
    explicit BitReader(std::span<const u8> data) noexcept : m_data(data) {}

    [[nodiscard]] u64 read(unsigned bits) noexcept {
        if (m_error || bits > 64 || bits > bitsRemaining()) {
            m_error = true;
            return 0;
        }
        u64 value = 0;
        unsigned produced = 0;
        while (produced < bits) {
            const usize byteIndex = static_cast<usize>(m_position >> 3);
            const unsigned bitIndex = static_cast<unsigned>(m_position & 7);
            const unsigned room = 8 - bitIndex;
            const unsigned need = bits - produced;
            const unsigned take = need < room ? need : room;
            const u64 chunk = (static_cast<u64>(m_data[byteIndex]) >> bitIndex) & ((u64{1} << take) - 1);
            value |= chunk << produced;
            produced += take;
            m_position += take;
        }
        return value;
    }
    [[nodiscard]] bool readBool() noexcept { return read(1) != 0; }
    [[nodiscard]] i64 readSigned(unsigned bits) noexcept {
        const u64 z = read(bits);
        return static_cast<i64>(z >> 1) ^ -static_cast<i64>(z & 1);
    }
    void alignToByte() noexcept {
        if (m_error) {
            return;
        }
        const u64 aligned = (m_position + 7) & ~u64{7};
        if (aligned > static_cast<u64>(m_data.size()) * 8) {
            m_error = true;
            return;
        }
        m_position = aligned;
    }

    [[nodiscard]] u64 bitsRemaining() const noexcept { return static_cast<u64>(m_data.size()) * 8 - m_position; }
    [[nodiscard]] u64 position() const noexcept { return m_position; }
    [[nodiscard]] bool error() const noexcept { return m_error; }

private:
    std::span<const u8> m_data;
    u64 m_position = 0;
    bool m_error = false;
};

} // namespace axiontela
