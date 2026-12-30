#include "velaire/score.hpp"

#include <algorithm>
#include <cstddef>

namespace velaire {

int points_for(Judgment judgment) {
  switch (judgment) {
    case Judgment::Perfect: return 100;
    case Judgment::Great:   return 80;
    case Judgment::Good:    return 40;
    case Judgment::Ok:      return 20;
    case Judgment::Miss:    return 0;
  }
  return 0;
}

std::int64_t accuracy_of(const std::array<int, 5>& counts) {
  std::int64_t points = 0;
  std::int64_t judged = 0;
  for (std::size_t i = 0; i < counts.size(); ++i) {
    points += std::int64_t{counts[i]} * points_for(static_cast<Judgment>(i));
    judged += counts[i];
  }
  if (judged == 0) return 0;
  return points * 10'000 / judged;
}

std::int64_t score_of(std::int64_t points, std::int64_t streak_points, std::int64_t judged) {
  if (judged == 0) return 0;
  // The combos of a perfect game, 1 + 2 + ... and then kFullStreak for every hit after that.
  const std::int64_t growing = std::min<std::int64_t>(judged, kFullStreak);
  const std::int64_t perfect_combos = growing * (growing + 1) / 2 + (judged - growing) * kFullStreak;

  // 1,000,000 * (4 * accuracy + streak) / 5, where
  //   accuracy = points / (100 * judged)
  //   streak = streak_points / (100 * perfect_combos)
  // Put over one bottom number, so nothing is rounded twice.
  const std::int64_t top = 4 * points * perfect_combos + streak_points * judged;
  const std::int64_t bottom = judged * perfect_combos;
  // This is 2000 * top / bottom in two steps, because 2000 * top can get too big.
  return 2000 * (top / bottom) + 2000 * (top % bottom) / bottom;
}

void ScoreKeeper::add(Judgment judgment) {
  ++judged_count_;
  ++counts_[static_cast<std::size_t>(judgment)];
  if (judgment == Judgment::Miss) {
    combo_ = 0;
  } else {
    ++combo_;
    if (combo_ > max_combo_) {
      max_combo_ = combo_;
    }
  }
  const int points = points_for(judgment);
  points_ += points;
  streak_points_ += std::int64_t{points} * std::min(combo_, kFullStreak);
}

}  // namespace velaire
