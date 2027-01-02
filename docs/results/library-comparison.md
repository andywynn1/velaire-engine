# Our queue and FFT next to known libraries

Made by `bash scripts/compare.sh`. Don't edit it by hand.

- Date: 2027-01-02T11:46:50Z
- Computer: Apple M2 Pro, Darwin arm64, system version 26.6.2
- Compiler: Apple clang version 21.0.0 (clang-2100.3.34.2), with -O3 -DNDEBUG for everything we build
- Commit: 9921bf4 plus uncommitted changes
- Libraries: rigtorp SPSCQueue 2.0.1 (MIT), Boost 1.93.0 (Boost license), PFFFT 1.3.1 (BSD style).
  Apple's vDSP comes with macOS, already built.

## Queues

One thread sends 16 byte messages and one other thread reads and checks them. Both try again right
away when the queue is full or empty. Each number is the median of 21 rounds. Every round times all
the queues in a new random order, with new threads and after a warmup.

macOS does not let a program tie a thread to a core on Apple Silicon. Both threads ask for a fast
core, and macOS picks. Two cores that sit close together talk faster, so rounds differ.

rigtorp's queue remembers the other side's counter, like ours. Boost's reads it on every call. Round
trips are timed one by one, so each one includes reading the clock, about 40 ns on an M2 Pro.

### 64 slots

| Queue | Million messages a second | Slowest to fastest round | Our speed divided by its speed (above 1, we are faster) | Rounds we won |
| --- | --- | --- | --- | --- |
| Velaire | 239.6 | 149.7 to 241.6 | | |
| rigtorp::SPSCQueue | 187.2 | 106.6 to 189.5 | 1.27 (0.82 to 1.85) | 18 of 21 |
| boost::lockfree::spsc_queue | 25.2 | 20.4 to 28.8 | 9.18 (5.79 to 11.83) | 21 of 21 |
| boost::lockfree::spsc_queue, 63 slots | 26.4 | 14.7 to 32.0 | 8.16 (5.46 to 15.69) | 21 of 21 |

| Round trip (ns) | Average, middle round | Slowest to fastest round | p50 | p99 | p99.9 |
| --- | --- | --- | --- | --- | --- |
| Velaire | 207 | 351 to 204 | 167 | 750 | 958 |
| rigtorp::SPSCQueue | 198 | 342 to 194 | 167 | 750 | 958 |
| boost::lockfree::spsc_queue | 234 | 413 to 230 | 208 | 708 | 1167 |
| boost::lockfree::spsc_queue, 63 slots | 241 | 397 to 237 | 208 | 1125 | 1333 |

### 1024 slots

| Queue | Million messages a second | Slowest to fastest round | Our speed divided by its speed (above 1, we are faster) | Rounds we won |
| --- | --- | --- | --- | --- |
| Velaire | 77.5 | 44.0 to 89.0 | | |
| rigtorp::SPSCQueue | 68.3 | 32.1 to 85.3 | 1.01 (0.62 to 2.19) | 11 of 21 |
| boost::lockfree::spsc_queue | 38.8 | 24.3 to 54.7 | 1.77 (1.14 to 3.02) | 21 of 21 |
| boost::lockfree::spsc_queue, 1,023 slots | 54.6 | 34.6 to 69.9 | 1.35 (0.76 to 2.55) | 19 of 21 |

| Round trip (ns) | Average, middle round | Slowest to fastest round | p50 | p99 | p99.9 |
| --- | --- | --- | --- | --- | --- |
| Velaire | 195 | 771 to 191 | 167 | 583 | 625 |
| rigtorp::SPSCQueue | 195 | 319 to 193 | 167 | 542 | 584 |
| boost::lockfree::spsc_queue | 258 | 681 to 254 | 250 | 958 | 1084 |
| boost::lockfree::spsc_queue, 1,023 slots | 252 | 803 to 242 | 209 | 917 | 1709 |

## FFT

2,048 samples in, 1,025 complex numbers out, in order. Every answer is first checked against the slow
and simple `dft`. Each number is the median of 51 rounds of 2,000 FFTs each, in a new random order
every round. vDSP keeps its numbers in another order, so its rows include changing that, except where
the name says otherwise.

| FFT | Microseconds for one | Fastest to slowest round | Our time divided by its time (above 1, it is faster) |
| --- | --- | --- | --- |
| Velaire RealFft | 2.72 | 2.69 to 2.91 | |
| PFFFT | 1.58 | 1.58 to 1.87 | 1.71 |
| Apple vDSP_fft_zrop | 2.28 | 2.25 to 2.50 | 1.19 |
| Apple vDSP_DFT_Execute | 2.26 | 2.22 to 2.46 | 1.21 |
| Apple vDSP_DFT_Execute, without changing the order of the numbers | 0.92 | 0.92 to 1.05 | 2.95 |

