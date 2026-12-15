#pragma once
// 고정 크기 블록 풀 (Memory 모듈). 같은 크기의 객체를 자주 만들고 지울 때: 할당 · 해제 O(1), 단편화 없음.
// 블록은 청크 단위로 upstream 에서 받아 자유 목록으로 관리한다. 청크는 풀이 사라질 때까지 돌려주지 않는다.
//
//   axiontela::Pool pool(sizeof(Node), alignof(Node));
//   void* p = pool.allocate();          // 실패하면 nullptr
//   pool.deallocate(p);
//
//   axiontela::ObjectPool<Node> nodes;  // 생성자 · 소멸자를 부르는 형식 있는 래퍼
//   Node* n = nodes.create(args...);  nodes.destroy(n);
//
// 스레드 안전: 없음. 성능: allocate/deallocate 는 포인터 두 개를 읽고 쓴다.

#include <memory_resource>
#include <new>
#include <utility>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

class Pool {
public:
    Pool(usize blockSize, usize blockAlignment, usize blocksPerChunk = 256,
         std::pmr::memory_resource* upstream = std::pmr::get_default_resource()) noexcept;
    Pool(const Pool&) = delete;
    Pool& operator=(const Pool&) = delete;
    ~Pool();

    [[nodiscard]] void* allocate() noexcept;
    void deallocate(void* p) noexcept;

    [[nodiscard]] usize blockSize() const noexcept { return m_blockSize; }
    [[nodiscard]] usize liveCount() const noexcept { return m_live; }
    [[nodiscard]] usize chunkCount() const noexcept { return m_chunkCount; }
    [[nodiscard]] usize capacity() const noexcept { return m_chunkCount * m_blocksPerChunk; }
    [[nodiscard]] usize usedBytes() const noexcept { return m_live * m_blockSize; }
    [[nodiscard]] usize reservedBytes() const noexcept {
        return m_chunkCount * (m_headerBytes + m_blockSize * m_blocksPerChunk);
    }

private:
    struct FreeNode {
        FreeNode* next;
    };
    struct ChunkHeader {
        ChunkHeader* next;
    };
    bool grow() noexcept;

    std::pmr::memory_resource* m_upstream;
    usize m_blockSize;
    usize m_alignment;
    usize m_blocksPerChunk;
    usize m_headerBytes;
    FreeNode* m_free = nullptr;
    ChunkHeader* m_chunks = nullptr;
    usize m_chunkCount = 0;
    usize m_live = 0;
};

template <class T>
class ObjectPool {
public:
    explicit ObjectPool(usize blocksPerChunk = 256,
                        std::pmr::memory_resource* upstream = std::pmr::get_default_resource()) noexcept
        : m_pool(sizeof(T), alignof(T), blocksPerChunk, upstream) {}

    template <class... Args>
    [[nodiscard]] T* create(Args&&... args) {
        void* p = m_pool.allocate();
        if (p == nullptr) {
            return nullptr;
        }
        try {
            return ::new (p) T(std::forward<Args>(args)...);
        } catch (...) {
            m_pool.deallocate(p);
            throw;
        }
    }
    void destroy(T* object) noexcept {
        if (object != nullptr) {
            object->~T();
            m_pool.deallocate(object);
        }
    }
    [[nodiscard]] usize liveCount() const noexcept { return m_pool.liveCount(); }
    [[nodiscard]] usize capacity() const noexcept { return m_pool.capacity(); }

private:
    Pool m_pool;
};

} // namespace axiontela
