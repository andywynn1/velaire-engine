# Numbers from the browser

Measured on December 27, 2026 in Chrome 158 on an Apple M2 Pro, in the full game at 48 kHz.
The test pages are part of the website, so you can't run these from this repo. One computer
and one browser is not proof for all of them.

The scoring got a streak bonus after this day, so the judging times are from before that.

## C++ engine or a plain web version

The plain version is a TypeScript copy of the judging rules, plus the browser's own audio
player. Both gave the same score and longest combo in two test games of 4,000 key events.

| | C++ engine | Plain web version |
| --- | --- | --- |
| Judging one key event, p50 | 0.063 us | 0.044 us |
| Hitsound delay, p50 | 30.7 ms | 30.9 ms |
| Hitsound delay, p99 | 33.4 ms | 33.4 ms |
| Loading a 4 minute song | 44 to 54 ms | 0 to 1 ms |
| Audio dropouts, loading or playing | 0 | 0 |

- **The C++ engine is not faster.** Hitsound delay is a tie, and TypeScript judged keys about
  30% faster. Nobody can feel that difference: the browser takes about 3 ms to hand the game a key.
- The C++ time includes one call from JavaScript into WASM for each key, like in the game.
- The engine loads slower because it copies the song into its own memory.
- Hitsound delay uses the browser's own clock report, not a microphone.

## Shared memory or messages

The same C++ mixer, with and without shared memory.

| | Shared memory | Messages |
| --- | --- | --- |
| Hitsound delay, p50 | 30.7 ms | 30.6 ms |
| Loading a 4 minute song | 44 to 54 ms | 108 to 136 ms |
| Dropouts while loading, 3 loads | 0 | 41 |

Shared memory did not make hitsounds faster. It did stop the dropouts while loading, because
the page copies the song now and the audio thread doesn't have to stop.

## Key press to speaker

Measured on January 1, 2027 in Chrome 159 on the same computer, with the MacBook's own speakers and 100
real key presses. Chrome reported a base latency of 5.33 ms and an output latency of 32.00 ms.

| Measurement (ms) | p50 | p99 | max |
| --- | --- | --- | --- |
| Key press to my code | 3.365 | 9.470 | 9.815 |
| My code to speaker | 30.970 | 33.229 | 33.257 |
| Key press to speaker | 34.314 | 40.896 | 41.890 |

These are the times that Chrome reports. I did not check them with a microphone. The same test
[without a browser](../engine/native-audio.md) has a median of 21.9 ms.

## A full song

One 4 minute song with 1,228 key presses.

| Measurement (ms) | p50 | p99 | max |
| --- | --- | --- | --- |
| Key press to judgment | 3.195 | 9.515 | 10.825 |
| Jitter of the clock that key presses are mapped with | 0.002 | 0.008 | 0.014 |
| Time between frames | 8.335 | 33.720 | 34.305 |

- There were no audio dropouts.
- Nearly all of the 3.2 ms is the browser handing the game the key. The keyboard's own delay is not in it.
- This run had slow frames, cause unknown. The next run of the same song, with no keys
  pressed, had a p99 of 9.155 ms. Slow frames don't change the judging.
