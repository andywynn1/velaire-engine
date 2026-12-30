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

The page sends three commands through it: play a hitsound, set the song volume, and set the
hitsound volume. If 64 are already waiting, the new one is dropped, because the audio thread is
stuck by then anyway.

[Back to the engine overview](README.md)
