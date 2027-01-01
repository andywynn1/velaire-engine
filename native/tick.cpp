#include "tick.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace velaire {

std::vector<float> make_tick(int sample_rate) {
  std::vector<float> samples(static_cast<std::size_t>(std::lround(0.04 * sample_rate)));
  const double length = static_cast<double>(samples.size());
  for (std::size_t i = 0; i < samples.size(); ++i) {
    const double sec = static_cast<double>(i) / sample_rate;
    const double fade = std::exp(-sec * 120.0) * (1.0 - static_cast<double>(i) / length);
    const double body = std::sin(2.0 * std::numbers::pi * 1100.0 * sec) +
                        0.5 * std::sin(2.0 * std::numbers::pi * 2750.0 * sec);
    samples[i] = static_cast<float>(0.6 * fade * body);
  }
  return samples;
}

TickMatch find_tick(const std::vector<float>& recording, const std::vector<float>& tick,
                    std::int64_t from, std::int64_t to) {
  const std::int64_t size = static_cast<std::int64_t>(tick.size());
  from = std::max<std::int64_t>(from, 0);
  to = std::min(to, static_cast<std::int64_t>(recording.size()) - size + 1);

  double tick_energy = 0.0;
  for (const float sample : tick) tick_energy += static_cast<double>(sample) * sample;

  TickMatch best;
  for (std::int64_t start = from; start < to; ++start) {
    double product = 0.0;
    double energy = 0.0;
    for (std::int64_t i = 0; i < size; ++i) {
      const double heard = recording[static_cast<std::size_t>(start + i)];
      product += heard * tick[static_cast<std::size_t>(i)];
      energy += heard * heard;
    }
    // A speaker or microphone can flip the wave upside down, so the sign doesn't matter.
    const double likeness =
        energy > 0.0 ? std::abs(product) / std::sqrt(energy * tick_energy) : 0.0;
    if (likeness > best.likeness) best = {.start_frame = start, .likeness = likeness};
  }
  return best;
}

}  // namespace velaire
