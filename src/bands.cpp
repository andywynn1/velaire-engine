#include "velaire/bands.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "velaire/fft.hpp"

namespace velaire {
namespace {

constexpr int kChunk = 2048;  // one pitch every 23 Hz at 48 kHz

// Half a second each way. What stays this long is part of the song, not a hit.
constexpr int kAround = kBandStepsPerSecond / 2;
constexpr float kSteadyShare = 0.7f;  // how much of the steady sound is taken away
constexpr float kFall = 0.86f;        // what is left of a level one step later: half after 90 ms
constexpr float kSilence = 1e-3f;     // a band whose hardest hits are quieter than this stays dark

struct Band {
  float from_hz;
  float to_hz;
};
constexpr Band kBass{30.0f, 150.0f};
constexpr Band kMiddle{300.0f, 2'000.0f};
constexpr Band kHighs{5'000.0f, 14'000.0f};

}  // namespace

std::vector<float> to_levels(const std::vector<float>& loudness) {
  const int size = static_cast<int>(loudness.size());
  std::vector<float> levels(loudness.size());

  // sums[t] is everything before step t, so any stretch is one subtraction.
  std::vector<double> sums(loudness.size() + 1);
  for (int t = 0; t < size; ++t) sums[t + 1] = sums[t] + loudness[t];
  for (int t = 0; t < size; ++t) {
    const int first = std::max(t - kAround, 0);
    const int last = std::min(t + kAround, size - 1);
    const float average = static_cast<float>((sums[last + 1] - sums[first]) / (last - first + 1));
    levels[t] = std::max(loudness[t] - kSteadyShare * average, 0.0f);
  }

  // The level that only 1% of the steps are above counts as 1. With the very highest one,
  // a single loud crash would dim the rest of the song.
  if (levels.empty()) return levels;
  std::vector<float> sorted = levels;
  const auto hard = sorted.begin() + static_cast<std::ptrdiff_t>((sorted.size() - 1) * 99 / 100);
  std::nth_element(sorted.begin(), hard, sorted.end());
  const float full = std::max(*hard, kSilence);

  float shown = 0.0f;
  for (float& level : levels) {
    shown = std::max(std::min(level / full, 1.0f), shown * kFall);
    level = shown;
  }
  return levels;
}

BandLevels band_levels(const std::vector<float>& samples, int sample_rate) {
  const std::int64_t length = static_cast<std::int64_t>(samples.size());
  RealFft fft(kChunk);

  // Fades each chunk in and out, as in onset.cpp.
  std::vector<float> fade(kChunk);
  for (int i = 0; i < kChunk; ++i) {
    fade[i] = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * std::acos(-1.0) * i / kChunk));
  }

  std::vector<float> chunk(kChunk);
  std::vector<Complex> waves(kChunk / 2 + 1);
  // How loud a band is in the chunk: the length of all its arrows together.
  const auto loudness = [&](const Band& band) {
    const float pitches_per_hz = static_cast<float>(kChunk) / static_cast<float>(sample_rate);
    const int first = static_cast<int>(std::ceil(band.from_hz * pitches_per_hz));
    const int last = std::min(static_cast<int>(band.to_hz * pitches_per_hz), kChunk / 2);
    float sum = 0.0f;
    for (int k = first; k <= last; ++k) sum += std::norm(waves[k]);
    return std::sqrt(sum) / kChunk;
  };

  BandLevels levels;
  for (std::int64_t step = 0;; ++step) {
    // From the step's number each time, so a rate that doesn't divide evenly never drifts.
    const std::int64_t middle = step * sample_rate / kBandStepsPerSecond;
    if (middle >= length) break;
    for (int i = 0; i < kChunk; ++i) {
      const std::int64_t from = middle - kChunk / 2 + i;
      const bool in_song = from >= 0 && from < length;
      chunk[i] = in_song ? samples[from] * fade[i] : 0.0f;
    }
    fft.run(chunk, waves);
    levels.bass.push_back(loudness(kBass));
    levels.middle.push_back(loudness(kMiddle));
    levels.highs.push_back(loudness(kHighs));
  }
  levels.bass = to_levels(levels.bass);
  levels.middle = to_levels(levels.middle);
  levels.highs = to_levels(levels.highs);
  return levels;
}

}  // namespace velaire
