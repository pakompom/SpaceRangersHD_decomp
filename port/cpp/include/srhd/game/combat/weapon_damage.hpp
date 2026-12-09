#pragma once

#include "srhd/game/combat/combat_flags.hpp"
#include "srhd/game/combat/combat_status.hpp"

#include <cstdint>

namespace srhd::game::combat {

double remap_clamped(double value, double in_min, double in_max,
                     double out_min, double out_max) noexcept;

int round_half_even(double value) noexcept;

int next_combat_random_int_range(int bound_a, int bound_b,
                                 std::uint32_t& seed) noexcept;

float next_combat_unit_float(std::uint32_t& seed) noexcept;

struct WeaponDamageInput {
  std::uint32_t flags = 0;
  int attacker_accuracy_skill = 0;
  int target_maneuverability_skill = 0;
  int min_damage = 0;
  int max_damage = 0;
  float damage_scale = 1.0f;
  int fixed_damage = 0;
  double defense_damage_factor = 1.0;
  int effective_armor = 0;
  bool impulse_shields_enabled = false;
  float fragility_factor = 1.0f;
  float defender_bw_buff = 0.0f;
  float attacker_bw_buff = 0.0f;
  bool has_def_generator = false;
  int def_to_energy_count = 0;
  float def_to_energy_upper_factor = 0.0f;
  float def_to_energy_upper_boost = 0.0f;
  float def_to_energy_minimum_factor = 0.0f;
  float def_to_energy_minimum_boost = 0.0f;
  bool def_to_energy_boosted = false;
  int energy_weapon_count = 0;
  int energy_pulse_count = 0;
  float energy_pulse_factor = 0.0f;
  float energy_pulse_boost_factor = 0.0f;
  float energy_pulse_chance = 0.0f;
  bool energy_pulse_boosted = false;
  int decelerate_artefact_count = 0;
  bool decelerate_boosted = false;
  int splinter_artefact_count = 0;
  float splinter_factor = 0.0f;
  float splinter_boost_factor = 0.0f;
  bool splinter_boosted = false;
};

struct WeaponDamageResult {
  int damage = 0;
  int rolled_damage = 0;
  std::uint32_t flags = 0;
  bool impulse_shield_dodge = false;
};

WeaponDamageResult compute_weapon_damage(const WeaponDamageInput& input,
                                         std::uint32_t& random_state);

struct ShockDamageResult {
  int damage = 0;
  int resulting_hull_points = 0;
  std::uint32_t flags = shock_damage_flags();
};

ShockDamageResult compute_shock_damage(const CombatStatusEffects& effects,
                                       int hull_points);

} // namespace srhd::game::combat
