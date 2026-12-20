#include "Factory.h"
#include "Matcher.h"
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

struct Engine {
    int which = 3;                       // 1 Sorted Array, 2 BST, 3 AVL
    std::unique_ptr<IOrderBook> bids, asks;
    std::unique_ptr<Matcher> matcher;
    int nextId = 0;
    long long nextSeq = 0;

    void reset(int w, int capacity) {
        which = w;
        bids.reset(makeBook(w));
        asks.reset(makeBook(w));
        matcher.reset(new Matcher(bids.get(), asks.get(), capacity));
        nextId = 0;
        nextSeq = 0;
    }
};

static void printOrder(const char* label, const Order& o) {
    std::printf("  %s  id=%-7d %9.2f  x %d\n", label, o.id, o.price / 100.0, o.qty);
}

static void showBook(const Engine& e, int k) {
    std::vector<Order> a((size_t)k), b((size_t)k);
    int na = e.asks->topK(k, a.data());
    int nb = e.bids->topK(k, b.data());
    std::printf("---- %s order book (top %d per side) ----\n", structureName(e.which), k);
    for (int i = na - 1; i >= 0; --i) printOrder("SELL", a[(size_t)i]);
    std::printf("  ------------- spread -------------\n");
    for (int i = 0; i < nb; ++i) printOrder("BUY ", b[(size_t)i]);
    std::printf("resting: %zu bids, %zu asks\n", e.bids->size(), e.asks->size());
}

static void showStats(const Engine& e) {
    const MatchStats& s = e.matcher->stats();
    std::printf("Structure: %s\n", structureName(e.which));
    std::printf("New orders: %lld\nTrades: %lld\nVolume traded: %lld\n", s.newOrders, s.trades, s.volume);
    std::printf("Cancels done: %lld\nCancels missed (already filled): %lld\n", s.cancelsOk, s.cancelsMissed);
}

static void replay(Engine& e, const std::string& path) {
    std::vector<Event> ev;
    if (!loadEvents(path, ev)) {
        std::cout << "Cannot open " << path << "\n";
        return;
    }
    int maxId = 0;
    for (const Event& x : ev) if (x.order.id > maxId) maxId = x.order.id;

    e.reset(e.which, maxId + 1);
    auto t0 = std::chrono::steady_clock::now();
    for (const Event& x : ev) e.matcher->process(x);
    auto t1 = std::chrono::steady_clock::now();
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

    e.nextId = maxId + 1;
    e.nextSeq = (long long)ev.size();
    std::printf("Replayed %zu events with %s in %.2f ms\n", ev.size(), structureName(e.which), ms);
    showStats(e);
    showBook(e, 5);
}

static void interactive(Engine& e) {
    std::cout << "Commands: BUY <price> <qty> | SELL <price> <qty> | CANCEL <id> | BOOK [k] | BEST | STATS | HELP | QUIT\n"
              << "Prices are in rupees, e.g. BUY 250.50 100\n";
    std::string line;
    while (true) {
        std::cout << "order> ";
        if (!std::getline(std::cin, line)) return;
        std::istringstream in(line);
        std::string cmd;
        if (!(in >> cmd)) continue;
        for (char& ch : cmd) ch = (char)std::toupper((unsigned char)ch);

        if (cmd == "QUIT" || cmd == "EXIT" || cmd == "Q") {
            return;
        } else if (cmd == "HELP") {
            std::cout << "BUY <price> <qty> | SELL <price> <qty> | CANCEL <id> | BOOK [k] | BEST | STATS | QUIT\n";
        } else if (cmd == "BUY" || cmd == "SELL") {
            double price = 0;
            int qty = 0;
            if (!(in >> price >> qty) || price <= 0 || qty <= 0) {
                std::cout << "Usage: " << cmd << " <price> <qty>\n";
                continue;
            }
            Order o{e.nextId++, cmd == "BUY" ? Side::BUY : Side::SELL, (int)std::lround(price * 100), qty, e.nextSeq++};
            Event ev{Action::NEW, o};
            long long before = e.matcher->stats().trades;
            e.matcher->process(ev);
            std::printf("Order #%d accepted, trades executed: %lld\n", o.id, e.matcher->stats().trades - before);
        } else if (cmd == "CANCEL") {
            int id = 0;
            if (!(in >> id)) {
                std::cout << "Usage: CANCEL <id>\n";
                continue;
            }
            Order o{};
            o.id = id;
            o.seq = e.nextSeq++;
            Event ev{Action::CANCEL, o};
            long long before = e.matcher->stats().cancelsOk;
            e.matcher->process(ev);
            std::cout << (e.matcher->stats().cancelsOk > before ? "Cancelled.\n" : "Not found or already filled.\n");
        } else if (cmd == "BOOK") {
            int k = 5, tmp = 0;
            if (in >> tmp) k = tmp;
            if (k < 1) k = 1;
            if (k > 50) k = 50;
            showBook(e, k);
        } else if (cmd == "BEST") {
            Order b{};
            if (e.bids->peekBest(b)) std::printf("Best bid: %.2f x %d (id %d)\n", b.price / 100.0, b.qty, b.id);
            else std::cout << "No bids\n";
            if (e.asks->peekBest(b)) std::printf("Best ask: %.2f x %d (id %d)\n", b.price / 100.0, b.qty, b.id);
            else std::cout << "No asks\n";
        } else if (cmd == "STATS") {
            showStats(e);
        } else {
            std::cout << "Unknown command. Type HELP.\n";
        }
    }
}

int main() {
    Engine e;
    e.reset(3, 1024);
    std::string line;

    while (true) {
        std::cout << "\n=== Limit Order Book Matching Engine ===\n"
                  << "Current structure: " << structureName(e.which) << "\n"
                  << "1) Choose structure (1 Sorted Array, 2 BST, 3 AVL)\n"
                  << "2) Load CSV and replay\n"
                  << "3) Interactive mode\n"
                  << "4) Show order book\n"
                  << "5) Show statistics\n"
                  << "0) Exit\n> ";
        if (!std::getline(std::cin, line)) break;
        int choice = std::atoi(line.c_str());

        if (choice == 0) {
            break;
        } else if (choice == 1) {
            std::cout << "Structure (1 = Sorted Array, 2 = BST, 3 = AVL): ";
            std::getline(std::cin, line);
            int w = std::atoi(line.c_str());
            if (w >= 1 && w <= 3) {
                e.reset(w, 1024);
                std::cout << "Switched to " << structureName(w) << " (books cleared)\n";
            } else {
                std::cout << "Invalid choice\n";
            }
        } else if (choice == 2) {
            std::cout << "CSV path (Enter for data/sample_orders.csv): ";
            std::getline(std::cin, line);
            if (line.empty()) line = "data/sample_orders.csv";
            replay(e, line);
        } else if (choice == 3) {
            interactive(e);
        } else if (choice == 4) {
            showBook(e, 5);
        } else if (choice == 5) {
            showStats(e);
        } else {
            std::cout << "Invalid choice\n";
        }
    }
    return 0;
}