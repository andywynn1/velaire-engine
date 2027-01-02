# WebAssembly

**Job:** run the same C++ in the browser and on the server.

**Code:** [`wasm/`](../../wasm/) · [`CMakeLists.txt`](../../CMakeLists.txt)

Only numbers and memory addresses cross between JavaScript and C++. The files in `wasm/` are
that border, and they hold no game rules.

## One file for each place

| File | Where it runs | What it does |
| --- | --- | --- |
| `velaire.wasm` | The page | Clock, judging, score, replays |
| `velaire_player_shared.wasm` | The page and the audio thread, on the same memory | Song, mixer, ring buffer |
| `velaire_player.wasm` | The audio thread | Backup for pages that can't share memory |
| `velaire_beat_threads.wasm` | A worker and its helpers, on the same memory | Beats and hits, on several cores |
| `velaire_beat.wasm` | A worker | Levels for the lights, and the backup for beats and hits |
| `velaire_verify.wasm` | The server | Checks a replay and works out its score |
| Native build | Your computer | Tests and benchmarks |

## Shared memory

The page and the audio thread each run their own copy of `velaire_player_shared.wasm` on one
shared memory. The page loads the song into it before the audio thread starts.

- The audio thread has its own stack inside that memory. Two threads on one stack would
  overwrite each other.
- Every song gets new memory, because the audio thread of the last song may still be reading.
- Browsers only allow this on cross-origin isolated pages, so the site has to send the COOP and
  COEP headers. Without them, commands go as normal messages to the same mixer.

[Back to the engine overview](README.md)
