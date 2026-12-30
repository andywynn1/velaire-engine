#pragma once

#include <cstdint>
#include <vector>

namespace velaire {

// One note. All times are in microseconds of song time (0 = song start).
struct Note {
  int lane = 0;                  // 0 is the leftmost lane
  std::int64_t time_us = 0;      // when to press
  std::int64_t duration_us = 0;  // how long to hold. 0 means it is a tap.
};

// Everything the engine needs to know about one difficulty of one song.
struct Chart {
  int lane_count = 4;
  std::vector<Note> notes;  // ordered by time_us, earliest first
};

// True for a hold note, false for a tap.
bool is_hold(const Note& note);

// True if the engine can play this chart. Every note must have:
//   - a lane from 0 up to lane_count - 1
//   - a duration that is not negative
//   - a time that is not before the note in front of it in the list
// A chart with no notes is valid.
bool is_valid(const Chart& chart);

}  // namespace velaire
