// Tools for timing small pieces of the engine. Not part of the game.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace velaire {

// The value that `percent` percent of the samples are at or below.
// percentile(samples, 50) is a typical run, 99 is close to the worst, 100 is the worst.
// samples can be in any order but can't be empty. percent goes from 1 to 100.
std::int64_t percentile(std::vector<std::int64_t> samples, int percent);

// Times `work` many times. Returns how long each run took, in nanoseconds
// (1 us = 1000 ns), in the order they ran.
//
// First it does `warmup` runs that are not kept, because the first runs are slow
// while the computer gets ready. Then it does `runs` runs and keeps each time.
// Every run, warmup too, calls prepare() and then work(). Only work() is timed.
//
// This is a template: Prepare and Work can be any function or lambda. The whole
// body has to be in the header so the compiler can build one copy for each use.
template <typename Prepare, typename Work>
std::vector<std::int64_t> measure(int warmup, int runs, Prepare prepare, Work work) {
  using Clock = std::chrono::steady_clock;  // only moves forward, unlike the wall clock
  std::vector<std::int64_t> samples;
  samples.reserve(runs);
  for (int i = 0; i < warmup + runs; ++i) {
    prepare();
    auto start = Clock::now();
    work();
    auto end = Clock::now();
    if (i >= warmup) {
      samples.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());
    }
  }
  return samples;
}

}  // namespace velaire
