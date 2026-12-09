#include "srhd/game/robot/map_selection.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace srhd::game::robot;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

RobotMapSpec make_spec(std::int32_t id) {
  RobotMapSpec spec;
  spec.id = id;
  spec.group = 0;
  spec.reiteration = 2;
  return spec;
}

PlanetBattleContext make_context() {
  PlanetBattleContext context;
  context.current_turn = 100;
  context.last_dominator_presence_turn = 0;
  return context;
}

void test_determinism() {
  const std::vector<RobotMapSpec> defs = {make_spec(1), make_spec(2)};
  const auto context = make_context();
  const auto first = select_planet_battle_map(defs, context, 0);
  check(first == 1, "seed 0 selects first candidate");
  check(select_planet_battle_map(defs, context, 1) == 2,
        "seed 1 selects second candidate");
  check(select_planet_battle_map(defs, context, 0) == first,
        "same seed is deterministic");
  check(select_planet_battle_map(defs, context, 2) == first,
        "seed modulo candidate count");
}

void test_gates() {
  const std::vector<RobotMapSpec> defs = {make_spec(1)};
  auto context = make_context();
  check(select_planet_battle_map({}, context, 0) == kNoPlanetBattleMap,
        "no definitions");
  context.robot_feature_enabled = false;
  check(select_planet_battle_map(defs, context, 0) == kNoPlanetBattleMap,
        "robot feature disabled");
  context = make_context();
  context.on_planet = false;
  check(select_planet_battle_map(defs, context, 0) == kNoPlanetBattleMap,
        "not on planet");
  context = make_context();
  context.blazer_series_resolved_turn = 1;
  context.keller_series_resolved_turn = 1;
  context.terron_series_resolved_turn = 1;
  check(select_planet_battle_map(defs, context, 0) == kNoPlanetBattleMap,
        "all series resolved");
  context = make_context();
  context.last_planet_battle_turn = context.current_turn;
  check(select_planet_battle_map(defs, context, 0) == kNoPlanetBattleMap,
        "battle cooldown not elapsed");
  context.last_planet_battle_turn = kNoPlanetBattleTurn;
  check(select_planet_battle_map(defs, context, 0) == 1,
        "no previous battle allows selection");
}

void test_masks() {
  auto spec = make_spec(1);
  spec.planet_race = kRacePeople;
  spec.player_race = kRaceFei;
  spec.player_status = kStatusTrader;
  const std::vector<RobotMapSpec> defs = {spec};
  auto context = make_context();
  context.planet_race = kRacePeleng;
  check(select_planet_battle_map(defs, context, 0) == kNoPlanetBattleMap,
        "planet race mismatch");
  context.planet_race = kRacePeople;
  context.pilot_race = kRaceGaal;
  check(select_planet_battle_map(defs, context, 0) == kNoPlanetBattleMap,
        "player race mismatch");
  context.pilot_race = kRaceFei;
  context.player_status = kStatusPirate;
  check(select_planet_battle_map(defs, context, 0) == kNoPlanetBattleMap,
        "player status mismatch");
  context.player_status = kStatusTrader;
  check(select_planet_battle_map(defs, context, 0) == 1,
        "matching masks allow selection");
}

void test_wins_and_reiteration() {
  auto spec = make_spec(1);
  spec.min_wins = 2;
  spec.max_wins = 2;
  const std::vector<RobotMapSpec> defs = {spec};
  auto context = make_context();
  check(select_planet_battle_map(defs, context, 0) == kNoPlanetBattleMap,
        "wins-bound map excluded without history");
  context.battle_history = {99};
  check(select_planet_battle_map(defs, context, 0) == kNoPlanetBattleMap,
        "wins-bound map excluded with too few wins");
  context.battle_history = {99, 99};
  check(select_planet_battle_map(defs, context, 0) == 1,
        "wins-bound map allowed at exact win count");

  spec.min_wins = 0;
  spec.max_wins = 0;
  spec.reiteration = 2;
  context.battle_history = {1};
  check(select_planet_battle_map({spec}, context, 0) == 1,
        "play count below reiteration allowed");
  spec.reiteration = 1;
  check(select_planet_battle_map({spec}, context, 0) == kNoPlanetBattleMap,
        "play count at reiteration excluded");
}

void test_liberation_window() {
  auto spec = make_spec(1);
  spec.after_liberation = true;
  const std::vector<RobotMapSpec> defs = {spec};
  auto context = make_context();
  context.battle_history = {99};
  context.last_liberation_rewards_turn = 70;
  context.last_dominator_presence_turn = 80;
  check(select_planet_battle_map(defs, context, 0) == 1,
        "liberation window allows selection");
  context.last_liberation_rewards_turn = 50;
  context.last_dominator_presence_turn = 40;
  check(select_planet_battle_map(defs, context, 0) == kNoPlanetBattleMap,
        "rewards turn after dominator presence excluded");
  context.last_liberation_rewards_turn = 50;
  context.last_dominator_presence_turn = 70;
  check(select_planet_battle_map(defs, context, 0) == kNoPlanetBattleMap,
        "liberation older than 40 turns excluded");

  spec.after_liberation = false;
  context.last_dominator_presence_turn = 80;
  check(select_planet_battle_map({spec}, context, 0) == kNoPlanetBattleMap,
        "dominator presence window of 30..120 starts at 30");
  context.last_dominator_presence_turn = 0;
  check(select_planet_battle_map({spec}, context, 0) == 1,
        "dominator presence 100 turns ago allowed");
  context.last_dominator_presence_turn = -21;
  check(select_planet_battle_map({spec}, context, 0) == kNoPlanetBattleMap,
        "dominator presence older than 120 turns excluded");
}

void test_special_maps_and_play_count() {
  auto terron = make_spec(1);
  terron.terron = true;
  auto demo = make_spec(2);
  demo.demo = true;
  const auto context = make_context();
  check(select_planet_battle_map({terron}, context, 0) == kNoPlanetBattleMap,
        "terron map excluded");
  check(select_planet_battle_map({demo}, context, 0) == kNoPlanetBattleMap,
        "demo map excluded");

  auto played = make_spec(1);
  auto unplayed = make_spec(2);
  auto with_history = context;
  with_history.battle_history = {1};
  check(select_planet_battle_map({played, unplayed}, with_history, 0) == 2,
        "least-played candidate wins regardless of seed");
  check(select_planet_battle_map({played, unplayed}, with_history, 1) == 2,
        "least-played candidate wins for every seed");
}

} // namespace

int main() {
  test_determinism();
  test_gates();
  test_masks();
  test_wins_and_reiteration();
  test_liberation_window();
  test_special_maps_and_play_count();
  return failures == 0 ? 0 : 1;
}
