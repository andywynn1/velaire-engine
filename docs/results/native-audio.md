# Sound without a browser

Made by `bash scripts/native.sh`. Don't edit it by hand.
Half of the runs are at or below p50, and 99 of 100 are at or below p99.

- Computer: Apple M2 Pro, macOS 26.6.2
- "Reported" times come from CoreAudio's own clock and delays. "Heard" times come from the microphone.

## Every buffer size, with no sound

- Speaker: MacBook Pro Speakers, 48000 Hz, 2 channels, buffers from 15 to 4096 frames
- Delay macOS reports for it: 15.83 ms (device 1.46, stream 14.38). Safety offset 1.54 ms, already in the block times.
- An audio unit reports 0.36 ms. Chrome adds that to the delay above.
- malloc counter: works
- "Busy" means every CPU core is at 100% the whole time.

| Buffer (frames) | Computer | Ask to speaker p50 (ms) | p99 | max | Hitsounds | Our code per block, p99 (us) | Blocks | Missed deadlines | Gaps | mallocs |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 16 | quiet | 17.84 | 18.05 | 18.05 | 1000 | 0.7 | 32619 | 1 | 1 | 0 |
| 16 | busy | 17.89 | 18.05 | 19.19 | 1000 | 0.5 | 32987 | 0 | 0 | 0 |
| 32 | quiet | 18.36 | 18.71 | 18.73 | 1000 | 0.8 | 16272 | 0 | 0 | 0 |
| 32 | busy | 18.35 | 18.71 | 18.72 | 1000 | 0.8 | 16329 | 0 | 0 | 0 |
| 64 | quiet | 19.15 | 20.03 | 20.05 | 1000 | 1.0 | 8269 | 0 | 0 | 0 |
| 64 | busy | 19.40 | 20.04 | 20.05 | 1000 | 1.2 | 8127 | 0 | 0 | 0 |
| 128 | quiet | 21.35 | 22.70 | 22.71 | 1000 | 1.8 | 4261 | 0 | 0 | 0 |
| 128 | busy | 21.44 | 22.70 | 22.71 | 1000 | 1.7 | 4049 | 0 | 0 | 0 |
| 256 | quiet | 25.13 | 28.03 | 28.04 | 1000 | 7.2 | 2052 | 0 | 0 | 0 |
| 256 | busy | 26.04 | 28.04 | 28.05 | 1000 | 3.2 | 2232 | 0 | 0 | 0 |

Measured 2027-01-01T09:13:18Z at commit 4298bb3 in the private game repo, plus the native audio code. The engine code is the same here.

## A longer run, with no sound

- Speaker: MacBook Pro Speakers, 48000 Hz, 2 channels, buffers from 15 to 4096 frames
- Delay macOS reports for it: 15.83 ms (device 1.46, stream 14.38). Safety offset 1.54 ms, already in the block times.
- An audio unit reports 0.36 ms. Chrome adds that to the delay above.
- malloc counter: works
- "Busy" means every CPU core is at 100% the whole time.

| Buffer (frames) | Computer | Ask to speaker p50 (ms) | p99 | max | Hitsounds | Our code per block, p99 (us) | Blocks | Missed deadlines | Gaps | mallocs |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 64 | quiet | 19.33 | 20.04 | 20.15 | 10000 | 3.0 | 71610 | 0 | 0 | 0 |
| 64 | busy | 19.41 | 20.04 | 20.05 | 10000 | 1.0 | 70953 | 0 | 0 | 0 |

Measured 2027-01-01T09:18:00Z at commit 4298bb3 in the private game repo, plus the native audio code. The engine code is the same here.

## Real key presses, native

- Speaker: MacBook Pro Speakers, 48000 Hz, 2 channels, buffers from 15 to 4096 frames
- Delay macOS reports for it: 15.83 ms (device 1.46, stream 14.38). Safety offset 1.54 ms, already in the block times.
- Buffer: 64 frames. Missed deadlines: 0. Gaps: 0. mallocs: 0.

| Native (ms) | p50 | p99 | max | presses |
| --- | --- | --- | --- | --- |
| Key press to our code | 2.47 | 8.04 | 9.06 | 100 |
| Our code to speaker | 19.21 | 20.02 | 20.04 | 100 |
| Key press to speaker | 21.88 | 27.59 | 27.92 | 100 |

Measured 2027-01-01T09:31:45Z at commit 4298bb3 in the private game repo, plus the native audio code. The engine code is the same here.

## Checked with the microphone

- Speaker: MacBook Pro Speakers, 48000 Hz, 2 channels, buffers from 15 to 4096 frames
- Delay macOS reports for it: 15.83 ms (device 1.46, stream 14.38). Safety offset 1.54 ms, already in the block times.
- Microphone: MacBook Pro Microphone, 48000 Hz, 1 channels, buffers from 15 to 4096 frames
- Delay macOS reports for it: 29.98 ms (device 0.00, stream 29.98). Safety offset 1.04 ms, already in the block times.
- The microphone's own reported delay is taken off. If that number is wrong, every
  "heard" time is off by the same amount.
- Native buffer: 64 frames
- Native: heard 60 of 60 ticks, typical match 64%

| Native (ms) | p50 | p99 | max | ticks |
| --- | --- | --- | --- | --- |
| Ask to speaker, as reported | 19.46 | 19.99 | 19.99 | 60 |
| Ask to microphone, as heard | 23.78 | 25.71 | 25.71 | 60 |
| Heard minus reported | 3.93 | 5.76 | 5.76 | 60 |


Measured 2027-01-01T09:32:07Z at commit 4298bb3 in the private game repo, plus the native audio code. The engine code is the same here.

