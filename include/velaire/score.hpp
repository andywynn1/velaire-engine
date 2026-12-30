#pragma once

#include <array>
#include <cstdint>

#include "velaire/judge.hpp"

namespace velaire {

// What one judgment is worth, out of 100:
// Perfect 100, Great 80, Good 40, Ok 20, Miss 0.
int points_for(Judgment judgment);

// The average judgment, from 0 to 1,000,000. All Perfects is 1,000,000. The combo
// doesn't matter here. Before the first judgment it is 0.
// The counts are in the order of enum class Judgment.
std::int64_t accuracy_of(const std::array<int, 5>& counts);

// The streak bonus of a hit grows with the combo, up to this many hits in a row.
inline constexpr int kFullStreak = 100;

// The score, from 0 to 1,000,000: 80% accuracy and 20% streak bonus.
//   points: the sum of points_for every judgment.
//   streak_points: the same sum, but each one times the combo after it, at most kFullStreak.
//   judged: how many judgments the whole game has.
// Both parts are a share of what all Perfects would get, so only that gives 1,000,000.
std::int64_t score_of(std::int64_t points, std::int64_t streak_points, std::int64_t judged);

// How a game ended.
struct GameResult {
  std::int64_t score = 0;
  int max_combo = 0;
  // One count per judgment, in the order of enum class Judgment.
  // Missed notes and empty presses are in the last one, Miss.
  std::array<int, 5> counts{};

  bool operator==(const GameResult&) const = default;
};

// Adds up the judgments of one game.
class ScoreKeeper {
 public:
  // Records one judgment. Anything except a Miss adds 1 to the combo.
  // A Miss sets the combo back to 0.
  void add(Judgment judgment);

  // Both are for the judgments so far. See accuracy_of and score_of.
  std::int64_t accuracy() const { return accuracy_of(counts_); }
  std::int64_t score() const { return score_out_of(judged_count_); }

  // The part of the final score that is already earned, in a game that will have
  // judged_at_end judgments. It starts at 0, never goes down while judged_at_end stays
  // the same, and is score() once everything is judged.
  std::int64_t score_out_of(int judged_at_end) const {
    return score_of(points_, streak_points_, judged_at_end);
  }

  int judged_count() const { return judged_count_; }
  int combo() const { return combo_; }
  int max_combo() const { return max_combo_; }

  // The final numbers, to save in a replay or compare with one.
  GameResult result() const { return {score(), max_combo_, counts_}; }

 private:
  int judged_count_ = 0;
  std::int64_t points_ = 0;
  std::int64_t streak_points_ = 0;
  int combo_ = 0;      // hits in a row right now
  int max_combo_ = 0;  // the longest run so far
  std::array<int, 5> counts_{};  // how many of each judgment
};

}  // namespace velaire
