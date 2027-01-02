#pragma once

#include <cstdint>
#include <vector>

#include "velaire/workers.hpp"

namespace velaire {

// An onset is the moment a sound starts, like a drum hit.
//
// We look at the song in chunks of 2048 samples and move forward 10 ms at a time.
// Each move is one step, so step 0 is at 0 ms, step 1 at 10 ms and step 100 at 1 s.
constexpr int kChunkSize = 2048;
constexpr int kStepsPerSecond = 100;

// Adds up how much louder each pitch got between two chunks. Pitches that got quieter
// count as 0. Both lists have the same size.
float total_rise(const std::vector<float>& before, const std::vector<float>& now);

// One number for each step of the song: how strongly new sound came in there.
// `samples` is one channel, so mix left and right together first. Pitches above
// `highest_hz` are left out. Use kBassHz to hear only the kick drum and the bass.
constexpr float kAllHz = 1e9f;
constexpr float kBassHz = 250.0f;
std::vector<float> onset_strength(const std::vector<float>& samples, int sample_rate,
                                  float highest_hz = kAllHz);

// The same for several limits at once, which costs hardly more than one. The answer has
// one list for each limit, in the same order. The workers split the song between them, and
// the answer is the same with any number of them.
std::vector<std::vector<float>> onset_strengths(const std::vector<float>& samples, int sample_rate,
                                                const std::vector<float>& highest_hz,
                                                Workers& workers);

// The average of strengths[t] and its neighbors, up to 50 steps (half a second) each way.
float average_around(const std::vector<float>& strengths, int t);

// The steps where a sound starts, in order. Step t is an onset when both are true:
//   1. It is a peak: bigger than the 3 steps before it, and at least as big as the
//      3 steps after it. (Near the ends, only the steps that exist count.)
//   2. It stands out: bigger than `times` times average_around(strengths, t).
std::vector<int> pick_onsets(const std::vector<float>& strengths, float times = 1.5f);

}  // namespace velaire
