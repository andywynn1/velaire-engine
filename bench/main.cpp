// Times the engine and prints the results as Markdown. The same source runs on
// your computer and as WASM. Run both with: bash scripts/bench.sh
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

#include "bench.hpp"
#include "velaire/chart.hpp"
#include "velaire/fft.hpp"
#include "velaire/matcher.hpp"
#include "velaire/mixer.hpp"
#include "velaire/player.hpp"
#include "velaire/replay.hpp"

namespace {

using namespace velaire;

constexpr int kSampleRate = 48'000;
constexpr int kBlockFrames = 128;  // how many frames the browser asks for at once
constexpr int kSongSeconds = 180;
constexpr int kNoteCount = 2'000;

// The row that shows what the timing itself costs. It times work
// that does nothing, so no other row can be trusted below this number.
std::vector<std::int64_t> time_nothing() {
  return measure(1'000, 60'000, [] {}, [] {});
}

// Times every audio callback. One sample is one render call of kBlockFrames frames.
std::vector<std::int64_t> time_audio_callback(const std::vector<float>& left,
                                              const std::vector<float>& right) {
  std::array<float, kBlockFrames> out_left{};
  std::array<float, kBlockFrames> out_right{};
  SongPlayer player;
  player.load(left.data(), right.data(), static_cast<std::int64_t>(left.size()), kSampleRate);
  return measure(
      1'000, 60'000, [] {},
      [&] { player.render(out_left.data(), out_right.data(), kBlockFrames); });
}

// Times the mixer with `hitsound_count` hitsounds playing in every block.
std::vector<std::int64_t> time_mixing(const std::vector<float>& left, const std::vector<float>& right,
                                      int hitsound_count) {
  std::array<float, kBlockFrames> out_left{};
  std::array<float, kBlockFrames> out_right{};
  Mixer mixer;
  mixer.load_song(left.data(), right.data(), static_cast<std::int64_t>(left.size()), kSampleRate);
  // One block long, so each hitsound is over when the next block starts.
  mixer.load_hitsound(left.data(), kBlockFrames);
  return measure(
      1'000, 60'000,
      [&] {
        for (int i = 0; i < hitsound_count; ++i) mixer.apply({.type = CommandType::PlayHitsound});
      },
      [&] { mixer.render(out_left.data(), out_right.data(), kBlockFrames); });
}

// Times whole games. One sample is every key event of one game, because one key
// event is too fast for the clock. Puts the last game's score in final_score.
std::vector<std::int64_t> time_judging(const Chart& chart, const std::vector<ReplayEvent>& events,
                                       std::int64_t& final_score) {
  const NoteMatcher fresh(chart);
  NoteMatcher matcher = fresh;

  std::vector<std::int64_t> samples = measure(
      100, 2'000,
      [&] { matcher = fresh; },
      [&] {
        for (const ReplayEvent& event : events) {
          if (event.action == KeyAction::Press) {
            matcher.press(event.lane, event.time_us);
          } else {
            matcher.release(event.lane, event.time_us);
          }
        }
      });

  final_score = matcher.score_keeper().score();
  return samples;
}

// The same made-up numbers on every computer, so results can be compared.
std::mt19937 random_source(2026);
std::int64_t random_between(std::int64_t low, std::int64_t high) {
  return low + static_cast<std::int64_t>(random_source() % (high - low + 1));
}

std::vector<float> make_samples() {
  std::vector<float> samples(static_cast<std::size_t>(kSampleRate) * kSongSeconds);
  for (float& sample : samples) sample = static_cast<float>(random_between(-1'000, 1'000)) / 1'000.0f;
  return samples;
}

// About 11 notes a second. Every fourth note is a hold.
Chart make_chart() {
  Chart chart;
  for (int i = 0; i < kNoteCount; ++i) {
    chart.notes.push_back({.lane = i % chart.lane_count,
                           .time_us = 1'000'000 + i * std::int64_t{90'000},
                           .duration_us = i % 16 < 4 ? 200'000 : 0});
  }
  return chart;
}

// A decent player: every key is up to 60 ms early or late.
std::vector<ReplayEvent> make_events(const Chart& chart) {
  std::vector<ReplayEvent> events;
  for (const Note& note : chart.notes) {
    const std::int64_t down_us = note.time_us + random_between(-60'000, 60'000);
    const std::int64_t up_us =
        std::max(down_us + 30'000, note.time_us + note.duration_us + random_between(-60'000, 60'000));
    events.push_back({down_us, note.lane, KeyAction::Press});
    events.push_back({up_us, note.lane, KeyAction::Release});
  }
  std::stable_sort(events.begin(), events.end(),
                   [](const auto& a, const auto& b) { return a.time_us < b.time_us; });
  return events;
}

// One chunk of 2048 samples: the slow dft, then Fft, then the RealFft that the game uses.
std::vector<std::int64_t> time_slow_dft(const std::vector<Complex>& chunk) {
  std::vector<Complex> out;
  return measure(2, 50, [] {}, [&] { out = dft(chunk); });
}

std::vector<std::int64_t> time_fft(const std::vector<Complex>& chunk) {
  const Fft fft(static_cast<int>(chunk.size()));
  std::vector<Complex> data;
  return measure(1'000, 20'000, [&] { data = chunk; }, [&] { fft.run(data); });
}

std::vector<std::int64_t> time_real_fft(const std::vector<float>& chunk, bool simd) {
  RealFft fft(static_cast<int>(chunk.size()));
  std::vector<Complex> out(chunk.size() / 2 + 1);
  if (simd) return measure(1'000, 20'000, [] {}, [&] { fft.run(chunk, out); });
  return measure(1'000, 20'000, [] {}, [&] { fft.run_without_simd(chunk, out); });
}

// The smallest step this computer's clock can show.
std::int64_t clock_step_ns() {
  using Clock = std::chrono::steady_clock;
  std::int64_t smallest = 1'000'000'000;
  for (int i = 0; i < 1'000; ++i) {
    const Clock::time_point start = Clock::now();
    Clock::time_point next = Clock::now();
    while (next == start) next = Clock::now();
    smallest = std::min<std::int64_t>(
        smallest, std::chrono::duration_cast<std::chrono::nanoseconds>(next - start).count());
  }
  return smallest;
}

// One row, in microseconds. Each sample covers `per_sample` of the thing in the name.
void print_row(const char* name, const std::vector<std::int64_t>& samples, std::size_t per_sample = 1) {
  std::printf("| %s |", name);
  for (int percent : {50, 99, 100}) {
    std::printf(" %.4f |", static_cast<double>(percentile(samples, percent)) / 1'000.0 /
                               static_cast<double>(per_sample));
  }
  std::printf(" %zu |\n", samples.size());
}

}  // namespace

int main() {
#ifdef __EMSCRIPTEN__
  std::printf("## WASM, in Node\n\n");
#else
  std::printf("## Native C++\n\n");
#endif
#ifndef __OPTIMIZE__
  std::printf("WARNING: this build is not optimized, so these numbers mean nothing. "
              "Use scripts/bench.sh.\n\n");
#endif

  const std::vector<float> left = make_samples();
  const std::vector<float> right = make_samples();
  const Chart chart = make_chart();
  const std::vector<ReplayEvent> events = make_events(chart);

  const std::vector<std::int64_t> nothing = time_nothing();
  const std::vector<std::int64_t> callback = time_audio_callback(left, right);
  const std::vector<std::int64_t> mix_song = time_mixing(left, right, 0);
  const std::vector<std::int64_t> mix_four = time_mixing(left, right, 4);
  const std::vector<std::int64_t> mix_full = time_mixing(left, right, Mixer::kMaxVoices);
  std::int64_t final_score = 0;
  const std::vector<std::int64_t> games = time_judging(chart, events, final_score);

  const std::vector<Complex> chunk(left.begin(), left.begin() + 2'048);
  const std::vector<std::int64_t> slow_dft = time_slow_dft(chunk);
  const std::vector<std::int64_t> fast_fft = time_fft(chunk);
  const std::vector<float> plain_chunk(left.begin(), left.begin() + 2'048);
  const std::vector<std::int64_t> real_fft = time_real_fft(plain_chunk, false);
  const std::vector<std::int64_t> simd_fft = time_real_fft(plain_chunk, true);

  std::printf("- Smallest clock step: %lld ns\n", static_cast<long long>(clock_step_ns()));
  if (!callback.empty()) {
    const double limit_ns = 1e9 * kBlockFrames / kSampleRate;
    std::printf("- Time limit for one audio callback: %.1f us. The p99 callback used %.4f%% of it.\n",
                limit_ns / 1'000.0, 100.0 * static_cast<double>(percentile(callback, 99)) / limit_ns);
  }
  if (!games.empty()) {
    const double typical_ns = static_cast<double>(percentile(games, 50));
    if (typical_ns > 0) {
      std::printf("- Judging speed: %.1f million key events per second\n",
                  static_cast<double>(events.size()) * 1'000.0 / typical_ns);
    }
    std::printf("- Final score of the test game: %lld (native and WASM must match)\n",
                static_cast<long long>(final_score));
  }
  std::printf("\n| Measurement (us) | p50 | p99 | max | samples |\n| --- | --- | --- | --- | --- |\n");
  print_row("Timing nothing", nothing);
  print_row("Song player only, 128 frames", callback);
  print_row("Mixer, song only", mix_song);
  print_row("Mixer, song and 4 hitsounds", mix_four);
  print_row("Mixer, song and 16 hitsounds", mix_full);
  print_row("Judging one key event, average over a game", games, events.size());
  print_row("Slow DFT, 2048 samples", slow_dft);
  print_row("FFT, 2048 samples", fast_fft);
  print_row("Real FFT without SIMD, 2048 samples", real_fft);
  print_row("Real FFT with SIMD, 2048 samples", simd_fft);
  std::printf("\n");
}
