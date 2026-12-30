#pragma once

#include <cstdint>

namespace velaire {

// One moment, read on both clocks. All times are in microseconds.
struct ClockPair {
  std::int64_t audio_us;  // what the audio clock said
  std::int64_t page_us;   // what the page clock said at that same moment
};

// Turns a page clock time (like a key press) into an audio clock time.
std::int64_t page_to_audio_us(ClockPair pair, std::int64_t page_time_us);

// Turns a page clock time into a song time. 0 is the first moment of the song.
// Times before the song starts are negative.
// song_start_us is the audio clock time when the song started.
std::int64_t page_to_song_us(ClockPair pair, std::int64_t song_start_us,
                             std::int64_t page_time_us);

}  // namespace velaire
