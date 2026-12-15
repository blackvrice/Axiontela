#pragma once
// 크기 클래스별 슬랩 할당기 (Memory 모듈).
// 16B ~ 2048B (2 의 거듭제곱 8개 클래스) 요청을 전용 Pool 에서 O(1) 할당 · 해제한다.
// 더 큰 요청이나 정렬이 큰 요청은 upstream 메모리 자원으로 폴백한다.
//
//   axiontela::SlabAllocator slab;
//   void* p = slab.allocate(48, 8);
//   slab.deallocate(p, 48, 8);
//
//   axiontela::SlabResource pmrSlab;
//   std::pmr::vector<int> v(&pmrSlab);
//
// 스레드 안전: 없음 — 단일 스레드 전용.

#include <array>
#include <memory_resource>

#include <axiontela/base/Types.hpp>
#include <axiontela/memory/Pool.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

class SlabAllocator {
public:
    static constexpr usize kClassCount = 8;
    static constexpr std::array<usize, kClassCount> kClassSizes{16, 32, 64, 128, 256, 512, 1024, 2048};
    static constexpr usize kMaxSlabSize = 2048;
    static constexpr usize kMaxSlabAlignment = 64;

    explicit SlabAllocator(usize blocksPerChunk = 128,
                           std::pmr::memory_resource* upstream = std::pmr::get_default_resource()) noexcept;
    SlabAllocator(const SlabAllocator&) = delete;
    SlabAllocator& operator=(const SlabAllocator&) = delete;
    ~SlabAllocator() = default;

    // 실패 시 nullptr (예외 없음).
    [[nodiscard]] void* allocate(usize bytes, usize alignment = alignof(std::max_align_t)) noexcept;

    // allocate 시 전달한 bytes, alignment 와 동일한 값을 넘겨야 한다.
    void deallocate(void* p, usize bytes, usize alignment = alignof(std::max_align_t)) noexcept;

    [[nodiscard]] usize liveSlabBlocks() const noexcept;
    [[nodiscard]] usize fallbackAllocations() const noexcept { return m_fallbackLive; }
    [[nodiscard]] std::pmr::memory_resource* upstream() const noexcept { return m_upstream; }

private:
    static usize classIndexFor(usize bytes, usize alignment) noexcept;

    std::pmr::memory_resource* m_upstream;
    std::array<Pool, kClassCount> m_pools;
    usize m_fallbackLive = 0;
};

// SlabAllocator 를 std::pmr 컨테이너에서 바로 쓰기 위한 어댑터.
class SlabResource final : public std::pmr::memory_resource {
public:
    explicit SlabResource(usize blocksPerChunk = 128,
                          std::pmr::memory_resource* upstream = std::pmr::get_default_resource()) noexcept
        : m_slab(blocksPerChunk, upstream) {}

    [[nodiscard]] SlabAllocator& slab() noexcept { return m_slab; }
    [[nodiscard]] const SlabAllocator& slab() const noexcept { return m_slab; }

private:
    void* do_allocate(usize bytes, usize alignment) override;
    void do_deallocate(void* p, usize bytes, usize alignment) override;
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override { return this == &other; }

    SlabAllocator m_slab;
};

} // namespace axiontela
