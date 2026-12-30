# One key press, start to finish

A note is due at 2.000 seconds, and you press the key 13 ms late. This is everything that happens.

```mermaid
sequenceDiagram
  participant K as Browser
  participant P as Page
  participant E as Engine
  participant R as Ring buffer
  participant A as Audio thread
  K->>P: key down, with a timestamp
  P->>E: page time to song time
  E-->>P: 2.013 s
  P->>E: press lane 0 at 2.013 s
  E->>E: save the event, find the note, judge it, add the score
  E-->>P: Perfect
  P->>R: push "play hitsound"
  A->>R: pop at the start of the next block
  A->>A: mix the hitsound into the song
```

1. **The browser stamps the key.** The stamp says when the key went down, not when the game got
   around to it. If the page is busy and the press arrives late, it is still judged by the stamp.
2. **The [clock](../engine/clock.md) turns that into song time.** The page reads both clocks fresh
   for every press, and takes off your calibration.
3. **The engine saves the event.** That list of events is the [replay](../engine/replays.md).
4. **The [matcher](../engine/judging.md) finds the note.** First it misses every note that ran out
   of time, in all lanes. Then it gives the press to the oldest open note in this lane.
5. **The judge compares the times.** 13 ms is inside the 20 ms window, so it is a Perfect. The
   [score](../engine/score.md) and the combo go up.
6. **The page asks for a hitsound,** if they are turned on. The command goes into the
   [ring buffer](../engine/ring-buffer.md), and the page doesn't wait for an answer.
7. **The audio thread picks it up.** At the start of its next block, it takes the command out and
   [mixes](../engine/player-and-mixer.md) the sound into the song.
8. **The next frame draws the result.** The judging is already done, so a slow frame can't change it.

## How long it takes

Steps 1 to 5 took 3.2 ms at p50 and 9.5 ms at p99, in Chrome on an Apple M2 Pro. Nearly all of
that is the browser handing over the key. The hitsound reaches the speakers about 31 ms after the
page asks for it. See [numbers from the browser](../results/browser-numbers.md).
