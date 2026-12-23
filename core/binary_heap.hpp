#pragma once

#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>


using namespace std;
namespace delivery {

// binary heap packed into a vector. index 0 is the root, so top() doesn't search.
// comp(a, b) means a ranks below b. less puts the biggest item on top.
template <typename T, typename Compare = less<T>>
class BinaryHeap {
public:
    // empty heap, using the default compare.
    BinaryHeap() = default;

    // empty heap with a custom compare, like smaller distance comes first.
    explicit BinaryHeap(Compare comp) : comp_(move(comp)) {}

    // add an item and bubble it up until the heap rule holds again.
    void push(T value) {
        data_.push_back(move(value));
        sift_up(data_.size() - 1);
    }

    // remove and return the top item, then fix the heap.
    T pop() {
        if (data_.empty()) {
            throw out_of_range("BinaryHeap::pop called on an empty heap");
        }
        swap(data_.front(), data_.back());
        T value = move(data_.back());
        data_.pop_back();
        if (!data_.empty()) {
            sift_down(0);
        }
        return value;
    }

    // peek at the top item. blows up if the heap is empty.
    const T& top() const {
        if (data_.empty()) {
            throw out_of_range("BinaryHeap::top called on an empty heap");
        }
        return data_.front();
    }

    // true when the heap has nothing in it.
    bool empty() const { return data_.empty(); }

    // how many items are in the heap.
    size_t size() const { return data_.size(); }

    // drop every item.
    void clear() { data_.clear(); }

    // walk the array and check that no child ranks above its parent. used by tests.
    bool is_valid() const {
        for (size_t i = 1; i < data_.size(); ++i) {
            const size_t parent = (i - 1) / 2;
            if (comp_(data_[parent], data_[i])) {
                return false;
            }
        }
        return true;
    }

private:
    // keep swapping with the parent while this item ranks higher.
    void sift_up(size_t index) {
        while (index > 0) {
            const size_t parent = (index - 1) / 2;
            if (!comp_(data_[parent], data_[index])) {
                break;
            }
            swap(data_[parent], data_[index]);
            index = parent;
        }
    }

    // swap with the higher-ranking child until this item is in the right spot.
    void sift_down(size_t index) {
        const size_t n = data_.size();
        while (true) {
            size_t chosen = index;
            const size_t left = index * 2 + 1;
            const size_t right = left + 1;
            if (left < n && comp_(data_[chosen], data_[left])) {
                chosen = left;
            }
            if (right < n && comp_(data_[chosen], data_[right])) {
                chosen = right;
            }
            if (chosen == index) {
                break;
            }
            swap(data_[index], data_[chosen]);
            index = chosen;
        }
    }

    vector<T> data_;
    Compare comp_{};
};

}  // namespace delivery
