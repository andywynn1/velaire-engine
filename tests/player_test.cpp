#include "velaire/player.hpp"

#include <gtest/gtest.h>

#include <array>
#include <vector>

using velaire::SongPlayer;

// A tiny song, 6 frames long. Left and right differ so a mix-up shows.
const std::vector<float> kLeft{0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f};
const std::vector<float> kRight{-0.1f, -0.2f, -0.3f, -0.4f, -0.5f, -0.6f};

// The browser asks for 128 frames at a time. These tests ask for 4, which is
// easier to read. A block starts full of junk (9) so leftovers show.
using Block = std::array<float, 4>;
constexpr Block kJunk{9.0f, 9.0f, 9.0f, 9.0f};

SongPlayer make_player() {
  SongPlayer player;
  player.load(kLeft.data(), kRight.data(), 6, 48'000);
  return player;
}

// frames_left.

TEST(PlayerFramesLeft, WholeSongAtTheStart) {
  EXPECT_EQ(make_player().frames_left(), 6);
}

// render.

TEST(PlayerRender, FirstBlockIsTheStartOfTheSong) {
  SongPlayer player = make_player();
  Block left = kJunk;
  Block right = kJunk;
  player.render(left.data(), right.data(), 4);

  EXPECT_EQ(left, (Block{0.1f, 0.2f, 0.3f, 0.4f}));
  EXPECT_EQ(right, (Block{-0.1f, -0.2f, -0.3f, -0.4f}));
  EXPECT_EQ(player.frames_left(), 2);
}

TEST(PlayerRender, SecondBlockContinuesThenGoesSilent) {
  SongPlayer player = make_player();
  Block left = kJunk;
  Block right = kJunk;
  player.render(left.data(), right.data(), 4);
  player.render(left.data(), right.data(), 4);

  EXPECT_EQ(left, (Block{0.5f, 0.6f, 0.0f, 0.0f}));
  EXPECT_EQ(right, (Block{-0.5f, -0.6f, 0.0f, 0.0f}));
  EXPECT_EQ(player.frames_left(), 0);
}

TEST(PlayerRender, NoSongIsSilence) {
  SongPlayer player;
  Block left = kJunk;
  Block right = kJunk;
  player.render(left.data(), right.data(), 4);

  EXPECT_EQ(left, (Block{0.0f, 0.0f, 0.0f, 0.0f}));
  EXPECT_EQ(right, (Block{0.0f, 0.0f, 0.0f, 0.0f}));
}

// position_us.

TEST(PlayerPosition, StartsAtZero) {
  EXPECT_EQ(make_player().position_us(), 0);
}

TEST(PlayerPosition, FourFramesAt48kHz) {
  SongPlayer player = make_player();
  Block left = kJunk;
  Block right = kJunk;
  player.render(left.data(), right.data(), 4);

  // 4 / 48,000 of a second is 83.33 us. Whole numbers drop the .33.
  EXPECT_EQ(player.position_us(), 83);
}

// One block after the end of the song is silence, and the position does not move.
TEST(PlayerPosition, StopsMovingAfterTheEnd) {
  SongPlayer player = make_player();
  Block left = kJunk;
  Block right = kJunk;

  player.render(left.data(), right.data(), 4);
  player.render(left.data(), right.data(), 4);
  const std::int64_t position_at_end = player.position_us();

  player.render(left.data(), right.data(), 4);

  EXPECT_EQ(left, (Block{0.0f, 0.0f, 0.0f, 0.0f}));
  EXPECT_EQ(right, (Block{0.0f, 0.0f, 0.0f, 0.0f}));
  EXPECT_EQ(player.position_us(), position_at_end);
}
