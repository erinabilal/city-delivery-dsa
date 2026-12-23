#pragma once

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>


using namespace std;
namespace delivery {

// ordered map stored as an avl tree. a missing child has height -1 and a leaf
// has height 0, so balance is height(left) minus height(right).
// duplicate keys get rejected, since one tracking id should mean one order.
// the tree stays short, so the recursive walks and the destructor are safe.
template <typename Key, typename T, typename Compare = less<Key>>
class AVLTree {
    struct Node {
        Node(Key k, T v) : key(move(k)), value(move(v)) {}

        Key key;
        T value;
        int height = 0;
        unique_ptr<Node> left;
        unique_ptr<Node> right;
    };

    struct WalkResult {
        unique_ptr<Node> node;
        bool changed = false;
    };

public:
    // empty tree.
    AVLTree() = default;

    // empty tree with a custom key compare.
    explicit AVLTree(Compare comp) : comp_(move(comp)) {}

    // deep copy. every node is cloned.
    AVLTree(const AVLTree& other) : root_(clone(other.root_.get())), size_(other.size_), comp_(other.comp_) {}

    // steal the other tree, and zero its size so it doesn't still claim those nodes.
    AVLTree(AVLTree&& other) noexcept(is_nothrow_move_constructible<Compare>::value)
        : root_(move(other.root_)), size_(other.size_), comp_(move(other.comp_)) {
        other.size_ = 0;
    }

    // copy-and-swap assignment, so a failed copy doesn't wreck this tree.
    AVLTree& operator=(const AVLTree& other) {
        if (this != &other) {
            AVLTree copy(other);
            *this = move(copy);
        }
        return *this;
    }

    // take the other tree's nodes and leave that tree empty.
    AVLTree& operator=(AVLTree&& other) noexcept(is_nothrow_move_assignable<Compare>::value) {
        if (this != &other) {
            root_ = move(other.root_);
            size_ = other.size_;
            comp_ = move(other.comp_);
            other.size_ = 0;
        }
        return *this;
    }

    // unique_ptr deletes the nodes for us.
    ~AVLTree() = default;

    // insert a key. returns false and leaves the tree alone if that key is already there.
    // the value still gets moved in, even on a duplicate.
    bool insert(Key key, T value) {
        WalkResult result = insert_rec(move(root_), move(key), move(value));
        root_ = move(result.node);
        if (result.changed) {
            ++size_;
        }
        return result.changed;
    }

    // remove a key. returns false if it wasn't in the tree.
    bool erase(const Key& key) {
        WalkResult result = erase_rec(move(root_), key);
        root_ = move(result.node);
        if (result.changed) {
            --size_;
        }
        return result.changed;
    }

    // look up a key. the pointer stays valid after later inserts, but erase,
    // clear, move, and assignment can kill it.
    T* find(const Key& key) {
        Node* node = find_node(root_.get(), key, comp_);
        return node == nullptr ? nullptr : &node->value;
    }

    // same lookup, for a tree you aren't allowed to change.
    const T* find(const Key& key) const {
        const Node* node = find_node(root_.get(), key, comp_);
        return node == nullptr ? nullptr : &node->value;
    }

    // true if the key is in the tree.
    bool contains(const Key& key) const { return find(key) != nullptr; }

    // height of the root. an empty tree is -1.
    int height() const { return height_of(root_.get()); }

    // true when the tree has no nodes.
    bool empty() const { return size_ == 0; }

    // how many keys are stored.
    size_t size() const { return size_; }

    // visit keys from smallest to largest.
    template <typename Fn>
    void in_order(Fn&& fn) const {
        in_order_rec(root_.get(), fn);
    }

    // visit the root, then the left subtree, then the right. tests use this to see rotations.
    template <typename Fn>
    void pre_order(Fn&& fn) const {
        pre_order_rec(root_.get(), fn);
    }

    // drop every node.
    void clear() {
        root_.reset();
        size_ = 0;
    }

    // test helper. checks search order, stored heights, balance,
    // and that the node count matches size().
    bool is_consistent() const {
        size_t count = 0;
        bool ok = true;
        check_rec(root_.get(), nullptr, nullptr, count, ok);
        return ok && count == size_;
    }

private:
    // height stored on a node. a missing child counts as -1.
    static int height_of(const Node* node) { return node == nullptr ? -1 : node->height; }

    // recompute height from the two children.
    static void update_height(Node* node) {
        node->height = 1 + max(height_of(node->left.get()), height_of(node->right.get()));
    }

    // positive means the left side is taller.
    static int balance_factor(const Node* node) {
        return height_of(node->left.get()) - height_of(node->right.get());
    }

    // right rotation. the left child becomes the new root of this subtree.
    static unique_ptr<Node> rotate_right(unique_ptr<Node> node) {
        unique_ptr<Node> left = move(node->left);
        node->left = move(left->right);
        update_height(node.get());
        left->right = move(node);
        update_height(left.get());
        return left;
    }

    // left rotation. the right child becomes the new root of this subtree.
    static unique_ptr<Node> rotate_left(unique_ptr<Node> node) {
        unique_ptr<Node> right = move(node->right);
        node->right = move(right->left);
        update_height(node.get());
        right->left = move(node);
        update_height(right.get());
        return right;
    }

