#pragma once

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

namespace delivery {

// Ordered map kept as an AVL tree. A missing child has height -1 and a leaf
// has height 0, so the balance factor is height(left) - height(right).
// Duplicate keys are rejected: a tracking id must point at one order.
// Depth stays logarithmic, so the recursive walks and the node destructor are safe.
template <typename Key, typename T, typename Compare = std::less<Key>>
class AVLTree {
    struct Node {
        Node(Key k, T v) : key(std::move(k)), value(std::move(v)) {}

        Key key;
        T value;
        int height = 0;
        std::unique_ptr<Node> left;
        std::unique_ptr<Node> right;
    };

    struct WalkResult {
        std::unique_ptr<Node> node;
        bool changed = false;
    };

public:
    AVLTree() = default;

    explicit AVLTree(Compare comp) : comp_(std::move(comp)) {}

    AVLTree(const AVLTree& other) : root_(clone(other.root_.get())), size_(other.size_), comp_(other.comp_) {}

    // size_ would otherwise stay behind on the moved-from tree while its root is null.
    AVLTree(AVLTree&& other) noexcept(std::is_nothrow_move_constructible<Compare>::value)
        : root_(std::move(other.root_)), size_(other.size_), comp_(std::move(other.comp_)) {
        other.size_ = 0;
    }

    AVLTree& operator=(const AVLTree& other) {
        if (this != &other) {
            AVLTree copy(other);
            *this = std::move(copy);
        }
        return *this;
    }

    AVLTree& operator=(AVLTree&& other) noexcept(std::is_nothrow_move_assignable<Compare>::value) {
        if (this != &other) {
            root_ = std::move(other.root_);
            size_ = other.size_;
            comp_ = std::move(other.comp_);
            other.size_ = 0;
        }
        return *this;
    }

    ~AVLTree() = default;

    // O(log n). Returns false and leaves the tree unchanged when key is already present.
    // The value argument is still consumed.
    bool insert(Key key, T value) {
        WalkResult result = insert_rec(std::move(root_), std::move(key), std::move(value));
        root_ = std::move(result.node);
        if (result.changed) {
            ++size_;
        }
        return result.changed;
    }

    // O(log n). Returns false when key is absent.
    bool erase(const Key& key) {
        WalkResult result = erase_rec(std::move(root_), key);
        root_ = std::move(result.node);
        if (result.changed) {
            --size_;
        }
        return result.changed;
    }

    // O(log n). The pointer stays valid across later inserts. erase, clear,
    // move, and assignment invalidate it.
    T* find(const Key& key) {
        Node* node = find_node(root_.get(), key, comp_);
        return node == nullptr ? nullptr : &node->value;
    }

    const T* find(const Key& key) const {
        const Node* node = find_node(root_.get(), key, comp_);
        return node == nullptr ? nullptr : &node->value;
    }

    // O(log n).
    bool contains(const Key& key) const { return find(key) != nullptr; }

    // O(1). Stored on the root. An empty tree is -1.
    int height() const { return height_of(root_.get()); }

    // O(1).
    bool empty() const { return size_ == 0; }

    // O(1).
    std::size_t size() const { return size_; }

    // O(n). Visits keys from smallest to largest under Compare.
    template <typename Fn>
    void in_order(Fn&& fn) const {
        in_order_rec(root_.get(), fn);
    }

    // O(n). Root, then left subtree, then right subtree. Tests use this to see rotations.
    template <typename Fn>
    void pre_order(Fn&& fn) const {
        pre_order_rec(root_.get(), fn);
    }

    // O(n). Drops the whole tree.
    void clear() {
        root_.reset();
        size_ = 0;
    }

    // O(n). Checks the search order, the stored heights, the balance factors,
    // and that the node count matches size().
    bool is_consistent() const {
        std::size_t count = 0;
        bool ok = true;
        check_rec(root_.get(), nullptr, nullptr, count, ok);
        return ok && count == size_;
    }

private:
    static int height_of(const Node* node) { return node == nullptr ? -1 : node->height; }

    static void update_height(Node* node) {
        node->height = 1 + std::max(height_of(node->left.get()), height_of(node->right.get()));
    }

    static int balance_factor(const Node* node) {
        return height_of(node->left.get()) - height_of(node->right.get());
    }

    // O(1). Left child becomes the subtree root.
    static std::unique_ptr<Node> rotate_right(std::unique_ptr<Node> node) {
        std::unique_ptr<Node> left = std::move(node->left);
        node->left = std::move(left->right);
        update_height(node.get());
        left->right = std::move(node);
        update_height(left.get());
        return left;
    }

