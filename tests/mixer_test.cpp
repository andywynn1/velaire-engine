#include "velaire/mixer.hpp"

#include <gtest/gtest.h>

#include <array>
#include <vector>

using velaire::Command;
using velaire::CommandType;
using velaire::Mixer;

// Numbers like 0.25 and 0.5 are exact in a float, so direct comparison is safe here.
// The song is quiet and steady, so any hitsound on top of it is easy to see.
const std::vector<float> kLeft(12, 0.25f);
const std::vector<float> kRight(12, -0.25f);
const std::vector<float> kHitsound{0.5f, 0.125f};

// The browser asks for 128 frames at a time. These tests ask for 4.
using Block = std::array<float, 4>;

bool block_equal(const Block& left, const Block& right) {
  for (int i = 0; i < 4; ++i) {
    if (left[i] != right[i]) return false;
  }
  return true;
}

Mixer make_mixer() {
  Mixer mixer;
  mixer.load_song(kLeft.data(), kRight.data(), 12, 48'000);
  mixer.load_hitsound(kHitsound.data(), 2);
  return mixer;
}

Block render_left(Mixer& mixer) {
  Block left{9.0f, 9.0f, 9.0f, 9.0f};
  Block right = left;
  mixer.render(left.data(), right.data(), 4);
  return left;
}

Command hitsound_at(std::int64_t frame) {
  return {.type = CommandType::PlayHitsound, .start_frame = frame};
}

// Volume.

TEST(MixerVolume, FullVolumeLeavesTheSongAlone) {
  Mixer mixer = make_mixer();
  Block left{};
  Block right{};
  mixer.render(left.data(), right.data(), 4);
  EXPECT_TRUE(block_equal(left, (Block{0.25f, 0.25f, 0.25f, 0.25f})));
  EXPECT_TRUE(block_equal(right, (Block{-0.25f, -0.25f, -0.25f, -0.25f})));
  EXPECT_EQ(mixer.frames_left(), 8);
}

TEST(MixerVolume, EachChannelHasItsOwn) {
  Mixer mixer = make_mixer();
  mixer.apply({.type = CommandType::SetSongVolume, .volume = 0.0f});
  mixer.apply({.type = CommandType::SetHitsoundVolume, .volume = 0.5f});
  mixer.apply(hitsound_at(0));
  EXPECT_TRUE(block_equal(render_left(mixer), (Block{0.25f, 0.0625f, 0.0f, 0.0f})));
}

// Hitsounds.

TEST(MixerHitsound, StartsInTheMiddleOfABlock) {
  Mixer mixer = make_mixer();
  mixer.apply(hitsound_at(1));
  EXPECT_TRUE(block_equal(render_left(mixer), (Block{0.25f, 0.75f, 0.375f, 0.25f})));
}

TEST(MixerHitsound, CarriesOnIntoTheNextBlock) {
  Mixer mixer = make_mixer();
  mixer.apply(hitsound_at(3));
  EXPECT_TRUE(block_equal(render_left(mixer), (Block{0.25f, 0.25f, 0.25f, 0.75f})));
  EXPECT_TRUE(block_equal(render_left(mixer), (Block{0.375f, 0.25f, 0.25f, 0.25f})));
}

TEST(MixerHitsound, WaitsForALaterBlock) {
  Mixer mixer = make_mixer();
  mixer.apply(hitsound_at(5));
  EXPECT_TRUE(block_equal(render_left(mixer), (Block{0.25f, 0.25f, 0.25f, 0.25f})));
  EXPECT_TRUE(block_equal(render_left(mixer), (Block{0.25f, 0.75f, 0.375f, 0.25f})));
}

TEST(MixerHitsound, LateOneStartsRightAway) {
  Mixer mixer = make_mixer();
  render_left(mixer);  // frames 0 to 3 are gone
  mixer.apply(hitsound_at(1));
  EXPECT_TRUE(block_equal(render_left(mixer), (Block{0.75f, 0.375f, 0.25f, 0.25f})));
}

TEST(MixerHitsound, PlaysInBothEars) {
  Mixer mixer = make_mixer();
  mixer.apply(hitsound_at(0));
  Block left{};
  Block right{};
  mixer.render(left.data(), right.data(), 4);
  EXPECT_TRUE(block_equal(right, (Block{0.25f, -0.125f, -0.25f, -0.25f})));
}

TEST(MixerHitsound, StillPlaysAfterTheSongEnds) {
  Mixer mixer = make_mixer();
  for (int block = 0; block < 3; ++block) render_left(mixer);  // all 12 frames
  mixer.apply(hitsound_at(13));
  EXPECT_TRUE(block_equal(render_left(mixer), (Block{0.0f, 0.5f, 0.125f, 0.0f})));
}

TEST(MixerHitsound, FinishedVoicesGetUsedAgain) {
  Mixer mixer = make_mixer();
  mixer.apply({.type = CommandType::SetSongVolume, .volume = 0.0f});
  for (int i = 0; i < 3 * Mixer::kMaxVoices; ++i) {
    mixer.apply(hitsound_at(0));
    ASSERT_TRUE(block_equal(render_left(mixer), (Block{0.5f, 0.125f, 0.0f, 0.0f})));
  }
}

// Too loud.

TEST(MixerClamp, NeverGoesPastTheSpeakersLimit) {
  Mixer mixer = make_mixer();
  for (int i = 0; i < 4; ++i) mixer.apply(hitsound_at(0));
  EXPECT_TRUE(block_equal(render_left(mixer), (Block{1.0f, 0.75f, 0.25f, 0.25f})));
}

// One more hitsound than there are voices, all at frame 0. The hitsound volume is
// 1/32 (0.03125f), so nothing reaches the limit.
// Frame 0 must be exactly kMaxVoices hitsounds loud, because the last one is dropped.
TEST(MixerHitsound, DropsOneWhenEveryVoiceIsBusy) {
  Mixer mixer = make_mixer();
  mixer.apply({.type = CommandType::SetSongVolume, .volume = 0.0f});
  mixer.apply({.type = CommandType::SetHitsoundVolume, .volume = 0.03125f});

  for (int i = 0; i <= Mixer::kMaxVoices; ++i) {
    mixer.apply(hitsound_at(0));
  }

  const float frame0 = static_cast<float>(Mixer::kMaxVoices) * 0.5f * 0.03125f;
  const float frame1 = static_cast<float>(Mixer::kMaxVoices) * 0.125f * 0.03125f;
  EXPECT_TRUE(block_equal(render_left(mixer), (Block{frame0, frame1, 0.0f, 0.0f})));
}
