#pragma once
#include "Order.h"
#include <cstddef>

class IOrderBook {
public:
    virtual ~IOrderBook() = default;
    virtual void insert(const Order& o) = 0;
    virtual bool cancel(const Order& o) = 0;      // false if not found
    virtual bool peekBest(Order& out) const = 0;  // false if empty
    virtual bool popBest(Order& out) = 0;
    virtual int  topK(int k, Order* out) const = 0;
    virtual size_t size() const = 0;
    virtual const char* name() const = 0;
};