#pragma once
// 정렬된 연속 배열 기반 맵 (Collections 모듈).
// 소~중규모 맵에서 std::map / std::unordered_map 대비 메모리 오버헤드가 작고 캐시 지역성이 뛰어나다.
//
//   axiontela::FlatMap<std::string, int> scores;
//   scores.insertOrAssign("alice", 10);
//   if (int* v = scores.find("alice")) { *v += 5; }
//
// 복잡도: 조회 O(log N), 삽입/삭제 O(N), 순회 O(N) (연속 메모리).
// 스레드 안전: 없음 — 단일 스레드 쓰기, 변경 없는 동시 읽기 안전.

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

template <class Key, class Value, class Compare = std::less<>>
class FlatMap {
public:
    using key_type = Key;
    using mapped_type = Value;
    using value_type = std::pair<Key, Value>;
    using iterator = typename std::vector<value_type>::iterator;
    using const_iterator = typename std::vector<value_type>::const_iterator;

    FlatMap() = default;
    explicit FlatMap(Compare comp) : m_comp(std::move(comp)) {}

    [[nodiscard]] usize size() const noexcept { return m_entries.size(); }
    [[nodiscard]] bool empty() const noexcept { return m_entries.empty(); }
    [[nodiscard]] usize capacity() const noexcept { return m_entries.capacity(); }

    void reserve(usize n) { m_entries.reserve(n); }
    void clear() noexcept { m_entries.clear(); }

    iterator begin() noexcept { return m_entries.begin(); }
    iterator end() noexcept { return m_entries.end(); }
    const_iterator begin() const noexcept { return m_entries.begin(); }
    const_iterator end() const noexcept { return m_entries.end(); }

    template <class K>
    [[nodiscard]] iterator lowerBound(const K& key) {
        return std::lower_bound(m_entries.begin(), m_entries.end(), key,
                                [this](const value_type& entry, const K& k) { return m_comp(entry.first, k); });
    }
    template <class K>
    [[nodiscard]] const_iterator lowerBound(const K& key) const {
        return std::lower_bound(m_entries.begin(), m_entries.end(), key,
                                [this](const value_type& entry, const K& k) { return m_comp(entry.first, k); });
    }

    template <class K>
    [[nodiscard]] Value* find(const K& key) {
        auto it = lowerBound(key);
        if (it != m_entries.end() && !m_comp(key, it->first)) {
            return &it->second;
        }
        return nullptr;
    }
    template <class K>
    [[nodiscard]] const Value* find(const K& key) const {
        auto it = lowerBound(key);
        if (it != m_entries.end() && !m_comp(key, it->first)) {
            return &it->second;
        }
        return nullptr;
    }

    template <class K>
    [[nodiscard]] bool contains(const K& key) const {
        return find(key) != nullptr;
    }

    // 키가 없으면 삽입하고 {iterator, true}, 이미 있으면 값만 교체하지 않고 {iterator, false}.
    template <class K, class... Args>
    std::pair<iterator, bool> tryEmplace(K&& key, Args&&... args) {
        auto it = lowerBound(key);
        if (it != m_entries.end() && !m_comp(key, it->first)) {
            return {it, false};
        }
        auto inserted = m_entries.emplace(it, std::piecewise_construct, std::forward_as_tuple(std::forward<K>(key)),
                                          std::forward_as_tuple(std::forward<Args>(args)...));
        return {inserted, true};
    }

    template <class K, class V>
    std::pair<iterator, bool> insertOrAssign(K&& key, V&& value) {
        auto it = lowerBound(key);
        if (it != m_entries.end() && !m_comp(key, it->first)) {
            it->second = std::forward<V>(value);
            return {it, false};
        }
        auto inserted = m_entries.emplace(it, std::forward<K>(key), std::forward<V>(value));
        return {inserted, true};
    }

    template <class K>
    bool erase(const K& key) {
        auto it = lowerBound(key);
        if (it == m_entries.end() || m_comp(key, it->first)) {
            return false;
        }
        m_entries.erase(it);
        return true;
    }

    Value& operator[](const Key& key) { return tryEmplace(key).first->second; }
    Value& operator[](Key&& key) { return tryEmplace(std::move(key)).first->second; }

    friend bool operator==(const FlatMap& a, const FlatMap& b) { return a.m_entries == b.m_entries; }

private:
    std::vector<value_type> m_entries;
    [[no_unique_address]] Compare m_comp{};
};

} // namespace axiontela
