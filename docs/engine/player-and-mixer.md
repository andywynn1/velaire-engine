# Player and mixer

**Job:** fill the next 128 frames of sound, about 375 times a second.

**Code:** [`include/velaire/player.hpp`](../../include/velaire/player.hpp) · [`include/velaire/mixer.hpp`](../../include/velaire/mixer.hpp) · [`src/player.cpp`](../../src/player.cpp) · [`src/mixer.cpp`](../../src/mixer.cpp) · [`tests/mixer_test.cpp`](../../tests/mixer_test.cpp)

The browser asks for 128 frames of sound about 375 times a second. At 48,000 frames a second
that leaves 2.67 ms for each block. A late block is a click in your ears.

1. Do every command that is waiting in the ring buffer.
2. Copy the next 128 frames of the song, times the song volume.
3. Add each hitsound that is playing.
4. Clamp to -1 and 1.

There are 16 voices in a fixed array, so starting a hitsound needs no new memory. When all 16
are busy, the new hitsound is dropped. That way the worst case is known.

This thread never allocates, locks or prints. Each of those can take an unknown amount of time.

## What it costs

The song and 16 hitsounds take 3.8 us at p99, in WASM. The limit is 2,667 us. All the numbers are
in [benchmarks](../results/benchmarks.md).

[Back to the engine overview](README.md)
