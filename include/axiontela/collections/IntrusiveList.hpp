#pragma once
// 침습형 이중 연결 리스트 (Collections 모듈).
// 노드 객체가 IntrusiveListHook 을 직접 품고 있어 힙 할당이 전혀 없으며, 노드 포인터만으로 O(1) 삽입 · 제거가 가능하다.
// 할당기 · 타이머 큐 · 스케줄러처럼 동적 할당을 피해야 하는 곳에 쓴다.
//
//   struct TaskNode {
//       int id = 0;
//       axiontela::IntrusiveListHook hook;
//   };
//   axiontela::IntrusiveList<TaskNode, &TaskNode::hook> list;
//   TaskNode a{1}, b{2};
//   list.pushBack(a);
//   list.pushBack(b);
//   list.erase(a);
//
// 규칙:
// - 리스트는 노드를 소유하지 않는다 — 노드는 리스트에서 제거된 뒤 파괴되어야 한다.
// - 같은 훅을 동시에 두 리스트에 넣으면 안 된다 (단언).
// 스레드 안전: 없음 — 단일 스레드 전용.

#include <cstddef>
#include <iterator>
#include <type_traits>

#include <axiontela/base/Types.hpp>
#include <axiontela/diagnostics/Assert.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

struct IntrusiveListHook {
    IntrusiveListHook* prev = nullptr;
    IntrusiveListHook* next = nullptr;

    [[nodiscard]] bool linked() const noexcept { return prev != nullptr || next != nullptr; }
};

template <class T, IntrusiveListHook T::*HookMember>
class IntrusiveList {
public:
    IntrusiveList() noexcept { resetSentinel(); }
    IntrusiveList(const IntrusiveList&) = delete;
    IntrusiveList& operator=(const IntrusiveList&) = delete;

    IntrusiveList(IntrusiveList&& other) noexcept {
        resetSentinel();
        stealFrom(other);
    }

    IntrusiveList& operator=(IntrusiveList&& other) noexcept {
        if (this != &other) {
            clear();
            stealFrom(other);
        }
        return *this;
    }

    ~IntrusiveList() { clear(); }

    [[nodiscard]] usize size() const noexcept { return m_size; }
    [[nodiscard]] bool empty() const noexcept { return m_size == 0; }

    void pushBack(T& node) noexcept {
        IntrusiveListHook* h = &(node.*HookMember);
        AXIONTELA_ASSERT(!h->linked(), "IntrusiveList node is already linked");
        IntrusiveListHook* last = m_sentinel.prev;
        h->prev = last;
        h->next = &m_sentinel;
        last->next = h;
        m_sentinel.prev = h;
        ++m_size;
    }

    void pushFront(T& node) noexcept {
        IntrusiveListHook* h = &(node.*HookMember);
        AXIONTELA_ASSERT(!h->linked(), "IntrusiveList node is already linked");
        IntrusiveListHook* first = m_sentinel.next;
        h->prev = &m_sentinel;
        h->next = first;
        first->prev = h;
        m_sentinel.next = h;
        ++m_size;
    }

    void erase(T& node) noexcept {
        IntrusiveListHook* h = &(node.*HookMember);
        AXIONTELA_ASSERT(h->linked() && m_size > 0, "IntrusiveList node is not linked");
        h->prev->next = h->next;
        h->next->prev = h->prev;
        h->prev = nullptr;
        h->next = nullptr;
        --m_size;
    }

    T& front() noexcept {
        AXIONTELA_ASSERT(!empty(), "front() on empty IntrusiveList");
        return *nodeFromHook(m_sentinel.next);
    }
    const T& front() const noexcept {
        AXIONTELA_ASSERT(!empty(), "front() on empty IntrusiveList");
        return *nodeFromHook(m_sentinel.next);
    }
    T& back() noexcept {
        AXIONTELA_ASSERT(!empty(), "back() on empty IntrusiveList");
        return *nodeFromHook(m_sentinel.prev);
    }
    const T& back() const noexcept {
        AXIONTELA_ASSERT(!empty(), "back() on empty IntrusiveList");
        return *nodeFromHook(m_sentinel.prev);
    }

