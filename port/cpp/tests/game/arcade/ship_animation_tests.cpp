#include "srhd/game/arcade/ship_animation.hpp"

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

HsaiFile make_file(int frames) {
  HsaiFile file;
  file.width = 2;
  file.height = 2;
  file.frame_count = static_cast<std::uint32_t>(frames);
  file.frame_size = 1024 + 4;
  return file;
}

void lays_out_states() {
  const ShipAnimRange idle = ship_anim_range(ShipVisualState::kIdle);
  const ShipAnimRange thrust = ship_anim_range(ShipVisualState::kThrust);
  const ShipAnimRange attack = ship_anim_range(ShipVisualState::kAttack);
  const ShipAnimRange hit = ship_anim_range(ShipVisualState::kHit);
  check(idle.first_frame == 0 && idle.frame_count == 16 && idle.loop,
        "idle is the first looping block");
  check(thrust.first_frame == 16 && thrust.loop, "thrust is the second block");
  check(attack.first_frame == 32 && !attack.loop,
        "attack is a one-shot block");
  check(hit.first_frame == 48 && hit.frame_count == 16,
        "hit is the last block");
  check(thrust.first_frame == idle.first_frame + idle.frame_count,
        "the blocks are contiguous");
  check(hit.first_frame + hit.frame_count == 64, "the blocks cover 64 frames");
}

void derives_visual_state() {
  check(ship_visual_state(true, false, false, 0.0) == ShipVisualState::kIdle,
        "still ships are idle");
  check(ship_visual_state(true, false, false, 1.0) ==
            ShipVisualState::kThrust,
        "moving ships thrust");
  check(ship_visual_state(true, true, false, 5.0) ==
            ShipVisualState::kAttack,
        "attacking overrides thrust");
  check(ship_visual_state(true, true, true, 5.0) == ShipVisualState::kHit,
        "disruption overrides attack");
  check(ship_visual_state(false, false, false, 0.0) == ShipVisualState::kHit,
        "dead ships use the hit block");
  check(ship_visual_state(true, false, false, 0.4, 0.5) ==
            ShipVisualState::kIdle,
        "the threshold is exclusive");
}

void builds_state_clips() {
  const HsaiFile file = make_file(64);
  const HsaiAnimClip idle =
      make_ship_hsai_clip(file, ShipVisualState::kIdle, 40, 16);
  check(idle.frame_count == 16 && idle.ticks_per_frame == 3,
        "idle spans sixteen frames of three ticks");
  check(hsai_anim_source_frame(idle, HsaiAnimMode::kLoop, 0) == 0,
        "idle starts at frame zero");
  const HsaiAnimClip attack =
      make_ship_hsai_clip(file, ShipVisualState::kAttack, 40, 16);
  check(attack.frame_count == 16 && attack.total_ticks == 48,
        "attack is a one-shot block");
  check(hsai_anim_source_frame(attack, HsaiAnimMode::kOnce, 48) == -1,
        "attack stops at the block end");
}

void faces_velocity() {
  check(ship_sprite_angle(45.0, 0.0, 0.0) == 45.0,
        "a still ship keeps its bearing");
  check(ship_sprite_angle(45.0, 1.0, 0.0) == 90.0,
        "moving along +x faces ninety degrees");
  check(ship_sprite_angle(45.0, 0.0, -1.0) == 0.0,
        "moving along -y faces zero");
  check(ship_sprite_angle(45.0, 0.0, 1.0) == 180.0,
        "moving along +y faces one hundred eighty");
  check(ship_sprite_angle(45.0, 1.0, -1.0) == 45.0,
        "diagonal travel is forty five degrees");
  check(ship_sprite_angle(-90.0, 0.0, 0.0) == 270.0,
        "the bearing is wrapped");
  check(ship_sprite_angle(10.0, 0.01, 0.0) == 10.0,
        "speeds below the threshold keep the bearing");
}

void sizes_hull_bars() {
  check(health_bar_width(100.0, 100.0, 40) == 40, "full health fills the bar");
  check(health_bar_width(50.0, 100.0, 40) == 20, "half health halves it");
  check(health_bar_width(0.0, 100.0, 40) == 0, "zero health is empty");
  check(health_bar_width(-5.0, 100.0, 40) == 0, "negative health is empty");
  check(health_bar_width(150.0, 100.0, 40) == 40, "overheal is clamped");
  check(health_bar_width(50.0, 0.0, 40) == 0, "a zero maximum is empty");
  check(health_bar_width(50.0, 100.0, 0) == 0, "a zero width is empty");
  check(health_bar_width(1.0, 3.0, 10) == 3, "fractions round to nearest");
}

