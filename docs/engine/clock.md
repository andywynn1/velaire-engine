# Clock

**Job:** turn the time of a key press into a place in the song.

**Code:** [`include/velaire/clock.hpp`](../../include/velaire/clock.hpp) · [`src/clock.cpp`](../../src/clock.cpp) · [`tests/clock_test.cpp`](../../tests/clock_test.cpp)

The page has a clock and the sound card has another. The browser's `getOutputTimestamp()`
reads both at one moment. That is a `ClockPair`.

```
audio time = pair.audio_us + (page_time - pair.page_us)
song time  = audio time - song_start
```

- The two clocks drift apart by about 0.18 ms per minute on the Mac it was measured on. The page
  takes a fresh pair for every key press, so the error doesn't build up.
- The pair already says what the speakers are playing now, so output latency is counted.
- The player can calibrate two offsets, one for sound and one for keys. The page subtracts
  them before the engine sees a time.

## Example

The audio clock says 10.000 s when the page clock says 52.000 s. The song started at 8.000 s on
the audio clock. You press at 52.013 s on the page clock.

- That is 10.013 s in audio time, and 2.013 s in the song.
- A note at 2.000 s was hit 13 ms late, which is a Perfect.

[Back to the engine overview](README.md)
