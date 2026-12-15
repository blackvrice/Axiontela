#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

#include <axiontela/collections/RingBuffer.hpp>

using namespace axiontela;

TEST_SUITE("collections") {

    TEST_CASE("ring buffer: push, pop and wrap around keep FIFO order") {
        RingBuffer<int, 3> rb;
        CHECK(rb.empty());
        CHECK(rb.tryPush(1));
        CHECK(rb.tryPush(2));
        CHECK(rb.tryPush(3));
        CHECK(rb.full());
        CHECK_FALSE(rb.tryPush(4));
        CHECK(rb.popFront() == 1);
        CHECK(rb.tryPush(4)); // 물리적으로 감긴다
        std::vector<int> seen(rb.begin(), rb.end());
        CHECK(seen == std::vector<int>{2, 3, 4});
        CHECK(rb.front() == 2);
        CHECK(rb.back() == 4);
    }

    TEST_CASE("ring buffer: pushOverwrite drops the oldest element") {
        RingBuffer<std::string, 2> rb;
        rb.pushOverwrite("a");
        rb.pushOverwrite("b");
        rb.pushOverwrite("c");
        REQUIRE(rb.size() == 2);
        CHECK(rb[0] == "b");
        CHECK(rb[1] == "c");
    }

    TEST_CASE("ring buffer: destroys owned elements and supports move-only types") {
        auto counter = std::make_shared<int>(0);
        {
            RingBuffer<std::shared_ptr<int>, 4> rb;
            rb.pushBack(counter);
            rb.pushBack(counter);
            CHECK(counter.use_count() == 3);
            rb.dropFront();
            CHECK(counter.use_count() == 2);
            RingBuffer<std::shared_ptr<int>, 4> copy = rb;
            CHECK(counter.use_count() == 3);
        }
        CHECK(counter.use_count() == 1);

        RingBuffer<std::unique_ptr<int>, 2> owned;
        owned.pushBack(std::make_unique<int>(7));
        RingBuffer<std::unique_ptr<int>, 2> moved = std::move(owned);
        CHECK(owned.empty());
        CHECK(*moved.popFront() == 7);
    }

    TEST_CASE("ring buffer: clear resets the buffer") {
        RingBuffer<int, 2> rb;
        rb.pushBack(1);
        rb.pushBack(2);
        rb.clear();
        CHECK(rb.empty());
        rb.pushBack(9);
        CHECK(rb.front() == 9);
    }

    TEST_CASE("ring buffer: pushOverwrite with self-reference and default iterator equality") {
        RingBuffer<std::string, 2> rb;
        rb.pushBack("first");
        rb.pushBack("second");
        rb.pushOverwrite(rb.front());
        REQUIRE(rb.size() == 2);
        CHECK(rb[0] == "second");
        CHECK(rb[1] == "first");

        RingBuffer<std::string, 2>::Iterator<false> defIt;
        CHECK_FALSE(defIt == rb.begin());
    }

} // TEST_SUITE
