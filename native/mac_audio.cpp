#include "mac_audio.hpp"

#include <AudioToolbox/AudioToolbox.h>
#include <malloc/malloc.h>
#include <mach/mach_time.h>
#include <pthread.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <thread>

// macOS calls this function, if it is set, for every malloc, free and realloc in the program.
// Apple's own memory tools use it. It is not in a public header.
extern "C" {
typedef void(malloc_logger_t)(std::uint32_t type, std::uintptr_t, std::uintptr_t, std::uintptr_t,
                              std::uintptr_t result, std::uint32_t frames_to_skip);
extern malloc_logger_t* malloc_logger;
}

namespace velaire {
namespace {

void check(OSStatus status, const char* what) {
  if (status != noErr) {
    throw std::runtime_error(std::string(what) + " failed (" + std::to_string(status) + ")");
  }
}

// Counts mallocs, but only those made on a thread that is inside our audio function.
std::atomic<pthread_t> watched_thread{nullptr};
std::atomic<long> watched_mallocs{0};

void count_malloc(std::uint32_t, std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t,
                  std::uint32_t) {
  if (watched_thread.load(std::memory_order_relaxed) == pthread_self()) {
    watched_mallocs.fetch_add(1, std::memory_order_relaxed);
  }
}

AudioObjectPropertyAddress address(AudioObjectPropertySelector what,
                                   AudioObjectPropertyScope scope) {
  return {.mSelector = what, .mScope = scope, .mElement = kAudioObjectPropertyElementMain};
}

template <typename T>
T read(AudioObjectID object, AudioObjectPropertySelector what, AudioObjectPropertyScope scope,
       T otherwise = {}) {
  const AudioObjectPropertyAddress where = address(what, scope);
  T value{};
  UInt32 size = sizeof(value);
  return AudioObjectGetPropertyData(object, &where, 0, nullptr, &size, &value) == noErr ? value
                                                                                     : otherwise;
}

// Asks a real audio unit, set up the way Chrome sets up its own.
double read_unit_latency_ms(AudioDeviceID device) {
  const AudioComponentDescription wanted{.componentType = kAudioUnitType_Output,
                                         .componentSubType = kAudioUnitSubType_HALOutput,
                                         .componentManufacturer = kAudioUnitManufacturer_Apple,
                                         .componentFlags = 0,
                                         .componentFlagsMask = 0};
  const AudioComponent component = AudioComponentFindNext(nullptr, &wanted);
  AudioUnit unit = nullptr;
  if (component == nullptr || AudioComponentInstanceNew(component, &unit) != noErr) return 0.0;
  AudioUnitSetProperty(unit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 0,
                       &device, sizeof(device));
  AudioUnitInitialize(unit);
  Float64 seconds = 0.0;
  UInt32 size = sizeof(seconds);
  AudioUnitGetProperty(unit, kAudioUnitProperty_Latency, kAudioUnitScope_Global, 0, &seconds,
                       &size);
  AudioUnitUninitialize(unit);
  AudioComponentInstanceDispose(unit);
  return seconds * 1000.0;
}

DeviceInfo describe(AudioObjectPropertySelector which, AudioObjectPropertyScope scope) {
  DeviceInfo info;
  info.id = read<AudioDeviceID>(kAudioObjectSystemObject, which, kAudioObjectPropertyScopeGlobal,
                                kAudioObjectUnknown);
  if (info.id == kAudioObjectUnknown) throw std::runtime_error("No speaker or microphone found");

  const CFStringRef name =
      read<CFStringRef>(info.id, kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal);
  if (name != nullptr) {
    char text[256] = "";
    CFStringGetCString(name, text, sizeof(text), kCFStringEncodingUTF8);
    info.name = text;
    CFRelease(name);
  }
  info.built_in = read<UInt32>(info.id, kAudioDevicePropertyTransportType,
                               kAudioObjectPropertyScopeGlobal) == kAudioDeviceTransportTypeBuiltIn;
  info.sample_rate = static_cast<int>(std::lround(read<Float64>(
      info.id, kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal)));
  const AudioValueRange range =
      read<AudioValueRange>(info.id, kAudioDevicePropertyBufferFrameSizeRange, scope);
  info.min_buffer = static_cast<int>(range.mMinimum);
  info.max_buffer = static_cast<int>(range.mMaximum);
  info.device_latency = static_cast<int>(read<UInt32>(info.id, kAudioDevicePropertyLatency, scope));
  info.safety_offset =
      static_cast<int>(read<UInt32>(info.id, kAudioDevicePropertySafetyOffset, scope));

  const AudioObjectPropertyAddress where = address(kAudioDevicePropertyStreams, scope);
  UInt32 size = 0;
  check(AudioObjectGetPropertyDataSize(info.id, &where, 0, nullptr, &size), "Listing streams");
  std::vector<AudioStreamID> streams(size / sizeof(AudioStreamID));
  if (streams.empty()) throw std::runtime_error(info.name + " has no audio stream");
  check(AudioObjectGetPropertyData(info.id, &where, 0, nullptr, &size, streams.data()),
        "Listing streams");
  info.stream_latency = static_cast<int>(
      read<UInt32>(streams[0], kAudioStreamPropertyLatency, kAudioObjectPropertyScopeGlobal));
  const auto format = read<AudioStreamBasicDescription>(
      streams[0], kAudioStreamPropertyVirtualFormat, kAudioObjectPropertyScopeGlobal);
  info.channels = static_cast<int>(format.mChannelsPerFrame);
  if (format.mFormatID != kAudioFormatLinearPCM || format.mBitsPerChannel != 32 ||
      (format.mFormatFlags & kAudioFormatFlagIsFloat) == 0 || info.sample_rate <= 0) {
    throw std::runtime_error(info.name + " does not use 32-bit float samples");
  }
  return info;
}

std::int64_t frames_to_ns(double frames, int sample_rate) {
  return std::llround(frames * 1e9 / sample_rate);
}

}  // namespace

std::int64_t now_ns() {
  return static_cast<std::int64_t>(AudioConvertHostTimeToNanos(mach_absolute_time()));
}

std::int64_t DeviceInfo::latency_ns() const {
  return frames_to_ns(device_latency + stream_latency, sample_rate);
}

DeviceInfo default_output() {
  DeviceInfo info =
      describe(kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeOutput);
  info.unit_latency_ms = read_unit_latency_ms(info.id);
  return info;
}

DeviceInfo default_input() {
  return describe(kAudioHardwarePropertyDefaultInputDevice, kAudioObjectPropertyScopeInput);
}

void MacOutput::start(int buffer_frames) {
  // This buffer size is only ours. Other programs keep their own.
  UInt32 frames =
      static_cast<UInt32>(std::clamp(buffer_frames, device_.min_buffer, device_.max_buffer));
  const AudioObjectPropertyAddress size =
      address(kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeGlobal);
  check(AudioObjectSetPropertyData(device_.id, &size, 0, nullptr, sizeof(frames), &frames),
        "Setting the buffer size");
  buffer_frames_ = static_cast<int>(read<UInt32>(device_.id, kAudioDevicePropertyBufferFrameSize,
                                                 kAudioObjectPropertyScopeGlobal));
  if (buffer_frames_ <= 0) throw std::runtime_error("macOS did not report a buffer size");

  latency_ns_ = device_.latency_ns();
  block_times_.assign(static_cast<std::size_t>(600LL * device_.sample_rate / buffer_frames_), 0);
  malloc_logger = count_malloc;
  allocations_before_ = watched_mallocs.load();

  const AudioObjectPropertyAddress late =
      address(kAudioDeviceProcessorOverload, kAudioObjectPropertyScopeGlobal);
  check(AudioObjectAddPropertyListener(device_.id, &late, on_too_late, this), "Watching for dropouts");
  check(AudioDeviceCreateIOProcID(device_.id, on_block, this, &callback_), "Adding the callback");
  check(AudioDeviceStart(device_.id, callback_), "Starting the speakers");
}

void MacOutput::stop() {
  if (callback_ == nullptr) return;
  AudioDeviceStop(device_.id, callback_);
  // Let a block that is still running finish before anything it uses goes away.
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  AudioDeviceDestroyIOProcID(device_.id, callback_);
  const AudioObjectPropertyAddress late =
      address(kAudioDeviceProcessorOverload, kAudioObjectPropertyScopeGlobal);
  AudioObjectRemovePropertyListener(device_.id, &late, on_too_late, this);
  callback_ = nullptr;
}

// The audio thread. No malloc, no locks, no printing and no system calls: reading the clock
// is one CPU instruction, and the counters are plain atomics.
OSStatus MacOutput::on_block(AudioObjectID, const AudioTimeStamp*, const AudioBufferList*,
                             const AudioTimeStamp*, AudioBufferList* out,
                             const AudioTimeStamp* out_time, void* self_pointer) noexcept {
  const std::int64_t start_ns = now_ns();
  auto* self = static_cast<MacOutput*>(self_pointer);
  watched_thread.store(pthread_self(), std::memory_order_relaxed);

  AudioBuffer& buffer = out->mBuffers[0];
  const int channels = static_cast<int>(buffer.mNumberChannels);
  const int frames = static_cast<int>(buffer.mDataByteSize / (sizeof(float) * buffer.mNumberChannels));

  if (self->next_sample_ >= 0.0 && out_time->mSampleTime > self->next_sample_ + 0.5) {
    self->gaps_.fetch_add(1, std::memory_order_relaxed);
  }
  self->next_sample_ = out_time->mSampleTime + frames;

  // mHostTime is when the hardware takes the first frame. Its own delay comes after that.
  const std::int64_t speaker_ns =
      static_cast<std::int64_t>(AudioConvertHostTimeToNanos(out_time->mHostTime)) +
      self->latency_ns_;
  self->live_.fill(static_cast<float*>(buffer.mData), channels, frames, speaker_ns);
  for (UInt32 i = 1; i < out->mNumberBuffers; ++i) {
    std::memset(out->mBuffers[i].mData, 0, out->mBuffers[i].mDataByteSize);
  }

  watched_thread.store(nullptr, std::memory_order_relaxed);
  const long block = self->blocks_.load(std::memory_order_relaxed);
  if (static_cast<std::size_t>(block) < self->block_times_.size()) {
    self->block_times_[static_cast<std::size_t>(block)] = now_ns() - start_ns;
  }
  self->blocks_.store(block + 1, std::memory_order_release);
  return noErr;
}

OSStatus MacOutput::on_too_late(AudioObjectID, UInt32, const AudioObjectPropertyAddress*,
                                void* self) noexcept {
  static_cast<MacOutput*>(self)->too_late_.fetch_add(1, std::memory_order_relaxed);
  return noErr;
}

MacOutput::Health MacOutput::health() const {
  return {.blocks = blocks_.load(std::memory_order_acquire),
          .too_late = too_late_.load(),
          .gaps = gaps_.load(),
          .allocations = watched_mallocs.load() - allocations_before_};
}

std::vector<std::int64_t> MacOutput::block_times_ns() const {
  const std::size_t count =
      std::min(static_cast<std::size_t>(blocks_.load(std::memory_order_acquire)), block_times_.size());
  return {block_times_.begin(), block_times_.begin() + static_cast<std::ptrdiff_t>(count)};
}

void MacInput::start(int max_seconds) {
  samples_.assign(static_cast<std::size_t>(max_seconds) * device_.sample_rate, 0.0f);
  blocks_.assign(samples_.size() / 16 + 1, {});
  check(AudioDeviceCreateIOProcID(device_.id, on_block, this, &callback_), "Adding the microphone");
  check(AudioDeviceStart(device_.id, callback_), "Starting the microphone");
}

void MacInput::stop() {
  if (callback_ == nullptr) return;
  AudioDeviceStop(device_.id, callback_);
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  AudioDeviceDestroyIOProcID(device_.id, callback_);
  callback_ = nullptr;
}

OSStatus MacInput::on_block(AudioObjectID, const AudioTimeStamp*, const AudioBufferList* in,
                            const AudioTimeStamp* in_time, AudioBufferList*, const AudioTimeStamp*,
                            void* self_pointer) noexcept {
  auto* self = static_cast<MacInput*>(self_pointer);
  if (in == nullptr || in->mNumberBuffers == 0) return noErr;
  const AudioBuffer& buffer = in->mBuffers[0];
  const auto* samples = static_cast<const float*>(buffer.mData);
  const auto channels = static_cast<std::int64_t>(buffer.mNumberChannels);
  const auto count = static_cast<std::int64_t>(buffer.mDataByteSize / (sizeof(float) * buffer.mNumberChannels));
  const std::int64_t first = self->frames_.load(std::memory_order_relaxed);
  const std::int64_t block = self->block_count_.load(std::memory_order_relaxed);
  if (first + count > static_cast<std::int64_t>(self->samples_.size()) ||
      block >= static_cast<std::int64_t>(self->blocks_.size())) {
    self->full_.store(true, std::memory_order_relaxed);
    return noErr;
  }
  for (std::int64_t i = 0; i < count; ++i) self->samples_[first + i] = samples[i * channels];
  self->blocks_[block] = {
      .first_frame = first,
      .ns = static_cast<std::int64_t>(AudioConvertHostTimeToNanos(in_time->mHostTime)) -
            self->device_.latency_ns()};
  self->frames_.store(first + count, std::memory_order_release);
  self->block_count_.store(block + 1, std::memory_order_release);
  return noErr;
}

std::vector<float> MacInput::recording() const {
  return {samples_.begin(), samples_.begin() + static_cast<std::ptrdiff_t>(frames_.load())};
}

// Both look up the block first, so a microphone clock that runs a little fast or slow never adds up.
std::int64_t MacInput::frame_to_ns(std::int64_t frame) const {
  const auto end = blocks_.begin() + static_cast<std::ptrdiff_t>(block_count_.load());
  auto after = std::upper_bound(blocks_.begin(), end, frame, [](std::int64_t value, const Block& block) {
    return value < block.first_frame;
  });
  if (after == blocks_.begin()) return 0;
  const Block& block = *(after - 1);
  return block.ns + frames_to_ns(static_cast<double>(frame - block.first_frame), device_.sample_rate);
}

std::int64_t MacInput::ns_to_frame(std::int64_t ns) const {
  const auto end = blocks_.begin() + static_cast<std::ptrdiff_t>(block_count_.load());
  auto after = std::upper_bound(blocks_.begin(), end, ns, [](std::int64_t value, const Block& block) {
    return value < block.ns;
  });
  if (after == blocks_.begin()) return 0;
  const Block& block = *(after - 1);
  return block.first_frame + (ns - block.ns) * device_.sample_rate / 1'000'000'000;
}

bool malloc_counter_works() {
  malloc_logger = count_malloc;
  const long before = watched_mallocs.load();
  watched_thread.store(pthread_self());
  void* volatile memory = std::malloc(64);
  std::free(memory);
  watched_thread.store(nullptr);
  return watched_mallocs.load() > before;
}

Song read_song(const std::string& path, int sample_rate) {
  const CFURLRef url = CFURLCreateFromFileSystemRepresentation(
      nullptr, reinterpret_cast<const UInt8*>(path.data()), static_cast<CFIndex>(path.size()), false);
  ExtAudioFileRef file = nullptr;
  const OSStatus opened = ExtAudioFileOpenURL(url, &file);
  CFRelease(url);
  check(opened, "Opening the song");

  // Ask for the samples the way the engine wants them: float, left and right apart.
  AudioStreamBasicDescription format{};
  format.mSampleRate = sample_rate;
  format.mFormatID = kAudioFormatLinearPCM;
  format.mFormatFlags =
      static_cast<AudioFormatFlags>(kAudioFormatFlagsNativeFloatPacked) | kAudioFormatFlagIsNonInterleaved;
  format.mBytesPerPacket = sizeof(float);
  format.mFramesPerPacket = 1;
  format.mBytesPerFrame = sizeof(float);
  format.mChannelsPerFrame = 2;
  format.mBitsPerChannel = 32;

  Song song;
  OSStatus status = ExtAudioFileSetProperty(file, kExtAudioFileProperty_ClientDataFormat,
                                            sizeof(format), &format);
  constexpr UInt32 kPiece = 65'536;
  std::vector<float> left(kPiece);
  std::vector<float> right(kPiece);
  while (status == noErr) {
    // AudioBufferList ends in an array of 1, so this makes room for the second one.
    struct {
      AudioBufferList list;
      AudioBuffer second;
    } buffers{};
    buffers.list.mNumberBuffers = 2;
    buffers.list.mBuffers[0] = {1, kPiece * sizeof(float), left.data()};
    (&buffers.list.mBuffers[0])[1] = {1, kPiece * sizeof(float), right.data()};
    UInt32 frames = kPiece;
    status = ExtAudioFileRead(file, &frames, &buffers.list);
    if (status != noErr || frames == 0) break;
    song.left.insert(song.left.end(), left.begin(), left.begin() + frames);
    song.right.insert(song.right.end(), right.begin(), right.begin() + frames);
  }
  ExtAudioFileDispose(file);
  check(status, "Reading the song");
  return song;
}

}  // namespace velaire
