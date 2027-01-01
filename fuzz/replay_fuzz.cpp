// What the fuzzer checks. fuzz_main.cpp makes the inputs.
//
// Each input is a small chart followed by a replay file:
//   1 byte    options, see below
//   1 byte    how many notes, up to 31
//   17 bytes  for each note: lane (1), time (8), duration (8)
//   the rest  the replay file
//
// Two things are checked. First the file exactly as it is, the way a stranger could
// send it. Most broken files are refused there, and the chart hash can't be guessed, so
// then the same file is repaired a little to get past the checks and into the game.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <vector>

#include "fuzz.hpp"
#include "velaire/matcher.hpp"
#include "velaire/replay.hpp"

using namespace velaire;
using Bytes = std::vector<std::uint8_t>;

namespace {

constexpr std::size_t kNoteSize = 17;

#define CHECK(condition)                                                    \
  if (!(condition)) {                                                       \
    std::fprintf(stderr, "Line %d: %s is false\n", __LINE__, #condition);   \
    std::abort();                                                           \
  }

std::int64_t number_at(const std::uint8_t* bytes) {
  std::uint64_t number = 0;
  for (int i = 0; i < 8; ++i) number |= std::uint64_t{bytes[i]} << (8 * i);
  return static_cast<std::int64_t>(number);
}

void put(Bytes& bytes, std::int64_t number) {
  for (int i = 0; i < 8; ++i) {
    bytes.push_back(static_cast<std::uint8_t>(static_cast<std::uint64_t>(number) >> (8 * i)));
  }
}

// The same game as it is played live, where frames close late notes between the keys.
GameResult play_with_frames(const Chart& chart, const Replay& replay) {
  NoteMatcher matcher(chart);
  std::optional<std::int64_t> previous_us;
  for (const ReplayEvent& event : replay.events) {
    if (previous_us) {
      const std::int64_t frame_us = *previous_us + (event.time_us - *previous_us) / 2;
      for (int lane = chart.lane_count - 1; lane >= 0; --lane) matcher.close_late_notes(lane, frame_us);
    }
    previous_us = event.time_us;
    if (event.action == KeyAction::Press) {
      matcher.press(event.lane, event.time_us);
    } else {
      matcher.release(event.lane, event.time_us);
    }
  }
  std::int64_t end_us = 0;
  for (const Note& note : chart.notes) end_us = std::max(end_us, note.time_us + note.duration_us);
  matcher.close_all_late_notes(end_us + 1'000'000);
  return matcher.score_keeper().result();
}

// Plays a replay and checks what must be true of every game.
void check_game(const Chart& chart, const Replay& replay) {
  std::vector<JudgedNote> log;
  const std::optional<GameResult> result = play_replay(chart, replay, &log);
  CHECK(result.has_value() == replay_fits(chart, replay));
  if (!result) return;

  CHECK(play_replay(chart, replay) == result);  // the same again, and the log changes nothing
  CHECK(result->score >= 0 && result->score <= 1'000'000);
  const std::int64_t accuracy = accuracy_of(result->counts);
  CHECK(accuracy >= 0 && accuracy <= 1'000'000);

  // Every tap is judged once, every hold twice, and every empty press once.
  std::int64_t expected = 0, judged = 0;
  for (const Note& note : chart.notes) expected += is_hold(note) ? 2 : 1;
  for (const JudgedNote& one : log) expected += one.part == JudgedNote::Part::Empty;
  for (int count : result->counts) judged += count;
  CHECK(judged == expected);
  CHECK(judged == static_cast<std::int64_t>(log.size()));
  CHECK(result->max_combo <= judged - result->counts[4]);

  CHECK(play_with_frames(chart, replay) == *result);
}

Chart take_chart(const std::uint8_t*& data, std::size_t& size) {
  Chart chart;
  if (size == 0) return chart;
  const std::size_t wanted = data[0] % 32;
  ++data, --size;
  for (std::size_t i = 0; i < wanted && size >= kNoteSize; ++i) {
    chart.notes.push_back({.lane = data[0] % 4, .time_us = number_at(data + 1), .duration_us = number_at(data + 9)});
    data += kNoteSize, size -= kNoteSize;
  }
  std::stable_sort(chart.notes.begin(), chart.notes.end(),
                   [](const Note& a, const Note& b) { return a.time_us < b.time_us; });
  return chart;
}

// Puts right what a random change nearly always breaks in the first 70 bytes.
void repair_file(Bytes& file) {
  if (file.size() < 70) return;
  const std::uint8_t start[] = {'V', 'R', 'P', 'L', kReplayFormatVersion, 0};
  std::copy(std::begin(start), std::end(start), file.begin());
  const std::size_t events = (file.size() - 70) / 10;
  file.resize(70 + events * 10);
  for (int i = 0; i < 4; ++i) file[66 + i] = static_cast<std::uint8_t>(events >> (8 * i));
  for (std::size_t i = 0; i < events; ++i) file[79 + i * 10] &= 1;
}

// Puts the events in order and drops a second press before the first is released.
void repair_events(Replay& replay) {
  std::stable_sort(replay.events.begin(), replay.events.end(),
                   [](const ReplayEvent& a, const ReplayEvent& b) { return a.time_us < b.time_us; });
  bool is_down[256] = {};
  std::erase_if(replay.events, [&](const ReplayEvent& event) {
    const bool is_press = event.action == KeyAction::Press;
    const bool drop = is_press && is_down[event.lane];
    is_down[event.lane] = is_press;
    return drop;
  });
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size == 0) return 0;
  const std::uint8_t options = data[0];
  ++data, --size;
  const Chart chart = take_chart(data, size);
  Bytes file(data, data + size);

  // 1. The file as it is. If it loads, saving it must give back the very same bytes.
  std::optional<Replay> replay = load_replay(file);
  if (replay) CHECK(save_replay(*replay) == file);
  if (!is_valid(chart)) return 0;  // the server stops here too
  if (replay) check_game(chart, *replay);

  // 2. The repaired file.
  repair_file(file);
  replay = load_replay(file);
  CHECK(replay.has_value() == (file.size() >= 70));
  if (!replay) return 0;
  replay->chart_hash = hash_chart(chart);
  replay->ruleset_version = kRulesetVersion;
  if (options & 1) repair_events(*replay);
  check_game(chart, *replay);
  return 0;
}

// A few normal games to start from, so the fuzzer doesn't have to guess the format.
std::vector<Bytes> fuzz_seeds() {
  std::vector<Bytes> seeds;
  for (const int note_count : {0, 1, 4, 20}) {
    for (const std::int64_t late_us : {0, 60'000, 200'000}) {
      Chart chart;
      Replay replay;
      for (int i = 0; i < note_count; ++i) {
        const Note note{.lane = i % 4, .time_us = 1'000'000 + i * 150'000, .duration_us = i % 3 == 2 ? 400'000 : 0};
        chart.notes.push_back(note);
        replay.events.push_back({note.time_us + late_us, note.lane, KeyAction::Press});
        replay.events.push_back({note.time_us + late_us + std::max<std::int64_t>(note.duration_us, 30'000), note.lane,
                                 KeyAction::Release});
      }
      std::stable_sort(replay.events.begin(), replay.events.end(),
                       [](const ReplayEvent& a, const ReplayEvent& b) { return a.time_us < b.time_us; });
      replay.chart_hash = hash_chart(chart);

      Bytes seed = {1, static_cast<std::uint8_t>(note_count)};
      for (const Note& note : chart.notes) {
        seed.push_back(static_cast<std::uint8_t>(note.lane));
        put(seed, note.time_us);
        put(seed, note.duration_us);
      }
      const Bytes file = save_replay(replay);
      seed.insert(seed.end(), file.begin(), file.end());
      seeds.push_back(seed);
    }
  }
  return seeds;
}
