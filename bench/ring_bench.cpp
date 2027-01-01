// Times the ring buffer, next to its first version and the same queue with a mutex.
// Prints Markdown.
// Run it with: bash scripts/ring_bench.sh
//
// A push or a pop takes less time than the clock can show, so the first test times
// many of them and divides. The other two use two threads, like the game does.
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>
#include <vector>

#include "bench.hpp"
#include "velaire/mixer.hpp"
#include "velaire/ring_buffer.hpp"

namespace {

using namespace velaire;

constexpr std::size_t kSlots = 64;  // the same size as in the game
constexpr int kPairs = 1'000;       // push and pop pairs in one sample
constexpr int kTripsPerBatch = 100;
constexpr std::int64_t kStream = 1'000'000;  // commands sent in one throughput run
constexpr std::int64_t kStop = -1;

// The baseline: the same slots and the same rules, but a lock guards every call.
class MutexQueue {
 public:
  bool push(const Command& item) {
    const std::lock_guard lock(mutex_);
    if (written_ - read_ == kSlots) return false;
    slots_[written_++ % kSlots] = item;
    return true;
  }

  bool pop(Command& out) {
    const std::lock_guard lock(mutex_);
    if (written_ == read_) return false;
    out = slots_[read_++ % kSlots];
    return true;
  }

 private:
  std::mutex mutex_;
  std::array<Command, kSlots> slots_{};
  std::size_t written_ = 0;
  std::size_t read_ = 0;
};

// The ring buffer before it remembered the other side's counter: every push and every pop
// reads the counter that the other thread writes.
class FirstRingBuffer {
 public:
  bool push(const Command& item) {
    const std::size_t written = written_.load(std::memory_order_relaxed);
    const std::size_t read = read_.load(std::memory_order_acquire);
    if (written - read == kSlots) return false;
    slots_[written & (kSlots - 1)] = item;
    written_.store(written + 1, std::memory_order_release);
    return true;
  }

  bool pop(Command& out) {
    const std::size_t read = read_.load(std::memory_order_relaxed);
    const std::size_t written = written_.load(std::memory_order_acquire);
    if (written == read) return false;
    out = slots_[read & (kSlots - 1)];
    read_.store(read + 1, std::memory_order_release);
    return true;
  }

 private:
  std::array<Command, kSlots> slots_{};
  alignas(128) std::atomic<std::size_t> written_{0};
  alignas(128) std::atomic<std::size_t> read_{0};
};

using LockFree = RingBuffer<Command, kSlots>;

// Every test checks what came out, so a broken queue can't get a good time.
void check(bool ok) {
  if (ok) return;
  std::fprintf(stderr, "The queue gave back a wrong command.\n");
  std::exit(1);
}

// Both wait by trying again right away. That is the fastest way, and it keeps a core busy.
template <typename Queue>
void send(Queue& queue, std::int64_t number) {
  const Command command{.start_frame = number};
  while (!queue.push(command)) {
  }
}

template <typename Queue>
std::int64_t receive(Queue& queue) {
  Command command;
  while (!queue.pop(command)) {
  }
  return command.start_frame;
}

// One sample is kPairs times a push and then a pop, all on one thread.
template <typename Queue>
std::vector<std::int64_t> time_one_thread() {
  Queue queue;
  std::int64_t next = 0;
  return measure(100, 10'000, [] {}, [&] {
    for (int i = 0; i < kPairs; ++i, ++next) {
      send(queue, next);
      check(receive(queue) == next);
    }
  });
}

// One sample is `trips` round trips: a command goes to the other thread, and the
// other thread sends it back through a second queue.
template <typename Queue>
std::vector<std::int64_t> time_round_trip(int runs, int trips) {
  Queue there;
  Queue back;
  std::thread echo([&] {
    for (;;) {
      const std::int64_t number = receive(there);
      if (number == kStop) return;
      send(back, number);
    }
  });

  std::int64_t next = 0;
  std::vector<std::int64_t> samples = measure(runs / 10, runs, [] {}, [&] {
    for (int i = 0; i < trips; ++i, ++next) {
      send(there, next);
      check(receive(back) == next);
    }
  });
  send(there, kStop);
  echo.join();
  return samples;
}

// One sample is kStream commands, sent by one thread and read by the other as fast as
// they can. The first command is read before the clock starts, so the other thread is
// already running by then.
template <typename Queue>
std::vector<std::int64_t> time_stream() {
  constexpr int kWarmup = 2;
  constexpr int kRuns = 20;
  Queue queue;
  Queue start;
  std::thread producer([&] {
    for (int run = 0; run < kWarmup + kRuns; ++run) {
      receive(start);
      for (std::int64_t i = 0; i <= kStream; ++i) send(queue, i);
    }
  });
  std::vector<std::int64_t> samples = measure(
      kWarmup, kRuns,
      [&] {
        send(start, 0);
        check(receive(queue) == 0);
      },
      [&] {
        for (std::int64_t i = 1; i <= kStream; ++i) check(receive(queue) == i);
      });
  producer.join();
  return samples;
}

// One row, in nanoseconds. Each sample covers `per_sample` of the thing in the name.
void print_row(const char* name, const std::vector<std::int64_t>& samples, std::int64_t per_sample) {
  std::printf("| %s |", name);
  for (int percent : {50, 99, 100}) {
    std::printf(" %.1f |", static_cast<double>(percentile(samples, percent)) /
                               static_cast<double>(per_sample));
  }
  std::printf(" %zu |\n", samples.size());
}

template <typename Queue>
void print_queue(const char* name) {
  const std::vector<std::int64_t> pairs = time_one_thread<Queue>();
  const std::vector<std::int64_t> batches = time_round_trip<Queue>(5'000, kTripsPerBatch);
  const std::vector<std::int64_t> trips = time_round_trip<Queue>(200'000, 1);
  const std::vector<std::int64_t> streams = time_stream<Queue>();

  std::printf("## %s\n\n", name);
  std::printf("- One way between two threads, about half a round trip: %.0f ns\n",
              static_cast<double>(percentile(batches, 50)) / kTripsPerBatch / 2.0);
  std::printf("- Speed between two threads: %.1f million commands per second\n\n",
              static_cast<double>(kStream) * 1'000.0 / static_cast<double>(percentile(streams, 50)));
  std::printf("| Measurement (ns) | p50 | p99 | max | samples |\n| --- | --- | --- | --- | --- |\n");
  print_row("Push and pop on one thread, average over 1,000", pairs, kPairs);
  print_row("Round trip between two threads, average over 100", batches, kTripsPerBatch);
  print_row("Round trip between two threads, timed one by one", trips, 1);
  std::printf("\n");
}

}  // namespace

int main() {
#ifndef __OPTIMIZE__
  std::printf("WARNING: this build is not optimized, so these numbers mean nothing. "
              "Use scripts/ring_bench.sh.\n\n");
#endif
  const std::vector<std::int64_t> nothing = measure(1'000, 60'000, [] {}, [] {});
  std::printf("- Timing nothing: %lld ns at p99. Rows timed one by one include this.\n\n",
              static_cast<long long>(percentile(nothing, 99)));
  print_queue<LockFree>("Lock-free ring buffer");
  print_queue<FirstRingBuffer>("First version, which reads both counters every time");
  print_queue<MutexQueue>("Same queue with a mutex");
}
