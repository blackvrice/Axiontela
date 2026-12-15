#pragma once
// 희소 집합 (Collections 모듈): u32 키 → 값. 조회 · 삽입 · 삭제 O(1), 값은 연속 배열 (순회가 캐시 친화적).
//
//   axiontela::SparseSet<Health> health;
//   health.insert(entityIndex, Health{100});      // 이미 있으면 덮어쓴다
//   if (Health* h = health.find(entityIndex)) h->value -= 10;
//   health.erase(entityIndex);                    // 마지막 원소를 빈자리로 옮긴다 (순서가 바뀐다)
//   for (usize i = 0; i < health.size(); ++i) use(health.keyAt(i), health.valueAt(i));
//
// 규칙
// - 키는 u32, kInvalidKey (0xFFFFFFFF) 는 쓸 수 없다. 희소 배열은 가장 큰 키 + 1 까지 커진다 (키는 작은 정수여야 한다).
// - erase 는 밀집 순서를 바꾼다 (swap-and-pop). 순서가 결정론에 중요하면 키로 정렬해서 쓴다 — 삽입 · 삭제 순서가 같으면
//   결과 순서도 같다 (결정적).
// - find 가 돌려준 포인터는 다음 insert/erase 까지만 유효하다.
// 스레드 안전: 없음 (한 스레드가 쓴다. 바뀌지 않는 동안 여러 스레드가 읽는 것은 된다).

#include <span>
#include <utility>
#include <vector>

#include <axiontela/base/Types.hpp>
#include <axiontela/diagnostics/Assert.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

template <class T>
class SparseSet {
public:
    static constexpr u32 kInvalidKey = 0xFFFF'FFFFu;

    [[nodiscard]] usize size() const noexcept { return m_dense.size(); }
    [[nodiscard]] bool empty() const noexcept { return m_dense.empty(); }

    [[nodiscard]] bool contains(u32 key) const noexcept {
        return key < m_sparse.size() && m_sparse[key] != kInvalidKey;
    }

    template <class... Args>
    T& emplace(u32 key, Args&&... args) {
        AXIONTELA_ASSERT(key != kInvalidKey, "SparseSet key 0xFFFFFFFF is reserved");
        if (contains(key)) {
            T& existing = m_values[m_sparse[key]];
            existing = T(std::forward<Args>(args)...);
            return existing;
        }
        if (key >= m_sparse.size()) {
            m_sparse.resize(static_cast<usize>(key) + 1, kInvalidKey);
        }
        const u32 index = static_cast<u32>(m_dense.size());
        m_dense.push_back(key);
        try {
            m_values.emplace_back(std::forward<Args>(args)...);
        } catch (...) {
            m_dense.pop_back();
            throw;
        }
        m_sparse[key] = index;
        return m_values.back();
    }
    T& insert(u32 key, const T& value) { return emplace(key, value); }
    T& insert(u32 key, T&& value) { return emplace(key, std::move(value)); }

    // 없으면 false
    bool erase(u32 key) {
        if (!contains(key)) {
            return false;
        }
        const u32 index = m_sparse[key];
        const u32 last = static_cast<u32>(m_dense.size() - 1);
        if (index != last) {
            const u32 movedKey = m_dense[last];
            m_values[index] = std::move(m_values[last]);
            m_dense[index] = movedKey;
            m_sparse[movedKey] = index;
        }
        m_dense.pop_back();
        m_values.pop_back();
        m_sparse[key] = kInvalidKey;
        return true;
    }

    [[nodiscard]] T* find(u32 key) noexcept { return contains(key) ? &m_values[m_sparse[key]] : nullptr; }
    [[nodiscard]] const T* find(u32 key) const noexcept {
        return contains(key) ? &m_values[m_sparse[key]] : nullptr;
    }

    [[nodiscard]] u32 keyAt(usize denseIndex) const noexcept {
        AXIONTELA_ASSERT(denseIndex < m_dense.size(), "SparseSet index out of range");
        return m_dense[denseIndex];
    }
    [[nodiscard]] T& valueAt(usize denseIndex) noexcept {
        AXIONTELA_ASSERT(denseIndex < m_values.size(), "SparseSet index out of range");
        return m_values[denseIndex];
    }
    [[nodiscard]] const T& valueAt(usize denseIndex) const noexcept {
        AXIONTELA_ASSERT(denseIndex < m_values.size(), "SparseSet index out of range");
        return m_values[denseIndex];
    }

    [[nodiscard]] std::span<const u32> keys() const noexcept { return m_dense; }
    [[nodiscard]] std::span<T> values() noexcept { return m_values; }
    [[nodiscard]] std::span<const T> values() const noexcept { return m_values; }

    void clear() noexcept {
        m_sparse.clear();
        m_dense.clear();
        m_values.clear();
    }
    void reserve(usize count) {
        m_dense.reserve(count);
        m_values.reserve(count);
    }
    void shrinkToFit() {
        m_dense.shrink_to_fit();
        m_values.shrink_to_fit();
        while (!m_sparse.empty() && m_sparse.back() == kInvalidKey) {
            m_sparse.pop_back();
        }
        m_sparse.shrink_to_fit();
    }

private:
    std::vector<u32> m_sparse; // 키 → 밀집 인덱스 (없으면 kInvalidKey)
    std::vector<u32> m_dense;  // 밀집 인덱스 → 키
    std::vector<T> m_values;   // 밀집 인덱스 → 값
};

} // namespace axiontela
