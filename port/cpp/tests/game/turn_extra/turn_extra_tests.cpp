#include "srhd/game/simulation/detail/random.hpp"
#include "srhd/game/turn_extra/turn_extra.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace srhd::game;
using namespace srhd::game::turn_extra;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

std::uint32_t find_seed(const std::function<bool(std::uint32_t)>& predicate) {
  for (std::uint32_t seed = 1; seed < 500000u; ++seed) {
    if (predicate(seed)) return seed;
  }
  return 0;
}

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

void test_station_spawning() {
  const std::uint32_t early_seed = find_seed([](std::uint32_t seed) {
    std::uint32_t probe = seed;
    return simulation::detail::next_unit_float(probe) < 0.3;
  });
  StationSpawningInput early;
  early.random_state = early_seed;
  const StationSpawningOutput early_result = process_station_spawning(early);
  check(!early_result.replenish_type.has_value(),
        "station spawning exits on low initial roll");
  std::uint32_t expected_early = early_seed;
  (void)simulation::detail::next_unit_float(expected_early);
  check(early_result.random_state == expected_early,
        "station spawning consumes exactly one seed on early exit");

  StationSpawningInput full;
  full.current_turn = 100;
  full.random_state = find_seed([](std::uint32_t seed) {
    std::uint32_t probe = seed;
    return simulation::detail::next_unit_float(probe) >= 0.3;
  });
  ConstellationSnapshot visible;
  visible.visible = true;
  for (int kind = k_station_type_first; kind <= k_station_type_last; ++kind) {
    visible.ship_type_counts[static_cast<std::size_t>(kind)] = 1;
  }
  full.constellations.push_back(visible);
  const StationSpawningOutput fallback = process_station_spawning(full);
  check(fallback.replenish_type == 10,
        "station spawning falls back to (turn+100) mod 7 + 6");

  const std::uint32_t absent_seed = find_seed([](std::uint32_t seed) {
    std::uint32_t probe = seed;
    if (simulation::detail::next_unit_float(probe) < 0.3) return false;
    return simulation::detail::next_unit_float(probe) < 0.3;
  });
  StationSpawningInput absent;
  absent.random_state = absent_seed;
  ConstellationSnapshot hidden;
  hidden.visible = false;
  hidden.ship_type_counts[6] = 5;
  absent.constellations.push_back(hidden);
  const StationSpawningOutput chosen = process_station_spawning(absent);
  check(chosen.replenish_type == 6,
        "station spawning replenishes first absent station type on low roll");
}

void test_constellation_military_stats() {
  std::vector<ConstellationSnapshot> constellations(2);
  constellations[0].stars.resize(2);
  constellations[0].stars[0][0] = 3;
  constellations[0].stars[0][8] = 1;
  constellations[0].stars[1][0] = 2;
  constellations[1].stars.resize(1);
  constellations[1].stars[0][8] = 4;
  constellations[1].stars[0][13] = 7;

  const MilitaryStatsOutput output =
      update_constellation_military_stats(constellations);
  check(output.constellation_counts.size() == 2, "one stats row per constellation");
  check(output.constellation_counts[0][0] == 5 &&
            output.constellation_counts[0][8] == 1,
        "constellation aggregates its stars");
  check(output.global_counts[0] == 5 && output.global_counts[8] == 5 &&
            output.global_counts[13] == 7,
        "global counts aggregate all constellations");
  check(output.global_counts.size() == k_ship_type_count,
        "ship type cache has fourteen slots");
  check(update_constellation_military_stats({}).global_counts[0] == 0,
        "empty constellation list yields zero counts");
}

