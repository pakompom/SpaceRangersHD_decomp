#include "srhd/game/combat/weapon_damage.hpp"

#include "srhd/core/rng.hpp"

#include <algorithm>
#include <cmath>

namespace srhd::game::combat {

double remap_clamped(double value, double in_min, double in_max,
                     double out_min, double out_max) noexcept {
  if (!(value > in_min)) return out_min;
  if (!(value < in_max)) return out_max;
  return ((value - in_min) / (in_max - in_min)) * (out_max - out_min) + out_min;
}

int round_half_even(double value) noexcept {
  const double lower = std::floor(value);
  const double fraction = value - lower;
  const int rounded = static_cast<int>(lower);
  if (fraction > 0.5) return rounded + 1;
  if (fraction < 0.5) return rounded;
  return rounded % 2 == 0 ? rounded : rounded + 1;
}

int next_combat_random_int_range(int bound_a, int bound_b,
                                 std::uint32_t& seed) noexcept {
  const std::uint32_t old_seed = seed;
  std::uint32_t advanced =
      srhd::core::step_random_seed(old_seed) + old_seed / 7981u;
  if (advanced == old_seed) {
    advanced = advanced * 7281u + 517u + advanced / 7181u;
  }
  seed = advanced;
  return srhd::core::seeded_random_int_range(bound_a, bound_b, advanced);
}

float next_combat_unit_float(std::uint32_t& seed) noexcept {
  const std::uint32_t old_seed = seed;
  std::uint32_t advanced = old_seed * 7981u + 5671u;
  if (advanced == old_seed) advanced = advanced * 5331u + 3417u;
  seed = advanced;
  return static_cast<float>(srhd::core::seeded_random_int_range(
             0, 10011000, advanced)) /
         10011001.0f;
}

WeaponDamageResult compute_weapon_damage(const WeaponDamageInput& input,
                                         std::uint32_t& random_state) {
  WeaponDamageResult result;
  std::uint32_t flags = input.flags;
  double adjusted_damage = 0.0;

  if (input.fixed_damage > 0 &&
      !has_damage_flag(flags, DamageFlag::kUndefendable)) {
    adjusted_damage = static_cast<double>(input.fixed_damage);
    set_damage_flag(flags, DamageFlag::kUndefendable);
  } else {
    const int skill_difference =
        input.attacker_accuracy_skill - input.target_maneuverability_skill;
    const double damage_step =
        static_cast<double>(input.max_damage - input.min_damage) / 12.0;
    const int spread = round_half_even(
        (6 - std::abs(skill_difference)) * damage_step);
    int rolled = round_half_even(remap_clamped(
        skill_difference, -6, 6, input.min_damage, input.max_damage));
    rolled = next_combat_random_int_range(
        std::max(input.min_damage, rolled - spread),
        std::min(input.max_damage, rolled + spread), random_state);
    rolled = round_half_even(rolled * input.damage_scale);
    result.rolled_damage = rolled;

    if (has_damage_flag(flags, DamageFlag::kUndefendable)) {
      adjusted_damage = rolled;
    } else {
      const double defense = input.impulse_shields_enabled
                                 ? input.defense_damage_factor * 0.5 + 0.5
                                 : input.defense_damage_factor;
      adjusted_damage = defense * rolled - input.effective_armor;
    }
  }

  if (input.has_def_generator && input.def_to_energy_count > 0 &&
      has_damage_flag(input.flags, DamageFlag::kEnergy)) {
    const double upper =
        input.def_to_energy_upper_factor +
        (input.def_to_energy_boosted ? input.def_to_energy_upper_boost : 0.0f);
    const double minimum =
        input.def_to_energy_minimum_factor +
        (input.def_to_energy_boosted ? input.def_to_energy_minimum_boost
                                     : 0.0f);
    const double factor =
        1.0 + (remap_clamped(input.energy_weapon_count, 1, 5, upper, minimum) -
               1.0) *
                  input.def_to_energy_count;
    adjusted_damage *= factor;
  }

  if (has_damage_flag(input.flags, DamageFlag::kEnergy)) {
    for (int i = 0; i < input.energy_pulse_count; ++i) {
      if (next_combat_unit_float(random_state) < input.energy_pulse_chance) {
        adjusted_damage *= input.energy_pulse_factor +
                           (input.energy_pulse_boosted
                                ? input.energy_pulse_boost_factor
                                : 0.0f);
      }
    }
  }

  if (input.decelerate_artefact_count > 0 &&
      has_damage_flag(input.flags, DamageFlag::kSplinter)) {
    set_damage_flag(flags, DamageFlag::kDecelerateA);
    if (input.decelerate_boosted || input.decelerate_artefact_count > 1) {
      set_damage_flag(flags, DamageFlag::kDecelerateAEx);
    }
  }

  if (has_damage_flag(input.flags, DamageFlag::kSplinter)) {
    for (int i = 0; i < input.splinter_artefact_count; ++i) {
      adjusted_damage *= input.splinter_factor +
                         (input.splinter_boosted ? input.splinter_boost_factor
                                                 : 0.0f);
    }
  }

  double damage_value =
      static_cast<double>(round_half_even(adjusted_damage)) *
      input.fragility_factor;
  if (input.defender_bw_buff > 0.01f) {
    damage_value /= 1.0 + input.defender_bw_buff * 0.01;
  }
  if (input.attacker_bw_buff > 0.01f) {
    damage_value *= 1.0 + input.attacker_bw_buff * 0.01;
  }
  const int final_damage = round_half_even(damage_value);

  if (input.impulse_shields_enabled &&
      !has_damage_flag(flags, DamageFlag::kUndefendable) &&
      next_combat_random_int_range(0, 100, random_state) >
          input.defense_damage_factor * 100.0) {
    result.damage = -final_damage;
    result.impulse_shield_dodge = true;
  } else if (final_damage > 0) {
    result.damage = final_damage;
  }
  result.flags = flags;
  return result;
}

ShockDamageResult compute_shock_damage(const CombatStatusEffects& effects,
                                       int hull_points) {
  ShockDamageResult result;
  result.damage =
      round_half_even(effects.get_strength(CombatStatusEffectType::kShock));
  result.resulting_hull_points = hull_points - result.damage;
  if (has_damage_flag(result.flags, DamageFlag::kNonLethal) &&
      result.resulting_hull_points < 1) {
    result.resulting_hull_points = 1;
  }
  return result;
}

} // namespace srhd::game::combat
