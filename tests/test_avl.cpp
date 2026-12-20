#include "../src/AVLBook.h"
#include "../src/BSTBook.h"
#include "../src/SortedArrayBook.h"
#include <cassert>
#include <iostream>
#include <random>
#include <vector>

int main() {
    // ---- basic behaviour ----
    AVLBook book;
    Order b1{1, Side::BUY, 25000, 100, 0};
    Order b2{2, Side::BUY, 25010, 100, 1};
    Order b3{3, Side::BUY, 25010, 100, 2};   // same price as b2, arrived later
    Order b4{4, Side::BUY, 24990, 100, 3};
    book.insert(b1); book.insert(b2); book.insert(b3); book.insert(b4);
    assert(book.size() == 4 && book.validate());

    Order top;
    assert(book.peekBest(top) && top.id == 2);

    Order list[4];
    assert(book.topK(4, list) == 4);
    assert(list[0].id == 2 && list[1].id == 3 && list[2].id == 1 && list[3].id == 4);

    assert(book.cancel(b1));
    assert(!book.cancel(b1));                // already gone
    assert(book.cancel(b3));
    assert(book.size() == 2 && book.validate());

    Order out;
    assert(book.popBest(out) && out.id == 2);
    assert(book.popBest(out) && out.id == 4);
    assert(!book.popBest(out));
    assert(book.size() == 0);

    // ---- SELL side: lowest price is best ----
    AVLBook asks;
    asks.insert(Order{10, Side::SELL, 25050, 100, 4});
    asks.insert(Order{11, Side::SELL, 25030, 100, 5});
    assert(asks.peekBest(top) && top.id == 11);

    // ---- all four rotation cases keep the tree valid ----
    {
        AVLBook ll; for (int i = 3; i >= 1; --i) ll.insert(Order{i, Side::BUY, i * 10, 1, 100 - i});
        assert(ll.validate() && ll.height() == 2);
        AVLBook rr; for (int i = 1; i <= 3; ++i) rr.insert(Order{i, Side::BUY, i * 10, 1, i});
        assert(rr.validate() && rr.height() == 2);
        AVLBook lr; int pr[3] = {30, 10, 20};
        for (int i = 0; i < 3; ++i) lr.insert(Order{i, Side::BUY, pr[i], 1, i});
        assert(lr.validate() && lr.height() == 2);
        AVLBook rl; int pr2[3] = {10, 30, 20};
        for (int i = 0; i < 3; ++i) rl.insert(Order{i, Side::BUY, pr2[i], 1, i});
        assert(rl.validate() && rl.height() == 2);
    }

    // ---- random mixed operations, cross-checked against the sorted array ----
    SortedArrayBook sa;
    AVLBook avl;
    std::mt19937 rng(11);
    std::vector<Order> all;
    int nextId = 0;
    for (int step = 0; step < 20000; ++step) {
        int r = (int)(rng() % 100);
        if (r < 60 || all.empty()) {                         // insert
            Order o{nextId, (rng() % 2) ? Side::BUY : Side::BUY, 20000 + (int)(rng() % 300), 100, nextId};
            ++nextId;
            all.push_back(o);
            sa.insert(o);
            avl.insert(o);
        } else if (r < 85) {                                 // cancel (may already be gone)
            const Order& o = all[rng() % all.size()];
            assert(sa.cancel(o) == avl.cancel(o));
        } else {                                             // pop best
            Order a, b;
            bool x = sa.popBest(a), y = avl.popBest(b);
            assert(x == y);
            if (x) assert(a.id == b.id);
        }
        assert(sa.size() == avl.size());
        if (step % 500 == 0) assert(avl.validate());
    }
    assert(avl.validate());
    std::cout << "Random mixed ops: AVL height = " << avl.height()
              << ", rotations = " << avl.rotations() << "\n";

    // ---- trending prices: BST becomes a chain, AVL stays balanced ----
    AVLBook chain;
    BSTBook plain;
    for (int i = 0; i < 2000; ++i) {
        Order o{i, Side::BUY, 20000 + i, 100, i};
        chain.insert(o);
        plain.insert(o);
    }
    assert(chain.validate());
    std::cout << "Trending data, 2000 orders: BST height = " << plain.height()
              << ", AVL height = " << chain.height() << "\n";
    assert(plain.height() == 2000);
    assert(chain.height() <= 16);

    std::cout << "All AVLBook tests passed\n";
    return 0;
}