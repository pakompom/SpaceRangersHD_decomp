#include "srhd/game/arcade/session.hpp"

#include <cstdio>

namespace {

int failures = 0;

void check(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    ++failures;
  }
}

using namespace srhd::game::arcade;

ArcadeJourney make_journey() {
  std::vector<ArcadeZone> zones(3);
  zones[0].kind = 5;
  zones[1].kind = 2;
  zones[2].kind = 9;
  std::vector<ArcadeZoneLink> links(2);
  links[0].first = 0;
  links[0].last = 1;
  links[1].first = 0;
  links[1].last = 2;
  ArcadeJourney journey;
  journey.build(zones, links);
  return journey;
}

void defeated_world_runs_full_cycle() {
  World world;
  world.spawn_demo({}, 123);
  for (int i = 1; i < static_cast<int>(world.ships().size()); ++i) {
    world.kill_ship(i);
  }
  world.step();
  check(world.phase() == ArcadePhase::kVictory, "world reaches victory");

  ArcadeJourney journey = make_journey();
  ArcadeSession session(world);
  session.set_journey(journey);
  session.set_current_space(0);

  session.tick();
  check(session.phase() == ArcadeSession::Phase::kZoomOut,
        "victory starts zoom out");
  check(session.exit_reason() == ExitReason::kVictoryExit,
        "exit reason carried");

  int guard = 0;
  while (session.phase() == ArcadeSession::Phase::kZoomOut && guard < 5000) {
    session.tick();
    ++guard;
  }
  check(session.phase() == ArcadeSession::Phase::kMapTravel,
        "zoom out reaches map travel");

  session.tick();
  check(session.phase() == ArcadeSession::Phase::kZoomIn, "travel zoom in");
  check(session.current_space() == 1, "journey advances to next space");

  guard = 0;
  bool started = false;
  while (guard < 5000) {
    session.tick();
    if (session.battle_started()) {
      started = true;
      break;
    }
    ++guard;
  }
  check(started && session.phase() == ArcadeSession::Phase::kBattle,
        "zoom in starts a fresh battle");
  check(session.camera_distance() == 2300.0, "camera back to near distance");
}

void respawn_resets_the_battle() {
  World world;
  world.spawn_demo({}, 5);
  world.kill_ship(1);
  world.step();
  world.respawn(9u);
  check(world.phase() == ArcadePhase::kBattle, "respawn returns to battle");
  check(world.tick() == 0, "respawn resets the tick");
  check(!world.ships().empty() && world.ships()[0].alive,
        "respawn rebuilds the ships");
  check(world.exit_reason() == ExitReason::kNone, "respawn clears the exit");
}

void active_battle_does_not_transition() {
  World world;
  world.spawn_demo({}, 7);
  ArcadeSession session(world);
  session.tick();
  check(session.phase() == ArcadeSession::Phase::kBattle, "battle stays");
}

} // namespace

int main() {
  defeated_world_runs_full_cycle();
  respawn_resets_the_battle();
  active_battle_does_not_transition();
  if (failures == 0) {
    std::puts("session_tests: all checks passed");
    return 0;
  }
  return 1;
}
