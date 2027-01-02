# How it is tested

- **GoogleTest** covers every part. The edges of each judgment window are tested to the
  microsecond.
- **`replay_check.cpp`** plays 500 made-up games and turns every result into one number. The
  native build and the WASM build must both get that number.
- **`many_games.cpp`** plays random games in both builds and compares every judgment, combo, score and
  saved file. Every push plays 200,000 new ones.
- **`alloc_test.cpp`** replaces `new` with a version that counts. It plays a song and checks that
  the player, mixer, ring buffer and matcher asked for no memory.
- **The native audio callback** is checked in two ways. The Mac program counts every malloc inside it while
  it runs, and there were none. RealtimeSanitizer in Clang 20 found no malloc or lock in
  `LiveMixer::fill` on Linux, and it did catch a malloc I planted. I only read the few CoreAudio lines
  around it for locks.
- **ThreadSanitizer** runs on the ring buffer tests and on the threads of the song analysis, and reports
  races that a normal run can miss.
- **Song analysis** has to give the same answer with 1, 2, 3 and 8 threads, to the last bit.
- **Both FFTs** are checked against a slow DFT that is easy to read, the fast one with and without
  SIMD.
- **A fuzzer** feeds broken replay files to the replay code, because the server gets those files from
  strangers. AddressSanitizer and UndefinedBehaviorSanitizer stop it at the first bad memory access
  or overflow.

To run the tests, see [getting started](getting-started.md).

## Compare native and WASM yourself

This needs Emscripten.

```
bash scripts/many_games.sh                 one million games
bash scripts/many_games.sh --self-test     changes one judgment in one game, and must find it
```

A game is made from its number alone: the chart, the player and the length of a frame. Some players
land exactly on the edge of a judgment window or 1 microsecond next to it, some hit random keys, and
some charts have overlapping holds or start a day early. Each game is played live with frames, saved,
loaded and played again, so the live game and its replay are compared too. Then everything that
happened becomes one fingerprint, and the script compares the fingerprints of the two builds.

If one differs, the script finds the game and prints the first thing that went another way. To see
that game again, run it alone with its number and `show`.

[The last long run](results/many-games.md) played 10 million games and found no differences.

This shows that the builds agree with each other. It can't show that the rules are right. The
GoogleTest tests do that.

## Run ThreadSanitizer yourself

```
cmake -S . -B build-tsan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_FLAGS=-fsanitize=thread
cmake --build build-tsan --parallel --target velaire_tests
ctest --test-dir build-tsan -R "^(RingBuffer|Workers)" --output-on-failure
```

## Run the fuzzer yourself

```
bash scripts/fuzz.sh
```

It takes normal replays, damages them at random, and keeps the ones that reach new branches in the
code. For each file it also checks that:

- a file that loads saves back to the same bytes
- the score is from 0 to 1,000,000, and every note is judged
- a game with frames between the keys ends like its replay

A file that fails is saved as `crash.bin`. To run it again, use `bash scripts/fuzz.sh crash.bin`.

It found one bug. A chart with a note billions of hours from the song start made a sum too big for
64 bits. `is_valid` refuses times more than a day away now. The game's server already had that limit,
so a stranger could not reach the bug there.

## What the tests can't show

- How the game feels, or how it sounds on real speakers.
- Browsers. These tests cover the C++. The website has its own tests in its own repo.
