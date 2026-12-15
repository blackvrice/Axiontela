#pragma once
// 선형 · 스택 · 스크래치 · 스레드 로컬 할당기 (Memory 모듈).
//
//   // 1) 고정 버퍼 선형 할당기 (개별 해제 없음, reset 으로 일괄 초기화)
//   alignas(64) std::byte buf[4096];
//   axiontela::LinearAllocator linear(buf, sizeof(buf));
//   auto* p = linear.allocateArray<float>(64);
//
//   // 2) 스택 할당기 (LIFO 마커 되감기)
//   axiontela::StackAllocator stack(4096);
//   auto mark = stack.mark();
//   void* tmp = stack.allocate(128, 16);
//   stack.rewind(mark);
//
//   // 3) RAII 스크래치 할당기 (스코프 종료 시 자동 되감기, threadScratchArena() 로 스레드 로컬 임시 메모리)
//   {
//       axiontela::ScratchAllocator scratch;
//       auto* arr = scratch.allocateArray<int>(256);
//   }
//
// 스레드 안전: LinearAllocator · StackAllocator · ScratchAllocator 인스턴스 하나는 단일 스레드 전용.
// threadScratchArena() 는 호출 스레드 전용 thread_local Arena 를 돌려주므로 스레드 간 경합이 없다.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory_resource>
#include <new>
#include <type_traits>
#include <utility>

#include <axiontela/base/Types.hpp>
#include <axiontela/diagnostics/Assert.hpp>
#include <axiontela/memory/Alignment.hpp>
#include <axiontela/memory/Arena.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

// 고정 용량 버퍼 위의 초고속 bump 할당기. 외부 버퍼를 빌리거나 upstream 에서 한 번 소유한다.
class LinearAllocator {
public:
    // 외부 버퍼 사용 (소유하지 않음)
    LinearAllocator(void* buffer, usize capacity) noexcept
        : m_buffer(static_cast<std::byte*>(buffer)), m_capacity(buffer != nullptr ? capacity : 0), m_owned(false) {}

    // upstream 에서 고정 크기 버퍼를 소유
    explicit LinearAllocator(usize capacity,
                             std::pmr::memory_resource* upstream = std::pmr::get_default_resource()) noexcept
        : m_upstream(upstream), m_owned(true) {
        if (capacity > 0 && upstream != nullptr) {
            try {
                m_buffer = static_cast<std::byte*>(upstream->allocate(capacity, alignof(std::max_align_t)));
                m_capacity = capacity;
            } catch (...) {
                m_buffer = nullptr;
                m_capacity = 0;
            }
        }
    }

    LinearAllocator(const LinearAllocator&) = delete;
    LinearAllocator& operator=(const LinearAllocator&) = delete;

    LinearAllocator(LinearAllocator&& other) noexcept
        : m_upstream(other.m_upstream), m_buffer(std::exchange(other.m_buffer, nullptr)),
          m_capacity(std::exchange(other.m_capacity, 0)), m_offset(std::exchange(other.m_offset, 0)),
          m_highWater(std::exchange(other.m_highWater, 0)), m_owned(std::exchange(other.m_owned, false)) {}

    LinearAllocator& operator=(LinearAllocator&& other) noexcept {
        if (this != &other) {
            release();
            m_upstream = other.m_upstream;
            m_buffer = std::exchange(other.m_buffer, nullptr);
            m_capacity = std::exchange(other.m_capacity, 0);
            m_offset = std::exchange(other.m_offset, 0);
            m_highWater = std::exchange(other.m_highWater, 0);
            m_owned = std::exchange(other.m_owned, false);
        }
        return *this;
    }

    ~LinearAllocator() { release(); }

    [[nodiscard]] void* allocate(usize bytes, usize alignment = alignof(std::max_align_t)) noexcept {
        AXIONTELA_ASSERT(isPowerOfTwo(alignment), "alignment must be a power of two");
        if (m_buffer == nullptr || !isPowerOfTwo(alignment)) {
            return nullptr;
        }
        if (bytes == 0) {
            bytes = 1;
        }
        const auto base = static_cast<usize>(reinterpret_cast<std::uintptr_t>(m_buffer));
        const usize cur = base + m_offset;
        if (cur > std::numeric_limits<usize>::max() - (alignment - 1)) {
            return nullptr;
        }
        const usize aligned = alignUp(cur, alignment) - base;
        if (aligned > m_capacity || bytes > m_capacity - aligned) {
            return nullptr;
        }
        m_offset = aligned + bytes;
        m_highWater = std::max(m_highWater, m_offset);
        return m_buffer + aligned;
    }

