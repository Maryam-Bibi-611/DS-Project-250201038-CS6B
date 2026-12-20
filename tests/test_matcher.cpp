#include "../src/Factory.h"
#include "../src/Matcher.h"
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>

static Event newEv(int id, Side s, int price, int qty, long long seq) {
    Event e{};
    e.action = Action::NEW;
    e.order = Order{id, s, price, qty, seq};
    return e;
}

static Event cancelEv(int id, long long seq) {
    Event e{};
    e.action = Action::CANCEL;
    e.order = Order{id, Side::BUY, 0, 0, seq};
    return e;
}

int main() {
    // ---- hand-checked scenario, run on all three structures ----
    for (int w = 1; w <= 3; ++w) {
        std::unique_ptr<IOrderBook> bids(makeBook(w)), asks(makeBook(w));
        Matcher m(bids.get(), asks.get(), 16);
        Order top{};

        m.process(newEv(0, Side::SELL, 25000, 300, 0));
        m.process(newEv(1, Side::BUY, 25000, 100, 1));              // fills 100 of order 0
        assert(m.stats().trades == 1 && m.stats().volume == 100);
        assert(asks->peekBest(top) && top.id == 0 && top.qty == 200);

        m.process(newEv(2, Side::BUY, 25010, 500, 2));              // fills the last 200, rests 300
        assert(m.stats().trades == 2 && m.stats().volume == 300);
        assert(asks->size() == 0 && bids->size() == 1);
        assert(bids->peekBest(top) && top.id == 2 && top.qty == 300);

        m.process(cancelEv(0, 3));                                  // already fully filled
        assert(m.stats().cancelsMissed == 1);
        m.process(cancelEv(2, 4));
        assert(m.stats().cancelsOk == 1 && bids->size() == 0);

        m.process(newEv(3, Side::SELL, 25100, 100, 5));             // does not cross: both rest
        m.process(newEv(4, Side::BUY, 25050, 100, 6));
        assert(m.stats().trades == 2 && asks->size() == 1 && bids->size() == 1);
    }

    // ---- all three structures must agree on a real dataset ----
    const char* path = "data/orders_100k.csv";
    std::vector<Event> ev;
    if (!loadEvents(path, ev)) {
        path = "data/sample_orders.csv";
        ev.clear();
        assert(loadEvents(path, ev));
    }
    int maxId = 0;
    for (const Event& e : ev) if (e.order.id > maxId) maxId = e.order.id;

    MatchStats ref{};
    size_t refBids = 0, refAsks = 0;
    for (int w = 1; w <= 3; ++w) {
        std::unique_ptr<IOrderBook> bids(makeBook(w)), asks(makeBook(w));
        Matcher m(bids.get(), asks.get(), maxId + 1);
        for (const Event& e : ev) m.process(e);
        const MatchStats& s = m.stats();
        std::cout << structureName(w) << " on " << path << ": trades=" << s.trades
                  << " volume=" << s.volume << " cancelsOk=" << s.cancelsOk
                  << " missed=" << s.cancelsMissed << " resting=" << bids->size() << "+" << asks->size() << "\n";
        if (w == 1) {
            ref = s;
            refBids = bids->size();
            refAsks = asks->size();
        } else {
            assert(s.trades == ref.trades && s.volume == ref.volume);
            assert(s.cancelsOk == ref.cancelsOk && s.cancelsMissed == ref.cancelsMissed);
            assert(bids->size() == refBids && asks->size() == refAsks);
        }
    }

    std::cout << "All matcher tests passed\n";
    return 0;
}