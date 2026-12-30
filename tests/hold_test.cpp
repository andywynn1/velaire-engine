#include "velaire/matcher.hpp"

#include <gtest/gtest.h>

using velaire::Chart;
using velaire::judge_release;
using velaire::Judgment;
using velaire::NoteMatcher;

// Lane 0: a hold from 1 s to 2 s, then a tap at 3 s.
const Chart kChart{.notes = {
    {.lane = 0, .time_us = 1'000'000, .duration_us = 1'000'000},
    {.lane = 0, .time_us = 3'000'000},
}};

// judge_release. Every edge, late and early.

TEST(HoldJudgeRelease, LateEdges) {
  EXPECT_EQ(judge_release(2'000'000, 2'000'000), Judgment::Perfect);
  EXPECT_EQ(judge_release(2'000'000, 2'030'000), Judgment::Perfect);
  EXPECT_EQ(judge_release(2'000'000, 2'030'001), Judgment::Great);
  EXPECT_EQ(judge_release(2'000'000, 2'067'500), Judgment::Great);
  EXPECT_EQ(judge_release(2'000'000, 2'067'501), Judgment::Good);
  EXPECT_EQ(judge_release(2'000'000, 2'135'000), Judgment::Good);
  EXPECT_EQ(judge_release(2'000'000, 2'135'001), Judgment::Ok);
  EXPECT_EQ(judge_release(2'000'000, 2'202'500), Judgment::Ok);
  EXPECT_EQ(judge_release(2'000'000, 2'202'501), Judgment::Miss);
}
TEST(HoldJudgeRelease, EarlyEdges) {
  EXPECT_EQ(judge_release(2'000'000, 1'970'000), Judgment::Perfect);
  EXPECT_EQ(judge_release(2'000'000, 1'969'999), Judgment::Great);
  EXPECT_EQ(judge_release(2'000'000, 1'932'500), Judgment::Great);
  EXPECT_EQ(judge_release(2'000'000, 1'932'499), Judgment::Good);
  EXPECT_EQ(judge_release(2'000'000, 1'865'000), Judgment::Good);
  EXPECT_EQ(judge_release(2'000'000, 1'864'999), Judgment::Ok);
  EXPECT_EQ(judge_release(2'000'000, 1'797'500), Judgment::Ok);
  EXPECT_EQ(judge_release(2'000'000, 1'797'499), Judgment::Miss);
}

// Press starts the hold, release ends it.

TEST(HoldRelease, PerfectPressAndPerfectRelease) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.release(0, 2'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.missed_count(), 0);
}
TEST(HoldRelease, LettingGoTooEarlyIsAMiss) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.release(0, 1'500'000), Judgment::Miss);
  EXPECT_EQ(matcher.missed_count(), 0);  // release returned it already
}
TEST(HoldRelease, ADroppedHoldCannotBePickedUpAgain) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.release(0, 1'500'000), Judgment::Miss);
  EXPECT_EQ(matcher.press(0, 1'600'000), std::nullopt);
  EXPECT_EQ(matcher.empty_press_count(), 1);
  EXPECT_EQ(matcher.release(0, 2'000'000), std::nullopt);
}
TEST(HoldRelease, AfterATapThereIsNothingToRelease) {
  const Chart chart{.notes = {{.lane = 0, .time_us = 1'000'000}}};
  NoteMatcher matcher(chart);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.release(0, 1'050'000), std::nullopt);
}
TEST(HoldRelease, TheNextNoteStillWorks) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.release(0, 2'050'000), Judgment::Great);
  EXPECT_EQ(matcher.press(0, 3'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.release(0, 3'050'000), std::nullopt);
}
TEST(HoldRelease, LanesHoldSeparately) {
  const Chart chart{.notes = {
      {.lane = 0, .time_us = 1'000'000, .duration_us = 1'000'000},
      {.lane = 1, .time_us = 1'000'000, .duration_us = 500'000},
  }};
  NoteMatcher matcher(chart);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.press(1, 1'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.release(1, 1'500'000), Judgment::Perfect);
  EXPECT_EQ(matcher.release(0, 2'000'000), Judgment::Perfect);
}

// Misses.

TEST(HoldMiss, AnOkPressStillStartsTheHold) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 900'000), Judgment::Ok);  // 100 ms early
  EXPECT_EQ(matcher.release(0, 2'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.missed_count(), 0);
}
TEST(HoldMiss, SkippingAHoldForACloserNoteMissesHeadAndTail) {
  const Chart chart{.notes = {
      {.lane = 0, .time_us = 1'000'000, .duration_us = 50'000},
      {.lane = 0, .time_us = 1'120'000},
  }};
  NoteMatcher matcher(chart);
  EXPECT_EQ(matcher.press(0, 1'120'000), Judgment::Perfect);
  EXPECT_EQ(matcher.missed_count(), 2);
}
TEST(HoldMiss, NeverPressedCountsHeadAndTail) {
  NoteMatcher matcher(kChart);
  matcher.close_late_notes(0, 1'500'000);
  EXPECT_EQ(matcher.missed_count(), 2);
}
TEST(HoldMiss, HeldTooLongIsAMissedTail) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  matcher.close_late_notes(0, 2'202'500);  // the last moment that counts
  EXPECT_EQ(matcher.missed_count(), 0);
  matcher.close_late_notes(0, 2'202'501);
  EXPECT_EQ(matcher.missed_count(), 1);
  EXPECT_EQ(matcher.release(0, 2'210'000), std::nullopt);
  EXPECT_EQ(matcher.missed_count(), 1);  // not counted twice
}

TEST(HoldMiss, GoodHoldThenAMissedTap) {
  NoteMatcher matcher(kChart);
  // Press the hold on time
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  // Release 40 ms (40,000 us) late: 2,000,000 + 40,000 = 2,040,000
  EXPECT_EQ(matcher.release(0, 2'040'000), Judgment::Great);
  // Never press the tap at 3 s
  matcher.close_late_notes(0, 4'000'000);
  // The release is Great and missed_count() is 1 (for the missed tap)
  EXPECT_EQ(matcher.missed_count(), 1);
}
