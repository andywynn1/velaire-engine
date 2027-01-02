// Times our ring buffer next to two known queues. Prints Markdown.
// Run it with: bash scripts/compare.sh
//
// Every queue gets the same messages, the same threads and the same number of slots. All of
// them are timed once per round, in a new random order each round, so a busy moment on the
// computer doesn't always hit the same queue.
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

#ifdef __APPLE__
#include <pthread/qos.h>
#endif

#include <boost/lockfree/spsc_queue.hpp>
#include <rigtorp/SPSCQueue.h>

#include "velaire/mixer.hpp"
#include "velaire/ring_buffer.hpp"

namespace {

using namespace velaire;
using Clock = std::chrono::steady_clock;

constexpr int kRounds = 21;
constexpr std::int64_t kWarmupStream = 500'000;
constexpr std::int64_t kStream = 5'000'000;  // messages in one throughput run
constexpr int kWarmupTrips = 10'000;
constexpr int kTrips = 50'000;  // round trips in one run
constexpr std::int64_t kStop = -1;

// The three queues, behind the same two functions.
template <std::size_t Slots>
struct Ours {
  RingBuffer<Command, Slots> queue;
  bool push(const Command& item) { return queue.push(item); }
  bool pop(Command& out) { return queue.pop(out); }
};

template <std::size_t Slots>
struct Rigtorp {
  rigtorp::SPSCQueue<Command> queue{Slots};
  bool push(const Command& item) { return queue.try_push(item); }
  bool pop(Command& out) { return queue.try_pop(out); }
};

template <std::size_t Slots>
struct Boost {
  boost::lockfree::spsc_queue<Command, boost::lockfree::capacity<Slots>> queue;
  bool push(const Command& item) { return queue.push(item); }
  bool pop(Command& out) { return queue.pop(out); }
};

// Every test checks what came out, so a broken queue can't get a good time.
void check(bool ok) {
  if (ok) return;
  std::fprintf(stderr, "A queue gave back a wrong message.\n");
  std::exit(1);
}

// Apple Silicon can't tie a thread to a core. This asks for a fast one, and macOS decides.
void ask_for_a_fast_core() {
#ifdef __APPLE__
  pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#endif
}

// Both wait by trying again right away.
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

// Millions of messages a second, one thread to another, as fast as they can.
template <typename Queue>
double stream_speed() {
  const auto queue = std::make_unique<Queue>();
  std::thread producer([&] {
    ask_for_a_fast_core();
    for (std::int64_t i = 0; i < kWarmupStream + kStream; ++i) send(*queue, i);
  });
  for (std::int64_t i = 0; i < kWarmupStream; ++i) check(receive(*queue) == i);
  const Clock::time_point start = Clock::now();
  for (std::int64_t i = 0; i < kStream; ++i) check(receive(*queue) == kWarmupStream + i);
  const std::chrono::duration<double, std::micro> time = Clock::now() - start;
  producer.join();
  return static_cast<double>(kStream) / time.count();
}

// A message goes to the other thread and comes back through a second queue. Every trip is
// timed on its own, in nanoseconds, and added to `trips`. Returns the average.
template <typename Queue>
double round_trips(std::vector<std::int64_t>& trips) {
  const auto there = std::make_unique<Queue>();
  const auto back = std::make_unique<Queue>();
  std::thread echo([&] {
    ask_for_a_fast_core();
    for (;;) {
      const std::int64_t number = receive(*there);
      if (number == kStop) return;
      send(*back, number);
    }
  });
  const std::size_t first = trips.size();
  Clock::time_point start;
  for (int i = 0; i < kWarmupTrips + kTrips; ++i) {
    if (i == kWarmupTrips) start = Clock::now();
    const Clock::time_point before = Clock::now();
    send(*there, i);
    check(receive(*back) == i);
    const Clock::time_point after = Clock::now();
    if (i >= kWarmupTrips) {
      trips.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(after - before).count());
    }
  }
  const std::chrono::duration<double, std::nano> total = Clock::now() - start;
  send(*there, kStop);
  echo.join();
  check(trips.size() - first == static_cast<std::size_t>(kTrips));
  return total.count() / kTrips;
}

