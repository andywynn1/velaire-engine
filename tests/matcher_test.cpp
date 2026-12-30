#include "velaire/matcher.hpp"

#include <gtest/gtest.h>

using velaire::Chart;
using velaire::Judgment;
using velaire::NoteMatcher;

// Lane 0 has notes at 1 s, 2 s and 3 s. Lane 2 has one note at 1 s.
const Chart kChart{.notes = {
    {.lane = 0, .time_us = 1'000'000},
    {.lane = 2, .time_us = 1'000'000},
    {.lane = 0, .time_us = 2'000'000},
    {.lane = 0, .time_us = 3'000'000},
}};

// close_late_notes.

TEST(MatcherCloseLate, OneThirtyFiveMsLateIsStillOpen) {
  NoteMatcher matcher(kChart);
  matcher.close_late_notes(0, 1'135'000);
  EXPECT_EQ(matcher.missed_count(), 0);
}
TEST(MatcherCloseLate, PastOneThirtyFiveMsIsMissed) {
  NoteMatcher matcher(kChart);
  matcher.close_late_notes(0, 1'135'001);
  EXPECT_EQ(matcher.missed_count(), 1);
}
TEST(MatcherCloseLate, CanCloseSeveralAtOnce) {
  NoteMatcher matcher(kChart);
  matcher.close_late_notes(0, 2'500'000);
  EXPECT_EQ(matcher.missed_count(), 2);
}
TEST(MatcherCloseLate, StopsAtTheEndOfTheLane) {
  NoteMatcher matcher(kChart);
  matcher.close_late_notes(0, 9'000'000);
  EXPECT_EQ(matcher.missed_count(), 3);
}
TEST(MatcherCloseLate, NeverCountsANoteTwice) {
  NoteMatcher matcher(kChart);
  matcher.close_late_notes(0, 1'500'000);
  matcher.close_late_notes(0, 1'500'000);
  EXPECT_EQ(matcher.missed_count(), 1);
}

// press.

TEST(MatcherPress, OnTimeIsPerfect) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
}
TEST(MatcherPress, EachPressMovesToTheNextNote) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.press(0, 2'030'000), Judgment::Great);
  EXPECT_EQ(matcher.press(0, 3'060'000), Judgment::Good);
  EXPECT_EQ(matcher.missed_count(), 1);  // lane 2's note, never pressed
}
TEST(MatcherPress, LanesDoNotAffectEachOther) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.press(2, 1'000'000), Judgment::Perfect);
}
TEST(MatcherPress, LaneWithNoNotesIsAnEmptyPress) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(1, 1'000'000), std::nullopt);
  EXPECT_EQ(matcher.empty_press_count(), 1);
}
TEST(MatcherPress, OneNoteCannotBeHitTwice) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.press(0, 1'010'000), std::nullopt);
  EXPECT_EQ(matcher.empty_press_count(), 1);
}
TEST(MatcherPress, TooEarlyIsEmptyAndTheNoteStaysOpen) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 864'999), std::nullopt);  // 135.001 ms early
  EXPECT_EQ(matcher.empty_press_count(), 1);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.missed_count(), 0);
}
TEST(MatcherPress, ExactlyOneThirtyFiveMsEarlyIsOk) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 865'000), Judgment::Ok);
  EXPECT_EQ(matcher.press(0, 1'000'000), std::nullopt);  // already used up
}
TEST(MatcherPress, NinetyMsLateIsGood) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'090'000), Judgment::Good);
}
TEST(MatcherPress, OneThirtyFiveMsLateIsOk) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'135'000), Judgment::Ok);
  EXPECT_EQ(matcher.missed_count(), 0);
}
TEST(MatcherPress, PastOneThirtyFiveMsLateIsAMissAndAnEmptyPress) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'135'001), std::nullopt);
  EXPECT_EQ(matcher.missed_count(), 2);  // this note, and lane 2's at the same time
  EXPECT_EQ(matcher.empty_press_count(), 1);
}
TEST(MatcherPress, WhenTwoNotesAreInRangeTheOldestWins) {
  // Two notes 100 ms apart. The press is 60 ms after the first and 40 ms
  // before the second, so the second is closer. The first still gets it.
  const Chart chart{.notes = {
      {.lane = 0, .time_us = 1'000'000},
      {.lane = 0, .time_us = 1'100'000},
  }};
  NoteMatcher matcher(chart);
  EXPECT_EQ(matcher.press(0, 1'060'000), Judgment::Good);
  EXPECT_EQ(matcher.press(0, 1'100'000), Judgment::Perfect);
}

TEST(MatcherPress, ALateOkGoesToTheOldestUnlessTheNextNoteIsCloser) {
  const Chart chart{.notes = {
      {.lane = 0, .time_us = 1'000'000},
      {.lane = 0, .time_us = 1'200'000},
  }};
  NoteMatcher tie(chart);  // 100 ms from both notes: the oldest wins
  EXPECT_EQ(tie.press(0, 1'100'000), Judgment::Ok);
  EXPECT_EQ(tie.missed_count(), 0);

  NoteMatcher closer(chart);  // 101 ms late or 99 ms early: the next one wins
  EXPECT_EQ(closer.press(0, 1'101'000), Judgment::Ok);
  EXPECT_EQ(closer.missed_count(), 1);
}

TEST(MatcherClosedCount, CountsPressedAndMissedNotesPerLane) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.closed_count(0), 0u);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  matcher.close_late_notes(0, 2'500'000);
  EXPECT_EQ(matcher.closed_count(0), 2u);
  EXPECT_EQ(matcher.closed_count(2), 0u);
}

// A skipped note.
// Two notes in lane 0, at 1 s and 1.12 s. The player skips the first one
// and presses exactly on time for the second.
// Check that the press is Perfect and that missed_count() is 1.
TEST(MatcherPress, AMissedNoteDoesNotStealTheNextPress) {
  const Chart chart{.notes = {
      {.lane = 0, .time_us = 1'000'000},
      {.lane = 0, .time_us = 1'120'000},
  }};
  NoteMatcher matcher(chart);
  EXPECT_EQ(matcher.press(0, 1'120'000), Judgment::Perfect);
  EXPECT_EQ(matcher.missed_count(), 1);
}

// A player spams lane 0 of kChart.
// Only the 0.9 s press is close enough to the note at 1 s, and it uses it up.
TEST(MatcherSpam, FivePressesOneNote) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 700'000), std::nullopt);
  EXPECT_EQ(matcher.press(0, 800'000), std::nullopt);
  EXPECT_EQ(matcher.press(0, 900'000), Judgment::Ok);
  EXPECT_EQ(matcher.press(0, 1'000'000), std::nullopt);
  EXPECT_EQ(matcher.press(0, 1'100'000), std::nullopt);
  EXPECT_EQ(matcher.empty_press_count(), 4);
}
