#include "velaire/mixer.hpp"

#include <algorithm>

namespace velaire {

void Mixer::load_song(const float* left, const float* right, std::int64_t length_frames,
                      int sample_rate) {
  song_.load(left, right, length_frames, sample_rate);
  next_frame_ = 0;
  voices_.fill({});
}

void Mixer::load_hitsound(const float* samples, std::int64_t length_frames) {
  hitsound_ = samples;
  hitsound_frames_ = length_frames;
}

void Mixer::apply(const Command& command) {
  if (command.type == CommandType::SetSongVolume) {
    song_volume_ = command.volume;
  } else if (command.type == CommandType::SetHitsoundVolume) {
    hitsound_volume_ = command.volume;
  } else if (command.type == CommandType::PlayHitsound) {
    for (auto& voice : voices_) {
      if (!voice.active) {
        voice.active = true;
        voice.start_frame = std::max(command.start_frame, next_frame_);
        break;  // one command starts one hitsound
      }
    }
  }
}

void Mixer::render(float* out_left, float* out_right, int frames) {
  song_.render(out_left, out_right, frames);  // the song goes in first
  for (int i = 0; i < frames; ++i) {
    out_left[i] *= song_volume_;
    out_right[i] *= song_volume_;
  }

  // Then add every hitsound that is playing.
  for (auto& voice : voices_) {
    if (!voice.active) continue;
    for (int i = 0; i < frames; ++i) {
      const std::int64_t position = next_frame_ + i - voice.start_frame;
      if (position < 0) continue;  // starts later in this block, or in a later one
      if (position >= hitsound_frames_) {
        voice.active = false;
        break;
      }
      float sample = hitsound_ ? hitsound_[position] : 0.0f;
      out_left[i] += sample * hitsound_volume_;
      out_right[i] += sample * hitsound_volume_;
    }
  }

  // A speaker can't go past -1 or 1.
  for (int i = 0; i < frames; ++i) {
    out_left[i] = std::clamp(out_left[i], -1.0f, 1.0f);
    out_right[i] = std::clamp(out_right[i], -1.0f, 1.0f);
  }

  next_frame_ += frames;
}

}  // namespace velaire
