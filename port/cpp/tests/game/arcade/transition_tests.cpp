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

  const Reward roll_a = World::roll_reward(7u, 3);
  const Reward roll_b = World::roll_reward(7u, 3);
  check(roll_a.kind == roll_b.kind && roll_a.amount == roll_b.amount,
        "the reward roll is deterministic");
  check(static_cast<int>(roll_a.kind) >= 0 &&
            static_cast<int>(roll_a.kind) <= 3,
        "the reward kind is in range");

  World rewards_a(config);
  World rewards_b(config);
  rewards_a.spawn_demo(zones(), 5u);
  rewards_b.spawn_demo(zones(), 5u);
  for (int i = 1; i <= 3; ++i) {
    rewards_a.kill_ship(i);
    rewards_b.kill_ship(i);
  }
  const auto drops_a = rewards_a.take_rewards();
  const auto drops_b = rewards_b.take_rewards();
  check(drops_a.size() == drops_b.size(), "kills give the same number of drops");
  bool same_drops = drops_a.size() == drops_b.size();
  for (std::size_t i = 0; same_drops && i < drops_a.size(); ++i) {
    same_drops = drops_a[i].kind == drops_b[i].kind &&
                 drops_a[i].amount == drops_b[i].amount;
  }
  check(same_drops, "kills give the same drops for a seed");
  check(rewards_a.take_rewards().empty(), "take_rewards clears the queue");

  World player_death(config);
  player_death.spawn_demo(zones(), 6u);
  player_death.kill_ship(0);
  check(player_death.take_rewards().empty(), "a player death gives no reward");

  World battle(config);
  battle.spawn_demo(zones(), 3u);
  battle.step();
  check(battle.phase() == ArcadePhase::kBattle, "the fight starts in battle");

  World zone_exit(config);
  auto trigger_zones = zones();
  ArcadeZone exit_zone;
  exit_zone.kind = 2;
  exit_zone.longitude = 0.0f;
  exit_zone.polar_angle = 90.0f;
  exit_zone.radius_degrees = 100.0f;
  trigger_zones.push_back(exit_zone);
  zone_exit.spawn_demo(trigger_zones, 4u);
  zone_exit.step();
  check(zone_exit.phase() == ArcadePhase::kReachedExit &&
            zone_exit.exit_reason() == ExitReason::kZone,
        "a trigger zone latches kReachedExit/kZone");

  World victory(config);
  Ship lonely_player;
  lonely_player.is_player = true;
  victory.ships().push_back(lonely_player);
  victory.step();
  check(victory.phase() == ArcadePhase::kVictory &&
            victory.exit_reason() == ExitReason::kVictoryExit,
        "no enemies latches victory");

  World defeat(config);
  Ship doomed;
  doomed.is_player = true;
  doomed.health = 0.0;
  doomed.alive = false;
  defeat.ships().push_back(doomed);
  defeat.step();
  check(defeat.phase() == ArcadePhase::kDefeat &&
            defeat.exit_reason() == ExitReason::kBattleExit,
        "a dead player latches defeat");
}
} // namespace

int main() { run(); if (failures == 0) std::printf("transition_tests: all checks passed\n"); return failures == 0 ? 0 : 1; }
