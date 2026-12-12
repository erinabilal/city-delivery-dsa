#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace delivery {

// LIFO stack on a vector. The back of the vector is the top, so push and pop
// do not shift the elements underneath.
template <typename T>
class Stack {
public:
    // O(1) amortized. The vector doubles when it is full, so most pushes
    // do not allocate.
    void push(T value) { data_.push_back(std::move(value)); }

    // O(1). Throws if the stack is empty.
    T pop() {
        if (data_.empty()) {
            throw std::out_of_range("Stack::pop called on an empty stack");
        }
        T value = std::move(data_.back());
        data_.pop_back();
        return value;
    }

    // O(1). Throws if the stack is empty.
    T& top() {
        if (data_.empty()) {
            throw std::out_of_range("Stack::top called on an empty stack");
        }
        return data_.back();
    }

    const T& top() const {
        if (data_.empty()) {
            throw std::out_of_range("Stack::top called on an empty stack");
        }
        return data_.back();
    }

    // O(1).
    bool empty() const { return data_.empty(); }

    // O(1).
    std::size_t size() const { return data_.size(); }

    // O(n). Destroys every element.
    void clear() { data_.clear(); }

private:
    std::vector<T> data_;
};

}  // namespace delivery
