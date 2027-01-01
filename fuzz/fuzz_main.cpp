// A small fuzzer. It changes good inputs at random and runs each one.
//
// The compiler adds a call to every branch of the engine. When an input takes a branch in
// a new way, it is kept and changed further, so the inputs work their way deeper into the
// code. This is how libFuzzer works. Apple's compiler comes without libFuzzer, and this
// one runs with any GCC or Clang.
//
//   velaire_fuzz_replay 60            runs for 60 seconds
//   velaire_fuzz_replay 60 7          the same, with other random numbers
//   velaire_fuzz_replay crash.bin     runs one saved input again
#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <random>
#include <string>

#include "fuzz.hpp"

// Part of AddressSanitizer. It calls this function just before it stops the program.
extern "C" void __sanitizer_set_death_callback(void (*callback)());

// Stop on any single allocation over 64 MB or 1 GB in total. The server has far less.
extern "C" const char* __asan_default_options() {
  return "max_allocation_size_mb=64:allocator_may_return_null=0:hard_rss_limit_mb=1024:detect_leaks=0:abort_on_error=1";
}
extern "C" const char* __ubsan_default_options() { return "abort_on_error=1:print_stacktrace=1"; }

namespace {

using Bytes = std::vector<std::uint8_t>;
using Clock = std::chrono::steady_clock;

constexpr std::size_t kMaxSize = 4096;
constexpr std::size_t kMapSize = 1 << 13;
std::uint8_t hits[kMapSize];  // how often each step from branch to branch ran
std::uint8_t seen[kMapSize];  // the counts any input has reached, as bits
std::uintptr_t previous_branch = 0;

Bytes current;  // the input that is running, for the crash file

void save_crash() {
  std::ofstream("crash.bin", std::ios::binary)
      .write(reinterpret_cast<const char*>(current.data()), static_cast<std::streamsize>(current.size()));
  std::fprintf(stderr, "Saved the input as crash.bin (%zu bytes)\n", current.size());
}

void on_abort(int) {
  save_crash();
  std::_Exit(1);
}

// 1, 2, 3, 4-7, 8-15, 16-31, 32-127 and 128+ each get a bit. A loop that runs 41 times
// instead of 40 is nothing new.
std::uint8_t bit_for(std::uint8_t count) {
  if (count == 0) return 0;
  if (count <= 3) return static_cast<std::uint8_t>(1 << (count - 1));
  if (count < 8) return 8;
  if (count < 16) return 16;
  if (count < 32) return 32;
  return count < 128 ? 64 : 128;
}

// Runs one input. Returns true if it did something new.
bool run(const Bytes& input) {
  current = input;
  std::fill(std::begin(hits), std::end(hits), 0);
  previous_branch = 0;
  LLVMFuzzerTestOneInput(current.data(), current.size());
  bool is_new = false;
  for (std::size_t i = 0; i < kMapSize; ++i) {
    const std::uint8_t bit = bit_for(hits[i]);
    if (bit & ~seen[i]) {
      seen[i] |= bit;
      is_new = true;
    }
  }
  return is_new;
}

std::mt19937_64 random_source;
std::size_t below(std::size_t limit) { return limit == 0 ? 0 : random_source() % limit; }

// Numbers that often break code: the ends of the types and the judgment windows.
constexpr std::int64_t kNumbers[] = {0, 1, -1, 127, 128, 255, 256, 65'535, INT32_MAX, INT32_MIN, UINT32_MAX,
                                     INT64_MAX, INT64_MIN, 86'400'000'000, -86'400'000'000, 86'400'000'001,
                                     1'000'000, 20'000, 90'000, 90'001, 135'000, 135'001, 202'500, 202'501};

void write_number(Bytes& bytes, std::size_t at, std::uint64_t number, std::size_t size) {
  for (std::size_t i = 0; i < size && at + i < bytes.size(); ++i) bytes[at + i] = static_cast<std::uint8_t>(number >> (8 * i));
}

void change(Bytes& bytes, const Bytes& other) {
  if (bytes.empty()) bytes.push_back(0);
  const std::size_t at = below(bytes.size());
  // 10 is one key event, so this often moves whole events.
  const std::size_t length = std::min(below(2) ? 10 * (1 + below(8)) : 1 + below(32), bytes.size() - at);
  const auto from = bytes.begin() + static_cast<std::ptrdiff_t>(at);
  const auto to = from + static_cast<std::ptrdiff_t>(length);
  switch (below(9)) {
    case 0: bytes[at] ^= static_cast<std::uint8_t>(1u << below(8)); break;
    case 1: bytes[at] = static_cast<std::uint8_t>(random_source()); break;
    case 2: write_number(bytes, at, static_cast<std::uint64_t>(kNumbers[below(std::size(kNumbers))]), std::size_t{1} << below(4)); break;
    case 3: {  // move a time a little
      std::uint64_t number = 0;
      for (std::size_t i = 0; i < 8 && at + i < bytes.size(); ++i) number |= std::uint64_t{bytes[at + i]} << (8 * i);
      write_number(bytes, at, number + below(600'000) - 300'000, 8);
      break;
    }
    case 4: bytes.erase(from, to); break;
    case 5: bytes.resize(at); break;
    case 6: {  // repeat a part
      const Bytes part(from, to);
      bytes.insert(bytes.begin() + static_cast<std::ptrdiff_t>(below(bytes.size() + 1)), part.begin(), part.end());
      break;
    }
    case 7: bytes.insert(from, length, static_cast<std::uint8_t>(random_source())); break;
    case 8:  // the start of this one and the end of another
      bytes.resize(at);
      if (!other.empty()) bytes.insert(bytes.end(), other.begin() + static_cast<std::ptrdiff_t>(below(other.size())), other.end());
      break;
  }
  if (bytes.size() > kMaxSize) bytes.resize(kMaxSize);
}

}  // namespace

// The compiler calls one of these at every branch: GCC the first, Clang the other two.
extern "C" void __sanitizer_cov_trace_pc() {
  const auto branch = reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
  std::uint8_t& count = hits[(branch ^ previous_branch) % kMapSize];
  if (count < 255) ++count;
  previous_branch = branch >> 1;
}
extern "C" void __sanitizer_cov_trace_pc_guard_init(std::uint32_t* start, std::uint32_t* stop) {
  for (std::uint32_t id = 1; start < stop; ++start) *start = id++ * 2654435761u;
}
extern "C" void __sanitizer_cov_trace_pc_guard(std::uint32_t* guard) {
  std::uint8_t& count = hits[(*guard ^ previous_branch) % kMapSize];
  if (count < 255) ++count;
  previous_branch = *guard >> 1;
}

int main(int argc, char** argv) {
  const std::string first = argc > 1 ? argv[1] : "10";
  __sanitizer_set_death_callback(save_crash);
  std::signal(SIGABRT, on_abort);

  if (first.find_first_not_of("0123456789") != std::string::npos) {
    std::ifstream file(first, std::ios::binary);
    if (!file) {
      std::fprintf(stderr, "Can't open %s\n", first.c_str());
      return 1;
    }
    run(Bytes(std::istreambuf_iterator<char>(file), {}));
    std::printf("No problem with this input\n");
    return 0;
  }

  random_source.seed(argc > 2 ? std::stoull(argv[2]) : 1);
  const auto end = Clock::now() + std::chrono::seconds(std::stoll(first));
  std::vector<Bytes> kept = fuzz_seeds();
  for (const Bytes& seed : kept) run(seed);

  std::uint64_t runs = kept.size();
  while (runs % 256 != 0 || Clock::now() < end) {
    Bytes input = kept[below(kept.size())];
    const Bytes& other = kept[below(kept.size())];
    for (std::size_t i = 1 + below(6); i > 0; --i) change(input, other);
    if (run(input)) kept.push_back(input);
    ++runs;
  }
  const auto branches = std::count_if(std::begin(seen), std::end(seen), [](std::uint8_t bits) { return bits != 0; });
  std::printf("%llu inputs, no problems. Kept %zu inputs that reached something new, %lld paths between branches.\n",
              static_cast<unsigned long long>(runs), kept.size(), static_cast<long long>(branches));
}
