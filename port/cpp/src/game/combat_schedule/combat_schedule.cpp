#include "srhd/game/combat_schedule/combat_schedule.hpp"

#include "srhd/core/rng.hpp"

#include <cmath>
#include <cstddef>

namespace srhd::game::combat_schedule {
namespace {

int round_half_even(double value) noexcept {
  const double lower = std::floor(value);
  const double fraction = value - lower;
  const int rounded = static_cast<int>(lower);
  if (fraction > 0.5) return rounded + 1;
  if (fraction < 0.5) return rounded;
  return rounded % 2 == 0 ? rounded : rounded + 1;
}

double next_unit_float(std::uint32_t& seed) noexcept {
  const std::uint32_t old_seed = seed;
  std::uint32_t advanced = old_seed * 7981u + 5671u;
  if (advanced == old_seed) advanced = advanced * 5331u + 3417u;
  seed = advanced;
  return static_cast<double>(srhd::core::seeded_random_int_range(
              0, 10011000, advanced)) /
         10011001.0;
}

bool has_valid_target(CombatTargetKind kind) noexcept {
  return kind != CombatTargetKind::none &&
         kind != CombatTargetKind::ship_other;
}

void queue_group(std::vector<CombatEvent>& events, std::size_t position,
                 const CombatEvent& primary, int attack_count) {
  const auto insert_at = [&events, position](const CombatEvent& event) {
    events.insert(events.begin() + static_cast<std::ptrdiff_t>(position), event);
  };
  const auto append = [&events](const CombatEvent& event) {
    events.push_back(event);
  };

  if (position >= events.size()) {
    append(primary);
    for (int index = 2; index <= attack_count; ++index) {
      CombatEvent extra = primary;
      extra.attack_index = index;
      append(extra);
    }
    return;
  }

  insert_at(primary);
  for (int index = 2; index <= attack_count; ++index) {
    CombatEvent extra = primary;
    extra.attack_index = index;
    insert_at(extra);
  }
}

} // namespace

MovementStepConfig movement_step_config(bool player_star) noexcept {
  MovementStepConfig config;
  if (player_star) {
    config.step_count = 200;
    config.shot_end_margin = 30;
    config.step_scale = 1.0 / 200.0;
  } else {
    config.step_count = 50;
    config.shot_end_margin = 1;
    config.step_scale = 1.0 / 50.0;
  }
  return config;
}

bool is_missile_shot_type(int shot_type) noexcept {
  return shot_type >= k_shot_type_torpedo && shot_type <= k_shot_type_rocket;
}

int shot_end_step(const MovementStepConfig& config,
                  double shot_delay_factor) noexcept {
  return round_half_even(shot_delay_factor *
                         static_cast<double>(config.step_count -
                                             config.shot_end_margin));
}

WeaponBlockRoll weapon_block_roll(double block_strength,
                                  std::uint32_t& seed) noexcept {
  WeaponBlockRoll result;
  if (!(block_strength > k_weapon_block_threshold)) return result;
  result.reduce_strength = true;
  result.blocked = next_unit_float(seed) < block_strength;
  return result;
}

CombatScheduleResult build_combat_events(const std::vector<CombatShip>& ships,
                                         const std::vector<CombatWeapon>& weapons,
                                         const MovementStepConfig& config,
                                         std::uint32_t seed) {
  CombatScheduleResult result;
  result.seed = seed;

  for (const CombatShip& ship : ships) {
    if (ship.outside_star_space || ship.attack_multiplier <= 0) continue;
    for (int round = 0; round < ship.attack_multiplier; ++round) {
      for (const CombatWeapon& weapon : weapons) {
        if (weapon.ship_id != ship.id || !has_valid_target(weapon.target_kind))
          continue;

        CombatEvent primary;
        primary.step_index = shot_end_step(config, weapon.shot_delay_factor);
        primary.ship_id = ship.id;
        primary.weapon_id = weapon.id;
        primary.attack_index = 1;
        primary.kind = is_missile_shot_type(weapon.shot_type)
                           ? CombatEventKind::missile
                           : CombatEventKind::direct;

        std::size_t position = 0;
        while (position < result.events.size() &&
               result.events[position].step_index <= primary.step_index) {
          ++position;
        }

        const int attack_count =
            is_missile_shot_type(weapon.shot_type) ? 1 : weapon.attack_count;
        queue_group(result.events, position, primary, attack_count);

        if (ship.type_id != k_kling_ship_type) {
          const double multiplier =
              ship.is_player && ship.health_effect_10_active ? 3.0 : 1.0;
          WeaponWear wear;
          wear.ship_id = ship.id;
          wear.weapon_id = weapon.id;
          wear.amount = next_unit_float(result.seed) * 2.0 * multiplier;
          result.wear.push_back(wear);
        }
      }
    }
  }

  return result;
}

} // namespace srhd::game::combat_schedule
