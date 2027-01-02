# Beat detection

**Job:** find every beat and every sound start in a finished recording.

**Code:** [`include/velaire/song_analysis.hpp`](../../include/velaire/song_analysis.hpp) · [`src/fft.cpp`](../../src/fft.cpp) · [`src/real_fft.cpp`](../../src/real_fft.cpp) · [`src/onset.cpp`](../../src/onset.cpp) · [`src/beat_detect.cpp`](../../src/beat_detect.cpp) · [`src/tempo_map.cpp`](../../src/tempo_map.cpp) · [`src/song_analysis.cpp`](../../src/song_analysis.cpp) · [`src/workers.cpp`](../../src/workers.cpp)

[How it finds the beat](../walkthroughs/finding-the-beat.md) explains the steps. This page has what
you get back and how good it is.

```cpp
velaire::SongAnalysis song = velaire::analyze_song(samples, 48'000);  // one channel
```

| You get | What is in it |
| --- | --- |
| `song.tempo` | The parts of the song. Each has the time of its first beat, its BPM, and `sure`, from 0 to 1. |
| `song.hits` | Every sound start. Each has its time, its strength, and how much bass, middle and highs came in. |

The same samples always give the same answer.

There are two FFTs. `Fft` is short and easy to read. `RealFft` is the one that runs: it only works
out half of the answer, because sound gives a mirrored one, and it does the math on four numbers
at once (SIMD, NEON on a Mac and SIMD128 in WASM).

| 2,048 samples on an M2 Pro, p50 | Native C++ | WASM in Node |
| --- | --- | --- |
| `Fft` | 26.8 us | 74.5 us |
| `RealFft` without SIMD | 7.7 us | 28.5 us |
| `RealFft` | 2.75 us | 3.9 us |

`bash scripts/bench.sh` measures it. All the numbers are in [benchmarks](../results/benchmarks.md).

Known libraries are still faster. For the same job on an M2 Pro, `RealFft` takes 2.72 us, Apple's vDSP
2.26 us and PFFFT 1.58 us. vDSP only runs on Apple devices. `RealFft` is the same code on a Mac and in
the browser.
[The comparison is here](../results/library-comparison.md).

## Threads

A third argument says how many threads to use:

```cpp
velaire::SongAnalysis song = velaire::analyze_song(samples, 48'000, 8);
```

`Workers` is a small team of threads. It hands out the song in pieces of 2.56 seconds, and then
the tempos to try one by one. Everyone takes the next piece when they are done with the last one,
because a Mac has fast and slow cores and equal shares would make the fast ones wait.

Each piece writes only to its own place, and the results are compared in order afterwards. So the
answer is the same to the last bit with any number of threads. About 2% of the work can't be shared.

In the browser each thread is a worker, and they all share one memory. The game uses one thread
less than there are cores, from 2 to 8. If they can't start, one thread does it all.

| 6 songs on an M2 Pro, 6 fast and 4 slow cores | 1 thread | 4 threads | 8 threads | 10 threads |
| --- | ---: | ---: | ---: | ---: |
| Native C++ | 1,120 ms | 328 ms (3.4x) | 219 ms (5.1x) | 202 ms (5.6x) |
| WASM in Node | 1,544 ms | 430 ms (3.6x) | 281 ms (5.5x) | 272 ms (5.7x) |

After 6 threads the slow cores join in, so each one adds less. Decoding the MP3 and making the
charts are not in these times. [Every song is here](../results/song-analysis.md), and
`bash scripts/analysis_bench.sh a.mp3 b.mp3` measures your own.

## Results

osu! maps timed by people are the answer sheet. The numbers come from songs the code had
never seen: it was finished first, and then ran on them once. The last test was on 40 songs,
packs SM380 and S1908. See [the full list](../results/beat-test.md).

| 40 songs the code had never seen | First version | Now |
| --- | --- | --- |
| Right through the whole song (90% of the beats) | 18 | 27 |
| BPM right (within 1%) | 32 | 32 |
| BPM and beats right (typical gap at most 45 ms) | 27 | 31 |
| Share of all beats right | 61% | 74% |

An earlier test on 20 other unseen songs gave 15 of 20 right through the whole song.

The 13 songs that are not fully right:

- 6 have half or double the BPM. Most of their beats still fall in the right places.
- 4 change speed a lot, and the code only follows part of it.
- 2 have a wrong BPM.
- 1 is half a beat off.

Notes only need a line in the right place, on a beat or halfway between two. Counted that
way, 95% of the music in the 40 songs is right, within 35 ms and after taking out one
constant shift per song. The code also says how sure it is of each part. Above 0.8 the lines
were right 96% of the time, below 0.8 about half of the time.

Some ideas made it worse. They are in [what didn't work](../what-didnt-work.md#beat-detection).

## Known limits

- Songs with many small changes, such as live bands or art pieces, are only partly right.
  Of the 18 unseen maps with more than one speed, 8 are right.
- It can say half or double the BPM a person would write. It never says more than 240 BPM.
- It can be half a beat off, even when the BPM is right.
- Hits come out about 8 ms early for a sound that starts at full volume at once.
- It doesn't know which beat is the first of the bar.
- A few maps are timed wrong. For Efecto the map says 99 BPM, but the hits line up about
  six times better at 98. It still counts as a mistake here.
- The beats sit about 20 ms after the map's beats in most songs. In 3 songs
  where the sound itself was measured, they start within 5 ms.

[Back to the engine overview](README.md)
