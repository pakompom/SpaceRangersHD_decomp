#include "srhd/game/turn_extra/turn_extra.hpp"

#include "srhd/core/rng.hpp"
#include "srhd/game/save_load.hpp"
#include "srhd/game/simulation/detail/random.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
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

namespace {

// The helpers of the blob.  The layout is private to the module and carries a
// version word, so a save written by another version is rejected instead of
// being read into a state that does not mean anything.
[[noreturn]] void corrupt(const char* message) {
  throw srhd::game::SaveFormatError(message);
}

template <typename T, std::size_t N>
void write_array(srhd::resources::ByteBuffer& out, const std::array<T, N>& values) {
  for (const T& value : values) {
    out.add_i32(static_cast<std::int32_t>(value));
  }
}

template <typename T, std::size_t N>
std::array<T, N> read_array(srhd::resources::ByteBuffer& reader) {
  std::array<T, N> values{};
  for (std::size_t index = 0; index < N; ++index) {
    values[index] = static_cast<T>(reader.get_i32());
  }
  return values;
}

void write_ship_type_counts(srhd::resources::ByteBuffer& out,
                             const ShipTypeCounts& counts) {
  write_array(out, counts);
}

ShipTypeCounts read_ship_type_counts(srhd::resources::ByteBuffer& reader) {
  return read_array<int, k_ship_type_count>(reader);
}

void write_goods_market(srhd::resources::ByteBuffer& out, const GoodsMarket& market) {
  for (const GoodsInfo& entry : market) {
    out.add_i32(entry.min_price);
    out.add_i32(entry.average_price);
    out.add_i32(entry.max_price);
    out.add_i32(entry.base_stock);
  }
}

GoodsMarket read_goods_market(srhd::resources::ByteBuffer& reader) {
  GoodsMarket market{};
  for (GoodsInfo& entry : market) {
    entry.min_price = reader.get_i32();
    entry.average_price = reader.get_i32();
    entry.max_price = reader.get_i32();
    entry.base_stock = reader.get_i32();
  }
  return market;
}

} // namespace

