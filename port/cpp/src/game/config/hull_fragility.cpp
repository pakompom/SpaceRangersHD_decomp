#include "srhd/game/config/hull_fragility.hpp"

#include "srhd/core/text.hpp"

#include <string>
#include <string_view>

namespace srhd::game::config {
namespace {

// ExtractDecimalToSingleW of source/core/EC_Str.pas:565, the same as the
// MicroModuls loader's helper: the integer part, then digits over ten per place,
// negated when a '-' appears.
float extract_decimal(std::string_view text) noexcept {
  std::size_t index = 0;
  float value = 0.0f;
  for (; index < text.size(); ++index) {
    const char character = text[index];
    if (character >= '0' && character <= '9') {
      value = value * 10.0f + static_cast<float>(character - '0');
    } else if (character == '.' || character == ',') {
      ++index;
      break;
    }
  }
  float divisor = 10.0f;
  for (; index < text.size(); ++index) {
    const char character = text[index];
    if (character >= '0' && character <= '9') {
      value += static_cast<float>(character - '0') / divisor;
      divisor *= 10.0f;
    }
  }
  for (const char character : text) {
    if (character == '-') {
      value = -value;
      break;
    }
  }
  return value;
}

float value_at(const std::string& csv, int index) {
  return extract_decimal(core::extract_delimited_part(csv, index, ","));
}

} // namespace

std::optional<item::HullFragilityTables> load_hull_fragility(
    const resources::ConfigTree& language,
    const std::vector<item::ModuleFragility>& modules) {
  const resources::ConfigTree* hull = language.find_block_by_path("Items.Hull");
  if (hull == nullptr) {
    return std::nullopt;
  }
  item::HullFragilityTables tables;
  tables.modules = modules;
  static constexpr const char* const k_damage_class_names[3] = {
      "Energy", "Splinter", "Missile"};
  for (int damage_class = 0; damage_class < 3; ++damage_class) {
    const std::string levels = hull->get_param_or(
        std::string("mFragilityByLevel") + k_damage_class_names[damage_class],
        "");
    const std::string owners = hull->get_param_or(
        std::string("mFragilityByOwner") + k_damage_class_names[damage_class],
        "");
    for (int level = 1; level <= 8; ++level) {
      tables.by_level[static_cast<std::size_t>(damage_class)]
                     [static_cast<std::size_t>(level - 1)] =
          value_at(levels, level - 1);
    }
    for (int owner = 0; owner < 8; ++owner) {
      tables.by_owner[static_cast<std::size_t>(damage_class)]
                     [static_cast<std::size_t>(owner)] = value_at(owners, owner);
    }
  }
  const std::string ship_types = hull->get_param_or("mFragilityByShipType", "");
  for (int hull_kind = 0; hull_kind < 11; ++hull_kind) {
    tables.by_hull_type[static_cast<std::size_t>(hull_kind)] =
        value_at(ship_types, hull_kind);
  }
  return tables;
}

} // namespace srhd::game::config