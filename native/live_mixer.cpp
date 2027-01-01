#include "live_mixer.hpp"

#include <algorithm>
#include <cstddef>

namespace velaire {

void LiveMixer::fill(float* out, int channels, int frames,
                     std::int64_t speaker_ns) noexcept VELAIRE_REALTIME {
  Command command;
  while (commands_.pop(command)) {
    mixer_.apply(command);
    // Every hitsound here is asked for "right away", so it starts at frame 0 of this block.
    if (command.type == CommandType::PlayHitsound) hits_.push(speaker_ns);
  }

  for (int done = 0; done < frames;) {
    const int count = std::min(frames - done, kMaxFrames);
    mixer_.render(left_.data(), right_.data(), count);
    for (int i = 0; i < count; ++i) {
      float* frame = out + static_cast<std::ptrdiff_t>(done + i) * channels;
      if (channels == 1) {
        frame[0] = 0.5f * (left_[i] + right_[i]);
        continue;
      }
      frame[0] = left_[i];
      frame[1] = right_[i];
      for (int channel = 2; channel < channels; ++channel) frame[channel] = 0.0f;
    }
    done += count;
  }
}

}  // namespace velaire
