#pragma once
// 선형 (bump) 할당기 (Memory 모듈). 블록을 이어 붙여 커지고, 개별 해제 없이 mark/rewind 또는 reset 으로 한꺼번에 되돌린다.
// 프레임 임시 메모리 · 파서 · 직렬화 버퍼에 쓴다. std::pmr::monotonic_buffer_resource 와 달리 rewind 가 된다.
//
//   axiontela::Arena arena(64 * 1024);
//   auto mark = arena.mark();
//   float* tmp = arena.allocateArray<float>(1024);     // 메모리가 모자라면 nullptr (예외 없음)
//   arena.rewind(mark);                                 // mark 이후 할당을 모두 되돌린다 (소멸자는 부르지 않는다)
//
// 규칙
// - 객체의 소멸자를 부르지 않는다. 자명하게 파괴 가능한 타입 (trivially destructible) 만 create/allocateArray 할 수 있다.
// - 메모리가 모자라면 (upstream 이 실패하면) nullptr. 블록 크기보다 큰 요청은 그 크기의 블록을 따로 만든다.
// - 블록은 reset/rewind 뒤에도 남겨 다시 쓴다 (release() 가 돌려준다).
// 스레드 안전: 없음 (스레드마다 Arena 하나).

#include <cstddef>
#include <limits>
#include <memory_resource>
#include <new>
#include <type_traits>
#include <utility>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

class Arena {
public:
    struct Marker {
        usize block = 0;
        usize offset = 0;
    };

    explicit Arena(usize blockSize = 64 * 1024,
                   std::pmr::memory_resource* upstream = std::pmr::get_default_resource()) noexcept;
    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;
    Arena(Arena&& other) noexcept;
    Arena& operator=(Arena&& other) noexcept;
    ~Arena();

    // 실패하면 nullptr. alignment 는 2 의 거듭제곱
    [[nodiscard]] void* allocate(usize bytes, usize alignment = alignof(std::max_align_t)) noexcept;

    template <class T, class... Args>
    [[nodiscard]] T* create(Args&&... args) {
        static_assert(std::is_trivially_destructible_v<T>, "Arena never runs destructors");
        void* p = allocate(sizeof(T), alignof(T));
        return p != nullptr ? ::new (p) T(std::forward<Args>(args)...) : nullptr;
    }
    template <class T>
    [[nodiscard]] T* allocateArray(usize count) noexcept {
        static_assert(std::is_trivially_destructible_v<T>, "Arena never runs destructors");
        if (count > std::numeric_limits<usize>::max() / sizeof(T)) {
            return nullptr;
        }
        return static_cast<T*>(allocate(sizeof(T) * count, alignof(T)));
    }

    [[nodiscard]] Marker mark() const noexcept { return {m_current, m_offset}; }
    void rewind(Marker marker) noexcept;
    void reset() noexcept { rewind({}); }
    // 블록을 모두 upstream 에 돌려준다
    void release() noexcept;

    [[nodiscard]] usize bytesUsed() const noexcept;      // 지금 할당된 바이트 (정렬 여백 포함)
    [[nodiscard]] usize bytesReserved() const noexcept;  // 블록 합
    [[nodiscard]] usize blockCount() const noexcept { return m_blockCount; }

private:
    struct Block {
        std::byte* data = nullptr;
        usize size = 0;
    };
    bool addBlock(usize minimum) noexcept;

    std::pmr::memory_resource* m_upstream;
    usize m_blockSize;
    Block* m_blocks = nullptr; // 블록 표 (upstream 에서 할당, 두 배씩 키운다)
    usize m_blockCount = 0;
    usize m_blockCapacity = 0;
    usize m_current = 0; // 지금 쓰는 블록 (m_blockCount == 0 이면 의미 없음)
    usize m_offset = 0;
};

// Arena 를 std::pmr 컨테이너에서 바로 쓰기 위한 어댑터 (개별 해제는 no-op, Arena::reset/rewind 로 일괄 회수).
class ArenaResource final : public std::pmr::memory_resource {
public:
    explicit ArenaResource(Arena& arena) noexcept : m_arena(&arena) {}

    [[nodiscard]] Arena& arena() noexcept { return *m_arena; }
    [[nodiscard]] const Arena& arena() const noexcept { return *m_arena; }

private:
    void* do_allocate(usize bytes, usize alignment) override {
        void* p = m_arena->allocate(bytes, alignment);
        if (p == nullptr) {
            throw std::bad_alloc();
        }
        return p;
    }
    void do_deallocate(void*, usize, usize) override {}
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override { return this == &other; }

    Arena* m_arena;
};

} // namespace axiontela
