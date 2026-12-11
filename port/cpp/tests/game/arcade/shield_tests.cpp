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

void delays_after_a_hit() {
  Ship ship;
  ship.health = 200.0;
  ship.shield = 50.0;
  ship.max_shield = 100.0;
  ship.shield_regen = 10.0;
  ship.shield_regen_delay = 3;
  check(shield_regen_ready(ship, 0), "the default hit tick is far in the past");
  apply_ship_damage(ship, 20.0, 10);
  check(ship.shield == 30.0 && ship.shield_hit_tick == 10,
        "damage records the hit tick");
  check(!shield_regen_ready(ship, 10), "regeneration is not ready on the hit tick");
  check(!shield_regen_ready(ship, 12), "the delay is counted from the hit");
  check(shield_regen_ready(ship, 13), "the shield starts after the delay");

  WorldConfig config;
  World world(config);
  Ship timer;
  timer.alive = true;
  timer.health = 200.0;
  timer.shield = 20.0;
  timer.max_shield = 100.0;
  timer.shield_regen = 5.0;
  timer.shield_regen_delay = 2;
  world.ships().push_back(timer);
  world.step();
  apply_ship_damage(world.ships()[0], 5.0, world.tick());
  check(world.ships()[0].shield == 20.0, "the hit drains the current shield");
  world.step();
  check(world.ships()[0].shield == 20.0, "no regeneration during the delay");
  world.step();
  check(world.ships()[0].shield == 25.0, "regeneration resumes after the delay");
  world.step();
  check(world.ships()[0].shield == 30.0, "regeneration continues per tick");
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
  delays_after_a_hit();
  regenerates_in_step();
  if (failures == 0) {
    std::puts("shield_tests: all checks passed");
    return 0;
  }
  return 1;
}
