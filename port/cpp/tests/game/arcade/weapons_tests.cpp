#include "srhd/game/arcade/world.hpp"

#include <cmath>
#include <cstdio>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) { ++failures; std::fprintf(stderr, "FAIL: %s\n", what); }
}
using namespace srhd::game::arcade;

Ship shooter() {
  Ship ship;
  ship.state.longitude = 0.0;
  ship.state.polar = 90.0;
  ship.state.bearing = 0.0;  // north
  Weapon weapon;
  weapon.ammo = 2;
  weapon.fire_interval_ticks = 30;
  weapon.damage = 12;
  weapon.projectile_speed = 1.0;
  weapon.lifetime_ticks = 30;
  weapon.last_fire_tick = -weapon.fire_interval_ticks;
  ship.weapons.push_back(weapon);
  return ship;
}

void run() {
  WorldConfig config;
  config.low_speed_drag = 0.0;
  config.high_speed_drag = 0.0;

  World world(config);
  world.ships().push_back(shooter());
  check(world.fire(0), "the first shot fires");
  check(world.projectiles().size() == 1, "a projectile is spawned");
  check(world.ships()[0].weapons[0].ammo == 1, "ammo is spent");
  check(!world.fire(0), "the fire interval blocks a second shot");
  for (int i = 0; i < 30; ++i) {
    world.step();
  }
  check(world.fire(0), "the weapon fires again after the interval");

  World hit_world(config);
  hit_world.ships().push_back(shooter());
  Ship target;
  target.state.longitude = 0.0;
  target.state.polar = 90.0 - (5.0 / 1000.0) * (180.0 / 3.14159265358979323846);
  target.collision_radius = 2.0;
  hit_world.ships().push_back(target);
  check(hit_world.fire(0), "the shooter fires at the target");
  for (int i = 0; i < 6; ++i) {
    hit_world.step();
  }
  check(hit_world.ships()[1].health < 200.0, "the projectile damages the target");
  check(hit_world.projectiles().empty(), "the projectile is removed on hit");

  World homing(config);
  Ship homing_shooter = shooter();
  homing_shooter.state.bearing = 90.0;  // facing east
  homing_shooter.weapons[0].turn_speed = 4.0;
  homing.ships().push_back(homing_shooter);
  Ship north_target;
  north_target.team = 1;
  north_target.state.longitude = 0.0;
  north_target.state.polar = 60.0;
  homing.ships().push_back(north_target);
  check(homing.fire(0), "the homing weapon fires");
  for (int i = 0; i < 5; ++i) {
    homing.step();
  }
  check(!homing.projectiles().empty(), "the homing projectile is alive");
  if (!homing.projectiles().empty()) {
    const double bearing = homing.projectiles()[0].state.bearing;
    check(bearing < 90.0 && bearing > 0.0,
          "the homing projectile turns toward the target");
  }

  World w02(config);
  Ship w02_shooter = shooter();
  w02_shooter.weapons[0].kind = 2;
  w02_shooter.weapons[0].arm_ticks = 2;
  w02_shooter.weapons[0].lifetime_ticks = 5;
  w02.ships().push_back(w02_shooter);
  check(w02.fire(0), "the W02 weapon fires");
  for (int i = 0; i < 3; ++i) {
    w02.step();
  }
  check(!w02.projectiles().empty() && w02.projectiles()[0].phase == 1,
        "W02 arms after the arm tick");
  for (int i = 0; i < 4; ++i) {
    w02.step();
  }
  check(w02.projectiles().empty(), "W02 expires after its lifetime");

  World w05(config);
  Ship w05_shooter = shooter();
  w05_shooter.weapons[0].kind = 3;
  w05_shooter.weapons[0].turn_delta = 3.0;
  w05.ships().push_back(w05_shooter);
  check(w05.fire(0), "the W05 weapon fires");
  w05.step();
  check(!w05.projectiles().empty() &&
            std::fabs(w05.projectiles()[0].state.bearing - 3.0) < 1e-6,
        "W05 applies its turn delta after the step");

  World disrupt(config);
  Ship disrupt_shooter = shooter();
  disrupt_shooter.weapons[0].kind = 3;
  disrupt_shooter.weapons[0].lifetime_ticks = 30;
  disrupt.ships().push_back(disrupt_shooter);
  Ship disrupt_target;
  disrupt_target.team = 1;
  disrupt_target.state.longitude = 0.0;
  disrupt_target.state.polar = 90.0 - (5.0 / 1000.0) * (180.0 / 3.14159265358979323846);
  disrupt_target.collision_radius = 2.0;
  disrupt.ships().push_back(disrupt_target);
  check(disrupt.fire(0), "the W05 disrupt weapon fires");
  for (int i = 0; i < 6; ++i) {
    disrupt.step();
  }
  check(disrupt.ships()[1].disrupt_until_tick > 0,
        "a W05 hit disrupts the target");
}
} // namespace

int main() { run(); if (failures == 0) std::printf("weapons_tests: all checks passed\n"); return failures == 0 ? 0 : 1; }
