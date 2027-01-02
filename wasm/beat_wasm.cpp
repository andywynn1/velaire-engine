// Lets the page listen to a whole song: its BPM, how its bass, middle and highs move, and
// the beats and hits that the chart maker builds on.
// It runs in its own worker, because a whole song takes a while.
#include <emscripten/emscripten.h>

#include <cstdint>
#include <vector>

#include "velaire/bands.hpp"
#include "velaire/song_analysis.hpp"

namespace {

std::vector<float> samples;
std::vector<float> levels;  // all of the bass, then the middle, then the highs
std::vector<double> tempo;  // start in ms and BPM, for each part
std::vector<double> sure;   // how sure we are of each part
std::vector<double> hits;   // time in ms, strength, bass, middle and highs, for each hit
int threads = 1;

}  // namespace

// Makes room for a song, one channel, and returns where to copy its samples.
extern "C" EMSCRIPTEN_KEEPALIVE float* velaire_beat_song_space(int count) {
  samples.assign(static_cast<std::size_t>(count), 0.0f);
  return samples.data();
}

// How many threads the next calls may use. Only velaire_beat_threads.wasm can have more than 1.
extern "C" EMSCRIPTEN_KEEPALIVE void velaire_beat_use_threads(int count) { threads = count; }

// The BPM of the song in that space, or the one that covers the most time. 0 when it has no hits at
// all.
extern "C" EMSCRIPTEN_KEEPALIVE double velaire_beat_bpm(int sample_rate) {
  const std::int64_t length_us =
      static_cast<std::int64_t>(samples.size()) * 1'000'000 / sample_rate;
  return velaire::main_bpm(velaire::analyze_song(samples, sample_rate, threads).tempo, length_us);
}

// Works out the levels of the song in that space. Returns how many steps each band has.
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_beat_bands(int sample_rate) {
  const velaire::BandLevels bands = velaire::band_levels(samples, sample_rate);
  levels = bands.bass;
  levels.insert(levels.end(), bands.middle.begin(), bands.middle.end());
  levels.insert(levels.end(), bands.highs.begin(), bands.highs.end());
  return static_cast<int>(bands.bass.size());
}

// Where those levels are. The bass comes first, then the middle, then the highs.
extern "C" EMSCRIPTEN_KEEPALIVE const float* velaire_beat_levels() { return levels.data(); }

// Finds the beats and the hits of the song in that space. Returns how many tempo parts it has.
extern "C" EMSCRIPTEN_KEEPALIVE int velaire_beat_analyze(int sample_rate) {
  const velaire::SongAnalysis song = velaire::analyze_song(samples, sample_rate, threads);
  tempo.clear();
  sure.clear();
  for (const velaire::TempoPart& part : song.tempo) {
    tempo.insert(tempo.end(), {static_cast<double>(part.start_us) / 1'000.0, part.bpm});
    sure.push_back(part.sure);
  }
  hits.clear();
  for (const velaire::Hit& hit : song.hits) {
    hits.insert(hits.end(), {static_cast<double>(hit.time_us) / 1'000.0, hit.strength, hit.bass,
                             hit.middle, hit.highs});
  }
  return static_cast<int>(song.tempo.size());
}

// Where the tempo parts are: 2 numbers for each part, the start in ms and the BPM.
extern "C" EMSCRIPTEN_KEEPALIVE const double* velaire_beat_tempo() { return tempo.data(); }

// How sure we are of each tempo part, from 0 to 1. One number for each part.
extern "C" EMSCRIPTEN_KEEPALIVE const double* velaire_beat_sure() { return sure.data(); }

extern "C" EMSCRIPTEN_KEEPALIVE int velaire_beat_hit_count() {
  return static_cast<int>(hits.size() / 5);
}

// Where the hits are: 5 numbers for each hit, the time in ms, the strength, then the bass,
// the middle and the highs.
extern "C" EMSCRIPTEN_KEEPALIVE const double* velaire_beat_hits() { return hits.data(); }
