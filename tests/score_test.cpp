#include "velaire/score.hpp"

#include <gtest/gtest.h>

#include "velaire/matcher.hpp"

using velaire::Chart;
using velaire::Judgment;
using velaire::NoteMatcher;
using velaire::points_for;
using velaire::ScoreKeeper;

// points_for.

TEST(ScorePoints, EveryJudgment) {
  EXPECT_EQ(points_for(Judgment::Perfect), 100);
  EXPECT_EQ(points_for(Judgment::Great), 80);
  EXPECT_EQ(points_for(Judgment::Good), 40);
  EXPECT_EQ(points_for(Judgment::Ok), 20);
  EXPECT_EQ(points_for(Judgment::Miss), 0);
}

// The combo half of add.

TEST(ScoreCombo, EveryHitCounts) {
  ScoreKeeper keeper;
  keeper.add(Judgment::Perfect);
  keeper.add(Judgment::Great);
  keeper.add(Judgment::Good);
  keeper.add(Judgment::Ok);
  EXPECT_EQ(keeper.combo(), 4);
  EXPECT_EQ(keeper.max_combo(), 4);
  EXPECT_EQ(keeper.judged_count(), 4);
}
TEST(ScoreCombo, AMissResetsTheComboButNotTheMax) {
  ScoreKeeper keeper;
  keeper.add(Judgment::Perfect);
  keeper.add(Judgment::Perfect);
  keeper.add(Judgment::Miss);
  EXPECT_EQ(keeper.combo(), 0);
  EXPECT_EQ(keeper.max_combo(), 2);

  keeper.add(Judgment::Perfect);  // a shorter run does not beat the max
  EXPECT_EQ(keeper.combo(), 1);
  EXPECT_EQ(keeper.max_combo(), 2);
  EXPECT_EQ(keeper.judged_count(), 4);
}

// score.

