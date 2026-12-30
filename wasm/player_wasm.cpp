// The functions the audio thread and the page can call. Keep playback logic out of this file.
//
// This is built twice. With shared memory, the page and the audio thread each run
// their own copy of this code on the same memory: the page loads the song and
// pushes commands, and the audio thread renders. Without it, the audio thread does it all.
#include "velaire/mixer.hpp"
#include "velaire/ring_buffer.hpp"

#include <emscripten/emscripten.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

constexpr int kBlockFrames = 128;  // how many frames the browser asks for at once

std::vector<float> song_left;
std::vector<float> song_right;
std::vector<float> hitsound;
std::array<float, kBlockFrames> block_left;
std::array<float, kBlockFrames> block_right;
velaire::Mixer mixer;
velaire::RingBuffer<velaire::Command, 64> commands;

// The page and the audio thread can't use the same stack (the memory for local
// variables), so the audio thread gets this one.
alignas(16) std::array<std::byte, 64 * 1024> audio_stack;

}  // namespace

// Setup, before any sound plays: make room for a song and a hitsound and point the
// mixer at them. JavaScript then copies the samples into the three buffers.
extern "C" EMSCRIPTEN_KEEPALIVE void velaire_player_load(int song_frames, int hitsound_frames,
                                                         int sample_rate) {
  song_left.resize(static_cast<std::size_t>(song_frames));
  song_right.resize(static_cast<std::size_t>(song_frames));
  hitsound.resize(static_cast<std::size_t>(hitsound_frames));
  mixer.load_song(song_left.data(), song_right.data(), song_frames, sample_rate);
  mixer.load_hitsound(hitsound.data(), hitsound_frames);
}

extern "C" EMSCRIPTEN_KEEPALIVE float* velaire_player_song_left() { return song_left.data(); }
extern "C" EMSCRIPTEN_KEEPALIVE float* velaire_player_song_right() { return song_right.data(); }
extern "C" EMSCRIPTEN_KEEPALIVE float* velaire_player_hitsound() { return hitsound.data(); }
extern "C" EMSCRIPTEN_KEEPALIVE float* velaire_player_block_left() { return block_left.data(); }
extern "C" EMSCRIPTEN_KEEPALIVE float* velaire_player_block_right() { return block_right.data(); }

// A stack grows down, so it starts at the end.
extern "C" EMSCRIPTEN_KEEPALIVE std::byte* velaire_player_audio_stack() {
  return audio_stack.data() + audio_stack.size();
}

// Sends one command to the audio thread. Returns false if 64 are already waiting.
extern "C" EMSCRIPTEN_KEEPALIVE bool velaire_player_push(int type, float volume, double start_frame) {
  return commands.push({.type = static_cast<velaire::CommandType>(type),
                        .volume = volume,
                        .start_frame = static_cast<std::int64_t>(start_frame)});
}

// Called about 375 times a second. Returns how many frames of the song are left.
extern "C" EMSCRIPTEN_KEEPALIVE double velaire_player_render() {
  velaire::Command command;
  while (commands.pop(command)) mixer.apply(command);
  mixer.render(block_left.data(), block_right.data(), kBlockFrames);
  return static_cast<double>(mixer.frames_left());
}
