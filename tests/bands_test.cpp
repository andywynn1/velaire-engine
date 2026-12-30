#include "velaire/bands.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

using velaire::band_levels;
using velaire::BandLevels;
using velaire::kBandStepsPerSecond;
using velaire::to_levels;

constexpr int kRate = 48'000;

// A short sound of one pitch that starts at `start_sec` and fades out in about 60 ms.
void add_sound(std::vector<float>& song, double start_sec, double hz, int rate = kRate) {
  const int start = static_cast<int>(start_sec * rate);
  for (int i = 0; i < rate / 4 && start + i < static_cast<int>(song.size()); ++i) {
    const double sec = static_cast<double>(i) / rate;
    song[start + i] += static_cast<float>(0.5 * std::exp(-sec / 0.02) * std::sin(2 * std::acos(-1.0) * hz * sec));
  }
}

float highest(const std::vector<float>& levels) { return *std::max_element(levels.begin(), levels.end()); }

TEST(BandLevels, EachSoundLightsItsOwnBand) {
  std::vector<float> song(kRate * 4);
  add_sound(song, 1.0, 80.0);
  add_sound(song, 2.0, 800.0);
  add_sound(song, 3.0, 8'000.0);
  const BandLevels levels = band_levels(song, kRate);
  ASSERT_EQ(levels.bass.size(), 4u * kBandStepsPerSecond);
  const auto at = [](const std::vector<float>& band, double sec) {
    return band[static_cast<std::size_t>(std::lround(sec * kBandStepsPerSecond))];
  };
  EXPECT_GT(at(levels.bass, 1.04), 0.8f);
  EXPECT_LT(at(levels.bass, 3.04), 0.1f);
  EXPECT_GT(at(levels.middle, 2.04), 0.8f);
  EXPECT_LT(at(levels.middle, 3.04), 0.1f);
  EXPECT_GT(at(levels.highs, 3.04), 0.8f);
  EXPECT_LT(at(levels.highs, 1.96), 0.1f);
}

TEST(BandLevels, StaysOnTimeAtARateThatDoesNotDivideEvenly) {
  constexpr int rate = 44'117;
  std::vector<float> song(rate * 61);
  add_sound(song, 60.0, 80.0, rate);
  const std::vector<float> bass = band_levels(song, rate).bass;
  const auto peak = std::max_element(bass.begin(), bass.end()) - bass.begin();
  EXPECT_NEAR(static_cast<double>(peak) / kBandStepsPerSecond, 60.0, 0.041);
}

TEST(BandLevels, SilenceStaysDark) {
  const BandLevels levels = band_levels(std::vector<float>(kRate), kRate);
  EXPECT_EQ(highest(levels.bass), 0.0f);
  EXPECT_EQ(highest(levels.highs), 0.0f);
  EXPECT_TRUE(band_levels({}, kRate).bass.empty());
}

TEST(ToLevels, AHitStandsOutFromASteadySound) {
  std::vector<float> loudness(500, 1.0f);
  for (int t = 25; t < 500; t += 25) loudness[t] = 4.0f;
  const std::vector<float> levels = to_levels(loudness);
  EXPECT_FLOAT_EQ(levels[225], 1.0f);
  EXPECT_LT(levels[224], 0.15f);
}

TEST(ToLevels, FallsBackSlowly) {
  std::vector<float> loudness(200, 0.0f);
  for (int t = 100; t < 105; ++t) loudness[t] = 1.0f;
  const std::vector<float> levels = to_levels(loudness);
  for (int t = 105; t < 130; ++t) {
    EXPECT_LT(levels[t], levels[t - 1]);
    EXPECT_GT(levels[t], 0.8f * levels[t - 1]);
  }
}

TEST(ToLevels, OneLoudCrashDoesNotDimTheRest) {
  std::vector<float> loudness(1'000, 0.0f);
  for (int t = 0; t < 1'000; t += 20) loudness[t] = 1.0f;
  loudness[510] = 50.0f;
  EXPECT_GT(to_levels(loudness)[200], 0.9f);
}
