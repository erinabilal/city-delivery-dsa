#include "doctest.h"

#include "avl_tree.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <numeric>
#include <random>
#include <vector>


using namespace std;
namespace {

// collect keys in sorted order.
vector<int> in_order_keys(const delivery::AVLTree<int, int>& tree) {
    vector<int> keys;
    tree.in_order([&](const int& key, const int&) { keys.push_back(key); });
    return keys;
}

// collect keys in pre-order, so rotations are visible.
vector<int> pre_order_keys(const delivery::AVLTree<int, int>& tree) {
    vector<int> keys;
    tree.pre_order([&](const int& key, const int&) { keys.push_back(key); });
    return keys;
}

}  // namespace

// avl tree starts empty.
TEST_CASE("AVL tree starts empty") {
    delivery::AVLTree<int, int> tree;
    CHECK(tree.empty());
    CHECK(tree.size() == 0);
    CHECK(tree.height() == -1);
    CHECK(tree.find(1) == nullptr);
    CHECK_FALSE(tree.contains(1));
    CHECK_FALSE(tree.erase(1));
    CHECK(in_order_keys(tree).empty());
    CHECK(tree.is_consistent());
}

// avl tree rejects duplicate keys.
TEST_CASE("AVL tree rejects duplicate keys") {
    delivery::AVLTree<int, int> tree;
    CHECK(tree.insert(5, 100));
    CHECK_FALSE(tree.insert(5, 200));
    CHECK(tree.size() == 1);
    REQUIRE(tree.find(5) != nullptr);
    CHECK(*tree.find(5) == 100);
    CHECK(tree.height() == 0);
    CHECK(tree.is_consistent());

    CHECK(tree.insert(1, 1));
    CHECK(tree.insert(9, 9));
    CHECK_FALSE(tree.insert(1, 7));
    CHECK_FALSE(tree.insert(9, 7));
    CHECK(tree.size() == 3);
    CHECK(*tree.find(1) == 1);
    CHECK(*tree.find(9) == 9);
    CHECK(tree.is_consistent());
}

// avl tree right rotation balances a left-left insert.
TEST_CASE("AVL tree right rotation balances a left-left insert") {
    delivery::AVLTree<int, int> tree;
    CHECK(tree.insert(30, 0));
    CHECK(tree.insert(20, 0));
    CHECK(tree.insert(10, 0));
    CHECK(pre_order_keys(tree) == vector<int>{20, 10, 30});
    CHECK(in_order_keys(tree) == vector<int>{10, 20, 30});
    CHECK(tree.height() == 1);
    CHECK(tree.is_consistent());
}

// avl tree left rotation balances a right-right insert.
TEST_CASE("AVL tree left rotation balances a right-right insert") {
    delivery::AVLTree<int, int> tree;
    CHECK(tree.insert(10, 0));
    CHECK(tree.insert(20, 0));
    CHECK(tree.insert(30, 0));
    CHECK(pre_order_keys(tree) == vector<int>{20, 10, 30});
    CHECK(in_order_keys(tree) == vector<int>{10, 20, 30});
    CHECK(tree.height() == 1);
    CHECK(tree.is_consistent());
}

// avl tree left-right rotation balances an inside-left insert.
TEST_CASE("AVL tree left-right rotation balances an inside-left insert") {
    delivery::AVLTree<int, int> tree;
    CHECK(tree.insert(30, 0));
    CHECK(tree.insert(10, 0));
    CHECK(tree.insert(20, 0));
    CHECK(pre_order_keys(tree) == vector<int>{20, 10, 30});
    CHECK(in_order_keys(tree) == vector<int>{10, 20, 30});
    CHECK(tree.height() == 1);
    CHECK(tree.is_consistent());
}

// avl tree right-left rotation balances an inside-right insert.
TEST_CASE("AVL tree right-left rotation balances an inside-right insert") {
    delivery::AVLTree<int, int> tree;
    CHECK(tree.insert(10, 0));
    CHECK(tree.insert(30, 0));
    CHECK(tree.insert(20, 0));
    CHECK(pre_order_keys(tree) == vector<int>{20, 10, 30});
    CHECK(in_order_keys(tree) == vector<int>{10, 20, 30});
    CHECK(tree.height() == 1);
    CHECK(tree.is_consistent());
}