void test_price_bands() {
  check(!is_goods_price_band_turn(364) && is_goods_price_band_turn(365) &&
            is_goods_price_band_turn(730),
        "goods price bands run on 365-turn cadence");
  check(is_ranger_quota_turn(7, 0) && !is_ranger_quota_turn(8, 0) &&
            is_ranger_quota_turn(8, 6),
        "ranger quota cadence uses signed turn-plus-seed modulo seven");

  check(scale_int_by_tech_level(30, 60, 2) == 30 &&
            scale_int_by_tech_level(30, 60, 7) == 60 &&
            scale_int_by_tech_level(30, 60, 5) == 48 &&
            scale_int_by_tech_level(30, 60, 0) == 30 &&
            scale_int_by_tech_level(30, 60, 255) == 60,
        "tech level scaling clamps to [2,7] and rounds");

  GoodsMarket base{};
  base[0] = {17, 30, 43, 300};
  const GoodsPriceConfig neutral;
  const GoodsMarket unchanged = compute_global_goods_price_bands(base, 5000, neutral);
  check(unchanged[0].min_price == 17 && unchanged[0].average_price == 30 &&
            unchanged[0].max_price == 43 && unchanged[0].base_stock == 300,
        "neutral config leaves base prices untouched");

  GoodsPriceConfig inflation;
  inflation.inflation_min = 1.0;
  inflation.inflation_max = 2.0;
  inflation.stock_min = 1.0;
  inflation.stock_max = 2.0;
  const GoodsMarket scaled = compute_global_goods_price_bands(base, 5500, inflation);
  check(scaled[0].min_price == 26 && scaled[0].average_price == 45 &&
            scaled[0].max_price == 64 && scaled[0].base_stock == 450,
        "price scaling uses clamped age interpolation with half-even rounding");

  GoodsPriceConfig squeezed;
  squeezed.market_price_band_squeeze = 0.1;
  const GoodsMarket squeezed_result =
      compute_global_goods_price_bands(scaled, 5500, squeezed);
  check(squeezed_result[0].min_price == 28 &&
            squeezed_result[0].max_price == 62,
        "market squeeze moves min up and max down by rounded spread share");

  GoodsMarket narrow{};
  narrow[0] = {9, 10, 11, 100};
  GoodsPriceConfig hard_squeeze;
  hard_squeeze.market_price_band_squeeze = 1.0;
  const GoodsMarket clamped =
      compute_global_goods_price_bands(narrow, 5000, hard_squeeze);
  check(clamped[0].min_price == 8 && clamped[0].max_price == 12,
        "price bands keep at least two units around the average");
  check(compute_global_goods_price_bands(base, 15000, inflation)[0].average_price ==
            60,
        "prices clamp at inflation end turn");
}

void test_ranger_spawn_quotas() {
  RangerQuotaInput empty;
  empty.counts = {1, 1, 0, 0, 0};
  check(compute_ranger_spawn_quotas(empty) == RangerQuotas{},
        "no quotas below three warriors");

  RangerQuotaInput normal;
  normal.counts = {40, 0, 0, 0, 0};
  check(compute_ranger_spawn_quotas(normal) == RangerQuotas({3, 0, 0, 0, 0}),
        "baseline quota plus remainder share at aggression eight");

  RangerQuotaInput recruits;
  recruits.counts = {10, 0, 0, 0, 0};
  recruits.recruits = {3, 0, 0, 0, 0};
  check(compute_ranger_spawn_quotas(recruits) == RangerQuotas({-2, 0, 0, 0, 0}),
        "existing flagships reduce quota and may make it negative");

  RangerQuotaInput capped;
  capped.counts = {17, 17, 17, 17, 17};
  check(compute_ranger_spawn_quotas(capped) == RangerQuotas({1, 1, 1, 1, 1}),
        "extra shares are distributed across at most five races");

  RangerQuotaInput high_aggression;
  high_aggression.coalition_aggression = 255;
  high_aggression.counts = {2, 1, 0, 0, 0};
  check(compute_ranger_spawn_quotas(high_aggression) ==
            RangerQuotas({2, 1, 0, 0, 0}),
        "ratio rounds to one at maximum coalition aggression");
}

DispatchInput dispatch_base() {
  DispatchInput input;
  input.current_turn = 399;
  input.generation_seed = 0;
  input.stars_in_battle = 500;
  input.total_military_bases = 2;
  input.tech_level = 2;
  input.ranger_spawn_quotas[0] = 1;
  input.research_planet.generation_seed = 1;

  DispatchStation station;
  station.star_index = 1;
  station.has_military_base = true;
  station.star_generation_seed = 1;
  input.stations.push_back(station);

  DispatchTarget target;
  target.star_index = 2;
  target.constellation_visible = true;
  target.control_faction = simulation::Faction::kDominators;
  target.ship_count = 5;
  target.kling_count = 5;
  target.star_generation_seed = 1;
  target.position = {30.0, 0.0};
  input.targets.push_back(target);
  return input;
}

