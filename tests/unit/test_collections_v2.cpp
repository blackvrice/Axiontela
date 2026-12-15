#include <doctest/doctest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include <axiontela/collections/DynamicBitSet.hpp>
#include <axiontela/collections/FixedString.hpp>
#include <axiontela/collections/FlatMap.hpp>
#include <axiontela/collections/FlatSet.hpp>
#include <axiontela/collections/FreeList.hpp>
#include <axiontela/collections/IntrusiveList.hpp>
#include <axiontela/collections/SlotMap.hpp>
#include <axiontela/collections/SparseSet.hpp>
#include <axiontela/collections/StableVector.hpp>
#include <axiontela/collections/StaticVector.hpp>

using namespace axiontela;

namespace {

struct ThrowOnCopy {
    int value = 0;
    bool shouldThrow = false;
    ThrowOnCopy(int v, bool t = false) : value(v), shouldThrow(t) {}
    ThrowOnCopy(const ThrowOnCopy& o) : value(o.value), shouldThrow(o.shouldThrow) {
        if (shouldThrow) {
            throw std::runtime_error("copy failed");
        }
    }
    ThrowOnCopy(ThrowOnCopy&&) noexcept = default;
    ThrowOnCopy& operator=(const ThrowOnCopy&) = default;
    ThrowOnCopy& operator=(ThrowOnCopy&&) noexcept = default;
};

struct ItemNode {
    int id = 0;
    IntrusiveListHook hook;
};

} // namespace

