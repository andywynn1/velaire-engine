#pragma once

#include <vector>

namespace velaire {

// How the bass, the middle and the highs of a song move, for lights that follow the music.
// The page works this out before the song starts and only looks it up while it plays.
constexpr int kBandStepsPerSecond = 50;

// One list for each part of the sound, with one level from 0 to 1 for each step.
// 0 is as quiet as the song usually is around there, and 1 is one of its hardest hits.
// A level jumps up with the sound and falls back slowly, so a light can follow it as it is.
struct BandLevels {
  std::vector<float> bass;    // 30 to 150 Hz: the kick drum and the bass
  std::vector<float> middle;  // 300 to 2,000 Hz: most voices and melodies
  std::vector<float> highs;   // 5,000 to 14,000 Hz: hi-hats and cymbals
};

// `samples` is one channel, so mix left and right together first.
BandLevels band_levels(const std::vector<float>& samples, int sample_rate);

// Turns how loud a band is at each step into levels, as described above.
std::vector<float> to_levels(const std::vector<float>& loudness);

}  // namespace velaire
