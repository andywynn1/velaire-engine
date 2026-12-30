#pragma once

#include <cstdint>

namespace velaire {

enum class Judgment { Perfect, Great, Good, Ok, Miss };

// Largest allowed error, early or late, in microseconds (1 ms = 1000 us).
inline constexpr std::int64_t kPerfectWindowUs = 20'000;
inline constexpr std::int64_t kGreatWindowUs = 45'000;
inline constexpr std::int64_t kGoodWindowUs = 90'000;
inline constexpr std::int64_t kOkWindowUs = 135'000;

// Compares when the note was due with when the key was pressed.
// Both times must come from the same clock. Window edges are inclusive.
Judgment judge_press(std::int64_t note_time_us, std::int64_t press_time_us);

// Letting go of a hold on time is harder than pressing, so each window is
// 1.5 times wider: 30, 67.5, 135 and 202.5 ms. "* 3 / 2" keeps whole numbers.
inline constexpr std::int64_t kReleasePerfectWindowUs = kPerfectWindowUs * 3 / 2;
inline constexpr std::int64_t kReleaseGreatWindowUs = kGreatWindowUs * 3 / 2;
inline constexpr std::int64_t kReleaseGoodWindowUs = kGoodWindowUs * 3 / 2;
inline constexpr std::int64_t kReleaseOkWindowUs = kOkWindowUs * 3 / 2;

// Compares when a hold should end with when the key was let go.
// Works like judge_press, but with the release windows.
Judgment judge_release(std::int64_t end_time_us, std::int64_t release_time_us);

}  // namespace velaire
