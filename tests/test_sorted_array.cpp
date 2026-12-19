#include "../src/SortedArrayBook.h"
#include <cassert>
#include <iostream>

int main() {
    SortedArrayBook book;
    Order b1{1, Side::BUY, 25000, 100, 0};
    Order b2{2, Side::BUY, 25010, 100, 1};
    Order b3{3, Side::BUY, 25010, 100, 2};   // same price as b2, arrived later
    Order b4{4, Side::BUY, 24990, 100, 3};
    book.insert(b1); book.insert(b2); book.insert(b3); book.insert(b4);
    assert(book.size() == 4);

    Order top;
    assert(book.peekBest(top) && top.id == 2);   // highest price, earliest wins

    Order list[4];
    assert(book.topK(4, list) == 4);
    assert(list[0].id == 2 && list[1].id == 3 && list[2].id == 1 && list[3].id == 4);

    assert(book.cancel(b3));
    assert(!book.cancel(b3));                    // already cancelled
    assert(book.size() == 3);

    Order out;
    assert(book.popBest(out) && out.id == 2);
    assert(book.popBest(out) && out.id == 1);
    assert(book.popBest(out) && out.id == 4);
    assert(!book.popBest(out));                  // empty
    assert(book.size() == 0);

    // SELL side: the lowest price is best
    SortedArrayBook asks;
    asks.insert(Order{10, Side::SELL, 25050, 100, 4});
    asks.insert(Order{11, Side::SELL, 25030, 100, 5});
    assert(asks.peekBest(top) && top.id == 11);

    // growth past the initial capacity of 16
    SortedArrayBook big;
    for (int i = 0; i < 1000; ++i) big.insert(Order{i, Side::BUY, 20000 + (i * 37) % 500, 100, i});
    assert(big.size() == 1000);

    std::cout << "All SortedArrayBook tests passed\n";
    return 0;
}