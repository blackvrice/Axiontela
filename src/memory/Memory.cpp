#include <axiontela/memory/Alignment.hpp>
#include <axiontela/memory/Arena.hpp>
#include <axiontela/memory/LinearAllocator.hpp>
#include <axiontela/memory/Pool.hpp>
#include <axiontela/memory/TrackingResource.hpp>

#include <algorithm>
#include <cstring>
#include <limits>

#include <axiontela/diagnostics/Assert.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

// --- Arena ------------------------------------------------------------------

Arena::Arena(usize blockSize, std::pmr::memory_resource* upstream) noexcept
    : m_upstream(upstream), m_blockSize(std::max<usize>(blockSize, 64)) {}

Arena::Arena(Arena&& other) noexcept
    : m_upstream(other.m_upstream), m_blockSize(other.m_blockSize), m_blocks(other.m_blocks),
      m_blockCount(other.m_blockCount), m_blockCapacity(other.m_blockCapacity), m_current(other.m_current),
      m_offset(other.m_offset) {
    other.m_blocks = nullptr;
    other.m_blockCount = 0;
    other.m_blockCapacity = 0;
    other.m_current = 0;
    other.m_offset = 0;
}

Arena& Arena::operator=(Arena&& other) noexcept {
    if (this != &other) {
        release();
        m_upstream = other.m_upstream;
        m_blockSize = other.m_blockSize;
        m_blocks = std::exchange(other.m_blocks, nullptr);
        m_blockCount = std::exchange(other.m_blockCount, 0);
        m_blockCapacity = std::exchange(other.m_blockCapacity, 0);
        m_current = std::exchange(other.m_current, 0);
        m_offset = std::exchange(other.m_offset, 0);
    }
    return *this;
}

Arena::~Arena() {
    release();
}

bool Arena::addBlock(usize minimum) noexcept {
    try {
        if (m_blockCount == m_blockCapacity) {
            const usize newCapacity = m_blockCapacity == 0 ? 8 : m_blockCapacity * 2;
            auto* table = static_cast<Block*>(m_upstream->allocate(newCapacity * sizeof(Block), alignof(Block)));
            if (m_blocks != nullptr) {
                std::memcpy(static_cast<void*>(table), m_blocks, m_blockCount * sizeof(Block));
                m_upstream->deallocate(m_blocks, m_blockCapacity * sizeof(Block), alignof(Block));
            }
            m_blocks = table;
            m_blockCapacity = newCapacity;
        }
        const usize size = std::max(m_blockSize, minimum);
        auto* data = static_cast<std::byte*>(m_upstream->allocate(size, alignof(std::max_align_t)));
        m_blocks[m_blockCount++] = Block{data, size};
        return true;
    } catch (...) { // upstream 의 std::bad_alloc — 밖으로 내지 않는다
        return false;
    }
}

void* Arena::allocate(usize bytes, usize alignment) noexcept {
    AXIONTELA_ASSERT(isPowerOfTwo(alignment), "alignment must be a power of two");
    if (!isPowerOfTwo(alignment)) {
        return nullptr;
    }
    if (bytes == 0) {
        bytes = 1;
    }
    if (bytes > std::numeric_limits<usize>::max() - alignment) {
        return nullptr;
    }
    // 지금 블록 → 이미 있는 다음 블록들 (rewind 로 남은 것) → 새 블록.
    // 실패(OOM) 시 기존 m_current/m_offset 이 손상되지 않게 로컬 커서로 먼저 탐색한다.
    usize cur = m_current;
    usize off = m_offset;
    while (m_blockCount > 0) {
        Block& b = m_blocks[cur];
        const auto base = static_cast<usize>(reinterpret_cast<std::uintptr_t>(b.data));
        const usize addr = base + off;
        if (addr <= std::numeric_limits<usize>::max() - (alignment - 1)) {
            const usize aligned = alignUp(addr, alignment) - base;
            if (aligned <= b.size && bytes <= b.size - aligned) {
                m_current = cur;
                m_offset = aligned + bytes;
                return b.data + aligned;
            }
        }
        if (cur + 1 >= m_blockCount) {
            break;
        }
        ++cur;
        off = 0;
    }
    if (!addBlock(bytes + alignment)) {
        return nullptr;
    }
    m_current = m_blockCount - 1;
    m_offset = 0;
    Block& b = m_blocks[m_current];
    const auto base = static_cast<usize>(reinterpret_cast<std::uintptr_t>(b.data));
    const usize aligned = alignUp(base, alignment) - base;
    m_offset = aligned + bytes;
    return b.data + aligned;
}

