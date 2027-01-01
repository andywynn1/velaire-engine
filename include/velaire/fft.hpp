#pragma once

#include <complex>
#include <vector>

namespace velaire {

// An arrow with two parts, real() (sideways) and imag() (up).
// Adding two arrows puts them end to end. Multiplying by an arrow of length 1 turns
// the other one.
using Complex = std::complex<float>;

// `size` arrows of length 1, spread evenly around a circle, going clockwise.
// Number 0 points right. Multiplying by number s turns an arrow by s steps.
std::vector<Complex> make_turns(int size);

// Finds how much of each wave is in the samples, the slow and simple way.
// out[k] is about the wave that repeats k times across the input. The length of the
// arrow, std::abs(out[k]), says how strong that wave is.
std::vector<Complex> dft(const std::vector<Complex>& samples);

// The same answer as dft, much faster. This is the easy to read version. The game uses
// RealFft below, and the tests and the benchmark compare the two.
class Fft {
 public:
  explicit Fft(int size);  // must be a power of two, such as 2048

  // Replaces the samples in `data` with the answer. data.size() must equal size.
  // Does not allocate memory.
  void run(std::vector<Complex>& data) const;

 private:
  int size_;
  std::vector<Complex> turns_;  // from make_turns(size_)
};

// The same answer again, for samples that are plain numbers, as all sound is. It is faster
// than Fft in two ways:
//   1. The answer for plain numbers is mirrored, so only half of it is worked out. The
//      samples go in as size / 2 arrows, each holding two of them.
//   2. It does the math on four numbers at once (SIMD).
// Make one and use it for every chunk of a song. Each thread needs its own.
class RealFft {
 public:
  explicit RealFft(int size);  // must be a power of two, 8 or more

  // Puts waves 0 to size / 2 in `out`. samples.size() must equal size, and out.size()
  // must equal size / 2 + 1. Does not allocate memory.
  void run(const std::vector<float>& samples, std::vector<Complex>& out);

  // The same steps, one number at a time. Only here so the benchmark can show what SIMD adds.
  void run_without_simd(const std::vector<float>& samples, std::vector<Complex>& out);

 private:
  template <typename Numbers>
  void run_with(const std::vector<float>& samples, std::vector<Complex>& out);

  int half_;                  // how many arrows go in: size / 2
  std::vector<int> order_;    // which arrow goes in each place at the start
  std::vector<float> real_;   // the arrows being worked on, with all the real parts together,
  std::vector<float> imag_;   // so four of them can be loaded at once. One extra at the end.
  std::vector<float> join_real_, join_imag_;  // the turns for groups of 8, then 16, and so on
  std::vector<float> last_real_, last_imag_;  // the turns for the last step
};

}  // namespace velaire
