#include "srhd/game/arcade/gai_anim.hpp"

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

GaiAnimClip make_clip() {
  GaiSequence sequence;
  sequence.frames.push_back(GaiSequenceFrame{4, 100});
  sequence.frames.push_back(GaiSequenceFrame{5, 50});
  sequence.frames.push_back(GaiSequenceFrame{6, 150});
  return make_gai_anim_clip(sequence, 16);
}

void conversion_and_ceil() {
  const GaiAnimClip clip = make_clip();
  check(clip.source_frames.size() == 3, "every sequence entry is kept");
  check(clip.delay_ticks[0] == 7 && clip.delay_ticks[1] == 4 &&
            clip.delay_ticks[2] == 10,
        "delays round up to ticks");
  check(clip.total_ticks == 21, "durations sum");
}

void loop_and_once() {
  const GaiAnimClip clip = make_clip();
  check(gai_anim_source_frame(clip, GaiAnimMode::kLoop, 0) == 4, "starts at a");
  check(gai_anim_source_frame(clip, GaiAnimMode::kLoop, 6) == 4, "a holds");
  check(gai_anim_source_frame(clip, GaiAnimMode::kLoop, 7) == 5, "b starts");
  check(gai_anim_source_frame(clip, GaiAnimMode::kLoop, 10) == 5, "b holds");
  check(gai_anim_source_frame(clip, GaiAnimMode::kLoop, 11) == 6, "c starts");
  check(gai_anim_source_frame(clip, GaiAnimMode::kLoop, 21) == 4, "loops to a");
  check(gai_anim_source_frame(clip, GaiAnimMode::kOnce, 21) == -1,
        "once finishes");
  check(gai_anim_finished(clip, GaiAnimMode::kOnce, 21), "finished at end");
  check(!gai_anim_finished(clip, GaiAnimMode::kLoop, 21), "loop never ends");
  check(gai_anim_source_frame(clip, GaiAnimMode::kLoop, 0, 100) == 4,
        "negative elapsed clamps to the first frame");
}

void ships_are_isolated() {
  const GaiAnimClip clip = make_clip();
  ShipAnimState first;
  first.asset = 10;
  first.start_tick = 0;
  ShipAnimState second;
  second.asset = 20;
  second.start_tick = 7;
  check(ship_anim_frame(first, clip, 7) == 5, "the first ship advances");
  check(ship_anim_frame(second, clip, 7) == 4,
        "the second ship is still at its first frame");
  check(first.asset == 10 && second.asset == 20, "assets are independent");
  second.mode = GaiAnimMode::kOnce;
  check(ship_anim_frame(second, clip, 7 + clip.total_ticks) == -1,
        "a once clip finishes per ship");
}

void empty_sequence_holds() {
  GaiSequence sequence;
  const GaiAnimClip clip = make_gai_anim_clip(sequence, 16);
  check(clip.total_ticks == 4, "an empty sequence lasts 50 ms");
  check(gai_anim_source_frame(clip, GaiAnimMode::kLoop, 3) == -1,
        "an empty sequence shows no frame");
}
} // namespace

int main() {
  conversion_and_ceil();
  loop_and_once();
  ships_are_isolated();
  empty_sequence_holds();
  if (failures == 0) {
    std::puts("gai_anim_tests: all checks passed");
    return 0;
  }
  return 1;
}
