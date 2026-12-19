#pragma once
#include "IOrderBook.h"

class SortedArrayBook : public IOrderBook {
    Order* arr_;
    size_t size_, cap_;
    mutable long long cmps_ = 0;   // comparisons made (for benchmarks)
    long long moves_ = 0;          // element shifts (for benchmarks)

    // first index whose element is NOT worse than o (binary search)
    size_t lowerPos(const Order& o) const {
        size_t lo = 0, hi = size_;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            ++cmps_;
            if (better(o, arr_[mid])) lo = mid + 1;
            else hi = mid;
        }
        return lo;
    }

    void grow() {
        size_t ncap = cap_ * 2;
        Order* n = new Order[ncap];
        for (size_t i = 0; i < size_; ++i) n[i] = arr_[i];
        delete[] arr_;
        arr_ = n;
        cap_ = ncap;
    }

public:
    SortedArrayBook() : arr_(new Order[16]), size_(0), cap_(16) {}
    ~SortedArrayBook() override { delete[] arr_; }
    SortedArrayBook(const SortedArrayBook&) = delete;
    SortedArrayBook& operator=(const SortedArrayBook&) = delete;

    void insert(const Order& o) override {
        if (size_ == cap_) grow();
        size_t p = lowerPos(o);
        for (size_t i = size_; i > p; --i) { arr_[i] = arr_[i - 1]; ++moves_; }
        arr_[p] = o;
        ++size_;
    }

    bool cancel(const Order& o) override {
        size_t p = lowerPos(o);
        if (p >= size_ || arr_[p].id != o.id) return false;
        for (size_t i = p; i + 1 < size_; ++i) { arr_[i] = arr_[i + 1]; ++moves_; }
        --size_;
        return true;
    }

    bool peekBest(Order& out) const override {
        if (size_ == 0) return false;
        out = arr_[size_ - 1];
        return true;
    }

    bool popBest(Order& out) override {
        if (size_ == 0) return false;
        out = arr_[size_ - 1];
        --size_;
        return true;
    }

    int topK(int k, Order* out) const override {
        int n = 0;
        while (n < k && (size_t)n < size_) { out[n] = arr_[size_ - 1 - n]; ++n; }
        return n;
    }

    size_t size() const override { return size_; }
    const char* name() const override { return "SortedArray"; }
    long long comparisons() const { return cmps_; }
    long long moves() const { return moves_; }
};