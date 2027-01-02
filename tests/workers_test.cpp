#include "velaire/workers.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

#include "velaire/song_analysis.hpp"

using velaire::analyze_song;
using velaire::SongAnalysis;
using velaire::Workers;

TEST(Workers, DoesEveryJobOnce) {
  for (const int count : {1, 2, 4, 9}) {
    Workers workers(count);
    EXPECT_EQ(workers.count(), count);
    std::vector<int> times_done(1'000);  // no locks: every job has its own place
    workers.for_each(1'000, [&](int, int job) { ++times_done[job]; });
    EXPECT_EQ(times_done, std::vector<int>(1'000, 1)) << count << " workers";
  }
}

TEST(Workers, NoTwoShareAWorkerNumber) {
  Workers workers(4);
  // If two threads had the same number, they would lose each other's counts here.
  std::vector<std::int64_t> done(4);
  workers.for_each(100'000, [&](int worker, int) { ++done[worker]; });
  EXPECT_EQ(done[0] + done[1] + done[2] + done[3], 100'000);
}

TEST(Workers, ManyShortListsInARow) {
  // A thread that misses a list, or does one twice, would hang here or give a wrong sum.
  Workers workers(4);
  std::int64_t sum = 0;
  for (int list = 0; list < 5'000; ++list) {
    const int jobs = list % 7;  // also no jobs, and fewer jobs than threads
    std::vector<int> out(static_cast<std::size_t>(jobs));
    workers.for_each(jobs, [&](int, int job) { out[job] = job + 1; });
    for (const int number : out) sum += number;
  }
  // 1 + 2 + ... + jobs, for jobs from 0 to 6, adds up to 56. 5,000 lists are 714 rounds and 2 more.
  EXPECT_EQ(sum, 714 * 56 + 0 + 1);
}

TEST(Workers, StopsWithoutEverWorking) { Workers workers(8); }

// Drums that change speed halfway, with noise, so that every step of the analysis has work.
std::vector<float> made_up_song() {
  constexpr int kRate = 48'000;
  std::vector<float> samples(40 * kRate);
  std::mt19937 random(7);
  for (float& sample : samples) sample = 0.02f * (static_cast<float>(random() % 2'001) / 1'000 - 1);
  double at = 0.3;
  for (int beat = 0; at < 39.0; ++beat) {
    const double hz = beat % 2 == 0 ? 70.0 : 900.0;
    const std::size_t start = static_cast<std::size_t>(at * kRate);
    for (std::size_t i = 0; i < kRate / 10; ++i) {
      const double seconds = static_cast<double>(i) / kRate;
      samples[start + i] +=
          static_cast<float>(0.6 * std::exp(-40.0 * seconds) * std::sin(6.2831853 * hz * seconds));
    }
    at += at < 20.0 ? 60.0 / 140.0 : 60.0 / 175.0;
  }
  return samples;
}

TEST(Workers, SongAnalysisIsTheSameWithAnyNumberOfThreads) {
  const std::vector<float> samples = made_up_song();
  const SongAnalysis alone = analyze_song(samples, 48'000, 1);
  ASSERT_GE(alone.tempo.size(), 2u);
  ASSERT_GT(alone.hits.size(), 50u);
  for (const int threads : {2, 3, 8}) {
    const SongAnalysis shared = analyze_song(samples, 48'000, threads);
    // Exactly equal, not nearly. Charts are made from these numbers.
    ASSERT_EQ(shared.tempo.size(), alone.tempo.size());
    for (std::size_t i = 0; i < alone.tempo.size(); ++i) {
      EXPECT_EQ(shared.tempo[i].start_us, alone.tempo[i].start_us);
      EXPECT_EQ(shared.tempo[i].bpm, alone.tempo[i].bpm);
      EXPECT_EQ(shared.tempo[i].sure, alone.tempo[i].sure);
    }
    ASSERT_EQ(shared.hits.size(), alone.hits.size());
    for (std::size_t i = 0; i < alone.hits.size(); ++i) {
      EXPECT_EQ(shared.hits[i].time_us, alone.hits[i].time_us);
      EXPECT_EQ(shared.hits[i].strength, alone.hits[i].strength);
      EXPECT_EQ(shared.hits[i].bass, alone.hits[i].bass);
      EXPECT_EQ(shared.hits[i].middle, alone.hits[i].middle);
      EXPECT_EQ(shared.hits[i].highs, alone.hits[i].highs);
    }
  }
}
