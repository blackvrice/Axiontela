#include <axiontela/memory/SlabAllocator.hpp>

#include <algorithm>
#include <new>

#include <axiontela/diagnostics/Assert.hpp>
#include <axiontela/memory/Alignment.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

namespace {
constexpr usize slabAlign(usize classSize) noexcept {
    return classSize < SlabAllocator::kMaxSlabAlignment ? classSize : SlabAllocator::kMaxSlabAlignment;
}
} // namespace

SlabAllocator::SlabAllocator(usize blocksPerChunk, std::pmr::memory_resource* upstream) noexcept
    : m_upstream(upstream),
      m_pools{Pool(kClassSizes[0], slabAlign(kClassSizes[0]), blocksPerChunk, upstream),
              Pool(kClassSizes[1], slabAlign(kClassSizes[1]), blocksPerChunk, upstream),
              Pool(kClassSizes[2], slabAlign(kClassSizes[2]), blocksPerChunk, upstream),
              Pool(kClassSizes[3], slabAlign(kClassSizes[3]), blocksPerChunk, upstream),
              Pool(kClassSizes[4], slabAlign(kClassSizes[4]), blocksPerChunk, upstream),
              Pool(kClassSizes[5], slabAlign(kClassSizes[5]), blocksPerChunk, upstream),
              Pool(kClassSizes[6], slabAlign(kClassSizes[6]), blocksPerChunk, upstream),
              Pool(kClassSizes[7], slabAlign(kClassSizes[7]), blocksPerChunk, upstream)} {}

usize SlabAllocator::classIndexFor(usize bytes, usize alignment) noexcept {
    if (bytes == 0) {
        bytes = 1;
    }
    const usize req = std::max(bytes, alignment);
    if (req > kMaxSlabSize || alignment > kMaxSlabAlignment) {
        return kClassCount;
    }
    for (usize i = 0; i < kClassCount; ++i) {
        if (req <= kClassSizes[i]) {
            return i;
        }
    }
    return kClassCount;
}

void* SlabAllocator::allocate(usize bytes, usize alignment) noexcept {
    AXIONTELA_ASSERT(isPowerOfTwo(alignment), "alignment must be a power of two");
    if (!isPowerOfTwo(alignment)) {
        return nullptr;
    }
    const usize idx = classIndexFor(bytes, alignment);
    if (idx < kClassCount) {
        return m_pools[idx].allocate();
    }
    if (m_upstream == nullptr) {
        return nullptr;
    }
    try {
        void* p = m_upstream->allocate(bytes == 0 ? 1 : bytes, alignment);
        ++m_fallbackLive;
        return p;
    } catch (...) {
        return nullptr;
    }
}

void SlabAllocator::deallocate(void* p, usize bytes, usize alignment) noexcept {
    if (p == nullptr) {
        return;
    }
    AXIONTELA_ASSERT(isPowerOfTwo(alignment), "alignment must be a power of two");
    const usize idx = classIndexFor(bytes, alignment);
    if (idx < kClassCount) {
        m_pools[idx].deallocate(p);
        return;
    }
    if (m_upstream != nullptr) {
        AXIONTELA_ASSERT(m_fallbackLive > 0, "SlabAllocator::deallocate fallback underflow");
        --m_fallbackLive;
        m_upstream->deallocate(p, bytes == 0 ? 1 : bytes, alignment);
    }
}

usize SlabAllocator::liveSlabBlocks() const noexcept {
    usize total = 0;
    for (const Pool& p : m_pools) {
        total += p.liveCount();
    }
    return total;
}

void* SlabResource::do_allocate(usize bytes, usize alignment) {
    void* p = m_slab.allocate(bytes, alignment);
    if (p == nullptr) {
        throw std::bad_alloc();
    }
    return p;
}

void SlabResource::do_deallocate(void* p, usize bytes, usize alignment) {
    m_slab.deallocate(p, bytes, alignment);
}

} // namespace axiontela
