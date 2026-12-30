#include "velaire/fft.hpp"

#include <cassert>
#include <cmath>
#include <utility>

namespace velaire {

std::vector<Complex> make_turns(int size) {
  std::vector<Complex> turns(size);
  for (int s = 0; s < size; ++s) {
    const double angle = -2.0 * std::acos(-1.0) * s / size;  // minus means clockwise
    turns[s] = Complex(std::polar(1.0, angle));
  }
  return turns;
}

std::vector<Complex> dft(const std::vector<Complex>& samples) {
  const int size = static_cast<int>(samples.size());
  const std::vector<Complex> turns = make_turns(size);
  std::vector<Complex> out(size);
  for (int k = 0; k < size; ++k) {
    Complex sum{};
    for (int i = 0; i < size; ++i) {
      sum += samples[i] * turns[(k * i) % size];
    }
    out[k] = sum;
  }
  return out;
}

Fft::Fft(int size) : size_(size), turns_(make_turns(size)) {
  assert(size > 0 && (size & (size - 1)) == 0);  // a power of two
}

// Puts the samples in the order the loops below need. That order is each position
// number with its bits written backwards: for size 8, position 1 (001) swaps with 4 (100).
static void shuffle(std::vector<Complex>& data) {
  const int size = static_cast<int>(data.size());
  int j = 0;  // always i with its bits backwards
  for (int i = 1; i < size; ++i) {
    int bit = size / 2;
    while (j & bit) {
      j ^= bit;
      bit /= 2;
    }
    j |= bit;
    if (i < j) std::swap(data[i], data[j]);
  }
}

void Fft::run(std::vector<Complex>& data) const {
  assert(static_cast<int>(data.size()) == size_);
  shuffle(data);

  // Join groups of 1 into groups of 2, then 2 into 4, up to the whole size.
  for (int group = 2; group <= size_; group *= 2) {
    const int half = group / 2;
    const int step = size_ / group;  // a small group skips through `turns_` in bigger steps
    for (int start = 0; start < size_; start += group) {
      for (int k = 0; k < half; ++k) {
        const Complex a = data[start + k];
        const Complex b = turns_[k * step] * data[start + k + half];
        data[start + k] = a + b;
        data[start + k + half] = a - b;
      }
    }
  }
}

}  // namespace velaire
