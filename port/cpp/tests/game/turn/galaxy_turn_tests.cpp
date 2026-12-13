#include "srhd/game/simulation/detail/random.hpp"
#include "srhd/game/turn/galaxy_turn.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace srhd::game::simulation;
using namespace srhd::game::turn;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

std::uint32_t seed_for_roll(int target) {
  for (std::uint32_t seed = 1; seed < 1000000u; ++seed) {
    std::uint32_t probe = seed;
    if (detail::next_int_range(1, 1000, probe) == target) {
      return seed;
    }
  }
  return 0;
}

GalaxyTurnState base_state() {
  GalaxyTurnState state;
  state.current_turn = 100;
  for (int i = 0; i < 6; ++i) {
    state.stars.push_back({Faction::kCoalition, ""});
  }
  for (int i = 0; i < 3; ++i) {
    state.stars.push_back({Faction::kPirates, ""});
  }
  return state;
}

// The whole cycle the runtime drives: the preparation, then the increment.
TurnAdvanceResult run_turn(GalaxyTurnState& state) {
  TurnAdvanceResult result = prepare_galaxy_turn(state);
  merge_turn_results(result, advance_galaxy_turn(state));
  return result;
}

void test_war_balance_quirk() {
  GalaxyTurnState hit = base_state();
  hit.pirate_win_type = -4;
  hit.random_state = seed_for_roll(3);
  const std::uint32_t seed = hit.random_state;
  const TurnAdvanceResult result = run_turn(hit);
  check(hit.war_delta_win[2] == -1, "pirate delta decremented on roll 3");
  check(hit.war_delta_win[0] == 0, "coalition delta untouched by pirate win");
  std::uint32_t expected_seed = seed;
  (void)detail::next_int_range(1, 1000, expected_seed);
  check(hit.random_state == expected_seed, "war roll consumes one seed step");

  GalaxyTurnState miss = base_state();
  miss.pirate_win_type = -4;
  miss.random_state = seed_for_roll(4);
  run_turn(miss);
  check(miss.war_delta_win[2] == 0, "pirate delta unchanged on roll 4");

  GalaxyTurnState quirk = base_state();
  quirk.pirate_win_type = 3;
  quirk.random_state = seed_for_roll(3);
  run_turn(quirk);
  check(quirk.war_delta_win[2] == 0, "bitwise-not quirk blocks pirate win");

  GalaxyTurnState coalition = base_state();
  coalition.current_turn = 400;
  coalition.stars.clear();
  for (int i = 0; i < 6; ++i) {
    coalition.stars.push_back({Faction::kPirates, ""});
  }
  for (int i = 0; i < 3; ++i) {
    coalition.stars.push_back({Faction::kCoalition, ""});
  }
  coalition.random_state = seed_for_roll(3);
  run_turn(coalition);
  check(coalition.war_delta_win[2] == 1 && coalition.war_delta_win[0] == -1,
        "coalition win moves both deltas");
  (void)result;
}

void test_group_disband() {
  GalaxyTurnState kept = base_state();
  kept.current_turn = 200;
  kept.groups.push_back({50, 1});
  const TurnAdvanceResult kept_result = run_turn(kept);
  check(kept.groups.size() == 1 && kept_result.groups_disbanded == 0,
        "group retained at created+150");

  GalaxyTurnState disbanded = base_state();
  disbanded.current_turn = 201;
  disbanded.groups.push_back({50, 1});
  const TurnAdvanceResult disbanded_result = run_turn(disbanded);
  check(disbanded.groups.empty() && disbanded_result.groups_disbanded == 1,
        "group disbanded at created+151");

  GalaxyTurnState empty = base_state();
  empty.groups.push_back({50, 0});
  const TurnAdvanceResult empty_result = run_turn(empty);
  check(empty.groups.empty() && empty_result.groups_removed == 1 &&
            empty_result.groups_disbanded == 0,
        "empty group removed");
}

