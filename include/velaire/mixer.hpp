#pragma once

#include <array>
#include <cstdint>

#include "velaire/player.hpp"

namespace velaire {

enum class CommandType : std::int32_t {
  PlayHitsound,       // uses start_frame
  SetSongVolume,      // uses volume
  SetHitsoundVolume,  // uses volume
};

// One message from the page to the audio thread. It travels through the ring buffer.
struct Command {
  CommandType type = CommandType::PlayHitsound;
  float volume = 1.0f;           // 0 is silent, 1 is full volume
  std::int64_t start_frame = 0;  // when to start, counted from the first frame of the song
};

// Adds the song and the hitsounds together into the blocks the browser asks for.
// Everything here runs on the audio thread: no memory allocation, no locks, no printing.
class Mixer {
 public:
  static constexpr int kMaxVoices = 16;  // hitsounds that can sound at the same time

  // Setup, before any sound plays. The mixer does not copy the samples, so they
  // must stay in memory. load_song also goes back to frame 0 and stops all hitsounds.
  void load_song(const float* left, const float* right, std::int64_t length_frames, int sample_rate);
  void load_hitsound(const float* samples, std::int64_t length_frames);  // same sound in both ears

  // Does what one command says. A start_frame that already passed means "right
  // away", at the start of the next block. With every voice busy, the hitsound is dropped.
  void apply(const Command& command);

  // Fills out_left and out_right with the next `frames` frames of song plus hitsounds.
  void render(float* out_left, float* out_right, int frames);

  std::int64_t frames_left() const { return song_.frames_left(); }

 private:
  // A voice is one hitsound that is playing or waiting to start.
  struct Voice {
    bool active = false;
    std::int64_t start_frame = 0;
  };

  SongPlayer song_;
  const float* hitsound_ = nullptr;
  std::int64_t hitsound_frames_ = 0;
  float song_volume_ = 1.0f;
  float hitsound_volume_ = 1.0f;
  std::int64_t next_frame_ = 0;  // the first frame of the next block
  std::array<Voice, kMaxVoices> voices_{};
};

}  // namespace velaire
