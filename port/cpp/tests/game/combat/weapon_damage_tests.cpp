#include "srhd/game/combat/weapon_damage.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

using namespace srhd::game::combat;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void check_close(double actual, double expected,
                 const std::string& description) {
  check(std::fabs(actual - expected) < 1e-6, description);
}

WeaponDamageInput basic_input() {
  WeaponDamageInput input;
  input.min_damage = 0;
  input.max_damage = 100;
  input.attacker_accuracy_skill = 6;
  input.target_maneuverability_skill = 0;
  return input;
}

void test_helpers() {
  check(round_half_even(0.5) == 0, "Round(0.5) banker's rounding");
  check(round_half_even(1.5) == 2, "Round(1.5) banker's rounding");
  check(round_half_even(2.5) == 2, "Round(2.5) banker's rounding");
  check(round_half_even(-1.5) == -2, "Round(-1.5) banker's rounding");
  check(round_half_even(3.2) == 3, "Round(3.2)");

  check_close(remap_clamped(-10, -6, 6, 0, 100), 0.0,
              "RemapClamped lower clamp");
  check_close(remap_clamped(10, -6, 6, 0, 100), 100.0,
              "RemapClamped upper clamp");
  check_close(remap_clamped(0, -6, 6, 0, 100), 50.0,
              "RemapClamped midpoint");

  std::uint32_t seed = 2;
  check(next_combat_random_int_range(30, 70, seed) == 36,
        "NextRandomIntRange exact roll");
  check(seed == 16529u, "NextRandomIntRange advances seed by aMyFunction rule");

  seed = 1000000000u;
  next_combat_random_int_range(0, 1, seed);
  const std::uint32_t expected =
      1000000000u * 7981u + 567u + 1000000000u / 7981u;
  check(seed == expected, "NextRandomIntRange Seed div 7981 term");
}

void test_roll_bounds() {
  std::uint32_t seed = 1;
  WeaponDamageInput input = basic_input();
  input.attacker_accuracy_skill = 0;
  input.target_maneuverability_skill = 6;
  check(compute_weapon_damage(input, seed).damage == 0,
        "min skill difference rolls minimum damage");

  seed = 1;
  input = basic_input();
  check(compute_weapon_damage(input, seed).damage == 100,
        "max skill difference rolls maximum damage");
}

void test_exact_roll() {
  WeaponDamageInput input = basic_input();
  input.min_damage = 10;
  input.max_damage = 70;
  input.attacker_accuracy_skill = 3;
  input.target_maneuverability_skill = 1;

  std::uint32_t seed = 2;
  const WeaponDamageResult result = compute_weapon_damage(input, seed);
  check(result.rolled_damage == 36, "roll 36 for skill difference 2, seed 2");
  check(result.damage == 36, "exact damage for skill difference 2, seed 2");
  check(seed == 16529u, "one damage roll per weapon hit");

  seed = 1;
  check(compute_weapon_damage(input, seed).damage == 50,
        "same roll with seed 1 gives 50");
}

void test_defense_and_armor() {
  std::uint32_t seed = 2;
  WeaponDamageInput input = basic_input();
  input.defense_damage_factor = 0.8;
  input.effective_armor = 10;
  check(compute_weapon_damage(input, seed).damage == 70,
        "defense factor 0.8 and armor 10");

  seed = 2;
  input.impulse_shields_enabled = true;
  input.defense_damage_factor = 1.0;
  check(compute_weapon_damage(input, seed).damage == 90,
        "impulse shields use (defense * 0.5 + 0.5)");

  seed = 2;
  input.defense_damage_factor = 0.2;
  const WeaponDamageResult dodged = compute_weapon_damage(input, seed);
  check(dodged.impulse_shield_dodge, "impulse shield dodge flag");
  check(dodged.damage == -50, "dodge returns negative adjusted damage");

  seed = 2;
  input = basic_input();
  input.fixed_damage = 25;
  input.damage_scale = 2.0f;
  const WeaponDamageResult fixed = compute_weapon_damage(input, seed);
  check(fixed.damage == 25, "fixed damage bypasses scale and roll");
  check(has_damage_flag(fixed.flags, DamageFlag::kUndefendable),
        "fixed damage is undefendable");
  check(seed == 2u, "fixed damage consumes no random roll");
}

