#pragma once

#include <cstdint>
#include <vector>

namespace srhd::game::combat_schedule {

constexpr int k_kling_ship_type = 0;
constexpr int k_shot_type_torpedo = 5;
constexpr int k_shot_type_rocket = 7;
constexpr double k_weapon_block_threshold = 0.01;

struct MovementStepConfig {
  int step_count = 50;
  int shot_end_margin = 1;
  double step_scale = 1.0 / 50.0;
};

MovementStepConfig movement_step_config(bool player_star) noexcept;

enum class CombatTargetKind : int {
  none = 0,
  item = 1,
  asteroid = 2,
  missile = 3,
  ship_in_normal_space = 4,
  ship_other = 5
};

enum class CombatEventKind : int { direct = 0, missile = 1 };

struct CombatShip {
  int id = 0;
  int attack_multiplier = 1;
  int type_id = 1;
  bool outside_star_space = false;
  bool is_player = false;
  bool health_effect_10_active = false;
};

struct CombatWeapon {
  int id = 0;
  int ship_id = 0;
  CombatTargetKind target_kind = CombatTargetKind::none;
  double shot_delay_factor = 0.0;
  int attack_count = 1;
  int shot_type = 0;
};

struct CombatEvent {
  int step_index = 0;
  int ship_id = 0;
  int weapon_id = 0;
  int attack_index = 0;
  CombatEventKind kind = CombatEventKind::direct;
};

struct WeaponWear {
  int ship_id = 0;
  int weapon_id = 0;
  double amount = 0.0;
};

struct CombatScheduleResult {
  std::vector<CombatEvent> events;
  std::vector<WeaponWear> wear;
  std::uint32_t seed = 0;
};

bool is_missile_shot_type(int shot_type) noexcept;

int shot_end_step(const MovementStepConfig& config,
                  double shot_delay_factor) noexcept;

struct WeaponBlockRoll {
  bool blocked = false;
  bool reduce_strength = false;
};

WeaponBlockRoll weapon_block_roll(double block_strength,
                                  std::uint32_t& seed) noexcept;

CombatScheduleResult build_combat_events(const std::vector<CombatShip>& ships,
                                         const std::vector<CombatWeapon>& weapons,
                                         const MovementStepConfig& config,
                                         std::uint32_t seed);

} // namespace srhd::game::combat_schedule
