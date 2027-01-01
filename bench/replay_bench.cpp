// Times the server's whole check of one replay, and prints the results as Markdown.
// The same source runs on your computer and as WASM. Run both with: bash scripts/replay_bench.sh
//
// One check is what wasm/verify_wasm.cpp does: build the chart, check it, read the replay
// file, check that the two fit, play every key and work out the score.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <optional>
#include <random>
#include <vector>

#include "bench.hpp"
#include "velaire/chart.hpp"
#include "velaire/matcher.hpp"
#include "velaire/replay.hpp"

namespace {

using namespace velaire;

// The same made-up numbers on every computer, so results can be compared.
std::mt19937 random_source(2026);
std::int64_t random_between(std::int64_t low, std::int64_t high) {
  return low + static_cast<std::int64_t>(random_source() % (high - low + 1));
}

// A note the way the server gets it, in milliseconds.
struct NoteMs {
  int lane;
  double time_ms;
  double duration_ms;
};

struct Game {
  std::vector<NoteMs> notes;
  std::vector<std::uint8_t> file;
};

Chart build_chart(const std::vector<NoteMs>& notes) {
  Chart chart;
  for (const NoteMs& note : notes) {
    chart.notes.push_back({.lane = note.lane,
                           .time_us = std::llround(note.time_ms * 1000.0),
                           .duration_us = std::llround(note.duration_ms * 1000.0)});
  }
  return chart;
}

// The same kind of game as in bench/main.cpp: about 11 notes a second, every fourth one
// a hold, and every key up to 60 ms early or late.
Game make_game(int note_count) {
  Game game;
  for (int i = 0; i < note_count; ++i) {
    game.notes.push_back({i % 4, 1'000.0 + i * 90.0, i % 16 < 4 ? 200.0 : 0.0});
  }
  const Chart chart = build_chart(game.notes);

  Replay replay;
  replay.chart_hash = hash_chart(chart);
  for (const Note& note : chart.notes) {
    const std::int64_t down_us = note.time_us + random_between(-60'000, 60'000);
    const std::int64_t up_us =
        std::max(down_us + 30'000, note.time_us + note.duration_us + random_between(-60'000, 60'000));
    replay.events.push_back({down_us, note.lane, KeyAction::Press});
    replay.events.push_back({up_us, note.lane, KeyAction::Release});
  }
  std::stable_sort(replay.events.begin(), replay.events.end(),
                   [](const auto& a, const auto& b) { return a.time_us < b.time_us; });
  game.file = save_replay(replay);
  return game;
}

// The whole check. Returns the score, or -1 if the replay was refused.
std::int64_t check(const Game& game) {
  const Chart chart = build_chart(game.notes);
  if (!is_valid(chart)) return -1;
  const std::optional<Replay> replay = load_replay(game.file);
  if (!replay) return -1;
  const std::optional<GameResult> result = play_replay(chart, *replay);
  return result ? result->score : -1;
}

// Times `work` on one game after another. There are many games, because the processor
// would learn a single one by heart and look faster than it is.
template <typename Work>
std::vector<std::int64_t> time_games(const std::vector<Game>& games, int runs, Work work) {
  std::size_t next = 0;
  return measure(
      200, runs, [&] { next = (next + 1) % games.size(); }, [&] { work(next); });
}

void time_size(int note_count) {
  constexpr int kGames = 100;
  constexpr int kRuns = 10'000;
  std::vector<Game> games;
  std::vector<Chart> charts;
  for (int i = 0; i < kGames; ++i) {
    games.push_back(make_game(note_count));
    charts.push_back(build_chart(games.back().notes));
  }

  std::int64_t sum = 0;  // printed, so the compiler can't skip the work
  const auto whole = time_games(games, kRuns, [&](std::size_t i) { sum += check(games[i]); });
  const auto read = time_games(games, kRuns, [&](std::size_t i) {
    sum += static_cast<std::int64_t>(load_replay(games[i].file)->events.size());
  });
  const auto hash = time_games(games, kRuns, [&](std::size_t i) {
    sum += static_cast<std::int64_t>(hash_chart(charts[i]) & 1);
  });
  for (const Game& game : games) {
    if (check(game) < 0) {
      std::printf("A replay was refused, so these numbers mean nothing\n");
      std::exit(1);
    }
  }

  // From the total time, so the slow runs count too.
  const double total_ns = static_cast<double>(std::accumulate(whole.begin(), whole.end(), std::int64_t{0}));
  std::printf("**%d notes, %d key events, %zu bytes: %.0f checks a second**\n\n", note_count, note_count * 2,
              games.front().file.size(), static_cast<double>(whole.size()) * 1e9 / total_ns);
  std::printf("| Measurement (us) | p50 | p99 | max | samples |\n| --- | --- | --- | --- | --- |\n");
  const auto row = [](const char* name, const std::vector<std::int64_t>& samples) {
    std::printf("| %s |", name);
    for (int percent : {50, 99, 100}) std::printf(" %.1f |", static_cast<double>(percentile(samples, percent)) / 1'000.0);
    std::printf(" %zu |\n", samples.size());
  };
  row("The whole check", whole);
  row("Part of it: reading the file", read);
  row("Part of it: the chart's hash", hash);
  std::printf("\n<!-- %lld, the same in every build -->\n\n", static_cast<long long>(sum));
}

}  // namespace

int main() {
#ifndef __OPTIMIZE__
  std::printf("WARNING: this build is not optimized, so these numbers mean nothing. "
              "Use scripts/replay_bench.sh.\n\n");
#endif
  time_size(2'000);  // the same size as the judging benchmark
  time_size(850);    // close to the average chart the game makes
}
