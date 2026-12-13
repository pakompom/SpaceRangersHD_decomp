#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "srhd/game/simulation/turn_core.hpp"
#include "srhd/resources/byte_buffer.hpp"

namespace srhd::game::turn_extra {

constexpr std::size_t k_ship_type_count = 14;
constexpr std::size_t k_goods_count = 8;
constexpr std::size_t k_race_count = 5;
constexpr int k_station_type_first = 6;
constexpr int k_station_type_last = 12;
constexpr std::int32_t k_max_int32 = 2147483647;

using ShipTypeCounts = std::array<int, k_ship_type_count>;

struct ConstellationSnapshot {
  bool visible = false;
  ShipTypeCounts ship_type_counts{};
  std::vector<ShipTypeCounts> stars;
};

struct StationSpawningInput {
  std::vector<ConstellationSnapshot> constellations;
  std::uint32_t random_state = 0;
  std::int32_t current_turn = 0;
};

struct StationSpawningOutput {
  std::optional<int> replenish_type;
  std::uint32_t random_state = 0;
};

StationSpawningOutput process_station_spawning(
    const StationSpawningInput& input) noexcept;

struct MilitaryStatsOutput {
  std::vector<ShipTypeCounts> constellation_counts;
  ShipTypeCounts global_counts{};
};

MilitaryStatsOutput update_constellation_military_stats(
    const std::vector<ConstellationSnapshot>& constellations) noexcept;

struct GoodsPriceConfig {
  std::int32_t inflation_start_turn = 1000;
  std::int32_t inflation_end_turn = 10000;
  double inflation_min = 1.0;
  double inflation_max = 1.0;
  double stock_min = 1.0;
  double stock_max = 1.0;
  double market_price_band_squeeze = 0.0;
};

struct GoodsInfo {
  std::int32_t min_price = 0;
  std::int32_t average_price = 0;
  std::int32_t max_price = 0;
  std::int32_t base_stock = 0;
};

using GoodsMarket = std::array<GoodsInfo, k_goods_count>;

bool is_goods_price_band_turn(std::int32_t current_turn) noexcept;

bool is_ranger_quota_turn(std::int32_t current_turn,
                          std::uint32_t generation_seed) noexcept;

int scale_int_by_tech_level(int at_level_two, int at_level_seven,
                            std::uint8_t tech_level) noexcept;

GoodsMarket compute_global_goods_price_bands(
    const GoodsMarket& base, std::int32_t current_turn,
    const GoodsPriceConfig& config) noexcept;

struct RangerQuotaInput {
  std::array<int, k_race_count> counts{};
  std::array<int, k_race_count> recruits{};
  int coalition_aggression = 8;
};

using RangerQuotas = std::array<int, k_race_count>;

RangerQuotas compute_ranger_spawn_quotas(const RangerQuotaInput& input) noexcept;

struct DispatchConfig {
  std::int32_t minimum_turn = 300;
  std::int32_t turn_multiple = 133;
  double initial_roll_threshold = 0.5;
  double station_roll_threshold = 0.2;
  double target_roll_threshold = 0.7;
  int minimum_military_bases = 2;
  int minimum_kling_count = 5;
  int tech_distance_at_level_two = 30;
  int tech_distance_at_level_seven = 60;
  int minimum_warriors = 4;
  int maximum_warriors = 6;
  int minimum_flight_turns = 30;
  int maximum_flight_turns = 40;
};

struct DispatchStation {
  int star_index = 0;
  bool has_military_base = false;
  bool dominator_presence = false;
  bool in_transit_or_script_controlled = false;
  std::uint32_t star_generation_seed = 0;
  simulation::Point position{};
};

struct DispatchTarget {
  int star_index = 0;
  bool constellation_visible = false;
  bool constellation_id_20 = false;
  int constellation_military_bases = 0;
  simulation::Faction control_faction = simulation::Faction::kCoalition;
  int ship_count = 0;
  int kling_count = 0;
  bool military_base_assigned = false;
  bool liberation_group_targeting = false;
  std::uint32_t star_generation_seed = 0;
  simulation::Point position{};
};

struct DispatchResearchPlanet {
  bool coalition_owned = true;
  int race_id = 0;
  std::uint32_t generation_seed = 0;
};

struct DispatchInput {
  std::int32_t current_turn = 0;
  std::uint32_t generation_seed = 0;
  std::int32_t stars_in_battle = 0;
  bool military_base_in_transit = false;
  std::uint8_t tech_level = 0;
  int total_military_bases = 0;
  RangerQuotas ranger_spawn_quotas{};
  std::vector<DispatchStation> stations;
  std::vector<DispatchTarget> targets;
  DispatchResearchPlanet research_planet{};
  DispatchConfig config{};
};

struct DispatchOutput {
  bool dispatched = false;
  std::optional<std::size_t> station_index;
  std::optional<std::size_t> target_index;
  int warrior_count = 0;
  int flagship_count = 0;
  std::int32_t arrival_turn = 0;
};

DispatchOutput try_dispatch_military_base_to_enemy_star(
    const DispatchInput& input) noexcept;

struct WealthRanger {
  bool excluded = false;
  std::int64_t calculated_wealth = 0;
  std::int64_t wealth = 0;
};

struct WealthShip {
  std::int64_t wealth = 0;
};

struct RangerWealthInput {
  std::vector<WealthRanger> rangers;
  std::vector<WealthShip> pirate_ships;
  std::int32_t coalition_defeated_turn = 0;
  bool special_simulation_mode = false;
};

struct RangerWealthOutput {
  std::int64_t average_capital = 0;
  std::int64_t max_wealth = 0;
  std::optional<std::size_t> wealthiest_ranger;
  bool count_zero = false;
};

RangerWealthOutput refresh_ranger_wealth_stats(
    const RangerWealthInput& input) noexcept;

struct StrengthRanger {
  bool excluded = false;
  double strength = 0.0;
};

struct StrengthShip {
  double strength = 0.0;
};

struct RangerStrengthInput {
  std::vector<StrengthRanger> rangers;
  std::vector<StrengthShip> pirate_ships;
  std::int32_t coalition_defeated_turn = 0;
};

struct RangerStrengthOutput {
  double best_strength = 0.0;
  std::optional<std::size_t> strongest_ranger;
  double average_strength = 0.0;
  bool count_zero = false;
};

RangerStrengthOutput refresh_ranger_strength_stats(
    const RangerStrengthInput& input) noexcept;

struct RatingRanger {
  double total_experience = 0.0;
};

std::vector<int> refresh_ranger_rating_places(
    const std::vector<RatingRanger>& rangers);

struct PlanetNewsEntry {
  std::int32_t turn = 0;
};

struct PlanetNewsPruneOutput {
  std::vector<bool> keep;
  std::size_t removed = 0;
};

PlanetNewsPruneOutput prune_planet_news(
    const std::vector<PlanetNewsEntry>& news, std::int32_t current_turn) noexcept;

enum class RemainingStepStatus : std::uint8_t { kSkipped = 0, kExecuted = 1 };

struct RemainingStepRecord {
  int stage = 0;
  std::string name;
  RemainingStepStatus status = RemainingStepStatus::kSkipped;
};

struct RemainingTurnResult {
  std::vector<RemainingStepRecord> journal;

