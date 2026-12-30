// Lets the server check a score. It gets a chart and a replay file, plays the
// replay again, and reads the result. The game's own claim is never used.
#include "velaire/chart.hpp"
#include "velaire/replay.hpp"

#include <emscripten/emscripten.h>

#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

namespace {

velaire::Chart chart;
std::vector<std::uint8_t> replay_bytes;
velaire::GameResult result;

// The same rounding as game_wasm.cpp, or the chart hash would not match.
std::int64_t ms_to_us(double ms) { return std::llround(ms * 1000.0); }

}  // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void velaire_verify_clear() { chart = {}; }

extern "C" EMSCRIPTEN_KEEPALIVE void velaire_verify_add_note(int lane, double time_ms,
                                                             double duration_ms) {
  chart.notes.push_back({.lane = lane,
                         .time_us = ms_to_us(time_ms),
                         .duration_us = ms_to_us(duration_ms)});
}

extern "C" EMSCRIPTEN_KEEPALIVE bool velaire_verify_chart_is_valid() {
  return velaire::is_valid(chart);
}

// Makes room for a replay file and returns where to copy its bytes.
extern "C" EMSCRIPTEN_KEEPALIVE std::uint8_t* velaire_verify_replay_space(int size) {
  replay_bytes.assign(static_cast<std::size_t>(size), 0);
  return replay_bytes.data();
}

// Plays the replay on the chart. Returns false if the file is broken, was made
// under other rules, or belongs to another chart.
extern "C" EMSCRIPTEN_KEEPALIVE bool velaire_verify_run() {
  if (!velaire::is_valid(chart)) return false;
  const std::optional<velaire::Replay> replay = velaire::load_replay(replay_bytes);
  if (!replay) return false;
  const std::optional<velaire::GameResult> played = velaire::play_replay(chart, *replay);
  if (!played) return false;
  result = *played;
  return true;
}

// The result of the last velaire_verify_run that returned true.
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_verify_score() {
  return static_cast<int>(result.score);
}
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_verify_accuracy() {
  return static_cast<int>(velaire::accuracy_of(result.counts));
}
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_verify_max_combo() { return result.max_combo; }
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_verify_count(int judgment) {
  return result.counts[judgment];
}
