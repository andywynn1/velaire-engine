#include "velaire/clock.hpp"
#include "velaire/judge.hpp"

#include <gtest/gtest.h>

using velaire::ClockPair;
using velaire::page_to_audio_us;
using velaire::page_to_song_us;

// The audio clock said 2 s at the same moment the page clock said 10 s.
constexpr ClockPair kPair{.audio_us = 2'000'000, .page_us = 10'000'000};

// The song started when the audio clock said 0.5 s.
constexpr std::int64_t kSongStartUs = 500'000;

// Page time to audio time.

TEST(PageToAudio, SameMomentAsThePair) {
  EXPECT_EQ(page_to_audio_us(kPair, 10'000'000), 2'000'000);
}
TEST(PageToAudio, AfterThePair) {
  EXPECT_EQ(page_to_audio_us(kPair, 10'300'000), 2'300'000);
}
TEST(PageToAudio, BeforeThePair) {
  EXPECT_EQ(page_to_audio_us(kPair, 9'900'000), 1'900'000);
}

// Page time to song time.

TEST(PageToSong, SongStartIsZero) {
  EXPECT_EQ(page_to_song_us(kPair, kSongStartUs, 8'500'000), 0);
}
TEST(PageToSong, AfterTheSongStarts) {
  EXPECT_EQ(page_to_song_us(kPair, kSongStartUs, 10'000'000), 1'500'000);
}
TEST(PageToSong, BeforeTheSongStartsIsNegative) {
  EXPECT_EQ(page_to_song_us(kPair, kSongStartUs, 8'400'000), -100'000);
}

// Drift: this audio clock gains 50 us every second. After 10 minutes
// (600 s) it has gained 30,000 us, which is 30 ms.
TEST(PageToSong, AFreshPairFixesDrift) {
  constexpr ClockPair old_pair{.audio_us = 0, .page_us = 0};
  constexpr ClockPair fresh_pair{.audio_us = 600'030'000, .page_us = 600'000'000};

  EXPECT_EQ(page_to_song_us(old_pair, 0, 600'000'000), 600'000'000);    // 30 ms off
  EXPECT_EQ(page_to_song_us(fresh_pair, 0, 600'000'000), 600'030'000);  // correct
}

// A note is due 2 s into the song. The key is pressed 15 ms late.
TEST(PageToSong, LatePressIsJudgedInSongTime) {
  constexpr std::int64_t due_time_us = 2'000'000;
  constexpr std::int64_t press_offset_us = 15'000;

  const std::int64_t press_page_us =
      kPair.page_us + (kSongStartUs + due_time_us + press_offset_us -
                       kPair.audio_us);
  const std::int64_t press_song_us =
      page_to_song_us(kPair, kSongStartUs, press_page_us);

  EXPECT_EQ(press_song_us, due_time_us + press_offset_us);
  EXPECT_EQ(velaire::judge_press(due_time_us, press_song_us),
            velaire::Judgment::Perfect);
}
