#pragma once

#include <cstdint>
#include <vector>

#include "velaire/workers.hpp"

namespace velaire {

// A stretch of the song with one speed. There is a beat at start_us, and then one every
// 60 / bpm seconds, until the next part starts. The last part runs to the end of the song.
struct TempoPart {
  std::int64_t start_us = 0;
  double bpm = 0.0;
  // From 0 to 1: the chance that the beats, and the places halfway between them, are where
  // the music is. Half or double the BPM still has its lines in the right places. A stretch
  // we are less sure of is a part of its own, and it can have the same beats as the one before.
  double sure = 0.0;
};

// How strongly new sound came in at each step, from onset_strengths. All three lists have
// the same size.
struct SongRises {
  std::vector<float> all;
  std::vector<float> bass;    // up to kBassHz: the kick and the bass
  std::vector<float> middle;  // 300 to 2,000 Hz: voices, chords and melody
};

// Finds the beats of a whole song, also when the speed changes on the way.
//
//   1. Collect the speeds that fit some stretch of the song.
//   2. Every speed with every first beat is one grid. Walk through the song second by
//      second and pick the path through the grids that lands on the most hits. A change
//      of grid costs points, so it only happens when the music really changed.
//   3. Fit each part again on its own hits, to 0.01 BPM.
//   4. Decide which half of the grid is the beat, and if the beat is really half as fast.
//   5. Check every few seconds how much better the grid fits than one that is a bit too slow
//      or too fast. That says how sure we are.
//
// Empty when the song has no hits. The workers share the tries, and the answer is the same
// with any number of them.
std::vector<TempoPart> find_tempo_map(const SongRises& rises, Workers& workers);

// The speed that covers the most time, for the BPM next to the title. 0 for no parts.
double main_bpm(const std::vector<TempoPart>& tempo, std::int64_t length_us);

}  // namespace velaire
