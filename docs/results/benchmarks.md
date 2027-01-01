# Engine benchmarks

Made by `bash scripts/bench.sh`. Don't edit it by hand.
Half of the runs are at or below p50, and 99 of 100 are at or below p99.

- Date: 2027-01-01T03:37:38Z
- Computer: Apple M2 Pro, Darwin arm64
- Commit: c193086 in the private game repo, plus the faster ring buffer and FFT. The engine code is the same here.

## Native C++

- Smallest clock step: 41 ns
- Time limit for one audio callback: 2666.7 us. The p99 callback used 0.0485% of it.
- Judging speed: 38.2 million key events per second
- Final score of the test game: 789170 (native and WASM must match)

| Measurement (us) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| Timing nothing | 0.0000 | 0.0420 | 15.8750 | 60000 |
| Song player only, 128 frames | 0.1250 | 1.2920 | 21.5420 | 60000 |
| Mixer, song only | 0.2080 | 0.3330 | 51.9580 | 60000 |
| Mixer, song and 4 hitsounds | 0.7910 | 0.9580 | 17.6670 | 60000 |
| Mixer, song and 16 hitsounds | 2.3340 | 2.9580 | 25.2500 | 60000 |
| Judging one key event, average over a game | 0.0262 | 0.0406 | 0.0886 | 2000 |
| Slow DFT, 2048 samples | 5375.2080 | 6776.5410 | 6776.5410 | 50 |
| FFT, 2048 samples | 26.7920 | 41.8330 | 166.7910 | 20000 |
| Real FFT without SIMD, 2048 samples | 7.6670 | 19.1250 | 105.3330 | 20000 |
| Real FFT with SIMD, 2048 samples | 2.7500 | 7.6660 | 74.4590 | 20000 |

## WASM, in Node

- Smallest clock step: 42 ns
- Time limit for one audio callback: 2666.7 us. The p99 callback used 0.0250% of it.
- Judging speed: 26.3 million key events per second
- Final score of the test game: 789170 (native and WASM must match)

| Measurement (us) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| Timing nothing | 0.0840 | 0.1670 | 178.7500 | 60000 |
| Song player only, 128 frames | 0.2500 | 0.6660 | 53.8750 | 60000 |
| Mixer, song only | 0.9160 | 1.2920 | 62.6660 | 60000 |
| Mixer, song and 4 hitsounds | 1.3330 | 1.6250 | 54.4160 | 60000 |
| Mixer, song and 16 hitsounds | 3.4580 | 3.6670 | 77.3330 | 60000 |
| Judging one key event, average over a game | 0.0380 | 0.0415 | 0.0437 | 2000 |
| Slow DFT, 2048 samples | 6000.9160 | 6136.2080 | 6136.2080 | 50 |
| FFT, 2048 samples | 74.5410 | 164.4590 | 2461.4590 | 20000 |
| Real FFT without SIMD, 2048 samples | 28.5420 | 31.8750 | 90.7500 | 20000 |
| Real FFT with SIMD, 2048 samples | 3.9170 | 4.6670 | 61.3330 | 20000 |

