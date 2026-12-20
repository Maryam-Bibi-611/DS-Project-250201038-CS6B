#include "../src/Factory.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
#include <string>
#include <vector>
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"

// ---------- memory tracking: counts bytes requested through operator new ----------
static bool g_track = false;
static std::size_t g_cur = 0, g_peak = 0;

void* operator new(std::size_t n) {
    void* raw = std::malloc(n + 16);
    if (!raw) throw std::bad_alloc();
    *(std::size_t*)raw = n;
    if (g_track) {
        g_cur += n;
        if (g_cur > g_peak) g_peak = g_cur;
    }
    return (char*)raw + 16;
}

void operator delete(void* p) noexcept {
    if (!p) return;
    void* raw = (char*)p - 16;
    std::size_t n = *(std::size_t*)raw;
    if (g_track && g_cur >= n) g_cur -= n;
    std::free(raw);
}

void operator delete(void* p, std::size_t) noexcept { operator delete(p); }
void* operator new[](std::size_t n) { return operator new(n); }
void operator delete[](void* p) noexcept { operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { operator delete(p); }


// ---------- workload generation (not timed) ----------
struct Op {
    char type;   // 'I' insert, 'M' match (pop best), 'C' cancel, 'T' topK
    Order o;
};

// Builds a deterministic list of operations. A reference AVL tree is used only
// to know which order every MATCH removes, so every cancel targets a live order.
static std::vector<Op> makeOps(char workload, int n, unsigned seed) {
    int pI, pM, pC;                       // percentages; the remainder is topK
    switch (workload) {
        case 'A': pI = 70; pM = 20; pC = 10; break;
        case 'B': pI = 55; pM = 10; pC = 35; break;
        case 'C': pI = 40; pM = 10; pC = 10; break;   // 40% topK
        default:  pI = 70; pM = 20; pC = 10; break;   // 'D' trending prices
    }
    bool trending = (workload == 'D');

    std::mt19937 rng(seed);
    AVLBook ref;
    std::vector<Order> live;
    std::vector<int> pos((size_t)n + 1, -1);   // order id -> index in live
    std::vector<Op> ops;
    ops.reserve((size_t)n);
    int nextId = 0, mid = 25000;
    long long seq = 0;

    auto removeLive = [&](int id) {
        int p = pos[(size_t)id];
        live[(size_t)p] = live.back();
        pos[(size_t)live[(size_t)p].id] = p;
        live.pop_back();
        pos[(size_t)id] = -1;
    };

    for (int i = 0; i < n; ++i) {
        int r = (int)(rng() % 100);
        if (live.empty() || r < pI) {                                   // insert
            int price;
            if (trending) { mid += (int)(rng() % 3); price = mid + (int)(rng() % 3); }
            else          { price = 20000 + (int)(rng() % 20000); }
            Order o{nextId, Side::BUY, price, 100, seq++};
            pos[(size_t)nextId] = (int)live.size();
            ++nextId;
            live.push_back(o);
            ref.insert(o);
            ops.push_back(Op{'I', o});
        } else if (r < pI + pM) {                                       // match: remove the best
            Order o{};
            ref.popBest(o);
            removeLive(o.id);
            ops.push_back(Op{'M', o});
        } else if (r < pI + pM + pC) {                                  // cancel a live order
            Order o = live[rng() % live.size()];
            ref.cancel(o);
            removeLive(o.id);
            ops.push_back(Op{'C', o});
        } else {                                                        // market depth query
            ops.push_back(Op{'T', Order{}});
        }
    }
    return ops;
}

// ---------- one timed (or memory-measured) run ----------
using Clock = std::chrono::steady_clock;
static long long g_sink = 0;

struct RunResult {
    double ms = 0, heapMB = 0;
    long long cmps = 0, moves = 0, rots = 0, errors = 0;
    int height = -1;
    size_t finalSize = 0;
};

static RunResult runOnce(int which, const std::vector<Op>& ops, bool track) {
    RunResult r;
    if (track) { g_cur = 0; g_peak = 0; g_track = true; }

    IOrderBook* book = makeBook(which);
    Order buf[10];
    Order got{};
    long long sink = 0;

    auto t0 = Clock::now();
    for (const Op& op : ops) {
        switch (op.type) {
            case 'I': book->insert(op.o); break;
            case 'M': if (!book->popBest(got) || got.id != op.o.id) ++r.errors; break;
            case 'C': if (!book->cancel(op.o)) ++r.errors; break;
            default:  sink += book->topK(10, buf); break;
        }
    }
    auto t1 = Clock::now();

    r.ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    r.finalSize = book->size();
    if (!track) {
        if (auto* a = dynamic_cast<SortedArrayBook*>(book)) {
            r.cmps = a->comparisons();
            r.moves = a->moves();
        } else if (auto* t = dynamic_cast<BSTBook*>(book)) {
            r.cmps = t->comparisons();
            r.height = t->height();
        } else if (auto* v = dynamic_cast<AVLBook*>(book)) {
            r.cmps = v->comparisons();
            r.rots = v->rotations();
            r.height = v->height();
        }
    }
    delete book;
    if (track) {
        g_track = false;
        r.heapMB = (double)g_peak / (1024.0 * 1024.0);
    }
    g_sink += sink;
    return r;
}

// usage: bench [output.csv] [quick]
int main(int argc, char** argv) {
    std::string out = "benchmarks/results/results.csv";
    if (argc > 1) out = argv[1];
     std::vector<int> sizes = {5000, 10000, 25000, 50000, 100000};
    if (argc > 2 && std::string(argv[2]) == "quick") sizes = {5000};   // smoke test

    FILE* f = std::fopen(out.c_str(), "w");
    if (!f) {
        std::printf("Cannot create %s (does the folder benchmarks/results exist?)\n", out.c_str());
        return 1;
    }
    std::fprintf(f, "structure,workload,N,time_ms,heap_peak_mb,comparisons,moves,rotations,height,final_size,errors\n");

    const char workloads[] = {'A', 'B', 'C', 'D'};
    long long totalErrors = 0;

    for (char w : workloads) {
        for (int n : sizes) {
            std::vector<Op> ops = makeOps(w, n, 12345);
            int runs = (n <= 25000) ? 5 : 3;

            for (int which = 1; which <= 3; ++which) {
                std::vector<double> times;
                RunResult last;
                for (int i = 0; i < runs; ++i) {
                    last = runOnce(which, ops, false);
                    times.push_back(last.ms);
                }
                std::sort(times.begin(), times.end());
                double median = times[times.size() / 2];
                RunResult mem = runOnce(which, ops, true);
                totalErrors += last.errors;

                std::fprintf(f, "%s,%c,%d,%.3f,%.3f,%lld,%lld,%lld,%d,%llu,%lld\n",
                             structureName(which), w, n, median, mem.heapMB, last.cmps, last.moves,
                             last.rots, last.height, (unsigned long long)last.finalSize, last.errors);
                std::fflush(f);
                std::printf("Workload %c  N=%6d  %-12s %10.2f ms  %7.2f MB  errors=%lld\n",
                            w, n, structureName(which), median, mem.heapMB, last.errors);
                std::fflush(stdout);
            }
        }
    }
    std::fclose(f);
    std::printf("\nDone. Results written to %s\n", out.c_str());
    std::printf("Total integrity errors: %lld (must be 0)   checksum: %lld\n", totalErrors, g_sink);
    return totalErrors == 0 ? 0 : 2;
}