#pragma once
// 정수 인덱스 자유 목록 (Collections 모듈).
// O(1) 인덱스 할당 및 재활용을 제공한다 (슬롯 풀 · 리소스 인덱스 테이블용).
//
//   axiontela::FreeList list;
//   u32 a = list.acquire();
//   u32 b = list.acquire();
//   list.release(a);
//   u32 c = list.acquire(); // a 를 재사용
//
// 스레드 안전: 없음 — 단일 스레드 전용.

#include <vector>

#include <axiontela/base/Types.hpp>
#include <axiontela/diagnostics/Assert.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

class FreeList {
public:
    static constexpr u32 kInvalidIndex = 0xFFFF'FFFFu;

    void reserve(usize capacity) {
        m_occupied.reserve(capacity);
        m_free.reserve(capacity);
    }

    // 새 인덱스를 할당하거나 해제된 인덱스를 LIFO 로 재사용한다.
    [[nodiscard]] u32 acquire() {
        if (!m_free.empty()) {
            const u32 idx = m_free.back();
            m_free.pop_back();
            m_occupied[idx] = 1;
            ++m_live;
            return idx;
        }
        AXIONTELA_ASSERT(m_occupied.size() < static_cast<usize>(kInvalidIndex), "FreeList index overflow");
        const u32 idx = static_cast<u32>(m_occupied.size());
        m_occupied.push_back(1);
        ++m_live;
        return idx;
    }

    // 이미 해제되었거나 범위 밖이면 false.
    bool release(u32 index) {
        if (index >= m_occupied.size() || m_occupied[index] == 0) {
            return false;
        }
        m_occupied[index] = 0;
        m_free.push_back(index);
        --m_live;
        return true;
    }

    [[nodiscard]] bool isAllocated(u32 index) const noexcept {
        return index < m_occupied.size() && m_occupied[index] != 0;
    }

    [[nodiscard]] usize liveCount() const noexcept { return m_live; }
    [[nodiscard]] usize capacity() const noexcept { return m_occupied.size(); }
    [[nodiscard]] bool empty() const noexcept { return m_live == 0; }

    void clear() noexcept {
        m_occupied.clear();
        m_free.clear();
        m_live = 0;
    }

private:
    std::vector<u8> m_occupied;
    std::vector<u32> m_free;
    usize m_live = 0;
};

} // namespace axiontela
