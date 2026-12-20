#include "../src/BSTBook.h"
#include "../src/SortedArrayBook.h"
#include <cassert>
#include <iostream>
#include <random>
#include <vector>

int main() {
    // ---- basic behaviour (same checks as the sorted array) ----
    BSTBook book;
    Order b1{1, Side::BUY, 25000, 100, 0};
    Order b2{2, Side::BUY, 25010, 100, 1};
    Order b3{3, Side::BUY, 25010, 100, 2};   // same price as b2, arrived later
    Order b4{4, Side::BUY, 24990, 100, 3};
    book.insert(b1); book.insert(b2); book.insert(b3); book.insert(b4);
    assert(book.size() == 4);

    Order top;
    assert(book.peekBest(top) && top.id == 2);

    Order list[4];
    assert(book.topK(4, list) == 4);
    assert(list[0].id == 2 && list[1].id == 3 && list[2].id == 1 && list[3].id == 4);

    assert(book.cancel(b1));                 // node with two children
    assert(!book.cancel(b1));                // already gone
    assert(book.cancel(b3));
    assert(book.size() == 2);

    Order out;
    assert(book.popBest(out) && out.id == 2);
    assert(book.popBest(out) && out.id == 4);
    assert(!book.popBest(out));
    assert(book.size() == 0);

    // ---- SELL side: lowest price is best ----
    BSTBook asks;
    asks.insert(Order{10, Side::SELL, 25050, 100, 4});
    asks.insert(Order{11, Side::SELL, 25030, 100, 5});
    assert(asks.peekBest(top) && top.id == 11);

    // ---- cross-check against the sorted array on random data ----
    SortedArrayBook sa;
    BSTBook bst;
    std::mt19937 rng(7);
    std::vector<Order> all;
    for (int i = 0; i < 5000; ++i) {
        Order o{i, Side::BUY, 20000 + (int)(rng() % 300), 100, i};
        all.push_back(o);
        sa.insert(o);
        bst.insert(o);
    }
    for (int i = 0; i < 5000; i += 3) assert(sa.cancel(all[i]) == bst.cancel(all[i]));
    assert(sa.size() == bst.size());
    std::cout << "Random data: BST height = " << bst.height() << " for " << bst.size() << " orders\n";

    Order a, b;
    while (sa.popBest(a)) {
        assert(bst.popBest(b));
        assert(a.id == b.id);
    }
    assert(!bst.popBest(b));

    // ---- worst case: steadily rising prices make the tree a chain ----
    BSTBook chain;
    for (int i = 0; i < 2000; ++i) chain.insert(Order{i, Side::BUY, 20000 + i, 100, i});
    std::cout << "Trending data: BST height = " << chain.height() << " for 2000 orders\n";
    assert(chain.height() == 2000);

    std::cout << "All BSTBook tests passed\n";
    return 0;
}