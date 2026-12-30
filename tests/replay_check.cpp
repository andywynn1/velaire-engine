// Plays 500 made-up games and turns every result into one number. The same
// source is built for your computer and for WASM. Both compare against
// kExpected, so if either build ever gives a different result, its run fails.
//
// If this fails because you changed the rules on purpose, raise kRulesetVersion
// (or kReplayFormatVersion for the file bytes), then put the new number here.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

#include "velaire/matcher.hpp"
#include "velaire/replay.hpp"

namespace {

constexpr std::uint64_t kExpected = 269244944981416030u;

using namespace velaire;

// mt19937 gives the same numbers everywhere. The standard library's
// distributions don't, so this uses % instead.
std::mt19937 random_source(2026);
std::int64_t random_between(std::int64_t low, std::int64_t high) {
  return low + static_cast<std::int64_t>(random_source() % (high - low + 1));
}

Chart make_chart() {
  Chart chart;
  std::vector<std::int64_t> lane_free_us(chart.lane_count, 0);
  std::int64_t time_us = 1'000'000;
  for (int i = 0; i < 200; ++i) {
    time_us += random_between(0, 200'000);
    const int lane = static_cast<int>(random_between(0, 3));
    if (time_us <= lane_free_us[lane]) continue;
    const std::int64_t duration_us =
        random_between(0, 3) == 0 ? random_between(100'000, 800'000) : 0;
    chart.notes.push_back({.lane = lane, .time_us = time_us, .duration_us = duration_us});
    lane_free_us[lane] = time_us + duration_us;
  }
  return chart;
}

// A sloppy player: skips some notes, is early or late on the rest, and
// sometimes presses for no reason.
std::vector<ReplayEvent> make_events(const Chart& chart) {
  std::vector<ReplayEvent> events;
  for (int lane = 0; lane < chart.lane_count; ++lane) {
    std::int64_t free_us = 0;  // when this lane's key is up again
    for (const Note& note : chart.notes) {
      if (note.lane != lane || random_between(0, 9) == 0) continue;
      const std::int64_t down_us =
          std::max(note.time_us + random_between(-100'000, 100'000), free_us);
      const std::int64_t up_us =
          std::max(down_us + 20'000, note.time_us + note.duration_us + random_between(-220'000, 220'000));
      events.push_back({down_us, lane, KeyAction::Press});
      events.push_back({up_us, lane, KeyAction::Release});
      free_us = up_us + 1;
      if (random_between(0, 19) == 0) {
        events.push_back({free_us, lane, KeyAction::Press});
        events.push_back({free_us + 10'000, lane, KeyAction::Release});
        free_us += 10'001;
      }
    }
  }
  std::stable_sort(events.begin(), events.end(),
                   [](const auto& a, const auto& b) { return a.time_us < b.time_us; });
  return events;
}

// The live game: the same events, with frames closing late notes in between.
GameResult play_live(const Chart& chart, const std::vector<ReplayEvent>& events, Replay& replay) {
  NoteMatcher matcher(chart);
  std::int64_t frame_us = 0;
  const std::int64_t frame_length_us = random_between(4'000, 40'000);
  for (const ReplayEvent& event : events) {
    for (; frame_us < event.time_us; frame_us += frame_length_us) {
      for (int lane = 0; lane < chart.lane_count; ++lane) matcher.close_late_notes(lane, frame_us);
    }
    const ReplayEvent saved = record_event(replay, event);
    if (saved.action == KeyAction::Press) {
      matcher.press(saved.lane, saved.time_us);
    } else {
      matcher.release(saved.lane, saved.time_us);
    }
  }
  matcher.close_all_late_notes(3'600'000'000);
  return matcher.score_keeper().result();
}

}  // namespace

int main() {
  std::uint64_t total = 0;
  for (int game = 1; game <= 500; ++game) {
    const Chart chart = make_chart();
    Replay replay;
    replay.chart_hash = hash_chart(chart);
    replay.result = play_live(chart, make_events(chart), replay);

    const std::vector<std::uint8_t> bytes = save_replay(replay);
    const std::optional<Replay> loaded = load_replay(bytes);
    if (!loaded || *loaded != replay) {
      std::printf("Game %d: the loaded replay is not the one that was saved\n", game);
      return 1;
    }
    if (play_replay(chart, *loaded) != replay.result) {
      std::printf("Game %d: the replay did not give the live game's result\n", game);
      return 1;
    }
    // The bytes hold the chart hash, every event and the result.
    for (std::uint8_t byte : bytes) total = total * 1'000'003 + byte;
  }
  if (total != kExpected) {
    std::printf("Got %lluu, expected %lluu\n", static_cast<unsigned long long>(total),
                static_cast<unsigned long long>(kExpected));
    return 1;
  }
  std::printf("500 replays gave the expected results\n");
}
