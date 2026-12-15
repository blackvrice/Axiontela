// POSIX 페이지 할당기 구현 (mmap / munmap).
#include <axiontela/memory/PageAllocator.hpp>

#include <cerrno>
#include <limits>
#include <sys/mman.h>
#include <system_error>
#include <unistd.h>

#include <axiontela/memory/Alignment.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

usize PageAllocator::pageSize() noexcept {
    static const usize kPageSize = []() noexcept -> usize {
        const long sz = sysconf(_SC_PAGESIZE);
        return sz > 0 ? static_cast<usize>(sz) : usize{4096};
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
    void* ptr = mmap(nullptr, rounded, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (ptr == MAP_FAILED) {
        const std::error_code ec(errno, std::generic_category());
        return makeSystemError(ec, "mmap failed");
    }
    return PageAllocation{ptr, rounded};
}

Result<void> PageAllocator::deallocate(PageAllocation allocation) noexcept {
    if (allocation.data == nullptr) {
        return {};
    }
    if (allocation.size == 0) {
        return makeError(ErrorCode::InvalidArgument, "PageAllocator::deallocate size must be > 0");
    }
    if (munmap(allocation.data, allocation.size) != 0) {
        const std::error_code ec(errno, std::generic_category());
        return makeSystemError(ec, "munmap failed");
    }
    return {};
}

} // namespace axiontela
