#pragma once
#include "IOrderBook.h"

// AVL tree: a self-balancing BST. Left = worse orders, right = better orders.
// Height is O(log n) in every case, so recursion depth is small.
class AVLBook : public IOrderBook {
    struct Node {
        Order o;
        Node* left;
        Node* right;
        int height;
    };

    Node* root_ = nullptr;
    size_t size_ = 0;
    long long cmps_ = 0;   // nodes visited (for benchmarks)
    long long rots_ = 0;   // rotations performed (for benchmarks)

    static int h(const Node* n) { return n ? n->height : 0; }

    static void update(Node* n) {
        int hl = h(n->left), hr = h(n->right);
        n->height = 1 + (hl > hr ? hl : hr);
    }

    Node* rotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        update(y);
        update(x);
        ++rots_;
        return x;
    }

    Node* rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        update(x);
        update(y);
        ++rots_;
        return y;
    }

    Node* rebalance(Node* n) {
        update(n);
        int bf = h(n->left) - h(n->right);
        if (bf > 1) {                                           // left-heavy
            if (h(n->left->left) < h(n->left->right))           // LR case
                n->left = rotateLeft(n->left);
            return rotateRight(n);                              // LL case
        }
        if (bf < -1) {                                          // right-heavy
            if (h(n->right->right) < h(n->right->left))         // RL case
                n->right = rotateRight(n->right);
            return rotateLeft(n);                               // RR case
        }
        return n;
    }

    Node* insertRec(Node* n, const Order& o) {
        if (!n) { ++size_; return new Node{o, nullptr, nullptr, 1}; }
        ++cmps_;
        if (better(o, n->o)) n->right = insertRec(n->right, o);
        else                 n->left = insertRec(n->left, o);
        return rebalance(n);
    }

    Node* removeRec(Node* n, const Order& o, bool& removed) {
        if (!n) return nullptr;
        ++cmps_;
        if (better(o, n->o)) {
            n->right = removeRec(n->right, o, removed);
        } else if (better(n->o, o)) {
            n->left = removeRec(n->left, o, removed);
        } else {                                                // found the node
            removed = true;
            if (!n->left || !n->right) {                        // leaf or one child
                Node* child = n->left ? n->left : n->right;
                delete n;
                --size_;
                return child;
            }
            Node* s = n->right;                                 // two children:
            while (s->left) s = s->left;                        // in-order successor
            n->o = s->o;
            bool dummy = false;
            n->right = removeRec(n->right, s->o, dummy);
        }
        return rebalance(n);
    }

    // reverse in-order walk: visits best orders first, stops after k
    void collect(const Node* n, int k, int& cnt, Order* out) const {
        if (!n || cnt >= k) return;
        collect(n->right, k, cnt, out);
        if (cnt >= k) return;
        out[cnt++] = n->o;
        collect(n->left, k, cnt, out);
    }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }

    // checks ordering, stored heights and balance; lo/hi are the allowed bounds
    bool validRec(const Node* n, const Order* lo, const Order* hi, int& height) const {
        if (!n) { height = 0; return true; }
        if (lo && !better(n->o, *lo)) return false;
        if (hi && !better(*hi, n->o)) return false;
        int hl = 0, hr = 0;
        if (!validRec(n->left, lo, &n->o, hl)) return false;
        if (!validRec(n->right, &n->o, hi, hr)) return false;
        if (hl - hr > 1 || hr - hl > 1) return false;
        height = 1 + (hl > hr ? hl : hr);
        return height == n->height;
    }

public:
    AVLBook() = default;
    ~AVLBook() override { clear(root_); }
    AVLBook(const AVLBook&) = delete;
    AVLBook& operator=(const AVLBook&) = delete;

    void insert(const Order& o) override { root_ = insertRec(root_, o); }

    bool cancel(const Order& o) override {
        bool removed = false;
        root_ = removeRec(root_, o, removed);
        return removed;
    }

    bool peekBest(Order& out) const override {
        if (!root_) return false;
        const Node* n = root_;
        while (n->right) n = n->right;
        out = n->o;
        return true;
    }

    bool popBest(Order& out) override {
        if (!root_) return false;
        const Node* n = root_;
        while (n->right) n = n->right;
        out = n->o;
        bool removed = false;
        root_ = removeRec(root_, out, removed);
        return true;
    }

    int topK(int k, Order* out) const override {
        int cnt = 0;
        collect(root_, k, cnt, out);
        return cnt;
    }

    size_t size() const override { return size_; }
    const char* name() const override { return "AVL"; }
    long long comparisons() const { return cmps_; }
    long long rotations() const { return rots_; }
    int height() const { return h(root_); }

    bool validate() const {
        int ht = 0;
        return validRec(root_, nullptr, nullptr, ht);
    }
};