    // fix a node whose balance went past 1. ll and rr need one rotation. lr and rl rotate the child first.
    static unique_ptr<Node> rebalance(unique_ptr<Node> node) {
        update_height(node.get());
        const int balance = balance_factor(node.get());
        if (balance > 1) {
            // left side is taller. if that child leans right, rotate the child first.
            if (balance_factor(node->left.get()) < 0) {
                node->left = rotate_left(move(node->left));
            }
            return rotate_right(move(node));
        }
        if (balance < -1) {
            // right side is taller. if that child leans left, rotate the child first.
            if (balance_factor(node->right.get()) > 0) {
                node->right = rotate_right(move(node->right));
            }
            return rotate_left(move(node));
        }
        return node;
    }

    // walk down, insert, then rebalance on the way back up. duplicate keys are skipped.
    WalkResult insert_rec(unique_ptr<Node> node, Key key, T value) {
        if (node == nullptr) {
            return WalkResult{make_unique<Node>(move(key), move(value)), true};
        }
        if (comp_(key, node->key)) {
            WalkResult left = insert_rec(move(node->left), move(key), move(value));
            node->left = move(left.node);
            if (!left.changed) {
                return WalkResult{move(node), false};
            }
        } else if (comp_(node->key, key)) {
            WalkResult right = insert_rec(move(node->right), move(key), move(value));
            node->right = move(right.node);
            if (!right.changed) {
                return WalkResult{move(node), false};
            }
        } else {
            return WalkResult{move(node), false};
        }
        return WalkResult{rebalance(move(node)), true};
    }

    // walk down, delete the matching node, then rebalance on the way back up.
    WalkResult erase_rec(unique_ptr<Node> node, const Key& key) {
        if (node == nullptr) {
            return WalkResult{nullptr, false};
        }
        if (comp_(key, node->key)) {
            WalkResult left = erase_rec(move(node->left), key);
            node->left = move(left.node);
            if (!left.changed) {
                return WalkResult{move(node), false};
            }
        } else if (comp_(node->key, key)) {
            WalkResult right = erase_rec(move(node->right), key);
            node->right = move(right.node);
            if (!right.changed) {
                return WalkResult{move(node), false};
            }
        } else if (node->left == nullptr) {
            return WalkResult{move(node->right), true};
        } else if (node->right == nullptr) {
            return WalkResult{move(node->left), true};
        } else {
            // two children: copy the next key into this node, then
            // delete that next node. this node stays
            // in place, so we don't rewire anything else.
            Node* successor = node->right.get();
            while (successor->left != nullptr) {
                successor = successor->left.get();
            }
            node->key = successor->key;
            node->value = move(successor->value);
            WalkResult right = erase_rec(move(node->right), node->key);
            node->right = move(right.node);
        }
        return WalkResult{rebalance(move(node)), true};
    }

    // binary search for a key. works on both a normal tree and a const tree.
    // unique_ptr::get() still converts when the tree itself is const.
    template <typename NodePtr>
    static NodePtr find_node(NodePtr node, const Key& key, const Compare& comp) {
        while (node != nullptr) {
            if (comp(key, node->key)) {
                node = node->left.get();
            } else if (comp(node->key, key)) {
                node = node->right.get();
            } else {
                return node;
            }
        }
        return nullptr;
    }

    // left, this node, right.
    template <typename Fn>
    void in_order_rec(const Node* node, Fn& fn) const {
        if (node == nullptr) {
            return;
        }
        in_order_rec(node->left.get(), fn);
        fn(node->key, node->value);
        in_order_rec(node->right.get(), fn);
    }

    // this node, left, right.
    template <typename Fn>
    void pre_order_rec(const Node* node, Fn& fn) const {
        if (node == nullptr) {
            return;
        }
        fn(node->key, node->value);
        pre_order_rec(node->left.get(), fn);
        pre_order_rec(node->right.get(), fn);
    }

    // check one subtree and return the height we recomputed.
    int check_rec(const Node* node, const Key* lower, const Key* upper, size_t& count, bool& ok) const {
        if (node == nullptr) {
            return -1;
        }
        ++count;
        if (lower != nullptr && !comp_(*lower, node->key)) {
            ok = false;
        }
        if (upper != nullptr && !comp_(node->key, *upper)) {
            ok = false;
        }
        const int left_height = check_rec(node->left.get(), lower, &node->key, count, ok);
        const int right_height = check_rec(node->right.get(), &node->key, upper, count, ok);
        const int height = 1 + max(left_height, right_height);
        if (node->height != height) {
            ok = false;
        }
        const int balance = left_height - right_height;
        if (balance > 1 || balance < -1) {
            ok = false;
        }
        return height;
    }

    // copy a subtree, used by the copy constructor.
    static unique_ptr<Node> clone(const Node* node) {
        if (node == nullptr) {
            return nullptr;
        }
        auto copy = make_unique<Node>(node->key, node->value);
        copy->height = node->height;
        copy->left = clone(node->left.get());
        copy->right = clone(node->right.get());
        return copy;
    }

    unique_ptr<Node> root_;
    size_t size_ = 0;
    Compare comp_{};
};

}  // namespace delivery
