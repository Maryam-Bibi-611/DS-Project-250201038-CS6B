#pragma once
#include "IOrderBook.h"
#include "Parser.h"
#include <vector>

struct MatchStats {
    long long newOrders = 0;
    long long cancelsOk = 0;
    long long cancelsMissed = 0;   // order was already fully filled (or never existed)
    long long trades = 0;
    long long volume = 0;
};

// Price-time priority matching engine on top of any two IOrderBook objects.
class Matcher {
    struct Info {
        Order o;        // price, side and seq as first inserted (used to find it again)
        bool resting;   // true while the order sits in a book
    };

    IOrderBook* bids_;
    IOrderBook* asks_;
    std::vector<Info> info_;   // indexed by order id
    MatchStats st_;

    static bool crosses(const Order& incoming, const Order& resting) {
        return incoming.side == Side::BUY ? resting.price <= incoming.price
                                          : resting.price >= incoming.price;
    }

    void newOrder(Order o) {
        ++st_.newOrders;
        if ((size_t)o.id >= info_.size()) info_.resize((size_t)o.id + 1, Info{Order{}, false});

        IOrderBook* opp = (o.side == Side::BUY) ? asks_ : bids_;
        IOrderBook* own = (o.side == Side::BUY) ? bids_ : asks_;

        Order best{};
        while (o.qty > 0 && opp->peekBest(best) && crosses(o, best)) {
            int q = o.qty < best.qty ? o.qty : best.qty;
            ++st_.trades;
            st_.volume += q;
            opp->popBest(best);
            o.qty -= q;
            if (best.qty > q) {              // resting order only partly filled: put the rest back
                best.qty -= q;
                opp->insert(best);           // same price and seq, so it keeps its time priority
            } else {
                info_[(size_t)best.id].resting = false;
            }
        }

        if (o.qty > 0) {
            own->insert(o);
            info_[(size_t)o.id] = Info{o, true};
        } else {
            info_[(size_t)o.id] = Info{o, false};
        }
    }

    void cancelOrder(int id) {
        if (id < 0 || (size_t)id >= info_.size() || !info_[(size_t)id].resting) {
            ++st_.cancelsMissed;
            return;
        }
        Info& inf = info_[(size_t)id];
        IOrderBook* b = (inf.o.side == Side::BUY) ? bids_ : asks_;
        b->cancel(inf.o);
        inf.resting = false;
        ++st_.cancelsOk;
    }

public:
    Matcher(IOrderBook* bids, IOrderBook* asks, int capacity)
        : bids_(bids), asks_(asks), info_((size_t)capacity, Info{Order{}, false}) {}

    void process(const Event& e) {
        if (e.action == Action::NEW) newOrder(e.order);
        else                         cancelOrder(e.order.id);
    }

    const MatchStats& stats() const { return st_; }
};