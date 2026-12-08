#include <doctest/doctest.h>

#include <string>

#include <axiontela/collections/SparseSet.hpp>

using namespace axiontela;

TEST_SUITE("collections") {

    TEST_CASE("sparse set: insert, find, overwrite") {
        SparseSet<std::string> s;
        s.insert(10, "ten");
        s.insert(3, "three");
        CHECK(s.size() == 2);
        CHECK(s.contains(10));
        CHECK_FALSE(s.contains(4));
        CHECK_FALSE(s.contains(1000));
        REQUIRE(s.find(3) != nullptr);
        CHECK(*s.find(3) == "three");
        s.insert(3, "THREE");
        CHECK(s.size() == 2);
        CHECK(*s.find(3) == "THREE");
    }

    TEST_CASE("sparse set: erase swaps the last element into the hole") {
        SparseSet<int> s;
        s.insert(1, 100);
        s.insert(2, 200);
        s.insert(3, 300);
        CHECK(s.erase(1));
        CHECK_FALSE(s.erase(1));
        CHECK(s.size() == 2);
        CHECK(s.keyAt(0) == 3); // 마지막이 0 번 자리로
        CHECK(s.valueAt(0) == 300);
        CHECK(*s.find(2) == 200);
        CHECK(*s.find(3) == 300);
        s.erase(3);
        s.erase(2);
        CHECK(s.empty());
    }

    TEST_CASE("sparse set: dense iteration covers every value") {
        SparseSet<int> s;
        for (u32 k = 0; k < 100; k += 7) {
            s.insert(k, static_cast<int>(k));
        }
        int sum = 0;
        for (const int v : s.values()) {
            sum += v;
        }
        int expected = 0;
        for (u32 k = 0; k < 100; k += 7) {
            expected += static_cast<int>(k);
        }
        CHECK(sum == expected);
        CHECK(s.keys().size() == s.size());
    }

} // TEST_SUITE
