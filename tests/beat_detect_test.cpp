#include "velaire/beat_detect.hpp"

#include <gtest/gtest.h>

#include <vector>

using velaire::find_bpm;
using velaire::grid_score;
using velaire::match_at;
using velaire::steps_per_beat;

// 30 seconds of strengths with one hit on every beat. Like in a real song, a hit
// spills into the steps next to it. The first beat is at step `first`.
std::vector<float> make_beats(double bpm, float strength, double first = 0.0) {
  std::vector<float> strengths(3'000, 0.0f);
  for (int beat = 0; first + beat * steps_per_beat(bpm) < 2'999; ++beat) {
    const int t = static_cast<int>(first + beat * steps_per_beat(bpm) + 0.5);
    strengths[t] = strength;
    if (t > 0) strengths[t - 1] = strength / 2;
    if (t < 2'999) strengths[t + 1] = strength / 2;
  }
  return strengths;
}

// match_at.

TEST(MatchAt, IsTheAverageOfTheProducts) {
  // Shift 1 pairs up 1*2, 2*3 and 3*4. The average of 2, 6 and 12 is 20 / 3.
  const std::vector<float> strengths{1.0f, 2.0f, 3.0f, 4.0f};
  EXPECT_FLOAT_EQ(match_at(strengths, 1), 20.0f / 3.0f);
}

TEST(MatchAt, HighWhenHitsLandOnHits) {
  const std::vector<float> hits{1, 0, 0, 1, 0, 0, 1, 0, 0};
  EXPECT_FLOAT_EQ(match_at(hits, 1), 0.0f);
  EXPECT_FLOAT_EQ(match_at(hits, 2), 0.0f);
  EXPECT_GT(match_at(hits, 3), 0.3f);
}

TEST(MatchAt, ShiftPastTheEndIsZero) {
  const std::vector<float> strengths{1.0f, 1.0f};
  EXPECT_FLOAT_EQ(match_at(strengths, 2), 0.0f);
  EXPECT_FLOAT_EQ(match_at(strengths, 5), 0.0f);
}

// find_bpm.

TEST(FindBpm, SteadyBeats) {
  for (double bpm : {80.0, 100.0, 126.0, 150.0, 174.0}) {
    EXPECT_NEAR(find_bpm(make_beats(bpm, 10.0f)), bpm, 0.5);
  }
}

TEST(FindBpm, SilenceHasNoBpm) {
  EXPECT_EQ(find_bpm(std::vector<float>(3'000, 0.0f)), 0.0);
  EXPECT_EQ(find_bpm({}), 0.0);
}

// A quiet hi-hat halfway between two loud beats, like in many real songs.
TEST(FindBpm, QuietHitsBetweenBeatsDoNotDoubleIt) {
  std::vector<float> strengths = make_beats(120.0, 10.0f);
  for (std::size_t t = 25; t < strengths.size(); t += 50) strengths[t] = 4.0f;
  EXPECT_NEAR(find_bpm(strengths), 120.0, 0.5);
}

// grid_score.

TEST(GridScore, IsTheAverageHitOnTheBeats) {
  // 120 BPM is a beat every 50 steps, so the beats are at 10, 60, 110 and 160.
  std::vector<float> hits(200, 0.0f);
  hits[10] = 4.0f;
  hits[60] = 8.0f;
  EXPECT_DOUBLE_EQ(grid_score(hits, 120.0, 10.0), 3.0);  // (4 + 8 + 0 + 0) / 4
  EXPECT_DOUBLE_EQ(grid_score(hits, 120.0, 30.0), 0.0);
}

TEST(GridScore, NoBeatsIsZero) {
  EXPECT_DOUBLE_EQ(grid_score({}, 120.0, 0.0), 0.0);
  EXPECT_DOUBLE_EQ(grid_score({1.0f, 1.0f}, 120.0, 10.0), 0.0);
}

TEST(GridScore, StopsAtTheEndOfTheStretch) {
  std::vector<float> hits(200, 0.0f);
  hits[10] = 4.0f;
  hits[60] = 8.0f;
  EXPECT_DOUBLE_EQ(grid_score(hits, 120.0, 10.0, 100.0), 6.0);  // only the beats at 10 and 60
}
