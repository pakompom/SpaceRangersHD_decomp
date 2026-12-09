#include "srhd/game/simulation/liberation_group.hpp"

#include "srhd/game/simulation/detail/random.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace srhd::game::simulation {

bool are_ships_assembled(const std::vector<GroupShip>& ships,
                         const std::vector<RouteStop>& route) noexcept {
  if (ships.empty() || route.empty()) {
    return false;
  }
  const std::int32_t route_index = ships.front().route_index;
  if (route_index < 0 || static_cast<std::size_t>(route_index) >= route.size()) {
    return false;
  }
  const Point& destination = route[static_cast<std::size_t>(route_index)].destination;
  for (const GroupShip& ship : ships) {
    if (ship.route_index != route_index ||
        (ship.order != ShipOrder::kNone && ship.order != ShipOrder::kMove) ||
        point_distance_squared(ship.position, destination) > 90000.0f) {
      return false;
    }
  }
  return true;
}

CentralStarOutcome find_central_member_star(
    const std::vector<Point>& ship_star_positions,
    const std::vector<Point>& planet_star_positions) {
  CentralStarOutcome result;
  std::int64_t best_distance = std::numeric_limits<std::int32_t>::max();
  for (std::size_t i = ship_star_positions.size(); i-- > 0;) {
    std::int64_t distance = 0;
    for (const Point& planet_star : planet_star_positions) {
      distance += static_cast<std::int64_t>(
          std::round(point_distance(ship_star_positions[i], planet_star)));
    }
    if (best_distance > distance) {
      best_distance = distance;
      result.ship_index = i;
    }
  }
  result.distance = best_distance == std::numeric_limits<std::int32_t>::max()
                        ? 0
                        : best_distance;
  return result;
}

RouteWait build_route_wait_turn(std::int32_t current_turn,
                                std::uint32_t seed) noexcept {
  const std::int32_t delay = detail::next_int_range(45, 55, seed);
  return {current_turn + delay, seed};
}

} // namespace srhd::game::simulation
