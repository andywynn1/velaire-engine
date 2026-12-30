// Lets the web page play one chart: load its notes, then send it key events.
// Every key event is also saved, so the finished game can be played again.
// Keep game logic out of this file. NoteMatcher makes every decision.
#include "velaire/chart.hpp"
#include "velaire/matcher.hpp"
#include "velaire/replay.hpp"

#include <emscripten/emscripten.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

namespace {

velaire::Chart chart;
std::optional<velaire::NoteMatcher> matcher;  // empty until velaire_game_start
velaire::Replay replay;                       // the key events of this game so far
std::vector<std::uint8_t> saved_bytes;        // the last replay made by velaire_replay_save
std::vector<std::uint8_t> opened_bytes;       // a replay file the page wants to look at
std::vector<velaire::JudgedNote> judged;      // every judgment of the last velaire_replay_finish

// Browser times are milliseconds with a fraction. The engine uses whole microseconds.
std::int64_t ms_to_us(double ms) { return std::llround(ms * 1000.0); }

// The Judgment as a number, or -1 for an empty box.
int to_number(std::optional<velaire::Judgment> judgment) {
  return judgment ? static_cast<int>(*judgment) : -1;
}

}  // namespace

// Loading a chart: clear, add every note in time order, then start.
extern "C" EMSCRIPTEN_KEEPALIVE void velaire_game_clear() {
  chart = {};
  matcher.reset();
}

extern "C" EMSCRIPTEN_KEEPALIVE void velaire_game_add_note(int lane, double time_ms,
                                                           double duration_ms) {
  chart.notes.push_back({.lane = lane,
                         .time_us = ms_to_us(time_ms),
                         .duration_us = ms_to_us(duration_ms)});
}

// Returns false if the chart breaks a rule in chart.hpp. Nothing starts then.
extern "C" EMSCRIPTEN_KEEPALIVE bool velaire_game_start() {
  if (!velaire::is_valid(chart)) return false;
  matcher.emplace(chart);
  replay = {};
  replay.chart_hash = velaire::hash_chart(chart);
  return true;
}

// The functions below need a started game. See matcher.hpp for what each one does.

// Returns -1 if no note was close enough.
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_game_press(int lane, double press_ms) {
  const velaire::ReplayEvent event = velaire::record_event(
      replay, {ms_to_us(press_ms), lane, velaire::KeyAction::Press});
  return to_number(matcher->press(event.lane, event.time_us));
}

// Returns -1 if this lane was not holding a note.
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_game_release(int lane, double release_ms) {
  const velaire::ReplayEvent event = velaire::record_event(
      replay, {ms_to_us(release_ms), lane, velaire::KeyAction::Release});
  return to_number(matcher->release(event.lane, event.time_us));
}

extern "C" EMSCRIPTEN_KEEPALIVE void velaire_game_close_late_notes(int lane, double song_ms) {
  matcher->close_late_notes(lane, ms_to_us(song_ms));
}

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_game_closed_count(int lane) {
  return static_cast<int>(matcher->closed_count(lane));
}

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_game_missed_count() {
  return matcher->missed_count();
}

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_game_empty_press_count() {
  return matcher->empty_press_count();
}

// 0 to 1,000,000. See score.hpp.
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_game_score() {
  return static_cast<int>(matcher->score_keeper().score());
}

// What is earned so far of the final score. See score_out_of in score.hpp.
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_game_live_score(int judged_at_end) {
  return static_cast<int>(matcher->score_keeper().score_out_of(judged_at_end));
}

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_game_accuracy() {
  return static_cast<int>(matcher->score_keeper().accuracy());
}

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_game_combo() {
  return matcher->score_keeper().combo();
}

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_game_max_combo() {
  return matcher->score_keeper().max_combo();
}

// The functions below are for replays. See replay.hpp.

extern "C" EMSCRIPTEN_KEEPALIVE std::uint64_t velaire_game_chart_hash() {
  return replay.chart_hash;
}

// Ends the game: plays its key events again from the start and keeps that
// result. Returns false if they can't be played.
extern "C" EMSCRIPTEN_KEEPALIVE bool velaire_replay_finish() {
  judged.clear();
  const std::optional<velaire::GameResult> result = velaire::play_replay(chart, replay, &judged);
  if (!result) return false;
  replay.result = *result;
  return true;
}

// The result velaire_replay_finish kept.
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_replay_score() {
  return static_cast<int>(replay.result.score);
}

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_replay_accuracy() {
  return static_cast<int>(velaire::accuracy_of(replay.result.counts));
}

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_replay_max_combo() {
  return replay.result.max_combo;
}

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_replay_count(int judgment) {
  return replay.result.counts[judgment];
}

// Makes the file and returns where its bytes start. Copy them out right away:
// the next save replaces them.
extern "C" EMSCRIPTEN_KEEPALIVE const std::uint8_t* velaire_replay_save(double audio_offset_ms,
                                                                       double input_offset_ms) {
  replay.audio_offset_us = ms_to_us(audio_offset_ms);
  replay.input_offset_us = ms_to_us(input_offset_ms);
  saved_bytes = velaire::save_replay(replay);
  return saved_bytes.data();
}

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_replay_size() {
  return static_cast<int>(saved_bytes.size());
}

// Looking at an old replay takes its bytes instead of key events: start its chart, copy
// the file to where this points, call velaire_replay_load, then velaire_replay_finish.
extern "C" EMSCRIPTEN_KEEPALIVE std::uint8_t* velaire_replay_open(int byte_count) {
  opened_bytes.resize(static_cast<std::size_t>(byte_count));
  return opened_bytes.data();
}

// Returns false if the bytes are not a replay.
extern "C" EMSCRIPTEN_KEEPALIVE bool velaire_replay_load() {
  std::optional<velaire::Replay> loaded = velaire::load_replay(opened_bytes);
  if (!loaded) return false;
  replay = std::move(*loaded);
  return true;
}

// Every judgment of the replay velaire_replay_finish played. See JudgedNote in matcher.hpp.
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_judged_count() {
  return static_cast<int>(judged.size());
}

extern "C" EMSCRIPTEN_KEEPALIVE double velaire_judged_time_ms(int i) {
  return static_cast<double>(judged[i].time_us) / 1000.0;
}

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_judged_lane(int i) { return judged[i].lane; }

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_judged_part(int i) {
  return static_cast<int>(judged[i].part);
}

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_judged_judgment(int i) {
  return static_cast<int>(judged[i].judgment);
}

// Not a number if no key did this.
extern "C" EMSCRIPTEN_KEEPALIVE double velaire_judged_late_ms(int i) {
  const std::optional<std::int64_t>& late_us = judged[i].late_us;
  return late_us ? static_cast<double>(*late_us) / 1000.0 : std::numeric_limits<double>::quiet_NaN();
}
