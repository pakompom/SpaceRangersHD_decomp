#include "srhd/game/turn_extra/turn_extra.hpp"

#include "srhd/core/rng.hpp"
#include "srhd/game/simulation/detail/random.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

namespace srhd::game::turn_extra {
namespace {

int round_half_even(double value) noexcept {
  const double lower = std::floor(value);
  const double fraction = value - lower;
  const int rounded = static_cast<int>(lower);
  if (fraction > 0.5) return rounded + 1;
  if (fraction < 0.5) return rounded;
  return rounded % 2 == 0 ? rounded : rounded + 1;
}

std::int64_t round_half_even_64(double value) noexcept {
  const double lower = std::floor(value);
  const double fraction = value - lower;
  const std::int64_t rounded = static_cast<std::int64_t>(lower);
  if (fraction > 0.5) return rounded + 1;
  if (fraction < 0.5) return rounded;
  return rounded % 2 == 0 ? rounded : rounded + 1;
}

double remap_clamped(double value, double in_min, double in_max,
                     double out_min, double out_max) noexcept {
  if (!(value > in_min)) return out_min;
  if (!(value < in_max)) return out_max;
  return ((value - in_min) / (in_max - in_min)) * (out_max - out_min) + out_min;
}

double seeded_unit_float(std::uint32_t seed) noexcept {
  return static_cast<double>(
             core::seeded_random_int_range(1, 1000, seed)) /
         1000.0;
}

int scale_goods_value(int base, std::int32_t current_turn,
                      const GoodsPriceConfig& config, double minimum,
                      double maximum) noexcept {
  const double scaled = remap_clamped(
      static_cast<double>(current_turn),
      static_cast<double>(config.inflation_start_turn),
      static_cast<double>(config.inflation_end_turn),
      static_cast<double>(base) * minimum, static_cast<double>(base) * maximum);
  return round_half_even(scaled);
}

} // namespace

StationSpawningOutput process_station_spawning(
    const StationSpawningInput& input) noexcept {
  StationSpawningOutput output;
  std::uint32_t seed = input.random_state;
  output.random_state = seed;

  if (simulation::detail::next_unit_float(seed) < 0.3) {
    output.random_state = seed;
    return output;
  }

  for (int kind = k_station_type_first; kind <= k_station_type_last; ++kind) {
    int present = 0;
    for (const ConstellationSnapshot& constellation : input.constellations) {
      if (constellation.visible &&
          constellation.ship_type_counts[static_cast<std::size_t>(kind)] > 0) {
        ++present;
      }
    }
    if (present == 0 && simulation::detail::next_unit_float(seed) < 0.3) {
      output.replenish_type = kind;
      output.random_state = seed;
      return output;
    }
  }

  const std::int64_t turn = static_cast<std::int64_t>(input.current_turn) + 100;
  const int fallback =
      static_cast<int>(turn % 7) + k_station_type_first;
  output.replenish_type = fallback;
  output.random_state = seed;
  return output;
}

MilitaryStatsOutput update_constellation_military_stats(
    const std::vector<ConstellationSnapshot>& constellations) noexcept {
  MilitaryStatsOutput output;
  output.constellation_counts.reserve(constellations.size());
  for (const ConstellationSnapshot& constellation : constellations) {
    ShipTypeCounts counts{};
    for (const ShipTypeCounts& star : constellation.stars) {
      for (std::size_t kind = 0; kind < k_ship_type_count; ++kind) {
        counts[kind] += star[kind];
      }
    }
    for (std::size_t kind = 0; kind < k_ship_type_count; ++kind) {
      output.global_counts[kind] += counts[kind];
    }
    output.constellation_counts.push_back(counts);
  }
  return output;
}

bool is_goods_price_band_turn(std::int32_t current_turn) noexcept {
  return current_turn % 365 == 0;
}

bool is_ranger_quota_turn(std::int32_t current_turn,
                          std::uint32_t generation_seed) noexcept {
  const std::int64_t sum =
      static_cast<std::int64_t>(current_turn) +
      static_cast<std::int64_t>(static_cast<std::int32_t>(generation_seed));
  return sum % 7 == 0;
}

int scale_int_by_tech_level(int at_level_two, int at_level_seven,
                            std::uint8_t tech_level) noexcept {
  return round_half_even(remap_clamped(static_cast<double>(tech_level), 2.0,
                                       7.0, static_cast<double>(at_level_two),
                                       static_cast<double>(at_level_seven)));
}

GoodsMarket compute_global_goods_price_bands(
    const GoodsMarket& base, std::int32_t current_turn,
    const GoodsPriceConfig& config) noexcept {
  GoodsMarket result{};
  for (std::size_t good = 0; good < k_goods_count; ++good) {
    GoodsInfo& entry = result[good];
    const GoodsInfo& source = base[good];
    entry.min_price = scale_goods_value(source.min_price, current_turn, config,
                                        config.inflation_min,
                                        config.inflation_max);
    entry.average_price =
        scale_goods_value(source.average_price, current_turn, config,
                          config.inflation_min, config.inflation_max);
    entry.max_price = scale_goods_value(source.max_price, current_turn, config,
                                        config.inflation_min,
                                        config.inflation_max);
    entry.base_stock = scale_goods_value(source.base_stock, current_turn,
                                         config, config.stock_min,
                                         config.stock_max);

    const int spread = entry.average_price - entry.min_price;
    const int squeeze = round_half_even(
        static_cast<double>(spread) * config.market_price_band_squeeze);
    entry.min_price += squeeze;
    if (entry.min_price >= entry.average_price - 1) {
      entry.min_price = entry.average_price - 2;
    }
    entry.max_price -= squeeze;
    if (entry.max_price <= entry.average_price + 1) {
      entry.max_price = entry.average_price + 2;
    }
  }
  return result;
}

RangerQuotas compute_ranger_spawn_quotas(
    const RangerQuotaInput& input) noexcept {
  RangerQuotas quotas{};
  const double denominator =
      static_cast<double>(input.coalition_aggression) * 0.0625 + 0.5;
  const int ratio = round_half_even(18.0 / denominator);
  if (ratio <= 0) return quotas;

  std::array<int, k_race_count> counts = input.counts;
  int total = 0;
  for (const int count : counts) total += count;
  if (total < 3) return quotas;

  for (std::size_t race = 0; race < k_race_count; ++race) {
    const int share = counts[race] / ratio;
    quotas[race] = share - input.recruits[race];
    counts[race] -= share * ratio;
    total -= share * ratio;
  }

  int extra = total / ratio;
  if (total - extra * ratio >= 3) ++extra;

  std::array<std::size_t, k_race_count> order{0, 1, 2, 3, 4};
  std::array<int, k_race_count> sorted = counts;
  for (std::size_t i = 0; i + 1 < k_race_count; ++i) {
    for (std::size_t j = i + 1; j < k_race_count; ++j) {
      if (sorted[i] < sorted[j]) {
        std::swap(order[i], order[j]);
        std::swap(sorted[i], sorted[j]);
      }
    }
  }

  const int limit = std::min(extra - 1, static_cast<int>(k_race_count) - 1);
  for (int i = 0; i <= limit; ++i) {
    quotas[order[static_cast<std::size_t>(i)]] += 1;
  }
  return quotas;
}

DispatchOutput try_dispatch_military_base_to_enemy_star(
    const DispatchInput& input) noexcept {
  DispatchOutput output;
  const DispatchConfig& config = input.config;
  if (input.military_base_in_transit ||
      input.current_turn < config.minimum_turn ||
      config.turn_multiple == 0 ||
      input.current_turn % config.turn_multiple != 0) {
    return output;
  }

  const std::uint32_t turn =
      static_cast<std::uint32_t>(input.current_turn);
  const std::uint32_t gate_seed =
      input.generation_seed * turn +
      static_cast<std::uint32_t>(input.stars_in_battle);
  if (seeded_unit_float(gate_seed) < config.initial_roll_threshold) {
    return output;
  }

  std::optional<std::size_t> station_index;
  for (std::size_t i = 0; i < input.stations.size(); ++i) {
    const DispatchStation& station = input.stations[i];
    if (!station.has_military_base || station.dominator_presence) continue;
    const std::uint32_t roll_seed =
        (input.generation_seed +
         static_cast<std::uint32_t>(station.star_index)) *
        turn * station.star_generation_seed;
    if (seeded_unit_float(roll_seed) < config.station_roll_threshold) continue;
    if (station.in_transit_or_script_controlled) continue;
    station_index = i;
    break;
  }
  if (!station_index.has_value() ||
      input.total_military_bases < config.minimum_military_bases) {
    return output;
  }

  const int minimum_distance =
      scale_int_by_tech_level(config.tech_distance_at_level_two,
                              config.tech_distance_at_level_seven,
                              input.tech_level);
  std::optional<std::size_t> target_index;
  for (std::size_t i = 0; i < input.targets.size(); ++i) {
    const DispatchTarget& target = input.targets[i];
    if (!target.constellation_visible || target.constellation_id_20 ||
        target.constellation_military_bases > 0 ||
        target.control_faction != simulation::Faction::kDominators ||
        target.ship_count > target.kling_count ||
        target.kling_count < config.minimum_kling_count ||
        target.military_base_assigned || target.liberation_group_targeting) {
      continue;
    }
    const std::uint32_t roll_seed =
        (input.generation_seed +
         static_cast<std::uint32_t>(target.star_index)) *
        turn * target.star_generation_seed;
    if (seeded_unit_float(roll_seed) < config.target_roll_threshold) continue;
    if (simulation::point_distance(input.stations[*station_index].position,
                                   target.position) <
        static_cast<double>(minimum_distance)) {
      continue;
    }
    target_index = i;
    break;
  }
  if (!target_index.has_value() || !input.research_planet.coalition_owned) {
    return output;
  }

  const std::uint32_t planet_seed = turn * input.research_planet.generation_seed;
  const int warrior_count = core::seeded_random_int_range(
      config.minimum_warriors, config.maximum_warriors, planet_seed);
  const std::uint32_t flight_seed =
      turn + input.research_planet.generation_seed;

  output.dispatched = true;
  output.station_index = station_index;
  output.target_index = target_index;
  output.warrior_count = warrior_count;
  if (warrior_count > 0 && input.research_planet.race_id >= 0 &&
      static_cast<std::size_t>(input.research_planet.race_id) < k_race_count &&
      input.ranger_spawn_quotas[static_cast<std::size_t>(
          input.research_planet.race_id)] > 0) {
    output.flagship_count = 1;
  }
  output.arrival_turn = input.current_turn + core::seeded_random_int_range(
      config.minimum_flight_turns, config.maximum_flight_turns, flight_seed);
  return output;
}

RangerWealthOutput refresh_ranger_wealth_stats(
    const RangerWealthInput& input) noexcept {
  RangerWealthOutput output;
  if (input.special_simulation_mode) {
    output.average_capital = 100000000;
    return output;
  }
  if (input.rangers.empty()) return output;

  std::int64_t total = 0;
  int count = 0;
  for (std::size_t i = 0; i < input.rangers.size(); ++i) {
    const WealthRanger& ranger = input.rangers[i];
    if (ranger.excluded) continue;
    total += ranger.calculated_wealth;
    ++count;
    if (output.max_wealth < ranger.wealth || !output.wealthiest_ranger) {
      output.max_wealth = ranger.wealth;
      output.wealthiest_ranger = i;
    }
  }
  if (input.coalition_defeated_turn != 0) {
    for (const WealthShip& ship : input.pirate_ships) {
      total += ship.wealth;
      ++count;
    }
  }
  if (count == 0) {
    output.count_zero = true;
    return output;
  }

  const std::int64_t average =
      round_half_even_64(static_cast<double>(total) / static_cast<double>(count));
  output.average_capital =
      average > k_max_int32 ? static_cast<std::int64_t>(k_max_int32) : average;
  return output;
}

RangerStrengthOutput refresh_ranger_strength_stats(
    const RangerStrengthInput& input) noexcept {
  RangerStrengthOutput output;
  if (input.rangers.empty()) return output;

  double total = 0.0;
  int count = 0;
  for (std::size_t i = 0; i < input.rangers.size(); ++i) {
    const StrengthRanger& ranger = input.rangers[i];
    if (ranger.excluded) continue;
    total += ranger.strength;
    if (output.best_strength < ranger.strength ||
        !output.strongest_ranger.has_value()) {
      output.best_strength = ranger.strength;
      output.strongest_ranger = i;
    }
    ++count;
  }
  if (input.coalition_defeated_turn != 0) {
    for (const StrengthShip& ship : input.pirate_ships) {
      total += ship.strength;
      if (output.best_strength < ship.strength) {
        output.best_strength = ship.strength;
      }
      ++count;
    }
  }
  if (count == 0) {
    output.count_zero = true;
    return output;
  }
  output.average_strength = total / static_cast<double>(count);
  return output;
}

std::vector<int> refresh_ranger_rating_places(
    const std::vector<RatingRanger>& rangers) {
  std::vector<std::size_t> order(rangers.size());
  for (std::size_t i = 0; i < rangers.size(); ++i) order[i] = i;

  for (std::size_t i = 0; i < rangers.size(); ++i) {
    for (std::size_t j = i; j < rangers.size(); ++j) {
      if (rangers[order[i]].total_experience <
          rangers[order[j]].total_experience) {
        std::swap(order[i], order[j]);
      }
    }
  }

  std::vector<int> places(rangers.size());
  for (std::size_t i = 0; i < order.size(); ++i) {
    places[order[i]] = static_cast<int>(i) + 1;
  }
  return places;
}

PlanetNewsPruneOutput prune_planet_news(
    const std::vector<PlanetNewsEntry>& news,
    std::int32_t current_turn) noexcept {
  PlanetNewsPruneOutput output;
  output.keep.assign(news.size(), true);
  const std::int64_t threshold =
      static_cast<std::int64_t>(current_turn) - 30;
  for (std::size_t i = news.size(); i-- > 0;) {
    if (static_cast<std::int64_t>(news[i].turn) < threshold) {
      output.keep[i] = false;
      ++output.removed;
    }
  }
  return output;
}

std::size_t RemainingTurnResult::executed_count() const noexcept {
  return static_cast<std::size_t>(std::count_if(
      journal.begin(), journal.end(), [](const RemainingStepRecord& record) {
        return record.status == RemainingStepStatus::kExecuted;
      }));
}

std::size_t RemainingTurnResult::skipped_count() const noexcept {
  return journal.size() - executed_count();
}

RemainingTurnResult apply_remaining_turn_steps(RemainingTurnState& state) {
  RemainingTurnResult result;
  const auto record = [&result](int stage, const char* name, bool executed) {
    result.journal.push_back(
        {stage, name, executed ? RemainingStepStatus::kExecuted
                               : RemainingStepStatus::kSkipped});
  };

  StationSpawningInput spawning;
  spawning.constellations = state.constellations;
  spawning.random_state = state.random_state;
  spawning.current_turn = state.current_turn;
  const StationSpawningOutput spawning_output =
      process_station_spawning(spawning);
  state.random_state = spawning_output.random_state;
  state.station_replenish_type = spawning_output.replenish_type;
  record(8, "station_spawning", spawning_output.replenish_type.has_value());

  const MilitaryStatsOutput military =
      update_constellation_military_stats(state.constellations);
  state.constellation_ship_type_counts = military.constellation_counts;
  state.ship_type_counts = military.global_counts;
  record(9, "constellation_military_stats", true);

  record(10, "counters", false);

  if (is_goods_price_band_turn(state.current_turn)) {
    state.goods_market = compute_global_goods_price_bands(
        state.goods_base, state.current_turn, state.goods_config);
    record(10, "goods_price_bands", true);
  } else {
    record(10, "goods_price_bands", false);
  }

  record(11, "equipment_cache", false);

  if (is_ranger_quota_turn(state.current_turn, state.generation_seed)) {
    state.ranger_quotas = compute_ranger_spawn_quotas(state.ranger_quota_input);
    record(12, "ranger_spawn_quotas", true);
  } else {
    record(12, "ranger_spawn_quotas", false);
  }

  record(17, "wingmen_pending", false);
  record(18, "wingman_penalty", false);
  record(19, "event_prune", false);
  record(20, "tech_refresh", false);

  DispatchInput dispatch = state.dispatch_input;
  dispatch.current_turn = state.current_turn;
  dispatch.generation_seed = state.generation_seed;
  dispatch.tech_level = state.tech_level;
  dispatch.ranger_spawn_quotas = state.ranger_quotas;
  state.dispatch = try_dispatch_military_base_to_enemy_star(dispatch);
  record(21, "dispatch_military_base", state.dispatch.dispatched);

  RangerWealthInput wealth = state.wealth_input;
  wealth.coalition_defeated_turn = state.coalition_defeated_turn;
  wealth.special_simulation_mode = state.special_simulation;
  state.wealth_stats = refresh_ranger_wealth_stats(wealth);
  record(22, "ranger_wealth_stats", true);

  RangerStrengthInput strength = state.strength_input;
  strength.coalition_defeated_turn = state.coalition_defeated_turn;
  state.strength_stats = refresh_ranger_strength_stats(strength);
  record(23, "ranger_strength_stats", true);

  state.ranger_rating_places = refresh_ranger_rating_places(state.rating_rangers);
  record(24, "ranger_rating_places", true);

  state.news_prune = prune_planet_news(state.planet_news, state.current_turn);
  record(25, "prune_planet_news", state.news_prune.removed > 0);

  record(26, "check_memory_usage", false);
  return result;
}

} // namespace srhd::game::turn_extra
