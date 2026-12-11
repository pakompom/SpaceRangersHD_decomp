#include "srhd/game/arcade/world.hpp"

#include <cmath>

namespace srhd::game::arcade {
namespace {
constexpr double k_pi = 3.14159265358979323846;
double radians(double degrees) { return degrees * k_pi / 180.0; }
double degrees(double radians_value) { return radians_value * 180.0 / k_pi; }
} // namespace

World::World(WorldConfig config) : config_(config) {}

void World::update_state(Ship& ship) {
  if (ship.turn_input != 0.0) {
    const double limit = ship.turn_speed * ship.turn_speed_scale;
    const double turn = ship.turn_input < -limit
                            ? -limit
                            : (ship.turn_input > limit ? limit : ship.turn_input);
    ship.state.bearing = wrap_heading(ship.state.bearing + turn);
  }
  // No disrupt/bonuses yet: speed/turn scales follow movement scale.
  ship.speed_scale = ship.movement_scale;
  ship.turn_speed_scale = ship.movement_scale;
}

void World::advance(Ship& ship) {
  double force_x = 0.0;
  double force_y = 0.0;
  if (ship.thrust != 0.0) {
    const double bearing = radians(ship.state.bearing);
    force_x += std::sin(bearing) * ship.thrust * ship.movement_scale;
    force_y += -std::cos(bearing) * ship.thrust * ship.movement_scale;
  }
  ship.velocity_x += force_x / ship.mass;
  ship.velocity_y += force_y / ship.mass;

  double speed = std::sqrt(ship.velocity_x * ship.velocity_x +
                           ship.velocity_y * ship.velocity_y);
  const double limit = ship.max_speed * ship.speed_scale;
  if (speed > limit) {
    speed = limit;
  }
  const double drag = remap_clamped(speed, 0.0, ship.max_speed,
                                    config_.low_speed_drag,
                                    config_.high_speed_drag);
  speed = std::max(0.0, speed - drag);
  if (speed > 0.0) {
    const double scale = speed / std::sqrt(ship.velocity_x * ship.velocity_x +
                                           ship.velocity_y * ship.velocity_y);
    ship.velocity_x *= scale;
    ship.velocity_y *= scale;
  } else {
    ship.velocity_x = 0.0;
    ship.velocity_y = 0.0;
  }

  double travel = degrees(std::atan2(ship.velocity_x, -ship.velocity_y));
  if (ship.is_player) {
    ship.turn_speed = remap_clamped(speed, 0.0, ship.max_speed,
                                    config_.player_slow_turn_speed,
                                    config_.player_fast_turn_speed);
    const double delta =
        heading_difference(travel, ship.state.bearing);
    const double drift = config_.player_drift_turn_step;
    travel = wrap_heading(travel + (delta < -drift ? -drift
                                     : (delta > drift ? drift : delta)));
  }

  if (speed > 0.0) {
    ship.state = advance_and_travel_bearing(ship.state, travel, speed,
                                            config_.sphere_radius);
  }
  ship.distance_travelled += speed;
}

void World::step() {
  ++tick_;
  for (Ship& ship : ships_) {
    update_state(ship);
  }
  for (Ship& ship : ships_) {
    advance(ship);
  }
}

} // namespace srhd::game::arcade
