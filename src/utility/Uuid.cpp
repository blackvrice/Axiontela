#include <axiontela/utility/Uuid.hpp>

#include <chrono>
#include <cstdint>
#include <functional>
#include <random>
#include <thread>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {
namespace {

int hexValue(char c) noexcept {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

} // namespace

Uuid Uuid::fromRandomBits(u64 high, u64 low) noexcept {
    Uuid u;
    for (usize i = 0; i < 8; ++i) {
        u.bytes[i] = static_cast<u8>(high >> (56 - 8 * i));
        u.bytes[8 + i] = static_cast<u8>(low >> (56 - 8 * i));
    }
    u.bytes[6] = static_cast<u8>((u.bytes[6] & 0x0F) | 0x40); // 버전 4
    u.bytes[8] = static_cast<u8>((u.bytes[8] & 0x3F) | 0x80); // RFC 변형 (10xx)
    return u;
}

Uuid Uuid::generateV4() {
    // random_device 는 느릴 수 있어 스레드마다 한 번만 시드한다.
    // 엔트로피 장치 열기가 실패하더라도 예외를 밖으로 내지 않고 시간·스레드 ID 기반 폴백으로 시드한다.
    thread_local std::mt19937_64 engine = [] {
        try {
            std::random_device rd;
            std::seed_seq seq{rd(), rd(), rd(), rd(), rd(), rd(), rd(), rd()};
            return std::mt19937_64(seq);
        } catch (...) {
            const auto now = static_cast<u64>(std::chrono::steady_clock::now().time_since_epoch().count());
            const auto tid = static_cast<u64>(std::hash<std::thread::id>{}(std::this_thread::get_id()));
            const auto addr = reinterpret_cast<std::uintptr_t>(&now);
            std::seed_seq seq{static_cast<u32>(now), static_cast<u32>(now >> 32), static_cast<u32>(tid),
                              static_cast<u32>(tid >> 32), static_cast<u32>(addr), static_cast<u32>(addr >> 32)};
            return std::mt19937_64(seq);
        }
    }();
    const u64 high = engine();
    const u64 low = engine();
    return fromRandomBits(high, low);
}

Result<Uuid> Uuid::parse(std::string_view text) {
    if (text.size() == 38 && text.front() == '{' && text.back() == '}') {
        text = text.substr(1, 36);
    }
    if (text.size() != 36 || text[8] != '-' || text[13] != '-' || text[18] != '-' || text[23] != '-') {
        return makeError(ErrorCode::ParseError, "UUID must look like xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx",
                         std::string(text));
    }
    Uuid u;
    usize out = 0;
    for (usize i = 0; i < text.size();) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            ++i;
            continue;
        }
        const int hi = hexValue(text[i]);
        const int lo = hexValue(text[i + 1]);
        if (hi < 0 || lo < 0) {
            return makeError(ErrorCode::ParseError, "UUID contains a non-hex digit", std::string(text));
        }
        u.bytes[out++] = static_cast<u8>((hi << 4) | lo);
        i += 2;
    }
    return u;
}

std::string Uuid::toString() const {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string s;
    s.reserve(36);
    for (usize i = 0; i < 16; ++i) {
        if (i == 4 || i == 6 || i == 8 || i == 10) {
            s.push_back('-');
        }
        s.push_back(kHex[bytes[i] >> 4]);
        s.push_back(kHex[bytes[i] & 0x0F]);
    }
    return s;
}

bool Uuid::isNil() const noexcept {
    for (u8 b : bytes) {
        if (b != 0) {
            return false;
        }
    }
    return true;
}

} // namespace axiontela