    template <class T, class... Args>
    [[nodiscard]] T* create(Args&&... args) {
        static_assert(std::is_trivially_destructible_v<T>, "LinearAllocator never runs destructors");
        void* p = allocate(sizeof(T), alignof(T));
        return p != nullptr ? ::new (p) T(std::forward<Args>(args)...) : nullptr;
    }

    template <class T>
    [[nodiscard]] T* allocateArray(usize count) noexcept {
        static_assert(std::is_trivially_destructible_v<T>, "LinearAllocator never runs destructors");
        if (count > std::numeric_limits<usize>::max() / sizeof(T)) {
            return nullptr;
        }
        return static_cast<T*>(allocate(sizeof(T) * count, alignof(T)));
    }

    void reset() noexcept { m_offset = 0; }

    [[nodiscard]] usize bytesUsed() const noexcept { return m_offset; }
    [[nodiscard]] usize bytesRemaining() const noexcept { return m_capacity - m_offset; }
    [[nodiscard]] usize capacity() const noexcept { return m_capacity; }
    [[nodiscard]] usize highWaterMark() const noexcept { return m_highWater; }

protected:
    void setOffset(usize offset) noexcept {
        AXIONTELA_ASSERT(offset <= m_capacity, "LinearAllocator offset out of range");
        m_offset = offset;
    }

private:
    void release() noexcept {
        if (m_owned && m_buffer != nullptr && m_upstream != nullptr) {
            m_upstream->deallocate(m_buffer, m_capacity, alignof(std::max_align_t));
        }
        m_buffer = nullptr;
        m_capacity = 0;
        m_offset = 0;
        m_owned = false;
    }

    std::pmr::memory_resource* m_upstream = nullptr;
    std::byte* m_buffer = nullptr;
    usize m_capacity = 0;
    usize m_offset = 0;
    usize m_highWater = 0;
    bool m_owned = false;
};

// LIFO 마커 되감기를 지원하는 스택 할당기.
class StackAllocator : public LinearAllocator {
public:
    using Marker = usize;
    using LinearAllocator::LinearAllocator;

    [[nodiscard]] Marker mark() const noexcept { return bytesUsed(); }

    void rewind(Marker marker) noexcept {
        AXIONTELA_ASSERT(marker <= bytesUsed(), "StackAllocator cannot rewind forward");
        setOffset(marker);
    }
};

// 현재 스레드 전용 스크래치 Arena (기본 256 KiB 블록). 스레드 간 경합 없음.
[[nodiscard]] Arena& threadScratchArena() noexcept;

// 스코프 종료 시 생성 시점의 마커로 자동 되감기하는 RAII 스크래치 할당기.
class ScratchAllocator {
public:
    explicit ScratchAllocator(Arena& arena = threadScratchArena()) noexcept : m_arena(arena), m_marker(arena.mark()) {}
    ScratchAllocator(const ScratchAllocator&) = delete;
    ScratchAllocator& operator=(const ScratchAllocator&) = delete;
    ~ScratchAllocator() { m_arena.rewind(m_marker); }

    [[nodiscard]] void* allocate(usize bytes, usize alignment = alignof(std::max_align_t)) noexcept {
        return m_arena.allocate(bytes, alignment);
    }

    template <class T, class... Args>
    [[nodiscard]] T* create(Args&&... args) {
        return m_arena.create<T>(std::forward<Args>(args)...);
    }

    template <class T>
    [[nodiscard]] T* allocateArray(usize count) noexcept {
        return m_arena.allocateArray<T>(count);
    }

    [[nodiscard]] Arena& arena() noexcept { return m_arena; }

private:
    Arena& m_arena;
    Arena::Marker m_marker;
};

} // namespace axiontela