void test_dispatch() {
  const DispatchOutput output =
      try_dispatch_military_base_to_enemy_star(dispatch_base());
  check(output.dispatched && output.station_index == 0 &&
            output.target_index == 0,
        "dispatch selects the first eligible station and target");
  check(output.warrior_count == 4 && output.flagship_count == 1 &&
            output.arrival_turn == 433,
        "dispatch rolls warrior count and flight date from seeded values");

  DispatchInput early = dispatch_base();
  early.current_turn = 300;
  check(!try_dispatch_military_base_to_enemy_star(early).dispatched,
        "dispatch requires a multiple of 133 turns");

  DispatchInput low_gate = dispatch_base();
  low_gate.stars_in_battle = 100;
  check(!try_dispatch_military_base_to_enemy_star(low_gate).dispatched,
        "dispatch initial seeded roll gates at 0.5");

  DispatchInput few_bases = dispatch_base();
  few_bases.total_military_bases = 1;
  check(!try_dispatch_military_base_to_enemy_star(few_bases).dispatched,
        "dispatch needs at least two military bases");

  DispatchInput in_transit = dispatch_base();
  in_transit.military_base_in_transit = true;
  check(!try_dispatch_military_base_to_enemy_star(in_transit).dispatched,
        "dispatch is blocked while a base is in transit");

  DispatchInput too_close = dispatch_base();
  too_close.targets[0].position = {29.0, 0.0};
  check(!try_dispatch_military_base_to_enemy_star(too_close).dispatched,
        "dispatch enforces tech-scaled minimum distance");

  DispatchInput too_few_kling = dispatch_base();
  too_few_kling.targets[0].kling_count = 4;
  too_few_kling.targets[0].ship_count = 4;
  check(!try_dispatch_military_base_to_enemy_star(too_few_kling).dispatched,
        "dispatch target requires at least five kling ships");

  DispatchInput no_quota = dispatch_base();
  no_quota.ranger_spawn_quotas = {};
  check(!try_dispatch_military_base_to_enemy_star(no_quota).flagship_count,
        "flagship is bought only when race quota is positive");

  DispatchInput hostile_planet = dispatch_base();
  hostile_planet.research_planet.coalition_owned = false;
  check(!try_dispatch_military_base_to_enemy_star(hostile_planet).dispatched,
        "dispatch requires a coalition-owned research planet");

  DispatchInput no_candidates = dispatch_base();
  no_candidates.stations.clear();
  check(!try_dispatch_military_base_to_enemy_star(no_candidates).dispatched,
        "empty station list yields no dispatch");
}

void test_ranger_wealth() {
  RangerWealthInput input;
  input.rangers = {{false, 100, 500}, {false, 300, 200}, {true, 9999, 9999}};
  const RangerWealthOutput output = refresh_ranger_wealth_stats(input);
  check(output.average_capital == 200 && output.max_wealth == 500 &&
            output.wealthiest_ranger == 0 && !output.count_zero,
        "wealth stats skip excluded rangers but use stored wealth for maximum");

  RangerWealthInput defeated = input;
  defeated.coalition_defeated_turn = 1;
  defeated.pirate_ships = {{50}, {150}};
  const RangerWealthOutput with_pirates = refresh_ranger_wealth_stats(defeated);
  check(with_pirates.average_capital == 150 && with_pirates.max_wealth == 500 &&
            with_pirates.wealthiest_ranger == 0,
        "defeated coalition adds pirate wealth to average only");

  RangerWealthInput special = input;
  special.special_simulation_mode = true;
  const RangerWealthOutput special_output = refresh_ranger_wealth_stats(special);
  check(special_output.average_capital == 100000000 &&
            !special_output.wealthiest_ranger.has_value() &&
            special_output.max_wealth == 0,
        "special simulation fixes average capital and leaves maxima untouched");

  RangerWealthInput all_excluded;
  all_excluded.rangers = {{true, 100, 100}, {true, 200, 200}};
  check(refresh_ranger_wealth_stats(all_excluded).count_zero,
        "all-excluded roster reports empty divisor without dividing by zero");
  check(refresh_ranger_wealth_stats({}).average_capital == 0,
        "empty roster leaves average capital unchanged");
}

