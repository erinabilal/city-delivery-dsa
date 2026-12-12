#pragma once

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace delivery {

// Doubly linked list. Each node owns the next one with unique_ptr.
// prev is not owning: a second owner would cycle and leak.
template <typename T>
class LinkedList {
    struct Node {
        explicit Node(T v) : value(std::move(v)) {}

        T value;
        std::unique_ptr<Node> next;
        Node* prev = nullptr;
    };

    template <typename Value>
    class Iterator {
        using NodeType = std::conditional_t<std::is_const<Value>::value, const Node, Node>;

        friend class LinkedList;

        explicit Iterator(NodeType* node) : node_(node) {}

        NodeType* node_ = nullptr;

    public:
        Iterator() = default;

        Value& operator*() const { return node_->value; }
        Value* operator->() const { return &node_->value; }

        Iterator& operator++() {
            node_ = node_->next.get();
            return *this;
        }

        // C++17 range-for needs both. It does not synthesize != from ==.
        bool operator==(const Iterator& other) const { return node_ == other.node_; }
        bool operator!=(const Iterator& other) const { return node_ != other.node_; }
    };

public:
    using iterator = Iterator<T>;
    using const_iterator = Iterator<const T>;

    LinkedList() = default;

    LinkedList(const LinkedList& other) {
        for (const T& value : other) {
            push_back(value);
        }
    }

    // tail_ is a raw pointer, so the default move would leave the source dangling.
    LinkedList(LinkedList&& other) noexcept
        : head_(std::move(other.head_)), tail_(other.tail_), size_(other.size_) {
        other.tail_ = nullptr;
        other.size_ = 0;
    }

    LinkedList& operator=(const LinkedList& other) {
        if (this != &other) {
            LinkedList copy(other);
            *this = std::move(copy);
        }
        return *this;
    }

    LinkedList& operator=(LinkedList&& other) noexcept {
        if (this != &other) {
            clear();
            head_ = std::move(other.head_);
            tail_ = other.tail_;
            size_ = other.size_;
            other.tail_ = nullptr;
            other.size_ = 0;
        }
        return *this;
    }

    ~LinkedList() { clear(); }

    // O(1).
    bool empty() const { return size_ == 0; }

    // O(1).
    std::size_t size() const { return size_; }

    // O(1) amortized only in the sense of a single link. No buffer growth.
    void push_front(T value) {
        auto node = std::make_unique<Node>(std::move(value));
        node->next = std::move(head_);
        if (node->next) {
            node->next->prev = node.get();
        } else {
            tail_ = node.get();
        }
        head_ = std::move(node);
        ++size_;
    }

    // O(1). tail_ makes the end reachable without a walk.
    void push_back(T value) {
        auto node = std::make_unique<Node>(std::move(value));
        Node* raw = node.get();
        node->prev = tail_;
        if (tail_ == nullptr) {
            head_ = std::move(node);
        } else {
            tail_->next = std::move(node);
        }
        tail_ = raw;
        ++size_;
    }

    // O(1). Throws if the list is empty.
    T pop_front() {
        if (head_ == nullptr) {
            throw std::out_of_range("LinkedList::pop_front called on an empty list");
        }
        // Move the node out first. Assigning head_ = std::move(head_->next)
        // would free the node before reading its next pointer.
        std::unique_ptr<Node> old = std::move(head_);
        T value = std::move(old->value);
        head_ = std::move(old->next);
        if (head_) {
            head_->prev = nullptr;
        } else {
            tail_ = nullptr;
        }
        --size_;
        return value;
    }

    // O(1). Throws if the list is empty.
    T pop_back() {
        if (tail_ == nullptr) {
            throw std::out_of_range("LinkedList::pop_back called on an empty list");
        }
        if (tail_->prev == nullptr) {
            return pop_front();
        }
        Node* prev = tail_->prev;
        T value = std::move(tail_->value);
        prev->next.reset();
        tail_ = prev;
        --size_;
        return value;
    }

    // O(1). Throws if the list is empty.
    T& front() {
        if (head_ == nullptr) {
            throw std::out_of_range("LinkedList::front called on an empty list");
        }
        return head_->value;
    }

    const T& front() const {
        if (head_ == nullptr) {
            throw std::out_of_range("LinkedList::front called on an empty list");
        }
        return head_->value;
    }

    // O(1). Throws if the list is empty.
    T& back() {
        if (tail_ == nullptr) {
            throw std::out_of_range("LinkedList::back called on an empty list");
        }
        return tail_->value;
    }

    const T& back() const {
        if (tail_ == nullptr) {
            throw std::out_of_range("LinkedList::back called on an empty list");
        }
        return tail_->value;
    }

    // O(1). The iterator already points at the node, and prev finds its owner.
    // Returns the following position. Throws if pos is end().
    iterator erase(iterator pos) {
        Node* target = pos.node_;
        if (target == nullptr) {
            throw std::out_of_range("LinkedList::erase called with end()");
        }
        Node* next = target->next.get();
        if (target->prev == nullptr) {
            std::unique_ptr<Node> old = std::move(head_);
            head_ = std::move(old->next);
            if (head_) {
                head_->prev = nullptr;
            } else {
                tail_ = nullptr;
            }
        } else {
            Node* prev = target->prev;
            std::unique_ptr<Node> old = std::move(prev->next);
            prev->next = std::move(old->next);
            if (prev->next) {
                prev->next->prev = prev;
            } else {
                tail_ = prev;
            }
        }
        --size_;
        return iterator(next);
    }

    // O(n). Walks the chain in a loop so a long list does not recurse on destroy.
    void clear() {
        while (head_) {
            std::unique_ptr<Node> old = std::move(head_);
            head_ = std::move(old->next);
        }
        tail_ = nullptr;
        size_ = 0;
    }

    iterator begin() { return iterator(head_.get()); }
    iterator end() { return iterator(nullptr); }
    const_iterator begin() const { return const_iterator(head_.get()); }
    const_iterator end() const { return const_iterator(nullptr); }

private:
    std::unique_ptr<Node> head_;
    Node* tail_ = nullptr;
    std::size_t size_ = 0;
};

}  // namespace delivery
