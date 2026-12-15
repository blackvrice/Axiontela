#pragma once
// 포인터 · 참조 안정성이 보장되는 청크 기반 벡터 (Collections 모듈).
// 원소가 추가되어도 기존 청크를 재할당/이동하지 않으므로 push_back/emplace_back 이후에도 기존 원소의 포인터와 참조가
// 무효화되지 않는다.
//
//   axiontela::StableVector<Node, 64> nodes;
//   Node& a = nodes.emplace_back(1);
//   for (int i = 0; i < 1000; ++i) nodes.emplace_back(i);
//   // &a 는 여전히 유효하다!
//
// 스레드 안전: 없음 — 단일 스레드 쓰기, 변경 없는 동시 읽기 안전.

#include <cstddef>
#include <iterator>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

#include <axiontela/base/Types.hpp>
#include <axiontela/diagnostics/Assert.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

template <class T, usize ChunkSize = 64>
class StableVector {
    static_assert(ChunkSize > 0, "StableVector ChunkSize must be at least 1");

public:
    using value_type = T;
    using size_type = usize;

    StableVector() noexcept = default;
    StableVector(const StableVector& other) : StableVector() {
        for (const T& v : other) {
            (void)emplace_back(v);
        }
    }
    StableVector(StableVector&& other) noexcept
        : m_chunks(std::move(other.m_chunks)), m_size(std::exchange(other.m_size, 0)) {}

    StableVector& operator=(const StableVector& other) {
        if (this != &other) {
            clear();
            for (const T& v : other) {
                (void)emplace_back(v);
            }
        }
        return *this;
    }

    StableVector& operator=(StableVector&& other) noexcept {
        if (this != &other) {
            clear();
            m_chunks = std::move(other.m_chunks);
            m_size = std::exchange(other.m_size, 0);
        }
        return *this;
    }

    ~StableVector() { clear(); }

    [[nodiscard]] usize size() const noexcept { return m_size; }
    [[nodiscard]] bool empty() const noexcept { return m_size == 0; }
    [[nodiscard]] usize capacity() const noexcept { return m_chunks.size() * ChunkSize; }
    [[nodiscard]] static constexpr usize chunkSize() noexcept { return ChunkSize; }

    template <class... Args>
    T& emplace_back(Args&&... args) {
        const usize chunkIdx = m_size / ChunkSize;
        const usize elemIdx = m_size % ChunkSize;
        if (chunkIdx == m_chunks.size()) {
            m_chunks.push_back(std::make_unique<Chunk>());
        }
        T* dst = m_chunks[chunkIdx]->rawSlot(elemIdx);
        ::new (static_cast<void*>(dst)) T(std::forward<Args>(args)...);
        ++m_size;
        return *m_chunks[chunkIdx]->slot(elemIdx);
    }

    T& push_back(const T& v) { return emplace_back(v); }
    T& push_back(T&& v) { return emplace_back(std::move(v)); }

    void pop_back() noexcept {
        AXIONTELA_ASSERT(m_size > 0, "pop_back on empty StableVector");
        --m_size;
        std::destroy_at(m_chunks[m_size / ChunkSize]->slot(m_size % ChunkSize));
    }

    void clear() noexcept {
        while (m_size > 0) {
            pop_back();
        }
        m_chunks.clear();
    }

    T& operator[](usize i) noexcept {
        AXIONTELA_ASSERT(i < m_size, "StableVector index out of range");
        return *m_chunks[i / ChunkSize]->slot(i % ChunkSize);
    }
    const T& operator[](usize i) const noexcept {
        AXIONTELA_ASSERT(i < m_size, "StableVector index out of range");
        return *m_chunks[i / ChunkSize]->slot(i % ChunkSize);
    }

    T& front() noexcept { return (*this)[0]; }
    const T& front() const noexcept { return (*this)[0]; }
    T& back() noexcept { return (*this)[m_size - 1]; }
    const T& back() const noexcept { return (*this)[m_size - 1]; }

    template <bool Const>
    class Iterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = std::conditional_t<Const, const T*, T*>;
        using reference = std::conditional_t<Const, const T&, T&>;
        using Owner = std::conditional_t<Const, const StableVector, StableVector>;

        Iterator() noexcept = default;
        Iterator(Owner* owner, usize index) noexcept : m_owner(owner), m_index(index) {}
        reference operator*() const noexcept { return (*m_owner)[m_index]; }
        pointer operator->() const noexcept { return &(*m_owner)[m_index]; }
        Iterator& operator++() noexcept {
            ++m_index;
            return *this;
        }
        Iterator operator++(int) noexcept {
            Iterator copy = *this;
            ++m_index;
            return copy;
        }
        friend bool operator==(const Iterator& a, const Iterator& b) noexcept {
            return a.m_owner == b.m_owner && a.m_index == b.m_index;
        }

    private:
        Owner* m_owner = nullptr;
        usize m_index = 0;
    };

    Iterator<false> begin() noexcept { return {this, 0}; }
    Iterator<false> end() noexcept { return {this, m_size}; }
    Iterator<true> begin() const noexcept { return {this, 0}; }
    Iterator<true> end() const noexcept { return {this, m_size}; }

private:
    struct Chunk {
        alignas(T) std::byte storage[ChunkSize * sizeof(T)];
        T* rawSlot(usize i) noexcept { return reinterpret_cast<T*>(storage + i * sizeof(T)); }
        T* slot(usize i) noexcept { return std::launder(rawSlot(i)); }
        const T* slot(usize i) const noexcept {
            return std::launder(reinterpret_cast<const T*>(storage + i * sizeof(T)));
        }
    };

    std::vector<std::unique_ptr<Chunk>> m_chunks;
    usize m_size = 0;
};

} // namespace axiontela
