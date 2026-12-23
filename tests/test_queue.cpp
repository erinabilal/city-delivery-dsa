#include "doctest.h"

#include "counting.hpp"
#include "queue.hpp"

#include <stdexcept>
#include <utility>
#include <vector>


using namespace std;
namespace {

struct MoveOnly {
    int value;

    explicit MoveOnly(int v) : value(v) {}

    MoveOnly(const MoveOnly&) = delete;
    MoveOnly& operator=(const MoveOnly&) = delete;
    MoveOnly(MoveOnly&&) noexcept = default;
    MoveOnly& operator=(MoveOnly&&) noexcept = default;
};

}  // namespace

// queue starts empty.
TEST_CASE("queue starts empty") {
    delivery::Queue<int> queue;
    CHECK(queue.empty());
    CHECK(queue.size() == 0);
    CHECK(queue.capacity() == 0);
    CHECK_THROWS_AS(queue.pop(), out_of_range);
    CHECK_THROWS_AS(queue.front(), out_of_range);
    CHECK_THROWS_AS(queue.back(), out_of_range);
}

// queue is fifo and doubles when it grows.
TEST_CASE("queue is FIFO and doubles when it grows") {
    delivery::Queue<int> queue;
    const vector<int> expected_capacity{1, 2, 4, 4, 8, 8, 8, 8};
    for (int i = 0; i < 8; ++i) {
        queue.push(i);
        CHECK(queue.capacity() == expected_capacity[static_cast<size_t>(i)]);
    }
    CHECK(queue.front() == 0);
    CHECK(queue.back() == 7);

    vector<int> popped;
    while (!queue.empty()) {
        popped.push_back(queue.pop());
    }
    CHECK(popped == vector<int>{0, 1, 2, 3, 4, 5, 6, 7});
    // draining doesn't throw the buffer away, so the next push reuses it.
    CHECK(queue.capacity() == 8);
    queue.push(9);
    CHECK(queue.capacity() == 8);
    CHECK(queue.pop() == 9);
}

// queue wraps around instead of growing into free slots.
TEST_CASE("queue wraps around instead of growing into free slots") {
    delivery::Queue<int> queue;
    for (int i = 0; i < 4; ++i) {
        queue.push(i);
    }
    CHECK(queue.capacity() == 4);
    CHECK(queue.pop() == 0);
    CHECK(queue.pop() == 1);
    CHECK(queue.pop() == 2);
    CHECK(queue.capacity() == 4);
    CHECK(queue.front() == 3);

    queue.push(4);
    queue.push(5);
    queue.push(6);
    CHECK(queue.size() == 4);
    CHECK(queue.capacity() == 4);
    CHECK(queue.front() == 3);
    CHECK(queue.back() == 6);

    // the buffer is full again, and the live range already wrapped, so the
    // next push has to copy that wrapped order into a larger buffer.
    queue.push(7);
    CHECK(queue.capacity() == 8);
    CHECK(queue.pop() == 3);
    CHECK(queue.pop() == 4);
    CHECK(queue.pop() == 5);
    CHECK(queue.pop() == 6);
    CHECK(queue.pop() == 7);
    CHECK(queue.empty());
}

// queue keeps a fixed capacity across many wrap cycles.
TEST_CASE("queue keeps a fixed capacity across many wrap cycles") {
    delivery::Queue<int> queue;
    for (int i = 0; i < 8; ++i) {
        queue.push(i);
    }
    CHECK(queue.capacity() == 8);

    int next = 8;
    for (int cycle = 0; cycle < 10000; ++cycle) {
        CHECK(queue.pop() == next - 8);
        queue.push(next);
        ++next;
        CHECK(queue.capacity() == 8);
        CHECK(queue.size() == 8);
    }
    CHECK(queue.front() == next - 8);
    CHECK(queue.back() == next - 1);
}

// queue move leaves the source empty and destroys elements.
TEST_CASE("queue move leaves the source empty and destroys elements") {
    delivery::Queue<MoveOnly> queue;
    queue.push(MoveOnly{1});
    queue.push(MoveOnly{2});
    delivery::Queue<MoveOnly> moved = move(queue);
    CHECK(queue.empty());
    CHECK(moved.pop().value == 1);
    CHECK(moved.front().value == 2);
    queue.push(MoveOnly{3});
    CHECK(queue.pop().value == 3);

    Counting::alive = 0;
    {
        delivery::Queue<Counting> counted;
        for (int i = 0; i < 64; ++i) {
            counted.push(Counting{i});
        }
        CHECK(Counting::alive == 64);
        for (int i = 0; i < 40; ++i) {
            CHECK(counted.pop().id == i);
        }
        CHECK(Counting::alive == 24);
        counted.clear();
        CHECK(Counting::alive == 0);
    }
    CHECK(Counting::alive == 0);
}
