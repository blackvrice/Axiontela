#pragma once
// 고정 최대 용량 벡터 (Collections 모듈). 힙 할당이 전혀 없다 — 임베디드 · 실시간 핫 루프용.
//
//   axiontela::StaticVector<int, 16> v;
//   if (!v.tryPushBack(42)) { /* 가득 참 */ }
//   v.push_back(7); // 넘치면 단언
//
// 규칙: 용량 N 을 넘겨도 힙으로 넘어가지 않는다 (힙 전환이 필요하면 SmallVector 사용).
// 스레드 안전: 없음 — 단일 스레드 전용.

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

#include <axiontela/base/Types.hpp>
#include <axiontela/diagnostics/Assert.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

template <class T, usize N>
class StaticVector {
    static_assert(N > 0, "StaticVector capacity must be at least 1");

public:
    using value_type = T;
    using size_type = usize;
    using iterator = T*;
    using const_iterator = const T*;

    StaticVector() noexcept = default;

    StaticVector(std::initializer_list<T> init) : StaticVector() {
        AXIONTELA_ASSERT(init.size() <= N, "StaticVector initializer exceeds capacity");
        for (const T& v : init) {
            if (!tryPushBack(v)) {
                break;
            }
        }
    }

    StaticVector(const StaticVector& other) : StaticVector() {
        for (const T& v : other) {
            (void)tryEmplaceBack(v);
        }
    }

    StaticVector(StaticVector&& other) noexcept(std::is_nothrow_move_constructible_v<T>) : StaticVector() {
        for (T& v : other) {
            (void)tryEmplaceBack(std::move(v));
        }
        other.clear();
    }

    StaticVector& operator=(const StaticVector& other) {
        if (this != &other) {
            clear();
            for (const T& v : other) {
                (void)tryEmplaceBack(v);
            }
        }
        return *this;
    }

    StaticVector& operator=(StaticVector&& other) noexcept(std::is_nothrow_move_constructible_v<T>) {
        if (this != &other) {
            clear();
            for (T& v : other) {
                (void)tryEmplaceBack(std::move(v));
            }
            other.clear();
        }
        return *this;
    }

    ~StaticVector() { clear(); }

    [[nodiscard]] T* data() noexcept { return rawData(); }
    [[nodiscard]] const T* data() const noexcept { return rawData(); }
    [[nodiscard]] usize size() const noexcept { return m_size; }
    [[nodiscard]] static constexpr usize capacity() noexcept { return N; }
    [[nodiscard]] bool empty() const noexcept { return m_size == 0; }
    [[nodiscard]] bool full() const noexcept { return m_size == N; }

    T& operator[](usize i) noexcept {
        AXIONTELA_ASSERT(i < m_size, "StaticVector index out of range");
        return *slot(i);
    }
    const T& operator[](usize i) const noexcept {
        AXIONTELA_ASSERT(i < m_size, "StaticVector index out of range");
        return *slot(i);
    }
    T& front() noexcept { return (*this)[0]; }
    const T& front() const noexcept { return (*this)[0]; }
    T& back() noexcept { return (*this)[m_size - 1]; }
    const T& back() const noexcept { return (*this)[m_size - 1]; }

    iterator begin() noexcept { return rawData(); }
    iterator end() noexcept { return rawData() + m_size; }
    const_iterator begin() const noexcept { return rawData(); }
    const_iterator end() const noexcept { return rawData() + m_size; }

    template <class... Args>
    bool tryEmplaceBack(Args&&... args) {
        if (m_size >= N) {
            return false;
        }
        ::new (static_cast<void*>(rawData() + m_size)) T(std::forward<Args>(args)...);
        ++m_size;
        return true;
    }
    bool tryPushBack(const T& v) { return tryEmplaceBack(v); }
    bool tryPushBack(T&& v) { return tryEmplaceBack(std::move(v)); }

    template <class... Args>
    T& emplace_back(Args&&... args) {
        AXIONTELA_ASSERT(m_size < N, "StaticVector overflow");
        (void)tryEmplaceBack(std::forward<Args>(args)...);
        return back();
    }
    void push_back(const T& v) { (void)emplace_back(v); }
    void push_back(T&& v) { (void)emplace_back(std::move(v)); }

    void pop_back() noexcept {
        AXIONTELA_ASSERT(m_size > 0, "pop_back on empty StaticVector");
        --m_size;
        std::destroy_at(slot(m_size));
    }

    void clear() noexcept {
        while (m_size > 0) {
            pop_back();
        }
    }

    void eraseUnordered(usize i) {
        AXIONTELA_ASSERT(i < m_size, "StaticVector eraseUnordered index out of range");
        if (i != m_size - 1) {
            (*this)[i] = std::move((*this)[m_size - 1]);
        }
        pop_back();
    }

    friend bool operator==(const StaticVector& a, const StaticVector& b) {
        return a.m_size == b.m_size && std::equal(a.begin(), a.end(), b.begin());
    }

private:
    T* rawData() noexcept { return reinterpret_cast<T*>(m_storage); }
    const T* rawData() const noexcept { return reinterpret_cast<const T*>(m_storage); }
    T* slot(usize i) noexcept { return std::launder(rawData() + i); }
    const T* slot(usize i) const noexcept { return std::launder(rawData() + i); }

    alignas(T) std::byte m_storage[N * sizeof(T)];
    usize m_size = 0;
};

} // namespace axiontela
