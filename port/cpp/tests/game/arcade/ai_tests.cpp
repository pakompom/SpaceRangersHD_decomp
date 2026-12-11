#include "srhd/game/arcade/world.hpp"

#include <cmath>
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
  const float lons[3] = {120.0f, 240.0f, 0.0f};
  const float polars[3] = {90.0f, 90.0f, 60.0f};
  for (int i = 0; i < 3; ++i) {
    ArcadeZone enemy;
    enemy.kind = 0;
    enemy.longitude = lons[i];
    enemy.polar_angle = polars[i];
    list.push_back(enemy);
  }
  return list;
}

void run() {
  WorldConfig config;
  config.low_speed_drag = 0.0;
  config.high_speed_drag = 0.0;

  World world(config);
  world.spawn_demo(zones(), 12345u);
  check(world.ships().size() == 4, "spawn makes a player and three enemies");
  check(world.ships()[0].is_player && world.ships()[0].team == 0,
        "the first ship is the player");
  int enemies = 0;
  for (std::size_t i = 1; i < world.ships().size(); ++i) {
    if (world.ships()[i].team == 1 && world.ships()[i].ai_enabled) {
      ++enemies;
    }
  }
  check(enemies == 3, "three AI enemies spawn");
  check(world.objective() == ObjectiveKind::kActive, "the fight starts active");

  const double bearing_before = world.ships()[1].state.bearing;
  for (int i = 0; i < 20; ++i) {
    world.step();
  }
  check(std::fabs(world.ships()[1].state.bearing - bearing_before) > 1e-6,
        "the AI turns toward the player");

  for (Ship& ship : world.ships()) {
    if (ship.team == 1) {
      ship.alive = false;
      ship.health = 0.0;
    }
  }
  check(world.objective() == ObjectiveKind::kVictory,
        "killing the enemies wins");
  world.ships()[0].health = 0.0;
  world.ships()[0].alive = false;
  check(world.objective() == ObjectiveKind::kDefeat, "a dead player loses");

  World first(config);
  World second(config);
  first.spawn_demo(zones(), 777u);
  second.spawn_demo(zones(), 777u);
  bool same = first.ships().size() == second.ships().size();
  for (std::size_t i = 0; same && i < first.ships().size(); ++i) {
    same = first.ships()[i].state.longitude ==
               second.ships()[i].state.longitude &&
           first.ships()[i].state.polar == second.ships()[i].state.polar;
  }
  check(same, "spawn is deterministic for a seed");

  const double deg_per_unit = 180.0 / (3.14159265358979323846 * 1000.0);
  const auto duel = [&](double player_longitude, double player_polar,
                        double enemy_health) {
    World duel_world(config);
    Ship enemy;
    enemy.team = 1;
    enemy.ai_enabled = true;
    enemy.turn_speed = 2.5;
    enemy.max_speed = 7.0;
    enemy.health = enemy_health;
    enemy.state.longitude = 0.0;
    enemy.state.polar = 90.0;
    Ship player;
    player.is_player = true;
    player.team = 0;
    player.state.longitude = player_longitude;
    player.state.polar = player_polar;
    duel_world.ships().push_back(enemy);
    duel_world.ships().push_back(player);
    duel_world.step();
    return duel_world.ships()[0];
  };

  check(duel(0.0, 90.0 - 200.0 * deg_per_unit, 200.0).maneuver ==
            ArcadeManeuver::kCloseEvasion,
        "a close target selects close evasion");
  check(duel(800.0 * deg_per_unit, 90.0, 200.0).maneuver ==
            ArcadeManeuver::kFlank,
        "an off-axis target selects a flank");
  check(duel(0.0, 90.0 - 800.0 * deg_per_unit, 200.0).maneuver ==
            ArcadeManeuver::kApproach,
        "a distant aligned target selects approach");
  const Ship low_health =
      duel(0.0, 90.0 - 800.0 * deg_per_unit, 50.0);
  check(low_health.maneuver == ArcadeManeuver::kReverseTurn,
        "low health selects a reverse turn");

  World avoid(config);
  Ship avoiding;
  avoiding.team = 1;
  avoiding.ai_enabled = true;
  avoiding.state.longitude = 0.0;
  avoiding.state.polar = 90.0;
  avoiding.state.bearing = 0.0;
  Ship far_player;
  far_player.is_player = true;
  far_player.team = 0;
  far_player.state.longitude = 120.0;
  avoid.ships().push_back(avoiding);
  avoid.ships().push_back(far_player);
  std::vector<ArcadePoint> wall_points;
  ArcadePoint left;
  left.longitude = -0.05f;
  left.polar_angle = static_cast<float>(90.0 - 40.0 * deg_per_unit);
  ArcadePoint right;
  right.longitude = 0.05f;
  right.polar_angle = left.polar_angle;
  wall_points.push_back(left);
  wall_points.push_back(right);
  ArcadeLine wall;
  wall.first = 0;
  wall.last = 1;
  wall.visible = true;
  wall.collidable = true;
  avoid.set_stop_map(wall_points, {wall});
  avoid.step();
  check(avoid.ships()[0].obstacle_forward < 60.0,
        "the forward sensor sees the wall");
  check(avoid.ships()[0].turn_input != 0.0,
        "avoidance overrides the turn input");
}
} // namespace

int main() { run(); if (failures == 0) std::printf("ai_tests: all checks passed\n"); return failures == 0 ? 0 : 1; }
