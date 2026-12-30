#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "velaire/chart.hpp"
#include "velaire/matcher.hpp"
#include "velaire/score.hpp"

namespace velaire {

// Goes up by 1 whenever the same key events could give a different result:
// a change to the judgment windows, the matching rules or the score.
inline constexpr std::uint32_t kRulesetVersion = 3;  // 3: the streak bonus

// Goes up by 1 whenever the bytes made by save_replay change.
inline constexpr std::uint16_t kReplayFormatVersion = 1;

enum class KeyAction : std::uint8_t { Press = 0, Release = 1 };

// One key going down or up, in song time.
struct ReplayEvent {
  std::int64_t time_us = 0;
  int lane = 0;
  KeyAction action = KeyAction::Press;

  bool operator==(const ReplayEvent&) const = default;
};

// Everything needed to play one finished game again.
struct Replay {
  std::uint32_t ruleset_version = kRulesetVersion;
  std::uint64_t chart_hash = 0;

  // The player's calibration during the game. Information only: the event
  // times below already include it, so never apply it again.
  std::int64_t audio_offset_us = 0;
  std::int64_t input_offset_us = 0;

  // The result the player got. play_replay works it out again to check it.
  GameResult result;

  std::vector<ReplayEvent> events;  // in time order

  bool operator==(const Replay&) const = default;
};

// A fingerprint of the chart: the same chart always gives the same number, and
// any change to a note gives a different one.
// It catches mix-ups. It does not stop someone who forges a chart on purpose.
std::uint64_t hash_chart(const Chart& chart);

// Adds one key event to the end of the replay and returns it as it was saved.
// Judge the returned event, so the live game and the replay use the same time.
// Time never goes backwards in a replay: an event that is earlier than the one
// before it gets that one's time.
ReplayEvent record_event(Replay& replay, ReplayEvent event);

// True if this replay can be played on this chart. It must have:
//   - this chart's hash and the current ruleset version
//   - lanes that exist, and times in order and within a day of the song start
//   - no second press in a lane before the first one is released
bool replay_fits(const Chart& chart, const Replay& replay);

// Plays the whole game again from its key events and returns how it ended.
// Returns std::nullopt if replay_fits is false. The chart must pass is_valid.
// The same chart and events always give the same result.
// With a log, every judgment is added to it too. See JudgedNote.
std::optional<GameResult> play_replay(const Chart& chart, const Replay& replay,
                                      std::vector<JudgedNote>* log = nullptr);

// Turns a replay into bytes for a file, and back.
// load_replay returns std::nullopt if the bytes are not a whole, valid file.
std::vector<std::uint8_t> save_replay(const Replay& replay);
std::optional<Replay> load_replay(const std::vector<std::uint8_t>& bytes);

}  // namespace velaire
