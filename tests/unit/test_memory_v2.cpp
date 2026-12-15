#include <doctest/doctest.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <memory_resource>
#include <string>
#include <thread>
#include <vector>

#include <axiontela/memory/Alignment.hpp>
#include <axiontela/memory/Arena.hpp>
#include <axiontela/memory/FreeListAllocator.hpp>
#include <axiontela/memory/LinearAllocator.hpp>
#include <axiontela/memory/PageAllocator.hpp>
#include <axiontela/memory/Pool.hpp>
#include <axiontela/memory/SlabAllocator.hpp>
#include <axiontela/memory/TrackingResource.hpp>

using namespace axiontela;

TEST_SUITE("memory_v2") {

    TEST_CASE("alignment: alignDown, alignOffset, alignedAlloc/Free") {
        CHECK(alignDown(15, 8) == 8);
        CHECK(alignDown(16, 8) == 16);
        CHECK(alignOffset(13, 16) == 3);
        CHECK(alignOffset(16, 16) == 0);

        void* p = alignedAlloc(256, 64);
        REQUIRE(p != nullptr);
        CHECK(isAligned(p, 64));
        std::memset(p, 0xAB, 256);
        alignedFree(p, 64);
        alignedFree(nullptr, 64);

        CHECK(alignedAlloc(64, 0) == nullptr);
        CHECK(alignedAlloc(64, 12) == nullptr);
        CHECK(alignedAlloc(std::numeric_limits<usize>::max(), 64) == nullptr);
    }

    TEST_CASE("LinearAllocator and StackAllocator: bump, rewind, highWaterMark, overflow") {
        alignas(64) std::byte buf[512];
        LinearAllocator linear(buf, sizeof(buf));
        void* a = linear.allocate(32, 16);
        void* b = linear.allocate(64, 64);
        REQUIRE(a != nullptr);
        REQUIRE(b != nullptr);
        CHECK(isAligned(a, 16));
        CHECK(isAligned(b, 64));
        CHECK(linear.bytesUsed() > 0);
        CHECK(linear.highWaterMark() == linear.bytesUsed());
        CHECK(linear.allocate(1024, 16) == nullptr); // 용량 초과
        linear.reset();
        CHECK(linear.bytesUsed() == 0);
        CHECK(linear.highWaterMark() >= 96);

        StackAllocator stack(512);
        auto m0 = stack.mark();
        int* x = stack.allocateArray<int>(16);
        REQUIRE(x != nullptr);
        auto m1 = stack.mark();
        double* y = stack.allocateArray<double>(8);
        REQUIRE(y != nullptr);
        CHECK(stack.bytesUsed() > m1);
        stack.rewind(m1);
        CHECK(stack.bytesUsed() == m1);
        stack.rewind(m0);
        CHECK(stack.bytesUsed() == 0);
    }

    TEST_CASE("ScratchAllocator and threadScratchArena: RAII rewind and thread isolation") {
        Arena& mainScratch = threadScratchArena();
        const usize before = mainScratch.bytesUsed();
        {
            ScratchAllocator s;
            int* arr = s.allocateArray<int>(128);
            REQUIRE(arr != nullptr);
            arr[0] = 7;
            arr[127] = 9;
            CHECK(mainScratch.bytesUsed() > before);
        }
        CHECK(mainScratch.bytesUsed() == before);

        // 다른 스레드는 독립된 thread_local Arena 를 가져야 한다
        const Arena* otherAddr = nullptr;
        std::thread t([&] {
            otherAddr = &threadScratchArena();
            ScratchAllocator s;
            REQUIRE(s.allocate(256, 32) != nullptr);
        });
        t.join();
        CHECK(otherAddr != nullptr);
        CHECK(otherAddr != &mainScratch);
    }

    TEST_CASE("FreeListAllocator: split, coalesce, alignment, fragmentation measurement") {
        TrackingResource tracker;
        {
            FreeListAllocator alloc(4096, &tracker);
            void* a = alloc.allocate(256, 16);
            void* b = alloc.allocate(256, 64);
            void* c = alloc.allocate(256, 32);
            REQUIRE(a != nullptr);
            REQUIRE(b != nullptr);
            REQUIRE(c != nullptr);
            CHECK(isAligned(a, 16));
            CHECK(isAligned(b, 64));
            CHECK(isAligned(c, 32));
            CHECK(alloc.liveAllocations() == 3);

            // 가운데(b) 를 빼고 a 만 해제 → 2개 빈 블록(단편화 > 0)
            alloc.deallocate(a);
            const FreeListStats mid = alloc.stats();
            CHECK(mid.freeBlockCount == 2);
            CHECK(mid.fragmentationRatio > 0.0);

            // b 와 c 를 해제하면 모두 단일 빈 블록으로 병합되어야 한다
            alloc.deallocate(b);
            alloc.deallocate(c);
            const FreeListStats end = alloc.stats();
            CHECK(end.liveAllocations == 0);
            CHECK(end.bytesUsed == 0);
            CHECK(end.freeBlockCount == 1);
            CHECK(end.fragmentationRatio == doctest::Approx(0.0));

            // 병합 후 대형 블록 재할당 가능
            void* big = alloc.allocate(3000, 16);
            REQUIRE(big != nullptr);
            alloc.deallocate(big);
        }
        CHECK(tracker.stats().bytesInUse == 0);
    }

    TEST_CASE("SlabAllocator and SlabResource: size classes, fallback, pmr integration") {
        TrackingResource tracker;
        {
            SlabResource slabRes(32, &tracker);
            void* s16 = slabRes.slab().allocate(12, 8);
            void* s256 = slabRes.slab().allocate(200, 16);
            void* big = slabRes.slab().allocate(4096, 16); // upstream 폴백
            REQUIRE(s16 != nullptr);
            REQUIRE(s256 != nullptr);
            REQUIRE(big != nullptr);
            CHECK(slabRes.slab().liveSlabBlocks() == 2);
            CHECK(slabRes.slab().fallbackAllocations() == 1);

            slabRes.slab().deallocate(s16, 12, 8);
            slabRes.slab().deallocate(s256, 200, 16);
            slabRes.slab().deallocate(big, 4096, 16);
            CHECK(slabRes.slab().liveSlabBlocks() == 0);
            CHECK(slabRes.slab().fallbackAllocations() == 0);

            std::pmr::vector<int> vec(&slabRes);
            for (int i = 0; i < 300; ++i) {
                vec.push_back(i);
            }
            CHECK(vec.size() == 300);
            CHECK(vec[299] == 299);
        }
        CHECK(tracker.stats().bytesInUse == 0);
    }

    TEST_CASE("PageAllocator: page size, allocate, write, deallocate, invalid size") {
        const usize page = PageAllocator::pageSize();
        CHECK(isPowerOfTwo(page));
        CHECK(page >= 4096);

        CHECK_FALSE(PageAllocator::allocate(0).has_value());
        CHECK(PageAllocator::allocate(0).error().code == ErrorCode::InvalidArgument);

        auto alloc = PageAllocator::allocate(page + 100);
        REQUIRE(alloc.has_value());
        CHECK(alloc->size == page * 2);
        CHECK(isAligned(alloc->data, page));
        std::memset(alloc->data, 0x5A, alloc->size);
        CHECK(PageAllocator::deallocate(*alloc).has_value());
        CHECK(PageAllocator::deallocate(PageAllocation{}).has_value());
    }

    TEST_CASE("ArenaResource: std::pmr container integration") {
        Arena arena(4096);
        ArenaResource res(arena);
        std::pmr::vector<int> v(&res);
        for (int i = 0; i < 100; ++i) {
            v.push_back(i * 2);
        }
        CHECK(v[50] == 100);
        CHECK(arena.bytesUsed() >= 100 * sizeof(int));
    }

    TEST_CASE("TrackingResource tagging and BudgetResource enforcement") {
        TrackingResource tracker;
        {
            ScopedAllocationTag outer("scene");
            CHECK(ScopedAllocationTag::current() == "scene");
            std::pmr::vector<int> a(&tracker);
            a.resize(64);
            {
                ScopedAllocationTag inner("physics");
                CHECK(ScopedAllocationTag::current() == "physics");
                std::pmr::vector<int> b(&tracker);
                b.resize(32);
                CHECK(tracker.tagStats("physics").bytesInUse >= 32 * sizeof(int));
            }
            CHECK(ScopedAllocationTag::current() == "scene");
            CHECK(tracker.tagStats("physics").bytesInUse == 0);
            CHECK(tracker.tagStats("physics").peakBytes >= 32 * sizeof(int));
            CHECK(tracker.tagStats("scene").bytesInUse >= 64 * sizeof(int));
        }
        CHECK(ScopedAllocationTag::current().empty());
        CHECK(tracker.tagStats("scene").bytesInUse == 0);
        CHECK(tracker.allTagStats().size() == 2);

        BudgetResource budget(512, &tracker);
        void* p1 = budget.allocate(256, 8);
        REQUIRE(p1 != nullptr);
        CHECK(budget.bytesInUse() == 256);
        CHECK(budget.remainingBudget() == 256);
        CHECK_THROWS_AS((void)budget.allocate(300, 8), std::bad_alloc);
        CHECK(budget.rejectedCount() == 1);
        budget.deallocate(p1, 256, 8);
        CHECK(budget.bytesInUse() == 0);
        void* p2 = budget.allocate(400, 8);
        REQUIRE(p2 != nullptr);
        budget.deallocate(p2, 400, 8);
        CHECK(tracker.stats().bytesInUse == 0);
    }

} // TEST_SUITE
