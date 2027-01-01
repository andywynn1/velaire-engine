#include "velaire/replay.hpp"

#include <gtest/gtest.h>

#include "velaire/matcher.hpp"

using velaire::Chart;
using velaire::GameResult;
using velaire::hash_chart;
using velaire::JudgedNote;
using velaire::Judgment;
using velaire::KeyAction;
using velaire::load_replay;
using velaire::NoteMatcher;
using velaire::play_replay;
using velaire::record_event;
using velaire::Replay;
using velaire::save_replay;

// Lane 0: a tap at 1 s, then a hold from 2 s to 3 s. Lane 1: a tap at 1.2 s.
const Chart kChart{.notes = {
    {.lane = 0, .time_us = 1'000'000},
    {.lane = 1, .time_us = 1'200'000},
    {.lane = 0, .time_us = 2'000'000, .duration_us = 1'000'000},
}};

// Every note hit exactly on time.
Replay perfect_replay() {
  Replay replay;
  replay.chart_hash = hash_chart(kChart);
  replay.audio_offset_us = 12'000;
  replay.input_offset_us = -3'000;
  replay.result = {.score = 1'000'000, .max_combo = 4, .counts = {4, 0, 0, 0, 0}};
  replay.events = {
      {1'000'000, 0, KeyAction::Press},   {1'050'000, 0, KeyAction::Release},
      {1'200'000, 1, KeyAction::Press},   {1'250'000, 1, KeyAction::Release},
      {2'000'000, 0, KeyAction::Press},   {3'000'000, 0, KeyAction::Release},
  };
  return replay;
}

// The matcher closes late notes in every lane.

TEST(ReplayOrder, APressClosesLateNotesInOtherLanes) {
  NoteMatcher matcher(kChart);
  matcher.press(1, 1'200'000);  // lane 0's tap at 1 s ran out at 1.135 s
  EXPECT_EQ(matcher.missed_count(), 1);
  EXPECT_EQ(matcher.score_keeper().combo(), 1);  // the miss came first, then the hit
}
TEST(ReplayOrder, AReleaseClosesLateNotesInOtherLanes) {
  NoteMatcher matcher(kChart);
  matcher.press(0, 1'000'000);
  matcher.release(0, 1'400'000);  // lane 1's tap at 1.2 s ran out at 1.335 s
  EXPECT_EQ(matcher.missed_count(), 1);
}

// hash_chart.

TEST(ReplayHash, TheSameChartGivesTheSameHash) {
  const Chart copy = kChart;
  EXPECT_EQ(hash_chart(copy), hash_chart(kChart));
}
TEST(ReplayHash, AnyChangeGivesADifferentHash) {
  Chart lane = kChart, time = kChart, duration = kChart, shorter = kChart, lanes = kChart;
  lane.notes[0].lane = 2;
  time.notes[0].time_us += 1;
  duration.notes[2].duration_us += 1;
  shorter.notes.pop_back();
  lanes.lane_count = 6;
  for (const Chart& changed : {lane, time, duration, shorter, lanes}) {
    EXPECT_NE(hash_chart(changed), hash_chart(kChart));
  }
}

// record_event.

