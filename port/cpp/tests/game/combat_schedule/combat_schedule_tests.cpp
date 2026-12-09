#include "srhd/game/combat_schedule/combat_schedule.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace srhd::game::combat_schedule;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void check_close(double actual, double expected,
                 const std::string& description) {
  check(std::fabs(actual - expected) < 1e-9, description);
}

CombatWeapon weapon(int id, double delay, int attack_count = 1,
                    int shot_type = 0,
                    CombatTargetKind target = CombatTargetKind::ship_in_normal_space) {
  CombatWeapon result;
  result.id = id;
  result.ship_id = 0;
  result.target_kind = target;
  result.shot_delay_factor = delay;
  result.attack_count = attack_count;
  result.shot_type = shot_type;
  return result;
}

void test_movement_step_config() {
  const MovementStepConfig player = movement_step_config(true);
  check(player.step_count == 200, "player star has 200 steps");
  check(player.shot_end_margin == 30, "player star has margin 30");
  check_close(player.step_scale, 1.0 / 200.0, "player step scale reciprocal");

  const MovementStepConfig other = movement_step_config(false);
  check(other.step_count == 50, "other star has 50 steps");
  check(other.shot_end_margin == 1, "other star has margin 1");
  check_close(other.step_scale, 1.0 / 50.0, "other step scale reciprocal");
}

void test_shot_end_step() {
  const MovementStepConfig player = movement_step_config(true);
  check(shot_end_step(player, 0.5) == 85, "player Round(0.5 * 170) = 85");
  check(shot_end_step(player, 0.25) == 42, "player Round(42.5) = 42");
  check(shot_end_step(player, 0.15) == 26, "player Round(25.5) = 26");
  check(shot_end_step(player, 1.0) == 170, "player max delay step is 170");

  const MovementStepConfig other = movement_step_config(false);
  check(shot_end_step(other, 0.5) == 24, "other Round(24.5) = 24");
  check(shot_end_step(other, 1.0) == 49, "other max delay step is 49");
  check(shot_end_step(other, 0.0) == 0, "zero delay step is 0");
}

void test_duplicates_and_gates() {
  const MovementStepConfig config = movement_step_config(false);
  const std::vector<CombatShip> ships{CombatShip{}};
  const CombatScheduleResult direct = build_combat_events(
      ships, {weapon(1, 0.4, 3)}, config, 10);
  check(direct.events.size() == 3, "attack_count 3 gives three events");

  const CombatScheduleResult missile = build_combat_events(
      ships, {weapon(2, 0.4, 3, 6)}, config, 10);
  check(missile.events.size() == 1, "missile shot type gets no duplicates");
  check(missile.events.front().kind == CombatEventKind::missile,
        "torpedo..rocket event kind is missile");
  check(direct.events.front().kind == CombatEventKind::direct,
        "other shot types are direct");

  check(!is_missile_shot_type(4) && is_missile_shot_type(5) &&
            is_missile_shot_type(6) && is_missile_shot_type(7) &&
            !is_missile_shot_type(8),
        "missile shot type gate covers 5..7");

  const CombatScheduleResult no_target = build_combat_events(
      ships, {weapon(3, 0.4, 1, 0, CombatTargetKind::none)}, config, 10);
  const CombatScheduleResult far_ship = build_combat_events(
      ships, {weapon(4, 0.4, 1, 0, CombatTargetKind::ship_other)}, config, 10);
  check(no_target.events.empty(), "weapon without target is skipped");
  check(far_ship.events.empty(), "ship outside normal space is skipped");

  CombatShip outside = ships.front();
  outside.outside_star_space = true;
  const CombatScheduleResult outside_result =
      build_combat_events({outside}, {weapon(5, 0.4)}, config, 10);
  check(outside_result.events.empty(), "ship outside star space is skipped");
}

