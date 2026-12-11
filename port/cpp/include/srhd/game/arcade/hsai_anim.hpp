#pragma once

#include "srhd/game/arcade/hsai.hpp"

namespace srhd::game::arcade {

enum class HsaiAnimMode { kLoop, kOnce };

struct HsaiAnimClip {
  int frame_count = 0;
  int ticks_per_frame = 1;  // >= 1
  int total_ticks = 0;
};

// Builds a clip over a contiguous frame range of the file.  `first_frame` is
// clamped into the file and `frame_count` is clamped to the remaining frames.
HsaiAnimClip make_hsai_range_clip(const HsaiFile& file, int first_frame,
                                  int frame_count, int frame_ms = 40,
                                  int tick_ms = 16);

// Builds a uniform playback clip; each frame lasts at least one tick.
HsaiAnimClip make_hsai_anim_clip(const HsaiFile& file, int frame_ms = 40,
                                 int tick_ms = 16);

// The frame shown at `tick`; -1 when a kOnce clip has finished.
int hsai_anim_source_frame(const HsaiAnimClip& clip, HsaiAnimMode mode,
                           int tick, int start_tick = 0);

bool hsai_anim_finished(const HsaiAnimClip& clip, HsaiAnimMode mode, int tick,
                        int start_tick = 0);

} // namespace srhd::game::arcade
