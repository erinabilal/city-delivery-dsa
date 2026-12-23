#pragma once

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>


using namespace std;
namespace delivery {

// doubly linked list. each node owns the next one with unique_ptr.
// prev is just a raw pointer, because two owners would make a cycle and leak.
template <typename T>
class LinkedList {
    struct Node {
        explicit Node(T v) : value(move(v)) {}

        T value;
        unique_ptr<Node> next;
        Node* prev = nullptr;
    };

    template <typename Value>
    class Iterator {
        using NodeType = conditional_t<is_const<Value>::value, const Node, Node>;

        friend class LinkedList;

        explicit Iterator(NodeType* node) : node_(node) {}

        NodeType* node_ = nullptr;

    public:
        // empty iterator, same as end().
        Iterator() = default;

        // the value this iterator is sitting on.
        Value& operator*() const { return node_->value; }
        // pointer to that value.
        Value* operator->() const { return &node_->value; }

        // step to the next node.
        Iterator& operator++() {
            node_ = node_->next.get();
            return *this;
        }

        // range-for needs both of these. it doesn't invent != from ==.
        bool operator==(const Iterator& other) const { return node_ == other.node_; }
        bool operator!=(const Iterator& other) const { return node_ != other.node_; }
    };

public:
    using iterator = Iterator<T>;
    using const_iterator = Iterator<const T>;

    // empty list.
    LinkedList() = default;

    // copy by pushing every value onto a new list.
    LinkedList(const LinkedList& other) {
        for (const T& value : other) {
            push_back(value);
        }
    }

    // steal the nodes, then clear the other list's tail so it doesn't point at stolen nodes.
    LinkedList(LinkedList&& other) noexcept
        : head_(move(other.head_)), tail_(other.tail_), size_(other.size_) {
        other.tail_ = nullptr;
        other.size_ = 0;
    }

    // copy-and-swap assignment.
    LinkedList& operator=(const LinkedList& other) {
        if (this != &other) {
            LinkedList copy(other);
            *this = move(copy);
        }
        return *this;
    }

    // drop our nodes, then take the other list's nodes.
    LinkedList& operator=(LinkedList&& other) noexcept {
        if (this != &other) {
            clear();
            head_ = move(other.head_);
            tail_ = other.tail_;
            size_ = other.size_;
            other.tail_ = nullptr;
            other.size_ = 0;
        }
        return *this;
    }

    // clear() walks the chain and frees every node.
    ~LinkedList() { clear(); }

    // true when the list has no nodes.
    bool empty() const { return size_ == 0; }

    // how many nodes are in the list.
    size_t size() const { return size_; }

    // add a value at the front. just one link, no buffer growth.
    void push_front(T value) {
        auto node = make_unique<Node>(move(value));
        node->next = move(head_);
        if (node->next) {
            node->next->prev = node.get();
        } else {
            tail_ = node.get();
        }
        head_ = move(node);
        ++size_;
    }

    // add a value at the back. tail_ means we don't have to walk there.
    void push_back(T value) {
        auto node = make_unique<Node>(move(value));
        Node* raw = node.get();
        node->prev = tail_;
        if (tail_ == nullptr) {
            head_ = move(node);
        } else {
            tail_->next = move(node);
        }
        tail_ = raw;
        ++size_;
    }

    // remove and return the front value. blows up if the list is empty.
    T pop_front() {
        if (head_ == nullptr) {
            throw out_of_range("LinkedList::pop_front called on an empty list");
        }
        // move the node out first. writing head_ = move(head_->next)
        // would free the node before we could read its next pointer.
        unique_ptr<Node> old = move(head_);
        T value = move(old->value);
        head_ = move(old->next);
        if (head_) {
            head_->prev = nullptr;
        } else {
            tail_ = nullptr;
        }
        --size_;
        return value;
    }

    // remove and return the back value. blows up if the list is empty.
    T pop_back() {
        if (tail_ == nullptr) {
            throw out_of_range("LinkedList::pop_back called on an empty list");
        }
        if (tail_->prev == nullptr) {
            return pop_front();
        }
        Node* prev = tail_->prev;
        T value = move(tail_->value);
        prev->next.reset();
        tail_ = prev;
        --size_;
        return value;
    }

    // look at the front value without removing it.
    T& front() {
        if (head_ == nullptr) {
            throw out_of_range("LinkedList::front called on an empty list");
        }
        return head_->value;
    }

    // same peek, when the list is const.
    const T& front() const {
        if (head_ == nullptr) {
            throw out_of_range("LinkedList::front called on an empty list");
        }
        return head_->value;
    }

    // look at the back value without removing it.
    T& back() {
        if (tail_ == nullptr) {
            throw out_of_range("LinkedList::back called on an empty list");
        }
        return tail_->value;
    }

    // same peek, when the list is const.
    const T& back() const {
        if (tail_ == nullptr) {
            throw out_of_range("LinkedList::back called on an empty list");
        }
        return tail_->value;
    }

    // unlink the node the iterator points at. prev finds the owner.
    // returns the next position. blows up if you pass end().
    iterator erase(iterator pos) {
        Node* target = pos.node_;
        if (target == nullptr) {
            throw out_of_range("LinkedList::erase called with end()");
        }
        Node* next = target->next.get();
        if (target->prev == nullptr) {
            unique_ptr<Node> old = move(head_);
            head_ = move(old->next);
            if (head_) {
                head_->prev = nullptr;
            } else {
                tail_ = nullptr;
            }
        } else {
            Node* prev = target->prev;
            unique_ptr<Node> old = move(prev->next);
            prev->next = move(old->next);
            if (prev->next) {
                prev->next->prev = prev;
            } else {
                tail_ = prev;
            }
        }
        --size_;
        return iterator(next);
    }

    // free every node in a loop, so a long list doesn't blow the stack on destroy.
    void clear() {
        while (head_) {
            unique_ptr<Node> old = move(head_);
            head_ = move(old->next);
        }
        tail_ = nullptr;
        size_ = 0;
    }

    // first node, for range-for.
    iterator begin() { return iterator(head_.get()); }
    // one past the last node.
    iterator end() { return iterator(nullptr); }
    // first node, when the list is const.
    const_iterator begin() const { return const_iterator(head_.get()); }
    // one past the last node, when the list is const.
    const_iterator end() const { return const_iterator(nullptr); }

private:
    unique_ptr<Node> head_;
    Node* tail_ = nullptr;
    size_t size_ = 0;
};

}  // namespace delivery
