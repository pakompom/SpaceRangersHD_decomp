#include "srhd/game/simulation/ai_orders.hpp"

#include "srhd/core/rng.hpp"
#include "srhd/game/simulation/detail/random.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace srhd::game::simulation {

namespace {

void require_follow_order(const FollowState& state) {
  if (state.order != ShipOrder::kFollowShip) {
    throw std::invalid_argument("follow order required");
  }
}

double remap_clamped(double value, double in_min, double in_max,
                     double out_min, double out_max) noexcept {
  if (!(value > in_min)) {
    return out_min;
  }
  if (!(value < in_max)) {
    return out_max;
  }
  return ((value - in_min) / (in_max - in_min)) * (out_max - out_min) +
         out_min;
}

} // namespace

PointRoll choose_random_free_flight_move(const FlightMoveInput& input) noexcept {
  std::uint32_t seed = input.seed;
  const int radius =
      detail::next_int_range(input.system_radius + 300, input.map_diameter, seed);
  const double angle_degrees = detail::next_unit_float(seed) * 360.0;
  return {polar_to_point(static_cast<double>(radius), angle_degrees), seed};
}

OrbitRoll choose_pirate_planet_orbit(double orbit_radius,
                                     std::uint32_t seed) noexcept {
  const double angle_degrees =
      static_cast<double>(detail::next_int_range(0, 359, seed));
  return {polar_to_point(orbit_radius, angle_degrees), angle_degrees, seed};
}

PointRoll warrior_random_patrol(std::uint32_t seed) noexcept {
  const double x = static_cast<double>(detail::next_int_range(-2000, 2000, seed));
  const double y = static_cast<double>(detail::next_int_range(-2000, 2000, seed));
  return {Point{x, y}, seed};
}

bool is_home_patrol_turn(int ship_id, int current_turn, int home_star_id,
                         int current_star_id) noexcept {
  return home_star_id == current_star_id &&
         (ship_id + current_turn) % 100 < 25;
}

std::uint8_t get_follow_mode(const FollowState& state) {
  require_follow_order(state);
  return state.mode;
}

std::uint8_t get_effective_follow_mode(const FollowState& state) {
  require_follow_order(state);
  const std::uint8_t mode = state.mode;
  if (mode == 0 || mode == 3 || state.weapons.empty()) {
    return 0;
  }
  if (!state.is_player &&
      srhd::core::seeded_random_int_range(
          0, 6, state.ship_seed + static_cast<std::uint32_t>(state.current_turn)) ==
          0) {
    return 0;
  }
  const double half_diameter = static_cast<double>(state.map_diameter) / 2.0;
  const double boundary = half_diameter * half_diameter;
  const double own_distance =
      state.position.x * state.position.x + state.position.y * state.position.y;
  const double target_distance = state.target_position.x * state.target_position.x +
                                 state.target_position.y * state.target_position.y;
  if (own_distance > boundary && target_distance > own_distance) {
    return 0;
  }
  return mode;
}

int calculate_follow_radius(const FollowState& state) {
  require_follow_order(state);
  int result = 0;
  switch (state.mode) {
    case 1:
      result = 999999;
      for (const FollowWeapon& weapon : state.weapons) {
        if (weapon.usable && weapon.range < result) {
          result = weapon.range;
        }
      }
      break;
    case 2:
      result = 0;
      for (const FollowWeapon& weapon : state.weapons) {
        if (weapon.usable && weapon.range > result) {
          result = weapon.range;
        }
      }
      break;
    default:
      result = 999999;
      break;
  }

  if (result > 0 && result < 999999) {
    return static_cast<int>(std::round(static_cast<double>(result) * 0.85));
  }
  return static_cast<int>(
             std::trunc(state.collision_radius + state.target_collision_radius)) +
         15;
}

int estimate_travel_turns_to_point(const Point& from, const Point& to,
                                   int speed) noexcept {
  if (speed <= -1) {
    return 0;
  }
  return static_cast<int>(
             std::round(point_distance(from, to) / (speed + 1))) +
         1;
}

int estimate_travel_turns(const TravelInput& input) noexcept {
  switch (input.order) {
    case ShipOrder::kMove:
    case ShipOrder::kJump:
    case ShipOrder::kJumpHole:
      return estimate_travel_turns_to_point(input.position, input.destination,
                                            input.speed);
    case ShipOrder::kLand:
    case ShipOrder::kFollowShip:
      return estimate_travel_turns_to_point(input.position,
                                            input.target_position, input.speed);
    default:
      return 0;
  }
}

StarSelectionOutcome select_star_for_liberation_attack(
    const StarSelectionInput& input) noexcept {
  StarSelectionOutcome result;
  std::uint32_t seed = input.seed;
  std::int64_t best_weight = std::numeric_limits<std::int32_t>::max();

  for (std::size_t i = 0; i < input.stars.size(); ++i) {
    const LiberationStar& star = input.stars[i];
    if (star.control_faction == input.friendly_faction || star.battle != 0 ||
        star.constellation_id == 20) {
      continue;
    }

    double weight = 0.0;
    for (std::size_t j = 1; j < input.stars.size() && j < star.star_distances.size();
         ++j) {
      const LiberationStar& other = input.stars[j];
      if (other.control_faction == input.friendly_faction &&
          !other.has_custom_faction) {
        weight += star.star_distances[j];
      }
    }
    if (input.origin.has_value()) {
      weight = remap_clamped(point_distance(*input.origin, star.position), 10.0,
                             100.0, weight, 100.0 * weight);
    }
    const double rolled =
        detail::next_float_range(weight, 2.0 * weight, seed);
    const std::int64_t candidate = static_cast<std::int64_t>(std::round(rolled));
    if (candidate < best_weight) {
      best_weight = candidate;
      result.star_index = i;
    }
  }

  result.seed = seed;
  return result;
}

} // namespace srhd::game::simulation
