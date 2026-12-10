#pragma once

#include "srhd/resources/config_tree.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace srhd::game::config {

// THullShipType (aGalaxyStruct.pas:52), distinct from TShip.TypeId.
inline constexpr int ht_ranger = 0;
inline constexpr int ht_warrior = 1;
inline constexpr int ht_pirate = 2;
inline constexpr int ht_transport = 3;
inline constexpr int ht_liner = 4;
inline constexpr int ht_diplomat = 5;
inline constexpr int ht_flagship = 9;

// THullTypeInfo subset (aConst.pas:1201) loaded from the HullType blocks.
struct HullSeriesDefinition {
  std::string system_name;
  int sort_key = 0;
  std::uint16_t allowed_owners = 0;      // bitmask of owner 0..4
  std::uint16_t allowed_ship_types = 0;  // bitmask of ht_* 0..9
  std::array<int, 11> slot_bonuses{};
  int size_percent = 100;
  int cost_percent = 100;
  double fragility_factor = 1.0;
  std::array<double, 3> fragility_by_class{1.0, 1.0, 1.0};
  int year = 0;
  int probability_weight = 1;
};

struct HullSeriesTable {
  std::vector<HullSeriesDefinition> series;
};

// LoadHullSeriesConfiguration (aConst.pas:3087): the HullType blocks, minus
// HullOldfag, sorted by the numeric suffix of the block name.
std::optional<HullSeriesTable> load_hull_series(
    const resources::ConfigTree& language);

// TGalaxy.SelectHullSeries (aGalaxy.pas:8640): a zero-based series index or -1,
// advancing `random_state` exactly as the original.  `owner` and `hull_type` are
// the ht_* / owner ids; `tech_level` feeds the year remap.
int select_hull_series(const HullSeriesTable& table, int owner, int hull_type,
                       int minimum_rarity, int maximum_rarity, int tech_level,
                       std::uint32_t& random_state);

} // namespace srhd::game::config
