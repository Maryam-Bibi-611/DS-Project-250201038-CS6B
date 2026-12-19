#pragma once
#include "Order.h"
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

enum class Action { NEW, CANCEL };

struct Event {
    Action action;
    Order order;   // for CANCEL, only order.id is meaningful
};

// Parses the CSV produced by generate_orders.
// Returns false if the file cannot be opened.
inline bool loadEvents(const std::string& path, std::vector<Event>& out) {
    std::ifstream f(path);
    if (!f) return false;

    std::string line;
    std::getline(f, line);                       // skip header
    long long seq = 0;

    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();   // Windows line endings
        if (line.empty()) continue;

        std::stringstream ss(line);
        std::string id, ts, sym, side, price, qty, action;
        std::getline(ss, id, ',');
        std::getline(ss, ts, ',');
        std::getline(ss, sym, ',');
        std::getline(ss, side, ',');
        std::getline(ss, price, ',');
        std::getline(ss, qty, ',');
        std::getline(ss, action, ',');

        Event e{};
        e.order.id = std::stoi(id);
        e.order.seq = seq++;
        if (action == "CANCEL") {
            e.action = Action::CANCEL;
        } else {
            e.action = Action::NEW;
            e.order.side = (side == "BUY") ? Side::BUY : Side::SELL;
            e.order.price = std::stoi(price);
            e.order.qty = std::stoi(qty);
        }
        out.push_back(e);
    }
    return true;
}