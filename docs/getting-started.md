# Getting started

You need CMake 3.20 or newer and a C++20 compiler. On a Mac, `brew install cmake` and Xcode's
command line tools are enough.

## Build and test

```
git clone https://github.com/andywynn1/velaire-engine.git
cd velaire-engine
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The first run downloads GoogleTest. The engine itself has no dependencies.

## Your first game

```cpp
#include "velaire/matcher.hpp"

// Two notes: a tap at 1 second, and a hold from 2 to 2.5 seconds.
const velaire::Chart chart{.notes = {
    {.lane = 0, .time_us = 1'000'000},
    {.lane = 1, .time_us = 2'000'000, .duration_us = 500'000},
}};

velaire::NoteMatcher game(chart);
game.press(0, 1'012'000);     // 12 ms late: Perfect
game.press(1, 1'970'000);     // 30 ms early: Great
game.release(1, 2'500'000);   // on time: Perfect
game.score_keeper().score();  // 933,333 of 1,000,000
```

Save it as a `.cpp` file with a `main`, link it with the `velaire_engine` library, and add `include/`
to your include path.

## Build the WebAssembly files

This also needs [Emscripten](https://emscripten.org) (`brew install emscripten`).

```
emcmake cmake -S . -B build-wasm -DCMAKE_BUILD_TYPE=Release
cmake --build build-wasm --parallel
ctest --test-dir build-wasm --output-on-failure
```

The files end up in `build-wasm/wasm/`. The [WebAssembly page](engine/webassembly.md) says what each
one is for.

## Run the benchmarks

```
bash scripts/bench.sh
```

This runs the native build and, with Emscripten installed, the WASM build. It overwrites
[results/benchmarks.md](results/benchmarks.md) with numbers from your computer.

## Where things are

| Folder | What is in it |
| --- | --- |
| `include/velaire/` | The headers. Each one explains its rules in comments. |
| `src/` | The code |
| `tests/` | GoogleTest tests, the replay check and the allocation check |
| `bench/` | The benchmarks |
| `wasm/` | The functions that JavaScript can call |
| `scripts/` | Runs the benchmarks, and tests the beat detection on osu! maps |
| `docs/` | You are here |
