#include "srhd/game/travel/travel.hpp"

#include <cmath>

namespace srhd::game::travel {
namespace {

// Delphi Round on a real: round half to even.
int round_half_even(double value) noexcept {
  return static_cast<int>(std::nearbyint(value));
}

// Moves the point `distance` units toward `target`, snapping onto it when the
// target is within reach.
void move_toward(ShipTravelState& ship, PointF target, int distance) {
  const double dx = static_cast<double>(target.x) - ship.position.x;
  const double dy = static_cast<double>(target.y) - ship.position.y;
  const double length = std::sqrt(dx * dx + dy * dy);
  const double step = static_cast<double>(distance);
  if (length <= step || length <= 0.0) {
    ship.position = target;
    return;
  }
  const double scale = step / length;
  ship.position.x = static_cast<float>(ship.position.x + dx * scale);
  ship.position.y = static_cast<float>(ship.position.y + dy * scale);
}

double distance_to(const PointF& a, const PointF& b) noexcept {
  return space::point_distance(a, b);
}

} // namespace

double movement_speed(int speed) noexcept {
  return static_cast<double>(speed) * 0.005;
}

int calculate_jump_travel_days(int distance) noexcept {
  const int days = round_half_even(static_cast<double>(distance) * 0.1) + 1;
  return days < 2 ? 2 : days;
}

int fuel_limited_jump_range(int jump_range, int fuel) noexcept {
  return jump_range < fuel ? jump_range : fuel;
}

int estimate_travel_turns(const ShipTravelState& ship,
                          const TravelTarget& target) noexcept {
  const double distance =
      ship.order == ShipOrder::kMove || ship.order == ShipOrder::kJump ||
              ship.order == ShipOrder::kJumpHole
          ? distance_to(ship.order_destination, ship.position)
          : distance_to(target.point, ship.position);
  double divisor = static_cast<double>(ship.speed) + 1.0;
  if (divisor <= 0.0) {
    divisor = 1.0;
  }
  return round_half_even(distance / divisor) + 1;
}

void advance_ship_order(ShipTravelState& ship, const TravelTarget& target,
                        const TravelStepContext& context) {
  switch (ship.order) {
  case ShipOrder::kNone:
    return;
  case ShipOrder::kMove: {
    if (ship.speed <= 0) {
      return;
    }
    if (distance_to(ship.order_destination, ship.position) <=
        static_cast<double>(ship.speed)) {
      ship.position = ship.order_destination;
      ship.order = ShipOrder::kNone;
      return;
    }
    move_toward(ship, ship.order_destination, ship.speed);
    return;
  }
  case ShipOrder::kTakeoff:
    ship.on_planet = false;
    ship.order = ShipOrder::kNone;
    return;
  case ShipOrder::kLand: {
    if (distance_to(target.point, ship.position) <= context.landing_radius) {
      ship.docked = true;
      ship.on_planet = true;
      ship.order = ShipOrder::kNone;
      return;
    }
    if (ship.speed <= 0) {
      return;
    }
    move_toward(ship, target.point, ship.speed);
    return;
  }
  case ShipOrder::kJump: {
    if (!ship.jump_committed) {
      const int distance = round_half_even(
          distance_to(ship.order_destination, ship.position));
      if (distance > fuel_limited_jump_range(ship.jump_range, ship.fuel) ||
          ship.fuel < distance) {
        ship.order = ShipOrder::kNone;
        return;
      }
      ship.fuel -= distance;
      ship.jump_days_remaining = calculate_jump_travel_days(distance);
      ship.jump_committed = true;
      ship.in_hyperspace = true;
      return;
    }
    --ship.jump_days_remaining;
    if (ship.jump_days_remaining > 0) {
      return;
    }
    ship.in_hyperspace = false;
    ship.jump_committed = false;
    ship.order = ShipOrder::kNone;
    if (target.star_index >= 0) {
      ship.current_star = target.star_index;
    }
    ship.position = target.point;
    return;
  }
  case ShipOrder::kFollowShip: {
    if (ship.speed <= 0) {
      return;
    }
    move_toward(ship, target.point, ship.speed);
    return;
  }
  default:
    return; // kJumpHole / kTeleport are not modelled yet.
  }
}

} // namespace srhd::game::travel