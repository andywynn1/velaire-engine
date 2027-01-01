#include "velaire/fft.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>
#include <vector>

using velaire::Complex;
using velaire::dft;
using velaire::Fft;
using velaire::RealFft;

// A wave that repeats `times` times across `size` samples.
std::vector<Complex> make_wave(int size, int times, float loudness) {
  std::vector<Complex> samples(size);
  for (int i = 0; i < size; ++i) {
    samples[i] = loudness * static_cast<float>(std::cos(2.0 * std::numbers::pi * times * i / size));
  }
  return samples;
}

// The biggest distance between two answers. The math uses floats, so tiny
// differences are normal.
float biggest_gap(const std::vector<Complex>& a, const std::vector<Complex>& b) {
  float gap = 0.0f;
  for (std::size_t i = 0; i < a.size(); ++i) gap = std::max(gap, std::abs(a[i] - b[i]));
  return gap;
}

// dft.

TEST(Dft, SteadySoundIsAllInNumberZero) {
  const std::vector<Complex> out = dft(std::vector<Complex>(8, 1.0f));
  EXPECT_NEAR(std::abs(out[0]), 8.0f, 0.001f);  // 8 samples of 1.0 added up
  for (int k = 1; k < 8; ++k) EXPECT_NEAR(std::abs(out[k]), 0.0f, 0.001f);
}

// Real sound always shows up twice: at k, and mirrored at size - k. Each gets half.
TEST(Dft, OneWaveShowsUpInItsOwnPlace) {
  const std::vector<Complex> out = dft(make_wave(16, 3, 1.0f));
  for (int k = 0; k < 16; ++k) {
    const float expected = (k == 3 || k == 13) ? 8.0f : 0.0f;
    EXPECT_NEAR(std::abs(out[k]), expected, 0.001f) << "wave " << k;
  }
}

// The fast version gives the same answer as the slow one.

TEST(Fft, MatchesDftOnRandomSamples) {
  std::mt19937 random_source(2026);
  for (int size : {2, 8, 64, 2048}) {
    std::vector<Complex> data(size);
    for (Complex& sample : data) sample = static_cast<float>(random_source() % 2001) / 1000.0f - 1.0f;
    const std::vector<Complex> slow = dft(data);
    Fft(size).run(data);
    EXPECT_GT(std::abs(slow[1]), 0.0f);
    EXPECT_LT(biggest_gap(data, slow), 0.05f) << "size " << size;
  }
}

// The one the game uses, with and without SIMD. It gives waves 0 to size / 2.
TEST(RealFft, MatchesDftOnRandomSamples) {
  std::mt19937 random_source(2026);
  for (int size : {8, 16, 32, 64, 1024, 2048}) {
    std::vector<float> samples(size);
    for (float& sample : samples) sample = static_cast<float>(random_source() % 2001) / 1000.0f - 1.0f;
    std::vector<Complex> slow = dft(std::vector<Complex>(samples.begin(), samples.end()));
    slow.resize(size / 2 + 1);

    RealFft fft(size);
    std::vector<Complex> out(size / 2 + 1);
    for (int again = 0; again < 2; ++again) {  // nothing may be left over from the first run
      fft.run(samples, out);
      EXPECT_LT(biggest_gap(out, slow), 0.05f) << "size " << size;
    }
    fft.run_without_simd(samples, out);
    EXPECT_LT(biggest_gap(out, slow), 0.05f) << "size " << size << " without SIMD";
  }
}

TEST(Fft, FindsTwoWavesAtOnce) {
  // One wave repeats 10 times with loudness 1.0, the other 50 times with loudness 0.5.
  // Loudness 1.0 gives size / 2 = 512, and 25 is a place where there should be nothing.
  constexpr int size = 1024;
  std::vector<Complex> wave10 = make_wave(size, 10, 1.0f);
  const std::vector<Complex> wave50 = make_wave(size, 50, 0.5f);
  for (int i = 0; i < size; ++i) wave10[i] += wave50[i];

  Fft(size).run(wave10);

  EXPECT_NEAR(std::abs(wave10[10]), 512.0f, 0.001f);
  EXPECT_NEAR(std::abs(wave10[50]), 256.0f, 0.001f);
  EXPECT_NEAR(std::abs(wave10[25]), 0.0f, 0.001f);
}