TEST_SUITE("collections_v2") {

    TEST_CASE("StaticVector: capacity cap, lifetime, copy/move, exception safety") {
        auto shared = std::make_shared<int>(1);
        {
            StaticVector<std::shared_ptr<int>, 3> v;
            CHECK(v.tryPushBack(shared));
            CHECK(v.tryPushBack(shared));
            CHECK(v.tryPushBack(shared));
            CHECK(v.full());
            CHECK_FALSE(v.tryPushBack(shared));
            CHECK(shared.use_count() == 4);

            StaticVector<std::shared_ptr<int>, 3> copy = v;
            CHECK(copy.size() == 3);
            CHECK(shared.use_count() == 7);

            StaticVector<std::shared_ptr<int>, 3> moved = std::move(copy);
            CHECK(copy.empty());
            CHECK(moved.size() == 3);
            moved.eraseUnordered(0);
            CHECK(moved.size() == 2);
        }
        CHECK(shared.use_count() == 1);

        using ThrowVec = StaticVector<ThrowOnCopy, 4>;
        ThrowVec tv;
        tv.emplace_back(1, false);
        tv.emplace_back(2, true);
        CHECK_THROWS_AS((void)ThrowVec(tv), std::runtime_error);
    }

    TEST_CASE("FlatMap and FlatSet: sorted order, heterogeneous lookup, erase") {
        FlatMap<std::string, int> map;
        CHECK(map.insertOrAssign("charlie", 3).second);
        CHECK(map.insertOrAssign("alice", 1).second);
        CHECK(map.insertOrAssign("bob", 2).second);
        CHECK_FALSE(map.insertOrAssign("bob", 20).second);

        REQUIRE(map.size() == 3);
        CHECK(map.find(std::string_view("alice")) != nullptr);
        CHECK(*map.find(std::string_view("bob")) == 20);
        CHECK(map.find(std::string_view("missing")) == nullptr);

        std::vector<std::string> keys;
        for (const auto& [k, v] : map) {
            keys.push_back(k);
        }
        CHECK(keys == std::vector<std::string>{"alice", "bob", "charlie"});
        CHECK(map.erase(std::string_view("bob")));
        CHECK_FALSE(map.contains(std::string_view("bob")));
        CHECK(map.size() == 2);

        FlatSet<int> set;
        CHECK(set.insert(30).second);
        CHECK(set.insert(10).second);
        CHECK(set.insert(20).second);
        CHECK_FALSE(set.insert(20).second);
        CHECK(std::vector<int>(set.begin(), set.end()) == std::vector<int>{10, 20, 30});
        CHECK(set.erase(20));
        CHECK_FALSE(set.contains(20));
    }

    TEST_CASE("SlotMap: generational handles detect dangling keys and dense iteration works") {
        struct AssetTag {};
        SlotMap<std::string, AssetTag> map;
        const auto h1 = map.emplace("mesh_a");
        const auto h2 = map.emplace("mesh_b");
        const auto h3 = map.emplace("mesh_c");
        CHECK(map.size() == 3);
        REQUIRE(map.find(h2) != nullptr);
        CHECK(*map.find(h2) == "mesh_b");

        CHECK(map.erase(h2));
        CHECK_FALSE(map.erase(h2));
        CHECK(map.find(h2) == nullptr);
        CHECK(map.size() == 2);

        // 재사용된 슬롯은 generation 이 증가하므로 h2 는 여전히 무효해야 한다
        const auto h4 = map.emplace("mesh_d");
        CHECK(h4.index == h2.index);
        CHECK(h4.generation != h2.generation);
        CHECK(map.find(h2) == nullptr);
        REQUIRE(map.find(h4) != nullptr);
        CHECK(*map.find(h4) == "mesh_d");
        CHECK(*map.find(h1) == "mesh_a");
        CHECK(*map.find(h3) == "mesh_c");

        map.clear();
        CHECK(map.empty());
        CHECK(map.find(h1) == nullptr);
        CHECK(map.find(h4) == nullptr);
    }

    TEST_CASE("StableVector: pointers and references remain stable across chunk growth") {
        StableVector<int, 8> sv;
        int* firstPtr = &sv.emplace_back(100);
        std::vector<int*> ptrs{firstPtr};
        for (int i = 1; i < 64; ++i) {
            ptrs.push_back(&sv.emplace_back(100 + i));
        }
        CHECK(sv.size() == 64);
        for (usize i = 0; i < 64; ++i) {
            CHECK(ptrs[i] == &sv[i]);
            CHECK(*ptrs[i] == 100 + static_cast<int>(i));
        }

        StableVector<int, 8> copy = sv;
        CHECK(copy.size() == 64);
        CHECK(copy[63] == 163);
        StableVector<int, 8> moved = std::move(copy);
        CHECK(copy.empty());
        CHECK(moved.size() == 64);
    }

    TEST_CASE("DynamicBitSet: bit operations, popcount, findFirstSet/Zero, resize") {
        DynamicBitSet bs(130);
        CHECK(bs.size() == 130);
        CHECK(bs.none());
        CHECK(bs.findFirstSet() == std::nullopt);
        CHECK(bs.findFirstZero() == 0);

        bs.set(5);
        bs.set(64);
        bs.set(129);
        CHECK(bs.count() == 3);
        CHECK(bs.test(5));
        CHECK(bs.test(64));
        CHECK(bs.test(129));
        CHECK(bs.findFirstSet() == 5);
        bs.flip(5);
        CHECK(bs.findFirstSet() == 64);

        DynamicBitSet other(130, true);
        CHECK(other.all());
        CHECK(other.count() == 130);
        CHECK(other.findFirstZero() == std::nullopt);
        other ^= bs;
        CHECK(other.count() == 128);
        CHECK_FALSE(other.test(64));
        CHECK_FALSE(other.test(129));
    }

    TEST_CASE("FreeList: LIFO index reuse and double-release protection") {
        FreeList fl;
        const u32 a = fl.acquire();
        const u32 b = fl.acquire();
        const u32 c = fl.acquire();
        CHECK(a == 0);
        CHECK(b == 1);
        CHECK(c == 2);
        CHECK(fl.liveCount() == 3);
        CHECK(fl.release(b));
        CHECK_FALSE(fl.release(b)); // 중복 해제 거부
        CHECK_FALSE(fl.isAllocated(b));
        CHECK(fl.acquire() == b);
        CHECK(fl.liveCount() == 3);
    }

    TEST_CASE("IntrusiveList: zero-allocation push, pop, erase, move") {
        ItemNode n1{1, {}}, n2{2, {}}, n3{3, {}};
        IntrusiveList<ItemNode, &ItemNode::hook> list;
        list.pushBack(n1);
        list.pushBack(n2);
        list.pushFront(n3);
        REQUIRE(list.size() == 3);
        CHECK(list.front().id == 3);
        CHECK(list.back().id == 2);

        list.erase(n1);
        CHECK_FALSE(n1.hook.linked());
        std::vector<int> ids;
        for (const ItemNode& n : list) {
            ids.push_back(n.id);
        }
        CHECK(ids == std::vector<int>{3, 2});

        IntrusiveList<ItemNode, &ItemNode::hook> moved = std::move(list);
        CHECK(list.empty());
        CHECK(moved.size() == 2);
        CHECK(moved.popFront()->id == 3);
        CHECK(moved.popBack()->id == 2);
        CHECK(moved.popFront() == nullptr);
    }

    TEST_CASE("FixedString and SparseSet v0.2.0 improvements") {
        FixedString<16> s = FixedString<16>::from("eco.");
        CHECK(s.append("rabbit"));
        CHECK(s == "eco.rabbit");
        CHECK(s.startsWith("eco."));
        CHECK(s.endsWith("rabbit"));
        CHECK(std::string_view(s.c_str()) == "eco.rabbit");
        CHECK_FALSE(s.append("1234567890"));
        CHECK(s == "eco.rabbit");

        std::unordered_map<FixedString<16>, int> hashMap;
        hashMap[s] = 99;
        CHECK(hashMap[FixedString<16>::from("eco.rabbit")] == 99);
        s.clear();
        CHECK(s.empty());

        SparseSet<int> sparse;
        sparse.insert(100, 1);
        sparse.insert(2, 2);
        sparse.erase(100);
        sparse.shrinkToFit();
        CHECK(sparse.size() == 1);
        CHECK(*sparse.find(2) == 2);
    }

} // TEST_SUITE
