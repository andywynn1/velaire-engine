# Song analysis on several threads

Made by `bash scripts/analysis_bench.sh`. Don't edit it by hand.

One analysis is everything the C++ does to a song before it gets charts: find every hit and the
whole tempo map. Decoding the MP3 is not in here. Each number is the median of 9 runs.

- Date: 2027-01-02T07:45:11Z
- Computer: Apple M2 Pro, Darwin arm64, 10 cores
- Commit: b2defde plus uncommitted changes

## Native C++

| Song | 1 thread | 2 threads | 4 threads | 6 threads | 8 threads | 10 threads |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Song 1, 1:28 | 118.5 ms | 63.8 ms | 35.5 ms | 24.7 ms | 24.6 ms | 23.4 ms |
| Song 2, 2:20 | 191.6 ms | 101.1 ms | 54.9 ms | 37.4 ms | 39.8 ms | 31.9 ms |
| Song 3, 2:56 | 231.0 ms | 124.6 ms | 67.4 ms | 47.3 ms | 45.1 ms | 41.4 ms |
| Song 4, 2:39 | 217.4 ms | 115.2 ms | 62.7 ms | 44.5 ms | 40.7 ms | 38.8 ms |
| Song 5, 2:38 | 207.7 ms | 111.6 ms | 61.2 ms | 42.6 ms | 39.2 ms | 37.8 ms |
| Song 6, 1:55 | 154.3 ms | 83.7 ms | 46.0 ms | 32.3 ms | 29.9 ms | 28.3 ms |
| **All songs** | 1120.4 ms | 600.0 ms | 327.8 ms | 228.8 ms | 219.2 ms | 201.6 ms |
| **Times as fast** | 1.00x | 1.87x | 3.42x | 4.90x | 5.11x | 5.56x |

The tempo and every hit were the same with every number of threads, to the last bit.

## WASM in Node, with the same engine as Chrome

| Song | 1 thread | 2 threads | 4 threads | 6 threads | 8 threads | 10 threads |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Song 1, 1:28 | 168.9 ms | 88.2 ms | 47.6 ms | 35.1 ms | 31.2 ms | 30.4 ms |
| Song 2, 2:20 | 258.8 ms | 133.1 ms | 71.6 ms | 50.8 ms | 47.1 ms | 50.3 ms |
| Song 3, 2:56 | 319.3 ms | 166.2 ms | 90.8 ms | 63.9 ms | 58.9 ms | 54.8 ms |
| Song 4, 2:39 | 296.3 ms | 151.6 ms | 81.8 ms | 59.2 ms | 54.6 ms | 52.1 ms |
| Song 5, 2:38 | 286.7 ms | 145.5 ms | 78.1 ms | 55.5 ms | 50.1 ms | 47.0 ms |
| Song 6, 1:55 | 214.0 ms | 111.5 ms | 59.9 ms | 42.7 ms | 39.4 ms | 37.0 ms |
| **All songs** | 1544.0 ms | 796.1 ms | 429.8 ms | 307.2 ms | 281.4 ms | 271.6 ms |
| **Times as fast** | 1.00x | 1.94x | 3.59x | 5.03x | 5.49x | 5.68x |

The tempo and every hit were the same with every number of threads, to the last bit.
