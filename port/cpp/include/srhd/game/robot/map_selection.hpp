#pragma once

#include "srhd/game/robot/robot_map.hpp"

#include <cstdint>
#include <vector>

namespace srhd::game::robot {

inline constexpr std::int32_t kNoPlanetBattleTurn = -1000000;
inline constexpr std::int32_t kNoPlanetBattleMap = -1;

struct PlanetBattleContext {
  bool robot_feature_enabled = true;
  bool on_planet = true;
  std::int32_t blazer_series_resolved_turn = 0;
  std::int32_t keller_series_resolved_turn = 0;
  std::int32_t terron_series_resolved_turn = 0;
  std::int32_t last_planet_battle_turn = kNoPlanetBattleTurn;
  std::int32_t current_turn = 0;
  std::vector<std::int32_t> battle_history;
  std::uint8_t planet_race = 0;
  std::uint8_t pilot_race = 0;
  std::uint8_t player_status = 0;
  std::int32_t last_liberation_rewards_turn = 0;
  std::int32_t last_dominator_presence_turn = 0;
};

std::int32_t select_planet_battle_map(
    const std::vector<RobotMapSpec>& defs, const PlanetBattleContext& context,
    std::uint32_t seed);

} // namespace srhd::game::robot
