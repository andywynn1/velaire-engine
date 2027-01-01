// Plays random games and turns everything that happened in each one into a fingerprint.
// The same source is built for your computer and for WASM. scripts/many_games.sh runs
// both on the same games and compares them.
//
//   velaire_many_games 1 1000000            games 1 to 1,000,000, a line for every 1,000
//   velaire_many_games 1 1000 each          a line for every game
//   velaire_many_games 77 1 show            everything that happened in game 77
//   velaire_many_games 1 1000 "" 77         changes one judgment in game 77, to test the script
//
// A game is made from its number alone, so any game can be played again on its own.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <vector>

#include "velaire/matcher.hpp"
#include "velaire/replay.hpp"

namespace {

using namespace velaire;

// Random numbers that are the same on every computer (SplitMix64, a small public one).
// Ask for only one in each statement. In f(random.next(), random.next()) a compiler may
// work out either one first, so GCC and Clang would make different games.
struct Random {
  std::uint64_t state;

  std::uint64_t next() {
    std::uint64_t z = (state += 0x9E3779B97F4A7C15u);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
    return z ^ (z >> 31);
  }
  std::int64_t between(std::int64_t low, std::int64_t high) {
    return low + static_cast<std::int64_t>(next() % static_cast<std::uint64_t>(high - low + 1));
  }
  bool one_in(int n) { return between(1, n) == 1; }
};

// Each step can be undone, so two games that differ in one number never get the same
// fingerprint. Two that differ in more could, with a chance of about 1 in 2^64.
struct Fingerprint {
  std::uint64_t value = 1;

