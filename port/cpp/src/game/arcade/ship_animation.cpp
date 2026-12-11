#include "srhd/game/arcade/ship_animation.hpp"

#include <algorithm>
#include <cmath>

#include "srhd/game/arcade/sph.hpp"

namespace srhd::game::arcade {

ShipAnimRange ship_anim_range(ShipVisualState state) {
  switch (state) {
    case ShipVisualState::kIdle:
      return {0, 16, true};
    case ShipVisualState::kThrust:
      return {16, 16, true};
    case ShipVisualState::kAttack:
      return {32, 16, false};
    case ShipVisualState::kHit:
      return {48, 16, false};
  }
  return {0, 16, true};
}

double ship_sprite_angle(double bearing, double velocity_x, double velocity_y,
                         double min_speed) {
  const double speed =
      std::sqrt(velocity_x * velocity_x + velocity_y * velocity_y);
  if (speed < min_speed) {
    return wrap_heading(bearing);
  }
  constexpr double k_pi = 3.14159265358979323846;
  return wrap_heading(std::atan2(velocity_x, -velocity_y) * 180.0 / k_pi);
}

int health_bar_width(double health, double max_health, int width) {
  if (width <= 0 || max_health <= 0.0 || health <= 0.0) {
    return 0;
  }
  if (health >= max_health) {
    return width;
  }
  const int scaled =
      static_cast<int>(std::lround(health / max_health * width));
  if (scaled < 0) {
    return 0;
  }
  return scaled > width ? width : scaled;
}

std::vector<int> sprite_draw_order(const std::vector<double>& depths) {
  std::vector<int> order(depths.size());
  for (std::size_t i = 0; i < order.size(); ++i) {
    order[i] = static_cast<int>(i);
  }
  std::stable_sort(order.begin(), order.end(),
                   [&](int a, int b) { return depths[a] > depths[b]; });
  return order;
}

double relative_sprite_angle(double travel_bearing, double reference_bearing) {
  return wrap_heading(travel_bearing - reference_bearing);
}

double sprite_scale_for_depth(double depth, double reference_depth,
                              double min_scale, double max_scale) {
  if (min_scale < 0.0) {
    min_scale = 0.0;
  }
  if (max_scale < min_scale) {
    max_scale = min_scale;
  }
  if (depth <= 0.0 || reference_depth <= 0.0) {
    return min_scale;
  }
  const double scale = reference_depth / depth;
  if (scale < min_scale) {
    return min_scale;
  }
  if (scale > max_scale) {
    return max_scale;
  }
  return scale;
}

SpritePlacement centered_sprite(int anchor_x, int anchor_y, int width,
                                int height, double scale) {
  SpritePlacement placement;
  if (scale < 0.0) {
    scale = 0.0;
  }
  placement.x =
      anchor_x - static_cast<int>(std::floor(width * scale / 2.0));
  placement.y =
      anchor_y - static_cast<int>(std::floor(height * scale / 2.0));
  return placement;
}

ShipVisualState ship_visual_state(bool alive, bool attacking, bool disrupted,
                                  double speed, double speed_threshold) {
  if (!alive || disrupted) {
    return ShipVisualState::kHit;
  }
  if (attacking) {
    return ShipVisualState::kAttack;
  }
  if (speed > speed_threshold) {
    return ShipVisualState::kThrust;
  }
  return ShipVisualState::kIdle;
}

int ship_sprite_frame(ShipVisualState state, int tick, int start_tick,
                      int frame_ms, int tick_ms) {
  const ShipAnimRange range = ship_anim_range(state);
  if (range.frame_count <= 0) {
    return -1;
  }
  int ticks_per_frame = 1;
  if (tick_ms > 0) {
    ticks_per_frame = (frame_ms + tick_ms - 1) / tick_ms;
    if (ticks_per_frame < 1) {
      ticks_per_frame = 1;
    }
  }
  int elapsed = tick - start_tick;
  if (elapsed < 0) {
    elapsed = 0;
  }
  int local = elapsed / ticks_per_frame;
  if (range.loop) {
    local %= range.frame_count;
  } else if (local >= range.frame_count) {
    local = range.frame_count - 1;
  }
  return range.first_frame + local;
}

HsaiAnimClip make_ship_hsai_clip(const HsaiFile& file, ShipVisualState state,
                                 int frame_ms, int tick_ms) {
  const ShipAnimRange range = ship_anim_range(state);
  return make_hsai_range_clip(file, range.first_frame, range.frame_count,
                              frame_ms, tick_ms);
}

} // namespace srhd::game::arcade
