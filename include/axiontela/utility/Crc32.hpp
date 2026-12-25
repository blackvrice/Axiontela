#pragma once
// CRC-32 (IEEE 802.3) 및 CRC-32C (Castagnoli) 체크섬 유틸리티 (Utility 모듈, v0.3.2).
//
// - 헤더 전용(inline/constexpr 테이블)으로 abi_v0_3 바이너리 호환성을 유지한다.
// - 네트워크 · 저장소 · 아카이브 무결성 검증용 (보안 암호 해시가 아님).

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

namespace detail {

consteval std::array<u32, 256> makeCrc32Table(u32 poly) noexcept {
    std::array<u32, 256> t{};
    for (u32 i = 0; i < 256u; ++i) {
        u32 c = i;
        for (int k = 0; k < 8; ++k) {
            c = (c & 1u) ? (poly ^ (c >> 1u)) : (c >> 1u);
        }
        t[i] = c;
    }
    return t;
}

inline constexpr std::array<u32, 256> kCrc32IeeeTable = makeCrc32Table(0xEDB88320u);
inline constexpr std::array<u32, 256> kCrc32CastagnoliTable = makeCrc32Table(0x82F63B78u);

} // namespace detail

// 스트리밍 CRC-32 (IEEE 802.3)
class Crc32 {
public:
    constexpr void update(std::span<const u8> bytes) noexcept {
        u32 c = m_state;
        for (u8 b : bytes) {
            c = detail::kCrc32IeeeTable[(c ^ b) & 0xFFu] ^ (c >> 8u);
        }
        m_state = c;
    }

    void update(std::span<const std::byte> bytes) noexcept {
        update(std::span<const u8>(reinterpret_cast<const u8*>(bytes.data()), bytes.size()));
    }

    void update(std::string_view text) noexcept {
        update(std::span<const u8>(reinterpret_cast<const u8*>(text.data()), text.size()));
    }

    [[nodiscard]] constexpr u32 value() const noexcept { return m_state ^ 0xFFFFFFFFu; }
    constexpr void reset() noexcept { m_state = 0xFFFFFFFFu; }

private:
    u32 m_state = 0xFFFFFFFFu;
};

// 스트리밍 CRC-32C (Castagnoli)
class Crc32c {
public:
    constexpr void update(std::span<const u8> bytes) noexcept {
        u32 c = m_state;
        for (u8 b : bytes) {
            c = detail::kCrc32CastagnoliTable[(c ^ b) & 0xFFu] ^ (c >> 8u);
        }
        m_state = c;
    }

    void update(std::span<const std::byte> bytes) noexcept {
        update(std::span<const u8>(reinterpret_cast<const u8*>(bytes.data()), bytes.size()));
    }

    void update(std::string_view text) noexcept {
        update(std::span<const u8>(reinterpret_cast<const u8*>(text.data()), text.size()));
    }

    [[nodiscard]] constexpr u32 value() const noexcept { return m_state ^ 0xFFFFFFFFu; }
    constexpr void reset() noexcept { m_state = 0xFFFFFFFFu; }

private:
    u32 m_state = 0xFFFFFFFFu;
};

[[nodiscard]] constexpr u32 crc32(std::span<const u8> bytes) noexcept {
    Crc32 h;
    h.update(bytes);
    return h.value();
}

[[nodiscard]] inline u32 crc32(std::span<const std::byte> bytes) noexcept {
    Crc32 h;
    h.update(bytes);
    return h.value();
}

[[nodiscard]] inline u32 crc32(std::string_view text) noexcept {
    Crc32 h;
    h.update(text);
    return h.value();
}

[[nodiscard]] constexpr u32 crc32c(std::span<const u8> bytes) noexcept {
    Crc32c h;
    h.update(bytes);
    return h.value();
}

[[nodiscard]] inline u32 crc32c(std::span<const std::byte> bytes) noexcept {
    Crc32c h;
    h.update(bytes);
    return h.value();
}

[[nodiscard]] inline u32 crc32c(std::string_view text) noexcept {
    Crc32c h;
    h.update(text);
    return h.value();
}

} // namespace axiontela
