# Native audio on a Mac

**Job:** play the same mixer without a browser, and measure how long a sound takes.

**Code:** [`native/live_mixer.hpp`](../../native/live_mixer.hpp) · [`native/live_mixer.cpp`](../../native/live_mixer.cpp) · [`native/mac_audio.cpp`](../../native/mac_audio.cpp) · [`native/key_window.mm`](../../native/key_window.mm) · [`native/main.cpp`](../../native/main.cpp) · [`tests/live_mixer_test.cpp`](../../tests/live_mixer_test.cpp)

CoreAudio is the sound system of a Mac. It calls our function once per block, on a thread that it
runs at real-time priority. I use blocks of 64 frames, which is 1.33 ms at 48,000 frames a second.

1. Do every command that is waiting in the [ring buffer](ring-buffer.md).
2. Let the [mixer](player-and-mixer.md) fill the block with the song and the hitsounds.
3. Put left and right next to each other, the way the speaker wants them.
4. Note when each new hitsound reaches the speaker.

The ring buffer and the mixer are the same code as in the browser. `LiveMixer` holds them together
and knows nothing about CoreAudio, so its tests also run on Linux.

## How big a block is

A new sound waits for the next block, so a smaller block means a shorter wait. It also leaves less
time to fill each one. At 16 frames there was 1 missed deadline in the run on a quiet computer. At 32
and 64 frames there were none, also with every CPU core busy.

A smaller block can't remove the delay of the speaker. macOS reports 15.83 ms for the MacBook's own
speakers, and that comes after my code is done.

## How it is measured

- **The key:** macOS puts a time on every key press. The program uses that one, not the time when the
  key reached the code.
- **The speaker:** CoreAudio says when the hardware takes the first frame of a block. I add the delay
  that macOS reports for the speaker.
- **The microphone:** it records 60 ticks and looks for each one in the recording. This is the check on
  what macOS reports.

Both times use the same clock, so one minus the other is the delay. The keyboard's own delay is not in it.

## What it costs

100 real key presses each, on an M2 Pro with the MacBook's own speakers:

| p50 / p99 (ms) | Chrome 159 | Native, 64 frames |
| --- | --- | --- |
| Key press to my code | 3.4 / 9.5 | 2.5 / 8.0 |
| My code to speaker | 31.0 / 33.2 | 19.2 / 20.0 |
| Key press to speaker | 34.3 / 40.9 | 21.9 / 27.6 |

The median is 36% lower. The native run had no missed deadlines, no gaps and no mallocs.

`bash scripts/native.sh` measures it. All the numbers are in [native audio](../results/native-audio.md)
and [numbers from the browser](../results/browser-numbers.md).

## What this doesn't show

- The table has the delays that macOS and Chrome report. The microphone heard all 60 native ticks, a
  median 3.9 ms later than macOS reported. I did not check Chrome with the microphone.
- The game still runs in the browser, so players don't get this latency. This program is for measuring
  and for playing one song file with hitsounds. It has no lanes, judging or scores.
- An earlier key run where no key was pressed had 2 missed deadlines at 64 frames. I don't know why.
- It is one computer and one speaker.

[Back to the engine overview](README.md)
