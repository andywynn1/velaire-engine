#include "velaire/clock.hpp"

namespace velaire {

std::int64_t page_to_audio_us(ClockPair pair, std::int64_t page_time_us) {
  return pair.audio_us + (page_time_us - pair.page_us);
}

std::int64_t page_to_song_us(ClockPair pair, std::int64_t song_start_us,
                             std::int64_t page_time_us) {
  const std::int64_t audio_time_us = page_to_audio_us(pair, page_time_us);
  return audio_time_us - song_start_us;
}

}  // namespace velaire
