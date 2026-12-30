#pragma once

#include <cstdint>

namespace velaire {

// Plays one song by copying it into the small blocks the browser asks for.
//
// A sample is one number that says where the speaker should be.
// A frame is one left sample and one right sample for the same moment.
class SongPlayer {
 public:
  // Points the player at a decoded song and goes back to the start.
  // The player does not copy the song, so the samples must stay in memory.
  void load(const float* left, const float* right, std::int64_t length_frames,
            int sample_rate);

  // How many frames of the song have not been played yet.
  std::int64_t frames_left() const;

  // Fills out_left and out_right with the next `frames` frames of the song.
  // After the song ends, the rest of the block is silence (0.0f).
  // Runs on the audio thread: no memory allocation, no locks, no printing.
  void render(float* out_left, float* out_right, int frames);

  // How far into the song we are, in whole microseconds.
  std::int64_t position_us() const;

 private:
  const float* left_ = nullptr;
  const float* right_ = nullptr;
  std::int64_t length_frames_ = 0;
  std::int64_t position_frames_ = 0;  // the next frame to play
  int sample_rate_ = 48'000;          // frames per second
};

}  // namespace velaire
