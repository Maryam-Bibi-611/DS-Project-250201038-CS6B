#pragma once

enum class Side { BUY, SELL };

struct Order {
    int id;
    Side side;
    int price;        // in paise, integer avoids float comparison bugs
    int qty;
    long long seq;    // arrival order, used for time priority
};

// true if a has higher priority than b (same side)
inline bool better(const Order& a, const Order& b) {
    if (a.price != b.price)
        return a.side == Side::BUY ? a.price > b.price : a.price < b.price;
    return a.seq < b.seq;
}