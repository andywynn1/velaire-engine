#include "alloc_counter.hpp"

#include <gtest/gtest.h>

#include <array>
#include <vector>

#include "live_mixer.hpp"
#include "velaire/matcher.hpp"
#include "velaire/mixer.hpp"
#include "velaire/player.hpp"
#include "velaire/ring_buffer.hpp"

using velaire::Chart;
using velaire::NoteMatcher;
using velaire::SongPlayer;

// The counter itself. A counter that is stuck at 0 would make
// every test below pass, so check that it moves.

TEST(AllocCounter, CountsEachNew) {
  const long before = allocation_count();
  void* first = ::operator new(16);
  void* second = ::operator new(16);
  const long after = allocation_count();
  ::operator delete(first);
  ::operator delete(second);
  EXPECT_EQ(after - before, 2);
}
TEST(AllocCounter, SeesInsideAVector) {
  std::vector<float> samples;
  const long before = allocation_count();
  samples.resize(1000);
  const long after = allocation_count();
  // Use the memory, or a fast build may skip a vector nobody looks at.
  float* volatile used = samples.data();
  EXPECT_NE(used, nullptr);
  EXPECT_GE(after - before, 1);
}
TEST(AllocCounter, MemoryFromNewIsUsable) {
  std::vector<int> numbers;
  for (int i = 0; i < 10'000; ++i) numbers.push_back(i);
  EXPECT_EQ(numbers.front(), 0);
  EXPECT_EQ(numbers.back(), 9'999);
}

// Judging has no audio deadline, but it should not ask for memory either.
TEST(AllocMatcher, PlayingNotesAsksForNoMemory) {
  const Chart chart{.notes = {
      {.lane = 0, .time_us = 1'000'000},
      {.lane = 0, .time_us = 2'000'000, .duration_us = 500'000},
      {.lane = 0, .time_us = 4'000'000},
  }};
  NoteMatcher matcher(chart);  // sets up its lists here, before the game starts

  const long before = allocation_count();
  matcher.press(0, 1'000'000);
  matcher.press(0, 1'500'000);  // an empty press
  matcher.press(0, 2'000'000);
  matcher.release(0, 2'500'000);
  matcher.close_late_notes(0, 9'000'000);
  const long after = allocation_count();

  EXPECT_EQ(matcher.score_keeper().judged_count(), 5);
  EXPECT_EQ(after - before, 0);
}

// Plays a whole 3 second song, plus one block of the silence after it. All the
// memory is set up before the first count.
TEST(AllocPlayer, PlayingAWholeSongAsksForNoMemory) {
  std::vector<float> samples(144'000, 0.5f);
  SongPlayer player;
  player.load(samples.data(), samples.data(), 144'000, 48'000);

  std::array<float, 128> left;
  std::array<float, 128> right;

  const long before = allocation_count();
  while (player.frames_left() > 0) {
    player.render(left.data(), right.data(), 128);
  }
  player.render(left.data(), right.data(), 128);
  const long after = allocation_count();

  EXPECT_EQ(player.frames_left(), 0);
  EXPECT_EQ(after - before, 0);
}

// The whole path of a hitsound: into the ring buffer, out of it, and mixed.
TEST(AllocMixer, PlayingHitsoundsAsksForNoMemory) {
  std::vector<float> samples(1'280, 0.25f);
  velaire::Mixer mixer;
  mixer.load_song(samples.data(), samples.data(), 1'280, 48'000);
  mixer.load_hitsound(samples.data(), 200);
  velaire::RingBuffer<velaire::Command, 8> commands;

  std::array<float, 128> left{};
  std::array<float, 128> right{};
  velaire::Command command;

  const long before = allocation_count();
  while (mixer.frames_left() > 0) {
    commands.push({.type = velaire::CommandType::PlayHitsound});
    while (commands.pop(command)) mixer.apply(command);
    mixer.render(left.data(), right.data(), 128);
  }
  const long after = allocation_count();

  EXPECT_EQ(left[0], 0.75f);  // the song and two hitsounds
  EXPECT_EQ(after - before, 0);
}

TEST(AllocLiveMixer, FillingABlockAsksForNoMemory) {
  const std::vector<float> song(48'000, 0.1f);
  const std::vector<float> hitsound(1'920, 0.1f);
  static velaire::LiveMixer live;
  live.load_song(song.data(), song.data(), 48'000, 48'000);
  live.load_hitsound(hitsound.data(), 1'920);
  std::array<float, 2 * 64> out{};
  std::int64_t speaker_ns = 0;
  const long before = allocation_count();
  for (int block = 0; block < 1'000; ++block) {  // past the end of the song
    live.push({.type = velaire::CommandType::PlayHitsound});
    live.fill(out.data(), 2, 64, block);
    live.next_hit(speaker_ns);
  }
  EXPECT_EQ(allocation_count() - before, 0);
}
