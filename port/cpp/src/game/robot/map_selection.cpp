#include "srhd/game/robot/map_selection.hpp"

#include "srhd/core/rng.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace srhd::game::robot {
namespace {

double remap_clamped(double value, double in_min, double in_max,
                     double out_min, double out_max) {
  if (!(value > in_min)) {
    return out_min;
  }
  if (!(value < in_max)) {
    return out_max;
  }
  return ((value - in_min) / (in_max - in_min)) * (out_max - out_min) +
         out_min;
}

bool mask_allows(std::uint8_t mask, std::uint8_t value) {
  return mask == 0 || (mask & value) != 0;
}

} // namespace

std::int32_t select_planet_battle_map(const std::vector<RobotMapSpec>& defs,
                                      const PlanetBattleContext& context,
                                      std::uint32_t seed) {
  if (defs.empty() || !context.robot_feature_enabled || !context.on_planet) {
    return kNoPlanetBattleMap;
  }
  if (context.blazer_series_resolved_turn > 0 &&
      context.keller_series_resolved_turn > 0 &&
      context.terron_series_resolved_turn > 0) {
    return kNoPlanetBattleMap;
  }

  const double wait_turns = remap_clamped(
      static_cast<double>(context.battle_history.size()), 0.0,
      static_cast<double>(defs.size() - 1), 130.0, 360.0);
  if (static_cast<double>(context.last_planet_battle_turn) >
      static_cast<double>(context.current_turn) - wait_turns) {
    return kNoPlanetBattleMap;
  }

  std::vector<std::int32_t> play_counts(defs.size(), 0);
  for (const std::int32_t map_id : context.battle_history) {
    const auto index = find_robot_map_index(defs, map_id);
    if (index.has_value()) {
      ++play_counts[*index];
    }
  }

  std::vector<std::size_t> candidates;
  const std::int32_t wins =
      static_cast<std::int32_t>(context.battle_history.size());
  for (std::size_t index = 0; index < defs.size(); ++index) {
    const RobotMapSpec& spec = defs[index];
    if (!mask_allows(spec.planet_race, context.planet_race) ||
        !mask_allows(spec.player_race, context.pilot_race) ||
        !mask_allows(spec.player_status, context.player_status)) {
      continue;
    }
    const bool has_history = wins > 0;
    if (!has_history) {
      if (spec.min_wins != 0 || spec.max_wins != 0) {
        continue;
      }
    } else {
      const bool min_ok = spec.min_wins == 0 || spec.min_wins <= wins;
      const bool max_ok = spec.max_wins == 0 || spec.max_wins >= wins;
      if (!min_ok || !max_ok) {
        continue;
      }
      if (spec.after_liberation) {
        const std::int64_t since_liberation =
            static_cast<std::int64_t>(context.current_turn) -
            context.last_liberation_rewards_turn;
        if (since_liberation > 40 ||
            context.last_liberation_rewards_turn >
                context.last_dominator_presence_turn) {
          continue;
        }
      } else {
        const std::int64_t since_dominator =
            static_cast<std::int64_t>(context.current_turn) -
            context.last_dominator_presence_turn;
        if (since_dominator < 30 || since_dominator > 120) {
          continue;
        }
      }
    }
    const std::int32_t play_count = play_counts[index];
    if (play_count >= spec.reiteration || spec.terron || spec.demo) {
      continue;
    }
    if (!candidates.empty() &&
        play_count > play_counts[candidates.front()]) {
      continue;
    }
    if (!candidates.empty() &&
        play_count < play_counts[candidates.front()]) {
      candidates.clear();
    }
    candidates.push_back(index);
  }

  if (candidates.empty()) {
    return kNoPlanetBattleMap;
  }
  const std::size_t chosen = static_cast<std::size_t>(srhd::core::seeded_random_int_range(
      0, static_cast<int>(candidates.size()) - 1, seed));
  return defs[candidates[chosen]].id;
}

} // namespace srhd::game::robot