void test_sorted_order() {
  const MovementStepConfig config = movement_step_config(false);
  const std::vector<CombatShip> ships{CombatShip{}};
  const CombatScheduleResult result = build_combat_events(
      ships, {weapon(1, 1.0, 3), weapon(2, 0.0, 2)}, config, 10);

  check(result.events.size() == 5, "both weapons produce five events");
  check(result.events[0].step_index == 0, "late insertion moves to front");
  check(result.events[3].step_index == 49 && result.events[4].step_index == 49,
        "first weapon stays at its step");

  bool sorted = true;
  for (std::size_t i = 1; i < result.events.size(); ++i) {
    if (result.events[i].step_index < result.events[i - 1].step_index)
      sorted = false;
  }
  check(sorted, "combat events stay sorted by step index");
  check(result.events[0].attack_index == 2 &&
            result.events[1].attack_index == 1,
        "inserted duplicates precede their primary event");

  const CombatScheduleResult appended = build_combat_events(
      ships, {weapon(1, 0.0, 3)}, config, 10);
  check(appended.events[0].attack_index == 1 &&
            appended.events[2].attack_index == 3,
        "appended duplicates follow their primary event");
}

void test_wear_and_determinism() {
  const MovementStepConfig config = movement_step_config(false);
  const std::vector<CombatShip> ships{CombatShip{}};
  const std::vector<CombatWeapon> weapons{weapon(1, 0.4, 2)};

  const CombatScheduleResult first =
      build_combat_events(ships, weapons, config, 7);
  const CombatScheduleResult second =
      build_combat_events(ships, weapons, config, 7);
  const CombatScheduleResult changed =
      build_combat_events(ships, weapons, config, 8);

  check(first.events.size() == second.events.size() &&
            first.wear.size() == second.wear.size(),
        "same seed gives same event and wear counts");
  bool identical = first.seed == second.seed &&
                   first.wear.size() == second.wear.size();
  for (std::size_t i = 0; i < first.events.size(); ++i) {
    const CombatEvent& a = first.events[i];
    const CombatEvent& b = second.events[i];
    if (a.step_index != b.step_index || a.ship_id != b.ship_id ||
        a.weapon_id != b.weapon_id || a.attack_index != b.attack_index ||
        a.kind != b.kind)
      identical = false;
  }
  for (std::size_t i = 0; i < first.wear.size(); ++i) {
    if (first.wear[i].amount != second.wear[i].amount) identical = false;
  }
  check(identical, "same seed gives identical schedule");
  check(first.seed != 7u && changed.seed != first.seed,
        "wear advances the seed and depends on its value");

  const std::uint32_t advanced = 7u * 7981u + 5671u;
  const double base = static_cast<double>(advanced % 10011001u) / 10011001.0;
  check_close(first.wear.front().amount, base * 2.0,
              "weapon wear uses seeded unit float times two");
  check(first.wear.size() == 1, "wear is applied once per weapon per round");

  CombatShip player = ships.front();
  player.is_player = true;
  player.health_effect_10_active = true;
  const CombatScheduleResult boosted =
      build_combat_events({player}, weapons, config, 7);
  check_close(boosted.wear.front().amount, base * 6.0,
              "player health effect triples wear");

  CombatShip kling = ships.front();
  kling.type_id = k_kling_ship_type;
  const CombatScheduleResult kling_result =
      build_combat_events({kling}, weapons, config, 7);
  check(kling_result.wear.empty(), "Kling ships skip weapon wear");

  CombatShip two_rounds = ships.front();
  two_rounds.attack_multiplier = 2;
  const CombatScheduleResult repeated =
      build_combat_events({two_rounds}, weapons, config, 7);
  check(repeated.wear.size() == 2 && repeated.events.size() == 4,
        "attack multiplier repeats events and wear");
}

void test_weapon_block_roll() {
  std::uint32_t seed = 1;
  const WeaponBlockRoll inactive = weapon_block_roll(0.01, seed);
  check(!inactive.blocked && !inactive.reduce_strength && seed == 1u,
        "strength at threshold does not roll or advance seed");

  const WeaponBlockRoll blocked = weapon_block_roll(0.5, seed);
  check(blocked.blocked && blocked.reduce_strength,
        "strong block below unit roll blocks the attack");
  check(seed == 13652u, "block roll advances seed by NextRandomUnitFloat rule");

  seed = 1000;
  const WeaponBlockRoll missed = weapon_block_roll(0.02, seed);
  check(!missed.blocked && missed.reduce_strength && seed == 7986671u,
        "unsuccessful block still consumes strength and RNG");
}

} // namespace

int main() {
  test_movement_step_config();
  test_shot_end_step();
  test_duplicates_and_gates();
  test_sorted_order();
  test_wear_and_determinism();
  test_weapon_block_roll();
  if (failures == 0) std::printf("combat_schedule_tests: OK\n");
  return failures == 0 ? 0 : 1;
}
