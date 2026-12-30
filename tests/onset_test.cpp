#include "velaire/onset.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <vector>

using velaire::onset_strength;
using velaire::pick_onsets;
using velaire::total_rise;

constexpr int kRate = 48'000;

// Adds a short drum-like hit that starts at `start` and fades out in about 50 ms.
void add_hit(std::vector<float>& song, int start) {
  for (int i = 0; i < 4'800 && start + i < static_cast<int>(song.size()); ++i) {
    song[start + i] += static_cast<float>(0.8 * std::exp(-i / 800.0) * std::sin(i * 0.05));
  }
}

// total_rise.

TEST(TotalRise, AddsUpOnlyWhatGotLouder) {
  EXPECT_FLOAT_EQ(total_rise({1.0f, 5.0f, 2.0f}, {4.0f, 1.0f, 2.5f}), 3.5f);  // 3 + 0 + 0.5
}

TEST(TotalRise, NothingChangedIsZero) {
  EXPECT_FLOAT_EQ(total_rise({1.0f, 2.0f}, {1.0f, 2.0f}), 0.0f);
}

// pick_onsets. Mostly small numbers, with peaks put in by hand.

TEST(PickOnsets, FindsThePeaks) {
  std::vector<float> strengths(100, 1.0f);
  strengths[20] = 9.0f;
  strengths[60] = 7.0f;
  std::vector<int> expected{20, 60};
  EXPECT_EQ(pick_onsets(strengths), expected);
}

TEST(PickOnsets, SmallBumpsDoNotCount) {
  std::vector<float> strengths(100, 1.0f);
  strengths[20] = 1.2f;
  std::vector<int> onsets = pick_onsets(strengths);
  EXPECT_TRUE(onsets.empty());
}

TEST(PickOnsets, OnlyTheBiggestOfCloseNeighbors) {
  std::vector<float> strengths(100, 1.0f);
  strengths[20] = 6.0f;
  strengths[22] = 9.0f;
  std::vector<int> expected{22};
  EXPECT_EQ(pick_onsets(strengths), expected);
}

TEST(PickOnsets, ATieGoesToTheFirst) {
  std::vector<float> strengths(100, 1.0f);
  strengths[20] = 9.0f;
  strengths[21] = 9.0f;
  std::vector<int> expected{20};
  EXPECT_EQ(pick_onsets(strengths), expected);
}

TEST(PickOnsets, WorksAtBothEnds) {
  std::vector<float> strengths(100, 1.0f);
  strengths[0] = 9.0f;
  strengths[99] = 9.0f;
  std::vector<int> expected{0, 99};
  EXPECT_EQ(pick_onsets(strengths), expected);
}

TEST(PickOnsets, SilenceAndNothingHaveNone) {
  std::vector<float> silence(100, 0.0f);
  EXPECT_TRUE(pick_onsets(silence).empty());
  EXPECT_TRUE(pick_onsets({}).empty());
}

// The whole thing, on a made-up song.
TEST(Onsets, FindsEveryHitInASong) {
  std::vector<float> song(3 * kRate, 0.0f);
  add_hit(song, kRate / 2);
  add_hit(song, kRate * 6 / 5);
  add_hit(song, kRate * 2);

  std::vector<float> strengths = onset_strength(song, kRate);
  std::vector<int> onsets = pick_onsets(strengths);

  ASSERT_EQ(onsets.size(), 3u);
  EXPECT_NEAR(onsets[0], 50, 2);
  EXPECT_NEAR(onsets[1], 120, 2);
  EXPECT_NEAR(onsets[2], 200, 2);
}

TEST(Onsets, HighSoundsAreNotBass) {
  std::vector<float> song(kRate, 0.0f);
  for (int i = kRate / 2; i < kRate; ++i) song[i] = static_cast<float>(0.5 * std::sin(i * 0.65));  // about 5000 Hz
  const float all = onset_strength(song, kRate)[52];
  const float bass = onset_strength(song, kRate, velaire::kBassHz)[52];
  EXPECT_GT(all, 0.0f);
  EXPECT_LT(bass, all / 10.0f);
}
