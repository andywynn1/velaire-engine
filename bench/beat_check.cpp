// Finds the beats of one song and prints a line for each tempo part: the first beat in
// milliseconds and the BPM.
// Reads the song from standard input: one channel, 48000 samples a second, as 32-bit
// floats. scripts/beat_test.py runs it on many songs.
#include <cstdio>
#include <vector>

#include "velaire/song_analysis.hpp"

int main() {
  constexpr int kSampleRate = 48'000;
  std::vector<float> samples;
  std::vector<float> block(65'536);
  while (const std::size_t count = std::fread(block.data(), sizeof(float), block.size(), stdin)) {
    samples.insert(samples.end(), block.begin(),
                   block.begin() + static_cast<std::ptrdiff_t>(count));
  }
  for (const velaire::TempoPart& part : velaire::analyze_song(samples, kSampleRate).tempo) {
    std::printf("%.3f %.4f\n", static_cast<double>(part.start_us) / 1'000.0, part.bpm);
  }
}
