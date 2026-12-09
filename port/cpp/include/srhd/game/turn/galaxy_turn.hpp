#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "srhd/game/simulation/turn_core.hpp"

namespace srhd::game::turn {

struct TurnStar {
  simulation::Faction control_faction = simulation::Faction::kCoalition;
  std::string custom_faction;
};

struct TurnGroup {
  std::int32_t created_turn = 0;
  std::size_t ship_count = 0;
};

struct GalaxyTurnState {
  std::int32_t current_turn = 0;
  std::uint32_t generation_seed = 0;
  std::uint32_t random_state = 0;
  std::array<std::int32_t, 3> war_delta_win{};
  std::vector<TurnStar> stars;
  std::vector<TurnGroup> groups;
  std::vector<simulation::Wingman> pending_wingmen;
  std::vector<simulation::LeaderSkill> leader_skills;
  std::vector<simulation::GalaxyEvent> galaxy_events;
  std::vector<simulation::TechPlanet> tech_planets;
  std::int32_t pirate_win_type = 0;
  std::int32_t coalition_defeated_turn = 0;
  std::int32_t turns_between_liberation_groups = 30;
  double difficulty_factor = 1.0;
  std::uint8_t tech_level = 0;
  std::uint32_t reserved_message_counter = 0;
  std::uint32_t turns_since_last_ship_message = 0;
  bool stasis = false;
  bool godmode = false;
  bool special_simulation = false;
  bool chaotic = false;
};

struct TurnStageRecord {
  int stage = 0;
  std::string name;
};

struct TurnAdvanceResult {
  std::vector<TurnStageRecord> journal;
  std::size_t groups_removed = 0;
  std::size_t groups_disbanded = 0;
  std::size_t wingmen_penalized = 0;
  std::size_t events_pruned = 0;
  bool liberation_cadence_triggered = false;
};

bool liberation_cadence(const GalaxyTurnState& state) noexcept;

TurnAdvanceResult advance_galaxy_turn(GalaxyTurnState& state);

} // namespace srhd::game::turn
