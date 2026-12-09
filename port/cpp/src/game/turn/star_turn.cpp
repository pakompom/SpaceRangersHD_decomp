#include "srhd/game/turn/star_turn.hpp"

namespace srhd::game::turn {

void prepare_star_next_day(StarTurnState& star, bool is_player_star) noexcept {
  if (is_player_star) {
    star.days_since_player_visit = 0;
    if (star.player_presence_level < 90) {
      ++star.player_presence_level;
    }
  } else {
    ++star.days_since_player_visit;
    if (star.player_presence_level > 0) {
      --star.player_presence_level;
    }
  }
  ++star.days_since_last_npc_ship_spawn;

  star.planets_processed += star.planet_count;
  star.asteroids_processed += star.asteroid_count;
  star.ships_processed += star.ships.size();

  for (std::size_t i = 0; i < star.ships.size(); ++i) {
    StarShip& ship = star.ships[i];
    if (ship.order == simulation::ShipOrder::kLand &&
        ship.land_target_index.has_value()) {
      const std::size_t target = *ship.land_target_index;
      if (target < star.ships.size() &&
          star.ships[target].order != simulation::ShipOrder::kNone) {
        if (star.ships[target].order != simulation::ShipOrder::kTeleport) {
          star.ships[target].order = simulation::ShipOrder::kNone;
        } else {
          ship.order = simulation::ShipOrder::kNone;
        }
        ++star.orders_cleared;
      }
      continue;
    }
    if (ship.order == simulation::ShipOrder::kTakeoff &&
        ship.docked_to_index.has_value()) {
      const std::size_t dock = *ship.docked_to_index;
      if (dock < star.ships.size() &&
          star.ships[dock].order != simulation::ShipOrder::kNone &&
          star.ships[dock].order != simulation::ShipOrder::kTeleport) {
        star.ships[dock].order = simulation::ShipOrder::kNone;
        ++star.orders_cleared;
      }
    }
  }
}

} // namespace srhd::game::turn
