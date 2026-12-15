#pragma once
// 정렬된 연속 배열 기반 집합 (Collections 모듈).
//
//   axiontela::FlatSet<int> ids;
//   ids.insert(10);
//   ids.insert(3);
//   bool has = ids.contains(10);
//
// 복잡도: 조회 O(log N), 삽입/삭제 O(N), 순회 O(N) (연속 메모리).
// 스레드 안전: 없음 — 단일 스레드 쓰기, 변경 없는 동시 읽기 안전.

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

template <class Key, class Compare = std::less<>>
class FlatSet {
public:
    using key_type = Key;
    using value_type = Key;
    using iterator = typename std::vector<Key>::const_iterator;
    using const_iterator = typename std::vector<Key>::const_iterator;

    FlatSet() = default;
    explicit FlatSet(Compare comp) : m_comp(std::move(comp)) {}

    [[nodiscard]] usize size() const noexcept { return m_keys.size(); }
    [[nodiscard]] bool empty() const noexcept { return m_keys.empty(); }
    [[nodiscard]] usize capacity() const noexcept { return m_keys.capacity(); }

    void reserve(usize n) { m_keys.reserve(n); }
    void clear() noexcept { m_keys.clear(); }

    const_iterator begin() const noexcept { return m_keys.begin(); }
    const_iterator end() const noexcept { return m_keys.end(); }

    template <class K>
    [[nodiscard]] const_iterator find(const K& key) const {
        auto it = std::lower_bound(m_keys.begin(), m_keys.end(), key, m_comp);
        if (it != m_keys.end() && !m_comp(key, *it)) {
            return it;
        }
        return m_keys.end();
    }

    template <class K>
    [[nodiscard]] bool contains(const K& key) const {
        return find(key) != m_keys.end();
    }

    template <class K>
    std::pair<const_iterator, bool> insert(K&& key) {
        auto it = std::lower_bound(m_keys.begin(), m_keys.end(), key, m_comp);
        if (it != m_keys.end() && !m_comp(key, *it)) {
            return {it, false};
        }
        auto inserted = m_keys.emplace(it, std::forward<K>(key));
        return {inserted, true};
    }

    template <class K>
    bool erase(const K& key) {
        auto it = std::lower_bound(m_keys.begin(), m_keys.end(), key, m_comp);
        if (it == m_keys.end() || m_comp(key, *it)) {
            return false;
        }
        m_keys.erase(it);
        return true;
    }

    friend bool operator==(const FlatSet& a, const FlatSet& b) { return a.m_keys == b.m_keys; }

private:
    std::vector<Key> m_keys;
    [[no_unique_address]] Compare m_comp{};
};

} // namespace axiontela
