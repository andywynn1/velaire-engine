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

// The same answer as dft, much faster. Make one and use it for every chunk of a song.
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

}  // namespace velaire