void orders_sprites_by_depth() {
  const std::vector<int> order = sprite_draw_order({1.0, 3.0, 2.0});
  check(order.size() == 3 && order[0] == 1 && order[1] == 2 && order[2] == 0,
        "far sprites are drawn first");
  const std::vector<int> stable = sprite_draw_order({1.0, 1.0, 1.0});
  check(stable[0] == 0 && stable[1] == 1 && stable[2] == 2,
        "equal depths keep the input order");
  check(sprite_draw_order({}).empty(), "an empty list yields no order");
  check(sprite_draw_order({5.0})[0] == 0, "a single sprite keeps its index");
}

void rotates_into_the_camera_frame() {
  check(relative_sprite_angle(90.0, 0.0) == 90.0,
        "a zero reference keeps the travel angle");
  check(relative_sprite_angle(0.0, 90.0) == 270.0,
        "a ninety degree reference rotates backwards");
  check(relative_sprite_angle(350.0, 10.0) == 340.0,
        "the result is wrapped into range");
  check(relative_sprite_angle(45.0, 45.0) == 0.0,
        "matching headings cancel out");
}

void scales_by_depth() {
  check(sprite_scale_for_depth(2300.0, 2300.0) == 1.0,
        "the reference depth keeps unit scale");
  check(sprite_scale_for_depth(1150.0, 2300.0) == 2.0,
        "a nearer sprite doubles");
  check(sprite_scale_for_depth(4600.0, 2300.0) == 0.5,
        "a farther sprite halves");
  check(sprite_scale_for_depth(100.0, 2300.0) == 4.0,
        "the scale is clamped at the maximum");
  check(sprite_scale_for_depth(100000.0, 2300.0) == 0.25,
        "the scale is clamped at the minimum");
  check(sprite_scale_for_depth(0.0, 2300.0) == 0.25,
        "a non-positive depth yields the minimum");
  check(sprite_scale_for_depth(2300.0, 0.0) == 0.25,
        "a non-positive reference yields the minimum");
  check(sprite_scale_for_depth(2300.0, 2300.0, 2.0, 1.0) == 2.0,
        "an inverted range collapses to the minimum");
}

void centres_sprites() {
  const SpritePlacement unit = centered_sprite(100, 50, 128, 64);
  check(unit.x == 36 && unit.y == 18, "the sprite is centred on the anchor");
  const SpritePlacement scaled = centered_sprite(100, 50, 10, 10, 2.0);
  check(scaled.x == 90 && scaled.y == 40, "scaling doubles the half extent");
  const SpritePlacement empty = centered_sprite(5, 7, 0, 0);
  check(empty.x == 5 && empty.y == 7, "a zero sprite keeps the anchor");
  const SpritePlacement negative = centered_sprite(10, 10, 4, 4, -1.0);
  check(negative.x == 10 && negative.y == 10, "a negative scale is clamped");
  check(centered_sprite(0, 0, 3, 3).x == -1, "odd extents round the half size");
}

void selects_sprite_frames() {
  check(ship_sprite_frame(ShipVisualState::kIdle, 0) == 0,
        "idle starts at its first frame");
  check(ship_sprite_frame(ShipVisualState::kIdle, 48) == 0,
        "idle wraps after sixteen three-tick frames");
  check(ship_sprite_frame(ShipVisualState::kThrust, 30) == 26,
        "thrust offsets by sixteen and advances");
  check(ship_sprite_frame(ShipVisualState::kAttack, 30) == 42,
        "attack offsets by thirty-two");
  check(ship_sprite_frame(ShipVisualState::kAttack, 1000) == 47,
        "one-shot states clamp to the last frame");
  check(ship_sprite_frame(ShipVisualState::kHit, 0) == 48,
        "hit starts in the last block");
  check(ship_sprite_frame(ShipVisualState::kHit, 0, 0, 40, 0) == 48,
        "a zero tick size still advances one frame per tick");
}

void clamps_ranges() {
  const HsaiFile file = make_file(4);
  const HsaiAnimClip clip = make_hsai_range_clip(file, 2, 16, 40, 16);
  check(clip.frame_count == 2, "the range is clamped to the file");
  check(make_hsai_range_clip(file, -5, 4, 40, 16).frame_count == 4,
        "a negative start clamps to zero");
  check(make_hsai_range_clip(file, 8, 4, 40, 16).frame_count == 0,
        "a start past the end yields an empty clip");
  check(make_hsai_range_clip(file, 0, 0, 40, 16).frame_count == 0,
        "a zero count yields an empty clip");
}
} // namespace

int main() {
  lays_out_states();
  derives_visual_state();
  faces_velocity();
  rotates_into_the_camera_frame();
  orders_sprites_by_depth();
  sizes_hull_bars();
  scales_by_depth();
  centres_sprites();
  builds_state_clips();
  selects_sprite_frames();
  clamps_ranges();
  if (failures == 0) {
    std::puts("ship_animation_tests: all checks passed");
    return 0;
  }
  return 1;
}
