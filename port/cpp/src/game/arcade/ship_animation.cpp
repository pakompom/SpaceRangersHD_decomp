#include "srhd/game/arcade/ship_animation.hpp"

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

HsaiAnimClip make_ship_hsai_clip(const HsaiFile& file, ShipVisualState state,
                                 int frame_ms, int tick_ms) {
  const ShipAnimRange range = ship_anim_range(state);
  return make_hsai_range_clip(file, range.first_frame, range.frame_count,
                              frame_ms, tick_ms);
}

} // namespace srhd::game::arcade