  std::size_t executed_count() const noexcept;
  std::size_t skipped_count() const noexcept;
};

struct RemainingTurnState {
  std::int32_t current_turn = 0;
  std::uint32_t generation_seed = 0;
  std::uint32_t random_state = 0;
  std::uint8_t tech_level = 0;
  std::int32_t coalition_defeated_turn = 0;
  bool special_simulation = false;

  std::vector<ConstellationSnapshot> constellations;
  GoodsMarket goods_base{};
  GoodsPriceConfig goods_config{};
  RangerQuotaInput ranger_quota_input{};
  DispatchInput dispatch_input{};
  RangerWealthInput wealth_input{};
  RangerStrengthInput strength_input{};
  std::vector<RatingRanger> rating_rangers;
  std::vector<PlanetNewsEntry> planet_news;

  ShipTypeCounts ship_type_counts{};
  std::vector<ShipTypeCounts> constellation_ship_type_counts;
  GoodsMarket goods_market{};
  RangerQuotas ranger_quotas{};
  std::optional<int> station_replenish_type;
  DispatchOutput dispatch;
  RangerWealthOutput wealth_stats;
  RangerStrengthOutput strength_stats;
  std::vector<int> ranger_rating_places;
  PlanetNewsPruneOutput news_prune;
};

RemainingTurnResult apply_remaining_turn_steps(RemainingTurnState& state);

// The versioned blob of the remaining-turn state.  The runtime save carries
// the state, so a save/load round trip keeps the turn the runtime is on.
inline constexpr std::uint32_t kRemainingSaveVersion = 1;

void write_remaining_state(const RemainingTurnState& state,
                           srhd::resources::ByteBuffer& out);
RemainingTurnState read_remaining_state(srhd::resources::ByteBuffer& reader);

} // namespace srhd::game::turn_extra
