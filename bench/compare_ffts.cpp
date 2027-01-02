// Times our FFT next to PFFFT and, on a Mac, Apple's vDSP. Prints Markdown.
// Run it with: bash scripts/compare.sh
//
// Everyone does the same job: 2,048 samples in, 1,025 Complex numbers out, in order. All of
// them are timed once per round, in a new random order each round.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <random>
#include <string>
#include <vector>

#ifdef __APPLE__
#include <pthread/qos.h>
#include <Accelerate/Accelerate.h>
#endif

#include "pffft.h"
#include "velaire/fft.hpp"

namespace {

using namespace velaire;
using Clock = std::chrono::steady_clock;

constexpr int kSize = 2'048;
constexpr int kLog2Size = 11;
constexpr int kHalf = kSize / 2;
constexpr int kRounds = 51;
constexpr int kWarmup = 500;
constexpr int kRuns = 2'000;  // FFTs in one round. One is too fast for the clock.

struct Entry {
  std::string name;
  std::function<void()> run;
  std::vector<double> times{};  // microseconds for one FFT, one per round
};

double middle(std::vector<double> samples) {
  std::sort(samples.begin(), samples.end());
  return samples[samples.size() / 2];
}

double time_one(const std::function<void()>& run) {
  for (int i = 0; i < kWarmup; ++i) run();
  const Clock::time_point start = Clock::now();
  for (int i = 0; i < kRuns; ++i) run();
  const std::chrono::duration<double, std::micro> time = Clock::now() - start;
  return time.count() / kRuns;
}

// Compares with the slow dft, so a library that is called wrong can't get a time.
// vDSP's answers are twice as big. That is how Apple defines them, so `scale` is 2 there.
void check_answer(const std::string& name, const std::vector<Complex>& out,
           const std::vector<Complex>& right, float scale) {
  float worst = 0.0f;
  for (int k = 0; k <= kHalf; ++k) worst = std::max(worst, std::abs(out[k] / scale - right[k]));
  if (worst < 0.05f) return;
  std::fprintf(stderr, "%s gave a wrong answer, off by %f.\n", name.c_str(), worst);
  std::exit(1);
}

}  // namespace

int main() {
#ifdef __APPLE__
  pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#endif
  std::mt19937 random(2026);
  std::vector<float> samples(kSize);
  for (float& sample : samples) sample = static_cast<float>(random() % 2'001) / 1'000.0f - 1.0f;
  const std::vector<Complex> right = dft(std::vector<Complex>(samples.begin(), samples.end()));

  std::vector<Complex> out(kHalf + 1);
  std::vector<Entry> entries;

  RealFft ours(kSize);
  entries.push_back({"Velaire RealFft", [&] { ours.run(samples, out); }});

  // PFFFT puts the last number in the empty half of the first one. Then both go in place.
  PFFFT_Setup* pffft = pffft_new_setup(kSize, PFFFT_REAL);
  float* in = static_cast<float*>(pffft_aligned_malloc(kSize * sizeof(float)));
  float* work = static_cast<float*>(pffft_aligned_malloc(kSize * sizeof(float)));
  float* packed = static_cast<float*>(pffft_aligned_malloc((kSize + 2) * sizeof(float)));
  std::copy(samples.begin(), samples.end(), in);
  entries.push_back({"PFFFT", [&] {
    pffft_transform_ordered(pffft, in, packed, work, PFFFT_FORWARD);
    packed[kSize] = packed[1];
    packed[kSize + 1] = 0.0f;
    packed[1] = 0.0f;
  }});

#ifdef __APPLE__
  // vDSP wants the even and the odd samples in two lists, and answers in two lists.
  std::vector<float> even(kHalf), odd(kHalf), real(kHalf), imag(kHalf);
  DSPSplitComplex split_in{even.data(), odd.data()};
  DSPSplitComplex split_out{real.data(), imag.data()};
  const auto split = [&] {
    vDSP_ctoz(reinterpret_cast<const DSPComplex*>(samples.data()), 2, &split_in, 1, kHalf);
  };
  const auto join = [&] {
    vDSP_ztoc(&split_out, 1, reinterpret_cast<DSPComplex*>(out.data()), 2, kHalf);
    out[kHalf] = Complex(out[0].imag(), 0.0f);
    out[0] = Complex(out[0].real(), 0.0f);
  };
  FFTSetup fft = vDSP_create_fftsetup(kLog2Size, kFFTRadix2);
  vDSP_DFT_Setup dft_setup = vDSP_DFT_zrop_CreateSetup(nullptr, kSize, vDSP_DFT_FORWARD);
  if (!fft || !dft_setup) {
    std::fprintf(stderr, "vDSP could not get ready.\n");
    return 1;
  }
  entries.push_back({"Apple vDSP_fft_zrop", [&] {
    split();
    vDSP_fft_zrop(fft, &split_in, 1, &split_out, 1, kLog2Size, kFFTDirection_Forward);
    join();
  }});
  entries.push_back({"Apple vDSP_DFT_Execute", [&] {
    split();
    vDSP_DFT_Execute(dft_setup, even.data(), odd.data(), real.data(), imag.data());
    join();
  }});
  entries.push_back({"Apple vDSP_DFT_Execute, without changing the order of the numbers", [&] {
    vDSP_DFT_Execute(dft_setup, even.data(), odd.data(), real.data(), imag.data());
  }});
#endif

  for (std::size_t i = 0; i < entries.size(); ++i) {
    std::fill(out.begin(), out.end(), Complex(0.0f, 0.0f));
    entries[i].run();
    if (i == 1) {
      for (int k = 0; k <= kHalf; ++k) out[k] = Complex(packed[2 * k], packed[2 * k + 1]);
    }
    // The last one leaves its answers in vDSP's order and has the same setup as the one before.
    if (i < 4) check_answer(entries[i].name, out, right, i < 2 ? 1.0f : 2.0f);
  }

  std::vector<std::size_t> order;
  for (std::size_t i = 0; i < entries.size(); ++i) order.push_back(i);
  for (int round = 0; round < kRounds; ++round) {
    std::shuffle(order.begin(), order.end(), random);
    for (std::size_t i : order) entries[i].times.push_back(time_one(entries[i].run));
  }

  std::printf("| FFT | Microseconds for one | Fastest to slowest round | Our time divided by its time (above 1, it is faster) |\n"
              "| --- | --- | --- | --- |\n");
  for (const Entry& e : entries) {
    std::printf("| %s | %.2f | %.2f to %.2f |", e.name.c_str(), middle(e.times),
                *std::min_element(e.times.begin(), e.times.end()),
                *std::max_element(e.times.begin(), e.times.end()));
    if (&e == &entries[0]) {
      std::printf(" |\n");
      continue;
    }
    std::vector<double> ratios;
    for (int round = 0; round < kRounds; ++round) ratios.push_back(entries[0].times[round] / e.times[round]);
    std::printf(" %.2f |\n", middle(ratios));
  }
  std::printf("\n");
#ifdef __APPLE__
  vDSP_destroy_fftsetup(fft);
  vDSP_DFT_DestroySetup(dft_setup);
#endif
  pffft_aligned_free(packed);
  pffft_aligned_free(work);
  pffft_aligned_free(in);
  pffft_destroy_setup(pffft);
}