void test_fragility_and_buffs() {
  std::uint32_t seed = 2;
  WeaponDamageInput input = basic_input();
  input.fragility_factor = 1.5f;
  check(compute_weapon_damage(input, seed).damage == 150,
        "fragility multiplier");

  seed = 2;
  input.defender_bw_buff = 100.0f;
  check(compute_weapon_damage(input, seed).damage == 75,
        "defender BW buff divides by 1 + strength * 0.01");

  seed = 2;
  input.attacker_bw_buff = 100.0f;
  check(compute_weapon_damage(input, seed).damage == 150,
        "attacker BW buff multiplies by 1 + strength * 0.01");

  seed = 2;
  input.defender_bw_buff = 0.01f;
  input.attacker_bw_buff = 0.01f;
  check(compute_weapon_damage(input, seed).damage == 150,
        "buffs at or below 0.01 are ignored");
}

void test_artefact_multipliers() {
  std::uint32_t seed = 2;
  WeaponDamageInput input = basic_input();
  input.flags = damage_flag_bit(DamageFlag::kEnergy);
  input.has_def_generator = true;
  input.def_to_energy_count = 2;
  input.def_to_energy_upper_factor = 1.5f;
  input.def_to_energy_minimum_factor = 0.5f;
  input.energy_weapon_count = 1;
  check(compute_weapon_damage(input, seed).damage == 200,
        "DefToEnergy artefact factor 2x");

  seed = 2;
  input = basic_input();
  input.flags = damage_flag_bit(DamageFlag::kEnergy);
  input.energy_pulse_count = 1;
  input.energy_pulse_chance = 0.0f;
  input.energy_pulse_factor = 1.5f;
  check(compute_weapon_damage(input, seed).damage == 100,
        "energy pulse chance not met");

  seed = 2;
  input.energy_pulse_chance = 1.0f;
  check(compute_weapon_damage(input, seed).damage == 150,
        "energy pulse multiplier applied");

  seed = 2;
  input = basic_input();
  input.flags = damage_flag_bit(DamageFlag::kSplinter);
  input.decelerate_artefact_count = 2;
  input.splinter_artefact_count = 1;
  input.splinter_factor = 1.2f;
  const WeaponDamageResult splinter = compute_weapon_damage(input, seed);
  check(splinter.damage == 120, "splinter artefact multiplier");
  check(has_damage_flag(splinter.flags, DamageFlag::kDecelerateA),
        "decelerate flag added");
  check(has_damage_flag(splinter.flags, DamageFlag::kDecelerateAEx),
        "multiple decelerate artefacts add Ex flag");
}

void test_shock_damage() {
  StatusHullContext hull;
  hull.hull_weight = 750.0f;
  hull.hull_base_size = 500.0f;
  hull.equipment_size_factor = 1.5f;
  CombatStatusEffects effects;
  effects.add_status(CombatStatusEffectType::kShock, 3.2f, 0, hull);
  const ShockDamageResult result = compute_shock_damage(effects, 2);
  check(result.damage == 3, "shock damage is Round(status strength)");
  check(result.resulting_hull_points == 1,
        "non-lethal shock clamps hull points to 1");
  check(result.flags == shock_damage_flags(), "shock flags energy + non-lethal");

  const ShockDamageResult survive = compute_shock_damage(effects, 10);
  check(survive.resulting_hull_points == 7,
        "non-lethal clamp only applies below one hull point");

  CombatStatusEffects empty;
  const ShockDamageResult none = compute_shock_damage(empty, 5);
  check(none.damage == 0, "no shock status means no damage");
  check(none.resulting_hull_points == 5, "no shock status leaves hull as is");
}

} // namespace

int main() {
  test_helpers();
  test_roll_bounds();
  test_exact_roll();
  test_defense_and_armor();
  test_fragility_and_buffs();
  test_artefact_multipliers();
  test_shock_damage();
  if (failures == 0) std::printf("weapon_damage_tests: OK\n");
  return failures == 0 ? 0 : 1;
}
