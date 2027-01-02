#include "velaire/song_analysis.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "velaire/onset.hpp"
#include "velaire/workers.hpp"

namespace velaire {
namespace {

// The same three parts of the sound as the lights use, in bands.cpp.
constexpr float kBassFrom = 30.0f, kBassTo = 150.0f;
constexpr float kMiddleFrom = 300.0f, kMiddleTo = 2'000.0f;
constexpr float kHighsFrom = 5'000.0f, kHighsTo = 14'000.0f;

// Low enough to keep the quiet notes between the drums. With 1.5 only half of the notes in
// osu!mania charts had a hit close by, with 1.0 it is about three quarters.
constexpr float kStandsOut = 1.0f;

constexpr std::int64_t kUsPerStep = 1'000'000 / kStepsPerSecond;

// The largest value within 2 steps of t. Bass and highs can come in a step apart.
float most_near(const std::vector<float>& strengths, int t) {
  const int last = std::min(t + 2, static_cast<int>(strengths.size()) - 1);
  float most = 0.0f;
  for (int i = std::max(t - 2, 0); i <= last; ++i) most = std::max(most, strengths[i]);
  return most;
}

// Where the top of a peak is between two steps. It draws a curve through the step and its
// two neighbors. In songs with an exact beat, half of the strong hits then land within 4 ms.
double top_of(const std::vector<float>& strengths, int t) {
  if (t == 0 || t + 1 >= static_cast<int>(strengths.size())) return t;
  const double before = strengths[t - 1];
  const double after = strengths[t + 1];
  const double bend = before - 2.0 * strengths[t] + after;
  return bend < 0.0 ? t + 0.5 * (before - after) / bend : t;
}

// Makes the numbers run from 0 to 1. The value that only 2% of the hits are above counts
// as 1, so one crash can't make every other hit look weak.
void scale(std::vector<Hit>& hits, float Hit::*number) {
  if (hits.empty()) return;
  std::vector<float> sorted;
  for (const Hit& hit : hits) sorted.push_back(hit.*number);
  const auto full = sorted.begin() + static_cast<std::ptrdiff_t>((sorted.size() - 1) * 98 / 100);
  std::nth_element(sorted.begin(), full, sorted.end());
  for (Hit& hit : hits) hit.*number = *full > 0.0f ? std::min(hit.*number / *full, 1.0f) : 0.0f;
}

}  // namespace

SongAnalysis analyze_song(const std::vector<float>& samples, int sample_rate, int threads) {
  Workers workers(threads);
  // The rise up to 150 Hz minus the rise up to 30 Hz is the rise in between.
  const auto rises = onset_strengths(
      samples, sample_rate,
      {kAllHz, kBassHz, kBassFrom, kBassTo, kMiddleFrom, kMiddleTo, kHighsFrom, kHighsTo},
      workers);
  const auto between = [&](std::size_t from, std::size_t to) {
    std::vector<float> rise(rises[to].size());
    for (std::size_t t = 0; t < rise.size(); ++t) {
      rise[t] = std::max(rises[to][t] - rises[from][t], 0.0f);
    }
    return rise;
  };
  const std::vector<float>& all = rises[0];
  const std::vector<float> bass = between(2, 3);
  const std::vector<float> middle = between(4, 5);
  const std::vector<float> highs = between(6, 7);

  SongAnalysis song;
  for (const int t : pick_onsets(all, kStandsOut)) {
    song.hits.push_back({.time_us = std::llround(top_of(all, t) * kUsPerStep),
                         .strength = all[t],
                         .bass = most_near(bass, t),
                         .middle = most_near(middle, t),
                         .highs = most_near(highs, t)});
  }
  if (song.hits.empty()) return song;
  scale(song.hits, &Hit::strength);
  scale(song.hits, &Hit::bass);
  scale(song.hits, &Hit::middle);
  scale(song.hits, &Hit::highs);

  song.tempo = find_tempo_map({.all = all, .bass = rises[1], .middle = middle}, workers);
  if (song.tempo.empty()) song.hits.clear();
  return song;
}

}  // namespace velaire