  void add(std::int64_t number) {
    value = (value ^ static_cast<std::uint64_t>(number)) * 0x9E3779B97F4A7C15u;
    value ^= value >> 32;
  }
  void add(const GameResult& result) {
    add(result.score);
    add(result.max_combo);
    for (int count : result.counts) add(count);
  }
  void add(const JudgedNote& judged) {
    add(judged.time_us);
    add(judged.lane);
    add(static_cast<std::int64_t>(judged.part));
    add(static_cast<std::int64_t>(judged.judgment));
    add(judged.late_us.has_value());
    add(judged.late_us.value_or(0));
  }
};

std::int64_t within_a_day(std::int64_t time_us) { return std::clamp(time_us, -kMaxTimeUs, kMaxTimeUs); }

Chart make_chart(Random& random) {
  Chart chart;
  if (random.one_in(4)) chart.lane_count = static_cast<int>(random.between(1, 7));
  // Messy charts have notes on top of each other and holds that overlap. is_valid allows them.
  const bool messy = random.one_in(4);
  const std::int64_t note_count = random.one_in(500) ? random.between(1'000, 5'000) : random.between(0, 200);
  const std::int64_t longest_gap_us = random.between(1'000, 400'000);

  std::int64_t time_us = random.between(-1'000'000, 2'000'000);
  if (random.one_in(50)) time_us = random.one_in(2) ? -kMaxTimeUs : kMaxTimeUs - 5'000'000;

  std::vector<std::int64_t> lane_free_us(chart.lane_count, -kMaxTimeUs - 1);
  for (std::int64_t i = 0; i < note_count; ++i) {
    time_us = within_a_day(time_us + random.between(0, longest_gap_us));
    const int lane = static_cast<int>(random.between(0, chart.lane_count - 1));
    if (!messy && time_us <= lane_free_us[lane]) continue;
    const std::int64_t duration_us = random.one_in(4) ? random.between(1, 800'000) : 0;
    chart.notes.push_back({.lane = lane, .time_us = time_us, .duration_us = duration_us});
    lane_free_us[lane] = time_us + duration_us;
  }
  return chart;
}

// How far off a key is. Some players land exactly on the edge of a judgment window or
// 1 microsecond to either side, where a small difference between builds would show first.
std::int64_t key_error(Random& random, bool edges, std::int64_t spread_us, bool is_release) {
  if (!edges) return random.between(-spread_us, spread_us);
  constexpr std::int64_t kPress[] = {kPerfectWindowUs, kGreatWindowUs, kGoodWindowUs, kOkWindowUs};
  constexpr std::int64_t kRelease[] = {kReleasePerfectWindowUs, kReleaseGreatWindowUs,
                                       kReleaseGoodWindowUs, kReleaseOkWindowUs};
  const std::int64_t window_us = (is_release ? kRelease : kPress)[random.between(0, 3)];
  const std::int64_t edge_us = window_us + random.between(-1, 1);
  return random.one_in(2) ? edge_us : -edge_us;
}

// A player who aims at the notes, skips some, and sometimes presses for no reason.
std::vector<ReplayEvent> play_notes(Random& random, const Chart& chart) {
  const bool edges = random.one_in(3);
  const std::int64_t spread_us = random.between(1'000, 180'000);
  const int skips = static_cast<int>(random.between(2, 200));

  std::vector<ReplayEvent> events;
  std::vector<std::int64_t> free_us(chart.lane_count, -kMaxTimeUs);  // when each key is up again
  const auto press = [&](int lane, std::int64_t down_us, std::int64_t up_us) {
    down_us = std::max(down_us, free_us[lane]);
    up_us = std::max(up_us, down_us + 1);
    events.push_back({within_a_day(down_us), lane, KeyAction::Press});
    events.push_back({within_a_day(up_us), lane, KeyAction::Release});
    free_us[lane] = up_us;
  };
  for (const Note& note : chart.notes) {
    if (random.one_in(skips)) continue;
    const std::int64_t down_us = note.time_us + key_error(random, edges, spread_us, false);
    const std::int64_t up_us = note.time_us + note.duration_us + key_error(random, edges, spread_us, true);
    press(note.lane, down_us, up_us);
    if (random.one_in(20)) press(note.lane, free_us[note.lane], free_us[note.lane] + 10'000);
  }
  // Stable, so keys with the same time stay in the order they were made.
  std::stable_sort(events.begin(), events.end(),
                   [](const ReplayEvent& a, const ReplayEvent& b) { return a.time_us < b.time_us; });
  return events;
}

// A player who hits random keys and ignores the notes.
std::vector<ReplayEvent> mash_keys(Random& random, const Chart& chart) {
  std::vector<ReplayEvent> events;
  std::vector<bool> is_down(chart.lane_count, false);
  std::int64_t time_us = chart.notes.empty() ? 0 : chart.notes.front().time_us;
  for (std::int64_t i = random.between(0, 400); i > 0; --i) {
    time_us = within_a_day(time_us + random.between(0, 150'000));
    const int lane = static_cast<int>(random.between(0, chart.lane_count - 1));
    events.push_back({time_us, lane, is_down[lane] ? KeyAction::Release : KeyAction::Press});
    is_down[lane] = !is_down[lane];
  }
  return events;
}

// The live game: the same keys, with frames of a random length closing late notes in between.
GameResult play_live(Random& random, const Chart& chart, const std::vector<ReplayEvent>& events,
                     Replay& replay) {
  NoteMatcher matcher(chart);
  const std::int64_t frame_length_us = random.between(4'000, 40'000);
  std::int64_t frame_us = events.empty() ? 0 : events.front().time_us;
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
  matcher.close_all_late_notes(3 * kMaxTimeUs);
  return matcher.score_keeper().result();
}

// What happened over many games, to show that the games were not all the same.
struct Totals {
  std::int64_t key_events = 0;
  std::int64_t judgments[5] = {};
  std::int64_t broken_files = 0;
  std::int64_t broken_files_refused = 0;
};

void show(const Chart& chart, const Replay& replay, const std::vector<JudgedNote>& log) {
  constexpr const char* kNames[] = {"Perfect", "Great", "Good", "OK", "Miss"};
  constexpr const char* kParts[] = {"press", "release", "empty press"};
  const auto number = [](std::int64_t n) { return static_cast<long long>(n); };
  std::printf("lanes %d\n", chart.lane_count);
  for (const Note& note : chart.notes) {
    std::printf("note lane %d at %lld for %lld\n", note.lane, number(note.time_us), number(note.duration_us));
  }
  for (const ReplayEvent& event : replay.events) {
    std::printf("key %s lane %d at %lld\n", event.action == KeyAction::Press ? "down" : "up", event.lane,
                number(event.time_us));
  }
  for (const JudgedNote& judged : log) {
    std::printf("judged %s lane %d due %lld: %s", kParts[static_cast<int>(judged.part)], judged.lane,
                number(judged.time_us), kNames[static_cast<int>(judged.judgment)]);
    if (judged.late_us) std::printf(", %lld late", number(*judged.late_us));
    std::printf("\n");
  }
  std::printf("score %lld, longest combo %d\n", number(replay.result.score), replay.result.max_combo);
}

// Plays one game and returns its fingerprint. Empty if the game broke a rule by itself,
// without any comparison to another build.
std::optional<std::uint64_t> play_game(std::uint64_t seed, bool plant, bool print, Totals& totals) {
  Random random{seed * 0xD1342543DE82EF95u};
  const Chart chart = make_chart(random);
  std::vector<ReplayEvent> events = random.one_in(10) ? mash_keys(random, chart) : play_notes(random, chart);
  if (!events.empty() && random.one_in(10)) events.pop_back();  // the game ended with a key down

  Replay replay;
  replay.chart_hash = hash_chart(chart);
  replay.result = play_live(random, chart, events, replay);

  // The server's side: read the file, then play it and keep every judgment.
  std::vector<std::uint8_t> bytes = save_replay(replay);
  const std::optional<Replay> loaded = load_replay(bytes);
  std::vector<JudgedNote> log;
  std::optional<GameResult> played;
  if (is_valid(chart) && loaded && *loaded == replay) played = play_replay(chart, *loaded, &log);
  if (played != replay.result) {
    std::printf("Game %llu: the replay did not end like the live game\n", static_cast<unsigned long long>(seed));
    return std::nullopt;
  }
  if (plant && !log.empty()) {
    JudgedNote& judged = log[log.size() / 2];
    judged.judgment = judged.judgment == Judgment::Miss ? Judgment::Ok : Judgment::Miss;
  }
  if (print) show(chart, replay, log);

  Fingerprint all;
  for (std::uint8_t byte : bytes) all.add(byte);  // the chart's hash, every key and the result
  all.add(*played);
  for (const JudgedNote& judged : log) all.add(judged);

  // Both builds must also agree on which broken files to refuse.
  if (random.one_in(8)) {
    const auto at = static_cast<std::size_t>(random.between(0, static_cast<std::int64_t>(bytes.size()) - 1));
    if (random.one_in(4)) {
      bytes.resize(at);
    } else {
      bytes[at] ^= static_cast<std::uint8_t>(random.between(1, 255));
    }
    const std::optional<Replay> broken = load_replay(bytes);
    const std::optional<GameResult> result = broken ? play_replay(chart, *broken) : std::nullopt;
    all.add(broken.has_value());
    all.add(result.has_value());
    if (result) all.add(*result);
    ++totals.broken_files;
    totals.broken_files_refused += !result;
  }

  totals.key_events += static_cast<std::int64_t>(events.size());
  for (std::size_t i = 0; i < played->counts.size(); ++i) totals.judgments[i] += played->counts[i];
  return all.value;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("Use: velaire_many_games <first game> <how many> [each or show] [game to change]\n");
    return 2;
  }
  const std::uint64_t first = std::strtoull(argv[1], nullptr, 10);
  const std::uint64_t count = std::strtoull(argv[2], nullptr, 10);
  const char* mode = argc > 3 ? argv[3] : "";
  const std::uint64_t planted = argc > 4 ? std::strtoull(argv[4], nullptr, 10) : 0;
  const bool print = std::strcmp(mode, "show") == 0;
  const std::uint64_t games_per_line = std::strcmp(mode, "each") == 0 ? 1 : 1'000;

  Totals totals;
  Fingerprint line;
  for (std::uint64_t i = 0; i < count; ++i) {
    const std::uint64_t seed = first + i;
    const std::optional<std::uint64_t> game = play_game(seed, seed == planted, print, totals);
    if (!game) return 1;
    line.add(static_cast<std::int64_t>(*game));
    if ((i + 1) % games_per_line == 0 || i + 1 == count) {
      const std::uint64_t line_first = seed - i % games_per_line;
      if (!print) {
        std::printf("games %llu %llu %016llx\n", static_cast<unsigned long long>(line_first),
                    static_cast<unsigned long long>(seed), static_cast<unsigned long long>(line.value));
      }
      line = {};
    }
  }
  if (games_per_line == 1 || print) return 0;
  std::printf("totals %lld", static_cast<long long>(totals.key_events));
  for (std::int64_t judgments : totals.judgments) std::printf(" %lld", static_cast<long long>(judgments));
  std::printf(" %lld %lld\n", static_cast<long long>(totals.broken_files),
              static_cast<long long>(totals.broken_files_refused));
}
