#include "bench.hpp"

#include <algorithm>

namespace velaire {

std::int64_t percentile(std::vector<std::int64_t> samples, int percent) {
  // Handle empty samples
  if (samples.empty()) return 0;

  // Clamp percent to [1, 100]
  if (percent < 1) percent = 1;
  if (percent > 100) percent = 100;

  // Smallest first. samples is a copy, so the caller's list stays as it was.
  std::sort(samples.begin(), samples.end());

  // Calculate the position, rounding up
  std::size_t n = samples.size();
  std::size_t pos = (n * percent + 99) / 100;

  // Return the sample at that position (1-based index)
  return samples[pos - 1];
}

}  // namespace velaire
