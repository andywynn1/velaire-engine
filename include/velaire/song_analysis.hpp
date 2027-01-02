#pragma once

#include <cstdint>
#include <vector>

#include "velaire/tempo_map.hpp"

namespace velaire {

// Everything the chart maker needs to know about a song: where its beats are, and where
// its sounds start.

// One sound start. Every number is from 0 to 1.
struct Hit {
  std::int64_t time_us = 0;
  float strength = 0.0f;  // compared with the loudest hits in the song
  // How much new sound came in there: the kick, then voices and melody, then cymbals.
  float bass = 0.0f;
  float middle = 0.0f;
  float highs = 0.0f;
};

struct SongAnalysis {
  std::vector<TempoPart> tempo;  // in time order, empty when the song has no hits
  std::vector<Hit> hits;         // in time order
};

// Listens to a whole song. `samples` is one channel, so mix left and right together first.
// The same samples always give the same answer, with any number of threads.
SongAnalysis analyze_song(const std::vector<float>& samples, int sample_rate, int threads = 1);

}  // namespace velaire
