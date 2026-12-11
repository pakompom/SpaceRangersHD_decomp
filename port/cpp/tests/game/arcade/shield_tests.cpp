#include "srhd/game/arcade/world.hpp"

#include <cmath>
#include <cstdio>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}
using namespace srhd::game::arcade;

void absorbs_then_bleeds() {
  Ship ship;
  ship.health = 200.0;
  ship.max_health = 200.0;
  ship.shield = 50.0;
  ship.max_shield = 50.0;
  check(apply_ship_damage(ship, 20.0) == 0.0,
        "a small hit is absorbed by the shield");
  check(ship.shield == 30.0 && ship.health == 200.0,
        "only the shield drops");
  check(apply_ship_damage(ship, 50.0) == 20.0,
        "a large hit overflows into health");
  check(ship.shield == 0.0 && ship.health == 180.0,
        "the shield empties before health");
  check(apply_ship_damage(ship, 10.0) == 10.0,
        "without a shield all damage reaches health");
  check(apply_ship_damage(ship, -5.0) == 0.0, "healing is not damage");
  ship.health = 5.0;
  check(apply_ship_damage(ship, 100.0) == 5.0, "health is clamped at zero");
  check(ship.health == 0.0, "the ship cannot go below zero");
}

void regenerates_in_step() {
  WorldConfig config;
  World world(config);
  Ship ship;
  ship.alive = true;
  ship.health = 200.0;
  ship.shield = 40.0;
  ship.max_shield = 100.0;
  ship.shield_regen = 10.0;
  world.ships().push_back(ship);
  world.step();
  check(world.ships()[0].shield == 50.0, "the shield regenerates per tick");
  for (int i = 0; i < 10; ++i) {
    world.step();
  }
  check(world.ships()[0].shield == 100.0, "regeneration stops at the maximum");
  world.ships()[0].shield_regen = 0.0;
  world.step();
  check(world.ships()[0].shield == 100.0, "zero regeneration changes nothing");
}
} // namespace

int main() {
  absorbs_then_bleeds();
  regenerates_in_step();
  if (failures == 0) {
    std::puts("shield_tests: all checks passed");
    return 0;
  }
  return 1;
}
