#pragma once

#include <vector>

#include "velaire/workers.hpp"

namespace velaire {

// BPM is beats per minute. We only look for songs from 60 to 240 BPM.
// One step is 10 ms, the same steps as in onset.hpp.

// How far apart two beats are, in steps. 120 BPM is 50 steps, which is half a second.
double steps_per_beat(double bpm);

// Strengths with the local average taken away, so only the hits are left.
// Anything below the average becomes 0.
std::vector<float> keep_hits(const std::vector<float>& strengths);

// Slides a copy of the song `shift` steps later and says how well the hits line up:
// the average of hits[t] * hits[t + shift] over every t where both exist.
// Returns 0 when the shift is as long as the song or longer.
float match_at(const std::vector<float>& hits, int shift);

// How likely people are to call this the BPM of a song, from 0 to 1. It is 1 at 160
// and falls off slowly on both sides. It settles ties such as 80 or 160. We picked 160
// by testing on osu! maps, where people usually write the faster one.
double preference(double bpm);

// How well every BPM fits, from 60.0 to 240.0 in steps of 0.1, so scores[i] belongs to
// 60 + i / 10. Takes the output of keep_hits.
std::vector<double> bpm_scores(const std::vector<float>& hits, Workers& workers);

// The BPM whose beats line up best, to about 0.5. Takes the output of onset_strength.
// Returns 0 when the song has no hits at all.
double find_bpm(const std::vector<float>& strengths);
double find_bpm(const std::vector<float>& strengths, Workers& workers);  // the same, shared out

// The hit at a place between two steps, blended from the step before and after it.
double hit_at(const std::vector<float>& hits, double place);

// How well the hits line up with a grid: the average of hit_at on every beat, starting at
// `first_beat`, until `end` or the end of the song. Places are in steps. 0 for no beats.
double grid_score(const std::vector<float>& hits, double bpm, double first_beat, double end = 1e9);

}  // namespace velaire
