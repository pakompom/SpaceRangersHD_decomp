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

// Per-ship animation binding: which asset and when its clip started.
struct ShipAnimState {
  int asset = 0;        // caller-defined asset identifier
  int start_tick = 0;   // world tick the clip started on
  GaiAnimMode mode = GaiAnimMode::kLoop;
};

int ship_anim_frame(const ShipAnimState& state, const GaiAnimClip& clip,
                    int world_tick);

} // namespace srhd::game::arcade
