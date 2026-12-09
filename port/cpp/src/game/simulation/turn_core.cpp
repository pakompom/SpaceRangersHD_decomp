#include "srhd/game/simulation/turn_core.hpp"

#include "srhd/game/simulation/detail/random.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace srhd::game::simulation {

int count_faction_stars(const std::vector<StarControl>& stars,
                        Faction faction) noexcept {
  int result = 0;
  const auto wanted = static_cast<std::uint8_t>(faction);
  for (const StarControl& star : stars) {
    if (!star.custom_faction.empty()) {
      continue;
    }
    if (static_cast<std::uint8_t>(star.control_faction) == wanted) {
      ++result;
    }
  }
  return result;
}

double coalition_to_pirate_ratio(int coalition_stars, int pirate_stars) noexcept {
  return static_cast<double>(coalition_stars) /
         static_cast<double>(std::max(1, pirate_stars - 1));
}

WarBalanceOutput apply_war_balance(const WarBalanceInput& input) noexcept {
  WarBalanceOutput result;
  std::uint32_t seed = input.seed;
  const double ratio = input.ratio / input.difficulty_factor_34;

  const auto roll = [&seed]() { return detail::next_int_range(1, 1000, seed); };

  if ((~input.pirate_win_type) == 3 &&
      ((ratio > 1.25 && roll() <= 3) || (ratio > 1.5 && roll() <= 10) ||
       (ratio > 2.0 && roll() <= 30))) {
    --result.war_delta_win_pirates;
  }

  if ((input.coalition_defeated_turn == 0 && ratio < 0.8 && roll() <= 3) ||
      (ratio < 0.66 && roll() <= 10) || (ratio < 0.5 && roll() <= 30)) {
    ++result.war_delta_win_pirates;
    --result.war_delta_win_coalition;
  }

  result.seed = seed;
  return result;
}

std::uint8_t refresh_tech_level(const std::vector<TechPlanet>& planets,
                                bool special_simulation_mode) noexcept {
  if (special_simulation_mode) {
    return 8;
  }

  int highest_level = 0;
  int highest_count = 0;
  int previous_count = 0;
  for (const TechPlanet& planet : planets) {
    if (!planet.coalition_owned && !planet.pirate_owned) {
      continue;
    }
    const int level = planet.invention_level_7;
    if (level > highest_level) {
      previous_count = level == highest_level + 1 ? highest_count : 0;
      highest_count = 1;
      highest_level = level;
    } else if (level == highest_level) {
      ++highest_count;
    } else if (level == highest_level - 1) {
      ++previous_count;
    }
  }

  int tech_level = 0;
  if (highest_count >= 5) {
    tech_level = std::max(1, highest_level);
  } else if (highest_count >= 2 || highest_count + previous_count >= 5) {
    tech_level = std::max(1, highest_level - 1);
  } else {
    tech_level = std::max(1, highest_level - 2);
  }
  return static_cast<std::uint8_t>(tech_level);
}

std::size_t prune_expired_events(const std::vector<GalaxyEvent>& events,
                                 std::int32_t current_turn) noexcept {
  std::size_t count = 0;
  while (count < events.size() &&
         static_cast<std::int64_t>(current_turn) - events[count].turn > 1825) {
    ++count;
  }
  return count;
}

WingmanPenaltyOutput apply_wingman_leadership_penalty(
    const std::vector<Wingman>& wingmen,
    const std::vector<LeaderSkill>& leaders) {
  WingmanPenaltyOutput result;
  result.days_remaining.reserve(wingmen.size());
  result.penalized.assign(wingmen.size(), false);
  for (const Wingman& wingman : wingmen) {
    result.days_remaining.push_back(wingman.partnership_days_remaining);
  }

  auto skill_of = [&leaders](std::int32_t id) {
    for (const LeaderSkill& leader : leaders) {
      if (leader.id == id) {
        return leader.leadership_level;
      }
    }
    return std::numeric_limits<std::int32_t>::min();
  };

  std::vector<std::size_t> pending(wingmen.size());
  for (std::size_t i = 0; i < pending.size(); ++i) {
    pending[i] = i;
  }

  while (!pending.empty()) {
    const std::optional<std::int32_t> leader_id =
        wingmen[pending.back()].leader_id;
    if (!leader_id.has_value()) {
      pending.pop_back();
      continue;
    }

    const std::int32_t skill = skill_of(*leader_id);
    if (skill == std::numeric_limits<std::int32_t>::min()) {
      pending.pop_back();
      continue;
    }

    std::int32_t excess = 0;
    for (const std::size_t index : pending) {
      if (wingmen[index].leader_id == leader_id) {
        ++excess;
      }
    }
    excess -= skill;

    for (std::size_t i = pending.size(); i-- > 0;) {
      const std::size_t index = pending[i];
      if (wingmen[index].leader_id != leader_id) {
        continue;
      }
      if (excess > 0 && result.days_remaining[index] > 0) {
        const std::int32_t reduction = (excess + 1) / 2;
        result.days_remaining[index] =
            std::max<std::int32_t>(1, result.days_remaining[index] - reduction);
        result.penalized[index] = true;
      }
      pending.erase(pending.begin() + static_cast<std::ptrdiff_t>(i));
    }
  }

  return result;
}

} // namespace srhd::game::simulation
