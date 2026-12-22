# C++ Trading System, from Market Data to Order

[![CI](https://github.com/venkatanath18/itch-trading-system/actions/workflows/ci.yml/badge.svg)](https://github.com/venkatanath18/itch-trading-system/actions/workflows/ci.yml)

A trading system in C++14 that takes an exchange's raw market data and ends with an
order. It runs on a full day of real Nasdaq data: 268,744,780 TotalView-ITCH 5.0
messages from 30 December 2019. It parses the binary feed, keeps an order book for
every stock, computes an order-flow signal, quotes a market-making strategy, puts
every order through risk checks and a kill switch, and fills the orders in a simulated
exchange that knows the exact queue position. The fast parts are checked against slow
and simple versions, and every stage is timed.

It uses three things from my research:
- The order-flow imbalance (OFI) signal from my order-flow study (`../p1-order-flow`),
  checked against the Python code of that study.
- Avellaneda–Stoikov quotes, the model from my market-making paper.
- A kill switch based on the "only affordable actions" result from my safe
  reinforcement learning research: an order is only allowed if we could still pay for
  its worst case out of the loss budget.

My earlier C++ order book and lock-free MPMC queue are in `bench/legacy/`, and the new
ones are measured against them.

## Results at a glance

All numbers are from one Apple M1 with 8 GB of memory (see each file for the
machine, compiler and flags). The counter on this machine ticks every 41.7 ns,
so the latency percentiles below are coarse; see Limitations.

| | Result | Source |
|---|---|---|
| Feed handler | every message decodes; **8.21 ns per message** (122 million a second), parsing only | [parser.md](results/parser.md) |
| Fast book against the reference book | **0 differences**, compared after each of the 263,241,937 book messages | [book_diff.md](results/book_diff.md) |
| Time per book message, mean | fast **99.7 ns** (median of 3 runs), reference 398.6 ns, my earlier book 500.4 ns | [book.md](results/book.md) |
| OFI against the order-flow study's code | **identical** on all 87,012 AAPL top-of-book changes in the test hour | [ofi_check.md](results/ofi_check.md) |
| OFI explains 10-second mid-price moves | R² **0.81 to 0.88** for AAPL, MSFT, INTC and CSCO (0.43 for AMZN) | [ofi_check.md](results/ofi_check.md) |
| Avellaneda–Stoikov over the day, no kill switch | **−$5,839.74** on 849,413 shares traded | [strategy.md](results/strategy.md) |
| Kill switch (loss limit $500) | fired in **7 of 7** runs, each time between 9:34 and 9:35 | [strategy.md](results/strategy.md) |
| A message that leads to an order, end to end | **333 ns median, 658 ns mean**, from before decoding to the order handed to the exchange | [latency.md](results/latency.md) |
| Memory allocations during the day's run | **0** | [allocations.md](results/allocations.md) |
| Determinism | two runs, and a run with the log on a second thread, write the **same log** (hash `7cb837c2034cdace`) | [strategy.md](results/strategy.md) |
| Tests | 173 tests pass in Debug and Release, 172 under ASan + UBSan and under TSan | [tests.md](results/tests.md) |
| Stretch: the feed over UDP | 10,000,000 messages as MoldUDP64 with 0.1% of packets dropped: all 253 gaps found and filled, the result **identical to the file** | [network.md](results/network.md) |

## Findings

### The data

Details in [day_summary.md](results/day_summary.md).

At the busiest moment, 15:55:58, there were 1,924,078 live orders. Order reference
numbers go from 42 to 308,631,072 but they are not given out in time order: 102.5
million of the 140.3 million new numbers were below an earlier one. So they can't tell
the simulator which order came first, and the book has to number the orders itself.
Most stocks also have "stub quotes" near $0.0001 and $199,999.99, which is why 3% of
new orders are 1,000 or more ticks away from the best price
([reference_book.md](results/reference_book.md)).

### Correctness

The reference book uses standard containers and checks itself after each of the
263,241,937 book messages, with no failures. During market hours the best bid reached
the best ask 33 times: 2 at the opening cross and 31 while a stock was halted. Four
fast books (two ways to look up orders, two ways to store price levels) match the
reference book after every message of the day.

### Speed

Details in [parser.md](results/parser.md), [book.md](results/book.md) and
[latency.md](results/latency.md).

- Decoding takes 8.21 ns a message. With `mmap` it was 70.57 ns, because the 8.25 GB
  file doesn't fit in 8 GB of memory and every page faults, so the system reads the
  file in 256 MB chunks. The branch predictor matters a lot here: the same messages
  take 4.54 ns sorted by type and 8.64 ns shuffled, and the real order (8.41 ns) is
  almost as bad as the shuffled one.
- The book is the slowest stage. These were measured three times each over the whole
  day, the full list is in `book.md`:
  - Looking up orders in a flat array instead of a hash table took the mean from 159.3
    to 99.7 ns. Orders that arrive together have close numbers, so they are close in
    memory too. A hash table that keeps them close (slot = number mod size) got to
    114.7 ns with 40% of the memory. The flat array was kept.
  - Binary search for levels past the 16 best saved 15 ns with the hash table (174.3 to
    159.3 ns), but nothing measurable with the flat array (98.0 against 99.7 ns).
  - A flat array of price ticks around the best price was slower than the sorted
    vector (196.2 ns).
- My earlier book took 500.4 ns a message, 5 times as long. It allocates a `shared_ptr`
  for every order and uses `double` prices as keys.
- The signal, strategy, risk and hand-off stages take about 40 ns each on average, and
  10 to 20 ns of that is reading the timer.

### Trading results

- **OFI works in equities too** ([ofi_check.md](results/ofi_check.md)). Normalised OFI
  explains 81–88% of 10-second mid-price changes for four large stocks. Cont, Kukanov &
  Stoikov report ~65%, and my order-flow study found 53–59% for Bitcoin and Ether. For
  AMZN it's only 43%, where just 52 shares sit at the best prices. It says very little
  about the next interval, same as in crypto: out of sample, R² is below 1% for every
  stock and negative in 5 of the 10 cases.
- **Avellaneda–Stoikov loses money on this day** ([strategy.md](results/strategy.md)).
  It lost $5,839.74 over 849,413 shares, most of it in AAPL, even with parameters
  estimated from the same day. The model assumes that price moves have nothing to do
  with when our orders fill. In the replay they mostly fill when an aggressive order is
  pushing the price through them, so the price keeps going against us right after
  (adverse selection). AAPL has an average spread of 2.9 ticks and the model often
  quotes inside it, so every aggressive order hits us first.
- **Latency costs money.** −$5,839.74 with no latency, −$6,480.32 at 100 µs and
  −$7,589.12 at 1 ms each way. Orders rejected by the exchange went from 1,715 to
  6,429, either because the price had moved through them before they arrived, or because
  the order they were replacing had already filled.
- **The OFI skew helps a little.** −$5,583.49 instead of −$5,839.74 without the kill
  switch.
- **The kill switch** stopped every run that had it within about four minutes of the start
  of quoting, and those days ended between −$969.85 and +$75.90. But the largest drawdown was
  $2,728.04 with a limit of $500, because the switch cancels the orders and keeps the
  position, which still moves with the market. This is different from the safe RL
  setting, where nothing more can be lost after the failure state. To really cap the
  loss, the switch would have to close the position as well.

### The feed over UDP

`tools/network_demo.sh` sends the first 10 million messages over UDP on localhost as
MoldUDP64 packets, which is what Nasdaq uses for ITCH over multicast, and drops 0.1% of
them on purpose ([network.md](results/network.md)). The receiver sees the gaps in the
sequence numbers, keeps the packets that came after, and asks a re-request server for
the missing messages. It found and filled all 253 gaps with 253 requests and ended up
with the same bytes as the file, at 4.0 million messages a second.

Two problems came up on the way. Without pacing, the sender overflowed the receiver's
socket buffer and the kernel dropped thousands more packets. The first receiver then
asked for up to 60,000 messages at once, which caused even more drops, so requests are
now limited to 1,000 messages.

## Design

```
ITCH file ─► Feed handler ─► Order books ─► Signals ─► Strategy ─► Risk checks ─► Exchange simulator
                                                          ▲                                  │
                                                          └──────── acks and fills ◄─────────┘
```

Everything runs on one thread. A sequencer numbers every event (market message, order
reaching the exchange, response reaching the strategy) and handles them in time order,
so a run only depends on the input. The log can go to a second thread through a
single-producer single-consumer queue. Prices and quantities are integers, and all
memory is allocated at the start. Only the risk code can send orders to the exchange,
anything else doesn't compile.

More in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) (design and decisions) and
[docs/PROJECT_FLOW.md](docs/PROJECT_FLOW.md) (build notes, stage by stage).

## Limitations

- **One day of sample data**, a quiet holiday-week day. The strategy's inputs
  (σ, k, the OFI coefficient) are estimated from the same day it trades, so there
  is look-ahead.
- **It's a replay, not live trading.** The market never sees our orders, so there is no
  market impact, nobody reacts to us, and hidden orders ahead of us are not counted.
  There are no fees or rebates either.
- **Latency is measured from memory**, not from the wire: no network card,
  kernel or packet handling (the stretch goal adds a localhost UDP receive
  path, with the kernel's network stack in it).
- **Measured on an Apple M1**, whose counter ticks every 41.7 ns, which can't
  pin threads to cores, and which has less memory than one day of data. The
  final latency numbers should come from a Linux x86 machine with pinned,
  isolated cores, using the same command.

## Reproduce

Needs CMake 3.25 or later, Ninja, a C++14 compiler (Apple clang 17 and GCC 15
tested), Python 3 for the download, and for stage 5 the order-flow study at
`../p1-order-flow` with its environment.

```bash
python3 tools/download_itch.py 12302019   # 3.5 GB download, 8.25 GB decompressed
tools/reproduce.sh 12302019               # every file in results/: builds, then about 50 minutes on an M1
tools/network_demo.sh 12302019            # the stretch goal on its own (reproduce.sh runs it too)
```

## Layout

```
p6-trading-system/
├── docs/        architecture and build notes
├── include/     the system: itch/ book/ signals/ strategy/ risk/ sim/ infra/ net/ common/
├── src/         the programs for each stage (src/apps), and the few .cpp files
├── tests/       unit, randomized, scenario, system and fuzz tests
├── bench/       benchmarks, and the earlier order book and queues (bench/legacy)
├── tools/       download, reproduce, network demo
├── analysis/    the Python cross-check of OFI against the order-flow study
├── data/        market data (not in git; see data/README.md)
└── results/     every number quoted anywhere comes from a file here
```