// avl tree rebalances after delete and removes a node with two children.
TEST_CASE("AVL tree rebalances after delete and removes a node with two children") {
    delivery::AVLTree<int, int> left_heavy;
    CHECK(left_heavy.insert(3, 0));
    CHECK(left_heavy.insert(2, 0));
    CHECK(left_heavy.insert(4, 0));
    CHECK(left_heavy.insert(1, 0));
    CHECK(left_heavy.erase(4));
    CHECK(pre_order_keys(left_heavy) == vector<int>{2, 1, 3});
    CHECK(left_heavy.height() == 1);
    CHECK(left_heavy.is_consistent());

    delivery::AVLTree<int, int> right_heavy;
    CHECK(right_heavy.insert(2, 0));
    CHECK(right_heavy.insert(1, 0));
    CHECK(right_heavy.insert(3, 0));
    CHECK(right_heavy.insert(4, 0));
    CHECK(right_heavy.erase(1));
    CHECK(pre_order_keys(right_heavy) == vector<int>{3, 2, 4});
    CHECK(right_heavy.height() == 1);
    CHECK(right_heavy.is_consistent());

    delivery::AVLTree<int, int> tree;
    CHECK(tree.insert(2, 20));
    CHECK(tree.insert(1, 10));
    CHECK(tree.insert(3, 30));
    CHECK(tree.erase(2));
    CHECK(pre_order_keys(tree) == vector<int>{3, 1});
    CHECK(in_order_keys(tree) == vector<int>{1, 3});
    REQUIRE(tree.find(3) != nullptr);
    CHECK(*tree.find(3) == 30);
    REQUIRE(tree.find(1) != nullptr);
    CHECK(*tree.find(1) == 10);
    CHECK(tree.find(2) == nullptr);
    CHECK_FALSE(tree.erase(2));
    CHECK(tree.erase(1));
    CHECK(tree.erase(3));
    CHECK(tree.empty());
    CHECK(tree.height() == -1);
    CHECK(tree.is_consistent());
}

// avl tree stays balanced for sorted inserts and deletes.
TEST_CASE("AVL tree stays balanced for sorted inserts and deletes") {
    delivery::AVLTree<int, int> tree;
    constexpr int count = 3000;
    for (int key = 0; key < count; ++key) {
        REQUIRE_MESSAGE(tree.insert(key, key * 3), "insert " << key);
        REQUIRE_MESSAGE(tree.is_consistent(), "after insert " << key);
    }
    CHECK(tree.size() == static_cast<size_t>(count));
    // a stick of 3000 nodes would have height 2999. an avl tree of this size
    // stays near log2(count).
    CHECK(tree.height() >= 11);
    CHECK(tree.height() <= 24);
    CHECK_FALSE(tree.insert(0, 1));
    CHECK(tree.size() == static_cast<size_t>(count));
    CHECK(*tree.find(0) == 0);

    CHECK(in_order_keys(tree).size() == static_cast<size_t>(count));
    int previous = -1;
    tree.in_order([&](const int& key, const int& value) {
        CHECK(key == previous + 1);
        CHECK(value == key * 3);
        previous = key;
    });
    CHECK(previous == count - 1);

    for (int key = count - 1; key >= 0; --key) {
        REQUIRE_MESSAGE(tree.erase(key), "erase " << key);
        REQUIRE_MESSAGE(tree.is_consistent(), "after erase " << key);
    }
    CHECK(tree.empty());
    CHECK(tree.height() == -1);
}

// avl tree stays balanced for random inserts and deletes.
TEST_CASE("AVL tree stays balanced for random inserts and deletes") {
    constexpr int count = 3000;
    vector<int> keys(static_cast<size_t>(count));
    iota(keys.begin(), keys.end(), 0);
    mt19937 rng(42);
    shuffle(keys.begin(), keys.end(), rng);

    delivery::AVLTree<int, int> tree;
    for (int key : keys) {
        REQUIRE_MESSAGE(tree.insert(key, key + 1), "insert " << key);
        REQUIRE_MESSAGE(tree.is_consistent(), "after insert " << key);
    }
    CHECK_FALSE(tree.insert(keys.front(), 0));
    REQUIRE(tree.find(keys.front()) != nullptr);
    CHECK(*tree.find(keys.front()) == keys.front() + 1);
    CHECK(tree.height() >= 11);
    CHECK(tree.height() <= 24);

    for (int key = 0; key < count; ++key) {
        const int* value = tree.find(key);
        REQUIRE(value != nullptr);
        CHECK(*value == key + 1);
    }

    for (int i = 0; i < count / 2; ++i) {
        REQUIRE_MESSAGE(tree.erase(keys[static_cast<size_t>(i)]), "erase " << i);
        REQUIRE_MESSAGE(tree.is_consistent(), "after erase " << i);
    }
    CHECK(tree.size() == static_cast<size_t>(count / 2));
    for (int i = 0; i < count; ++i) {
        const bool still_there = i >= count / 2;
        CHECK(tree.contains(keys[static_cast<size_t>(i)]) == still_there);
    }
    CHECK_FALSE(tree.erase(-1));
    CHECK(tree.is_consistent());

    delivery::AVLTree<int, int> copy = tree;
    CHECK(copy.size() == tree.size());
    CHECK(copy.is_consistent());
    copy.clear();
    CHECK(copy.empty());
    CHECK(tree.size() == static_cast<size_t>(count / 2));
    CHECK(tree.is_consistent());

    delivery::AVLTree<int, int> moved = move(tree);
    CHECK(tree.empty());
    CHECK(tree.is_consistent());
    CHECK(moved.size() == static_cast<size_t>(count / 2));
    CHECK(moved.is_consistent());
}

// avl tree in-order follows the comparator.
TEST_CASE("AVL tree in-order follows the comparator") {
    delivery::AVLTree<int, int, greater<int>> tree;
    for (int key : {1, 2, 3, 4, 5}) {
        CHECK(tree.insert(key, key));
        CHECK(tree.is_consistent());
    }
    vector<int> keys;
    tree.in_order([&](const int& key, const int&) { keys.push_back(key); });
    CHECK(keys == vector<int>{5, 4, 3, 2, 1});
    CHECK(tree.height() <= 2);
}
