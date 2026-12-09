#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "srhd/game/simulation/types.hpp"

namespace srhd::game::simulation {

struct GroupShip {
  std::int32_t route_index = 0;
  ShipOrder order = ShipOrder::kNone;
  Point position;
};

struct RouteStop {
  Point destination;
};

bool are_ships_assembled(const std::vector<GroupShip>& ships,
                         const std::vector<RouteStop>& route) noexcept;

struct CentralStarOutcome {
  std::optional<std::size_t> ship_index;
  std::int64_t distance = 0;
};

CentralStarOutcome find_central_member_star(
    const std::vector<Point>& ship_star_positions,
    const std::vector<Point>& planet_star_positions);

struct RouteWait {
  std::int32_t wait_until_turn = 0;
  std::uint32_t seed = 0;
};

RouteWait build_route_wait_turn(std::int32_t current_turn,
                                std::uint32_t seed) noexcept;

} // namespace srhd::game::simulation
