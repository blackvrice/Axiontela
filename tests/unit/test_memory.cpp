#include <doctest/doctest.h>

#include <cstdint>
#include <memory_resource>
#include <vector>

#include <axiontela/memory/Alignment.hpp>
#include <axiontela/memory/Arena.hpp>
#include <axiontela/memory/Pool.hpp>
#include <axiontela/memory/TrackingResource.hpp>

using namespace axiontela;

namespace {
bool aligned(const void* p, usize a) {
    return (reinterpret_cast<std::uintptr_t>(p) & (a - 1)) == 0;
}
} // namespace

TEST_CASE("alignment helpers") {
    CHECK(isPowerOfTwo(1));
    CHECK(isPowerOfTwo(64));
    CHECK_FALSE(isPowerOfTwo(0));
    CHECK_FALSE(isPowerOfTwo(12));
    CHECK(alignUp(13, 8) == 16);
    CHECK(alignUp(16, 8) == 16);
    CHECK(alignUp(0, 16) == 0);
    alignas(16) static const unsigned char buffer[32] = {};
    CHECK(isAligned(buffer, 16));
    CHECK_FALSE(isAligned(buffer + 1, 16));
}

TEST_CASE("Arena allocates aligned memory and rewinds") {
    TrackingResource tracker;
    {
        Arena arena(256, &tracker);
        void* a = arena.allocate(10, 1);
        void* b = arena.allocate(8, 64);
        REQUIRE(a != nullptr);
        REQUIRE(b != nullptr);
        CHECK(aligned(b, 64));
        CHECK(arena.blockCount() == 1);

        const Arena::Marker m = arena.mark();
        const usize usedAtMark = arena.bytesUsed();
        int* values = arena.allocateArray<int>(100); // 400 바이트 → 새 블록
        REQUIRE(values != nullptr);
        for (int i = 0; i < 100; ++i) {
            values[i] = i;
        }
        CHECK(arena.blockCount() == 2);
        CHECK(arena.bytesUsed() > usedAtMark);

        arena.rewind(m);
        CHECK(arena.bytesUsed() == usedAtMark);
        CHECK(arena.blockCount() == 2); // 블록은 재사용을 위해 남는다

        struct Pod {
            int x;
            float y;
        };
        Pod* p = arena.create<Pod>(Pod{3, 1.5f});
        REQUIRE(p != nullptr);
        CHECK(p->x == 3);

        arena.reset();
        CHECK(arena.bytesUsed() == 0);
        arena.release();
        CHECK(arena.blockCount() == 0);
        CHECK(arena.bytesReserved() == 0);
    }
    CHECK(tracker.stats().bytesInUse == 0);
    CHECK(tracker.stats().allocations == tracker.stats().deallocations);
}

TEST_CASE("Arena move transfers ownership") {
    TrackingResource tracker;
    {
        Arena a(128, &tracker);
        REQUIRE(a.allocate(64) != nullptr);
        Arena b(std::move(a));
        CHECK(b.blockCount() == 1);
        CHECK(a.blockCount() == 0); // NOLINT(bugprone-use-after-move): moved-from 상태 확인
        REQUIRE(b.allocate(32) != nullptr);
    }
    CHECK(tracker.stats().bytesInUse == 0);
}

TEST_CASE("Arena reports failure as nullptr") {
    Arena arena(64, std::pmr::null_memory_resource());
    CHECK(arena.allocate(16) == nullptr);
}

TEST_CASE("Pool reuses freed blocks") {
    TrackingResource tracker;
    {
        Pool pool(24, 8, 4, &tracker);
        std::vector<void*> blocks;
        for (int i = 0; i < 10; ++i) {
            void* p = pool.allocate();
            REQUIRE(p != nullptr);
            CHECK(aligned(p, 8));
            blocks.push_back(p);
        }
        CHECK(pool.liveCount() == 10);
        CHECK(pool.chunkCount() == 3);

        void* freed = blocks.back();
        blocks.pop_back();
        pool.deallocate(freed);
        CHECK(pool.liveCount() == 9);
        CHECK(pool.allocate() == freed); // LIFO 재사용
        for (void* p : blocks) {
            pool.deallocate(p);
        }
        pool.deallocate(freed);
        CHECK(pool.liveCount() == 0);
    }
    CHECK(tracker.stats().bytesInUse == 0);
}

TEST_CASE("ObjectPool constructs and destroys") {
    struct Counted {
        int* counter;
        explicit Counted(int* c) : counter(c) { ++*counter; }
        ~Counted() { --*counter; }
    };
    int alive = 0;
    ObjectPool<Counted> pool(8);
    Counted* a = pool.create(&alive);
    Counted* b = pool.create(&alive);
    CHECK(alive == 2);
    pool.destroy(a);
    CHECK(alive == 1);
    pool.destroy(b);
    pool.destroy(nullptr);
    CHECK(alive == 0);
    CHECK(pool.liveCount() == 0);
}

TEST_CASE("TrackingResource counts pmr allocations") {
    TrackingResource tracker;
    {
        std::pmr::vector<int> v(&tracker);
        v.resize(100);
        CHECK(tracker.stats().bytesInUse >= 100 * sizeof(int));
        CHECK(tracker.stats().allocations >= 1);
    }
    const AllocationStats s = tracker.stats();
    CHECK(s.bytesInUse == 0);
    CHECK(s.peakBytes >= 100 * sizeof(int));
    CHECK(s.allocations == s.deallocations);
}
