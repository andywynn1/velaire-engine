#pragma once

#include <cstdint>
#include <vector>

namespace velaire {

// The game's hitsound, the same math as on the website.
std::vector<float> make_tick(int sample_rate);

struct TickMatch {
  std::int64_t start_frame = -1;  // where the tick starts in the recording
  double likeness = 0.0;          // 1 is exactly the tick, 0 is nothing like it
};

// Finds the tick in frames [from, to) of a recording. It slides the tick along and keeps the
// place where the two look most alike, so steady noise matters little.
TickMatch find_tick(const std::vector<float>& recording, const std::vector<float>& tick,
                    std::int64_t from, std::int64_t to);

}  // namespace velaire
