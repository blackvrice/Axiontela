#pragma once
// OS 가상 메모리 페이지 단위 할당기 (Memory 모듈).
// 대형 버퍼 · 커스텀 할당기 백엔드(Arena/Slab/FreeList)용 페이지 정렬 메모리를 운영체제에서 직접 요청한다.
//
//   usize page = axiontela::PageAllocator::pageSize();
//   auto mem = axiontela::PageAllocator::allocate(page * 4);
//   if (mem) { /* mem->data 사용 */ axiontela::PageAllocator::deallocate(*mem); }
//
// 오류: 할당 실패 또는 잘못된 크기는 Result<PageAllocation> 오류로 반환 (예외 없음).
// 스레드 안전: 모든 정적 함수는 스레드 안전(재진입 가능).

#include <axiontela/base/Error.hpp>
#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

struct PageAllocation {
    void* data = nullptr;
    usize size = 0; // OS 페이지 크기의 배수로 올림된 실제 할당 바이트
};

class PageAllocator {
public:
    // 운영체제 기본 메모리 페이지 크기 (예: 4096 또는 16384 바이트)
    [[nodiscard]] static usize pageSize() noexcept;

    // byteSize 이상을 OS 페이지 크기 배수로 올림하여 예약 + 커밋(읽기/쓰기) 할당한다.
    [[nodiscard]] static Result<PageAllocation> allocate(usize byteSize) noexcept;

    // allocate 로 받은 페이지 블록을 운영체제에 반납한다. data == nullptr 이면 성공으로 무시한다.
    static Result<void> deallocate(PageAllocation allocation) noexcept;
};

} // namespace axiontela
