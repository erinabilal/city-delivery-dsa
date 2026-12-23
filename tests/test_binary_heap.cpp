#include "doctest.h"

#include "binary_heap.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <numeric>
#include <random>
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

struct MoveOnlyLess {
    // custom rank used by the heap test.
    bool operator()(const MoveOnly& a, const MoveOnly& b) const { return a.value < b.value; }
};

// smaller priority ranks lower. equal priority: the later arrival ranks lower,
// so the earlier one reaches the top first.
struct Job {
    int priority;
    int arrival;
    int id;
};

struct HigherPriorityFirst {
    // custom rank used by the heap test.
    bool operator()(const Job& a, const Job& b) const {
        if (a.priority != b.priority) {
            return a.priority < b.priority;
        }
        return a.arrival > b.arrival;
    }
};

}  // namespace

// binary heap starts empty.
TEST_CASE("binary heap starts empty") {
    delivery::BinaryHeap<int> heap;
    CHECK(heap.empty());
    CHECK(heap.size() == 0);
    CHECK(heap.is_valid());
    CHECK_THROWS_AS(heap.pop(), out_of_range);
    CHECK_THROWS_AS(heap.top(), out_of_range);
}

// binary heap pops the greatest element first.
TEST_CASE("binary heap pops the greatest element first") {
    delivery::BinaryHeap<int> heap;
    heap.push(5);
    heap.push(1);
    heap.push(4);
    heap.push(2);
    heap.push(3);
    heap.push(5);
    CHECK(heap.is_valid());
    CHECK(heap.top() == 5);

    const vector<int> expected{5, 5, 4, 3, 2, 1};
    vector<int> popped;
    while (!heap.empty()) {
        CHECK(heap.is_valid());
        popped.push_back(heap.pop());
    }
    CHECK(popped == expected);
    CHECK(heap.is_valid());
}

// binary heap follows a custom comparator.
TEST_CASE("binary heap follows a custom comparator") {
    delivery::BinaryHeap<int, greater<int>> min_heap;
    for (int value : {4, 1, 3, 2}) {
        min_heap.push(value);
    }
    CHECK(min_heap.pop() == 1);
    CHECK(min_heap.pop() == 2);
    CHECK(min_heap.pop() == 3);
    CHECK(min_heap.pop() == 4);

    delivery::BinaryHeap<Job, HigherPriorityFirst> jobs;
    jobs.push(Job{1, 0, 10});
    jobs.push(Job{5, 2, 11});
    jobs.push(Job{5, 1, 12});
    jobs.push(Job{3, 3, 13});
    CHECK(jobs.is_valid());
    CHECK(jobs.pop().id == 12);
    CHECK(jobs.pop().id == 11);
    CHECK(jobs.pop().id == 13);
    CHECK(jobs.pop().id == 10);
}

// binary heap stays ordered across random pushes.
TEST_CASE("binary heap stays ordered across random pushes") {
    vector<int> values(1000);
    iota(values.begin(), values.end(), 0);
    mt19937 rng(42);
    shuffle(values.begin(), values.end(), rng);

    delivery::BinaryHeap<int> heap;
    for (int value : values) {
        heap.push(value);
        REQUIRE(heap.is_valid());
    }
    CHECK(heap.size() == values.size());

    int previous = heap.pop();
    while (!heap.empty()) {
        REQUIRE(heap.is_valid());
        const int value = heap.pop();
        CHECK(previous >= value);
        previous = value;
    }
}

// binary heap moves move-only values.
TEST_CASE("binary heap moves move-only values") {
    delivery::BinaryHeap<MoveOnly, MoveOnlyLess> heap;
    heap.push(MoveOnly{2});
    heap.push(MoveOnly{9});
    heap.push(MoveOnly{4});
    CHECK(heap.top().value == 9);
    CHECK(heap.pop().value == 9);
    CHECK(heap.pop().value == 4);

    delivery::BinaryHeap<MoveOnly, MoveOnlyLess> moved = move(heap);
    CHECK(heap.empty());
    CHECK(moved.pop().value == 2);
    heap.push(MoveOnly{1});
    CHECK(heap.top().value == 1);
}
