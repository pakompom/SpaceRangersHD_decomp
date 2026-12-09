#include "srhd/game/simulation/detail/random.hpp"
#include "srhd/game/simulation/turn_core.hpp"

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace srhd::game::simulation;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

std::uint32_t seed_for_rolls(
    const std::vector<std::pair<int, int>>& accepted_ranges) {
  for (std::uint32_t seed = 1; seed < 1000000u; ++seed) {
    std::uint32_t probe = seed;
    bool matches = true;
    for (const std::pair<int, int>& range : accepted_ranges) {
      const int roll = detail::next_int_range(1, 1000, probe);
      if (roll < range.first || roll > range.second) {
        matches = false;
        break;
      }
    }
    if (matches) {
      return seed;
    }
  }
  return 0;
}

std::uint32_t seed_for_roll(int target) {
  return seed_for_rolls({{target, target}});
}

void test_star_counts_and_ratio() {
  std::vector<StarControl> stars;
  for (int i = 0; i < 6; ++i) {
    stars.push_back({Faction::kCoalition, ""});
  }
  for (int i = 0; i < 3; ++i) {
    stars.push_back({Faction::kPirates, ""});
  }
  stars.push_back({Faction::kPirates, "clan"});

  check(count_faction_stars(stars, Faction::kCoalition) == 6,
        "count_faction_stars coalition");
  check(count_faction_stars(stars, Faction::kPirates) == 3,
        "count_faction_stars excludes custom faction");
  check(coalition_to_pirate_ratio(6, 3) == 3.0, "ratio 6/(3-1)");
  check(coalition_to_pirate_ratio(6, 0) == 6.0, "ratio pirate floor");
}

void test_war_balance() {
  WarBalanceInput input;
  input.ratio = 1.3;
  input.difficulty_factor_34 = 1.0;
  input.pirate_win_type = -4;

  input.seed = seed_for_roll(3);
  WarBalanceOutput hit = apply_war_balance(input);
  check(hit.war_delta_win_pirates == -1, "pirate win roll 3 boundary");
  check(hit.war_delta_win_coalition == 0, "pirate win leaves coalition delta");

  input.seed = seed_for_roll(4);
  WarBalanceOutput miss = apply_war_balance(input);
  check(miss.war_delta_win_pirates == 0, "pirate win roll 4 boundary");

  input.pirate_win_type = 3;
  input.seed = seed_for_roll(3);
  check(apply_war_balance(input).war_delta_win_pirates == 0,
        "pirate win quirk requires bitwise-not 3");

  input.pirate_win_type = -4;
  input.ratio = 0.79;
  input.seed = seed_for_roll(3);
  const WarBalanceOutput coalition_win = apply_war_balance(input);
  check(coalition_win.war_delta_win_pirates == 1 &&
            coalition_win.war_delta_win_coalition == -1,
        "coalition win roll 3 boundary");

  input.seed = seed_for_roll(4);
  check(apply_war_balance(input).war_delta_win_pirates == 0,
        "coalition win roll 4 boundary");

  input.ratio = 0.65;
  input.coalition_defeated_turn = 1;
  input.seed = seed_for_roll(10);
  check(apply_war_balance(input).war_delta_win_pirates == 1,
        "coalition win roll 10 boundary");
  input.seed = seed_for_roll(11);
  check(apply_war_balance(input).war_delta_win_pirates == 0,
        "coalition win roll 11 boundary");

  input.ratio = 0.49;
  input.seed = seed_for_rolls({{11, 1000}, {30, 30}});
  check(apply_war_balance(input).war_delta_win_pirates == 1,
        "coalition win roll 30 boundary");
  input.seed = seed_for_rolls({{11, 1000}, {31, 31}});
  check(apply_war_balance(input).war_delta_win_pirates == 0,
        "coalition win roll 31 boundary");

  input.ratio = 1.3;
  input.seed = 11;
  std::uint32_t expected = input.seed;
  (void)detail::next_int_range(1, 1000, expected);
  check(apply_war_balance(input).seed == expected,
        "short-circuit consumes one roll");
}

void test_tech_level() {
  std::vector<TechPlanet> planets;
  for (int i = 0; i < 5; ++i) {
    planets.push_back({7, true, false});
  }
  check(refresh_tech_level(planets, false) == 7, "five level-7 planets");

  planets.resize(2);
  for (int i = 0; i < 3; ++i) {
    planets.push_back({6, false, true});
  }
  check(refresh_tech_level(planets, false) == 6,
        "two level-7 plus three level-6 planets");

  planets.resize(1);
  check(refresh_tech_level(planets, false) == 5, "single level-7 planet");
  check(refresh_tech_level({}, false) == 1, "no planets floors at 1");
  check(refresh_tech_level({}, true) == 8, "special simulation mode");
}

void test_event_pruning() {
  const std::vector<GalaxyEvent> events = {{2174}, {2175}, {2000}};
  const std::size_t expired = prune_expired_events(events, 4000);
  check(expired == 1, "turn 1826 expired");
  check(events[expired].turn == 2175, "turn 1825 retained");
  check(prune_expired_events({{2175}, {2000}}, 4000) == 0,
        "no further expiration");
}

void test_wingman_penalty() {
  std::vector<Wingman> wingmen;
  wingmen.push_back({1, 5});
  wingmen.push_back({1, 8});
  wingmen.push_back({1, 1});
  wingmen.push_back({std::nullopt, 9});

  const WingmanPenaltyOutput result =
      apply_wingman_leadership_penalty(wingmen, {{1, 1}});
  check(result.days_remaining[0] == 4 && result.days_remaining[1] == 7 &&
            result.days_remaining[2] == 1 && result.days_remaining[3] == 9,
        "excess 2 reduces days by one, floor at one");
  check(result.penalized[0] && result.penalized[1] && result.penalized[2] &&
            !result.penalized[3],
        "penalty flags include clamped wingman");

  const WingmanPenaltyOutput no_excess =
      apply_wingman_leadership_penalty(wingmen, {{1, 3}});
  check(no_excess.days_remaining == std::vector<std::int32_t>{5, 8, 1, 9},
        "leadership three leaves days unchanged");
}

} // namespace

int main() {
  test_star_counts_and_ratio();
  test_war_balance();
  test_tech_level();
  test_event_pruning();
  test_wingman_penalty();
  return failures == 0 ? 0 : 1;
}
