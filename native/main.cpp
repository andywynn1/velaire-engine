// The engine as a Mac program, without a browser. It is for playing a song with hitsounds
// and for measuring how long a sound takes. Run it with scripts/native.sh.
//
//   velaire_native silent [buffer]             every buffer size, or one for longer, no sound
//   velaire_native keys <buffer> <presses>     a window that ticks when you press a key
//   velaire_native mic <buffer> [chrome]       the microphone checks the program, and Chrome too
//   velaire_native play <song> [buffer]        plays a song, and ticks when you press a key
#include <time.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "bench.hpp"
#include "key_window.hpp"
#include "live_mixer.hpp"
#include "mac_audio.hpp"
#include "mic_permission.hpp"
#include "tick.hpp"

namespace {

using namespace velaire;

constexpr int kSilentAsks = 1'000;
constexpr int kMicAsks = 60;
constexpr int kMicSeconds = 60;      // room for the recording
constexpr int kChromeSeconds = 300;  // the same, with time for the Chrome part
constexpr double kLikeness = 0.5;       // below this, the microphone didn't hear the tick
constexpr std::int64_t kListen_ns = 150'000'000;  // how long after asking to look for it

struct Hit {
  std::int64_t pressed_ns = 0;  // only with a real key
  std::int64_t asked_ns = 0;    // our code asked for the sound
  std::int64_t speaker_ns = 0;  // macOS says it reached the speaker
};

// A made-up quiet song of 4 minutes, so the mixer reads as much memory as in a game.
Song make_song(int sample_rate) {
  Song song;
  song.left.resize(static_cast<std::size_t>(240) * sample_rate);
  for (std::size_t i = 0; i < song.left.size(); ++i) {
    song.left[i] = 0.1f * static_cast<float>(std::sin(static_cast<double>(i) * 0.02));
  }
  song.right = song.left;
  return song;
}

// Everything that has to stay in memory while the sound runs.
struct Player {
  Song song;
  std::vector<float> tick;
  LiveMixer live;
  MacOutput output;

  Player(const DeviceInfo& device, Song loaded, float song_volume, float tick_volume)
      : song(std::move(loaded)), tick(make_tick(device.sample_rate)), output(device, live) {
    live.load_song(song.left.data(), song.right.data(), static_cast<std::int64_t>(song.left.size()),
                   device.sample_rate);
    live.load_hitsound(tick.data(), static_cast<std::int64_t>(tick.size()));
    live.push({.type = CommandType::SetSongVolume, .volume = song_volume});
    live.push({.type = CommandType::SetHitsoundVolume, .volume = tick_volume});
  }

  void ask(std::vector<Hit>& hits, std::int64_t pressed_ns = 0) {
    const std::int64_t asked_ns = now_ns();
    if (live.push({.type = CommandType::PlayHitsound})) {
      hits.push_back({.pressed_ns = pressed_ns, .asked_ns = asked_ns});
    }
  }

  // Fills in the speaker times. They come back in the order of the asks.
  void collect(std::vector<Hit>& hits, std::size_t& done) {
    std::int64_t speaker_ns = 0;
    while (done < hits.size() && live.next_hit(speaker_ns)) hits[done++].speaker_ns = speaker_ns;
  }
};

// Keeps every CPU core busy while it exists.
class BusyCpu {
 public:
  explicit BusyCpu(bool on) {
    for (unsigned i = 0; on && i < std::thread::hardware_concurrency(); ++i) {
      threads_.emplace_back([this] {
        volatile double value = 1.0;
        while (!stop_.load(std::memory_order_relaxed)) value = value * 1.000001 + 0.1;
      });
    }
  }
  ~BusyCpu() {
    stop_ = true;
    for (std::thread& thread : threads_) thread.join();
  }

