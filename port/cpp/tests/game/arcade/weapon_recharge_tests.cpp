#include "srhd/game/arcade/world.hpp"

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

Ship make_ship() {
  Ship ship;
  ship.alive = true;
  ship.weapons.push_back(Weapon{});
  Weapon& weapon = ship.weapons.back();
  weapon.ammo = 5;
  weapon.max_ammo = 10;
  weapon.recharge_interval_ticks = 2;
  weapon.last_recharge_tick = 0;
  return ship;
}

void recharges_on_interval() {
  World world;
  world.ships().push_back(make_ship());
  world.step();
  check(world.ships()[0].weapons[0].ammo == 5,
        "the first tick is inside the interval");
  world.step();
  check(world.ships()[0].weapons[0].ammo == 6, "ammo recharges on the tick");
  world.step();
  check(world.ships()[0].weapons[0].ammo == 6, "no recharge on the next tick");
  world.step();
  check(world.ships()[0].weapons[0].ammo == 7, "the next interval adds one");
}

void waits_out_of_combat() {
  World world;
  Ship player = make_ship();
  player.team = 0;
  player.weapons[0].recharge_out_of_combat_only = true;
  Ship enemy;
  enemy.alive = true;
  enemy.team = 1;
  enemy.health = 100.0;
  world.ships().push_back(player);
  world.ships().push_back(enemy);
  for (int i = 0; i < 6; ++i) {
    world.step();
  }
  check(world.ships()[0].weapons[0].ammo == 5,
        "a hostile blocks out-of-combat recharging");
  world.ships()[1].alive = false;
  world.ships()[1].health = 0.0;
  world.step();
  check(world.ships()[0].weapons[0].ammo == 6,
        "recharging resumes once the hostile is gone");
}

void stops_at_max_and_can_be_disabled() {
  World world;
  Ship ship = make_ship();
  ship.weapons[0].ammo = 10;
  world.ships().push_back(ship);
  for (int i = 0; i < 4; ++i) {
    world.step();
  }
  check(world.ships()[0].weapons[0].ammo == 10, "ammo never exceeds the maximum");

  World idle;
  Ship disabled = make_ship();
  disabled.weapons[0].recharge_interval_ticks = 0;
  idle.ships().push_back(disabled);
  for (int i = 0; i < 4; ++i) {
    idle.step();
  }
  check(idle.ships()[0].weapons[0].ammo == 5,
        "a zero interval disables regeneration");
}
} // namespace

int main() {
  recharges_on_interval();
  stops_at_max_and_can_be_disabled();
  waits_out_of_combat();
  if (failures == 0) {
    std::puts("weapon_recharge_tests: all checks passed");
    return 0;
  }
  return 1;
}