void test_ranger_strength() {
  RangerStrengthInput input;
  input.rangers = {{false, 10.0}, {false, 20.0}, {true, 1000.0}};
  const RangerStrengthOutput output = refresh_ranger_strength_stats(input);
  check(output.best_strength == 20.0 && output.strongest_ranger == 1 &&
            near(output.average_strength, 15.0),
        "strength stats skip excluded rangers");

  RangerStrengthInput defeated = input;
  defeated.coalition_defeated_turn = 1;
  defeated.pirate_ships = {{50.0}};
  const RangerStrengthOutput with_pirates =
      refresh_ranger_strength_stats(defeated);
  check(with_pirates.best_strength == 50.0 && with_pirates.strongest_ranger == 1 &&
            near(with_pirates.average_strength, 80.0 / 3.0),
        "pirate strength raises best score without changing strongest ranger");

  RangerStrengthInput all_excluded;
  all_excluded.rangers = {{true, 10.0}, {true, 20.0}};
  check(refresh_ranger_strength_stats(all_excluded).count_zero,
        "all-excluded strength roster reports empty divisor");
}

void test_rating_places() {
  check(refresh_ranger_rating_places({}).empty(), "empty rating yields no places");
  check(refresh_ranger_rating_places({{5.0}}) == std::vector<int>({1}),
        "single ranger takes first place");
  check(refresh_ranger_rating_places({{4.0}, {4.0}, {4.0}}) ==
            std::vector<int>({1, 2, 3}),
        "equal experience keeps input order");
  check(refresh_ranger_rating_places({{3.0}, {5.0}, {5.0}}) ==
            std::vector<int>({3, 1, 2}),
        "swap-based sort assigns places by descending experience");
  check(refresh_ranger_rating_places({{5.0}, {3.0}, {4.0}}) ==
            std::vector<int>({1, 3, 2}),
        "places follow the native selection swap order");
}

void test_news_prune() {
  std::vector<PlanetNewsEntry> news = {{3970}, {3969}, {3971}};
  const PlanetNewsPruneOutput output = prune_planet_news(news, 4000);
  check(output.keep[0] && !output.keep[1] && output.keep[2] &&
            output.removed == 1,
        "planet news older than thirty days is removed, boundary day retained");
  check(prune_planet_news(news, 4001).removed == 2,
        "two days later removes the boundary entry");
  check(prune_planet_news({}, 4000).removed == 0,
        "empty planet news list is a no-op");
}

RemainingTurnState turn_state(std::int32_t current_turn,
                              std::uint32_t generation_seed) {
  RemainingTurnState state;
  state.current_turn = current_turn;
  state.generation_seed = generation_seed;
  state.tech_level = 2;
  state.random_state = find_seed([](std::uint32_t seed) {
    std::uint32_t probe = seed;
    return simulation::detail::next_unit_float(probe) >= 0.3;
  });

  ConstellationSnapshot constellation;
  constellation.visible = true;
  constellation.ship_type_counts[6] = 1;
  constellation.stars.resize(1);
  constellation.stars[0][8] = 2;
  state.constellations.push_back(constellation);

  state.goods_base[0] = {17, 30, 43, 300};
  state.ranger_quota_input.counts = {40, 0, 0, 0, 0};
  state.dispatch_input = dispatch_base();
  state.dispatch_input.current_turn = current_turn;
  state.dispatch_input.generation_seed = generation_seed;
  state.dispatch_input.stars_in_battle = static_cast<std::int32_t>(
      (500u + 1000u - (generation_seed * static_cast<std::uint32_t>(current_turn)) % 1000u) % 1000u);
  state.dispatch_input.stations[0].star_generation_seed = 1;
  state.dispatch_input.targets[0].star_generation_seed = 8;

  state.wealth_input.rangers = {{false, 100, 500}, {false, 300, 200}};
  state.strength_input.rangers = {{false, 10.0}, {false, 20.0}};
  state.rating_rangers = {{3.0}, {5.0}, {5.0}};
  state.planet_news = {{current_turn - 30}, {current_turn - 31}};
  return state;
}

