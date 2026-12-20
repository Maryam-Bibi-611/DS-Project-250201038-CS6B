# Limit Order Book Matching Engine

**Maryam Bibi** | **Reg. No.:** 250201038 | **Section:** CS6B
**Course:** 209111 Data Structures, Semester Project, Fall 2026

## Problem statement

An exchange keeps buy orders (bids) and sell orders (asks) sorted by price and arrival time (price-time priority). The engine must insert new orders, cancel orders by ID, and match the best bid against the best ask. This project implements the same order book on three data structures, written from scratch in C++17, and benchmarks them under identical workloads on 5,000 to 100,000 operations.

## Data structures compared

| # | Structure | Role | Key idea |
|---|---|---|---|
| 1 | Sorted Array | Baseline | Binary search finds the position, shifting elements costs O(n). Best order is at the end. |
| 2 | Plain BST | Intermediate | Keyed by (price, seq). Fast on random data, degenerates to a chain on sorted input. |
| 3 | AVL Tree | Advanced | Same key, height-balanced with four rotations. O(log n) guaranteed. |

All three implement one interface (`src/IOrderBook.h`): `insert`, `cancel`, `peekBest`, `popBest`, `topK`.

## Repository structure

```
src/           Order.h, IOrderBook.h, Parser.h, SortedArrayBook.h, BSTBook.h,
               AVLBook.h, Factory.h, Matcher.h, main.cpp (CLI)
tests/         unit tests for the parser, all three structures and the matcher
data_scripts/  generate_orders.cpp (synthetic dataset generator)
benchmarks/    bench.cpp and results/results.csv
report/        technical report and chart images
data/          sample_orders.csv (large datasets are generated locally)
```

## Build and run

Requires a C++17 compiler (g++ 13 or newer recommended). Commands are for a bash shell, run from the project root.

```bash
mkdir -p build data

# 1. generate datasets (100,000 events each; "trend" gives rising prices)
g++ -std=c++17 -O2 -o build/generate_orders data_scripts/generate_orders.cpp
./build/generate_orders 100000 data/orders_100k.csv
./build/generate_orders 100000 data/orders_100k_trend.csv trend
./build/generate_orders 200 data/sample_orders.csv

# 2. interactive CLI (replay a CSV, live order entry, choose structure)
g++ -std=c++17 -O2 -o build/orderbook src/main.cpp
./build/orderbook

# 3. unit tests
g++ -std=c++17 -O2 -o build/test_sorted_array tests/test_sorted_array.cpp && ./build/test_sorted_array
g++ -std=c++17 -O2 -o build/test_bst tests/test_bst.cpp && ./build/test_bst
g++ -std=c++17 -O2 -o build/test_avl tests/test_avl.cpp && ./build/test_avl
g++ -std=c++17 -O2 -o build/test_matcher tests/test_matcher.cpp && ./build/test_matcher

# 4. benchmark (about 5 minutes; writes benchmarks/results/results.csv)
g++ -std=c++17 -O2 -Wno-mismatched-new-delete -Wno-free-nonheap-object -Wno-array-bounds -o build/bench benchmarks/bench.cpp
./build/bench
```

The `-Wno-...` flags only silence false-positive warnings from the custom memory-tracking allocator used by the benchmark.

## CLI commands (interactive mode)

`BUY <price> <qty>`, `SELL <price> <qty>`, `CANCEL <id>`, `BOOK [k]`, `BEST`, `STATS`, `HELP`, `QUIT`. Prices are in rupees, for example `BUY 250.50 100`.

## Benchmark summary (N = 100,000 operations, median time in ms)

| Workload | Sorted Array | BST | AVL |
|---|---|---|---|
| A: 70% insert, 20% match, 10% cancel | 352.4 | **18.3** | 28.8 |
| B: 55% insert, 10% match, 35% cancel | 94.3 | **14.1** | 24.6 |
| C: 40% insert, 10% match, 10% cancel, 40% top-10 query | 100.0 | **14.6** | 18.6 |
| D: as A, with steadily rising prices | 51.6 | 8,953.5 | **17.2** |

Peak heap used by the structure at N = 100,000 (workload A): Sorted Array 2.25 MB, BST 1.86 MB, AVL 1.86 MB.

**Verdict:** AVL is the best overall because it has no bad case. The plain BST is the worst in the worst case, since rising prices turn it into a chain and its time grows quadratically. The sorted array is the worst on ordinary random data at large N because of element shifting. Full analysis is in `report/`.

## Declaration

Datasets are synthetic and produced by `data_scripts/generate_orders.cpp`. Charts were made in Microsoft Excel. AI assistance (Claude) was used for planning, code review and debugging help; all code was reviewed, compiled and tested by me.