# How it finds the beat

You drop in an MP3. The game needs to know where the beats are before it can make a chart.

```mermaid
flowchart TB
  A["Song samples"] --> B["FFT every 10 ms<br>how loud is each pitch?"]
  B --> C["Onset strength<br>how much new sound came in?"]
  C --> D["Peaks are the hits"]
  C --> E["Compare the song with itself<br>which speeds repeat?"]
  E --> F["Tempo map<br>the best path through all grids"]
  F --> G["Fine fit<br>0.01 BPM and 5 ms"]
  G --> H["Pick the real beat,<br>and say how sure it is"]
  D --> I["Hits and beats,<br>ready for the chart maker"]
  H --> I
```

1. **Split the sound into pitches.** Every 10 ms, an FFT takes 2,048 samples and says how loud each
   pitch is. It works like a prism that splits light into colors.
2. **Listen for new sound.** Compare each pitch with 10 ms earlier, and add up only the rises. A drum
   hit makes a big jump. A long note that fades makes none.
3. **Find the hits.** A moment is a hit when it is a peak and stands out from the half second on each
   side of it.
4. **Find the likely speeds.** Slide a copy of the song over itself, 12 seconds at a time. When the
   copy has moved by exactly one beat, the hits line up. That gives up to 16 speeds.
5. **Walk through the song.** Every speed with every first beat is one grid. The code goes second by
   second and keeps the path that lands on the most hits. Changing grids costs points, so it only
   happens when the music really changes. This is dynamic programming.
6. **Look closer.** Each part is fitted again, with speeds 0.01 BPM apart and first beats 5 ms apart.
7. **Pick the real beat.** So far the grid has a line on every beat and halfway between. Voices,
   chords and bass decide which half is the beat. When every other beat sounds very different, the
   BPM is halved.
8. **Say how sure it is.** Compare the grid with ones that are a bit too slow or too fast. When those
   fit almost as well, the number is low, and the chart maker follows the real sounds instead.

## Does it work?

On 40 songs it had never seen, it got at least 90% of the beats right on 27, and the BPM within 1%
on 32. The answer sheet is [osu!](https://osu.ppy.sh) maps that people timed by hand. The weak spots are songs
that change speed a lot, and calling a song twice or half as fast as a person would.

- [Results and limits](../engine/beat-detection.md#results)
- [All 40 songs](../results/beat-test.md)
- [From beats to a chart](../game/charts.md)
