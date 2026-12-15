#pragma once
// 가변 크기 자유 목록 할당기 (Memory 모듈).
// First-fit 검색과 인접 빈 블록 자동 병합(coalescing)을 지원하며, 단편화 지표를 측정할 수 있다.
//
//   axiontela::FreeListAllocator alloc(64 * 1024);
//   void* a = alloc.allocate(128, 16);
//   void* b = alloc.allocate(512, 32);
//   alloc.deallocate(a);
//   double frag = alloc.fragmentationRatio(); // 0.0 (단편화 없음) ~ 1.0
//
// 오류: 용량 부족 또는 잘못된 정렬은 nullptr 반환 (예외 없음).
// 스레드 안전: 없음 — 단일 스레드 전용.

#include <cstddef>
#include <memory_resource>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

struct FreeListStats {
    usize capacity = 0;
    usize bytesUsed = 0;
    usize bytesFree = 0;
    usize largestFreeBlock = 0;
    usize freeBlockCount = 0;
    usize liveAllocations = 0;
    f64 fragmentationRatio = 0.0; // 1.0 - (largestFreeBlock / bytesFree), 빈 공간이 없으면 0.0
};

class FreeListAllocator {
public:
    // 외부 버퍼 사용 (소유하지 않음)
    FreeListAllocator(void* buffer, usize capacity) noexcept;

    // upstream 에서 고정 크기 버퍼를 소유
    explicit FreeListAllocator(usize capacity,
                               std::pmr::memory_resource* upstream = std::pmr::get_default_resource()) noexcept;

    FreeListAllocator(const FreeListAllocator&) = delete;
    FreeListAllocator& operator=(const FreeListAllocator&) = delete;
    ~FreeListAllocator();

    // alignment 는 2 의 거듭제곱. 실패 시 nullptr.
    [[nodiscard]] void* allocate(usize bytes, usize alignment = alignof(std::max_align_t)) noexcept;

    // allocate 로 받은 포인터를 해제하고 인접 빈 블록을 병합한다. nullptr 는 무시한다.
    void deallocate(void* p) noexcept;

    // 전체 버퍼를 단일 빈 블록으로 초기화한다.
    void reset() noexcept;

    [[nodiscard]] FreeListStats stats() const noexcept;
    [[nodiscard]] f64 fragmentationRatio() const noexcept { return stats().fragmentationRatio; }
    [[nodiscard]] usize capacity() const noexcept { return m_capacity; }
    [[nodiscard]] usize bytesUsed() const noexcept { return m_used; }
    [[nodiscard]] usize liveAllocations() const noexcept { return m_live; }

private:
    struct FreeBlock {
        usize size = 0;
        FreeBlock* next = nullptr;
    };
    struct AllocHeader {
        usize blockSize = 0; // 헤더 + 패딩 + 사용자 영역 총 크기
        usize offset = 0;    // 블록 시작 주소로부터 사용자 포인터까지의 오프셋
    };

    void initFreeList() noexcept;

    std::pmr::memory_resource* m_upstream = nullptr;
    std::byte* m_buffer = nullptr;
    usize m_capacity = 0;
    FreeBlock* m_head = nullptr;
    usize m_used = 0;
    usize m_live = 0;
    bool m_owned = false;
};

} // namespace axiontela
