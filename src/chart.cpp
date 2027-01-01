#include "velaire/chart.hpp"

#include <cstddef>

namespace velaire {

bool is_hold(const Note& note) {
  return note.duration_us > 0;
}

bool is_valid(const Chart& chart) {
  for (std::size_t i = 0; i < chart.notes.size(); ++i) {
    const Note& note = chart.notes[i];

    // Rule 1: Lane must be in valid range
    if (note.lane < 0 || note.lane >= chart.lane_count) {
      return false;
    }

    // Rule 2: The time and the duration must be within a day
    if (note.time_us < -kMaxTimeUs || note.time_us > kMaxTimeUs) {
      return false;
    }
    if (note.duration_us < 0 || note.duration_us > kMaxTimeUs) {
      return false;
    }

    // Rule 3: Notes must be in non-decreasing time order
    if (i > 0 && note.time_us < chart.notes[i - 1].time_us) {
      return false;
    }
  }
  return true;
}

}  // namespace velaire
