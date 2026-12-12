#pragma once

// One live object, one increment. Move and copy construct a second object,
// so the count follows every instance, including ones sitting in a node.
struct Counting {
    static inline int alive = 0;

    int id = 0;

    Counting() { ++alive; }

    explicit Counting(int i) : id(i) { ++alive; }

    Counting(const Counting& other) : id(other.id) { ++alive; }

    Counting(Counting&& other) noexcept : id(other.id) { ++alive; }

    Counting& operator=(const Counting& other) {
        id = other.id;
        return *this;
    }

    Counting& operator=(Counting&& other) noexcept {
        id = other.id;
        return *this;
    }

    ~Counting() { --alive; }
};
