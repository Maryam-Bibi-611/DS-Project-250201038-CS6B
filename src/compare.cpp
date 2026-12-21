// compare.cpp - "Compare mode"
// Type orders by hand: the SAME orders go to all three structures at once
// (Sorted Array, BST, AVL) and the program checks that they all agree.
// RANDOM n / TREND n generate n orders and time each structure on them.
// This file only USES the existing headers; nothing else in the project changes.
#include "Factory.h"
#include "Matcher.h"
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <vector>

// One "lane" = one structure with its own bid book, ask book and matcher.
struct Lane {
    int which;
    std::unique_ptr<IOrderBook> bids, asks;
    std::unique_ptr<Matcher> matcher;
    explicit Lane(int w)
        : which(w), bids(makeBook(w)), asks(makeBook(w)),
          matcher(new Matcher(bids.get(), asks.get(), 1024)) {}
};
using Lanes = std::vector<std::unique_ptr<Lane>>;

static bool sameTop(const IOrderBook& a, const IOrderBook& b, int k) {
    Order x[10], y[10];
    int na = a.topK(k, x), nb = b.topK(k, y);
    if (na != nb) return false;
    for (int i = 0; i < na; ++i)
        if (x[i].id != y[i].id || x[i].price != y[i].price || x[i].qty != y[i].qty) return false;
    return true;
}

// true when all three lanes hold exactly the same state
static bool allAgree(const Lanes& L) {
    const Lane& r = *L[0];
    const MatchStats& rs = r.matcher->stats();
    for (size_t i = 1; i < L.size(); ++i) {
        const Lane& x = *L[i];
        const MatchStats& s = x.matcher->stats();
        if (s.trades != rs.trades || s.volume != rs.volume ||
            s.cancelsOk != rs.cancelsOk || s.cancelsMissed != rs.cancelsMissed) return false;
        if (x.bids->size() != r.bids->size() || x.asks->size() != r.asks->size()) return false;
        if (!sameTop(*x.bids, *r.bids, 10) || !sameTop(*x.asks, *r.asks, 10)) return false;
    }
    return true;
}

static void printOrder(const char* label, const Order& o) {
    std::printf("  %s  id=%-7d %9.2f  x %d\n", label, o.id, o.price / 100.0, o.qty);
}

static void showBook(const Lane& l, int k) {
    Order a[10], b[10];
    int na = l.asks->topK(k, a);
    int nb = l.bids->topK(k, b);
    std::printf("---- order book (top %d per side) ----\n", k);
    for (int i = na - 1; i >= 0; --i) printOrder("SELL", a[i]);
    std::printf("  ------------- spread -------------\n");
    for (int i = 0; i < nb; ++i) printOrder("BUY ", b[i]);
    std::printf("resting: %zu bids, %zu asks\n", l.bids->size(), l.asks->size());
}

static void feed(Lanes& L, const Event& ev) {
    for (auto& l : L) l->matcher->process(ev);
}

// builds n events. Random mode: like generate_orders.cpp (buys and sells that match each other).
// Trending mode: only BUY orders at steadily rising prices (like benchmark workload D), so the
// bid book keeps growing in sorted order - the worst case for a plain BST.
static std::vector<Event> makeEvents(int n, bool trending) {
    std::mt19937 rng(42);
    std::normal_distribution<double> gauss(0.0, 10.0);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    int mid = 25000, oid = 0;
    long long seq = 0;
    std::vector<int> live;
    std::vector<Event> ev;
    ev.reserve((size_t)n);
    for (int t = 0; t < n; ++t) {
        if (trending) mid += (int)(rng() % 3);
        else          mid += (int)(rng() % 3) - 1;
        if (!live.empty() && unit(rng) < 0.2) {
            size_t i = rng() % live.size();
            std::swap(live[i], live.back());
            Order o{};
            o.id = live.back();
            live.pop_back();
            ev.push_back(Event{Action::CANCEL, o});
        } else {
            bool buy = trending ? true : (rng() % 2 == 0);
            int off = (int)std::fabs(gauss(rng)) * 5;
            int price = trending ? mid + (int)(rng() % 3) : (buy ? mid - off : mid + off);
            int qty = (int)(rng() % 10 + 1) * 100;
            Order o{oid, buy ? Side::BUY : Side::SELL, price, qty, seq++};
            live.push_back(oid++);
            ev.push_back(Event{Action::NEW, o});
        }
    }
    return ev;
}

