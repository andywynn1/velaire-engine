#include "velaire/tempo_map.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

#include "velaire/beat_detect.hpp"
#include "velaire/onset.hpp"

namespace velaire {
namespace {

// We picked these numbers by testing on osu! maps. Places and lengths are in steps of 10 ms.
constexpr int kWindow = 1'200;           // the stretch we listen to for a local speed
constexpr int kWindowHop = 300;          // how far apart those stretches start
constexpr int kBlock = kStepsPerSecond;  // the walk through the song goes second by second
constexpr double kChangeCost = 25.0;     // how many points a change of speed costs
constexpr double kJumpCost = 50.0;       // the same speed again, but moved
constexpr int kShortestPart = 6;         // in blocks. Shorter parts are fills and breaks
constexpr std::size_t kMostSpeeds = 16;
constexpr double kSameSpeed = 0.004;   // speeds closer than 0.4% are one speed
constexpr double kWholeNumber = 0.97;  // a whole BPM wins when it scores this much of the best

constexpr double kFarApart = 1.6;  // speeds further apart are half or double of each other
constexpr std::array kPatterns{1.0 / 3.0, 2.0 / 3.0, 3.0 / 4.0, 4.0 / 3.0, 3.0 / 2.0, 3.0};

double middle_value(std::vector<double> values) {
  const auto middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
  std::nth_element(values.begin(), middle, values.end());
  return *middle;
}

bool close(double bpm, double other, double share) { return std::abs(bpm / other - 1.0) < share; }

// `value` moved by whole beats until it is from 0 up to one beat.
double inside_beat(double value, double beat) {
  value = std::fmod(value, beat);
  return value < 0.0 ? value + beat : value;
}

// Divides every hit by the average hit within 5 seconds of it. A quiet verse then counts as
// much as a loud chorus.
std::vector<float> level_out(const std::vector<float>& hits) {
  const int size = static_cast<int>(hits.size());
  std::vector<double> sums(hits.size() + 1);  // sums[t] is everything before step t
  for (int t = 0; t < size; ++t) sums[t + 1] = sums[t] + hits[t];
  const double quiet = 0.05 * sums[size] / std::max(size, 1) + 1e-9;
  std::vector<float> level(hits.size());
  for (int t = 0; t < size; ++t) {
    const int first = std::max(t - 500, 0);
    const int last = std::min(t + 500, size - 1);
    const double average = (sums[last + 1] - sums[first]) / (last - first + 1);
    level[t] = static_cast<float>(hits[t] / (average + quiet));
  }
  return level;
}

// A stretch of the song from step `from` up to `to`, with a grid. The grid has a line on
// every beat and halfway between beats, because at first we can't tell those apart.
struct Stretch {
  int from = 0;
  int to = 0;
  double bpm = 0.0;
  double first = 0.0;  // the first line of the grid, at `from` or later
};

double line_gap(double bpm) { return steps_per_beat(bpm) / 2.0; }

// Finds the best speed within `range` BPM of the one in `stretch`, and the best first line.
Stretch fit(const std::vector<float>& level, Stretch stretch, double range, double step,
            Workers& workers) {
  struct Try {
    Stretch found;
    double score = -1.0;
  };
  const auto try_bpm = [&](double bpm) {
    Try result{.found = stretch};
    result.found.bpm = bpm;
    for (int half_steps = 0; half_steps / 2.0 < line_gap(bpm); ++half_steps) {
      const double first = stretch.from + half_steps / 2.0;
      const double score = grid_score(level, 2.0 * bpm, first, stretch.to);
      if (score > result.score) {
        result.score = score;
        result.found.first = first;
      }
    }
    return result;
  };
  const int reach = static_cast<int>(std::lround(range / step));
  std::vector<Try> tries(static_cast<std::size_t>(2 * reach + 1));
  workers.for_each(static_cast<int>(tries.size()), [&](int, int i) {
    tries[i] = try_bpm(stretch.bpm + (i - reach) * step);
  });
  // Compared in order, and only after all of them are done. So a tie always goes to the same
  // one, no matter which thread was faster.
  Try best{.found = stretch};
  for (const Try& one : tries) {
    if (one.score > best.score) best = one;
  }

  // Most music is made at a whole BPM, so that wins a close race.
  const double whole = std::round(best.found.bpm);
  if (std::abs(whole - stretch.bpm) <= range) {
    const Try one = try_bpm(whole);
    if (one.score > kWholeNumber * best.score) best = one;
  }
  return best.found;
}

// Every speed that fits some stretch of the song. The one that fits the whole song is first.
std::vector<double> collect_speeds(const std::vector<float>& level, double song_bpm,
                                   Workers& workers) {
  const int size = static_cast<int>(level.size());

  // How well every BPM fits each window.
  std::vector<std::vector<double>> window_scores;
  for (int from = 0; from < std::max(size - kWindow / 2, 1); from += kWindowHop) {
    if (std::min(from + kWindow, size) - from < 500) break;  // too short to hear 4 slow beats
    window_scores.emplace_back();
  }
  workers.for_each(static_cast<int>(window_scores.size()), [&](int, int w) {
    Workers alone(1);  // each window is one job already
    const int from = w * kWindowHop;
    const int to = std::min(from + kWindow, size);
    window_scores[w] = bpm_scores({level.begin() + from, level.begin() + to}, alone);
  });

  // Windows in a row with about the same speed become one run.
  struct Run {
    int from;
    int to;
    std::vector<double> bpms;
  };
  std::vector<Run> runs;
  for (std::size_t w = 0; w < window_scores.size(); ++w) {
    const std::vector<double>& scores = window_scores[w];
    const int from = static_cast<int>(w) * kWindowHop;
    const int to = std::min(from + kWindow, size);
    double best = 0.0;
    double best_score = 0.0;
    double usual = 0.0;  // the best one near the speed of the whole song
    double usual_score = 0.0;
    for (std::size_t i = 0; i < scores.size(); ++i) {
      const double bpm = static_cast<double>(600 + i) / 10.0;
      if (scores[i] > best_score) {
        best_score = scores[i];
        best = bpm;
      }
      if (close(bpm, song_bpm, 0.02) && scores[i] > usual_score) {
        usual_score = scores[i];
        usual = bpm;
      }
    }
    if (best_score <= 0.0) continue;  // silence
    if (usual_score > 0.9 * best_score) best = usual;
    const bool goes_on = !runs.empty() && runs.back().to >= from &&
                         close(best, middle_value(runs.back().bpms), 0.012);
    if (goes_on) {
      runs.back().to = to;
      runs.back().bpms.push_back(best);
    } else {
      runs.push_back({from, to, {best}});
    }
  }
  std::stable_sort(runs.begin(), runs.end(),
                   [](const Run& a, const Run& b) { return a.bpms.size() > b.bpms.size(); });

  std::vector<double> speeds{song_bpm};
  for (const Run& run : runs) {
    double bpm = middle_value(run.bpms);
    // 97 and 195 share a grid. Take the one closer to the usual speed, because a song rarely
    // goes from 160 to 97.
    if (bpm < song_bpm / kFarApart && 2.0 * bpm <= 240.0) bpm *= 2.0;
    if (bpm > song_bpm * kFarApart) bpm /= 2.0;
    if (close(bpm, song_bpm, 0.02) && run.bpms.size() < 2) continue;
    // Triplets and dotted notes make a second speed that is only a pattern on the first one.
    const bool is_pattern = std::any_of(kPatterns.begin(), kPatterns.end(), [&](double share) {
      return close(bpm, share * song_bpm, 0.003);
    });
    if (is_pattern) continue;
    const bool is_long = run.to - run.from > 3'000;
    bpm = fit(level, {run.from, run.to, bpm, 0.0}, 1.0, is_long ? 0.02 : 0.05, workers).bpm;
    const bool is_new = std::none_of(speeds.begin(), speeds.end(),
                                     [&](double other) { return close(bpm, other, kSameSpeed); });
    if (is_new) speeds.push_back(bpm);
    if (speeds.size() == kMostSpeeds) break;
  }
  return speeds;
}

// Walks through the song block by block and picks the best path through all grids.
std::vector<Stretch> follow_grids(const std::vector<float>& level,
                                  const std::vector<double>& speeds) {
  const int size = static_cast<int>(level.size());
  const int blocks = (size + kBlock - 1) / kBlock;

  // One grid is a speed and a first line. points[g][b] says how well grid g fits block b:
  // the average hit on its lines, times the seconds. No grid at all would get about 1.
  struct Grid {
    std::size_t speed;
    double first;
  };
  std::vector<Grid> grids;
  std::vector<std::vector<double>> points;
  for (std::size_t s = 0; s < speeds.size(); ++s) {
    const double gap = line_gap(speeds[s]);
    for (int first = 0; first < gap; ++first) {
      grids.push_back({s, static_cast<double>(first)});
      std::vector<double>& row = points.emplace_back(static_cast<std::size_t>(blocks), 0.0);
      for (int line = 0; first + line * gap < size; ++line) {
        const double place = first + line * gap;
        row[static_cast<std::size_t>(place) / kBlock] += hit_at(level, place) * gap / kBlock;
      }
    }
  }

  // totals[g] is the most points any path can have when it ends on grid g. came_from says
  // which grid that path was on one block earlier.
  const std::size_t count = grids.size();
  std::vector<double> totals(count, 0.0);
  std::vector<std::vector<std::size_t>> came_from(static_cast<std::size_t>(blocks));
  for (int b = 0; b < blocks; ++b) {
    // The best grid of every speed so far.
    std::vector<std::optional<std::size_t>> best(speeds.size());
    for (std::size_t g = 0; g < count; ++g) {
      std::optional<std::size_t>& leader = best[grids[g].speed];
      if (!leader || totals[g] > totals[*leader]) leader = g;
    }
    std::vector<double> next(count);
    came_from[b].resize(count);
    for (std::size_t g = 0; g < count; ++g) {
      double most = totals[g];  // stay on the same grid, for free
      std::size_t from = g;
      for (std::size_t s = 0; b > 0 && s < speeds.size(); ++s) {
        const double cost = s == grids[g].speed ? kJumpCost : kChangeCost;
        if (totals[*best[s]] - cost > most) {
          most = totals[*best[s]] - cost;
          from = *best[s];
        }
      }
      next[g] = most + points[g][b];
      came_from[b][g] = from;
    }
    totals = next;
  }

  // Go back from the best end to find the path.
  std::vector<std::size_t> path(static_cast<std::size_t>(blocks));
  std::size_t g =
      static_cast<std::size_t>(std::max_element(totals.begin(), totals.end()) - totals.begin());
  for (int b = blocks - 1; b >= 0; --b) {
    path[b] = g;
    g = came_from[b][g];
  }

  struct Piece {
    int from;
    int to;
    std::size_t grid;
  };
  std::vector<Piece> pieces;
  const auto add = [&pieces](const Piece& piece) {
    if (!pieces.empty() && pieces.back().grid == piece.grid) {
      pieces.back().to = piece.to;
    } else {
      pieces.push_back(piece);
    }
  };
  for (int b = 0; b < blocks; ++b) add({b, b + 1, path[b]});

  // Give the blocks of a very short piece to the pieces next to it.
  while (pieces.size() > 1) {
    const auto shortest = std::min_element(
        pieces.begin(), pieces.end(),
        [](const Piece& a, const Piece& b) { return a.to - a.from < b.to - b.from; });
    if (shortest->to - shortest->from >= kShortestPart) break;
    if (shortest == pieces.begin()) {
      std::next(shortest)->from = shortest->from;
    } else if (std::next(shortest) == pieces.end()) {
      std::prev(shortest)->to = shortest->to;
    } else {
      // Try every place to cut between the left and the right one.
      const std::vector<double>& left = points[std::prev(shortest)->grid];
      const std::vector<double>& right = points[std::next(shortest)->grid];
      double sum = 0.0;
      double best_sum = 0.0;
      int cut = shortest->from;
      for (int b = shortest->from; b < shortest->to; ++b) {
        sum += left[b] - right[b];
        if (sum > best_sum) {
          best_sum = sum;
          cut = b + 1;
        }
      }
      std::prev(shortest)->to = cut;
      std::next(shortest)->from = cut;
    }
    pieces.erase(shortest);
    const std::vector<Piece> rest = std::move(pieces);
    pieces.clear();
    for (const Piece& piece : rest) add(piece);
  }

  std::vector<Stretch> parts;
  for (const Piece& piece : pieces) {
    const Grid& grid = grids[piece.grid];
    const double bpm = speeds[grid.speed];
    const int from = piece.from * kBlock;
    parts.push_back({from, std::min(piece.to * kBlock, size), bpm,
                     from + inside_beat(grid.first - from, line_gap(bpm))});
  }
  return parts;
}

// Joins neighbors with the same speed whose lines fall in the same places.
std::vector<Stretch> join_same(const std::vector<Stretch>& parts) {
  std::vector<Stretch> joined;
  for (const Stretch& part : parts) {
    if (!joined.empty() && close(part.bpm, joined.back().bpm, kSameSpeed)) {
      Stretch& last = joined.back();
      const double gap = line_gap(last.bpm);
      const double apart = inside_beat(part.first - last.first + gap / 2.0, gap) - gap / 2.0;
      if (std::abs(apart) < 2.5) {
        if (part.to - part.from > last.to - last.from) {  // the longer one knows the grid better
          last.bpm = part.bpm;
          last.first = last.from + inside_beat(part.first - last.from, line_gap(part.bpm));
        }
        last.to = part.to;
        continue;
      }
    }
    joined.push_back(part);
  }
  return joined;
}

// How much stronger the hits are at `first`, and every `gap` after it, than halfway in
// between. Above 0 means stronger, below 0 means weaker.
double stands_out(const std::vector<float>& hits, const Stretch& part, double gap, double first) {
  const int size = static_cast<int>(hits.size());
  const auto average_at = [&](double start) {
    double sum = 0.0;
    int count = 0;
    for (double place = start; place < part.to; place += gap, ++count) {
      // The kick and the voice are rarely in the same step, so take the best one around.
      const int t = static_cast<int>(std::lround(place));
      float most = 0.0f;
      for (int i = std::max(t - 1, 0); i <= std::min(t + 1, size - 1); ++i) {
        most = std::max(most, hits[i]);
      }
      sum += most;
    }
    return sum / std::max(count, 1);
  };
  double small = 1e-9;  // so silence doesn't look like an endless difference
  for (int t = part.from; t < part.to; ++t) small += 0.1 * hits[t] / (part.to - part.from);
  const double other = part.from + inside_beat(first + gap / 2.0 - part.from, gap);
  return std::log((average_at(first) + small) / (average_at(other) + small));
}

// Puts `first` on a beat instead of halfway between two. New chords and new words start on
// the beat more often than halfway, and so does the kick. The middle of the sound knows this
// best, so it counts more.
void move_to_beat(Stretch& part, const std::vector<float>& middle, const std::vector<float>& bass) {
  const double beat = steps_per_beat(part.bpm);
  const double on_the_beat = 5.0 * stands_out(middle, part, beat, part.first) +
                             2.0 * stands_out(bass, part, beat, part.first);
  if (on_the_beat < 0.0) {
    part.first = part.from + inside_beat(part.first + beat / 2.0 - part.from, beat);
  }
}

// Above 0 when people would count this part half as fast, because every other beat sounds
// very different. Fast parts need less proof, for the same reason as in preference().
double sounds_slower(const Stretch& part, const std::array<const std::vector<float>*, 3>& sounds) {
  double difference = 0.0;
  for (const std::vector<float>* hits : sounds) {
    // One kind of sound alone is not enough. A chord that comes once per bar would do it.
    const double one = stands_out(*hits, part, 2.0 * steps_per_beat(part.bpm), part.first);
    difference += std::min(std::abs(one), 1.0);
  }
  return difference - (1.0 + 3.0 * (0.5 - std::log2(part.bpm / 160.0)));
}

constexpr double kUsPerStep = 1'000'000.0 / kStepsPerSecond;

// Music changes speed on a beat that both speeds share. We only know the change to about a
// second, so look for that beat around it.
double meeting_beat(const TempoPart& before, const Stretch& part) {
  const double old_beat = steps_per_beat(before.bpm);
  const double new_beat = steps_per_beat(part.bpm);
  const double old_start = static_cast<double>(before.start_us) / kUsPerStep;
  double best = part.first;
  double best_distance = 1e9;
  const int reach = static_cast<int>(kBlock / new_beat) + 1;
  for (int i = -reach; i <= reach; ++i) {
    const double place = part.first + i * new_beat;
    if (place <= old_start) continue;
    const double off = inside_beat(place - old_start, old_beat);
    // How far it is from an old beat, and a little for how far it is from the change.
    const double distance = std::min(off, old_beat - off) + 0.02 * std::abs(place - part.from);
    if (distance < best_distance) {
      best_distance = distance;
      best = place;
    }
  }
  return best;
}

// How well the best grid of this speed fits the whole song.
Stretch fit_song(const std::vector<float>& level, double bpm, double range, Workers& workers) {
  return fit(level, {0, static_cast<int>(level.size()), bpm, 0.0}, range, 0.01, workers);
}

double score(const std::vector<float>& level, const Stretch& part) {
  return grid_score(level, 2.0 * part.bpm, part.first, part.to);
}

// Songs with triplets also line up with themselves at 4/3 or 2/3 of their speed. Then the
// lines miss many hits, so another speed fits far better.
double without_triplets(const std::vector<float>& level, double bpm, Workers& workers) {
  const double now = score(level, fit_song(level, bpm, 0.05, workers));
  double best = bpm;
  double most = 0.0;
  for (const double share : {3.0 / 4.0, 3.0 / 2.0}) {
    const double other = bpm * share;
    if (other < 60.0 || other > 240.0) continue;
    const double better =
        score(level, fit_song(level, other, 0.05, workers)) / std::max(now, 1e-9);
    // In the songs where the speed was right, this stayed under 1.35.
    if (better > 1.6 && better > most) {
      most = better;
      best = other;
    }
  }
  return best;
}

// How sure we are of the grid around each moment, one number every 4 seconds.
constexpr int kSureWindow = 800;
constexpr int kSureHop = 400;
std::vector<double> how_sure(const std::vector<float>& level, const std::vector<TempoPart>& tempo,
                             Workers& workers) {
  const int size = static_cast<int>(level.size());
  // One window every kSureHop steps, as long as it starts before this.
  const int last_start = std::max(size - kSureWindow / 2, 1);
  std::vector<double> doubts(static_cast<std::size_t>((last_start + kSureHop - 1) / kSureHop));
  workers.for_each(static_cast<int>(doubts.size()), [&](int, int w) {
    const int from = w * kSureHop;
    const int to = std::min(from + kSureWindow, size);
    const double middle = (from + to) / 2.0;
    std::size_t p = 0;
    while (p + 1 < tempo.size() &&
           static_cast<double>(tempo[p + 1].start_us) / kUsPerStep <= middle) {
      ++p;
    }
    const double bpm = tempo[p].bpm;
    const double start = static_cast<double>(tempo[p].start_us) / kUsPerStep;
    const double ours =
        grid_score(level, 2.0 * bpm, from + inside_beat(start - from, line_gap(bpm)), to);
    // The best that a wrong speed can do here. In clear music it is far behind.
    double wrong = 0.0;
    for (const double share : {0.94, 0.96, 0.975, 1.025, 1.04, 1.06}) {
      for (double first = 0.0; first < line_gap(bpm * share); ++first) {
        wrong = std::max(wrong, grid_score(level, 2.0 * bpm * share, from + first, to));
      }
    }
    // No hits at all says nothing, so that counts as an even fight.
    doubts[w] = wrong > 0.0 ? std::log(wrong / std::max(ours, 0.05) + 0.02) : 0.0;
  });
  std::vector<double> sure;
  for (int i = 0; i < static_cast<int>(doubts.size()); ++i) {
    const int first = std::max(i - 1, 0);
    const int last = std::min(i + 1, static_cast<int>(doubts.size()) - 1);
    double doubt = 0.0;
    for (int k = first; k <= last; ++k) doubt += doubts[k] / (last - first + 1);
    // Fitted on 69 osu! maps, so that 0.7 is right about 70% of the time.
    sure.push_back(1.0 / (1.0 + std::exp(2.66 * doubt - 1.85)));
  }
  return sure;
}

// Fills in `sure`, and gives a stretch we are less sure of its own part.
std::vector<TempoPart> split_by_sure(const std::vector<float>& level,
                                     const std::vector<TempoPart>& tempo, Workers& workers) {
  constexpr double kDoubtful = 0.7;
  const std::vector<double> sure = how_sure(level, tempo, workers);
  const int count = static_cast<int>(sure.size());

  // One doubtful moment alone can be a break in the drums, so it takes two in a row.
  std::vector<bool> doubtful(sure.size());
  for (int i = 0; i < count; ++i) {
    const bool before = i > 0 && sure[i - 1] < kDoubtful;
    const bool after = i + 1 < count && sure[i + 1] < kDoubtful;
    doubtful[i] = sure[i] < kDoubtful && (before || after);
  }

  std::vector<TempoPart> parts;
  for (std::size_t p = 0; p < tempo.size(); ++p) {
    const double beat_us = 60'000'000.0 / tempo[p].bpm;
    const double start = static_cast<double>(tempo[p].start_us);
    const double end = p + 1 < tempo.size() ? static_cast<double>(tempo[p + 1].start_us) : 1e18;
    parts.push_back(tempo[p]);
    double sum = 0.0;
    int added = 0;
    int last = -1;
    for (int i = 0; i < count; ++i) {
      // Moment i speaks for the 4 seconds in the middle of its window. The first and the
      // last one also speak for the ends of the song.
      const double from = i == 0 ? 0.0 : (i * kSureHop + kSureHop / 2) * kUsPerStep;
      const double to = i + 1 == count ? 1e18 : ((i + 1) * kSureHop + kSureHop / 2) * kUsPerStep;
      if (to <= start || from >= end) continue;
      if (last >= 0 && doubtful[i] != doubtful[last]) {
        // Start the new part on the next beat, and count beats from the start of the old one
        // so that rounding never adds up.
        const double place = start + std::ceil((from - start) / beat_us) * beat_us;
        if (place < end - beat_us) {
          // A tiny piece at the start joins what comes after it.
          if (place - static_cast<double>(parts.back().start_us) > 2e6) {
            parts.back().sure = sum / added;
            parts.push_back({.start_us = std::llround(place), .bpm = tempo[p].bpm});
          }
          sum = 0.0;
          added = 0;
        }
      }
      sum += sure[i];
      ++added;
      last = i;
    }
    parts.back().sure = added > 0 ? sum / added : 0.0;
  }
  return parts;
}

}  // namespace

std::vector<TempoPart> find_tempo_map(const SongRises& rises, Workers& workers) {
  const std::vector<float> all = keep_hits(rises.all);
  const std::vector<float> bass = keep_hits(rises.bass);
  const std::vector<float> middle = keep_hits(rises.middle);
  const double rough_bpm = find_bpm(rises.all, workers);
  if (rough_bpm == 0.0) return {};

  const std::vector<float> level = level_out(all);
  const double song_bpm = without_triplets(level, fit_song(level, rough_bpm, 0.5, workers).bpm,
                                            workers);
  std::vector<double> speeds = collect_speeds(level, song_bpm, workers);
  std::vector<Stretch> parts = follow_grids(level, speeds);
  for (Stretch& part : parts) part = fit(level, part, 1.0, 0.01, workers);
  if (parts.size() > 1) {
    // Now every speed is exact, so a second walk finds the place of each change better.
    speeds.clear();
    for (const Stretch& part : parts) {
      const bool is_new = std::none_of(speeds.begin(), speeds.end(),
                                       [&](double bpm) { return close(part.bpm, bpm, 0.0002); });
      if (is_new) speeds.push_back(part.bpm);
    }
    parts = follow_grids(level, speeds);
    for (Stretch& part : parts) part = fit(level, part, 0.2, 0.01, workers);
  }
  parts = join_same(parts);

  // Decide this for the whole song at once, so it can't go from 160 to 97 when the drums
  // only got calmer.
  double votes = 0.0;
  for (Stretch& part : parts) {
    move_to_beat(part, middle, bass);
    votes += (part.to - part.from) * sounds_slower(part, {&all, &bass, &middle});
  }
  if (votes > 0.0) {
    for (Stretch& part : parts) {
      part.bpm /= 2.0;
      move_to_beat(part, middle, bass);
    }
  }

  std::vector<TempoPart> tempo;
  for (const Stretch& part : parts) {
    const double start = tempo.empty() ? part.first : meeting_beat(tempo.back(), part);
    tempo.push_back({.start_us = std::llround(start * kUsPerStep), .bpm = part.bpm});
  }
  return split_by_sure(level, tempo, workers);
}

double main_bpm(const std::vector<TempoPart>& tempo, std::int64_t length_us) {
  double best_bpm = 0.0;
  std::int64_t longest = 0;
  for (const TempoPart& part : tempo) {
    // Parts with the same speed count together, also when others are in between.
    std::int64_t time = 0;
    for (std::size_t i = 0; i < tempo.size(); ++i) {
      const std::int64_t end = i + 1 < tempo.size() ? tempo[i + 1].start_us : length_us;
      if (close(tempo[i].bpm, part.bpm, kSameSpeed)) time += end - tempo[i].start_us;
    }
    if (time > longest) {
      longest = time;
      best_bpm = part.bpm;
    }
  }
  return best_bpm;
}

}  // namespace velaire
