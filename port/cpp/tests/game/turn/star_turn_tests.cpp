#include "srhd/game/turn/star_turn.hpp"

#include <cstddef>
#include <cstdio>
#include <string>

namespace {

using namespace srhd::game::simulation;
using namespace srhd::game::turn;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

StarTurnState base_star() {
  StarTurnState star;
  star.planet_count = 3;
  star.asteroid_count = 2;
  star.ships.resize(6);
  star.ships[0].order = ShipOrder::kLand;
  star.ships[0].land_target_index = 1;
  star.ships[1].order = ShipOrder::kMove;
  star.ships[2].order = ShipOrder::kTakeoff;
  star.ships[2].docked_to_index = 3;
  star.ships[3].order = ShipOrder::kMove;
  star.ships[4].order = ShipOrder::kLand;
  star.ships[4].land_target_index = 5;
  star.ships[5].order = ShipOrder::kTeleport;
  return star;
}

void test_player_star_counters() {
  StarTurnState star = base_star();
  star.days_since_player_visit = 9;
  star.player_presence_level = 89;
  star.days_since_last_npc_ship_spawn = 4;
  prepare_star_next_day(star, true);
  check(star.days_since_player_visit == 0, "player visit resets to zero");
  check(star.player_presence_level == 90, "player presence increments to 90");
  check(star.days_since_last_npc_ship_spawn == 5, "npc spawn counter increments");
  check(star.planets_processed == 3 && star.asteroids_processed == 2 &&
            star.ships_processed == 6,
        "planet/asteroid/ship next-day counters");
  check(star.orders_cleared == 3, "three order-clear calls");
  check(star.ships[1].order == ShipOrder::kNone &&
            star.ships[3].order == ShipOrder::kNone &&
            star.ships[4].order == ShipOrder::kNone &&
            star.ships[5].order == ShipOrder::kTeleport,
        "land and takeoff orders cleared, teleport target preserved");
}

void test_non_player_star_counters() {
  StarTurnState star = base_star();
  star.days_since_player_visit = 9;
  star.player_presence_level = 1;
  prepare_star_next_day(star, false);
  check(star.days_since_player_visit == 10, "away visit counter increments");
  check(star.player_presence_level == 0, "presence decrements toward zero");

  StarTurnState floor_star = base_star();
  prepare_star_next_day(floor_star, false);
  check(floor_star.player_presence_level == 0, "presence stays at zero");

  StarTurnState capped = base_star();
  capped.player_presence_level = 90;
  prepare_star_next_day(capped, true);
  check(capped.player_presence_level == 90, "presence capped at 90");
}

void test_no_orders() {
  StarTurnState star;
  star.ships.resize(2);
  star.ships[0].order = ShipOrder::kLand;
  star.ships[0].land_target_index = 1;
  star.ships[1].order = ShipOrder::kNone;
  prepare_star_next_day(star, true);
  check(star.orders_cleared == 0 && star.ships[1].order == ShipOrder::kNone,
        "none target order is not cleared again");

  StarTurnState invalid;
  invalid.ships.resize(1);
  invalid.ships[0].order = ShipOrder::kTakeoff;
  invalid.ships[0].docked_to_index = 7;
  prepare_star_next_day(invalid, true);
  check(invalid.orders_cleared == 0, "out-of-range dock index ignored");
}

void test_determinism() {
  const StarTurnState seed_star = base_star();
  StarTurnState first = seed_star;
  StarTurnState second = seed_star;
  prepare_star_next_day(first, false);
  prepare_star_next_day(second, false);
  check(first.days_since_player_visit == second.days_since_player_visit &&
            first.player_presence_level == second.player_presence_level &&
            first.days_since_last_npc_ship_spawn ==
                second.days_since_last_npc_ship_spawn &&
            first.planets_processed == second.planets_processed &&
            first.asteroids_processed == second.asteroids_processed &&
            first.ships_processed == second.ships_processed &&
            first.orders_cleared == second.orders_cleared &&
            first.ships[1].order == second.ships[1].order &&
            first.ships[3].order == second.ships[3].order,
        "star day deterministic");
}

} // namespace

int main() {
  test_player_star_counters();
  test_non_player_star_counters();
  test_no_orders();
  test_determinism();
  return failures == 0 ? 0 : 1;
}