void test_apply_remaining_turn_steps() {
  RemainingTurnState due = turn_state(48545, 0);
  const RemainingTurnResult result = apply_remaining_turn_steps(due);

  const std::vector<std::pair<int, std::string>> expected_order = {
      {8, "station_spawning"},
      {9, "constellation_military_stats"},
      {10, "counters"},
      {10, "goods_price_bands"},
      {11, "equipment_cache"},
      {12, "ranger_spawn_quotas"},
      {17, "wingmen_pending"},
      {18, "wingman_penalty"},
      {19, "event_prune"},
      {20, "tech_refresh"},
      {21, "dispatch_military_base"},
      {22, "ranger_wealth_stats"},
      {23, "ranger_strength_stats"},
      {24, "ranger_rating_places"},
      {25, "prune_planet_news"},
      {26, "check_memory_usage"}};
  bool same_order = result.journal.size() == expected_order.size();
  for (std::size_t i = 0; same_order && i < expected_order.size(); ++i) {
    same_order = result.journal[i].stage == expected_order[i].first &&
                 result.journal[i].name == expected_order[i].second;
  }
  check(same_order, "remaining steps follow NextDay order after D8 stages");
  check(result.journal[3].status == RemainingStepStatus::kExecuted &&
            result.journal[5].status == RemainingStepStatus::kExecuted,
        "365th turn executes price bands and ranger quotas");
  check(result.journal[2].status == RemainingStepStatus::kSkipped &&
            result.journal[8].status == RemainingStepStatus::kSkipped &&
            result.journal[15].status == RemainingStepStatus::kSkipped,
        "ported D8 and unported memory steps are recorded as skipped");
  check(result.executed_count() + result.skipped_count() ==
            result.journal.size(),
        "every step has an executed or skipped flag");

  check(due.ship_type_counts[8] == 2 &&
            due.constellation_ship_type_counts[0][8] == 2,
        "remaining steps refresh military caches");
  check(due.goods_market[0].average_price == 30 && due.ranger_quotas[0] == 3,
        "remaining steps publish goods bands and ranger quotas");
  check(due.dispatch.dispatched && due.wealth_stats.average_capital == 200 &&
            due.ranger_rating_places == std::vector<int>({3, 1, 2}) &&
            due.news_prune.removed == 1,
        "remaining steps publish dispatch, ranger and news results");

  RemainingTurnState not_due = turn_state(364, 6);
  const RemainingTurnResult not_due_result =
      apply_remaining_turn_steps(not_due);
  check(not_due_result.journal[3].status == RemainingStepStatus::kSkipped &&
            not_due_result.journal[5].status == RemainingStepStatus::kSkipped &&
            not_due.ranger_quotas == RangerQuotas{},
        "non-cadence turns skip price bands and ranger quotas");

  RemainingTurnState first = turn_state(365, 6);
  RemainingTurnState second = turn_state(365, 6);
  const RemainingTurnResult first_result = apply_remaining_turn_steps(first);
  const RemainingTurnResult second_result = apply_remaining_turn_steps(second);
  bool same_flags = first_result.journal.size() == second_result.journal.size();
  for (std::size_t i = 0; same_flags && i < first_result.journal.size(); ++i) {
    same_flags = first_result.journal[i].status ==
                 second_result.journal[i].status;
  }
  check(same_flags &&
            first.goods_market[0].average_price ==
                second.goods_market[0].average_price &&
            first.ranger_quotas == second.ranger_quotas &&
            first.dispatch.arrival_turn == second.dispatch.arrival_turn &&
            first.news_prune.removed == second.news_prune.removed,
        "remaining steps are deterministic for a fixed seed");
}

} // namespace

int main() {
  test_station_spawning();
  test_constellation_military_stats();
  test_price_bands();
  test_ranger_spawn_quotas();
  test_dispatch();
  test_ranger_wealth();
  test_ranger_strength();
  test_rating_places();
  test_news_prune();
  test_apply_remaining_turn_steps();
  return failures == 0 ? 0 : 1;
}