struct Entry {
  std::string name;
  double (*stream)();
  double (*trip)(std::vector<std::int64_t>&);
  std::vector<double> speeds{};         // one per round
  std::vector<double> trip_averages{};  // one per round
  std::vector<std::int64_t> trips{};    // every trip of every round
};

template <typename Queue>
Entry entry(const std::string& name) {
  return {name, stream_speed<Queue>, round_trips<Queue>};
}

// The value that `part` of the samples are at or below. 0.5 is the middle one.
template <typename T>
T at_part(std::vector<T> samples, double part) {
  std::sort(samples.begin(), samples.end());
  const std::size_t place = static_cast<std::size_t>(part * static_cast<double>(samples.size()));
  return samples[std::min(place, samples.size() - 1)];
}

void compare(std::size_t slots, std::vector<Entry> entries, std::mt19937& random) {
  std::vector<std::size_t> order;
  for (std::size_t i = 0; i < entries.size(); ++i) order.push_back(i);
  for (int round = 0; round < kRounds; ++round) {
    std::shuffle(order.begin(), order.end(), random);
    for (std::size_t i : order) entries[i].speeds.push_back(entries[i].stream());
    for (std::size_t i : order) entries[i].trip_averages.push_back(entries[i].trip(entries[i].trips));
  }

  std::printf("### %zu slots\n\n", slots);
  std::printf("| Queue | Million messages a second | Slowest to fastest round | "
              "Our speed divided by its speed (above 1, we are faster) | Rounds we won |\n"
              "| --- | --- | --- | --- | --- |\n");
  for (const Entry& e : entries) {
    std::printf("| %s | %.1f | %.1f to %.1f |", e.name.c_str(), at_part(e.speeds, 0.5),
                at_part(e.speeds, 0.0), at_part(e.speeds, 1.0));
    if (&e == &entries[0]) {
      std::printf(" | |\n");
      continue;
    }
    std::vector<double> ratios;
    int won = 0;
    for (int round = 0; round < kRounds; ++round) {
      ratios.push_back(entries[0].speeds[round] / e.speeds[round]);
      won += entries[0].speeds[round] > e.speeds[round];
    }
    std::printf(" %.2f (%.2f to %.2f) | %d of %d |\n", at_part(ratios, 0.5), at_part(ratios, 0.0),
                at_part(ratios, 1.0), won, kRounds);
  }
  std::printf("\n| Round trip (ns) | Average, middle round | Slowest to fastest round | p50 | p99 | p99.9 |\n"
              "| --- | --- | --- | --- | --- | --- |\n");
  for (const Entry& e : entries) {
    std::printf("| %s | %.0f | %.0f to %.0f | %lld | %lld | %lld |\n", e.name.c_str(),
                at_part(e.trip_averages, 0.5), at_part(e.trip_averages, 1.0),
                at_part(e.trip_averages, 0.0), static_cast<long long>(at_part(e.trips, 0.5)),
                static_cast<long long>(at_part(e.trips, 0.99)),
                static_cast<long long>(at_part(e.trips, 0.999)));
  }
  std::printf("\n");
}

}  // namespace

int main() {
  ask_for_a_fast_core();
  std::mt19937 random(std::random_device{}());
  // Boost keeps one slot empty. With a power of two in total it can use a faster way to go
  // around the end, so it also gets a row with one slot less.
  compare(64, {entry<Ours<64>>("Velaire"), entry<Rigtorp<64>>("rigtorp::SPSCQueue"),
               entry<Boost<64>>("boost::lockfree::spsc_queue"),
               entry<Boost<63>>("boost::lockfree::spsc_queue, 63 slots")}, random);
  compare(1'024, {entry<Ours<1'024>>("Velaire"), entry<Rigtorp<1'024>>("rigtorp::SPSCQueue"),
                  entry<Boost<1'024>>("boost::lockfree::spsc_queue"),
                  entry<Boost<1'023>>("boost::lockfree::spsc_queue, 1,023 slots")}, random);
}
