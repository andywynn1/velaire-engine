#include "velaire/matcher.hpp"

#include <optional>

namespace velaire {

// Deals the chart's notes out into one list per lane.
NoteMatcher::NoteMatcher(const Chart& chart, std::vector<JudgedNote>* log)
    : lanes_(chart.lane_count), log_(log) {
  for (const Note& note : chart.notes) {
    lanes_[note.lane].notes.push_back(note);
  }
}

void NoteMatcher::add(const JudgedNote& judged) {
  score_keeper_.add(judged.judgment);
  if (log_) log_->push_back(judged);
}

void NoteMatcher::miss_oldest_note(int lane) {
  Lane& l = lanes_[lane];
  const Note& note = l.notes[l.next];
  ++l.next;
  ++missed_count_;
  add({.time_us = note.time_us, .lane = lane});
  if (is_hold(note)) {
    ++missed_count_;
    add({.time_us = note.time_us + note.duration_us, .lane = lane, .part = JudgedNote::Part::Release});
  }
}

void NoteMatcher::close_late_notes(int lane, std::int64_t song_us) {
  Lane& l = lanes_[lane];

  if (l.held_end_us &&
      song_us - *l.held_end_us > kReleaseOkWindowUs) {
    ++missed_count_;
    add({.time_us = *l.held_end_us, .lane = lane, .part = JudgedNote::Part::Release});
    l.held_end_us.reset();
  }

  while (l.next < l.notes.size() &&
         song_us - l.notes[l.next].time_us > kOkWindowUs) {
    miss_oldest_note(lane);
  }
}

void NoteMatcher::close_all_late_notes(std::int64_t song_us) {
  for (std::size_t lane = 0; lane < lanes_.size(); ++lane) {
    close_late_notes(static_cast<int>(lane), song_us);
  }
}

std::optional<Judgment> NoteMatcher::press(int lane, std::int64_t press_us) {
  close_all_late_notes(press_us);

  Lane& l = lanes_[lane];
  // Fast repeats: if the press is more than 90 ms late for the oldest note and
  // the next note is closer, miss the oldest and look at the next one.
  while (l.next + 1 < l.notes.size()) {
    const std::int64_t late_us = press_us - l.notes[l.next].time_us;
    const std::int64_t early_us = l.notes[l.next + 1].time_us - press_us;
    if (late_us <= kGoodWindowUs || early_us >= late_us) {
      break;
    }
    miss_oldest_note(lane);
  }

  if (l.next >= l.notes.size()) {
    ++empty_press_count_;
    add({.time_us = press_us, .lane = lane, .part = JudgedNote::Part::Empty});
    return std::nullopt;
  }

  const Note& note = l.notes[l.next];
  if (note.time_us - press_us > kOkWindowUs) {
    ++empty_press_count_;
    add({.time_us = press_us, .lane = lane, .part = JudgedNote::Part::Empty});
    return std::nullopt;
  }

  ++l.next;
  Judgment judgment = judge_press(note.time_us, press_us);
  add({.time_us = note.time_us, .lane = lane, .judgment = judgment, .late_us = press_us - note.time_us});
  if (is_hold(note)) {
    l.held_end_us = note.time_us + note.duration_us;
  }
  return judgment;
}

std::optional<Judgment> NoteMatcher::release(int lane, std::int64_t release_us) {
  close_all_late_notes(release_us);

  Lane& l = lanes_[lane];
  if (!l.held_end_us) {
    return std::nullopt;
  }

  std::int64_t held_end_us = *l.held_end_us;
  l.held_end_us.reset();
  Judgment judgment = judge_release(held_end_us, release_us);
  add({.time_us = held_end_us,
       .lane = lane,
       .part = JudgedNote::Part::Release,
       .judgment = judgment,
       .late_us = release_us - held_end_us});
  return judgment;
}

}  // namespace velaire