    // O(1). Right child becomes the subtree root.
    static std::unique_ptr<Node> rotate_left(std::unique_ptr<Node> node) {
        std::unique_ptr<Node> right = std::move(node->right);
        node->right = std::move(right->left);
        update_height(node.get());
        right->left = std::move(node);
        update_height(right.get());
        return right;
    }

    // O(1). LL and RR are one rotation. LR and RL rotate the child first.
    static std::unique_ptr<Node> rebalance(std::unique_ptr<Node> node) {
        update_height(node.get());
        const int balance = balance_factor(node.get());
        if (balance > 1) {
            // Left side is taller. If that child leans right, this is an LR case.
            if (balance_factor(node->left.get()) < 0) {
                node->left = rotate_left(std::move(node->left));
            }
            return rotate_right(std::move(node));
        }
        if (balance < -1) {
            // Right side is taller. If that child leans left, this is an RL case.
            if (balance_factor(node->right.get()) > 0) {
                node->right = rotate_right(std::move(node->right));
            }
            return rotate_left(std::move(node));
        }
        return node;
    }

    WalkResult insert_rec(std::unique_ptr<Node> node, Key key, T value) {
        if (node == nullptr) {
            return WalkResult{std::make_unique<Node>(std::move(key), std::move(value)), true};
        }
        if (comp_(key, node->key)) {
            WalkResult left = insert_rec(std::move(node->left), std::move(key), std::move(value));
            node->left = std::move(left.node);
            if (!left.changed) {
                return WalkResult{std::move(node), false};
            }
        } else if (comp_(node->key, key)) {
            WalkResult right = insert_rec(std::move(node->right), std::move(key), std::move(value));
            node->right = std::move(right.node);
            if (!right.changed) {
                return WalkResult{std::move(node), false};
            }
        } else {
            return WalkResult{std::move(node), false};
        }
        return WalkResult{rebalance(std::move(node)), true};
    }

    WalkResult erase_rec(std::unique_ptr<Node> node, const Key& key) {
        if (node == nullptr) {
            return WalkResult{nullptr, false};
        }
        if (comp_(key, node->key)) {
            WalkResult left = erase_rec(std::move(node->left), key);
            node->left = std::move(left.node);
            if (!left.changed) {
                return WalkResult{std::move(node), false};
            }
        } else if (comp_(node->key, key)) {
            WalkResult right = erase_rec(std::move(node->right), key);
            node->right = std::move(right.node);
            if (!right.changed) {
                return WalkResult{std::move(node), false};
            }
        } else if (node->left == nullptr) {
            return WalkResult{std::move(node->right), true};
        } else if (node->right == nullptr) {
            return WalkResult{std::move(node->left), true};
        } else {
            // Two children: copy the in-order successor into this node, then
            // remove that successor from the right subtree. This node stays
            // put so the rest of the tree does not have to be rewired here.
            Node* successor = node->right.get();
            while (successor->left != nullptr) {
                successor = successor->left.get();
            }
            node->key = successor->key;
            node->value = std::move(successor->value);
            WalkResult right = erase_rec(std::move(node->right), node->key);
            node->right = std::move(right.node);
        }
        return WalkResult{rebalance(std::move(node)), true};
    }

    // NodePtr is Node* or const Node*. unique_ptr::get() yields Node*, which
    // still converts to const Node* when the tree itself is const.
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

    template <typename Fn>
    void in_order_rec(const Node* node, Fn& fn) const {
        if (node == nullptr) {
            return;
        }
        in_order_rec(node->left.get(), fn);
        fn(node->key, node->value);
        in_order_rec(node->right.get(), fn);
    }

    template <typename Fn>
    void pre_order_rec(const Node* node, Fn& fn) const {
        if (node == nullptr) {
            return;
        }
        fn(node->key, node->value);
        pre_order_rec(node->left.get(), fn);
        pre_order_rec(node->right.get(), fn);
    }

    int check_rec(const Node* node, const Key* lower, const Key* upper, std::size_t& count, bool& ok) const {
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
        const int height = 1 + std::max(left_height, right_height);
        if (node->height != height) {
            ok = false;
        }
        const int balance = left_height - right_height;
        if (balance > 1 || balance < -1) {
            ok = false;
        }
        return height;
    }

    static std::unique_ptr<Node> clone(const Node* node) {
        if (node == nullptr) {
            return nullptr;
        }
        auto copy = std::make_unique<Node>(node->key, node->value);
        copy->height = node->height;
        copy->left = clone(node->left.get());
        copy->right = clone(node->right.get());
        return copy;
    }

    std::unique_ptr<Node> root_;
    std::size_t size_ = 0;
    Compare comp_{};
};

}  // namespace delivery