// times each structure on the same n generated orders (fresh books, not the live session)
static void timedRun(int n, bool trending) {
    std::vector<Event> ev = makeEvents(n, trending);
    std::printf("%d %s orders, same input for all three structures:\n", n, trending ? "rising-price" : "random");
    double ms[3];
    long long trades[3], volume[3];
    for (int w = 1; w <= 3; ++w) {
        std::unique_ptr<IOrderBook> bids(makeBook(w)), asks(makeBook(w));
        Matcher m(bids.get(), asks.get(), n + 1);
        auto t0 = std::chrono::steady_clock::now();
        for (const Event& e : ev) m.process(e);
        auto t1 = std::chrono::steady_clock::now();
        ms[w - 1] = std::chrono::duration<double, std::milli>(t1 - t0).count();
        trades[w - 1] = m.stats().trades;
        volume[w - 1] = m.stats().volume;
    }
    int fastest = 0;
    for (int i = 1; i < 3; ++i) if (ms[i] < ms[fastest]) fastest = i;
    for (int i = 0; i < 3; ++i)
        std::printf("  %-13s %10.2f ms   trades=%lld volume=%lld%s\n", structureName(i + 1), ms[i],
                    trades[i], volume[i], i == fastest ? "   <- fastest" : "");
    bool same = trades[0] == trades[1] && trades[1] == trades[2] &&
                volume[0] == volume[1] && volume[1] == volume[2];
    std::printf("  %s\n", same ? "All three structures produced identical trades." : "MISMATCH between structures!");
}

int main() {
    Lanes L;
    for (int w = 1; w <= 3; ++w) L.emplace_back(new Lane(w));
    int nextId = 0;
    long long nextSeq = 0;

    std::cout << "=== Compare mode: every order goes to Sorted Array, BST and AVL at once ===\n"
              << "Commands: BUY <price> <qty> | SELL <price> <qty> | CANCEL <id> | BOOK | STATS\n"
              << "          RANDOM <n> | TREND <n> | HELP | QUIT       (prices in rupees, e.g. BUY 250.50 100)\n";
    std::string line;
    while (true) {
        std::cout << "compare> ";
        if (!std::getline(std::cin, line)) break;
        std::istringstream in(line);
        std::string cmd;
        if (!(in >> cmd)) continue;
        for (char& ch : cmd) ch = (char)std::toupper((unsigned char)ch);

        if (cmd == "QUIT" || cmd == "EXIT" || cmd == "Q") {
            break;
        } else if (cmd == "HELP") {
            std::cout << "BUY <price> <qty> | SELL <price> <qty> | CANCEL <id> | BOOK | STATS | RANDOM <n> | TREND <n> | QUIT\n";
        } else if (cmd == "BUY" || cmd == "SELL") {
            double price = 0;
            int qty = 0;
            if (!(in >> price >> qty) || price <= 0 || qty <= 0) {
                std::cout << "Usage: " << cmd << " <price> <qty>\n";
                continue;
            }
            Order o{nextId++, cmd == "BUY" ? Side::BUY : Side::SELL, (int)std::lround(price * 100), qty, nextSeq++};
            long long before = L[0]->matcher->stats().trades;
            feed(L, Event{Action::NEW, o});
            std::printf("Order #%d accepted, trades executed: %lld\n", o.id, L[0]->matcher->stats().trades - before);
            std::printf("  Sorted Array, BST and AVL: %s\n", allAgree(L) ? "all three agree" : "MISMATCH!");
        } else if (cmd == "CANCEL") {
            int id = 0;
            if (!(in >> id)) {
                std::cout << "Usage: CANCEL <id>\n";
                continue;
            }
            Order o{};
            o.id = id;
            long long before = L[0]->matcher->stats().cancelsOk;
            feed(L, Event{Action::CANCEL, o});
            std::cout << (L[0]->matcher->stats().cancelsOk > before ? "Cancelled." : "Not found or already filled.")
                      << "  (" << (allAgree(L) ? "all three agree" : "MISMATCH!") << ")\n";
        } else if (cmd == "BOOK") {
            showBook(*L[2], 5);
            std::printf("Top-10 of both sides identical in all three structures: %s\n", allAgree(L) ? "yes" : "NO");
        } else if (cmd == "STATS") {
            for (auto& l : L) {
                const MatchStats& s = l->matcher->stats();
                std::printf("  %-13s trades=%lld volume=%lld cancelsOk=%lld missed=%lld resting=%zu+%zu\n",
                            structureName(l->which), s.trades, s.volume, s.cancelsOk, s.cancelsMissed,
                            l->bids->size(), l->asks->size());
            }
        } else if (cmd == "RANDOM" || cmd == "TREND") {
            int n = 0;
            if (!(in >> n) || n < 1 || n > 500000) {
                std::cout << "Usage: " << cmd << " <n>   (1 to 500000)\n";
                continue;
            }
            timedRun(n, cmd == "TREND");
        } else {
            std::cout << "Unknown command. Type HELP.\n";
        }
    }
    return 0;
}