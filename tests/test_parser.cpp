#include "../src/Parser.h"
#include <iostream>

int main() {
    std::vector<Event> ev;
    if (!loadEvents("data/sample_orders.csv", ev)) {
        std::cout << "Could not open data/sample_orders.csv\n";
        return 1;
    }
    int nNew = 0, nCancel = 0;
    for (const Event& e : ev) (e.action == Action::NEW ? nNew : nCancel)++;
    std::cout << "Loaded " << ev.size() << " events: "
              << nNew << " NEW, " << nCancel << " CANCEL\n";
    return 0;
}