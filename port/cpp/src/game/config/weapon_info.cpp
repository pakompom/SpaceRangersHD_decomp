#include "srhd/game/config/weapon_info.hpp"

#include "srhd/game/config/names.hpp"

#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace srhd::game::config {
namespace {

// Delphi Pos: a one-based substring search, so an empty needle matches at
// position one and a needle the value does not carry matches nowhere.
bool contains(std::string_view haystack, std::string_view needle) {
  return haystack.find(needle) != std::string_view::npos;
}

// ExtractDigitsToIntW of source/core/EC_Str.pas:539.
std::int32_t extract_digits(std::string_view text) noexcept {
  std::uint32_t value = 0;
  for (const char character : text) {
    if (character >= '0' && character <= '9') {
      value = value * 10u + static_cast<std::uint32_t>(character - '0');
    }
  }
  return static_cast<std::int32_t>(value);
}

// ExtractDecimalToSingleW of source/core/EC_Str.pas:565.
double extract_decimal(std::string_view text) {
  std::size_t index = 0;
  double value = 0.0;
  for (; index < text.size(); ++index) {
    const char character = text[index];
    if (character >= '0' && character <= '9') {
      value = value * 10.0 + (character - '0');
    } else if (character == '.' || character == ',') {
      ++index;
      break;
    }
  }
  double divisor = 10.0;
  for (; index < text.size(); ++index) {
    const char character = text[index];
    if (character >= '0' && character <= '9') {
      value += (character - '0') / divisor;
      divisor *= 10.0;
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

// SysUtils.StrToInt, which raises rather than answering zero.  The shipped
// configuration always carries the four parameters below, so the throw is a
// malformed-configuration guard rather than a data path.
std::int32_t parse_int(const std::string& raw, std::string_view what) {
  std::size_t index = 0;
  bool negative = false;
  if (index < raw.size() && (raw[index] == '+' || raw[index] == '-')) {
    negative = raw[index] == '-';
    ++index;
  }
  std::uint32_t magnitude = 0;
  std::size_t digits = 0;
  for (; index < raw.size(); ++index) {
    if (raw[index] < '0' || raw[index] > '9') {
      break;
    }
    magnitude = magnitude * 10u + static_cast<std::uint32_t>(raw[index] - '0');
    ++digits;
  }
  if (digits == 0) {
    throw std::runtime_error("Items.Weapon.Stats parameter is not a number: " +
                             std::string(what));
  }
  return negative ? -static_cast<std::int32_t>(magnitude)
                  : static_cast<std::int32_t>(magnitude);
}

} // namespace

const std::array<std::string_view, k_damage_flag_count> k_damage_flag_names = {
    "Energy",       "Splinter",    "Missile",      "Decelerate",
    "Destruct",     "Drain",       "Shock",        "Acid",
    "Magnetic",     "DecelerateA", "DecelerateAEx", "Undefendable",
    "NonLethal",    "ScanBonus",   "BonusToDamaged", "MoreDrop",
    "DropCargo",    "ReduceEngine", "BlockWeapon", "BlockDroid",
    "NoDelta"};

std::vector<WeaponInfoTemplate> load_weapon_templates(
    const resources::ConfigTree& language) {
  std::vector<WeaponInfoTemplate> result;
  const resources::ConfigTree* items = language.find_block("Items");
  if (items == nullptr) {
    return result;
  }
  const resources::ConfigTree* weapon = items->find_block("Weapon");
  if (weapon == nullptr) {
    return result;
  }
  const resources::ConfigTree* stats = weapon->find_block("Stats");
  if (stats == nullptr) {
    return result;
  }

  result.resize(k_weapon_info_count);
  for (std::size_t slot = 0; slot < k_weapon_info_count; ++slot) {
    // LoadWeaponConfiguration walks the weapon types through
    // GetItemTypeFromMask, which numbers them t_Weapon1..t_Weapon18 and reads
    // the matching Items.Weapon.Stats block, one-based.
    const resources::ConfigTree* block =
        stats->find_block(std::to_string(slot + 1));
    WeaponInfoTemplate info;
    info.config_name =
        std::string(k_item_type_names[k_weapon_info_first_item_type + slot]);
    if (block == nullptr) {
      result[slot] = std::move(info);
      continue;
    }
    const std::string damage_set = block->get_param_or("DamageSet", "");
    std::uint32_t flags = 0;
    for (std::size_t kind = 0; kind < k_damage_flag_count; ++kind) {
      // DecelerateA, DecelerateAEx and NonLethal are the three kinds the loop
      // of aConst.pas:2510 skips.
      if (kind == 9 || kind == 10 || kind == 12) {
        continue;
      }
      if (contains(damage_set, k_damage_flag_names[kind])) {
        flags |= 1u << kind;
      }
    }
    info.damage_flags = flags;

    const std::string shot_type = block->get_param_or("ShotType", "");
    std::uint8_t shot = k_shot_type_normal;
    if (contains(shot_type, "Splash")) {
      shot = 2;
    } else if (contains(shot_type, "Exploder")) {
      shot = 3;
    } else if (contains(shot_type, "AreaDamage")) {
      shot = 4;
    } else if (contains(shot_type, "Torpedo")) {
      shot = 5;
    } else if (contains(shot_type, "Missile")) {
      shot = 6;
    } else if (contains(shot_type, "Rocket")) {
      shot = 7;
    } else if (contains(shot_type, "Chain")) {
      shot = 1;
    }
    info.shot_type = shot;
    if (shot == 1 || shot == 6 || shot == 7) {
      // LoadWeaponConfiguration takes the digit run of ShotType for the chain,
      // missile and rocket kinds; every other kind keeps ShotCount = 1.
      info.shot_count = extract_digits(shot_type);
    }

    const std::string max_damage = block->get_param_or("MaxDamage", "");
    if (!max_damage.empty()) {
      info.max_damage = parse_int(max_damage, "MaxDamage");
    }
    const std::string average_radius = block->get_param_or("AverageRadius", "");
    if (!average_radius.empty()) {
      info.average_range = parse_int(average_radius, "AverageRadius");
    }
    const std::string average_size = block->get_param_or("AverageSize", "");
    if (!average_size.empty()) {
      info.average_size = parse_int(average_size, "AverageSize");
    }
    info.cost_factor = extract_decimal(block->get_param_or("kCost", "0"));
    result[slot] = std::move(info);
  }

  // The availability overrides of aConst.pas:2570: W13..W15 are repaired at a
  // node rather than sold, and W16..W18 belong to the pirate clan.
  for (std::size_t slot = 12; slot < 15; ++slot) {
    result[slot].availability = k_availability_not_sold_and_node_repair;
  }
  for (std::size_t slot = 15; slot < 18; ++slot) {
    result[slot].availability = k_availability_pirate_only;
  }
  return result;
}

} // namespace srhd::game::config