TEST(ReplayRecord, KeepsEventsInOrder) {
  Replay replay;
  record_event(replay, {1'000, 0, KeyAction::Press});
  record_event(replay, {2'000, 0, KeyAction::Release});
  ASSERT_EQ(replay.events.size(), 2u);
  EXPECT_EQ(replay.events[0].time_us, 1'000);
  EXPECT_EQ(replay.events[1].action, KeyAction::Release);
}
TEST(ReplayRecord, TimeNeverGoesBackwards) {
  Replay replay;
  record_event(replay, {2'000, 0, KeyAction::Press});
  const auto saved = record_event(replay, {1'900, 3, KeyAction::Press});
  EXPECT_EQ(saved.time_us, 2'000);
  EXPECT_EQ(saved.lane, 3);
  ASSERT_EQ(replay.events.size(), 2u);
  EXPECT_EQ(replay.events[1], saved);
}

// play_replay.

TEST(ReplayPlay, APerfectGame) {
  EXPECT_EQ(play_replay(kChart, perfect_replay()), perfect_replay().result);
}
TEST(ReplayPlay, NoEventsMeansEveryNoteIsMissed) {
  Replay replay = perfect_replay();
  replay.events.clear();
  EXPECT_EQ(play_replay(kChart, replay), (GameResult{.score = 0, .counts = {0, 0, 0, 0, 4}}));
}
TEST(ReplayPlay, RefusesAReplayThatDoesNotFit) {
  Replay other_chart = perfect_replay(), other_rules = perfect_replay();
  Replay bad_lane = perfect_replay(), backwards = perfect_replay(), double_press = perfect_replay();
  other_chart.chart_hash += 1;
  other_rules.ruleset_version += 1;
  bad_lane.events[0].lane = 4;
  backwards.events[1].time_us = 0;
  double_press.events[1].action = KeyAction::Press;
  for (const Replay& bad : {other_chart, other_rules, bad_lane, backwards, double_press}) {
    EXPECT_EQ(play_replay(kChart, bad), std::nullopt);
  }
}

// A file can hold any 64-bit time, so far-off ones have to be refused.
TEST(ReplayPlay, RefusesTimesMoreThanADayAway) {
  Replay late = perfect_replay(), early = perfect_replay();
  late.events.back().time_us = velaire::kMaxTimeUs + 1;
  early.events.front().time_us = -velaire::kMaxTimeUs - 1;
  EXPECT_EQ(play_replay(kChart, late), std::nullopt);
  EXPECT_EQ(play_replay(kChart, early), std::nullopt);
}

TEST(ReplayPlay, TheLogHasEveryJudgmentWithItsTiming) {
  using enum JudgedNote::Part;
  Replay replay = perfect_replay();
  replay.events = {
      {500'000, 3, KeyAction::Press},     // no note anywhere near
      {970'000, 0, KeyAction::Press},     // 30 ms early
      {2'060'000, 0, KeyAction::Press},   // 60 ms late, and lane 1's tap ran out before it
      {2'500'000, 0, KeyAction::Release}, // half a second too soon
  };
  replay.events.insert(replay.events.begin() + 2, {980'000, 0, KeyAction::Release});
  std::vector<JudgedNote> log;
  const auto result = play_replay(kChart, replay, &log);
  EXPECT_EQ(log, (std::vector<JudgedNote>{
      {500'000, 3, Empty, Judgment::Miss, std::nullopt},
      {1'000'000, 0, Press, Judgment::Great, -30'000},
      {1'200'000, 1, Press, Judgment::Miss, std::nullopt},
      {2'000'000, 0, Press, Judgment::Good, 60'000},
      {3'000'000, 0, Release, Judgment::Miss, -500'000},
  }));
  EXPECT_EQ(result, play_replay(kChart, replay));  // the log changes nothing
}
TEST(ReplayPlay, AMissedHoldIsInTheLogTwice) {
  Replay replay = perfect_replay();
  replay.events.clear();
  std::vector<JudgedNote> log;
  play_replay(kChart, replay, &log);
  ASSERT_EQ(log.size(), 4u);
  EXPECT_EQ(log[1].time_us, 2'000'000);
  EXPECT_EQ(log[2].time_us, 3'000'000);
}

// save_replay and load_replay.

TEST(ReplayFile, LoadGivesBackWhatWasSaved) {
  EXPECT_EQ(load_replay(save_replay(perfect_replay())), perfect_replay());
}
TEST(ReplayFile, KeepsTimesBeforeTheSongStarts) {
  Replay replay = perfect_replay();
  replay.events[0].time_us = -500'000;
  EXPECT_EQ(load_replay(save_replay(replay)), replay);
}
TEST(ReplayFile, EachEventIsTenBytes) {
  Replay replay = perfect_replay();
  const std::size_t with_six = save_replay(replay).size();
  replay.events.clear();
  EXPECT_EQ(with_six - save_replay(replay).size(), 60u);
}
TEST(ReplayFile, RefusesAFileCutOffAnywhere) {
  const auto bytes = save_replay(perfect_replay());
  for (std::size_t size = 0; size < bytes.size(); ++size) {
    EXPECT_EQ(load_replay({bytes.begin(), bytes.begin() + size}), std::nullopt) << size << " bytes";
  }
}
TEST(ReplayFile, RefusesExtraBytesAndOtherFiles) {
  auto extra = save_replay(perfect_replay());
  extra.push_back(0);
  EXPECT_EQ(load_replay(extra), std::nullopt);

  auto other = save_replay(perfect_replay());
  other[0] = 'X';
  EXPECT_EQ(load_replay(other), std::nullopt);
}
TEST(ReplayFile, RefusesAnActionThatDoesNotExist) {
  auto bytes = save_replay(perfect_replay());
  bytes.back() = 2;  // the last byte is the last event's action
  EXPECT_EQ(load_replay(bytes), std::nullopt);
}

// The frame rate must not change the result.
// The player skips lane 0's tap at 1 s and hits lane 1's tap at 1.2 s. smooth
// gets a frame just before the press. frozen gets no frame until the end.
TEST(ReplayPlay, FramesDoNotChangeTheResult) {
  NoteMatcher smooth(kChart);
  smooth.close_all_late_notes(1'190'000);
  smooth.press(1, 1'200'000);
  smooth.release(1, 1'250'000);
  smooth.close_all_late_notes(9'000'000);

  NoteMatcher frozen(kChart);
  frozen.press(1, 1'200'000);
  frozen.release(1, 1'250'000);
  frozen.close_all_late_notes(9'000'000);

  EXPECT_EQ(smooth.score_keeper().result(), frozen.score_keeper().result());
}
