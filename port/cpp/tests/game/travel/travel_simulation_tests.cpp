#include "srhd/game/travel/travel.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void check_near(double actual, double expected, double tolerance,
                const std::string& description) {
  if (std::fabs(actual - expected) > tolerance) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (got %g, expected %g)\n",
                 description.c_str(), actual, expected);
  }
}

using srhd::game::travel::advance_ship_order;
using srhd::game::travel::calculate_jump_travel_days;
using srhd::game::travel::estimate_travel_turns;
using srhd::game::travel::fuel_limited_jump_range;
using srhd::game::travel::movement_speed;
using srhd::game::travel::ShipOrder;
using srhd::game::travel::ShipTravelState;
using srhd::game::travel::TravelStepContext;
using srhd::game::travel::TravelTarget;

void test_helpers() {
  check_near(movement_speed(10), 0.05, 1e-9, "movement_speed is Speed * 0.005");
  check(calculate_jump_travel_days(50) == 6, "jump days for distance 50 is 6");
  check(calculate_jump_travel_days(0) == 2, "a zero jump still takes two days");
  check(calculate_jump_travel_days(300) == 31, "jump days for distance 300 is 31");
  check(fuel_limited_jump_range(100, 40) == 40, "fuel limits a short jump");
  check(fuel_limited_jump_range(40, 100) == 40, "the engine limits a long jump");

  ShipTravelState ship;
  ship.speed = 9;
  ship.order = ShipOrder::kMove;
  ship.order_destination = {30.0f, 40.0f};
  TravelTarget target;
  check(estimate_travel_turns(ship, target) == 6,
        "estimate is round(dist / (speed+1)) + 1");
}

void test_move() {
  ShipTravelState ship;
  ship.position = {0.0f, 0.0f};
  ship.speed = 10;
  ship.order = ShipOrder::kMove;
  ship.order_destination = {30.0f, 0.0f};
  TravelTarget target;
  TravelStepContext context;

  advance_ship_order(ship, target, context);
  check_near(ship.position.x, 10.0, 1e-4, "move advances by speed (1)");
  advance_ship_order(ship, target, context);
  check_near(ship.position.x, 20.0, 1e-4, "move advances by speed (2)");
  advance_ship_order(ship, target, context);
  check_near(ship.position.x, 30.0, 1e-4, "move snaps on arrival");
  check(ship.order == ShipOrder::kNone, "move clears the order on arrival");
}

void test_takeoff_and_land() {
  ShipTravelState ship;
  ship.order = ShipOrder::kTakeoff;
  ship.on_planet = true;
  TravelTarget target;
  TravelStepContext context;
  advance_ship_order(ship, target, context);
  check(ship.order == ShipOrder::kNone, "takeoff clears the order");
  check(!ship.on_planet, "takeoff leaves the planet");

  ShipTravelState lander;
  lander.position = {0.0f, 0.0f};
  lander.speed = 10;
  lander.order = ShipOrder::kLand;
  TravelTarget dock_target;
  dock_target.point = {25.0f, 0.0f};
  TravelStepContext land_ctx;
  land_ctx.landing_radius = 5.0;
  for (int i = 0; i < 10 && lander.order != ShipOrder::kNone; ++i) {
    advance_ship_order(lander, dock_target, land_ctx);
  }
  check(lander.order == ShipOrder::kNone, "land completes when in range");
  check(lander.docked && lander.on_planet, "land docks on the planet");
}

void test_jump() {
  ShipTravelState ship;
  ship.position = {0.0f, 0.0f};
  ship.order = ShipOrder::kJump;
  ship.order_destination = {50.0f, 0.0f};
  ship.jump_range = 200;
  ship.fuel = 100;
  TravelTarget target;
  target.point = {50.0f, 0.0f};
  target.star_index = 7;
  TravelStepContext context;

  advance_ship_order(ship, target, context);
  check(ship.jump_committed && ship.in_hyperspace,
        "jump commits and enters hyperspace");
  check(ship.fuel == 50, "jump spends the rounded distance in fuel");
  check(ship.jump_days_remaining == 6, "jump sets the day countdown");
  for (int i = 0; i < 5; ++i) {
    advance_ship_order(ship, target, context);
  }
  check(ship.order == ShipOrder::kJump && ship.in_hyperspace,
        "the jump is still running before the last day");
  advance_ship_order(ship, target, context);
  check(ship.order == ShipOrder::kNone, "the jump ends after the countdown");
  check(!ship.in_hyperspace, "hyperspace ends on arrival");
  check(ship.current_star == 7, "arrival sets the destination star");
  check_near(ship.position.x, 50.0, 1e-4, "arrival snaps onto the target point");

  ShipTravelState short_on_fuel;
  short_on_fuel.order = ShipOrder::kJump;
  short_on_fuel.order_destination = {50.0f, 0.0f};
  short_on_fuel.jump_range = 200;
  short_on_fuel.fuel = 30;
  advance_ship_order(short_on_fuel, target, context);
  check(short_on_fuel.order == ShipOrder::kNone,
        "a jump beyond fuel or range is cancelled");
}

void test_follow() {
  ShipTravelState ship;
  ship.position = {0.0f, 0.0f};
  ship.speed = 5;
  ship.order = ShipOrder::kFollowShip;
  TravelTarget target;
  target.point = {100.0f, 0.0f};
  TravelStepContext context;
  advance_ship_order(ship, target, context);
  check_near(ship.position.x, 5.0, 1e-4, "follow moves toward the target");
  check(ship.order == ShipOrder::kFollowShip, "follow never completes itself");
}

} // namespace

int main() {
  test_helpers();
  test_move();
  test_takeoff_and_land();
  test_jump();
  test_follow();
  if (failures == 0) {
    std::printf("travel_simulation_tests: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}