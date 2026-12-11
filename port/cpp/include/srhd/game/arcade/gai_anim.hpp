#pragma once

#include "srhd/game/arcade/gai.hpp"

#include <vector>

namespace srhd::game::arcade {

enum class GaiAnimMode { kLoop, kOnce };

struct GaiAnimClip {
  std::vector<int> source_frames;
  std::vector<int> delay_ticks;  // one per entry, >= 1
  int total_ticks = 0;
};

// Converts a GAI sequence to tick durations; an empty sequence holds one 50 ms
// frame.
GaiAnimClip make_gai_anim_clip(const GaiSequence& sequence, int tick_ms = 16);

// The source frame shown at `tick`; -1 when a kOnce clip has finished.
int gai_anim_source_frame(const GaiAnimClip& clip, GaiAnimMode mode, int tick,
                          int start_tick = 0);

bool gai_anim_finished(const GaiAnimClip& clip, GaiAnimMode mode, int tick,
                       int start_tick = 0);

} // namespace srhd::game::arcade
