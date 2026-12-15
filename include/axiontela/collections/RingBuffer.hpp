#pragma once
// 고정 용량 원형 버퍼 (Collections 모듈). 객체 안에 N 개를 저장한다 — 힙 할당 없음.
//
//   axiontela::RingBuffer<Sample, 64> history;
//   history.pushOverwrite(s);          // 가득 차면 가장 오래된 것을 버린다
//   if (!history.tryPush(s)) { ... }   // 가득 차면 false (내용 유지)
//   Sample oldest = history.popFront();
//   for (const Sample& x : history) { ... }   // 오래된 것부터
//
// 규칙: 인덱스 0 = 가장 오래된 원소. 빈 버퍼의 front/back/popFront 는 단언 (프로그래머 오류).
// 스레드 안전: 없음 (한 스레드가 쓴다). 생산자 · 소비자 큐가 필요하면 [계획] Threading 의 SPSC 큐를 쓴다.
// 성능: 모든 연산 O(1), 인덱스 계산은 나머지 연산 대신 비교 한 번.

#include <cstddef>
#include <iterator>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

#include <axiontela/base/Types.hpp>
#include <axiontela/diagnostics/Assert.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

template <class T, usize N>
class RingBuffer {
    static_assert(N > 0, "RingBuffer capacity must be at least 1");

public:
    using value_type = T;
    using size_type = usize;

    RingBuffer() noexcept = default;
    RingBuffer(const RingBuffer& other) : RingBuffer() {
        for (const T& v : other) {
            pushBack(v);
        }
    }
    RingBuffer(RingBuffer&& other) noexcept(std::is_nothrow_move_constructible_v<T>) : RingBuffer() {
        for (T& v : other) {
            pushBack(std::move(v));
        }
        other.clear();
    }
    RingBuffer& operator=(const RingBuffer& other) {
        if (this != &other) {
            clear();
            for (const T& v : other) {
                pushBack(v);
            }
        }
        return *this;
    }
    RingBuffer& operator=(RingBuffer&& other) noexcept(std::is_nothrow_move_constructible_v<T>) {
        if (this != &other) {
            clear();
            for (T& v : other) {
                pushBack(std::move(v));
            }
            other.clear();
        }
        return *this;
    }
    ~RingBuffer() { clear(); }

    [[nodiscard]] static constexpr usize capacity() noexcept { return N; }
    [[nodiscard]] usize size() const noexcept { return m_size; }
    [[nodiscard]] bool empty() const noexcept { return m_size == 0; }
    [[nodiscard]] bool full() const noexcept { return m_size == N; }

    // 가득 찼으면 false (아무것도 바꾸지 않는다)
    template <class... Args>
    bool tryEmplace(Args&&... args) {
        if (full()) {
            return false;
        }
        ::new (static_cast<void*>(rawSlot(physical(m_size)))) T(std::forward<Args>(args)...);
        ++m_size;
        return true;
    }
    bool tryPush(const T& v) { return tryEmplace(v); }
    bool tryPush(T&& v) { return tryEmplace(std::move(v)); }

    // 가득 찼으면 가장 오래된 원소를 버리고 넣는다
    template <class... Args>
    T& emplaceOverwrite(Args&&... args) {
        if (full()) {
            if constexpr (std::is_move_constructible_v<T>) {
                // args 가 front() 를 참조할 수 있으므로(rb.pushOverwrite(rb.front())) 먼저 임시 객체를 만든 뒤 제거한다.
                T temp(std::forward<Args>(args)...);
                dropFront();
                (void)tryEmplace(std::move(temp));
                return back();
            } else {
                dropFront();
            }
        }
        (void)tryEmplace(std::forward<Args>(args)...);
        return back();
    }
    T& pushOverwrite(const T& v) { return emplaceOverwrite(v); }
    T& pushOverwrite(T&& v) { return emplaceOverwrite(std::move(v)); }

    // 가득 찬 상태의 pushBack 은 단언 (용량이 정해진 계약에서 넘침은 버그)
    T& pushBack(const T& v) {
        AXIONTELA_ASSERT(!full(), "RingBuffer overflow");
        (void)tryEmplace(v);
        return back();
    }
    T& pushBack(T&& v) {
        AXIONTELA_ASSERT(!full(), "RingBuffer overflow");
        (void)tryEmplace(std::move(v));
        return back();
    }

    T popFront() {
        AXIONTELA_ASSERT(!empty(), "popFront on empty RingBuffer");
        T* p = slot(m_head);
        T out = std::move(*p);
        std::destroy_at(p);
        m_head = advance(m_head, 1);
        --m_size;
        return out;
    }
    void dropFront() noexcept {
        AXIONTELA_ASSERT(!empty(), "dropFront on empty RingBuffer");
        std::destroy_at(slot(m_head));
        m_head = advance(m_head, 1);
        --m_size;
    }

    void clear() noexcept {
        while (m_size > 0) {
            dropFront();
        }
        m_head = 0;
    }

    T& operator[](usize i) noexcept {
        AXIONTELA_ASSERT(i < m_size, "RingBuffer index out of range");
        return *slot(physical(i));
    }
    const T& operator[](usize i) const noexcept {
        AXIONTELA_ASSERT(i < m_size, "RingBuffer index out of range");
        return *slot(physical(i));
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
        using Owner = std::conditional_t<Const, const RingBuffer, RingBuffer>;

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
    static constexpr usize advance(usize index, usize by) noexcept {
        const usize next = index + by;
        return next >= N ? next - N : next;
    }
    usize physical(usize logical) const noexcept { return advance(m_head, logical); }
    T* rawSlot(usize i) noexcept { return reinterpret_cast<T*>(m_storage + i * sizeof(T)); }
    T* slot(usize i) noexcept { return std::launder(rawSlot(i)); }
    const T* slot(usize i) const noexcept {
        return std::launder(reinterpret_cast<const T*>(m_storage + i * sizeof(T)));
    }

    alignas(T) std::byte m_storage[N * sizeof(T)];
    usize m_head = 0;
    usize m_size = 0;
};

} // namespace axiontela
