# How it is tested

- **GoogleTest** covers every part. The edges of each judgment window are tested to the
  microsecond.
- **`replay_check.cpp`** plays 500 made-up games and turns every result into one number. The
  native build and the WASM build must both get that number.
- **`alloc_test.cpp`** replaces `new` with a version that counts. It plays a song and checks that
  the player, mixer, ring buffer and matcher asked for no memory.
- **ThreadSanitizer** runs on the ring buffer tests and reports races that a normal run can miss.
- **Both FFTs** are checked against a slow DFT that is easy to read, the fast one with and without
  SIMD.
- **A fuzzer** feeds broken replay files to the replay code, because the server gets those files from
  strangers. AddressSanitizer and UndefinedBehaviorSanitizer stop it at the first bad memory access
  or overflow.

To run the tests, see [getting started](getting-started.md).

## Run ThreadSanitizer yourself

```
cmake -S . -B build-tsan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_FLAGS=-fsanitize=thread
cmake --build build-tsan --parallel --target velaire_tests
ctest --test-dir build-tsan -R "^RingBuffer" --output-on-failure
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
