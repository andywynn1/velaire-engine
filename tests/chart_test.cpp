#include "velaire/chart.hpp"

#include <gtest/gtest.h>

using velaire::Chart;
using velaire::is_hold;
using velaire::is_valid;
using velaire::Note;

// is_hold.

TEST(ChartIsHold, NoDurationIsATap) {
  EXPECT_FALSE(is_hold(Note{.lane = 0, .time_us = 1'000'000}));
}
TEST(ChartIsHold, AnyDurationIsAHold) {
  EXPECT_TRUE(is_hold(Note{.lane = 0, .time_us = 1'000'000, .duration_us = 1}));
}

// is_valid. Each bad chart breaks exactly one rule.

TEST(ChartIsValid, GoodChart) {
  const Chart chart{.notes = {
      {.lane = 0, .time_us = 1'000'000},
      {.lane = 3, .time_us = 1'000'000},  // same time, other lane: a chord
      {.lane = 1, .time_us = 1'500'000, .duration_us = 400'000},
  }};
  EXPECT_TRUE(is_valid(chart));
}
TEST(ChartIsValid, EmptyChartIsFine) {
  EXPECT_TRUE(is_valid(Chart{}));
}
TEST(ChartIsValid, LaneTooHigh) {
  EXPECT_FALSE(is_valid(Chart{.notes = {{.lane = 4, .time_us = 0}}}));
}
TEST(ChartIsValid, LaneBelowZero) {
  EXPECT_FALSE(is_valid(Chart{.notes = {{.lane = -1, .time_us = 0}}}));
}
TEST(ChartIsValid, LaneLimitComesFromTheChart) {
  EXPECT_TRUE(is_valid(Chart{.lane_count = 7, .notes = {{.lane = 6}}}));
}
TEST(ChartIsValid, NegativeDuration) {
  EXPECT_FALSE(is_valid(
      Chart{.notes = {{.lane = 0, .time_us = 0, .duration_us = -1}}}));
}
TEST(ChartIsValid, OutOfOrder) {
  const Chart chart{.notes = {
      {.lane = 0, .time_us = 1'000'000},
      {.lane = 1, .time_us = 2'000'000},
      {.lane = 2, .time_us = 1'999'999},
  }};
  EXPECT_FALSE(is_valid(chart));
}

// These limits keep the sums of two times inside 64 bits. The fuzzer found the overflow.
TEST(ChartIsValid, TimesEndADayFromTheSongStart) {
  using velaire::kMaxTimeUs;
  EXPECT_TRUE(is_valid(Chart{.notes = {{.time_us = -kMaxTimeUs}, {.time_us = kMaxTimeUs, .duration_us = kMaxTimeUs}}}));
  EXPECT_FALSE(is_valid(Chart{.notes = {{.time_us = -kMaxTimeUs - 1}}}));
  EXPECT_FALSE(is_valid(Chart{.notes = {{.time_us = kMaxTimeUs + 1}}}));
  EXPECT_FALSE(is_valid(Chart{.notes = {{.time_us = 0, .duration_us = kMaxTimeUs + 1}}}));
}
