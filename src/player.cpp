#include "velaire/player.hpp"

namespace velaire {

void SongPlayer::load(const float* left, const float* right,
                      std::int64_t length_frames, int sample_rate) {
  left_ = left;
  right_ = right;
  length_frames_ = length_frames;
  position_frames_ = 0;
  sample_rate_ = sample_rate;
}

std::int64_t SongPlayer::frames_left() const {
  const std::int64_t remaining = length_frames_ - position_frames_;
  return remaining > 0 ? remaining : 0;
}

void SongPlayer::render(float* out_left, float* out_right, int frames) {
  for (int i = 0; i < frames; ++i) {
    if (frames_left() > 0 && left_ != nullptr && right_ != nullptr) {
      out_left[i] = left_[position_frames_];
      out_right[i] = right_[position_frames_];
      ++position_frames_;
    } else {
      out_left[i] = 0.0f;
      out_right[i] = 0.0f;
    }
  }
}

std::int64_t SongPlayer::position_us() const {
  if (sample_rate_ <= 0) return 0;
  return position_frames_ * 1'000'000 / sample_rate_;
}

}  // namespace velaire
