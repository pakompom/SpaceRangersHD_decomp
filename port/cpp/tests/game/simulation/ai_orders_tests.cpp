#include "srhd/core/rng.hpp"
#include "srhd/game/simulation/ai_orders.hpp"
#include "srhd/game/simulation/types.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace srhd::game::simulation;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void expect_throw(const std::function<void()>& action,
                  const std::string& description) {
  try {
    action();
  } catch (const std::invalid_argument&) {
    return;
  }
  ++failures;
  std::fprintf(stderr, "FAIL: %s\n", description.c_str());
}

void test_moves() {
  FlightMoveInput input{100, 1000, 7654321u};
  const PointRoll free_flight = choose_random_free_flight_move(input);
  const double radius = point_distance(Point{0.0, 0.0}, free_flight.point);
  check(radius >= 400.0 && radius <= 1000.0,
        "free flight radius between system radius + 300 and map diameter");
  check(free_flight.seed != input.seed, "free flight advances seed");

  const OrbitRoll orbit = choose_pirate_planet_orbit(50.0, 12345u);
  check(orbit.angle_degrees >= 0.0 && orbit.angle_degrees <= 359.0,
        "pirate orbit angle in 0..359");
  check(std::abs(point_distance(Point{0.0, 0.0}, orbit.point) - 50.0) < 0.001,
        "pirate orbit keeps planet orbit radius");

  for (const std::uint32_t seed : {1u, 7u, 12345u, 4000000000u}) {
    const PointRoll patrol = warrior_random_patrol(seed);
    check(patrol.point.x >= -2000.0 && patrol.point.x <= 2000.0 &&
              patrol.point.y >= -2000.0 && patrol.point.y <= 2000.0,
          "warrior patrol point in [-2000,2000]");
  }

  check(is_home_patrol_turn(75, 30, 5, 5), "home patrol at remainder 5");
  check(!is_home_patrol_turn(75, 50, 5, 5), "no home patrol at remainder 25");
  check(!is_home_patrol_turn(75, 30, 5, 6), "no home patrol away from home");
}

void test_follow() {
  FollowState state;
  state.order = ShipOrder::kFollowShip;
  state.mode = 2;
  state.weapons = {{100, true}};
  check(get_follow_mode(state) == 2, "follow mode from order state");
  check(calculate_follow_radius(state) == 85, "follow radius 100 -> 85");

  state.mode = 1;
  state.weapons = {{200, true}, {100, true}, {50, false}};
  check(calculate_follow_radius(state) == 85,
        "minimum usable weapon range scaled by 0.85");

  state.mode = 0;
  state.collision_radius = 10.0;
  state.target_collision_radius = 20.0;
  check(calculate_follow_radius(state) == 45, "collision fallback radius");

  state.order = ShipOrder::kMove;
  expect_throw([&state]() { (void)calculate_follow_radius(state); },
               "follow radius rejects non-follow order");
  expect_throw([&state]() { (void)get_follow_mode(state); },
               "follow mode rejects non-follow order");

  state.order = ShipOrder::kFollowShip;
  state.mode = 0;
  check(get_effective_follow_mode(state) == 0, "effective mode 0 stays 0");
  state.mode = 3;
  check(get_effective_follow_mode(state) == 0, "effective mode 3 stays 0");
  state.mode = 2;
  state.weapons.clear();
  check(get_effective_follow_mode(state) == 0, "no weapons disables mode");

  state.weapons = {{100, true}};
  state.is_player = true;
  check(get_effective_follow_mode(state) == 2, "player keeps mode");

  state.is_player = false;
  state.ship_seed = 0;
  state.current_turn = 0;
  bool found_zero_roll = false;
  for (std::uint32_t candidate = 0; candidate < 1000u; ++candidate) {
    if (srhd::core::seeded_random_int_range(0, 6, candidate) == 0) {
      state.ship_seed = candidate;
      found_zero_roll = true;
      break;
    }
  }
  check(found_zero_roll && get_effective_follow_mode(state) == 0,
        "ai roll zero disables effective mode");

  state.ship_seed = 1;
  state.current_turn = 0;
  state.is_player = true;
  state.map_diameter = 100;
  state.position = Point{100.0, 0.0};
  state.target_position = Point{200.0, 0.0};
  check(get_effective_follow_mode(state) == 0,
        "outside boundary and farther target disables mode");
}

void test_travel_turns() {
  TravelInput input;
  input.order = ShipOrder::kMove;
  input.position = Point{0.0, 0.0};
  input.destination = Point{30.0, 0.0};
  input.speed = 5;
  check(estimate_travel_turns(input) == 6, "30 distance at speed 5 is 6 turns");
  input.speed = 0;
  check(estimate_travel_turns(input) == 31, "speed zero division guard");
  input.order = ShipOrder::kNone;
  check(estimate_travel_turns(input) == 0, "no order is zero turns");
  input.order = ShipOrder::kFollowShip;
  input.target_position = Point{12.0, 0.0};
  input.speed = 5;
  check(estimate_travel_turns(input) == 3, "followship target distance");
}

void test_liberation_target() {
  StarSelectionInput input;
  input.stars.resize(3);
  input.stars[0].control_faction = Faction::kPirates;
  input.stars[0].position = Point{0.0, 0.0};
  input.stars[0].star_distances = {0.0, 40.0, 60.0};
  input.stars[1].control_faction = Faction::kCoalition;
  input.stars[2].control_faction = Faction::kCoalition;
  input.friendly_faction = Faction::kCoalition;
  input.seed = 4242u;

  const StarSelectionOutcome selected = select_star_for_liberation_attack(input);
  check(selected.star_index.has_value() && *selected.star_index == 0,
        "enemy star with friendly neighbours selected");
  check(selected.seed != input.seed, "selection advances seed");

  input.stars[0].battle = 1;
  const StarSelectionOutcome skipped = select_star_for_liberation_attack(input);
  check(!skipped.star_index.has_value(), "battle star excluded");
  check(skipped.seed == input.seed, "excluded star consumes no roll");

  input.stars[0].battle = 0;
  input.stars[0].constellation_id = 20;
  check(!select_star_for_liberation_attack(input).star_index.has_value(),
        "constellation 20 excluded");
}

} // namespace

int main() {
  test_moves();
  test_follow();
  test_travel_turns();
  test_liberation_target();
  return failures == 0 ? 0 : 1;
}
