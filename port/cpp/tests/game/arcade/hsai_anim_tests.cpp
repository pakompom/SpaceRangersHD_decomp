#include "srhd/game/arcade/hsai_anim.hpp"

#include <cstdio>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}
using namespace srhd::game::arcade;

HsaiFile make_file() {
  HsaiFile file;
  file.width = 2;
  file.height = 2;
  file.frame_count = 4;
  file.frame_size = 1024 + 4;
  return file;
}

void plays_clips() {
  const HsaiFile file = make_file();
  const HsaiAnimClip clip = make_hsai_anim_clip(file, 40, 16);
  check(clip.frame_count == 4, "the frame count is copied");
  check(clip.ticks_per_frame == 3, "40 ms rounds up to three 16 ms ticks");
  check(clip.total_ticks == 12, "the total duration is frame count times ticks");
  check(hsai_anim_source_frame(clip, HsaiAnimMode::kLoop, 0) == 0,
        "tick zero shows frame zero");
  check(hsai_anim_source_frame(clip, HsaiAnimMode::kLoop, 4) == 1,
        "the second frame starts after three ticks");
  check(hsai_anim_source_frame(clip, HsaiAnimMode::kLoop, 12) == 0,
        "the loop wraps");
  check(hsai_anim_source_frame(clip, HsaiAnimMode::kOnce, 12) == -1,
        "once playback stops at the end");
  check(hsai_anim_finished(clip, HsaiAnimMode::kOnce, 12),
        "finished reports the end");
  check(!hsai_anim_finished(clip, HsaiAnimMode::kLoop, 12),
        "looping never finishes");
}

void guards_empty_and_start_tick() {
  HsaiFile file;
  const HsaiAnimClip empty = make_hsai_anim_clip(file);
  check(hsai_anim_source_frame(empty, HsaiAnimMode::kLoop, 0) == -1,
        "an empty clip yields no frame");
  const HsaiAnimClip clip = make_hsai_anim_clip(make_file(), 100, 10);
  check(clip.ticks_per_frame == 10, "100 ms is ten ticks");
  check(hsai_anim_source_frame(clip, HsaiAnimMode::kLoop, 0, 5) == 0,
        "before the start tick the first frame is held");
  check(hsai_anim_source_frame(clip, HsaiAnimMode::kLoop, 15, 5) == 1,
        "the start tick offsets playback");
}
} // namespace

int main() {
  plays_clips();
  guards_empty_and_start_tick();
  if (failures == 0) {
    std::puts("hsai_anim_tests: all checks passed");
    return 0;
  }
  return 1;
}
