#include "doctest.h"

#include "counting.hpp"
#include "stack.hpp"

#include <stdexcept>
#include <utility>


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

// stack starts empty.
TEST_CASE("stack starts empty") {
    delivery::Stack<int> stack;
    CHECK(stack.empty());
    CHECK(stack.size() == 0);
    CHECK_THROWS_AS(stack.pop(), out_of_range);
    CHECK_THROWS_AS(stack.top(), out_of_range);
}

// stack pops in reverse push order.
TEST_CASE("stack pops in reverse push order") {
    delivery::Stack<int> stack;
    stack.push(1);
    stack.push(2);
    stack.push(3);
    CHECK(stack.top() == 3);
    CHECK(stack.pop() == 3);
    CHECK(stack.pop() == 2);
    CHECK(stack.pop() == 1);
    CHECK(stack.empty());
    CHECK_THROWS_AS(stack.pop(), out_of_range);

    for (int i = 0; i < 1000; ++i) {
        stack.push(i);
    }
    CHECK(stack.size() == 1000);
    for (int i = 999; i >= 0; --i) {
        CHECK(stack.pop() == i);
    }
    CHECK(stack.empty());
}

// stack stores move-only values and destroys them.
TEST_CASE("stack stores move-only values and destroys them") {
    delivery::Stack<MoveOnly> stack;
    stack.push(MoveOnly{4});
    stack.push(MoveOnly{5});
    CHECK(stack.pop().value == 5);
    CHECK(stack.top().value == 4);

    Counting::alive = 0;
    {
        delivery::Stack<Counting> counted;
        counted.push(Counting{1});
        counted.push(Counting{2});
        CHECK(Counting::alive == 2);
        counted.clear();
        CHECK(Counting::alive == 0);
        counted.push(Counting{3});
    }
    CHECK(Counting::alive == 0);
}
