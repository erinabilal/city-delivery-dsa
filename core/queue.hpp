#pragma once

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace delivery {

// FIFO queue in a circular buffer. Empty slots are std::optional so T does
// not need a default constructor. size_ tells empty from full: after a wrap,
// head_ and tail_ can land on the same index.
template <typename T>
class Queue {
public:
    Queue() = default;

    Queue(const Queue&) = default;

    // Indexes are plain numbers, so a default move would copy size_ into the
    // source and leave it claiming elements its buffer no longer holds.
    Queue(Queue&& other) noexcept
        : buffer_(std::move(other.buffer_)),
          head_(other.head_),
          tail_(other.tail_),
          size_(other.size_) {
        other.head_ = 0;
        other.tail_ = 0;
        other.size_ = 0;
    }

    Queue& operator=(const Queue&) = default;

    Queue& operator=(Queue&& other) noexcept {
        if (this != &other) {
            buffer_ = std::move(other.buffer_);
            head_ = other.head_;
            tail_ = other.tail_;
            size_ = other.size_;
            other.head_ = 0;
            other.tail_ = 0;
            other.size_ = 0;
        }
        return *this;
    }

    ~Queue() = default;

    // O(1) amortized. Grows only when every slot is live.
    void push(T value) {
        if (size_ == buffer_.size()) {
            grow();
        }
        buffer_[tail_] = std::move(value);
        tail_ = (tail_ + 1) % buffer_.size();
        ++size_;
    }

    // O(1). Throws if the queue is empty.
    T pop() {
        if (size_ == 0) {
            throw std::out_of_range("Queue::pop called on an empty queue");
        }
        T value = std::move(*buffer_[head_]);
        buffer_[head_].reset();
        head_ = (head_ + 1) % buffer_.size();
        --size_;
        if (size_ == 0) {
            // size_ is what emptiness means. Resetting the indexes keeps a
            // drained queue identical to a fresh one.
            head_ = 0;
            tail_ = 0;
        }
        return value;
    }

    // O(1). Throws if the queue is empty.
    T& front() {
        if (size_ == 0) {
            throw std::out_of_range("Queue::front called on an empty queue");
        }
        return *buffer_[head_];
    }

    const T& front() const {
        if (size_ == 0) {
            throw std::out_of_range("Queue::front called on an empty queue");
        }
        return *buffer_[head_];
    }

    // O(1). Throws if the queue is empty.
    T& back() {
        if (size_ == 0) {
            throw std::out_of_range("Queue::back called on an empty queue");
        }
        const std::size_t index = (tail_ + buffer_.size() - 1) % buffer_.size();
        return *buffer_[index];
    }

    const T& back() const {
        if (size_ == 0) {
            throw std::out_of_range("Queue::back called on an empty queue");
        }
        const std::size_t index = (tail_ + buffer_.size() - 1) % buffer_.size();
        return *buffer_[index];
    }

    // O(1).
    bool empty() const { return size_ == 0; }

    // O(1).
    std::size_t size() const { return size_; }

    // O(1). Slot count, including empty holes used by the wrap.
    std::size_t capacity() const { return buffer_.size(); }

    // O(n). Drops every live element and the buffer.
    void clear() {
        buffer_.clear();
        head_ = 0;
        tail_ = 0;
        size_ = 0;
    }

private:
    // O(n), and only when size_ == capacity, so a series of pushes is
    // amortized O(1). Live elements are packed at the front of the new buffer.
    void grow() {
        const std::size_t new_capacity = buffer_.empty() ? 1 : buffer_.size() * 2;
        std::vector<std::optional<T>> fresh(new_capacity);
        for (std::size_t i = 0; i < size_; ++i) {
            const std::size_t index = (head_ + i) % buffer_.size();
            fresh[i] = std::move(buffer_[index]);
        }
        buffer_ = std::move(fresh);
        head_ = 0;
        tail_ = size_;
    }

    std::vector<std::optional<T>> buffer_;
    std::size_t head_ = 0;
    std::size_t tail_ = 0;
    std::size_t size_ = 0;
};

}  // namespace delivery
