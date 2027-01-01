# Ring buffer latency

Made by `bash scripts/ring_bench.sh`. Don't edit it by hand.
Half of the runs are at or below p50, and 99 of 100 are at or below p99.

- Date: 2027-01-01T03:37:12Z
- Computer: Apple M2 Pro, Darwin arm64
- Commit: c193086 in the private game repo, plus the faster ring buffer and FFT. The engine code is the same here.
- Native C++ with 64 slots and the game's own 16 byte commands. In the browser it runs as WASM, which is not timed here.
- Both threads keep checking for the next command. In the game the audio thread only looks once
  per block, so there a command waits up to 2.67 ms. That wait is not in these numbers.
- Timing nothing: 42 ns at p99. Rows timed one by one include this.

## Lock-free ring buffer

- One way between two threads, about half a round trip: 55 ns
- Speed between two threads: 155.0 million commands per second

| Measurement (ns) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| Push and pop on one thread, average over 1,000 | 7.0 | 40.8 | 1036.9 | 10000 |
| Round trip between two threads, average over 100 | 110.8 | 1382.1 | 18749.6 | 5000 |
| Round trip between two threads, timed one by one | 167.0 | 500.0 | 136958.0 | 200000 |

## First version, which reads both counters every time

- One way between two threads, about half a round trip: 86 ns
- Speed between two threads: 29.1 million commands per second

| Measurement (ns) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| Push and pop on one thread, average over 1,000 | 12.8 | 45.6 | 304.5 | 10000 |
| Round trip between two threads, average over 100 | 171.2 | 697.1 | 2436.7 | 5000 |
| Round trip between two threads, timed one by one | 208.0 | 584.0 | 49917.0 | 200000 |

## Same queue with a mutex

- One way between two threads, about half a round trip: 2611 ns
- Speed between two threads: 2.3 million commands per second

| Measurement (ns) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| Push and pop on one thread, average over 1,000 | 16.4 | 43.1 | 107.2 | 10000 |
| Round trip between two threads, average over 100 | 5221.2 | 43495.4 | 70109.2 | 5000 |
| Round trip between two threads, timed one by one | 3375.0 | 76166.0 | 14898750.0 | 200000 |

