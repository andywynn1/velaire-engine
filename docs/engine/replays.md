# Replays

**Job:** save a game so it can be played again with exactly the same result.

**Code:** [`include/velaire/replay.hpp`](../../include/velaire/replay.hpp) · [`src/replay.cpp`](../../src/replay.cpp) · [`tests/replay_test.cpp`](../../tests/replay_test.cpp) · [`tests/replay_check.cpp`](../../tests/replay_check.cpp)

A replay is the list of key events, not a video. Playing them again gives the same score.

| Bytes | What |
| --- | --- |
| 4 | The letters `VRPL` |
| 2 | Version of the file format |
| 4 | Version of the rules |
| 8 | Hash of the chart |
| 8 + 8 | The player's audio and input offsets, for information only |
| 8 + 4 + 20 | Score, longest combo, and the count of each judgment |
| 4 | How many key events follow |
| 10 for each event | Time in microseconds (8), lane (1), press or release (1) |

- All numbers are stored lowest byte first.
- Nothing in the engine reads a clock or a random number, and all game times are whole numbers.
- `load_replay` checks that the file is exactly as long as its event count says before it makes room
  for the events.
- Times more than a day from the song start are refused, so no sum of times can overflow.
- [Random games](../testing.md#compare-native-and-wasm-yourself) check that native C++ and WASM agree
  on every judgment.
- The chart's hash is FNV-1a, which works one byte at a time. Most bytes of a chart are 0, and a run of
  zeros only needs one multiply, so `hash_chart` skips them. The hash is the same as the plain one.
- WASM checks about 11,000 replays of an 850-note game a second, on one thread in Node on an M2 Pro.
  [Replay checks](../results/replay-checks.md) has the rest.
- A [fuzzer](../testing.md#run-the-fuzzer-yourself) feeds it broken files on every push.
- `kRulesetVersion` goes up when the windows, the matching or the score change. The engine only
  has the newest rules, so it refuses older replays.
- The server ignores the score in the file and plays the keys again. That shows the score fits
  the keys. It can't show that a person pressed them.

The hash catches mix-ups between charts. It does not stop someone who forges a chart on purpose.
See [online scores](../game/online.md) for how the server uses replays.

[Back to the engine overview](README.md)
