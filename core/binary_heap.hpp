#pragma once

#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace delivery {

// Binary heap on a vector. Index 0 is the root, so top() does not search.
// comp(a, b) means a ranks below b. std::less puts the greatest element on top.
template <typename T, typename Compare = std::less<T>>
class BinaryHeap {
public:
    BinaryHeap() = default;

    explicit BinaryHeap(Compare comp) : comp_(std::move(comp)) {}

    // O(log n).
    void push(T value) {
        data_.push_back(std::move(value));
        sift_up(data_.size() - 1);
    }

    // O(log n). Throws if the heap is empty.
    T pop() {
        if (data_.empty()) {
            throw std::out_of_range("BinaryHeap::pop called on an empty heap");
        }
        std::swap(data_.front(), data_.back());
        T value = std::move(data_.back());
        data_.pop_back();
        if (!data_.empty()) {
            sift_down(0);
        }
        return value;
    }

    // O(1). Throws if the heap is empty.
    const T& top() const {
        if (data_.empty()) {
            throw std::out_of_range("BinaryHeap::top called on an empty heap");
        }
        return data_.front();
    }

    // O(1).
    bool empty() const { return data_.empty(); }

    // O(1).
    std::size_t size() const { return data_.size(); }

    // O(n). Destroys every element.
    void clear() { data_.clear(); }

    // O(n). True when every parent ranks at least as high as its children.
    bool is_valid() const {
        for (std::size_t i = 1; i < data_.size(); ++i) {
            const std::size_t parent = (i - 1) / 2;
            if (comp_(data_[parent], data_[i])) {
                return false;
            }
        }
        return true;
    }

private:
    // O(log n).
    void sift_up(std::size_t index) {
        while (index > 0) {
            const std::size_t parent = (index - 1) / 2;
            if (!comp_(data_[parent], data_[index])) {
                break;
            }
            std::swap(data_[parent], data_[index]);
            index = parent;
        }
    }

    // O(log n). The child that ranks higher swaps with the parent.
    void sift_down(std::size_t index) {
        const std::size_t n = data_.size();
        while (true) {
            std::size_t chosen = index;
            const std::size_t left = index * 2 + 1;
            const std::size_t right = left + 1;
            if (left < n && comp_(data_[chosen], data_[left])) {
                chosen = left;
            }
            if (right < n && comp_(data_[chosen], data_[right])) {
                chosen = right;
            }
            if (chosen == index) {
                break;
            }
            std::swap(data_[index], data_[chosen]);
            index = chosen;
        }
    }

    std::vector<T> data_;
    Compare comp_{};
};

}  // namespace delivery
