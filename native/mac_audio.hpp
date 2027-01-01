// Sound in and out on a Mac, straight from CoreAudio's lowest level: the hardware layer
// calls our function once per block, on a thread that it runs at real-time priority.
#pragma once

#include <CoreAudio/CoreAudio.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "live_mixer.hpp"

namespace velaire {

// Now, in nanoseconds since the Mac started. Key presses and audio blocks use this clock too.
std::int64_t now_ns();

// What macOS says about a speaker or a microphone.
struct DeviceInfo {
  AudioDeviceID id = kAudioObjectUnknown;
  std::string name;
  bool built_in = false;
  int sample_rate = 0;
  int channels = 0;
  int min_buffer = 0;
  int max_buffer = 0;
  // Delays in frames. CoreAudio's block times already include the safety offset.
  int device_latency = 0;
  int stream_latency = 0;
  int safety_offset = 0;
  // What an audio unit reports. Chrome adds this on top of the other two, and it may count
  // the device's delay a second time.
  double unit_latency_ms = 0.0;

  std::int64_t latency_ns() const;
};

DeviceInfo default_output();
DeviceInfo default_input();

// Plays a LiveMixer through the speakers. Make one, call start() once, and keep it around.
class MacOutput {
 public:
  MacOutput(const DeviceInfo& device, LiveMixer& live) : device_(device), live_(live) {}
  ~MacOutput() { stop(); }
  MacOutput(const MacOutput&) = delete;
  MacOutput& operator=(const MacOutput&) = delete;

  void start(int buffer_frames);
  void stop();

  int buffer_frames() const { return buffer_frames_; }  // what macOS really gave us

  struct Health {
    long blocks = 0;
    long too_late = 0;     // times macOS said a block missed its deadline
    long gaps = 0;         // times the speaker clock jumped over frames we never filled
    long allocations = 0;  // malloc, free and realloc calls inside our audio function
  };
  Health health() const;

  // How long our audio function took, for each block. Call it after stop().
  std::vector<std::int64_t> block_times_ns() const;

 private:
  static OSStatus on_block(AudioObjectID, const AudioTimeStamp*, const AudioBufferList*,
                           const AudioTimeStamp*, AudioBufferList* out,
                           const AudioTimeStamp* out_time, void* self) noexcept;
  static OSStatus on_too_late(AudioObjectID, UInt32, const AudioObjectPropertyAddress*,
                              void* self) noexcept;

  DeviceInfo device_;
  LiveMixer& live_;
  AudioDeviceIOProcID callback_ = nullptr;
  int buffer_frames_ = 0;
  std::int64_t latency_ns_ = 0;

  // The audio thread writes these. block_times_ gets its full size before the start.
  std::vector<std::int64_t> block_times_;
  double next_sample_ = -1.0;
  std::atomic<long> blocks_{0};
  std::atomic<long> gaps_{0};
  std::atomic<long> too_late_{0};
  long allocations_before_ = 0;
};

// Records the microphone into memory. Nothing is saved to a file.
class MacInput {
 public:
  explicit MacInput(const DeviceInfo& device) : device_(device) {}
  ~MacInput() { stop(); }
  MacInput(const MacInput&) = delete;
  MacInput& operator=(const MacInput&) = delete;

  void start(int max_seconds);
  void stop();

  bool full() const { return full_.load(std::memory_order_relaxed); }

  // Call these after stop().
  std::vector<float> recording() const;
  std::int64_t frame_to_ns(std::int64_t frame) const;  // when that sound was at the microphone
  std::int64_t ns_to_frame(std::int64_t ns) const;

 private:
  struct Block {
    std::int64_t first_frame;
    std::int64_t ns;
  };
  static OSStatus on_block(AudioObjectID, const AudioTimeStamp*, const AudioBufferList* in,
                           const AudioTimeStamp* in_time, AudioBufferList*, const AudioTimeStamp*,
                           void* self) noexcept;

  DeviceInfo device_;
  AudioDeviceIOProcID callback_ = nullptr;
  std::vector<float> samples_;
  std::vector<Block> blocks_;
  std::atomic<std::int64_t> frames_{0};
  std::atomic<std::int64_t> block_count_{0};
  std::atomic<bool> full_{false};
};

// True if the malloc counter sees a malloc. Without that, a count of 0 means nothing.
bool malloc_counter_works();

// Reads any sound file macOS can open, at the speaker's sample rate.
struct Song {
  std::vector<float> left;
  std::vector<float> right;
};
Song read_song(const std::string& path, int sample_rate);

}  // namespace velaire
