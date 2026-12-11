#include "srhd/game/arcade/world.hpp"

#include <cstdio>
#include <vector>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) { ++failures; std::fprintf(stderr, "FAIL: %s\n", what); }
}
using namespace srhd::game::arcade;

std::vector<ArcadeZone> zones() {
  std::vector<ArcadeZone> list;
  ArcadeZone player;
  player.kind = 1;
  player.longitude = 0.0f;
  player.polar_angle = 90.0f;
  list.push_back(player);
  ArcadeZone enemy;
  enemy.kind = 0;
  enemy.longitude = 120.0f;
  enemy.polar_angle = 90.0f;
  list.push_back(enemy);
  return list;
}

void run() {
  WorldConfig config;
  World world(config);
  world.spawn_demo(zones(), 1u);
  check(world.ships()[0].alive, "the player starts alive");
  world.kill_ship(0);
  check(!world.ships()[0].alive && world.ships()[0].health == 0.0,
        "kill_ship clears the ship");
  check(world.objective() == ObjectiveKind::kDefeat, "a killed player loses");

  World exit_world(config);
  auto exit_zones = zones();
  ArcadeZone trigger;
  trigger.kind = 2;
  trigger.longitude = 0.0f;
  trigger.polar_angle = 90.0f;
  trigger.radius_degrees = 100.0f;
  exit_zones.push_back(trigger);
  exit_world.spawn_demo(exit_zones, 2u);
  check(exit_world.player_in_trigger_zone(), "the player stands in a trigger zone");
  check(exit_world.objective() == ObjectiveKind::kReachedExit,
        "a trigger zone reports kReachedExit");

  check(World::reward_tier(7u) == World::reward_tier(7u),
        "the reward tier is deterministic");
  check(World::reward_tier(7u) >= 1 && World::reward_tier(7u) <= 3,
        "the reward tier is 1..3");
}
} // namespace

int main() { run(); if (failures == 0) std::printf("transition_tests: all checks passed\n"); return failures == 0 ? 0 : 1; }
