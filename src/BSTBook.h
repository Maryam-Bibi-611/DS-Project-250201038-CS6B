#pragma once
#include "IOrderBook.h"
#include <utility>
#include <vector>

// Plain (unbalanced) BST. Left = worse orders, right = better orders.
// The best order is the rightmost node. All operations are iterative so a
// skewed tree (trending prices) cannot overflow the call stack.
class BSTBook : public IOrderBook {
    struct Node {
        Order o;
        Node* left;
        Node* right;
        Node* parent;
    };

    Node* root_ = nullptr;
    size_t size_ = 0;
    long long cmps_ = 0;   // nodes visited during insert/find (for benchmarks)

    Node* rightmost() const {
        Node* c = root_;
        if (!c) return nullptr;
        while (c->right) c = c->right;
        return c;
    }

    // next worse order in sorted order
    static Node* predecessor(Node* x) {
        if (x->left) {
            x = x->left;
            while (x->right) x = x->right;
            return x;
        }
        Node* p = x->parent;
        while (p && x == p->left) { x = p; p = p->parent; }
        return p;
    }

    Node* find(const Order& o) {
        Node* cur = root_;
        while (cur) {
            ++cmps_;
            if (cur->o.id == o.id) return cur;
            cur = better(o, cur->o) ? cur->right : cur->left;
        }
        return nullptr;
    }

    // Removes node z: handles leaf, one child and two children.
    void removeNode(Node* z) {
        Node* y = z;                               // node that is physically removed
        if (z->left && z->right) {                 // two children: use in-order successor
            y = z->right;
            while (y->left) y = y->left;
            z->o = y->o;                           // copy successor's order into z
        }
        Node* child = y->left ? y->left : y->right;
        if (child) child->parent = y->parent;
        if (!y->parent) root_ = child;
        else if (y->parent->left == y) y->parent->left = child;
        else y->parent->right = child;
        delete y;
        --size_;
    }

    // iterative post-order free (safe for very deep trees)
    void clear() {
        Node* cur = root_;
        while (cur) {
            if (cur->left) cur = cur->left;
            else if (cur->right) cur = cur->right;
            else {
                Node* p = cur->parent;
                if (p) { if (p->left == cur) p->left = nullptr; else p->right = nullptr; }
                delete cur;
                cur = p;
            }
        }
        root_ = nullptr;
        size_ = 0;
    }

public:
    BSTBook() = default;
    ~BSTBook() override { clear(); }
    BSTBook(const BSTBook&) = delete;
    BSTBook& operator=(const BSTBook&) = delete;

    void insert(const Order& o) override {
        Node* n = new Node{o, nullptr, nullptr, nullptr};
        ++size_;
        if (!root_) { root_ = n; return; }
        Node* cur = root_;
        while (true) {
            ++cmps_;
            if (better(o, cur->o)) {
                if (!cur->right) { cur->right = n; n->parent = cur; return; }
                cur = cur->right;
            } else {
                if (!cur->left) { cur->left = n; n->parent = cur; return; }
                cur = cur->left;
            }
        }
    }

    bool cancel(const Order& o) override {
        Node* n = find(o);
        if (!n) return false;
        removeNode(n);
        return true;
    }

    bool peekBest(Order& out) const override {
        Node* n = rightmost();
        if (!n) return false;
        out = n->o;
        return true;
    }

    bool popBest(Order& out) override {
        Node* n = rightmost();
        if (!n) return false;
        out = n->o;
        removeNode(n);
        return true;
    }

    int topK(int k, Order* out) const override {
        Node* cur = rightmost();
        int n = 0;
        while (cur && n < k) { out[n++] = cur->o; cur = predecessor(cur); }
        return n;
    }

    size_t size() const override { return size_; }
    const char* name() const override { return "BST"; }
    long long comparisons() const { return cmps_; }

    // number of nodes on the longest root-to-leaf path (diagnostic only)
    int height() const {
        if (!root_) return 0;
        std::vector<std::pair<Node*, int>> st;
        st.push_back({root_, 1});
        int best = 0;
        while (!st.empty()) {
            auto [n, d] = st.back();
            st.pop_back();
            if (d > best) best = d;
            if (n->left) st.push_back({n->left, d + 1});
            if (n->right) st.push_back({n->right, d + 1});
        }
        return best;
    }
};