void Arena::rewind(Marker marker) noexcept {
    AXIONTELA_ASSERT(
        (m_blockCount == 0 && marker.block == 0 && marker.offset == 0) ||
            (marker.block < m_blockCount && marker.offset <= m_blocks[marker.block].size),
        "Arena marker is invalid or from another arena");
    m_current = marker.block;
    m_offset = marker.offset;
}

void Arena::release() noexcept {
    for (usize i = 0; i < m_blockCount; ++i) {
        m_upstream->deallocate(m_blocks[i].data, m_blocks[i].size, alignof(std::max_align_t));
    }
    if (m_blocks != nullptr) {
        m_upstream->deallocate(m_blocks, m_blockCapacity * sizeof(Block), alignof(Block));
    }
    m_blocks = nullptr;
    m_blockCount = 0;
    m_blockCapacity = 0;
    m_current = 0;
    m_offset = 0;
}

usize Arena::bytesUsed() const noexcept {
    if (m_blockCount == 0) {
        return 0;
    }
    usize used = m_offset;
    for (usize i = 0; i < m_current; ++i) {
        used += m_blocks[i].size; // 앞 블록은 (끝의 남은 자리까지) 쓴 것으로 센다
    }
    return used;
}

usize Arena::bytesReserved() const noexcept {
    usize total = 0;
    for (usize i = 0; i < m_blockCount; ++i) {
        total += m_blocks[i].size;
    }
    return total;
}

// --- Pool -------------------------------------------------------------------

Pool::Pool(usize blockSize, usize blockAlignment, usize blocksPerChunk, std::pmr::memory_resource* upstream) noexcept
    : m_upstream(upstream),
      m_alignment(std::max(blockAlignment, alignof(FreeNode))),
      m_blocksPerChunk(std::max<usize>(blocksPerChunk, 1)) {
    AXIONTELA_ASSERT(isPowerOfTwo(blockAlignment), "alignment must be a power of two");
    m_blockSize = alignUp(std::max(blockSize, sizeof(FreeNode)), m_alignment);
    m_headerBytes = alignUp(sizeof(ChunkHeader), m_alignment);
}

Pool::~Pool() {
    AXIONTELA_ASSERT(m_live == 0, "Pool destroyed with live blocks");
    const usize chunkBytes = m_headerBytes + m_blockSize * m_blocksPerChunk;
    while (m_chunks != nullptr) {
        ChunkHeader* next = m_chunks->next;
        m_upstream->deallocate(m_chunks, chunkBytes, m_alignment);
        m_chunks = next;
    }
}

bool Pool::grow() noexcept {
    if (m_blockSize > (std::numeric_limits<usize>::max() - m_headerBytes) / m_blocksPerChunk) {
        return false;
    }
    const usize chunkBytes = m_headerBytes + m_blockSize * m_blocksPerChunk;
    std::byte* memory = nullptr;
    try {
        memory = static_cast<std::byte*>(m_upstream->allocate(chunkBytes, m_alignment));
    } catch (...) {
        return false;
    }
    auto* header = ::new (memory) ChunkHeader{m_chunks};
    m_chunks = header;
    ++m_chunkCount;
    // 뒤에서부터 자유 목록에 넣어 앞 주소부터 나가게 한다 (캐시 · 디버깅에 유리)
    std::byte* first = memory + m_headerBytes;
    for (usize i = m_blocksPerChunk; i > 0; --i) {
        m_free = ::new (first + (i - 1) * m_blockSize) FreeNode{m_free};
    }
    return true;
}

void* Pool::allocate() noexcept {
    if (m_free == nullptr && !grow()) {
        return nullptr;
    }
    FreeNode* node = m_free;
    m_free = node->next;
    ++m_live;
    return node;
}

void Pool::deallocate(void* p) noexcept {
    if (p == nullptr) {
        return;
    }
    AXIONTELA_ASSERT(m_live > 0, "Pool::deallocate without matching allocate");
    m_free = ::new (p) FreeNode{m_free};
    --m_live;
}

// --- Thread-local Scratch Arena ---------------------------------------------

Arena& threadScratchArena() noexcept {
    thread_local Arena scratch(256 * 1024);
    return scratch;
}

// --- ScopedAllocationTag ----------------------------------------------------

namespace {
struct ActiveTag {
    const char* data = nullptr;
    usize size = 0;
};
thread_local ActiveTag g_activeTag{};
} // namespace

ScopedAllocationTag::ScopedAllocationTag(std::string_view tag) noexcept
    : m_previous(g_activeTag.data), m_previousLen(g_activeTag.size) {
    g_activeTag = ActiveTag{tag.data(), tag.size()};
}

