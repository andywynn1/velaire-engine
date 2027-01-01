#include "velaire/onset.hpp"

#include <algorithm>
#include <cmath>

#include "velaire/fft.hpp"

namespace velaire {

float total_rise(const std::vector<float>& before, const std::vector<float>& now) {
  float total = 0.0f;
  // For each pitch k, if it is louder now than before, add how much louder it got to the total.
  for (std::size_t k = 0; k < now.size() && k < before.size(); ++k) {
    float diff = now[k] - before[k];
    if (diff > 0.0f) total += diff;
  }
  return total;
}

std::vector<float> onset_strength(const std::vector<float>& samples, int sample_rate,
                                  float highest_hz) {
  return onset_strengths(samples, sample_rate, {highest_hz})[0];
}

std::vector<std::vector<float>> onset_strengths(const std::vector<float>& samples, int sample_rate,
                                                const std::vector<float>& highest_hz) {
  const std::int64_t length = static_cast<std::int64_t>(samples.size());
  const std::int64_t hop = sample_rate / kStepsPerSecond;  // samples per step
  RealFft fft(kChunkSize);

  // Fades each chunk in and out. Without this, the hard cut at the edges of a chunk
  // looks like a sound of its own.
  std::vector<float> fade(kChunkSize);
  for (int i = 0; i < kChunkSize; ++i) {
    fade[i] = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * std::acos(-1.0) * i / kChunkSize));
  }

  // Real sound gives a mirrored answer, so the first half has everything. Pitch k of
  // the answer is k * sample_rate / kChunkSize Hz. One list of pitches for each limit.
  std::vector<std::vector<float>> before;
  for (const float limit : highest_hz) {
    const float highest_pitch = std::min(limit * kChunkSize / sample_rate, kChunkSize / 2.0f);
    before.emplace_back(static_cast<std::size_t>(highest_pitch) + 1);
  }
  std::vector<std::vector<float>> now = before;

  std::vector<float> chunk(kChunkSize);
  std::vector<Complex> waves(kChunkSize / 2 + 1);
  std::vector<float> loudness(kChunkSize / 2 + 1);
  std::vector<std::vector<float>> strengths(highest_hz.size());

  for (std::int64_t middle = 0; middle < length; middle += hop) {
    for (int i = 0; i < kChunkSize; ++i) {
      const std::int64_t from = middle - kChunkSize / 2 + i;
      const bool in_song = from >= 0 && from < length;
      chunk[i] = in_song ? samples[from] * fade[i] : 0.0f;
    }
    fft.run(chunk, waves);
    // The log makes quiet sounds count too, which is closer to how we hear.
    for (std::size_t k = 0; k < loudness.size(); ++k) loudness[k] = std::log1p(std::abs(waves[k]));
    for (std::size_t n = 0; n < strengths.size(); ++n) {
      std::copy_n(loudness.begin(), now[n].size(), now[n].begin());
      strengths[n].push_back(total_rise(before[n], now[n]));
    }
    std::swap(before, now);
  }
  return strengths;
}

float average_around(const std::vector<float>& strengths, int t) {
  const int first = std::max(t - 50, 0);
  const int last = std::min(t + 50, static_cast<int>(strengths.size()) - 1);
  float sum = 0.0f;
  for (int i = first; i <= last; ++i) sum += strengths[i];
  return sum / static_cast<float>(last - first + 1);
}

std::vector<int> pick_onsets(const std::vector<float>& strengths, float times) {
  const int size = static_cast<int>(strengths.size());
  std::vector<int> onsets;
  for (int t = 0; t < size; ++t) {
    bool is_peak = true;
    for (int i = std::max(t - 3, 0); i < t; ++i) {
      if (strengths[i] >= strengths[t]) is_peak = false;
    }
    for (int i = t + 1; i <= std::min(t + 3, size - 1); ++i) {
      if (strengths[i] > strengths[t]) is_peak = false;
    }
    if (is_peak && strengths[t] > times * average_around(strengths, t)) onsets.push_back(t);
  }
  return onsets;
}

}  // namespace velaire
