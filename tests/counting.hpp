#pragma once

using namespace std;

// one live object, one increment. move and copy construct a second object,
// so the count follows every instance, including ones sitting in a node.
struct Counting {
    static inline int alive = 0;

    int id = 0;

    // default object. bumps the live count.
    Counting() { ++alive; }

    // object with an id. also bumps the live count.
    explicit Counting(int i) : id(i) { ++alive; }

    // copy. counts as another live object.
    Counting(const Counting& other) : id(other.id) { ++alive; }

    // move. still counts as a live object.
    Counting(Counting&& other) noexcept : id(other.id) { ++alive; }

    // copy the id. the live count stays the same.
    Counting& operator=(const Counting& other) {
        id = other.id;
        return *this;
    }

    // move the id. the live count stays the same.
    Counting& operator=(Counting&& other) noexcept {
        id = other.id;
        return *this;
    }

    // this object is going away, so drop the live count.
    ~Counting() { --alive; }
};
