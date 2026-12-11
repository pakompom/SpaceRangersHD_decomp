#include "srhd/game/arcade/gai_anim.hpp"

namespace srhd::game::arcade {

namespace {
int ticks_for(int delay_ms, int tick_ms) {
  if (tick_ms <= 0) {
    return 1;
  }
  const int ticks = (delay_ms + tick_ms - 1) / tick_ms;
  return ticks < 1 ? 1 : ticks;
}
} // namespace

GaiAnimClip make_gai_anim_clip(const GaiSequence& sequence, int tick_ms) {
  GaiAnimClip clip;
  if (sequence.frames.empty()) {
    clip.source_frames.push_back(-1);
    clip.delay_ticks.push_back(ticks_for(50, tick_ms));
    clip.total_ticks = clip.delay_ticks.front();
    return clip;
  }
  for (const GaiSequenceFrame& frame : sequence.frames) {
    clip.source_frames.push_back(frame.source_frame);
    const int ticks = ticks_for(frame.delay_ms, tick_ms);
    clip.delay_ticks.push_back(ticks);
    clip.total_ticks += ticks;
  }
  return clip;
}

int gai_anim_source_frame(const GaiAnimClip& clip, GaiAnimMode mode, int tick,
                          int start_tick) {
  if (clip.source_frames.empty() || clip.total_ticks <= 0) {
    return -1;
  }
  int elapsed = tick - start_tick;
  if (elapsed < 0) {
    elapsed = 0;
  }
  if (elapsed >= clip.total_ticks) {
    if (mode == GaiAnimMode::kOnce) {
      return -1;
    }
    elapsed %= clip.total_ticks;
  }
  int acc = 0;
  for (std::size_t i = 0; i < clip.source_frames.size(); ++i) {
    acc += clip.delay_ticks[i];
    if (elapsed < acc) {
      return clip.source_frames[i];
    }
  }
  return clip.source_frames.back();
}

bool gai_anim_finished(const GaiAnimClip& clip, GaiAnimMode mode, int tick,
                       int start_tick) {
  return mode == GaiAnimMode::kOnce && tick - start_tick >= clip.total_ticks;
}

int ship_anim_frame(const ShipAnimState& state, const GaiAnimClip& clip,
                    int world_tick) {
  return gai_anim_source_frame(clip, state.mode, world_tick, state.start_tick);
}

} // namespace srhd::game::arcade
