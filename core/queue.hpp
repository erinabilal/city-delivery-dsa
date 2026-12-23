#pragma once

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>


using namespace std;
namespace delivery {

// first in, first out, stored in a ring buffer. empty slots use optional so t
// doesn't need a default constructor. size_ is what tells empty from full,
// because after a wrap head_ and tail_ can land on the same index.
template <typename T>
class Queue {
public:
    // start with an empty queue.
    Queue() = default;

    // copy every live item into a new queue.
    Queue(const Queue&) = default;

    // move the buffer over and wipe the old queue. a default move would copy
    // size_ and leave the source pretending it still owns those items.
    Queue(Queue&& other) noexcept
        : buffer_(move(other.buffer_)),
          head_(other.head_),
          tail_(other.tail_),
          size_(other.size_) {
        other.head_ = 0;
        other.tail_ = 0;
        other.size_ = 0;
    }

    // replace this queue with a copy of another one.
    Queue& operator=(const Queue&) = default;

    // steal another queue's buffer, then leave that queue empty.
    Queue& operator=(Queue&& other) noexcept {
        if (this != &other) {
            buffer_ = move(other.buffer_);
            head_ = other.head_;
            tail_ = other.tail_;
            size_ = other.size_;
            other.head_ = 0;
            other.tail_ = 0;
            other.size_ = 0;
        }
        return *this;
    }

    // slots clean themselves up. nothing fancy here.
    ~Queue() = default;

    // add an item at the back. grows only when every slot is actually full.
    void push(T value) {
        if (size_ == buffer_.size()) {
            grow();
        }
        buffer_[tail_] = move(value);
        tail_ = (tail_ + 1) % buffer_.size();
        ++size_;
    }

    // take the front item off. blows up if the queue is empty.
    T pop() {
        if (size_ == 0) {
            throw out_of_range("Queue::pop called on an empty queue");
        }
        T value = move(*buffer_[head_]);
        buffer_[head_].reset();
        head_ = (head_ + 1) % buffer_.size();
        --size_;
        if (size_ == 0) {
            // size_ is the real empty check. resetting the indexes makes a
            // drained queue look like a brand new one.
            head_ = 0;
            tail_ = 0;
        }
        return value;
    }

    // look at the front item. blows up if the queue is empty.
    T& front() {
        if (size_ == 0) {
            throw out_of_range("Queue::front called on an empty queue");
        }
        return *buffer_[head_];
    }

    // same front peek, for a queue you aren't allowed to change.
    const T& front() const {
        if (size_ == 0) {
            throw out_of_range("Queue::front called on an empty queue");
        }
        return *buffer_[head_];
    }

    // look at the newest item, the one at the back.
    T& back() {
        if (size_ == 0) {
            throw out_of_range("Queue::back called on an empty queue");
        }
        const size_t index = (tail_ + buffer_.size() - 1) % buffer_.size();
        return *buffer_[index];
    }

    // same back peek, for a queue you aren't allowed to change.
    const T& back() const {
        if (size_ == 0) {
            throw out_of_range("Queue::back called on an empty queue");
        }
        const size_t index = (tail_ + buffer_.size() - 1) % buffer_.size();
        return *buffer_[index];
    }

    // true when nothing is waiting in the queue.
    bool empty() const { return size_ == 0; }

    // how many live items are in the queue.
    size_t size() const { return size_; }

    // how many slots the buffer has, including the empty holes from wrapping.
    size_t capacity() const { return buffer_.size(); }

    // drop every item and the buffer itself.
    void clear() {
        buffer_.clear();
        head_ = 0;
        tail_ = 0;
        size_ = 0;
    }

private:
    // double the buffer and pack the live items at the front. only happens
    // when the ring is full, so a bunch of pushes still average out to o(1).
    void grow() {
        const size_t new_capacity = buffer_.empty() ? 1 : buffer_.size() * 2;
        vector<optional<T>> fresh(new_capacity);
        for (size_t i = 0; i < size_; ++i) {
            const size_t index = (head_ + i) % buffer_.size();
            fresh[i] = move(buffer_[index]);
        }
        buffer_ = move(fresh);
        head_ = 0;
        tail_ = size_;
    }

    vector<optional<T>> buffer_;
    size_t head_ = 0;
    size_t tail_ = 0;
    size_t size_ = 0;
};

}  // namespace delivery
