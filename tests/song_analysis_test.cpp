#include "velaire/song_analysis.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

using velaire::analyze_song;
using velaire::Hit;
using velaire::SongAnalysis;

namespace {

constexpr int kRate = 48'000;
const double kTurn = 2.0 * std::acos(-1.0);

std::vector<float> silence(double seconds) {
  return std::vector<float>(static_cast<std::size_t>(seconds * kRate), 0.0f);
}

// Adds a short tone that starts at once and dies away, like a drum.
void add_hit(std::vector<float>& song, double at_seconds, double hz, float volume) {
  const std::size_t start = static_cast<std::size_t>(at_seconds * kRate);
  for (std::size_t i = 0; i < kRate / 10 && start + i < song.size(); ++i) {
    const double seconds = static_cast<double>(i) / kRate;
    song[start + i] +=
        volume * static_cast<float>(std::exp(-40.0 * seconds) * std::sin(kTurn * hz * seconds));
  }
}

// How far the closest hit is from a moment, in milliseconds.
double gap_ms(const SongAnalysis& song, double at_seconds) {
  double best = 1e9;
  for (const Hit& hit : song.hits) {
    best =
        std::min(best, std::abs(static_cast<double>(hit.time_us) / 1'000.0 - at_seconds * 1'000.0));
  }
  return best;
}

}  // namespace

TEST(SongAnalysis, SilenceIsEmpty) {
  EXPECT_TRUE(analyze_song(silence(5.0), kRate).hits.empty());
  EXPECT_TRUE(analyze_song(silence(5.0), kRate).tempo.empty());
  EXPECT_TRUE(analyze_song({}, kRate).tempo.empty());
}

TEST(SongAnalysis, FindsTheBeatAndTheHits) {
  std::vector<float> samples = silence(30.0);
  for (double at = 0.25; at < 29.5; at += 0.4) add_hit(samples, at, 80.0, 0.8f);  // 150 BPM
  const SongAnalysis song = analyze_song(samples, kRate);

  ASSERT_EQ(song.tempo.size(), 1u);
  EXPECT_NEAR(song.tempo[0].bpm, 150.0, 0.1);
  EXPECT_NEAR(static_cast<double>(song.tempo[0].start_us) / 1'000.0, 250.0, 20.0);
  for (double at = 0.25; at < 29.5; at += 0.4) EXPECT_LE(gap_ms(song, at), 20.0);
}

TEST(SongAnalysis, TellsLowSoundsFromHighSounds) {
  std::vector<float> samples = silence(20.0);
  for (double at = 0.5; at < 19.5; at += 1.0) {
    add_hit(samples, at, 80.0, 0.8f);
    add_hit(samples, at + 0.5, 8'000.0, 0.3f);
  }
  const SongAnalysis song = analyze_song(samples, kRate);
  int low = 0;
  int high = 0;
  for (const Hit& hit : song.hits) {
    const std::int64_t place = hit.time_us % 1'000'000;
    if (std::abs(place - 500'000) < 30'000) {
      ++low;
      EXPECT_GT(hit.bass, 0.8f);
    } else if (place < 30'000 || place > 970'000) {
      ++high;
      EXPECT_GT(hit.highs, 0.8f);
      EXPECT_LT(hit.bass, 0.2f);
    }
  }
  EXPECT_EQ(low, 19);
  EXPECT_EQ(high, 19);
}

TEST(SongAnalysis, EveryNumberIsFromZeroToOneAndInOrder) {
  std::vector<float> samples = silence(20.0);
  for (int i = 0; i < 60; ++i)
    add_hit(samples, 0.1 + i * 0.3, 60.0 * (1 + i % 40), 0.1f + 0.1f * (i % 7));
  const SongAnalysis song = analyze_song(samples, kRate);
  ASSERT_FALSE(song.hits.empty());
  for (std::size_t i = 0; i < song.hits.size(); ++i) {
    const Hit& hit = song.hits[i];
    if (i > 0) EXPECT_GT(hit.time_us, song.hits[i - 1].time_us);
    for (const float number : {hit.strength, hit.bass, hit.middle, hit.highs}) {
      EXPECT_GE(number, 0.0f);
      EXPECT_LE(number, 1.0f);
    }
  }
}

TEST(SongAnalysis, HitTimesAreFinerThanTheSteps) {
  // Hits 407 ms apart fall between the 10 ms steps, in a different place every time.
  std::vector<float> samples = silence(20.0);
  for (int i = 0; i < 48; ++i) add_hit(samples, 0.3 + i * 0.407, 200.0, 0.8f);
  const SongAnalysis song = analyze_song(samples, kRate);
  std::vector<double> late;
  for (int i = 0; i < 48; ++i) {
    const double at_ms = 300.0 + i * 407.0;
    for (const Hit& hit : song.hits) {
      const double gap = static_cast<double>(hit.time_us) / 1'000.0 - at_ms;
      if (std::abs(gap) < 25.0) late.push_back(gap);
    }
  }
  ASSERT_EQ(late.size(), 48u);
  // Every hit is off by about the same, so the time between two hits is exact.
  const auto [least, most] = std::minmax_element(late.begin(), late.end());
  EXPECT_LT(*most - *least, 6.0);
}
