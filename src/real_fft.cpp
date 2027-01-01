#include "velaire/fft.hpp"

#include <cassert>
#include <cstring>

namespace velaire {
namespace {

// Four floats that the CPU adds or multiplies in one step. Clang, GCC and Emscripten all
// turn this into the real thing: NEON on a Mac, SIMD128 in WASM.
using Float4 = float __attribute__((vector_size(16)));

// The few things that + and * can't do, for four numbers and for one.
template <typename Numbers>
Numbers load(const float* from) {
  Numbers numbers;
  std::memcpy(&numbers, from, sizeof(numbers));
  return numbers;
}

template <typename Numbers>
void store(float* to, Numbers numbers) {
  std::memcpy(to, &numbers, sizeof(numbers));
}

Float4 backwards(Float4 n) { return __builtin_shufflevector(n, n, 3, 2, 1, 0); }
float backwards(float n) { return n; }

// Writes real, imag, real, imag and so on, which is how a list of arrows is stored.
void store_arrows(Complex* to, Float4 real, Float4 imag) {
  float* out = reinterpret_cast<float*>(to);
  store(out, __builtin_shufflevector(real, imag, 0, 4, 1, 5));
  store(out + 4, __builtin_shufflevector(real, imag, 2, 6, 3, 7));
}
void store_arrows(Complex* to, float real, float imag) { *to = Complex(real, imag); }

}  // namespace

RealFft::RealFft(int size)
    : half_(size / 2), order_(half_), real_(half_ + 1), imag_(half_ + 1) {
  assert(size >= 8 && (size & (size - 1)) == 0);  // a power of two

  // The same order as shuffle in fft.cpp: each place number with its bits written backwards.
  for (int i = 0; i < half_; ++i) {
    for (int bit = 1; bit < half_; bit *= 2) order_[i] = order_[i] * 2 + ((i & bit) ? 1 : 0);
  }

  // Each group size gets its own list, so its turns are next to each other in memory.
  for (int group = 8; group <= half_; group *= 2) {
    const std::vector<Complex> turns = make_turns(group);
    for (int k = 0; k < group / 2; ++k) {
      join_real_.push_back(turns[k].real());
      join_imag_.push_back(turns[k].imag());
    }
  }
  const std::vector<Complex> turns = make_turns(size);
  for (int k = 0; k < half_; ++k) {
    last_real_.push_back(turns[k].real());
    last_imag_.push_back(turns[k].imag());
  }
}

void RealFft::run(const std::vector<float>& samples, std::vector<Complex>& out) {
  run_with<Float4>(samples, out);
}

void RealFft::run_without_simd(const std::vector<float>& samples, std::vector<Complex>& out) {
  run_with<float>(samples, out);
}

template <typename Numbers>
void RealFft::run_with(const std::vector<float>& samples, std::vector<Complex>& out) {
  constexpr int kAtOnce = sizeof(Numbers) / sizeof(float);  // 4 or 1
  assert(static_cast<int>(samples.size()) == 2 * half_);
  assert(static_cast<int>(out.size()) == half_ + 1);
  const float* in = samples.data();
  float* real = real_.data();
  float* imag = imag_.data();

  // Step 1: samples 0 and 1 are the two parts of arrow 0, samples 2 and 3 of arrow 1, and so
  // on. Load them in the shuffled order and join them into groups of 4 right away. The turns
  // in a group of 4 are only 0 or a quarter, so there is nothing to multiply.
  for (int i = 0; i < half_; i += 4) {
    const float* a = in + 2 * order_[i];
    const float* b = in + 2 * order_[i + 1];
    const float* c = in + 2 * order_[i + 2];
    const float* d = in + 2 * order_[i + 3];
    const float ab_real = a[0] + b[0], ab_imag = a[1] + b[1];
    const float cd_real = c[0] + d[0], cd_imag = c[1] + d[1];
    const float a_b_real = a[0] - b[0], a_b_imag = a[1] - b[1];
    const float c_d_real = c[0] - d[0], c_d_imag = c[1] - d[1];
    real[i] = ab_real + cd_real;
    imag[i] = ab_imag + cd_imag;
    real[i + 1] = a_b_real + c_d_imag;  // a quarter turn swaps the parts of c - d
    imag[i + 1] = a_b_imag - c_d_real;
    real[i + 2] = ab_real - cd_real;
    imag[i + 2] = ab_imag - cd_imag;
    real[i + 3] = a_b_real - c_d_imag;
    imag[i + 3] = a_b_imag + c_d_real;
  }

  // Step 2: join groups of 4 into groups of 8, and so on up to all of them, as Fft does.
  const float* turn_real = join_real_.data();
  const float* turn_imag = join_imag_.data();
  for (int group = 8; group <= half_; group *= 2) {
    const int half = group / 2;
    for (int start = 0; start < half_; start += group) {
      float* a_real = real + start;
      float* a_imag = imag + start;
      float* b_real = a_real + half;
      float* b_imag = a_imag + half;
#ifdef __clang__
#pragma clang loop vectorize(disable)  // or the compiler adds SIMD to run_without_simd
#endif
      for (int k = 0; k < half; k += kAtOnce) {
        const Numbers ar = load<Numbers>(a_real + k), ai = load<Numbers>(a_imag + k);
        const Numbers br = load<Numbers>(b_real + k), bi = load<Numbers>(b_imag + k);
        const Numbers tr = load<Numbers>(turn_real + k), ti = load<Numbers>(turn_imag + k);
        const Numbers turned_real = br * tr - bi * ti;  // b * turn, written out
        const Numbers turned_imag = br * ti + bi * tr;
        store(a_real + k, ar + turned_real);
        store(a_imag + k, ai + turned_imag);
        store(b_real + k, ar - turned_real);
        store(b_imag + k, ai - turned_imag);
      }
    }
    turn_real += half;
    turn_imag += half;
  }

  // Step 3: each arrow held two samples, an even one and an odd one. That mixed their answers
  // together. Number k and its mirror, half_ - k, are enough to take them apart again:
  // the even part is their average, and the odd part is half their difference. Then the two
  // are joined like any other pair of groups.
  real[half_] = real[0];  // the mirror of number 0 is number 0
  imag[half_] = imag[0];
#ifdef __clang__
#pragma clang loop vectorize(disable)
#endif
  for (int k = 0; k < half_; k += kAtOnce) {
    const int mirror = half_ - k - (kAtOnce - 1);
    const Numbers ar = load<Numbers>(real + k), ai = load<Numbers>(imag + k);
    const Numbers mr = backwards(load<Numbers>(real + mirror));
    const Numbers mi = backwards(load<Numbers>(imag + mirror));
    const Numbers even_real = (ar + mr) * 0.5f, even_imag = (ai - mi) * 0.5f;
    const Numbers odd_real = (ai + mi) * 0.5f, odd_imag = (mr - ar) * 0.5f;
    const Numbers tr = load<Numbers>(last_real_.data() + k);
    const Numbers ti = load<Numbers>(last_imag_.data() + k);
    store_arrows(out.data() + k, even_real + odd_real * tr - odd_imag * ti,
                 even_imag + odd_real * ti + odd_imag * tr);
  }
  out[half_] = Complex(real[0] - imag[0], 0.0f);
}

}  // namespace velaire
