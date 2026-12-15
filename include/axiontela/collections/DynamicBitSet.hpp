#pragma once
// 동적 크기 비트셋 (Collections 모듈).
// u64 워드 배열로 저장하여 std::vector<bool> 대비 popcount · 첫 1/0 비트 탐색 · 워드 단위 논리 연산이 빠르다.
//
//   axiontela::DynamicBitSet bits(128);
//   bits.set(5);
//   bits.set(70);
//   usize n = bits.count();             // 2
//   auto first = bits.findFirstSet();   // 5
//
// 스레드 안전: 없음 — 단일 스레드 쓰기, 변경 없는 동시 읽기 안전.

#include <algorithm>
#include <bit>
#include <optional>
#include <vector>

#include <axiontela/base/Types.hpp>
#include <axiontela/diagnostics/Assert.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

class DynamicBitSet {
public:
    static constexpr usize kWordBits = 64;

    DynamicBitSet() noexcept = default;
    explicit DynamicBitSet(usize bitCount, bool initialValue = false) { resize(bitCount, initialValue); }

    [[nodiscard]] usize size() const noexcept { return m_bitCount; }
    [[nodiscard]] bool empty() const noexcept { return m_bitCount == 0; }
    [[nodiscard]] usize wordCount() const noexcept { return m_words.size(); }

    void resize(usize bitCount, bool value = false) {
        const usize oldBits = m_bitCount;
        const usize newWords = (bitCount + kWordBits - 1) / kWordBits;
        const u64 fillWord = value ? ~u64{0} : u64{0};
        if (bitCount > oldBits && value && !m_words.empty()) {
            const usize tail = oldBits % kWordBits;
            if (tail != 0) {
                m_words.back() |= (~u64{0}) << tail;
            }
        }
        m_words.resize(newWords, fillWord);
        m_bitCount = bitCount;
        maskUnusedTail();
    }

    void clear() noexcept {
        m_words.clear();
        m_bitCount = 0;
    }

    void set(usize index, bool value = true) noexcept {
        AXIONTELA_ASSERT(index < m_bitCount, "DynamicBitSet index out of range");
        const u64 mask = u64{1} << (index % kWordBits);
        if (value) {
            m_words[index / kWordBits] |= mask;
        } else {
            m_words[index / kWordBits] &= ~mask;
        }
    }

    void reset(usize index) noexcept { set(index, false); }

    void flip(usize index) noexcept {
        AXIONTELA_ASSERT(index < m_bitCount, "DynamicBitSet index out of range");
        m_words[index / kWordBits] ^= (u64{1} << (index % kWordBits));
    }

    void setAll() noexcept {
        std::fill(m_words.begin(), m_words.end(), ~u64{0});
        maskUnusedTail();
    }

    void resetAll() noexcept { std::fill(m_words.begin(), m_words.end(), u64{0}); }

    [[nodiscard]] bool test(usize index) const noexcept {
        AXIONTELA_ASSERT(index < m_bitCount, "DynamicBitSet index out of range");
        return ((m_words[index / kWordBits] >> (index % kWordBits)) & u64{1}) != 0;
    }

    [[nodiscard]] usize count() const noexcept {
        usize total = 0;
        for (u64 w : m_words) {
            total += static_cast<usize>(std::popcount(w));
        }
        return total;
    }

    [[nodiscard]] bool any() const noexcept {
        for (u64 w : m_words) {
            if (w != 0) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool none() const noexcept { return !any(); }
    [[nodiscard]] bool all() const noexcept { return count() == m_bitCount; }

    // 가장 낮은 인덱스의 1 비트를 찾는다 (없으면 nullopt).
    [[nodiscard]] std::optional<usize> findFirstSet() const noexcept {
        for (usize i = 0; i < m_words.size(); ++i) {
            if (m_words[i] != 0) {
                return i * kWordBits + static_cast<usize>(std::countr_zero(m_words[i]));
            }
        }
        return std::nullopt;
    }

    // 가장 낮은 인덱스의 0 비트를 찾는다 (없으면 nullopt).
    [[nodiscard]] std::optional<usize> findFirstZero() const noexcept {
        for (usize i = 0; i < m_words.size(); ++i) {
            const u64 inv = ~m_words[i];
            if (inv != 0) {
                const usize idx = i * kWordBits + static_cast<usize>(std::countr_zero(inv));
                return idx < m_bitCount ? std::optional<usize>(idx) : std::nullopt;
            }
        }
        return std::nullopt;
    }

    DynamicBitSet& operator&=(const DynamicBitSet& other) noexcept {
        AXIONTELA_ASSERT(m_bitCount == other.m_bitCount, "DynamicBitSet size mismatch");
        for (usize i = 0; i < m_words.size(); ++i) {
            m_words[i] &= other.m_words[i];
        }
        return *this;
    }
    DynamicBitSet& operator|=(const DynamicBitSet& other) noexcept {
        AXIONTELA_ASSERT(m_bitCount == other.m_bitCount, "DynamicBitSet size mismatch");
        for (usize i = 0; i < m_words.size(); ++i) {
            m_words[i] |= other.m_words[i];
        }
        return *this;
    }
    DynamicBitSet& operator^=(const DynamicBitSet& other) noexcept {
        AXIONTELA_ASSERT(m_bitCount == other.m_bitCount, "DynamicBitSet size mismatch");
        for (usize i = 0; i < m_words.size(); ++i) {
            m_words[i] ^= other.m_words[i];
        }
        maskUnusedTail();
        return *this;
    }

    friend bool operator==(const DynamicBitSet& a, const DynamicBitSet& b) noexcept {
        return a.m_bitCount == b.m_bitCount && a.m_words == b.m_words;
    }

private:
    void maskUnusedTail() noexcept {
        const usize tail = m_bitCount % kWordBits;
        if (tail != 0 && !m_words.empty()) {
            m_words.back() &= (u64{1} << tail) - 1;
        }
    }

    std::vector<u64> m_words;
    usize m_bitCount = 0;
};

} // namespace axiontela