 private:
  std::atomic<bool> stop_{false};
  std::vector<std::thread> threads_;
};

void sleep_ms(double ms) { std::this_thread::sleep_for(std::chrono::duration<double, std::milli>(ms)); }

double ms(std::int64_t ns) { return static_cast<double>(ns) / 1e6; }

// p50, p99 and the worst, in ms.
std::string spread(const std::vector<std::int64_t>& ns) {
  if (ns.empty()) return "no data | no data | no data";
  char text[96];
  std::snprintf(text, sizeof(text), "%.2f | %.2f | %.2f", ms(percentile(ns, 50)),
                ms(percentile(ns, 99)), ms(percentile(ns, 100)));
  return text;
}

void print_row(const char* name, const std::vector<std::int64_t>& ns) {
  std::printf("| %s | %s | %zu |\n", name, spread(ns).c_str(), ns.size());
}

void print_device(const char* what, const DeviceInfo& device) {
  const auto in_ms = [&](int frames) { return frames * 1000.0 / device.sample_rate; };
  std::printf("- %s: %s, %d Hz, %d channels, buffers from %d to %d frames\n", what,
              device.name.c_str(), device.sample_rate, device.channels, device.min_buffer,
              device.max_buffer);
  std::printf("- Delay macOS reports for it: %.2f ms (device %.2f, stream %.2f). "
              "Safety offset %.2f ms, already in the block times.\n",
              ms(device.latency_ns()), in_ms(device.device_latency), in_ms(device.stream_latency),
              in_ms(device.safety_offset));
}

void warn_if_not_optimized() {
#ifndef __OPTIMIZE__
  std::printf("- WARNING: this build is not optimized. Use scripts/native.sh.\n");
#endif
}

// With only_buffer set, it measures just that size, 10 times as long.
void run_silent(int only_buffer) {
  const DeviceInfo device = default_output();
  const bool counter_works = malloc_counter_works();
  const int asks = only_buffer > 0 ? 10 * kSilentAsks : kSilentAsks;
  const std::vector<int> buffers =
      only_buffer > 0 ? std::vector<int>{only_buffer} : std::vector<int>{16, 32, 64, 128, 256};
  std::printf("## %s, with no sound\n\n", only_buffer > 0 ? "A longer run" : "Every buffer size");
  warn_if_not_optimized();
  print_device("Speaker", device);
  std::printf("- An audio unit reports %.2f ms. Chrome adds that to the delay above.\n",
              device.unit_latency_ms);
  std::printf("- malloc counter: %s\n", counter_works ? "works" : "DOES NOT WORK, ignore its column");
  std::printf("- \"Busy\" means every CPU core is at 100%% the whole time.\n\n");
  std::printf("| Buffer (frames) | Computer | Ask to speaker p50 (ms) | p99 | max | Hitsounds | "
              "Our code per block, p99 (us) | Blocks | Missed deadlines | Gaps | mallocs |\n");
  std::printf("| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |\n");

  std::mt19937 random(2026);
  std::uniform_real_distribution<double> wait_ms(6.0, 10.0);  // so asks don't line up with blocks
  int run = 0;
  for (const int buffer : buffers) {
    if (buffer < device.min_buffer) continue;
    for (const bool busy : {false, true}) {
      std::fprintf(stderr, "%d frames, %s, about %d seconds\n", buffer, busy ? "busy" : "quiet",
                   asks / 100 + 2);
      const BusyCpu load(busy);
      const auto player = std::make_unique<Player>(device, make_song(device.sample_rate), 0.0f, 0.0f);
      player->output.start(buffer);
      sleep_ms(1'000);
      std::vector<Hit> hits;
      hits.reserve(static_cast<std::size_t>(asks));
      std::size_t done = 0;
      for (int i = 0; i < asks; ++i) {
        player->ask(hits);
        sleep_ms(wait_ms(random));
        player->collect(hits, done);
      }
      sleep_ms(500);
      player->collect(hits, done);
      player->output.stop();

      std::vector<std::int64_t> delays;
      for (std::size_t i = 0; i < done; ++i) delays.push_back(hits[i].speaker_ns - hits[i].asked_ns);
      const MacOutput::Health health = player->output.health();
      const std::vector<std::int64_t> times = player->output.block_times_ns();
      std::printf("| %d | %s | %s | %zu | %.1f | %ld | %ld | %ld | %ld |\n",
                  player->output.buffer_frames(), busy ? "busy" : "quiet", spread(delays).c_str(), done,
                  static_cast<double>(percentile(times, 99)) / 1000.0, health.blocks, health.too_late,
                  health.gaps, health.allocations);
      std::fflush(stdout);
      ++run;
    }
  }
  if (run == 0) throw std::runtime_error("This speaker takes none of the buffer sizes");
}

void run_keys(int buffer, int presses) {
  const DeviceInfo device = default_output();
  Player player(device, make_song(device.sample_rate), 0.0f, 0.6f);
  std::vector<Hit> hits;
  hits.reserve(static_cast<std::size_t>(presses));
  std::size_t done = 0;
  player.output.start(buffer);
  run_key_window("Press any keys, one at a time, " + std::to_string(presses) +
                     " times. This window closes by itself.",
                 presses,
                 [&](std::int64_t pressed_ns) {
                   player.ask(hits, pressed_ns);
                   player.collect(hits, done);
                   return static_cast<int>(hits.size()) < presses;
                 });
  sleep_ms(300);
  player.collect(hits, done);
  player.output.stop();

  std::vector<std::int64_t> to_code, to_speaker, whole;
  for (std::size_t i = 0; i < done; ++i) {
    to_code.push_back(hits[i].asked_ns - hits[i].pressed_ns);
    to_speaker.push_back(hits[i].speaker_ns - hits[i].asked_ns);
    whole.push_back(hits[i].speaker_ns - hits[i].pressed_ns);
  }
  const MacOutput::Health health = player.output.health();
  std::printf("## Real key presses, native\n\n");
  warn_if_not_optimized();
  print_device("Speaker", device);
  std::printf("- Buffer: %d frames. Missed deadlines: %ld. Gaps: %ld. mallocs: %ld.\n\n",
              player.output.buffer_frames(), health.too_late, health.gaps, health.allocations);
  std::printf("| Native (ms) | p50 | p99 | max | presses |\n| --- | --- | --- | --- | --- |\n");
  print_row("Key press to our code", to_code);
  print_row("Our code to speaker", to_speaker);
  print_row("Key press to speaker", whole);
}

// The Mac's date and time minus our clock. The browser can only tell us dates and times.
std::int64_t wall_offset_ns() {
  std::int64_t best = 0;
  std::int64_t smallest = INT64_MAX;
  for (int i = 0; i < 100; ++i) {
    const std::int64_t before = now_ns();
    timespec wall{};
    clock_gettime(CLOCK_REALTIME, &wall);
    const std::int64_t after = now_ns();
    if (after - before < smallest) {
      smallest = after - before;
      best = wall.tv_sec * 1'000'000'000LL + wall.tv_nsec - before - (after - before) / 2;
    }
  }
  return best;
}

std::string read_clipboard() {
  FILE* pipe = popen("/usr/bin/pbpaste", "r");
  if (pipe == nullptr) throw std::runtime_error("Could not read the clipboard");
  std::string text;
  char piece[4096];
  for (std::size_t n = 0; (n = std::fread(piece, 1, sizeof(piece), pipe)) > 0;) text.append(piece, n);
  pclose(pipe);
  return text;
}

// The page's lines look like "ask 1798794092710.125 1798794092741.300".
std::vector<Hit> read_browser_hits(const std::string& report, std::int64_t offset_ns) {
  std::vector<Hit> hits;
  std::istringstream lines(report);
  for (std::string line; std::getline(lines, line);) {
    double asked = 0.0;
    double speaker = 0.0;
    if (std::sscanf(line.c_str(), "ask %lf %lf", &asked, &speaker) != 2) continue;
    hits.push_back({.asked_ns = std::llround(asked * 1e6) - offset_ns,
                    .speaker_ns = std::llround(speaker * 1e6) - offset_ns});
  }
  return hits;
}

void print_heard(const char* name, const std::vector<Hit>& hits, const MacInput& input,
                 const std::vector<float>& recording, const std::vector<float>& tick) {
  std::vector<std::int64_t> reported, heard, gap, likeness;
  for (const Hit& hit : hits) {
    const TickMatch match = find_tick(recording, tick, input.ns_to_frame(hit.asked_ns),
                                      input.ns_to_frame(hit.asked_ns + kListen_ns));
    likeness.push_back(std::llround(match.likeness * 100.0));
    if (match.likeness < kLikeness) continue;
    const std::int64_t heard_ns = input.frame_to_ns(match.start_frame);
    reported.push_back(hit.speaker_ns - hit.asked_ns);
    heard.push_back(heard_ns - hit.asked_ns);
    gap.push_back(heard_ns - hit.speaker_ns);
  }
  const auto typical = static_cast<long long>(percentile(likeness, 50));
  std::printf("- %s: heard %zu of %zu ticks, typical match %lld%%\n", name, heard.size(), hits.size(),
              typical);
  if (typical < std::llround(kLikeness * 100.0)) {
    std::printf("- Most of these ticks were not heard. Turn the volume up and run it again.\n");
  }
  std::printf("\n");
  std::printf("| %s (ms) | p50 | p99 | max | ticks |\n| --- | --- | --- | --- | --- |\n", name);
  print_row("Ask to speaker, as reported", reported);
  print_row("Ask to microphone, as heard", heard);
  print_row("Heard minus reported", gap);
  std::printf("\n");
}

// With chrome set, it also checks the ticks of the latency page in Chrome. That page is part
// of the website, not of this repo.
void run_mic(int buffer, bool chrome) {
  const DeviceInfo output = default_output();
  const DeviceInfo input = default_input();
  if (!output.built_in || !input.built_in) {
    throw std::runtime_error("Pick the MacBook's own speakers and microphone in the sound settings first");
  }
  ask_for_microphone();
  MacInput microphone(input);
  microphone.start(chrome ? kChromeSeconds : kMicSeconds);
  std::fprintf(stderr, "Listening\n");
  sleep_ms(1'500);
  const std::int64_t offset_before = wall_offset_ns();

  const auto player = std::make_unique<Player>(output, make_song(output.sample_rate), 0.0f, 0.6f);
  player->output.start(buffer);
  sleep_ms(1'000);
  std::mt19937 random(2026);
  std::uniform_real_distribution<double> wait_ms(230.0, 330.0);
  std::vector<Hit> native;
  std::size_t done = 0;
  for (int i = 1; i <= kMicAsks; ++i) {
    player->ask(native);
    sleep_ms(wait_ms(random));
    player->collect(native, done);
    if (i % 10 == 0) std::fprintf(stderr, "Tick %d of %d\n", i, kMicAsks);
  }
  player->output.stop();
  native.resize(done);
  if (native.empty()) throw std::runtime_error("The speakers never played a tick");

  if (chrome) {
    std::fprintf(stderr,
                 "\nNow Chrome. On the latency page (part of the website), click \"Play ticks\", wait for it\n"
                 "to finish, and click \"Copy results\". Then press Enter here. You have about 4 minutes.\n");
    std::string line;
    std::getline(std::cin, line);
  }
  const std::int64_t offset_after = wall_offset_ns();
  microphone.stop();
  if (microphone.full()) throw std::runtime_error("That took over 5 minutes. Run it again");

  std::fprintf(stderr, "Working it out\n");
  const std::vector<float> recording = microphone.recording();
  bool silent = true;
  for (const float sample : recording) silent = silent && sample == 0.0f;
  if (silent) {
    throw std::runtime_error("The microphone only gave silence. Check its input volume in the sound settings");
  }
  std::vector<Hit> browser;
  if (chrome) {
    browser = read_browser_hits(read_clipboard(), (offset_before + offset_after) / 2);
    if (browser.empty()) {
      throw std::runtime_error("The clipboard had no results from the website's latency page. Run it again, "
                               "or leave out \"chrome\"");
    }
  }
  const std::vector<float> tick = make_tick(input.sample_rate);

  std::printf("## Checked with the microphone\n\n");
  warn_if_not_optimized();
  print_device("Speaker", output);
  print_device("Microphone", input);
  std::printf("- The microphone's own reported delay is taken off. If that number is wrong, every\n"
              "  \"heard\" time is off by the same amount%s.\n",
              chrome ? ", and native minus Chrome is still right" : "");
  std::printf("- Native buffer: %d frames\n", player->output.buffer_frames());
  if (chrome) {
    std::printf("- Clock change between native and Chrome during the run: %.3f ms\n",
                ms(offset_after - offset_before));
  }
  print_heard("Native", native, microphone, recording, tick);
  if (chrome) print_heard("Chrome", browser, microphone, recording, tick);
}

void run_play(const std::string& path, int buffer) {
  const DeviceInfo device = default_output();
  Player player(device, read_song(path, device.sample_rate), 0.8f, 0.6f);
  std::vector<Hit> hits;
  std::size_t done = 0;
  player.output.start(buffer);
  run_key_window("Playing. Press keys for hitsounds, and Esc to stop.", 0, [&](std::int64_t pressed_ns) {
    player.ask(hits, pressed_ns);
    player.collect(hits, done);
    return true;
  });
  player.output.stop();
}

}  // namespace

int main(int argc, char** argv) {
  const std::vector<std::string> words(argv + 1, argv + argc);
  const std::string mode = words.empty() ? "" : words[0];
  const auto number = [&](std::size_t i, int otherwise) {
    if (words.size() <= i) return otherwise;
    const int value = std::atoi(words[i].c_str());
    if (value <= 0) throw std::runtime_error("\"" + words[i] + "\" should be a number above 0");
    return value;
  };
  try {
    if (mode == "silent") run_silent(number(1, 0));
    else if (mode == "keys") run_keys(number(1, 64), number(2, 100));
    else if (mode == "mic" && (words.size() < 3 || words[2] == "chrome")) {
      run_mic(number(1, 64), words.size() > 2);
    }
    else if (mode == "play" && words.size() > 1) run_play(words[1], number(2, 64));
    else {
      std::fprintf(stderr, "Use: silent [buffer] | keys <buffer> <presses> | mic <buffer> [chrome] | play <song> [buffer]\n");
      return 2;
    }
  } catch (const std::exception& error) {
    std::fprintf(stderr, "Could not finish: %s\n", error.what());
    return 1;
  }
}