void test_event_prune() {
  GalaxyTurnState state = base_state();
  state.current_turn = 4000;
  state.galaxy_events.push_back({4001 - 1826});
  state.galaxy_events.push_back({4001 - 1825});
  const TurnAdvanceResult result = run_turn(state);
  check(state.current_turn == 4001, "current turn incremented");
  check(result.events_pruned == 1, "one expired event pruned");
  check(state.galaxy_events.size() == 1 &&
            state.galaxy_events[0].turn == 4001 - 1825,
        "1825-turn event retained, 1826 removed");

  GalaxyTurnState boundary = base_state();
  boundary.current_turn = 4000;
  boundary.galaxy_events.push_back({4001 - 1826});
  run_turn(boundary);
  check(boundary.galaxy_events.empty(), "single 1826-turn event removed");
}

void test_tech_refresh() {
  GalaxyTurnState state = base_state();
  for (int i = 0; i < 5; ++i) {
    state.tech_planets.push_back({7, true, false});
  }
  run_turn(state);
  check(state.tech_level == 7, "five level-7 planets give tech 7");

  GalaxyTurnState special = base_state();
  special.special_simulation = true;
  run_turn(special);
  check(special.tech_level == 8, "special simulation gives tech 8");
}

void test_wingman_penalty_and_counters() {
  GalaxyTurnState state = base_state();
  state.pending_wingmen.push_back({1, 5});
  state.pending_wingmen.push_back({1, 8});
  state.pending_wingmen.push_back({1, 1});
  state.leader_skills.push_back({1, 1});
  state.reserved_message_counter = 10;
  state.turns_since_last_ship_message = 20;
  const TurnAdvanceResult result = run_turn(state);
  check(state.pending_wingmen.empty(), "pending wingmen list cleared");
  check(result.wingmen_penalized == 3, "all excess wingmen penalized");
  check(state.reserved_message_counter == 11 &&
            state.turns_since_last_ship_message == 21,
        "turn counters incremented");
}

void test_determinism() {
  const GalaxyTurnState seed_state = base_state();
  GalaxyTurnState first = seed_state;
  GalaxyTurnState second = seed_state;
  first.current_turn = 1234;
  second.current_turn = 1234;
  first.random_state = 777;
  second.random_state = 777;
  first.pirate_win_type = -4;
  second.pirate_win_type = -4;
  first.galaxy_events.push_back({100});
  first.galaxy_events.push_back({2000});
  second.galaxy_events = first.galaxy_events;
  for (int i = 0; i < 5; ++i) {
    first.tech_planets.push_back({7, true, false});
    second.tech_planets.push_back({7, true, false});
  }
  const TurnAdvanceResult first_result = run_turn(first);
  const TurnAdvanceResult second_result = run_turn(second);

  check(first_result.journal.size() == second_result.journal.size(),
        "journal length deterministic");
  bool same_journal = first_result.journal.size() == second_result.journal.size();
  for (std::size_t i = 0;
       same_journal && i < first_result.journal.size(); ++i) {
    same_journal = first_result.journal[i].stage == second_result.journal[i].stage &&
                   first_result.journal[i].name == second_result.journal[i].name;
  }
  check(same_journal, "journal stages deterministic");
  check(first.current_turn == second.current_turn &&
            first.random_state == second.random_state &&
            first.war_delta_win == second.war_delta_win &&
            first.tech_level == second.tech_level &&
            first.reserved_message_counter == second.reserved_message_counter &&
            first.turns_since_last_ship_message ==
                second.turns_since_last_ship_message &&
            first.galaxy_events.size() == second.galaxy_events.size() &&
            first_result.events_pruned == second_result.events_pruned,
        "state deterministic for fixed seed");
  check(first_result.journal.size() == 9 &&
            first_result.journal[0].name == "war_balance" &&
            first_result.journal[8].name == "tech_refresh",
        "journal covers selected source stages in order");
}

} // namespace

int main() {
  test_war_balance_quirk();
  test_group_disband();
  test_event_prune();
  test_tech_refresh();
  test_wingman_penalty_and_counters();
  test_determinism();
  return failures == 0 ? 0 : 1;
}