    T* popFront() noexcept {
        if (empty()) {
            return nullptr;
        }
        T* node = nodeFromHook(m_sentinel.next);
        erase(*node);
        return node;
    }

    T* popBack() noexcept {
        if (empty()) {
            return nullptr;
        }
        T* node = nodeFromHook(m_sentinel.prev);
        erase(*node);
        return node;
    }

    void clear() noexcept {
        IntrusiveListHook* cur = m_sentinel.next;
        while (cur != &m_sentinel) {
            IntrusiveListHook* next = cur->next;
            cur->prev = nullptr;
            cur->next = nullptr;
            cur = next;
        }
        resetSentinel();
        m_size = 0;
    }

    template <bool Const>
    class Iterator {
    public:
        using iterator_category = std::bidirectional_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = std::conditional_t<Const, const T*, T*>;
        using reference = std::conditional_t<Const, const T&, T&>;
        using HookPtr = std::conditional_t<Const, const IntrusiveListHook*, IntrusiveListHook*>;

        Iterator() noexcept = default;
        explicit Iterator(HookPtr hook) noexcept : m_hook(hook) {}
        reference operator*() const noexcept { return *nodeFromHook(m_hook); }
        pointer operator->() const noexcept { return nodeFromHook(m_hook); }
        Iterator& operator++() noexcept {
            m_hook = m_hook->next;
            return *this;
        }
        Iterator operator++(int) noexcept {
            Iterator copy = *this;
            m_hook = m_hook->next;
            return copy;
        }
        Iterator& operator--() noexcept {
            m_hook = m_hook->prev;
            return *this;
        }
        friend bool operator==(const Iterator& a, const Iterator& b) noexcept { return a.m_hook == b.m_hook; }

    private:
        HookPtr m_hook = nullptr;
    };

    Iterator<false> begin() noexcept { return Iterator<false>(m_sentinel.next); }
    Iterator<false> end() noexcept { return Iterator<false>(&m_sentinel); }
    Iterator<true> begin() const noexcept { return Iterator<true>(m_sentinel.next); }
    Iterator<true> end() const noexcept { return Iterator<true>(&m_sentinel); }

private:
    void resetSentinel() noexcept {
        m_sentinel.prev = &m_sentinel;
        m_sentinel.next = &m_sentinel;
    }

    void stealFrom(IntrusiveList& other) noexcept {
        if (other.empty()) {
            return;
        }
        m_sentinel.next = other.m_sentinel.next;
        m_sentinel.prev = other.m_sentinel.prev;
        m_sentinel.next->prev = &m_sentinel;
        m_sentinel.prev->next = &m_sentinel;
        m_size = other.m_size;
        other.resetSentinel();
        other.m_size = 0;
    }

    static usize hookOffset() noexcept {
        // 표준 레이아웃이 아닌 타입에서도 안전하게 오프셋을 구하기 위해 null 이 아닌 정렬 주소 차이를 계산한다.
        alignas(T) static const std::byte dummy[sizeof(T)]{};
        const auto* base = reinterpret_cast<const T*>(dummy);
        const auto* member = &(base->*HookMember);
        return static_cast<usize>(reinterpret_cast<const std::byte*>(member) - dummy);
    }

    static T* nodeFromHook(IntrusiveListHook* h) noexcept {
        return reinterpret_cast<T*>(reinterpret_cast<std::byte*>(h) - hookOffset());
    }
    static const T* nodeFromHook(const IntrusiveListHook* h) noexcept {
        return reinterpret_cast<const T*>(reinterpret_cast<const std::byte*>(h) - hookOffset());
    }

    IntrusiveListHook m_sentinel{};
    usize m_size = 0;
};

} // namespace axiontela
