#include "velaire/replay.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

#include "velaire/judge.hpp"
#include "velaire/matcher.hpp"

namespace velaire {

namespace {

// Mixes one number into a hash, one byte at a time. This is FNV-1a, a small
// public hash. Both constants come from its definition.
constexpr std::uint64_t kHashStart = 14695981039346656037u;
constexpr std::uint64_t kHashPrime = 1099511628211u;

// kZeroBytes[n] is the prime multiplied by itself n times.
constexpr std::array<std::uint64_t, 9> kZeroBytes = [] {
  std::array<std::uint64_t, 9> powers{1};
  for (std::size_t n = 1; n < powers.size(); ++n) powers[n] = powers[n - 1] * kHashPrime;
  return powers;
}();

// The plain way does all 8 bytes. But most numbers in a chart are small, so their
// high bytes are 0, and a 0 byte only multiplies the hash by the prime. This stops
// at the last byte that isn't 0 and does the rest in one multiply. Same hash.
std::uint64_t mix(std::uint64_t hash, std::int64_t number) {
  auto bits = static_cast<std::uint64_t>(number);
  std::size_t zero_bytes = 8;
  for (; bits != 0; bits >>= 8) {
    hash ^= bits & 0xFF;
    hash *= kHashPrime;
    --zero_bytes;
  }
  return hash * kZeroBytes[zero_bytes];
}

constexpr std::uint8_t kMagic[] = {'V', 'R', 'P', 'L'};  // the first 4 bytes of every file
constexpr std::uint64_t kEventBytes = 10;  // one event: time 8, lane 1, action 1

// Adds numbers to the end of a list of bytes, lowest byte first.
struct ByteWriter {
  std::vector<std::uint8_t> bytes;

  void put(std::uint64_t number, int byte_count) {
    for (int i = 0; i < byte_count; ++i) {
      bytes.push_back(static_cast<std::uint8_t>(number >> (8 * i)));
    }
  }
};

// Takes numbers back out in the same order. Reading past the end gives 0 and
// sets ok to false, so it never touches memory outside the list.
struct ByteReader {
  const std::vector<std::uint8_t>& bytes;
  std::size_t next = 0;
  bool ok = true;

  std::uint64_t take(int byte_count) {
    if (bytes.size() - next < static_cast<std::size_t>(byte_count)) {
      ok = false;
      return 0;
    }
    std::uint64_t number = 0;
    for (int i = 0; i < byte_count; ++i) {
      number |= static_cast<std::uint64_t>(bytes[next]) << (8 * i);
      ++next;
    }
    return number;
  }
};

// When nothing in the chart can be hit or held any more.
std::int64_t game_end_us(const Chart& chart) {
  std::int64_t end_us = 0;
  for (const Note& note : chart.notes) {
    end_us = std::max(end_us, note.time_us + note.duration_us);
  }
  return end_us + kReleaseOkWindowUs + 1;  // the widest window
}

}  // namespace

std::uint64_t hash_chart(const Chart& chart) {
  std::uint64_t hash = mix(kHashStart, chart.lane_count);
  for (const Note& note : chart.notes) {
    hash = mix(hash, note.lane);
    hash = mix(hash, note.time_us);
    hash = mix(hash, note.duration_us);
  }
  return hash;
}

ReplayEvent record_event(Replay& replay, ReplayEvent event) {
  if (!replay.events.empty()) {
    event.time_us = std::max(event.time_us, replay.events.back().time_us);
  }
  replay.events.push_back(event);
  return event;
}

bool replay_fits(const Chart& chart, const Replay& replay) {
  if (replay.ruleset_version != kRulesetVersion) return false;
  if (replay.chart_hash != hash_chart(chart)) return false;

  std::int64_t previous_us = -kMaxTimeUs;
  std::vector<bool> is_down(chart.lane_count, false);
  for (const ReplayEvent& event : replay.events) {
    if (event.lane < 0 || event.lane >= chart.lane_count) return false;
    if (event.time_us < previous_us || event.time_us > kMaxTimeUs) return false;
    previous_us = event.time_us;

    const bool is_press = event.action == KeyAction::Press;
    if (is_press && is_down[event.lane]) return false;
    is_down[event.lane] = is_press;
  }
  return true;
}

std::optional<GameResult> play_replay(const Chart& chart, const Replay& replay,
                                      std::vector<JudgedNote>* log) {
  if (!replay_fits(chart, replay)) return std::nullopt;

  NoteMatcher matcher(chart, log);
  for (const ReplayEvent& event : replay.events) {
    if (event.action == KeyAction::Press) {
      matcher.press(event.lane, event.time_us);
    } else {
      matcher.release(event.lane, event.time_us);
    }
  }
  matcher.close_all_late_notes(game_end_us(chart));
  return matcher.score_keeper().result();
}

std::vector<std::uint8_t> save_replay(const Replay& replay) {
  ByteWriter out;
  for (std::uint8_t letter : kMagic) out.put(letter, 1);
  out.put(kReplayFormatVersion, 2);
  out.put(replay.ruleset_version, 4);
  out.put(replay.chart_hash, 8);
  out.put(static_cast<std::uint64_t>(replay.audio_offset_us), 8);
  out.put(static_cast<std::uint64_t>(replay.input_offset_us), 8);
  out.put(static_cast<std::uint64_t>(replay.result.score), 8);
  out.put(static_cast<std::uint64_t>(replay.result.max_combo), 4);
  for (int count : replay.result.counts) out.put(static_cast<std::uint64_t>(count), 4);

  out.put(replay.events.size(), 4);
  for (const ReplayEvent& event : replay.events) {
    out.put(static_cast<std::uint64_t>(event.time_us), 8);
    out.put(static_cast<std::uint64_t>(event.lane), 1);
    out.put(static_cast<std::uint64_t>(event.action), 1);
  }
  return out.bytes;
}

std::optional<Replay> load_replay(const std::vector<std::uint8_t>& bytes) {
  ByteReader in{bytes};
  for (std::uint8_t letter : kMagic) {
    if (in.take(1) != letter) return std::nullopt;
  }
  if (in.take(2) != kReplayFormatVersion) return std::nullopt;

  Replay replay;
  replay.ruleset_version = static_cast<std::uint32_t>(in.take(4));
  replay.chart_hash = in.take(8);
  replay.audio_offset_us = static_cast<std::int64_t>(in.take(8));
  replay.input_offset_us = static_cast<std::int64_t>(in.take(8));
  replay.result.score = static_cast<std::int64_t>(in.take(8));
  replay.result.max_combo = static_cast<int>(in.take(4));
  for (int& count : replay.result.counts) count = static_cast<int>(in.take(4));

  // The file must hold exactly as many events as it says. Checking that first means a
  // broken file can't ask for lots of memory, and the list never has to grow.
  const std::uint64_t event_count = in.take(4);
  if (!in.ok || bytes.size() - in.next != event_count * kEventBytes) return std::nullopt;
  replay.events.reserve(static_cast<std::size_t>(event_count));
  for (std::uint64_t i = 0; i < event_count; ++i) {
    ReplayEvent event;
    event.time_us = static_cast<std::int64_t>(in.take(8));
    event.lane = static_cast<int>(in.take(1));
    const std::uint64_t action = in.take(1);
    if (action > 1) return std::nullopt;
    event.action = static_cast<KeyAction>(action);
    replay.events.push_back(event);
  }

  return replay;
}

}  // namespace velaire
