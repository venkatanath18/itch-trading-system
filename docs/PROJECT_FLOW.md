# Build notes

The system was built in stages, each one checked before the next. These notes say
what each stage does, how it was checked and where the results are. The design
itself is in [ARCHITECTURE.md](ARCHITECTURE.md).

Rules used throughout:
- correct first, fast second. Every fast part has a slow version to compare with
- measure before optimising, and change one thing at a time
- no allocation, locks or system calls on the hot path
- prices and quantities are integers
- every number in the README comes from a file in `results/`

Still open:
- The latency numbers are from an Apple M1, where the timer ticks every 41.7 ns and
  threads can't be pinned. They should be measured again on a Linux x86 machine
  (`tools/reproduce.sh` pins the threads there).
- `tools/reproduce.sh` has not been run from a fresh clone yet.

## 0. Setup

CMake, C++14, GoogleTest, warnings as errors. Four builds: Debug, Release,
ASan + UBSan and TSan. CI runs all four with clang and GCC on Linux, plus two
minutes of libFuzzer on the parser. Local results: `results/tests.md`.

## 1. The data

`day_summary` goes through one day of ITCH and counts the messages by type. It also
gets the numbers that size everything else: how many stocks, the peak number of live
orders, the range of the order reference numbers, and the price range of each stock.

Checked by running it twice and by the first message being a System Event.
Results: `results/day_summary.md`. The download is described in
[data/README.md](../data/README.md).

## 2. Parser

Decodes the messages the books, the session and the simulator need, and skips the
rest by their length. Fields are read straight from the buffer.

Checked with unit tests on hand-built bytes, by cutting a valid stream at every
length, and by fuzzing under ASan and UBSan. The counts by type match stage 1.
Results: `results/parser.md`, `results/fuzz.md`.

## 3. Reference book

A slow book made of `unordered_map`, `map` and `list`. After every message of the day
it checks that no level is empty, that level totals match their orders, and that the
best bid is below the best ask during market hours. The exceptions to the last one are
listed and explained in `results/reference_book.md`.

## 4. Fast book

Same answers, but with preallocated orders and levels. Two ways to look up an order
(hash table, flat array) and two ways to store price levels (sorted vector, array of
ticks) were built and timed. The flat array with the sorted vector was kept.

Checked against the reference book after every message of the day
(`results/book_diff.md`). Timings of all versions, and of my earlier order book, are
in `results/book.md`.

## 5. Signals

Best bid and ask, mid-price and order-flow imbalance (OFI) for every stock, updated in
constant time. The C++ values are compared with the Python code of the order-flow
study on one hour of AAPL, and the mid-price is regressed on OFI for five stocks.
Results: `results/ofi_check.md`.

## 6. Strategy

Avellaneda-Stoikov market making on four stocks. Volatility and the fill rate are
estimated from the same day (`results/calibration.md`). There is an option to shift the
quotes with the OFI signal. The formulas are tested against numbers worked out by hand.

## 7. Risk checks

Limits on order size, position, price, open orders and message rate, and a kill switch
based on a loss budget. Nothing else can send an order. Every rule is tested at its
limit and just past it. Cost of the checks: `results/risk.md`.

## 8. Exchange simulator

Fills the strategy's orders against the replayed market with exact queue positions and
a configurable latency. Tested with small hand-made scenarios. Two runs of the whole
day write the same log (`results/strategy.md`).

## 9. Threads

The trading path runs on one thread. The log can go to a second thread through a
single-producer single-consumer queue, and the output is the same either way.
TSan is clean, and a build with a counting `operator new` shows no allocation during
the day. Results: `results/queues.md`, `results/allocations.md`.

## 10. Latency

A timestamp after every stage, collected in histograms. Median, 99%, 99.9% and max per
stage and end to end are in `results/latency.md`.

## 11. Results

P&L, fills and inventory with and without the kill switch, with and without the OFI
shift, and for several latencies: `results/strategy.md`. `tools/reproduce.sh` makes
every results file again.

## Extra: the feed over UDP

`tools/network_demo.sh` sends the first 10 million messages as MoldUDP64 packets over
localhost, drops some on purpose, and checks that the receiver gets everything back.
It's unicast, a real feed would be multicast. Results: `results/network.md`.

## Sources

- [Nasdaq TotalView-ITCH 5.0 specification](https://nasdaqtrader.com/content/technicalsupport/specifications/dataproducts/NQTVITCHspecification.pdf)
- [Nasdaq's sample ITCH files](https://emi.nasdaq.com/ITCH/Nasdaq%20ITCH/)
- [Jane Street, "How to Build an Exchange"](https://blog.janestreet.com/how-to-build-an-exchange/) (Brian Nigito)
- [Signals and Threads, "Multicast and the Markets"](https://signalsandthreads.com/multicast-and-the-markets) (Brian Nigito)
- [Signals and Threads, "State Machine Replication, and Why You Should Care"](https://signalsandthreads.com/state-machine-replication-and-why-you-should-care/) (Doug Patti)
- [Carl Cook (Optiver), "When a Microsecond Is an Eternity: High Performance Trading Systems in C++", CppCon 2017](https://isocpp.org/blog/2018/09/cppcon-2017-when-a-microsecond-is-an-eternity-high-performance-trading-syst)
- Cont, Kukanov & Stoikov (2014), "The Price Impact of Order Book Events",
  *Journal of Financial Econometrics*.
- Avellaneda & Stoikov (2008), "High-frequency trading in a limit order book",
  *Quantitative Finance*.
