// Windows 페이지 할당기 구현 (VirtualAlloc / VirtualFree).
#include <axiontela/memory/PageAllocator.hpp>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <limits>
#include <system_error>

#include <axiontela/memory/Alignment.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

usize PageAllocator::pageSize() noexcept {
    static const usize kPageSize = []() noexcept -> usize {
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        return si.dwPageSize != 0 ? static_cast<usize>(si.dwPageSize) : usize{4096};
    }();
    return kPageSize;
}

Result<PageAllocation> PageAllocator::allocate(usize byteSize) noexcept {
    if (byteSize == 0) {
        return makeError(ErrorCode::InvalidArgument, "PageAllocator::allocate byteSize must be > 0");
    }
    const usize page = pageSize();
    if (byteSize > std::numeric_limits<usize>::max() - (page - 1)) {
        return makeError(ErrorCode::OutOfRange, "PageAllocator::allocate size overflow");
    }
    const usize rounded = alignUp(byteSize, page);
    void* ptr = VirtualAlloc(nullptr, rounded, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (ptr == nullptr) {
        const std::error_code ec(static_cast<int>(GetLastError()), std::system_category());
        return makeSystemError(ec, "VirtualAlloc failed");
    }
    return PageAllocation{ptr, rounded};
}

Result<void> PageAllocator::deallocate(PageAllocation allocation) noexcept {
    if (allocation.data == nullptr) {
        return {};
    }
    if (!VirtualFree(allocation.data, 0, MEM_RELEASE)) {
        const std::error_code ec(static_cast<int>(GetLastError()), std::system_category());
        return makeSystemError(ec, "VirtualFree failed");
    }
    return {};
}

} // namespace axiontela
