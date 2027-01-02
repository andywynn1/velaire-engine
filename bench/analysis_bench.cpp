// Times the analysis of whole songs with more and more threads, and checks that the answer
// never changes. Prints Markdown. Run it with scripts/analysis_bench.sh.
//
// Every argument is one song: one channel, 48000 samples a second, as 32-bit floats.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include "bench.hpp"
#include "velaire/song_analysis.hpp"

namespace {

using namespace velaire;

constexpr int kSampleRate = 48'000;
constexpr int kRuns = 9;

std::vector<float> read_song(const char* path) {
  std::FILE* file = std::fopen(path, "rb");
  if (file == nullptr) {
    std::fprintf(stderr, "Can't open %s\n", path);
    std::exit(1);
  }
  std::vector<float> samples;
  std::vector<float> block(65'536);
  while (const std::size_t count = std::fread(block.data(), sizeof(float), block.size(), file)) {
    samples.insert(samples.end(), block.begin(),
                   block.begin() + static_cast<std::ptrdiff_t>(count));
  }
  std::fclose(file);
  return samples;
}

// Every bit of every number in the answer, as text.
std::string all_of(const SongAnalysis& song) {
  std::string text;
  const auto add = [&text](double number) {
    char hex[40];
    std::snprintf(hex, sizeof hex, "%a ", number);
    text += hex;
  };
  for (const TempoPart& part : song.tempo) {
    for (const double n : {static_cast<double>(part.start_us), part.bpm, part.sure}) add(n);
  }
  for (const Hit& hit : song.hits) {
    add(static_cast<double>(hit.time_us));
    for (const float n : {hit.strength, hit.bass, hit.middle, hit.highs}) add(n);
  }
  return text;
}

}  // namespace

int main(int count, char** arguments) {
  const int cores = static_cast<int>(std::thread::hardware_concurrency());
  std::vector<std::vector<float>> songs;
  for (int i = 1; i < count; ++i) songs.push_back(read_song(arguments[i]));
  if (songs.empty()) {
    std::fprintf(stderr, "Give me at least one song\n");
    return 1;
  }

  std::vector<int> team_sizes;
  for (const int threads : {1, 2, 4, 6, 8, 10, 12, 16}) {
    if (threads <= cores) team_sizes.push_back(threads);
  }
  if (team_sizes.back() != cores) team_sizes.push_back(cores);

  std::printf("| Song |");
  for (const int threads : team_sizes) std::printf(" %d thread%s |", threads, threads > 1 ? "s" : "");
  std::printf("\n| --- |");
  for (std::size_t i = 0; i < team_sizes.size(); ++i) std::printf(" ---: |");
  std::printf("\n");

  std::vector<double> total_ms(team_sizes.size());
  for (std::size_t s = 0; s < songs.size(); ++s) {
    const std::vector<float>& samples = songs[s];
    const int seconds = static_cast<int>(samples.size() / kSampleRate);
    std::printf("| Song %d, %d:%02d |", static_cast<int>(s) + 1, seconds / 60, seconds % 60);
    const std::string expected = all_of(analyze_song(samples, kSampleRate, 1));
    for (std::size_t i = 0; i < team_sizes.size(); ++i) {
      SongAnalysis song;
      const auto times = measure(
          1, kRuns, [] {}, [&] { song = analyze_song(samples, kSampleRate, team_sizes[i]); });
      if (all_of(song) != expected) {
        std::fprintf(stderr, "\nSong %d is different with %d threads\n", static_cast<int>(s) + 1,
                     team_sizes[i]);
        return 1;
      }
      const double ms = static_cast<double>(percentile(times, 50)) / 1e6;
      total_ms[i] += ms;
      std::printf(" %.1f ms |", ms);
      std::fflush(stdout);
    }
    std::printf("\n");
  }
  std::printf("| **All songs** |");
  for (const double ms : total_ms) std::printf(" %.1f ms |", ms);
  std::printf("\n| **Times as fast** |");
  for (const double ms : total_ms) std::printf(" %.2fx |", total_ms[0] / ms);
  std::printf("\n\nThe tempo and every hit were the same with every number of threads, to the last bit.\n");
}
