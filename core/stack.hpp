#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>


using namespace std;
namespace delivery {

// last in, first out. the back of the vector is the top, so push and pop
// don't shuffle everything sitting underneath.
template <typename T>
class Stack {
public:
    // stick a new item on top. usually o(1), and the vector only grows when it's full.
    void push(T value) { data_.push_back(move(value)); }

    // take the top item off and hand it back. blows up if the stack is empty.
    T pop() {
        if (data_.empty()) {
            throw out_of_range("Stack::pop called on an empty stack");
        }
        T value = move(data_.back());
        data_.pop_back();
        return value;
    }

    // peek at the top item without removing it. blows up if the stack is empty.
    T& top() {
        if (data_.empty()) {
            throw out_of_range("Stack::top called on an empty stack");
        }
        return data_.back();
    }

    // same peek, for a stack you aren't allowed to change.
    const T& top() const {
        if (data_.empty()) {
            throw out_of_range("Stack::top called on an empty stack");
        }
        return data_.back();
    }

    // true when there's nothing on the stack.
    bool empty() const { return data_.empty(); }

    // how many items are sitting on the stack right now.
    size_t size() const { return data_.size(); }

    // throw every item away. o(n), since each one has to be destroyed.
    void clear() { data_.clear(); }

private:
    vector<T> data_;
};

}  // namespace delivery
