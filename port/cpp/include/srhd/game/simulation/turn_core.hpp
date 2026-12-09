#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "srhd/game/simulation/types.hpp"

namespace srhd::game::simulation {

struct StarControl {
  Faction control_faction = Faction::kCoalition;
  std::string custom_faction;
};

int count_faction_stars(const std::vector<StarControl>& stars,
                        Faction faction) noexcept;

double coalition_to_pirate_ratio(int coalition_stars, int pirate_stars) noexcept;

struct WarBalanceInput {
  double ratio = 0.0;
  double difficulty_factor_34 = 1.0;
  std::int32_t pirate_win_type = 0;
  std::int32_t coalition_defeated_turn = 0;
  std::uint32_t seed = 0;
};

struct WarBalanceOutput {
  std::int32_t war_delta_win_coalition = 0;
  std::int32_t war_delta_win_pirates = 0;
  std::uint32_t seed = 0;
};

WarBalanceOutput apply_war_balance(const WarBalanceInput& input) noexcept;

struct TechPlanet {
  int invention_level_7 = 0;
  bool coalition_owned = false;
  bool pirate_owned = false;
};

std::uint8_t refresh_tech_level(const std::vector<TechPlanet>& planets,
                                bool special_simulation_mode) noexcept;

struct GalaxyEvent {
  std::int32_t turn = 0;
};

std::size_t prune_expired_events(const std::vector<GalaxyEvent>& events,
                                 std::int32_t current_turn) noexcept;

struct Wingman {
  std::optional<std::int32_t> leader_id;
  std::int32_t partnership_days_remaining = 0;
};

struct LeaderSkill {
  std::int32_t id = 0;
  std::int32_t leadership_level = 0;
};

struct WingmanPenaltyOutput {
  std::vector<std::int32_t> days_remaining;
  std::vector<bool> penalized;
};

WingmanPenaltyOutput apply_wingman_leadership_penalty(
    const std::vector<Wingman>& wingmen,
    const std::vector<LeaderSkill>& leaders);

} // namespace srhd::game::simulation
