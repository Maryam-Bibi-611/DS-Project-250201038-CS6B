#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

// Usage: generate_orders <num_events> <output.csv> [trend]
int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cout << "Usage: generate_orders <num_events> <output.csv> [trend]\n";
        return 1;
    }
    int n = std::stoi(argv[1]);
    std::string path = argv[2];
    bool trending = (argc > 3 && std::string(argv[3]) == "trend");

    std::ofstream f(path);
    if (!f) {
        std::cout << "Cannot open " << path << "\n";
        return 1;
    }

    std::mt19937 rng(42);                                   // fixed seed = reproducible data
    std::normal_distribution<double> gauss(0.0, 10.0);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    const int trendDrift[4] = {0, 1, 1, 2};                 // always drifts upward

    int mid = 25000;                                        // Rs 250.00, stored in paise
    std::vector<int> live;                                  // ids that may still be resting
    int oid = 0;

    f << "order_id,timestamp,symbol,side,price,qty,action\n";

    for (int t = 0; t < n; ++t) {
        if (trending) mid += trendDrift[rng() % 4];
        else          mid += (int)(rng() % 3) - 1;          // -1, 0 or +1

        if (!live.empty() && unit(rng) < 0.2) {             // 20% cancels
            size_t i = rng() % live.size();
            std::swap(live[i], live.back());
            f << live.back() << "," << t << ",HUBC,,,,CANCEL\n";
            live.pop_back();
        } else {                                            // 80% new orders
            bool buy = (rng() % 2 == 0);
            int off = (int)std::fabs(gauss(rng)) * 5;       // distance from mid, 5-paise ticks
            int price = buy ? mid - off : mid + off;
            int qty = (int)(rng() % 10 + 1) * 100;
            f << oid << "," << t << ",HUBC," << (buy ? "BUY" : "SELL") << ","
              << price << "," << qty << ",NEW\n";
            live.push_back(oid);
            ++oid;
        }
    }
    std::cout << "Wrote " << n << " events to " << path << "\n";
    return 0;
}