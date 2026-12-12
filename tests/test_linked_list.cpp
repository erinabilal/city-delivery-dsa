#include "doctest.h"

#include "counting.hpp"
#include "linked_list.hpp"

#include <stdexcept>
#include <utility>
#include <vector>

namespace {

std::vector<int> collect(const delivery::LinkedList<int>& list) {
    std::vector<int> values;
    for (int value : list) {
        values.push_back(value);
    }
    return values;
}

}  // namespace

TEST_CASE("linked list starts empty") {
    delivery::LinkedList<int> list;
    CHECK(list.empty());
    CHECK(list.size() == 0);
    CHECK(list.begin() == list.end());
    CHECK_THROWS_AS(list.pop_front(), std::out_of_range);
    CHECK_THROWS_AS(list.pop_back(), std::out_of_range);
    CHECK_THROWS_AS(list.front(), std::out_of_range);
    CHECK_THROWS_AS(list.back(), std::out_of_range);
    CHECK_THROWS_AS(list.erase(list.end()), std::out_of_range);
}

TEST_CASE("linked list push, pop, and erase keep link order") {
    delivery::LinkedList<int> list;
    list.push_back(1);
    list.push_front(2);
    list.push_back(3);
    list.push_front(4);
    CHECK(collect(list) == std::vector<int>{4, 2, 1, 3});
    CHECK(list.front() == 4);
    CHECK(list.back() == 3);
    CHECK(list.size() == 4);

    CHECK(list.pop_front() == 4);
    CHECK(list.pop_back() == 3);
    CHECK(collect(list) == std::vector<int>{2, 1});

    list.push_back(5);
    list.push_back(6);
    auto it = list.begin();
    ++it;
    it = list.erase(it);
    CHECK(*it == 5);
    CHECK(collect(list) == std::vector<int>{2, 5, 6});

    while (!list.empty()) {
        list.erase(list.begin());
    }
    CHECK(list.empty());
    CHECK(list.begin() == list.end());
}

TEST_CASE("linked list copy and move own their nodes") {
    delivery::LinkedList<int> list;
    list.push_back(1);
    list.push_back(2);
    list.push_back(3);

    delivery::LinkedList<int> copy = list;
    CHECK(copy.pop_front() == 1);
    CHECK(list.front() == 1);
    CHECK(list.pop_back() == 3);
    CHECK(collect(list) == std::vector<int>{1, 2});
    CHECK(collect(copy) == std::vector<int>{2, 3});

    list = list;
    CHECK(collect(list) == std::vector<int>{1, 2});

    delivery::LinkedList<int> moved = std::move(list);
    CHECK(list.empty());
    CHECK(collect(moved) == std::vector<int>{1, 2});
    list.push_back(9);
    CHECK(collect(list) == std::vector<int>{9});
    CHECK(collect(moved) == std::vector<int>{1, 2});
}

TEST_CASE("linked list destroys a long chain and every element") {
    Counting::alive = 0;
    {
        delivery::LinkedList<Counting> list;
        for (int i = 0; i < 20000; ++i) {
            list.push_back(Counting{i});
        }
        CHECK(list.size() == 20000);
        CHECK(Counting::alive == 20000);
        CHECK(list.front().id == 0);
        CHECK(list.back().id == 19999);
        list.clear();
        CHECK(list.empty());
        CHECK(Counting::alive == 0);

        list.push_back(Counting{1});
        list.push_front(Counting{2});
    }
    CHECK(Counting::alive == 0);
}