void write_remaining_state(const RemainingTurnState& state,
                           srhd::resources::ByteBuffer& out) {
  out.add_u32(kRemainingSaveVersion);
  out.add_i32(state.current_turn);
  out.add_u32(state.generation_seed);
  out.add_u32(state.random_state);
  out.add_byte(state.tech_level);
  out.add_i32(state.coalition_defeated_turn);
  out.add_bool(state.special_simulation);

  out.add_u32(static_cast<std::uint32_t>(state.constellations.size()));
  for (const ConstellationSnapshot& constellation : state.constellations) {
    out.add_bool(constellation.visible);
    write_ship_type_counts(out, constellation.ship_type_counts);
    out.add_u32(static_cast<std::uint32_t>(constellation.stars.size()));
    for (const ShipTypeCounts& star : constellation.stars) {
      write_ship_type_counts(out, star);
    }
  }

  write_goods_market(out, state.goods_base);
  out.add_i32(state.goods_config.inflation_start_turn);
  out.add_i32(state.goods_config.inflation_end_turn);
  out.add_f64(state.goods_config.inflation_min);
  out.add_f64(state.goods_config.inflation_max);
  out.add_f64(state.goods_config.stock_min);
  out.add_f64(state.goods_config.stock_max);
  out.add_f64(state.goods_config.market_price_band_squeeze);

  write_array(out, state.ranger_quota_input.counts);
  write_array(out, state.ranger_quota_input.recruits);
  out.add_i32(state.ranger_quota_input.coalition_aggression);

  out.add_i32(state.dispatch_input.current_turn);
  out.add_u32(state.dispatch_input.generation_seed);
  out.add_i32(state.dispatch_input.stars_in_battle);
  out.add_bool(state.dispatch_input.military_base_in_transit);
  out.add_byte(state.dispatch_input.tech_level);
  out.add_i32(state.dispatch_input.total_military_bases);
  write_array(out, state.dispatch_input.ranger_spawn_quotas);
  out.add_u32(static_cast<std::uint32_t>(state.dispatch_input.stations.size()));
  for (const DispatchStation& station : state.dispatch_input.stations) {
    out.add_i32(station.star_index);
    out.add_bool(station.has_military_base);
    out.add_bool(station.dominator_presence);
    out.add_bool(station.in_transit_or_script_controlled);
    out.add_u32(station.star_generation_seed);
    out.add_f64(station.position.x);
    out.add_f64(station.position.y);
  }
  out.add_u32(static_cast<std::uint32_t>(state.dispatch_input.targets.size()));
  for (const DispatchTarget& target : state.dispatch_input.targets) {
    out.add_i32(target.star_index);
    out.add_bool(target.constellation_visible);
    out.add_bool(target.constellation_id_20);
    out.add_i32(target.constellation_military_bases);
    out.add_i32(static_cast<std::int32_t>(target.control_faction));
    out.add_i32(target.ship_count);
    out.add_i32(target.kling_count);
    out.add_bool(target.military_base_assigned);
    out.add_bool(target.liberation_group_targeting);
    out.add_u32(target.star_generation_seed);
    out.add_f64(target.position.x);
    out.add_f64(target.position.y);
  }
  out.add_bool(state.dispatch_input.research_planet.coalition_owned);
  out.add_i32(state.dispatch_input.research_planet.race_id);
  out.add_u32(state.dispatch_input.research_planet.generation_seed);
  out.add_i32(state.dispatch_input.config.minimum_turn);
  out.add_i32(state.dispatch_input.config.turn_multiple);
  out.add_f64(state.dispatch_input.config.initial_roll_threshold);
  out.add_f64(state.dispatch_input.config.station_roll_threshold);
  out.add_f64(state.dispatch_input.config.target_roll_threshold);
  out.add_i32(state.dispatch_input.config.minimum_military_bases);
  out.add_i32(state.dispatch_input.config.minimum_kling_count);
  out.add_i32(state.dispatch_input.config.tech_distance_at_level_two);
  out.add_i32(state.dispatch_input.config.tech_distance_at_level_seven);
  out.add_i32(state.dispatch_input.config.minimum_warriors);
  out.add_i32(state.dispatch_input.config.maximum_warriors);
  out.add_i32(state.dispatch_input.config.minimum_flight_turns);
  out.add_i32(state.dispatch_input.config.maximum_flight_turns);

  out.add_i32(state.wealth_input.coalition_defeated_turn);
  out.add_bool(state.wealth_input.special_simulation_mode);
  out.add_u32(static_cast<std::uint32_t>(state.wealth_input.rangers.size()));
  for (const WealthRanger& ranger : state.wealth_input.rangers) {
    out.add_bool(ranger.excluded);
    out.add_i64(ranger.calculated_wealth);
    out.add_i64(ranger.wealth);
  }
  out.add_u32(static_cast<std::uint32_t>(state.wealth_input.pirate_ships.size()));
  for (const WealthShip& ship : state.wealth_input.pirate_ships) {
    out.add_i64(ship.wealth);
  }

  out.add_i32(state.strength_input.coalition_defeated_turn);
  out.add_u32(static_cast<std::uint32_t>(state.strength_input.rangers.size()));
  for (const StrengthRanger& ranger : state.strength_input.rangers) {
    out.add_bool(ranger.excluded);
    out.add_f64(ranger.strength);
  }
  out.add_u32(static_cast<std::uint32_t>(state.strength_input.pirate_ships.size()));
  for (const StrengthShip& ship : state.strength_input.pirate_ships) {
    out.add_f64(ship.strength);
  }

  out.add_u32(static_cast<std::uint32_t>(state.rating_rangers.size()));
  for (const RatingRanger& ranger : state.rating_rangers) {
    out.add_i32(ranger.total_experience);
  }

  out.add_u32(static_cast<std::uint32_t>(state.planet_news.size()));
  for (const PlanetNewsEntry& entry : state.planet_news) {
    out.add_i32(entry.turn);
  }

  write_ship_type_counts(out, state.ship_type_counts);
  out.add_u32(static_cast<std::uint32_t>(state.constellation_ship_type_counts.size()));
  for (const ShipTypeCounts& counts : state.constellation_ship_type_counts) {
    write_ship_type_counts(out, counts);
  }

  write_goods_market(out, state.goods_market);
  write_array(out, state.ranger_quotas);

  out.add_bool(state.station_replenish_type.has_value());
  out.add_i32(state.station_replenish_type.value_or(0));

  out.add_bool(state.dispatch.dispatched);
  out.add_bool(state.dispatch.station_index.has_value());
  out.add_i32(static_cast<std::int32_t>(
      state.dispatch.station_index.value_or(0)));
  out.add_bool(state.dispatch.target_index.has_value());
  out.add_i32(static_cast<std::int32_t>(
      state.dispatch.target_index.value_or(0)));
  out.add_i32(state.dispatch.warrior_count);
  out.add_i32(state.dispatch.flagship_count);
  out.add_i32(state.dispatch.arrival_turn);

  out.add_i64(state.wealth_stats.average_capital);
  out.add_i64(state.wealth_stats.max_wealth);
  out.add_bool(state.wealth_stats.wealthiest_ranger.has_value());
  out.add_i32(static_cast<std::int32_t>(
      state.wealth_stats.wealthiest_ranger.value_or(0)));
  out.add_bool(state.wealth_stats.count_zero);

  out.add_f64(state.strength_stats.best_strength);
  out.add_bool(state.strength_stats.strongest_ranger.has_value());
  out.add_i32(static_cast<std::int32_t>(
      state.strength_stats.strongest_ranger.value_or(0)));

  out.add_u32(static_cast<std::uint32_t>(state.ranger_rating_places.size()));
  for (const int place : state.ranger_rating_places) {
    out.add_i32(place);
  }

  out.add_u32(static_cast<std::uint32_t>(state.news_prune.keep.size()));
  for (const bool keep : state.news_prune.keep) {
    out.add_bool(keep);
  }
  out.add_u32(static_cast<std::uint32_t>(state.news_prune.removed));
}

