#include "srhd/game/config/hull_series.hpp"

#include "srhd/core/text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>

namespace srhd::game::config {
namespace {

int digits_at_end(const std::string& name) {
  int value = 0;
  std::size_t index = name.size();
  while (index > 0) {
    const char character = name[--index];
    if (character < '0' || character > '9') {
      break;
    }
  }
  for (std::size_t i = index; i < name.size(); ++i) {
    const char character = name[i];
    if (character >= '0' && character <= '9') {
      value = value * 10 + (character - '0');
    }
  }
  return value;
}

bool contains(const std::string& text, const char* needle) {
  return text.find(needle) != std::string::npos;
}

int int_param(const resources::ConfigTree& block, const char* name,
              int fallback) {
  const std::string value = block.get_param_or(name, "");
  return value.empty() ? fallback : std::atoi(value.c_str());
}

std::uint16_t owner_mask(const std::string& value) {
  if (value.empty() || value == "Any") {
    return 0x1F; // owners 0..4
  }
  std::uint16_t mask = 0;
  if (contains(value, "Maloc")) mask |= 1u << 0;
  if (contains(value, "Peleng")) mask |= 1u << 1;
  if (contains(value, "People")) mask |= 1u << 2;
  if (contains(value, "Fei")) mask |= 1u << 3;
  if (contains(value, "Gaal")) mask |= 1u << 4;
  return mask;
}

std::uint16_t ship_type_mask(const std::string& value) {
  if (value.empty() || value == "Any") {
    return 0x3F; // htRanger..htDiplomat
  }
  std::uint16_t mask = 0;
  if (contains(value, "Transport")) mask |= 1u << ht_transport;
  if (contains(value, "Liner")) mask |= 1u << ht_liner;
  if (contains(value, "Diplomat")) mask |= 1u << ht_diplomat;
  if (contains(value, "Ranger")) mask |= 1u << ht_ranger;
  if (contains(value, "Pirate")) mask |= 1u << ht_pirate;
  if (contains(value, "Warrior")) mask |= 1u << ht_warrior;
  if (contains(value, "Flagman")) mask |= 1u << ht_flagship;
  return mask;
}

// NextRandomIntRange on the non-chaotic branch: the seed advances first.
std::uint32_t advance_seed(std::uint32_t seed) {
  const std::uint32_t old = seed;
  seed = seed * 7981u + 567u + seed / 7981u;
  if (seed == old) {
    seed = seed * 7281u + 517u + seed / 7181u;
  }
  return seed;
}

int next_int(std::uint32_t& seed, int low, int high) {
  seed = advance_seed(seed);
  const int base = low < high ? low : high;
  const std::uint32_t span =
      static_cast<std::uint32_t>(low < high ? high - low + 1 : low - high + 1);
  return static_cast<int>(seed % span) + base;
}

double next_unit(std::uint32_t& seed) {
  const std::uint32_t old = seed;
  seed = seed * 7981u + 5671u;
  if (seed == old) {
    seed = seed * 5331u + 3417u;
  }
  return static_cast<double>(seed % 10011001u) / 10011001.0;
}

double remap_clamped(double value, double in_min, double in_max, double out_min,
                     double out_max) {
  if (!(value > in_min)) return out_min;
  if (!(value < in_max)) return out_max;
  return ((value - in_min) / (in_max - in_min)) * (out_max - out_min) + out_min;
}

} // namespace

std::optional<HullSeriesTable> load_hull_series(
    const resources::ConfigTree& language) {
  const resources::ConfigTree* block = language.find_block_by_path("HullType");
  if (block == nullptr) {
    return std::nullopt;
  }
  HullSeriesTable table;
  for (const resources::ConfigEntry& entry : block->entries()) {
    if (entry.kind != resources::ConfigEntryKind::kBlock || entry.child == nullptr) {
      continue;
    }
    if (entry.name == "HullOldfag") {
      continue;
    }
    const resources::ConfigTree& series = *entry.child;
    HullSeriesDefinition definition;
    definition.system_name = entry.name;
    definition.sort_key = digits_at_end(entry.name);
    definition.allowed_owners = owner_mask(series.get_param_or("Race", ""));
    definition.allowed_ship_types =
        ship_type_mask(series.get_param_or("ShipType", ""));
    definition.slot_bonuses[2] = int_param(series, "Radar", 0);
    definition.slot_bonuses[3] = int_param(series, "Scaner", 0);
    definition.slot_bonuses[4] = int_param(series, "Droid", 0);
    definition.slot_bonuses[5] = int_param(series, "Hook", 0);
    definition.slot_bonuses[6] = int_param(series, "Def", 0);
    definition.slot_bonuses[7] = int_param(series, "Weapon", 0);
    definition.slot_bonuses[8] = int_param(series, "Artefact", 0);
    definition.slot_bonuses[9] = int_param(series, "Forsage", 0);
    definition.size_percent = int_param(series, "Size", 100);
    definition.cost_percent = int_param(series, "Cost", 100);
    definition.fragility_factor = int_param(series, "Fragility", 100) * 0.01;
    definition.year = int_param(series, "Year", 0);
    definition.probability_weight = int_param(series, "Probability", 1);
    table.series.push_back(std::move(definition));
  }
  std::stable_sort(table.series.begin(), table.series.end(),
                   [](const HullSeriesDefinition& a,
                      const HullSeriesDefinition& b) {
                     return a.sort_key < b.sort_key;
                   });
  return table;
}

int select_hull_series(const HullSeriesTable& table, int owner, int hull_type,
                       int minimum_rarity, int maximum_rarity, int tech_level,
                       std::uint32_t& random_state) {
  const int count = static_cast<int>(table.series.size());
  if (count <= 0) {
    return -1;
  }
  std::vector<int> indices(static_cast<std::size_t>(count));
  for (int i = 0; i < count; ++i) {
    indices[static_cast<std::size_t>(i)] = i;
    const int j = next_int(random_state, 0, count - 1);
    if (j < i) {
      std::swap(indices[static_cast<std::size_t>(j)],
                indices[static_cast<std::size_t>(i)]);
    }
  }
  for (int i = 0; i < count; ++i) {
    const int index = indices[static_cast<std::size_t>(i)];
    const HullSeriesDefinition& definition =
        table.series[static_cast<std::size_t>(index)];
    if ((definition.allowed_owners & (1u << owner)) == 0 ||
        (definition.allowed_ship_types & (1u << hull_type)) == 0) {
      continue;
    }
    const int year_limit =
        static_cast<int>(std::lround(remap_clamped(tech_level, 2, 8, 0, 80))) +
        next_int(random_state, 0, 20);
    if (definition.year > year_limit) {
      continue;
    }
    if (definition.probability_weight < minimum_rarity ||
        definition.probability_weight > maximum_rarity) {
      continue;
    }
    if (next_unit(random_state) <= 1.0 / definition.probability_weight) {
      return index;
    }
  }
  return -1;
}

} // namespace srhd::game::config
