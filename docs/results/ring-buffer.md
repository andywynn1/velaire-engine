# Ring buffer latency

Made by `bash scripts/ring_bench.sh`. Don't edit it by hand.
Half of the runs are at or below p50, and 99 of 100 are at or below p99.

- Date: 2026-12-31T02:39:16Z
- Computer: Apple M2 Pro, Darwin arm64
- Commit: 2f7f87d in the private game repo, plus this benchmark. The ring buffer code is the same here.
- Native C++ with 64 slots and the game's own 16 byte commands. In the browser it runs as WASM, which is not timed here.
- Both threads keep checking for the next command. In the game the audio thread only looks once
  per block, so there a command waits up to 2.67 ms. That wait is not in these numbers.
- Timing nothing: 42 ns at p99. Rows timed one by one include this.

## Lock-free ring buffer

- One way between two threads, about half a round trip: 61 ns
- Speed between two threads: 34.5 million commands per second

| Measurement (ns) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| Push and pop on one thread, average over 1,000 | 8.7 | 11.4 | 63.6 | 10000 |
| Round trip between two threads, average over 100 | 122.1 | 485.8 | 1485.4 | 5000 |
| Round trip between two threads, timed one by one | 125.0 | 500.0 | 114000.0 | 200000 |

## Same queue with a mutex

- One way between two threads, about half a round trip: 1860 ns
- Speed between two threads: 4.0 million commands per second

| Measurement (ns) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| Push and pop on one thread, average over 1,000 | 11.2 | 15.0 | 51.0 | 10000 |
| Round trip between two threads, average over 100 | 3720.0 | 13065.4 | 40765.4 | 5000 |
| Round trip between two threads, timed one by one | 2375.0 | 31875.0 | 1139875.0 | 200000 |

