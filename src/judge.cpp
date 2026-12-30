#include "velaire/judge.hpp"

namespace velaire {

Judgment judge_press(std::int64_t note_time_us, std::int64_t press_time_us) {
  const std::int64_t offset_us = press_time_us - note_time_us;
  const std::int64_t error_us = offset_us < 0 ? -offset_us : offset_us;

  if (error_us <= kPerfectWindowUs) return Judgment::Perfect;
  if (error_us <= kGreatWindowUs) return Judgment::Great;
  if (error_us <= kGoodWindowUs) return Judgment::Good;
  if (error_us <= kOkWindowUs) return Judgment::Ok;
  return Judgment::Miss;
}

Judgment judge_release(std::int64_t end_time_us, std::int64_t release_time_us) {
  const std::int64_t offset_us = release_time_us - end_time_us;
  const std::int64_t error_us = offset_us < 0 ? -offset_us : offset_us;

  if (error_us <= kReleasePerfectWindowUs) return Judgment::Perfect;
  if (error_us <= kReleaseGreatWindowUs) return Judgment::Great;
  if (error_us <= kReleaseGoodWindowUs) return Judgment::Good;
  if (error_us <= kReleaseOkWindowUs) return Judgment::Ok;
  return Judgment::Miss;
}

}  // namespace velaire
