# How it is tested

- **GoogleTest** covers every part. The edges of each judgment window are tested to the
  microsecond.
- **`replay_check.cpp`** plays 500 made-up games and turns every result into one number. The
  native build and the WASM build must both get that number.
- **`alloc_test.cpp`** replaces `new` with a version that counts. It plays a song and checks that
  the player, mixer, ring buffer and matcher asked for no memory.
- **ThreadSanitizer** runs on the ring buffer tests and reports races that a normal run can miss.
- **The FFT** is checked against a slow DFT that is easy to read.

To run the tests, see [getting started](getting-started.md).

## Run ThreadSanitizer yourself

```
cmake -S . -B build-tsan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_FLAGS=-fsanitize=thread
cmake --build build-tsan --parallel --target velaire_tests
ctest --test-dir build-tsan -R "^RingBuffer" --output-on-failure
```

## What the tests can't show

- How the game feels, or how it sounds on real speakers.
- Browsers. These tests cover the C++. The website has its own tests in its own repo.
