#include <axiontela/memory/FreeListAllocator.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <new>

#include <axiontela/diagnostics/Assert.hpp>
#include <axiontela/memory/Alignment.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

FreeListAllocator::FreeListAllocator(void* buffer, usize capacity) noexcept
    : m_buffer(static_cast<std::byte*>(buffer)), m_capacity(buffer != nullptr ? capacity : 0), m_owned(false) {
    initFreeList();
}

FreeListAllocator::FreeListAllocator(usize capacity, std::pmr::memory_resource* upstream) noexcept
    : m_upstream(upstream), m_owned(true) {
    if (capacity >= sizeof(FreeBlock) && upstream != nullptr) {
        try {
            m_buffer = static_cast<std::byte*>(upstream->allocate(capacity, alignof(std::max_align_t)));
            m_capacity = capacity;
        } catch (...) {
            m_buffer = nullptr;
            m_capacity = 0;
        }
    }
    initFreeList();
}

FreeListAllocator::~FreeListAllocator() {
    if (m_owned && m_buffer != nullptr && m_upstream != nullptr) {
        m_upstream->deallocate(m_buffer, m_capacity, alignof(std::max_align_t));
    }
    m_buffer = nullptr;
    m_capacity = 0;
    m_head = nullptr;
}

void FreeListAllocator::initFreeList() noexcept {
    m_used = 0;
    m_live = 0;
    m_head = nullptr;
    if (m_buffer == nullptr || m_capacity < sizeof(FreeBlock)) {
        return;
    }
    const auto rawAddr = static_cast<usize>(reinterpret_cast<std::uintptr_t>(m_buffer));
    const usize alignedAddr = alignUp(rawAddr, alignof(FreeBlock));
    const usize frontPad = alignedAddr - rawAddr;
    if (frontPad >= m_capacity || m_capacity - frontPad < sizeof(FreeBlock)) {
        return;
    }
    m_head = ::new (m_buffer + frontPad) FreeBlock{m_capacity - frontPad, nullptr};
}

void FreeListAllocator::reset() noexcept {
    initFreeList();
}

void* FreeListAllocator::allocate(usize bytes, usize alignment) noexcept {
    AXIONTELA_ASSERT(isPowerOfTwo(alignment), "alignment must be a power of two");
    if (m_buffer == nullptr || !isPowerOfTwo(alignment)) {
        return nullptr;
    }
    if (bytes == 0) {
        bytes = 1;
    }
    const usize effectiveAlign = std::max(alignment, alignof(AllocHeader));
    if (bytes > std::numeric_limits<usize>::max() - sizeof(AllocHeader) - effectiveAlign) {
        return nullptr;
    }

    FreeBlock* prev = nullptr;
    FreeBlock* cur = m_head;
    while (cur != nullptr) {
        const auto blockAddr = static_cast<usize>(reinterpret_cast<std::uintptr_t>(cur));
        const usize headerEnd = blockAddr + sizeof(AllocHeader);
        const usize userAddr = alignUp(headerEnd, effectiveAlign);
        const usize offset = userAddr - blockAddr;
        const usize needed = offset + bytes;

        if (needed <= cur->size) {
            const usize remaining = cur->size - needed;
            // 남은 공간이 새 FreeBlock 을 정렬해 배치할 수 있을 만큼 크면 분할한다.
            const usize splitRawAddr = blockAddr + needed;
            const usize splitAlignedAddr = alignUp(splitRawAddr, alignof(FreeBlock));
            const usize splitPad = splitAlignedAddr - splitRawAddr;

            usize allocSize = cur->size;
            if (remaining > splitPad && remaining - splitPad >= sizeof(FreeBlock)) {
                allocSize = needed + splitPad;
                const usize splitSize = cur->size - allocSize;
                auto* nextBlock =
                    ::new (reinterpret_cast<std::byte*>(splitAlignedAddr)) FreeBlock{splitSize, cur->next};
                if (prev != nullptr) {
                    prev->next = nextBlock;
                } else {
                    m_head = nextBlock;
                }
            } else {
                if (prev != nullptr) {
                    prev->next = cur->next;
                } else {
                    m_head = cur->next;
                }
            }

            // AllocHeader 는 사용자 포인터 직전에 배치한다 (effectiveAlign >= alignof(AllocHeader) 보장).
            auto* header = reinterpret_cast<AllocHeader*>(userAddr - sizeof(AllocHeader));
            ::new (header) AllocHeader{allocSize, offset};
            m_used += allocSize;
            ++m_live;
            return reinterpret_cast<void*>(userAddr);
        }

        prev = cur;
        cur = cur->next;
    }
    return nullptr;
}

void FreeListAllocator::deallocate(void* p) noexcept {
    if (p == nullptr) {
        return;
    }
    const auto userAddr = static_cast<usize>(reinterpret_cast<std::uintptr_t>(p));
    const auto* header = reinterpret_cast<const AllocHeader*>(userAddr - sizeof(AllocHeader));
    const usize blockSize = header->blockSize;
    const usize blockAddr = userAddr - header->offset;

    AXIONTELA_ASSERT(m_live > 0 && m_used >= blockSize, "FreeListAllocator::deallocate corruption or double free");
    m_used -= blockSize;
    --m_live;

    auto* freed = ::new (reinterpret_cast<std::byte*>(blockAddr)) FreeBlock{blockSize, nullptr};

    // 주소 순으로 삽입하고 앞뒤 인접 블록과 병합한다.
    FreeBlock* prev = nullptr;
    FreeBlock* cur = m_head;
    while (cur != nullptr && reinterpret_cast<std::uintptr_t>(cur) < blockAddr) {
        prev = cur;
        cur = cur->next;
    }

    freed->next = cur;
    if (prev != nullptr) {
        prev->next = freed;
    } else {
        m_head = freed;
    }

    // 뒤 블록과 병합
    if (cur != nullptr && blockAddr + freed->size == reinterpret_cast<std::uintptr_t>(cur)) {
        freed->size += cur->size;
        freed->next = cur->next;
    }
    // 앞 블록과 병합
    if (prev != nullptr &&
        reinterpret_cast<std::uintptr_t>(prev) + prev->size == reinterpret_cast<std::uintptr_t>(freed)) {
        prev->size += freed->size;
        prev->next = freed->next;
    }
}

FreeListStats FreeListAllocator::stats() const noexcept {
    FreeListStats s;
    s.capacity = m_capacity;
    s.bytesUsed = m_used;
    s.liveAllocations = m_live;
    for (const FreeBlock* cur = m_head; cur != nullptr; cur = cur->next) {
        s.bytesFree += cur->size;
        s.largestFreeBlock = std::max(s.largestFreeBlock, cur->size);
        ++s.freeBlockCount;
    }
    if (s.bytesFree > 0) {
        s.fragmentationRatio = 1.0 - static_cast<f64>(s.largestFreeBlock) / static_cast<f64>(s.bytesFree);
    }
    return s;
}

} // namespace axiontela
