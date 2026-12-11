#include "srhd/game/arcade/hsai_anim.hpp"

namespace srhd::game::arcade {

HsaiAnimClip make_hsai_range_clip(const HsaiFile& file, int first_frame,
                                  int frame_count, int frame_ms,
                                  int tick_ms) {
  const int total = static_cast<int>(file.frame_count);
  HsaiAnimClip clip;
  if (total <= 0 || frame_count <= 0) {
    return clip;
  }
  if (first_frame < 0) {
    first_frame = 0;
  }
  if (first_frame >= total) {
    return clip;
  }
  const int remaining = total - first_frame;
  clip.frame_count = frame_count < remaining ? frame_count : remaining;
  if (tick_ms <= 0) {
    clip.ticks_per_frame = 1;
  } else {
    clip.ticks_per_frame = (frame_ms + tick_ms - 1) / tick_ms;
    if (clip.ticks_per_frame < 1) {
      clip.ticks_per_frame = 1;
    }
  }
  clip.total_ticks = clip.frame_count * clip.ticks_per_frame;
  return clip;
}

HsaiAnimClip make_hsai_anim_clip(const HsaiFile& file, int frame_ms,
                                 int tick_ms) {
  HsaiAnimClip clip;
  clip.frame_count = static_cast<int>(file.frame_count);
  if (clip.frame_count <= 0) {
    return clip;
  }
  if (tick_ms <= 0) {
    clip.ticks_per_frame = 1;
  } else {
    clip.ticks_per_frame = (frame_ms + tick_ms - 1) / tick_ms;
    if (clip.ticks_per_frame < 1) {
      clip.ticks_per_frame = 1;
    }
  }
  clip.total_ticks = clip.frame_count * clip.ticks_per_frame;
  return clip;
}

int hsai_anim_source_frame(const HsaiAnimClip& clip, HsaiAnimMode mode,
                           int tick, int start_tick) {
  if (clip.frame_count <= 0 || clip.total_ticks <= 0) {
    return -1;
  }
  int elapsed = tick - start_tick;
  if (elapsed < 0) {
    elapsed = 0;
  }
  if (elapsed >= clip.total_ticks) {
    if (mode == HsaiAnimMode::kOnce) {
      return -1;
    }
    elapsed %= clip.total_ticks;
  }
  return elapsed / clip.ticks_per_frame;
}

bool hsai_anim_finished(const HsaiAnimClip& clip, HsaiAnimMode mode, int tick,
                        int start_tick) {
  return mode == HsaiAnimMode::kOnce && tick - start_tick >= clip.total_ticks;
}

} // namespace srhd::game::arcade