TEST(ScoreTotal, NothingJudgedYetIsZero) {
  EXPECT_EQ(ScoreKeeper().score(), 0);
}
TEST(ScoreTotal, AllPerfectIsAMillion) {
  ScoreKeeper keeper;
  for (int i = 1; i <= 100'000; ++i) {
    keeper.add(Judgment::Perfect);
    ASSERT_EQ(keeper.score(), 1'000'000) << "after " << i;
  }
}
TEST(ScoreTotal, OneOfEach) {
  ScoreKeeper keeper;
  keeper.add(Judgment::Perfect);
  keeper.add(Judgment::Great);
  keeper.add(Judgment::Good);
  keeper.add(Judgment::Ok);
  keeper.add(Judgment::Miss);
  EXPECT_EQ(keeper.accuracy(), 480'000);  // 240 points over 5 judgments
  // 80% of that, plus 20% of (100*1 + 80*2 + 40*3 + 20*4) / (100 * (1+2+3+4+5))
  EXPECT_EQ(keeper.score(), 445'333);
}
TEST(ScoreTotal, DropsTheFraction) {
  ScoreKeeper keeper;
  keeper.add(Judgment::Perfect);
  keeper.add(Judgment::Perfect);
  keeper.add(Judgment::Miss);
  EXPECT_EQ(keeper.accuracy(), 666'666);
  EXPECT_EQ(keeper.score(), 633'333);  // 80% of 2/3, plus 20% of (1+2) / (1+2+3)
}

// Every perfect and miss in a row, where "miss" says which ones are missed.
ScoreKeeper play_run(int length, auto miss) {
  ScoreKeeper keeper;
  for (int i = 1; i <= length; ++i) keeper.add(miss(i) ? Judgment::Miss : Judgment::Perfect);
  return keeper;
}
TEST(ScoreTotal, OneMissCostsAboutTheSameAnywhere) {
  EXPECT_EQ(play_run(1000, [](int i) { return i == 501; }).score(), 988'574);
  EXPECT_EQ(play_run(1000, [](int i) { return i == 201; }).score(), 988'574);
  EXPECT_EQ(play_run(1000, [](int i) { return i == 1; }).score(), 998'989);  // no streak to lose yet
}
TEST(ScoreTotal, BreakingTheComboOftenCostsMore) {
  EXPECT_EQ(play_run(1000, [](int i) { return i % 100 == 0; }).score(), 896'155);
  EXPECT_EQ(play_run(1000, [](int i) { return i % 20 == 0; }).score(), 779'989);
  EXPECT_EQ(play_run(1000, [](int i) { return i % 100 == 0; }).accuracy(), 990'000);
}
TEST(ScoreTotal, AllGreatLosesTheSameShareOfBothParts) {
  ScoreKeeper keeper;
  for (int i = 0; i < 1000; ++i) keeper.add(Judgment::Great);
  EXPECT_EQ(keeper.accuracy(), 800'000);
  EXPECT_EQ(keeper.score(), 800'000);
}
TEST(ScoreTotal, ALongGameDoesNotOverflow) {
  ScoreKeeper keeper;
  for (int i = 0; i < 2'000'000; ++i) keeper.add(Judgment::Great);
  EXPECT_EQ(keeper.score(), 800'000);
}
TEST(ScoreTotal, TheLiveScoreClimbsFromZeroToTheFinalScore) {
  ScoreKeeper keeper;
  std::int64_t shown = keeper.score_out_of(1000);
  EXPECT_EQ(shown, 0);
  for (int i = 1; i <= 1000; ++i) {
    keeper.add(i % 70 == 0 ? Judgment::Miss : i % 3 == 0 ? Judgment::Ok : Judgment::Perfect);
    EXPECT_GE(keeper.score_out_of(1000), shown);
    shown = keeper.score_out_of(1000);
  }
  EXPECT_EQ(shown, keeper.score());
}

// the matcher reports every judgment.
// Lane 0 has a tap at 1 s and a hold from 2 s to 3 s.

const Chart kChart{.notes = {
    {.lane = 0, .time_us = 1'000'000},
    {.lane = 0, .time_us = 2'000'000, .duration_us = 1'000'000},
}};

TEST(ScoreMatcher, AFullPerfectGame) {
  NoteMatcher matcher(kChart);
  matcher.press(0, 1'000'000);
  matcher.press(0, 2'000'000);
  matcher.release(0, 3'000'000);
  EXPECT_EQ(matcher.score_keeper().judged_count(), 3);  // tap, head, tail
  EXPECT_EQ(matcher.score_keeper().max_combo(), 3);
  EXPECT_EQ(matcher.score_keeper().score(), 1'000'000);
}
TEST(ScoreMatcher, NothingPressedIsThreeMisses) {
  NoteMatcher matcher(kChart);
  matcher.close_late_notes(0, 9'000'000);
  EXPECT_EQ(matcher.score_keeper().judged_count(), 3);
  EXPECT_EQ(matcher.score_keeper().score(), 0);
}
TEST(ScoreMatcher, AnEmptyPressIsAMissAndBreaksTheCombo) {
  NoteMatcher matcher(kChart);
  matcher.press(0, 1'000'000);
  matcher.press(0, 1'500'000);  // no note is close
  EXPECT_EQ(matcher.score_keeper().judged_count(), 2);
  EXPECT_EQ(matcher.score_keeper().combo(), 0);
  EXPECT_EQ(matcher.score_keeper().score(), 466'666);  // 80% of 1/2, plus 20% of 1 / (1+2)

  matcher.press(1, 1'600'000);  // this lane has no notes at all
  EXPECT_EQ(matcher.score_keeper().judged_count(), 3);
}
TEST(ScoreMatcher, HoldingTooLongIsAMissedTail) {
  NoteMatcher matcher(kChart);
  matcher.press(0, 1'000'000);
  matcher.press(0, 2'000'000);
  matcher.close_late_notes(0, 9'000'000);
  EXPECT_EQ(matcher.score_keeper().judged_count(), 3);
  EXPECT_EQ(matcher.score_keeper().combo(), 0);
  EXPECT_EQ(matcher.score_keeper().max_combo(), 2);
  EXPECT_EQ(matcher.score_keeper().score(), 633'333);
}

// A mixed game.
// Hit the tap at 1 s on time. Press the hold on time at 2 s, but let go far too
// early, at 2.5 s. Then press again at 2.6 s, when no note is close.
// That is Perfect, Perfect, Miss, Miss.
// Check judged_count(), max_combo(), combo() and score().
TEST(ScoreMatcher, ADroppedHoldAndAnEmptyPress) {
  NoteMatcher matcher(kChart);
  EXPECT_EQ(matcher.press(0, 1'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.press(0, 2'000'000), Judgment::Perfect);
  EXPECT_EQ(matcher.release(0, 2'500'000), Judgment::Miss);
  EXPECT_EQ(matcher.press(0, 2'600'000), std::nullopt);

  EXPECT_EQ(matcher.score_keeper().judged_count(), 4);
  EXPECT_EQ(matcher.score_keeper().max_combo(), 2);
  EXPECT_EQ(matcher.score_keeper().combo(), 0);
  EXPECT_EQ(matcher.score_keeper().score(), 460'000);  // 80% of 2/4, plus 20% of 3/10
}
