// The functions the web page can call. Keep game logic out of this file.
#include "velaire/clock.hpp"
#include "velaire/judge.hpp"

#include <emscripten/emscripten.h>

#include <cmath>

namespace {

// Browser times are milliseconds with a fraction. The engine uses whole microseconds.
std::int64_t ms_to_us(double ms) { return std::llround(ms * 1000.0); }

}  // namespace

// Returns the Judgment as a number: 0 Perfect, 1 Great, 2 Good, 3 Ok, 4 Miss.
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_judge_press(double note_time_ms,
                                                        double press_time_ms) {
  return static_cast<int>(
      velaire::judge_press(ms_to_us(note_time_ms), ms_to_us(press_time_ms)));
}

// Turns a page clock time into milliseconds since the song started.
extern "C" EMSCRIPTEN_KEEPALIVE double velaire_page_to_song(double pair_audio_ms,
                                                            double pair_page_ms,
                                                            double song_start_ms,
                                                            double page_time_ms) {
  const velaire::ClockPair pair{.audio_us = ms_to_us(pair_audio_ms),
                                .page_us = ms_to_us(pair_page_ms)};
  const std::int64_t song_us = velaire::page_to_song_us(
      pair, ms_to_us(song_start_ms), ms_to_us(page_time_ms));
  return static_cast<double>(song_us) / 1000.0;
}
