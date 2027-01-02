#include "velaire/beat_detect.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "velaire/onset.hpp"

namespace velaire {

double steps_per_beat(double bpm) { return 60.0 * kStepsPerSecond / bpm; }

std::vector<float> keep_hits(const std::vector<float>& strengths) {
  std::vector<float> hits(strengths.size());
  for (std::size_t t = 0; t < hits.size(); ++t) {
    hits[t] = std::max(strengths[t] - average_around(strengths, static_cast<int>(t)), 0.0f);
  }
  return hits;
}

float match_at(const std::vector<float>& hits, int shift) {
  const int pairs = static_cast<int>(hits.size()) - shift;  // how many t have a partner
  if (pairs <= 0) return 0.0f;
  double sum = 0.0;
  for (int t = 0; t < pairs; ++t) {
    sum += static_cast<double>(hits[t]) * static_cast<double>(hits[t + shift]);
  }
  return static_cast<float>(sum / pairs);
}

double preference(double bpm) {
  const double octaves = std::log2(bpm / 160.0);  // 1 means double the speed, -1 means half
  return std::exp(-0.5 * octaves * octaves);
}

// How well the song lines up with itself after 1, 2, 3 and 4 beats at this BPM.
// matches[s] is match_at for a shift of s steps. A beat is rarely a whole number of
// steps, so this blends the two closest ones.
static double beat_score(const std::vector<float>& matches, double bpm) {
  double score = 0.0;
  for (int beats = 1; beats <= 4; ++beats) {
    const double shift = beats * steps_per_beat(bpm);
    const int below = static_cast<int>(shift);
    const double part = shift - below;
    if (below + 1 < static_cast<int>(matches.size())) {
      score += matches[below] * (1.0 - part) + matches[below + 1] * part;
    }
  }
  return score;
}

std::vector<double> bpm_scores(const std::vector<float>& hits, Workers& workers) {
  // Work out every shift once: 4 beats at 60 BPM is the longest one we need.
  std::vector<float> matches(static_cast<std::size_t>(4 * steps_per_beat(60.0)) + 2);
  workers.for_each(static_cast<int>(matches.size()),
                   [&](int, int s) { matches[s] = match_at(hits, s); });

  std::vector<double> scores;
  // i counts tenths of a BPM, so 600 is 60.0 and 2400 is 240.0.
  for (int i = 600; i <= 2400; ++i) {
    const double bpm = i / 10.0;
    scores.push_back(beat_score(matches, bpm) * preference(bpm));
  }
  return scores;
}

double find_bpm(const std::vector<float>& strengths) {
  Workers alone(1);
  return find_bpm(strengths, alone);
}

double find_bpm(const std::vector<float>& strengths, Workers& workers) {
  const std::vector<double> scores = bpm_scores(keep_hits(strengths), workers);
  const auto best = std::max_element(scores.begin(), scores.end());
  if (*best <= 0.0) return 0.0;
  return static_cast<double>(600 + (best - scores.begin())) / 10.0;
}

double hit_at(const std::vector<float>& hits, double place) {
  const std::size_t below = static_cast<std::size_t>(place);
  if (below + 1 >= hits.size()) return 0.0;
  const double part = place - static_cast<double>(below);
  return hits[below] * (1.0 - part) + hits[below + 1] * part;
}

double grid_score(const std::vector<float>& hits, double bpm, double first_beat, double end) {
  end = std::min(end, static_cast<double>(hits.size()));
  double sum = 0.0;
  int beats = 0;
  for (double place = first_beat; place < end; place += steps_per_beat(bpm)) {
    sum += hit_at(hits, place);
    ++beats;
  }
  return beats > 0 ? sum / beats : 0.0;
}

}  // namespace velaire
