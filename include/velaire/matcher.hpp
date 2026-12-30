#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "velaire/chart.hpp"
#include "velaire/judge.hpp"
#include "velaire/score.hpp"

namespace velaire {

// One judgment of a game, with where it came from.
struct JudgedNote {
  enum class Part { Press, Release, Empty };  // Release is the end of a hold

  std::int64_t time_us = 0;  // when it was due. An empty press was never due, so its own time.
  int lane = 0;
  Part part = Part::Press;
  Judgment judgment = Judgment::Miss;
  // How late the key was, negative if it was early. Empty if no key did this.
  std::optional<std::int64_t> late_us = std::nullopt;

  bool operator==(const JudgedNote&) const = default;
};

// Decides which note each key press belongs to.
//
// The rule: the oldest open note in the lane gets the press. A note is open
// until it has been pressed, or until it is more than 135 ms late.
// One exception: if the press is more than 90 ms late for the oldest note and
// the next note is closer, the oldest is missed and the next one gets it.
//
// A press with no note within 135 ms is an empty press. It counts as a Miss,
// but it belongs to no note, so it has its own count.
//
// A tap gets one judgment. A hold gets two: one for the press (the head) and
// one for the release (the tail). If the head is missed, the tail is too.
class NoteMatcher {
 public:
  // The chart must pass is_valid.
  //
  // With a log, every judgment is added to it in the order it happened. The live
  // game leaves it out, so a key press never waits for a list to grow.
  explicit NoteMatcher(const Chart& chart, std::vector<JudgedNote>* log = nullptr);

  // Closes every open note in this lane that is more than kOkWindowUs late,
  // and adds each one to missed_count. A hold adds 2, its head and its tail.
  // Also ends a hold that is still held more than kReleaseOkWindowUs after
  // its end, and adds 1 for the missed tail.
  void close_late_notes(int lane, std::int64_t song_us);

  // Does close_late_notes for every lane.
  //
  // press and release call this first. The combo depends on the order of hits
  // and misses across all lanes, so a note that ran out in one lane must be
  // missed before a later key in another lane counts. Without this, the order
  // depends on when the page last drew a frame.
  void close_all_late_notes(std::int64_t song_us);

  // Handles one key press. Returns its judgment, which is never Miss, or
  // std::nullopt (nothing) if no note was close enough. That is an empty
  // press, and it is added to empty_press_count.
  // If the note is a hold, the lane is now held.
  std::optional<Judgment> press(int lane, std::int64_t press_us);

  // Handles the key being let go. Returns the judgment for the hold's tail,
  // or std::nullopt if this lane is not holding anything (like after a tap).
  // Letting go too early is a Miss, and the hold can't be picked up again.
  // The page must send each release before the next press in the same lane.
  std::optional<Judgment> release(int lane, std::int64_t release_us);

  // How many judgments were missed with no key event to return them from.
  // A Miss returned by release is not counted here, and neither is an empty
  // press.
  int missed_count() const { return missed_count_; }

  // How many presses had no note close enough to hit.
  int empty_press_count() const { return empty_press_count_; }

  // The score and combo so far. Every judgment goes in here, including missed
  // notes, missed tails and empty presses.
  const ScoreKeeper& score_keeper() const { return score_keeper_; }

  // How many notes in this lane the bookmark has passed, pressed or missed.
  // A hold counts as soon as its head is pressed, even while it is held.
  std::size_t closed_count(int lane) const { return lanes_[lane].next; }

 private:
  struct Lane {
    std::vector<Note> notes;  // only this lane's notes, earliest first
    std::size_t next = 0;     // the bookmark: index of the oldest open note
    // When the hold being held right now should end. Empty if there isn't one.
    std::optional<std::int64_t> held_end_us;
  };

  // Misses the note at the bookmark and moves the bookmark past it.
  // Adds 1 to missed_count for a tap and 2 for a hold.
  // Only call it when there is a note at the bookmark.
  void miss_oldest_note(int lane);

  // Every judgment goes through here, to the score and to the log.
  void add(const JudgedNote& judged);

  std::vector<Lane> lanes_;
  int missed_count_ = 0;
  int empty_press_count_ = 0;
  ScoreKeeper score_keeper_;
  std::vector<JudgedNote>* log_;
};

}  // namespace velaire
