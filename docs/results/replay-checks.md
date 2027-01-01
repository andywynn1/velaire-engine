# Replay checks

Made by `bash scripts/replay_bench.sh 4298bb3`. Don't edit it by hand.
Half of the runs are at or below p50, and 99 of 100 are at or below p99.

One check is everything the server's C++ does with a posted game: build the chart, check it, read
the replay file, check that they fit, play every key and work out the score. The website around it
(the network, the database) is not in here. One thread, 100 different games of each size.

- Date: 2027-01-01T09:27:07Z
- Computer: Apple M2 Pro, Darwin arm64
- Commit: 4298bb3 in the private game repo, plus the random games and the faster hash. The engine code is the same here.
- "Before" is the engine of that commit without those changes (3da3191 here), timed in the same run

## Native C++, before

**2000 notes, 4000 key events, 40070 bytes: 4290 checks a second**

| Measurement (us) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| The whole check | 232.6 | 239.0 | 408.2 | 10000 |
| Part of it: reading the file | 12.0 | 12.7 | 18.2 | 10000 |
| Part of it: the chart's hash | 82.5 | 85.9 | 88.9 | 10000 |

<!-- 8129270358, the same in every build -->

**850 notes, 1700 key events, 17070 bytes: 10066 checks a second**

| Measurement (us) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| The whole check | 99.2 | 103.3 | 246.2 | 10000 |
| Part of it: reading the file | 5.2 | 5.6 | 2192.2 | 10000 |
| Part of it: the chart's hash | 35.1 | 35.3 | 85.1 | 10000 |

<!-- 8100498606, the same in every build -->

## WASM in Node, before

**2000 notes, 4000 key events, 40070 bytes: 3661 checks a second**

| Measurement (us) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| The whole check | 271.5 | 286.9 | 4108.6 | 10000 |
| Part of it: reading the file | 18.0 | 18.5 | 27.8 | 10000 |
| Part of it: the chart's hash | 81.8 | 85.0 | 147.8 | 10000 |

<!-- 8129270358, the same in every build -->

**850 notes, 1700 key events, 17070 bytes: 8602 checks a second**

| Measurement (us) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| The whole check | 116.1 | 120.7 | 240.6 | 10000 |
| Part of it: reading the file | 7.4 | 7.7 | 70.6 | 10000 |
| Part of it: the chart's hash | 34.8 | 36.8 | 100.4 | 10000 |

<!-- 8100498606, the same in every build -->


## Native C++, now

**2000 notes, 4000 key events, 40070 bytes: 5781 checks a second**

| Measurement (us) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| The whole check | 172.4 | 180.4 | 304.3 | 10000 |
| Part of it: reading the file | 9.5 | 10.0 | 21.5 | 10000 |
| Part of it: the chart's hash | 25.5 | 25.7 | 40.8 | 10000 |

<!-- 8129270358, the same in every build -->

**850 notes, 1700 key events, 17070 bytes: 13565 checks a second**

| Measurement (us) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| The whole check | 73.2 | 101.8 | 142.7 | 10000 |
| Part of it: reading the file | 4.0 | 4.3 | 6.2 | 10000 |
| Part of it: the chart's hash | 10.7 | 10.8 | 49.0 | 10000 |

<!-- 8100498606, the same in every build -->

## WASM in Node, now

**2000 notes, 4000 key events, 40070 bytes: 4707 checks a second**

| Measurement (us) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| The whole check | 210.4 | 228.2 | 6594.3 | 10000 |
| Part of it: reading the file | 13.8 | 14.3 | 161.4 | 10000 |
| Part of it: the chart's hash | 25.7 | 25.9 | 118.5 | 10000 |

<!-- 8129270358, the same in every build -->

**850 notes, 1700 key events, 17070 bytes: 11098 checks a second**

| Measurement (us) | p50 | p99 | max | samples |
| --- | --- | --- | --- | --- |
| The whole check | 89.4 | 101.3 | 247.0 | 10000 |
| Part of it: reading the file | 6.0 | 6.2 | 209.3 | 10000 |
| Part of it: the chart's hash | 10.8 | 11.0 | 17.8 | 10000 |

<!-- 8100498606, the same in every build -->