RemainingTurnState read_remaining_state(srhd::resources::ByteBuffer& reader) {
  if (reader.get_u32() != kRemainingSaveVersion) {
    corrupt("remaining turn state: unknown save version");
  }
  RemainingTurnState state;
  state.current_turn = reader.get_i32();
  state.generation_seed = reader.get_u32();
  state.random_state = reader.get_u32();
  state.tech_level = reader.get_byte();
  state.coalition_defeated_turn = reader.get_i32();
  state.special_simulation = reader.get_bool();

  const auto constellation_count = reader.get_u32();
  state.constellations.resize(constellation_count);
  for (ConstellationSnapshot& constellation : state.constellations) {
    constellation.visible = reader.get_bool();
    constellation.ship_type_counts = read_ship_type_counts(reader);
    const auto star_count = reader.get_u32();
    constellation.stars.resize(star_count);
    for (ShipTypeCounts& star : constellation.stars) {
      star = read_ship_type_counts(reader);
    }
  }

  state.goods_base = read_goods_market(reader);
  state.goods_config.inflation_start_turn = reader.get_i32();
  state.goods_config.inflation_end_turn = reader.get_i32();
  state.goods_config.inflation_min = reader.get_f64();
  state.goods_config.inflation_max = reader.get_f64();
  state.goods_config.stock_min = reader.get_f64();
  state.goods_config.stock_max = reader.get_f64();
  state.goods_config.market_price_band_squeeze = reader.get_f64();

  state.ranger_quota_input.counts =
      read_array<int, k_race_count>(reader);
  state.ranger_quota_input.recruits =
      read_array<int, k_race_count>(reader);
  state.ranger_quota_input.coalition_aggression = reader.get_i32();

  state.dispatch_input.current_turn = reader.get_i32();
  state.dispatch_input.generation_seed = reader.get_u32();
  state.dispatch_input.stars_in_battle = reader.get_i32();
  state.dispatch_input.military_base_in_transit = reader.get_bool();
  state.dispatch_input.tech_level = reader.get_byte();
  state.dispatch_input.total_military_bases = reader.get_i32();
  state.dispatch_input.ranger_spawn_quotas =
      read_array<int, k_race_count>(reader);
  const auto station_count = reader.get_u32();
  state.dispatch_input.stations.resize(station_count);
  for (DispatchStation& station : state.dispatch_input.stations) {
    station.star_index = reader.get_i32();
    station.has_military_base = reader.get_bool();
    station.dominator_presence = reader.get_bool();
    station.in_transit_or_script_controlled = reader.get_bool();
    station.star_generation_seed = reader.get_u32();
    station.position.x = reader.get_f64();
    station.position.y = reader.get_f64();
  }
  const auto target_count = reader.get_u32();
  state.dispatch_input.targets.resize(target_count);
  for (DispatchTarget& target : state.dispatch_input.targets) {
    target.star_index = reader.get_i32();
    target.constellation_visible = reader.get_bool();
    target.constellation_id_20 = reader.get_bool();
    target.constellation_military_bases = reader.get_i32();
    target.control_faction =
        static_cast<simulation::Faction>(reader.get_i32());
    target.ship_count = reader.get_i32();
    target.kling_count = reader.get_i32();
    target.military_base_assigned = reader.get_bool();
    target.liberation_group_targeting = reader.get_bool();
    target.star_generation_seed = reader.get_u32();
    target.position.x = reader.get_f64();
    target.position.y = reader.get_f64();
  }
  state.dispatch_input.research_planet.coalition_owned = reader.get_bool();
  state.dispatch_input.research_planet.race_id = reader.get_i32();
  state.dispatch_input.research_planet.generation_seed = reader.get_u32();
  state.dispatch_input.config.minimum_turn = reader.get_i32();
  state.dispatch_input.config.turn_multiple = reader.get_i32();
  state.dispatch_input.config.initial_roll_threshold = reader.get_f64();
  state.dispatch_input.config.station_roll_threshold = reader.get_f64();
  state.dispatch_input.config.target_roll_threshold = reader.get_f64();
  state.dispatch_input.config.minimum_military_bases = reader.get_i32();
  state.dispatch_input.config.minimum_kling_count = reader.get_i32();
  state.dispatch_input.config.tech_distance_at_level_two = reader.get_i32();
  state.dispatch_input.config.tech_distance_at_level_seven = reader.get_i32();
  state.dispatch_input.config.minimum_warriors = reader.get_i32();
  state.dispatch_input.config.maximum_warriors = reader.get_i32();
  state.dispatch_input.config.minimum_flight_turns = reader.get_i32();
  state.dispatch_input.config.maximum_flight_turns = reader.get_i32();

  state.wealth_input.coalition_defeated_turn = reader.get_i32();
  state.wealth_input.special_simulation_mode = reader.get_bool();
  const auto wealth_ranger_count = reader.get_u32();
  state.wealth_input.rangers.resize(wealth_ranger_count);
  for (WealthRanger& ranger : state.wealth_input.rangers) {
    ranger.excluded = reader.get_bool();
    ranger.calculated_wealth = reader.get_i64();
    ranger.wealth = reader.get_i64();
  }
  const auto wealth_ship_count = reader.get_u32();
  state.wealth_input.pirate_ships.resize(wealth_ship_count);
  for (WealthShip& ship : state.wealth_input.pirate_ships) {
    ship.wealth = reader.get_i64();
  }

  state.strength_input.coalition_defeated_turn = reader.get_i32();
  const auto strength_ranger_count = reader.get_u32();
  state.strength_input.rangers.resize(strength_ranger_count);
  for (StrengthRanger& ranger : state.strength_input.rangers) {
    ranger.excluded = reader.get_bool();
    ranger.strength = reader.get_f64();
  }
  const auto strength_ship_count = reader.get_u32();
  state.strength_input.pirate_ships.resize(strength_ship_count);
  for (StrengthShip& ship : state.strength_input.pirate_ships) {
    ship.strength = reader.get_f64();
  }

  const auto rating_count = reader.get_u32();
  state.rating_rangers.resize(rating_count);
  for (RatingRanger& ranger : state.rating_rangers) {
    ranger.total_experience = reader.get_i32();
  }

  const auto news_count = reader.get_u32();
  state.planet_news.resize(news_count);
  for (PlanetNewsEntry& entry : state.planet_news) {
    entry.turn = reader.get_i32();
  }

  state.ship_type_counts = read_ship_type_counts(reader);
  const auto constellation_counts_size = reader.get_u32();
  state.constellation_ship_type_counts.resize(constellation_counts_size);
  for (ShipTypeCounts& counts : state.constellation_ship_type_counts) {
    counts = read_ship_type_counts(reader);
  }

  state.goods_market = read_goods_market(reader);
  state.ranger_quotas = read_array<int, k_race_count>(reader);

  // The optional fields always carry their payload, so the reader consumes it
  // in both cases and the stream stays in step with the writer.
  const bool has_replenish = reader.get_bool();
  const int replenish = reader.get_i32();
  state.station_replenish_type =
      has_replenish ? std::optional<int>(replenish) : std::nullopt;

  state.dispatch.dispatched = reader.get_bool();
  const bool has_station = reader.get_bool();
  const int station = reader.get_i32();
  state.dispatch.station_index =
      has_station ? std::optional<std::size_t>(
                        static_cast<std::size_t>(station))
                  : std::nullopt;
  const bool has_target = reader.get_bool();
  const int target = reader.get_i32();
  state.dispatch.target_index =
      has_target ? std::optional<std::size_t>(
                       static_cast<std::size_t>(target))
                 : std::nullopt;
  state.dispatch.warrior_count = reader.get_i32();
  state.dispatch.flagship_count = reader.get_i32();
  state.dispatch.arrival_turn = reader.get_i32();

  state.wealth_stats.average_capital = reader.get_i64();
  state.wealth_stats.max_wealth = reader.get_i64();
  const bool has_wealthiest = reader.get_bool();
  const int wealthiest = reader.get_i32();
  state.wealth_stats.wealthiest_ranger =
      has_wealthiest ? std::optional<std::size_t>(
                           static_cast<std::size_t>(wealthiest))
                     : std::nullopt;
  state.wealth_stats.count_zero = reader.get_bool();

  state.strength_stats.best_strength = reader.get_f64();
  const bool has_strongest = reader.get_bool();
  const int strongest = reader.get_i32();
  state.strength_stats.strongest_ranger =
      has_strongest ? std::optional<std::size_t>(
                          static_cast<std::size_t>(strongest))
                    : std::nullopt;

  const auto places_count = reader.get_u32();
  state.ranger_rating_places.resize(places_count);
  for (int& place : state.ranger_rating_places) {
    place = reader.get_i32();
  }

  const auto keep_count = reader.get_u32();
  state.news_prune.keep.resize(keep_count);
  for (std::size_t index = 0; index < keep_count; ++index) {
    state.news_prune.keep[index] = reader.get_bool();
  }
  state.news_prune.removed = reader.get_u32();
  return state;
}

} // namespace srhd::game::turn_extra
