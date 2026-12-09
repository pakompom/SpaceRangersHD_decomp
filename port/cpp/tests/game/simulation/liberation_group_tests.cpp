#include "srhd/game/simulation/detail/random.hpp"
#include "srhd/game/simulation/liberation_group.hpp"

#include <cstdint>
#include <cstdio>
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

void test_assembly() {
  const std::vector<RouteStop> route = {RouteStop{Point{0.0, 0.0}}};
  std::vector<GroupShip> ships = {
      GroupShip{0, ShipOrder::kMove, Point{300.0, 0.0}},
      GroupShip{0, ShipOrder::kMove, Point{0.0, 300.0}},
  };
  check(are_ships_assembled(ships, route), "ships at 300 distance assembled");

  ships[1].position = Point{0.0, 301.0};
  check(!are_ships_assembled(ships, route), "ship at 301 distance not assembled");

  ships[1].position = Point{0.0, 300.0};
  ships[1].route_index = 1;
  check(!are_ships_assembled(ships, route), "different route index");
  ships[1].route_index = 0;
  ships[1].order = ShipOrder::kLand;
  check(!are_ships_assembled(ships, route), "land order prevents assembly");
  ships[1].order = ShipOrder::kNone;
  check(are_ships_assembled(ships, route), "none order allows assembly");
  check(!are_ships_assembled({}, route), "no ships not assembled");
}

void test_central_star() {
  const std::vector<Point> ship_stars = {{0.0, 0.0}, {10.0, 0.0}};
  const std::vector<Point> planet_stars = {{100.0, 0.0}, {200.0, 0.0}};
  const CentralStarOutcome outcome =
      find_central_member_star(ship_stars, planet_stars);
  check(outcome.ship_index.has_value() && *outcome.ship_index == 1,
        "central member is ship with lower total distance");
  check(outcome.distance == 280, "total distance 90 + 190");

  const CentralStarOutcome ties = find_central_member_star(ship_stars, {});
  check(ties.ship_index.has_value() && *ties.ship_index == 1,
        "ties keep last iterated index");
  check(!find_central_member_star({}, planet_stars).ship_index.has_value(),
        "no ships yields no central star");
}

void test_route_wait() {
  const RouteWait wait = build_route_wait_turn(1000, 777u);
  check(wait.wait_until_turn >= 1045 && wait.wait_until_turn <= 1055,
        "wait turn is current turn plus 45..55");
  std::uint32_t probe = 777u;
  (void)detail::next_int_range(45, 55, probe);
  check(wait.seed == probe, "route wait advances seed once");

  const RouteWait replay = build_route_wait_turn(1000, 777u);
  check(replay.wait_until_turn == wait.wait_until_turn,
        "route wait deterministic for fixed seed");
}

} // namespace

int main() {
  test_assembly();
  test_central_star();
  test_route_wait();
  return failures == 0 ? 0 : 1;
}
