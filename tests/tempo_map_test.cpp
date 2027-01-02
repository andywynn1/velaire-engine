#include "velaire/tempo_map.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <vector>

using velaire::main_bpm;
using velaire::SongRises;
using velaire::TempoPart;

namespace {

std::vector<TempoPart> find_tempo_map(const SongRises& song) {
  velaire::Workers alone(1);
  return velaire::find_tempo_map(song, alone);
}

// Adds a hit on every beat from one step up to another. As in a real song, a hit spills
// into the steps next to it.
void add_beats(std::vector<float>& list, double bpm, float strength, double from, double to) {
  for (double place = from; place < to; place += 6'000.0 / bpm) {
    const std::size_t t = static_cast<std::size_t>(std::lround(place));
    if (t + 1 >= list.size()) break;
    list[t] += strength;
    if (t > 0) list[t - 1] += strength / 2;
    list[t + 1] += strength / 2;
  }
}

SongRises make_song(int steps) {
  const std::vector<float> silence(static_cast<std::size_t>(steps), 0.0f);
  return {silence, silence, silence};
}

// Kicks on the beat, louder cymbals halfway between them, and a chord on every fourth beat.
void add_band(SongRises& song, double bpm, double from, double to) {
  add_beats(song.all, bpm, 6.0f, from, to);
  add_beats(song.all, bpm, 10.0f, from + 3'000.0 / bpm, to);
  add_beats(song.bass, bpm, 5.0f, from, to);
  add_beats(song.middle, bpm / 4, 5.0f, from, to);
}

}  // namespace

TEST(TempoMap, OneSpeedIsOnePart) {
  for (const double bpm : {90.0, 126.0, 150.0, 174.5, 200.0}) {
    SongRises song = make_song(9'000);
    add_band(song, bpm, 13.0, 9'000.0);
    const std::vector<TempoPart> tempo = find_tempo_map(song);
    ASSERT_EQ(tempo.size(), 1u) << bpm;
    EXPECT_NEAR(tempo[0].bpm, bpm, 0.05);
    EXPECT_NEAR(static_cast<double>(tempo[0].start_us), 130'000.0, 15'000.0) << bpm;
  }
}

TEST(TempoMap, FindsWhereTheSpeedChanges) {
  SongRises song = make_song(12'000);
  add_band(song, 160.0, 20.0, 5'000.0);
  add_band(song, 194.7, 5'000.0, 12'000.0);
  const std::vector<TempoPart> tempo = find_tempo_map(song);
  ASSERT_EQ(tempo.size(), 2u);
  EXPECT_NEAR(tempo[0].bpm, 160.0, 0.1);
  EXPECT_NEAR(tempo[1].bpm, 194.7, 0.1);
  EXPECT_NEAR(static_cast<double>(tempo[1].start_us), 50e6, 1.5e6);
  // The new part starts on one of its own beats.
  const double beats = (static_cast<double>(tempo[1].start_us) / 1e6 - 50.0) * tempo[1].bpm / 60.0;
  EXPECT_NEAR(beats, std::round(beats), 0.06);
}

TEST(TempoMap, FindsAJumpAtTheSameSpeed) {
  // A pause of a third of a beat in the middle, and then the same speed again.
  SongRises song = make_song(12'000);
  add_band(song, 150.0, 0.0, 6'000.0);
  add_band(song, 150.0, 6'013.0, 12'000.0);
  const std::vector<TempoPart> tempo = find_tempo_map(song);
  ASSERT_EQ(tempo.size(), 2u);
  EXPECT_NEAR(tempo[0].bpm, 150.0, 0.1);
  EXPECT_NEAR(tempo[1].bpm, 150.0, 0.1);
}

TEST(TempoMap, AShortFillIsNotAPart) {
  SongRises song = make_song(12'000);
  add_band(song, 150.0, 0.0, 6'000.0);
  add_band(song, 187.0, 6'000.0, 6'240.0);
  add_band(song, 150.0, 6'240.0, 12'000.0);
  EXPECT_EQ(find_tempo_map(song).size(), 1u);
}

TEST(TempoMap, CountsSlowerWhenEveryOtherBeatIsDifferent) {
  // Drums on every beat of 80 BPM, and only a quiet tick halfway.
  SongRises song = make_song(9'000);
  add_band(song, 80.0, 0.0, 9'000.0);
  for (std::vector<float>* list : {&song.all, &song.bass, &song.middle}) {
    list->assign(list->size(), 0.0f);
    add_beats(*list, 80.0, 10.0f, 0.0, 9'000.0);
    add_beats(*list, 80.0, 2.0f, 37.5, 9'000.0);
  }
  const std::vector<TempoPart> tempo = find_tempo_map(song);
  ASSERT_EQ(tempo.size(), 1u);
  EXPECT_NEAR(tempo[0].bpm, 80.0, 0.05);
}

TEST(TempoMap, IsSureOfASteadySong) {
  SongRises song = make_song(9'000);
  add_band(song, 150.0, 0.0, 9'000.0);
  const std::vector<TempoPart> tempo = find_tempo_map(song);
  ASSERT_EQ(tempo.size(), 1u);
  EXPECT_GT(tempo[0].sure, 0.9);
  EXPECT_LE(tempo[0].sure, 1.0);
}

TEST(TempoMap, IsLessSureWhereTheBeatIsGone) {
  // A steady minute, and then half a minute of hits at places that follow no beat.
  SongRises song = make_song(9'000);
  add_band(song, 150.0, 0.0, 6'000.0);
  std::uint32_t random = 1;
  for (int place = 6'000; place < 8'990;) {
    add_beats(song.all, 150.0, 8.0f, place, place + 1);
    random = random * 1'103'515'245u + 12'345u;
    place += 15 + static_cast<int>(random / 65'536u % 40u);
  }
  const std::vector<TempoPart> tempo = find_tempo_map(song);
  ASSERT_GE(tempo.size(), 2u);
  EXPECT_GT(tempo.front().sure, 0.9);
  EXPECT_LT(tempo.back().sure, 0.7);
  EXPECT_NEAR(static_cast<double>(tempo[1].start_us), 60e6, 6e6);
  // The beats go on without a jump, when it is the same speed.
  if (tempo[1].bpm == tempo[0].bpm) {
    const double beats =
        static_cast<double>(tempo[1].start_us - tempo[0].start_us) * tempo[0].bpm / 60e6;
    EXPECT_NEAR(beats, std::round(beats), 0.001);
  }
}

TEST(TempoMap, TripletsAreNotTheBeat) {
  // 120 BPM with three notes in each beat, the first one loudest. Three of those notes are
  // a quarter of 160 BPM.
  SongRises song = make_song(9'000);
  for (std::vector<float>* list : {&song.all, &song.middle}) {
    add_beats(*list, 120.0, 10.0f, 0.0, 9'000.0);
    add_beats(*list, 360.0, 4.0f, 0.0, 9'000.0);
  }
  const std::vector<TempoPart> tempo = find_tempo_map(song);
  ASSERT_EQ(tempo.size(), 1u);
  EXPECT_NEAR(std::fmod(tempo[0].bpm, 60.0), 0.0, 0.1);  // 60, 120 or 180, but not 160
}

TEST(TempoMap, SilenceAndVeryShortSongs) {
  EXPECT_TRUE(find_tempo_map(make_song(3'000)).empty());
  EXPECT_TRUE(find_tempo_map(make_song(0)).empty());
  for (const int steps : {1, 2, 40, 150, 499, 700}) {
    SongRises song = make_song(steps);
    add_band(song, 150.0, 0.0, steps);
    EXPECT_LE(find_tempo_map(song).size(), 1u) << steps;  // and it doesn't crash
  }
}

TEST(MainBpm, IsTheOneThatCoversTheMostTime) {
  const std::vector<TempoPart> tempo{
      {0, 160.0, 1.0}, {30'000'000, 194.7, 1.0}, {65'000'000, 160.0, 1.0}};
  EXPECT_EQ(main_bpm(tempo, 80'000'000), 160.0);  // 30 + 15 seconds against 35
  EXPECT_EQ(main_bpm(tempo, 66'000'000), 194.7);
  EXPECT_EQ(main_bpm({}, 1'000), 0.0);
}
