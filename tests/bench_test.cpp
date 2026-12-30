#include "bench.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

namespace {

using velaire::measure;
using velaire::percentile;

// 1, 2, 3 ... count
std::vector<std::int64_t> count_up_to(int count) {
  std::vector<std::int64_t> samples;
  for (int i = 1; i <= count; ++i) samples.push_back(i);
  return samples;
}

void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

TEST(BenchPercentile, SortsTheSamplesFirst) {
  EXPECT_EQ(percentile({50, 10, 40, 20, 30}, 50), 30);
}

TEST(BenchPercentile, OfOneHundredSamples) {
  EXPECT_EQ(percentile(count_up_to(100), 50), 50);
  EXPECT_EQ(percentile(count_up_to(100), 99), 99);
  EXPECT_EQ(percentile(count_up_to(100), 100), 100);
}

TEST(BenchPercentile, RoundsThePositionUp) {
  // 99% of 10 samples is 9.9 samples, so it takes all 10.
  EXPECT_EQ(percentile(count_up_to(10), 99), 10);
  // 50% of 5 samples is 2.5 samples, so it takes 3.
  EXPECT_EQ(percentile(count_up_to(5), 50), 3);
}

TEST(BenchPercentile, OfOneSampleIsThatSample) {
  EXPECT_EQ(percentile({7}, 1), 7);
  EXPECT_EQ(percentile({7}, 99), 7);
}

TEST(BenchMeasure, KeepsOneTimePerRunAndDropsTheWarmup) {
  int calls = 0;
  const std::vector<std::int64_t> samples = measure(3, 5, [] {}, [&] { ++calls; });
  EXPECT_EQ(calls, 8);  // 3 warmup runs + 5 kept runs
  EXPECT_EQ(samples.size(), 5u);
}

TEST(BenchMeasure, PreparesBeforeEveryRun) {
  std::string order;
  measure(1, 2, [&] { order += 'p'; }, [&] { order += 'w'; });
  EXPECT_EQ(order, "pwpwpw");
}

TEST(BenchMeasure, DropsTheFirstRunsNotTheLast) {
  // Only the warmup run is slow, so no kept time may be slow.
  int calls = 0;
  const std::vector<std::int64_t> samples = measure(1, 3, [] {}, [&] {
    if (++calls == 1) sleep_ms(200);
  });
  ASSERT_EQ(samples.size(), 3u);
  EXPECT_LT(percentile(samples, 100), 200'000'000);
}

TEST(BenchMeasure, TimesTheWorkInNanoseconds) {
  const std::vector<std::int64_t> samples = measure(0, 2, [] {}, [] { sleep_ms(5); });
  ASSERT_EQ(samples.size(), 2u);
  EXPECT_GE(samples[0], 5'000'000);  // sleeping can take longer than asked, never shorter
  EXPECT_GE(samples[1], 5'000'000);
}

TEST(BenchMeasure, DoesNotTimeThePreparing) {
  const std::vector<std::int64_t> samples = measure(0, 2, [] { sleep_ms(200); }, [] {});
  ASSERT_EQ(samples.size(), 2u);
  EXPECT_LT(percentile(samples, 100), 200'000'000);
}

TEST(BenchPercentile, FindsRareSlowRuns) {
  std::vector<std::int64_t> samples(97, 10);
  samples.insert(samples.end(), 3, 5'000);

  EXPECT_EQ(percentile(samples, 50), 10);
  EXPECT_EQ(percentile(samples, 99), 5'000);
}

}  // namespace
