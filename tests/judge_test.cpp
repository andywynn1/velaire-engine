#include "velaire/judge.hpp"

#include <gtest/gtest.h>

using velaire::Judgment;
using velaire::judge_press;

// The note is due at 1 second in every test.
constexpr std::int64_t kNoteUs = 1'000'000;

TEST(Judge, FifteenMsLateIsPerfect) {
  EXPECT_EQ(judge_press(kNoteUs, kNoteUs + 15'000), Judgment::Perfect);
}

TEST(Judge, TwentyMsLateIsPerfect) {
    EXPECT_EQ(judge_press(1'000'000, 1'020'000), Judgment::Perfect);
}
TEST(Judge, TwentyOneMsLateIsGreat) {
    EXPECT_EQ(judge_press(1'000'000, 1'021'000), Judgment::Great);
}
TEST(Judge, NinetyOneMsLateIsOk) {
    EXPECT_EQ(judge_press(1'000'000, 1'091'000), Judgment::Ok);
}
TEST(Judge, FifteenMsEarlyIsPerfect) {
    EXPECT_EQ(judge_press(1'000'000, 985'000), Judgment::Perfect);
}
TEST(Judge, FortyFiveMsLateIsGreat) {
    EXPECT_EQ(judge_press(1'000'000, 1'045'000), Judgment::Great);
}
TEST(Judge, FortySixMsLateIsGood) {
    EXPECT_EQ(judge_press(1'000'000, 1'046'000), Judgment::Good);
}
TEST(Judge, NinetyMsLateIsGood) {
    EXPECT_EQ(judge_press(1'000'000, 1'090'000), Judgment::Good);
}

// Same edges, pressed early.
TEST(Judge, TwentyMsEarlyIsPerfect) {
    EXPECT_EQ(judge_press(1'000'000, 980'000), Judgment::Perfect);
}
TEST(Judge, TwentyOneMsEarlyIsGreat) {
    EXPECT_EQ(judge_press(1'000'000, 979'000), Judgment::Great);
}
TEST(Judge, FortyFiveMsEarlyIsGreat) {
    EXPECT_EQ(judge_press(1'000'000, 955'000), Judgment::Great);
}
TEST(Judge, FortySixMsEarlyIsGood) {
    EXPECT_EQ(judge_press(1'000'000, 954'000), Judgment::Good);
}
TEST(Judge, NinetyMsEarlyIsGood) {
    EXPECT_EQ(judge_press(1'000'000, 910'000), Judgment::Good);
}
TEST(Judge, NinetyOneMsEarlyIsOk) {
    EXPECT_EQ(judge_press(1'000'000, 909'000), Judgment::Ok);
}

// The edge of Ok, both sides.
TEST(Judge, OneThirtyFiveMsIsOk) {
    EXPECT_EQ(judge_press(1'000'000, 1'135'000), Judgment::Ok);
    EXPECT_EQ(judge_press(1'000'000, 865'000), Judgment::Ok);
}
TEST(Judge, PastOneThirtyFiveMsIsMiss) {
    EXPECT_EQ(judge_press(1'000'000, 1'135'001), Judgment::Miss);
    EXPECT_EQ(judge_press(1'000'000, 864'999), Judgment::Miss);
}
