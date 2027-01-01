#pragma once

#include <array>
#include <cstdint>

#include "velaire/mixer.hpp"
#include "velaire/ring_buffer.hpp"

// Tells Clang 20 and newer that a function must never wait. With -fsanitize=realtime the
// program then stops at the first malloc, lock or blocking system call inside it.
#if defined(__clang__) && __clang_major__ >= 20
#define VELAIRE_REALTIME [[clang::nonblocking]]
#else
#define VELAIRE_REALTIME
#endif

namespace velaire {

// The engine the way a native program uses it: the same mixer and ring buffer as in the
// browser, in a shape that fits any audio system. It knows nothing about CoreAudio.
//
// One thread calls push() and next_hit(). The audio thread calls fill().
class LiveMixer {
 public:
  static constexpr int kMaxFrames = 512;  // mixed at once. Bigger blocks are done in pieces.

  // Setup, before the audio starts.
  void load_song(const float* left, const float* right, std::int64_t frames, int sample_rate) {
    mixer_.load_song(left, right, frames, sample_rate);
  }
  void load_hitsound(const float* samples, std::int64_t frames) {
    mixer_.load_hitsound(samples, frames);
  }

  // Sends one command to the audio thread. Returns false if 64 are already waiting.
  bool push(const Command& command) { return commands_.push(command); }

  // When the next hitsound reached the speakers, in the order they were asked for.
  // Returns false if the audio thread has not started another one yet.
  bool next_hit(std::int64_t& speaker_ns) { return hits_.pop(speaker_ns); }

  // Fills one block. `out` holds the channels side by side: left, right, left, right.
  // speaker_ns is when the first frame of this block reaches the speakers.
  void fill(float* out, int channels, int frames, std::int64_t speaker_ns) noexcept VELAIRE_REALTIME;

 private:
  Mixer mixer_;
  RingBuffer<Command, 64> commands_;
  RingBuffer<std::int64_t, 256> hits_;
  std::array<float, kMaxFrames> left_{};
  std::array<float, kMaxFrames> right_{};
};

}  // namespace velaire
