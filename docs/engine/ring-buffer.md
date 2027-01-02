# Ring buffer

**Job:** get commands from the page to the audio thread without either one waiting.

**Code:** [`include/velaire/ring_buffer.hpp`](../../include/velaire/ring_buffer.hpp) · [`tests/ring_buffer_test.cpp`](../../tests/ring_buffer_test.cpp)

One thread pushes and one other thread pops. Nobody waits: a full or empty buffer returns
false right away.

```mermaid
flowchart LR
  P["Page<br>push"] -->|"1. write the slot"| S["64 slots"]
  P -->|"2. written + 1<br>(release)"| W["written_"]
  W -->|"3. see the new count<br>(acquire)"| A["Audio thread<br>pop"]
  S -->|"4. read the slot"| A
  A -->|"5. read + 1<br>(release)"| R["read_"]
```

- `written_` and `read_` only go up. Each has one owner. Empty is `written == read`, and full
  is `written - read == Capacity`.
- The message is written first, and the count goes up after it with release. The other side
  reads the count with acquire. If it sees the new count, it also sees the whole message.
- The size is a power of two, so `count & (Capacity - 1)` finds the slot.
- `alignas(128)` keeps the counters on different cache lines, so the threads don't slow each
  other down.
- Each side remembers the other side's counter and only reads the real one when the buffer looks
  full or empty. An old number is safe: it can only make the buffer look fuller or emptier than
  it is, and then that side looks again.

The page sends three commands through it: play a hitsound, set the song volume, and set the
hitsound volume. If 64 are already waiting, the new one is dropped, because the audio thread is
stuck by then anyway.

## What it costs

| Native C++ on an M2 Pro, one run | This buffer | First version | With a mutex |
| --- | --- | --- | --- |
| Commands per second | 155.0 million | 29.1 million | 2.3 million |
| One way between two threads | 55 ns | 86 ns | 2,611 ns |

The first version read both counters on every call. Remembering the other side's counter made the
buffer 5.3x faster when both threads run flat out. The time for one command changes more from run
to run: an earlier run of the first version took 61 ns.

Both threads check nonstop in this test. In the game the audio thread looks once per block, so there
a command waits up to 2.67 ms.

`bash scripts/ring_bench.sh` measures it. All the numbers are in
[ring buffer latency](../results/ring-buffer.md).

## Next to known queues

| Million messages a second, M2 Pro | 64 slots, as in the game | 1,024 slots |
| --- | --- | --- |
| This buffer | 239.6 | 77.5 |
| rigtorp's SPSCQueue | 187.2 | 68.3 |
| Boost's spsc_queue, in its faster size (63 and 1,023 slots) | 26.4 | 54.6 |

With 64 slots it is about 8x as fast as Boost's queue, which reads the other side's counter on every
call. rigtorp's queue remembers the counter too. This buffer won 18 of 21 rounds against it with 64
slots, and with 1,024 slots they are level. The time for one round trip is level as well.

These numbers come from a different test than the 155.0 million above: both threads ask macOS for a
fast core here. So compare them only with each other. `bash scripts/compare.sh` measures them, and
[all the numbers are here](../results/library-comparison.md).

[Back to the engine overview](README.md)
