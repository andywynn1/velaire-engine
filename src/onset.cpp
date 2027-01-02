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
  Workers alone(1);
  return onset_strengths(samples, sample_rate, {highest_hz}, alone)[0];
}

namespace {

// How many steps of the song one job is: 2.56 seconds.
constexpr int kStepsPerJob = 256;

// What one worker needs to listen to chunks. Everyone has their own, so nobody waits.
struct Listener {
  RealFft fft;
  // Real sound gives a mirrored answer, so the first half has everything. Pitch k of
  // the answer is k * sample_rate / kChunkSize Hz. One list of pitches for each limit.
  std::vector<std::vector<float>> before;
  std::vector<std::vector<float>> now;
  std::vector<float> chunk = std::vector<float>(kChunkSize);
  std::vector<Complex> waves = std::vector<Complex>(kChunkSize / 2 + 1);
  std::vector<float> loudness = std::vector<float>(kChunkSize / 2 + 1);
  int heard = -1;  // the step that `before` is from. Before the song, all is silent.
};

}  // namespace

std::vector<std::vector<float>> onset_strengths(const std::vector<float>& samples, int sample_rate,
                                                const std::vector<float>& highest_hz,
                                                Workers& workers) {
  const std::int64_t length = static_cast<std::int64_t>(samples.size());
  const std::int64_t hop = sample_rate / kStepsPerSecond;  // samples per step
  const int steps = static_cast<int>((length + hop - 1) / hop);

  // Fades each chunk in and out. Without this, the hard cut at the edges of a chunk
  // looks like a sound of its own.
  std::vector<float> fade(kChunkSize);
  for (int i = 0; i < kChunkSize; ++i) {
    fade[i] = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * std::acos(-1.0) * i / kChunkSize));
  }

  std::vector<std::vector<float>> silence;
  for (const float limit : highest_hz) {
    const float highest_pitch = std::min(limit * kChunkSize / sample_rate, kChunkSize / 2.0f);
    silence.emplace_back(static_cast<std::size_t>(highest_pitch) + 1);
  }
  std::vector<Listener> listeners(
      static_cast<std::size_t>(workers.count()),
      Listener{.fft = RealFft(kChunkSize), .before = silence, .now = silence});
  std::vector<std::vector<float>> strengths(highest_hz.size(),
                                            std::vector<float>(static_cast<std::size_t>(steps)));

  // Puts how loud every pitch is at this step in `now`.
  const auto listen = [&](Listener& listener, int step) {
    const std::int64_t middle = step * hop;
    for (int i = 0; i < kChunkSize; ++i) {
      const std::int64_t from = middle - kChunkSize / 2 + i;
      const bool in_song = from >= 0 && from < length;
      listener.chunk[i] = in_song ? samples[from] * fade[i] : 0.0f;
    }
    listener.fft.run(listener.chunk, listener.waves);
    // The log makes quiet sounds count too, which is closer to how we hear.
    std::vector<float>& loudness = listener.loudness;
    for (std::size_t k = 0; k < loudness.size(); ++k) {
      loudness[k] = std::log1p(std::abs(listener.waves[k]));
    }
    for (std::vector<float>& pitches : listener.now) {
      std::copy_n(loudness.begin(), pitches.size(), pitches.begin());
    }
  };

  workers.for_each((steps + kStepsPerJob - 1) / kStepsPerJob, [&](int worker, int job) {
    Listener& listener = listeners[worker];
    const int first = job * kStepsPerJob;
    const int end = std::min(first + kStepsPerJob, steps);
    // A rise needs the step before it. Someone else had that one, unless this worker also did
    // the job before this one.
    if (listener.heard != first - 1) {
      listen(listener, first - 1);
      std::swap(listener.before, listener.now);
    }
    for (int step = first; step < end; ++step) {
      listen(listener, step);
      for (std::size_t n = 0; n < strengths.size(); ++n) {
        strengths[n][step] = total_rise(listener.before[n], listener.now[n]);
      }
      std::swap(listener.before, listener.now);
    }
    listener.heard = end - 1;
  });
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
