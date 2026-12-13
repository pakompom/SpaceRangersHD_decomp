#include "srhd/game/turn/galaxy_turn.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace srhd::game::turn {
namespace {

std::vector<simulation::StarControl> to_star_controls(
    const std::vector<TurnStar>& stars) {
  std::vector<simulation::StarControl> result;
  result.reserve(stars.size());
  for (const TurnStar& star : stars) {
    result.push_back({star.control_faction, star.custom_faction});
  }
  return result;
}

void add_stage(TurnAdvanceResult& result, int stage, const char* name) {
  result.journal.push_back({stage, name});
}

} // namespace

bool liberation_cadence(const GalaxyTurnState& state) noexcept {
  if (state.turns_between_liberation_groups <= 0) {
    return false;
  }
  const std::vector<simulation::StarControl> controls =
      to_star_controls(state.stars);
  const int coalition =
      simulation::count_faction_stars(controls, simulation::Faction::kCoalition);
  const std::int64_t turn_sum =
      static_cast<std::int64_t>(state.current_turn) +
      static_cast<std::int64_t>(static_cast<std::int32_t>(state.generation_seed));
  const bool periodic =
      turn_sum % state.turns_between_liberation_groups == 0 &&
      state.current_turn >= 300;
  return periodic || state.war_delta_win[0] < -5 ||
         (coalition < 5 && state.groups.empty()) || coalition == 1;
}

TurnAdvanceResult prepare_galaxy_turn(GalaxyTurnState& state) {
  TurnAdvanceResult result;

  add_stage(result, 1, "war_balance");
  const std::vector<simulation::StarControl> controls =
      to_star_controls(state.stars);
  const int coalition =
      simulation::count_faction_stars(controls, simulation::Faction::kCoalition);
  const int pirates =
      simulation::count_faction_stars(controls, simulation::Faction::kPirates);
  simulation::WarBalanceInput war;
  war.ratio = simulation::coalition_to_pirate_ratio(coalition, pirates);
  war.difficulty_factor_34 = state.difficulty_factor;
  war.pirate_win_type = state.pirate_win_type;
  war.coalition_defeated_turn = state.coalition_defeated_turn;
  war.seed = state.random_state;
  const simulation::WarBalanceOutput war_result =
      simulation::apply_war_balance(war);
  state.random_state = war_result.seed;
  state.war_delta_win[0] += war_result.war_delta_win_coalition;
  state.war_delta_win[2] += war_result.war_delta_win_pirates;

  add_stage(result, 14, "liberation_cadence");
  result.liberation_cadence_triggered = liberation_cadence(state);

  add_stage(result, 15, "group_upkeep");
  std::vector<TurnGroup> remaining;
  remaining.reserve(state.groups.size());
  for (const TurnGroup& group : state.groups) {
    if (group.ship_count == 0) {
      ++result.groups_removed;
      continue;
    }
    if (static_cast<std::int64_t>(state.current_turn) >
        static_cast<std::int64_t>(group.created_turn) + 150) {
      ++result.groups_disbanded;
      continue;
    }
    remaining.push_back(group);
  }
  state.groups = std::move(remaining);

  add_stage(result, 16, "wingmen_pending");

  return result;
}

TurnAdvanceResult advance_galaxy_turn(GalaxyTurnState& state) {
  TurnAdvanceResult result;

  add_stage(result, 7, "current_turn");
  ++state.current_turn;

  add_stage(result, 10, "counters");
  ++state.reserved_message_counter;
  ++state.turns_since_last_ship_message;

  add_stage(result, 18, "wingman_penalty");
  const simulation::WingmanPenaltyOutput penalty =
      simulation::apply_wingman_leadership_penalty(state.pending_wingmen,
                                                   state.leader_skills);
  for (std::size_t i = 0; i < state.pending_wingmen.size(); ++i) {
    state.pending_wingmen[i].partnership_days_remaining =
        penalty.days_remaining[i];
    if (penalty.penalized[i]) {
      ++result.wingmen_penalized;
    }
  }
  state.pending_wingmen.clear();

  add_stage(result, 19, "event_prune");
  result.events_pruned =
      simulation::prune_expired_events(state.galaxy_events, state.current_turn);
  state.galaxy_events.erase(
      state.galaxy_events.begin(),
      state.galaxy_events.begin() +
          static_cast<std::ptrdiff_t>(result.events_pruned));

  add_stage(result, 20, "tech_refresh");
  state.tech_level =
      simulation::refresh_tech_level(state.tech_planets, state.special_simulation);

  return result;
}

void merge_turn_results(TurnAdvanceResult& target,
                         const TurnAdvanceResult& source) {
  target.journal.insert(target.journal.end(), source.journal.begin(),
                        source.journal.end());
  target.groups_removed += source.groups_removed;
  target.groups_disbanded += source.groups_disbanded;
  target.wingmen_penalized += source.wingmen_penalized;
  target.events_pruned += source.events_pruned;
  target.liberation_cadence_triggered =
      target.liberation_cadence_triggered || source.liberation_cadence_triggered;
}

} // namespace srhd::game::turn
