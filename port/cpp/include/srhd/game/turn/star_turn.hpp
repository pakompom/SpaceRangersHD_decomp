#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "srhd/game/simulation/types.hpp"

namespace srhd::game::turn {

struct StarShip {
  simulation::ShipOrder order = simulation::ShipOrder::kNone;
  std::optional<std::size_t> land_target_index;
  std::optional<std::size_t> docked_to_index;
};

struct StarTurnState {
  std::int32_t days_since_player_visit = 0;
  std::int32_t player_presence_level = 0;
  std::int32_t days_since_last_npc_ship_spawn = 0;
  std::size_t planet_count = 0;
  std::size_t asteroid_count = 0;
  std::vector<StarShip> ships;
  std::size_t planets_processed = 0;
  std::size_t asteroids_processed = 0;
  std::size_t ships_processed = 0;
  std::size_t orders_cleared = 0;
};

void prepare_star_next_day(StarTurnState& star, bool is_player_star) noexcept;

} // namespace srhd::game::turn
