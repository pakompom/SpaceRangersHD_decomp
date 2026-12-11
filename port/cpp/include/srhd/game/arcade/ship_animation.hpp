#pragma once

#include "srhd/game/arcade/hsai_anim.hpp"

#include <vector>

namespace srhd::game::arcade {

enum class ShipVisualState { kIdle, kThrust, kAttack, kHit };

struct ShipAnimRange {
  int first_frame = 0;
  int frame_count = 0;
  bool loop = true;
};

// Frame layout inside the 64-frame HSAI ship sheet: four blocks of 16 frames.
ShipAnimRange ship_anim_range(ShipVisualState state);

// Picks the visual state from ship flags: dead/disrupted -> hit, a recent shot
// -> attack, otherwise speed above the threshold -> thrust, else idle.
ShipVisualState ship_visual_state(bool alive, bool attacking, bool disrupted,
                                  double speed, double speed_threshold = 0.5);

// Source frame for a state at `tick`; non-looping states clamp to the last
// frame instead of returning -1.
int ship_sprite_frame(ShipVisualState state, int tick, int start_tick = 0,
                      int frame_ms = 40, int tick_ms = 16);

struct SpritePlacement {
  int x = 0;
  int y = 0;
};

// Facing used by the sprite: the travel bearing from velocity when the ship is
// moving, otherwise its own bearing.  Result is wrapped to [0, 360).
double ship_sprite_angle(double bearing, double velocity_x, double velocity_y,
                         double min_speed = 0.05);

// Width of a hull bar for `health` out of `max_health`, clamped to [0, width].
int health_bar_width(double health, double max_health, int width);

// Painter order for sprites: indices sorted by descending depth (far first),
// stable for equal depths.
std::vector<int> sprite_draw_order(const std::vector<double>& depths);

// Screen-space facing: the world travel bearing rotated into the camera frame
// whose "up" is `reference_bearing`.  Result is wrapped to [0, 360).
double relative_sprite_angle(double travel_bearing, double reference_bearing);

// Perspective sprite scale: reference_depth / depth, clamped to
// [min_scale, max_scale].  A non-positive depth yields min_scale.
double sprite_scale_for_depth(double depth, double reference_depth,
                              double min_scale = 0.25,
                              double max_scale = 4.0);

// Top-left corner that centres a scaled sprite on its projected anchor.
SpritePlacement centered_sprite(int anchor_x, int anchor_y, int width,
                                int height, double scale = 1.0);

// Builds the clip for a state; non-looping states use kOnce playback.
HsaiAnimClip make_ship_hsai_clip(const HsaiFile& file, ShipVisualState state,
                                 int frame_ms = 40, int tick_ms = 16);

} // namespace srhd::game::arcade
