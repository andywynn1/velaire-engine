// The native program's own parts that don't need a Mac.
#include "live_mixer.hpp"
#include "tick.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

using velaire::Command;
using velaire::CommandType;
using velaire::LiveMixer;

TEST(LiveMixer, HitsoundStartsAtTheFirstFrameOfTheBlock) {
  const std::vector<float> hitsound{0.5f, 0.25f};
  LiveMixer live;
  live.load_hitsound(hitsound.data(), 2);
  std::vector<float> out(8);
  live.fill(out.data(), 2, 4, 1'000);
  EXPECT_EQ(out, std::vector<float>(8, 0.0f));

  ASSERT_TRUE(live.push({.type = CommandType::PlayHitsound}));
  live.fill(out.data(), 2, 4, 2'000);
  EXPECT_EQ(out, (std::vector<float>{0.5f, 0.5f, 0.25f, 0.25f, 0, 0, 0, 0}));
}

TEST(LiveMixer, ReportsEachHitsoundOnce) {
  LiveMixer live;
  std::vector<float> out(8);
  std::int64_t speaker_ns = 0;
  live.fill(out.data(), 2, 4, 1'000);
  EXPECT_FALSE(live.next_hit(speaker_ns));

  live.push({.type = CommandType::SetSongVolume, .volume = 0.5f});  // not a hitsound
  live.push({.type = CommandType::PlayHitsound});
  live.fill(out.data(), 2, 4, 2'000);
  live.push({.type = CommandType::PlayHitsound});
  live.fill(out.data(), 2, 4, 3'000);
  ASSERT_TRUE(live.next_hit(speaker_ns));
  EXPECT_EQ(speaker_ns, 2'000);
  ASSERT_TRUE(live.next_hit(speaker_ns));
  EXPECT_EQ(speaker_ns, 3'000);
  EXPECT_FALSE(live.next_hit(speaker_ns));
}

TEST(LiveMixer, BigBlocksKeepEveryFrame) {
  constexpr int kFrames = 2 * LiveMixer::kMaxFrames + 7;
  std::vector<float> left(kFrames);
  std::vector<float> right(kFrames);
  for (int i = 0; i < kFrames; ++i) {
    left[i] = static_cast<float>(i) / kFrames;
    right[i] = -left[i];
  }
  LiveMixer live;
  live.load_song(left.data(), right.data(), kFrames, 48'000);
  std::vector<float> out(kFrames * 2);
  live.fill(out.data(), 2, kFrames, 0);
  for (int i = 0; i < kFrames; ++i) {
    ASSERT_EQ(out[2 * i], left[i]) << i;
    ASSERT_EQ(out[2 * i + 1], right[i]) << i;
  }
}

TEST(LiveMixer, OtherSpeakerCounts) {
  const std::vector<float> left{0.5f};
  const std::vector<float> right{0.25f};
  LiveMixer mono;
  mono.load_song(left.data(), right.data(), 1, 48'000);
  std::vector<float> one(1, 9.0f);
  mono.fill(one.data(), 1, 1, 0);
  EXPECT_EQ(one, (std::vector<float>{0.375f}));

  LiveMixer four;
  four.load_song(left.data(), right.data(), 1, 48'000);
  std::vector<float> out(4, 9.0f);
  four.fill(out.data(), 4, 1, 0);
  EXPECT_EQ(out, (std::vector<float>{0.5f, 0.25f, 0.0f, 0.0f}));
}

TEST(FindTick, FindsAQuietTickInNoise) {
  const std::vector<float> tick = velaire::make_tick(48'000);
  std::vector<float> recording(48'000);
  std::uint32_t seed = 7;
  for (float& sample : recording) {
    seed = seed * 1'664'525u + 1'013'904'223u;
    sample = (static_cast<float>(seed >> 16) / 65'536.0f - 0.5f) * 0.01f;
  }
  // Upside down and at 5% volume.
  for (std::size_t i = 0; i < tick.size(); ++i) recording[20'000 + i] -= 0.05f * tick[i];

  const velaire::TickMatch match = velaire::find_tick(recording, tick, 15'000, 25'000);
  EXPECT_NEAR(static_cast<double>(match.start_frame), 20'000.0, 1.0);
  EXPECT_GT(match.likeness, 0.6);
  // And it does not find one where there is none.
  EXPECT_LT(velaire::find_tick(recording, tick, 30'000, 40'000).likeness, 0.3);
}

TEST(FindTick, StaysInsideTheRecording) {
  const std::vector<float> tick = velaire::make_tick(48'000);
  EXPECT_EQ(velaire::find_tick({}, tick, 0, 100).start_frame, -1);
  const std::vector<float> silence(3'000, 0.0f);
  EXPECT_EQ(velaire::find_tick(silence, tick, -50, 99'999).start_frame, -1);
}