ScopedAllocationTag::~ScopedAllocationTag() {
    g_activeTag = ActiveTag{m_previous, m_previousLen};
}

std::string_view ScopedAllocationTag::current() noexcept {
    return g_activeTag.data != nullptr ? std::string_view(g_activeTag.data, g_activeTag.size) : std::string_view{};
}

// --- TrackingResource -------------------------------------------------------

void* TrackingResource::do_allocate(usize bytes, usize alignment) {
    void* p = m_upstream->allocate(bytes, alignment); // 실패는 upstream 의 예외 그대로 (pmr 계약)
    const usize now = m_inUse.fetch_add(bytes, std::memory_order_relaxed) + bytes;
    usize peak = m_peak.load(std::memory_order_relaxed);
    while (now > peak && !m_peak.compare_exchange_weak(peak, now, std::memory_order_relaxed)) {
    }
    m_allocations.fetch_add(1, std::memory_order_relaxed);

    const std::string_view tag = ScopedAllocationTag::current();
    if (!tag.empty()) {
        std::lock_guard lock(m_tagMutex);
        std::string key(tag);
        AllocationStats& ts = m_tagTotals[key];
        ts.bytesInUse += bytes;
        ts.peakBytes = std::max(ts.peakBytes, ts.bytesInUse);
        ++ts.allocations;
        m_pointerTags[p] = std::move(key);
    }
    return p;
}

void TrackingResource::do_deallocate(void* p, usize bytes, usize alignment) {
    m_inUse.fetch_sub(bytes, std::memory_order_relaxed);
    m_deallocations.fetch_add(1, std::memory_order_relaxed);
    {
        std::lock_guard lock(m_tagMutex);
        if (const auto it = m_pointerTags.find(p); it != m_pointerTags.end()) {
            if (const auto tit = m_tagTotals.find(it->second); tit != m_tagTotals.end()) {
                tit->second.bytesInUse = tit->second.bytesInUse >= bytes ? tit->second.bytesInUse - bytes : 0;
                ++tit->second.deallocations;
            }
            m_pointerTags.erase(it);
        }
    }
    m_upstream->deallocate(p, bytes, alignment);
}

AllocationStats TrackingResource::stats() const noexcept {
    return {m_inUse.load(std::memory_order_relaxed), m_peak.load(std::memory_order_relaxed),
            m_allocations.load(std::memory_order_relaxed), m_deallocations.load(std::memory_order_relaxed)};
}

AllocationStats TrackingResource::tagStats(std::string_view tag) const {
    std::lock_guard lock(m_tagMutex);
    const auto it = m_tagTotals.find(std::string(tag));
    return it != m_tagTotals.end() ? it->second : AllocationStats{};
}

std::vector<TagAllocationStats> TrackingResource::allTagStats() const {
    std::lock_guard lock(m_tagMutex);
    std::vector<TagAllocationStats> out;
    out.reserve(m_tagTotals.size());
    for (const auto& [k, v] : m_tagTotals) {
        out.push_back(TagAllocationStats{k, v});
    }
    std::sort(out.begin(), out.end(),
              [](const TagAllocationStats& a, const TagAllocationStats& b) { return a.tag < b.tag; });
    return out;
}

void TrackingResource::resetPeak() noexcept {
    m_peak.store(m_inUse.load(std::memory_order_relaxed), std::memory_order_relaxed);
}

// --- BudgetResource ---------------------------------------------------------

void* BudgetResource::do_allocate(usize bytes, usize alignment) {
    usize cur = m_inUse.load(std::memory_order_relaxed);
    for (;;) {
        const usize limit = m_budgetBytes.load(std::memory_order_relaxed);
        if (bytes > limit || cur > limit - bytes) {
            m_rejected.fetch_add(1, std::memory_order_relaxed);
            throw std::bad_alloc();
        }
        if (m_inUse.compare_exchange_weak(cur, cur + bytes, std::memory_order_relaxed)) {
            break;
        }
    }
    void* p = nullptr;
    try {
        p = m_upstream->allocate(bytes, alignment);
    } catch (...) {
        m_inUse.fetch_sub(bytes, std::memory_order_relaxed);
        throw;
    }
    const usize now = cur + bytes;
    usize peak = m_peak.load(std::memory_order_relaxed);
    while (now > peak && !m_peak.compare_exchange_weak(peak, now, std::memory_order_relaxed)) {
    }
    return p;
}

void BudgetResource::do_deallocate(void* p, usize bytes, usize alignment) {
    m_inUse.fetch_sub(bytes, std::memory_order_relaxed);
    m_upstream->deallocate(p, bytes, alignment);
}

} // namespace axiontela
