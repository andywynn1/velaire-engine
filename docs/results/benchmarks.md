# Engine benchmarks

Made by `bash scripts/bench.sh`. Don't edit it by hand.
Half of the runs are at or below p50, and 99 of 100 are at or below p99.

- Date: 2026-12-30T08:28:50Z
- Computer: Apple M2 Pro, Darwin arm64
- Commit: 79d933a in the private game repo. The engine code is the same here.

## Native C++

- Smallest clock step: 41 ns
- Time limit for one audio callback: 2666.7 us. The p99 callback used 0.0109% of it.
- Judging speed: 39.1 million key events per second
- Final score of the test game: 789170 (native and WASM must match)

| Measurement (us) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| Timing nothing | 0.0000 | 0.0420 | 9.5000 | 60000 |
| Song player only, 128 frames | 0.1250 | 0.2910 | 15.2920 | 60000 |
| Mixer, song only | 0.1670 | 0.2910 | 20.2090 | 60000 |
| Mixer, song and 4 hitsounds | 0.7500 | 0.9160 | 20.8330 | 60000 |
| Mixer, song and 16 hitsounds | 2.3330 | 2.6250 | 44.5830 | 60000 |
| Judging one key event, average over a game | 0.0256 | 0.0290 | 0.0436 | 2000 |
| Slow DFT, 2048 samples | 5328.4580 | 5454.5000 | 5454.5000 | 50 |
| FFT, 2048 samples | 26.7500 | 30.1670 | 112.0830 | 20000 |

## WASM, in Node

- Smallest clock step: 83 ns
- Time limit for one audio callback: 2666.7 us. The p99 callback used 0.0188% of it.
- Judging speed: 25.7 million key events per second
- Final score of the test game: 789170 (native and WASM must match)

| Measurement (us) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| Timing nothing | 0.1250 | 0.2090 | 844.2500 | 60000 |
| Song player only, 128 frames | 0.2500 | 0.5000 | 32.0420 | 60000 |
| Mixer, song only | 0.9160 | 1.1250 | 86.2920 | 60000 |
| Mixer, song and 4 hitsounds | 1.3330 | 2.2910 | 133.7920 | 60000 |
| Mixer, song and 16 hitsounds | 3.4160 | 3.7910 | 40.2920 | 60000 |
| Judging one key event, average over a game | 0.0389 | 0.0411 | 0.0457 | 2000 |
| Slow DFT, 2048 samples | 6126.7080 | 16826.5840 | 16826.5840 | 50 |
| FFT, 2048 samples | 73.8330 | 78.8750 | 343.1670 | 20000 |

