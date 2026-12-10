#pragma once

#include "srhd/resources/config_tree.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace srhd::game::config {

// WeaponDamageFlagNames of source/game/aConst.pas:1189, the 21 TDamageKind
// values a weapon's DamageSet parameter can name.  TDamageKind itself is sparse
// (aGalaxyStruct.pas:260), so the index is the bit position of the set.
inline constexpr std::size_t k_damage_flag_count = 21;

extern const std::array<std::string_view, k_damage_flag_count>
    k_damage_flag_names;

// The three TDamageKind values ClassifyWeaponDamageFlags (aConst.pas:3314)
// reduces a weapon's flag set to, and WeaponDamageClasses (aConst.pas:1194)
// maps each of them to the TEquipmentBonusKind slot a micro module feeds:
// bonWEnergy, bonWSplinter and bonWMissile, i.e. 9, 10 and 11.
inline constexpr std::size_t k_weapon_damage_class_count = 3;
inline constexpr std::size_t k_weapon_damage_class_first_bonus = 9;

inline constexpr std::uint32_t k_damage_flag_energy = 1u << 0;
inline constexpr std::uint32_t k_damage_flag_splinter = 1u << 1;
inline constexpr std::uint32_t k_damage_flag_missile = 1u << 2;

// TWeaponShotType (aGalaxyStruct.pas:122).  ApplyMicroModule,
// ApplySpecialMicroModule and TWeapon.Improve all treat the torpedo..rocket band
// as the missile-fed one.
inline constexpr std::uint8_t k_shot_type_normal = 0;
inline constexpr std::uint8_t k_shot_type_torpedo = 5;
inline constexpr std::uint8_t k_shot_type_rocket = 7;

// TWeaponAvailability (aGalaxyStruct.pas:136).  LoadWeaponConfiguration marks
// W13..W15 waNotSoldAndNodeRepair, and TShip.ImproveRandomEquipment excludes
// those from its improvement candidates.
inline constexpr std::int32_t k_availability_free = 0;
inline constexpr std::int32_t k_availability_pirate_only = 2;
inline constexpr std::int32_t k_availability_not_sold_and_node_repair = 4;

// One WeaponInfos row, the TWeaponInfo subset the D30 builtins read: the
// DamageFlags and ShotType a weapon's damage class and ammo band follow, the
// Availability its shop presence follows, and the two generated stats
// TWeapon.Improve scales.  The port has no WeaponInfos table of its own, so
// this is the configuration half of it, indexed by item type - t_Weapon1.
struct WeaponInfoTemplate {
  std::string config_name;         // ItemTypeNames[Kind], e.g. "W01".
  std::uint32_t damage_flags = 0;  // TDamageFlagSet.
  std::uint8_t shot_type = k_shot_type_normal;
  std::int32_t availability = k_availability_free;
  std::int32_t max_damage = 0;     // Info.MaxDamage, the improvement base.
  std::int32_t average_range = 0;  // Info.AverageRange, from AverageRadius.
  std::int32_t average_size = 0;   // Info.AverageSize, the generated weight base.
  double cost_factor = 0.0;        // Info.CostFactor, from kCost.
  // Info.ShotCount: one except in the chain/missile/rocket band, which takes
  // the digit run of the ShotType parameter.
  std::int32_t shot_count = 1;
};

// t_Weapon1..t_Weapon18; the block path of each is Items.Weapon.Stats.<n>,
// n = 1..18.
inline constexpr std::size_t k_weapon_info_count = 18;

// The TItemType the rows start at, t_Weapon1, so a row is indexed by
// item type - k_weapon_info_first_item_type.
inline constexpr std::size_t k_weapon_info_first_item_type = 50;

// LoadWeaponConfiguration of source/game/aConst.pas:2478, restricted to the
// subset above.  A tree without an Items.Weapon.Stats block yields an empty
// table, which is what a run without the localization data gets.
std::vector<WeaponInfoTemplate> load_weapon_templates(
    const resources::ConfigTree& language);

// ClassifyWeaponDamageFlags of aConst.pas:3314: the missile bit takes
// precedence over the splinter one and everything else reads as energy, so the
// result indexes WeaponDamageClasses and WeaponInfoTemplate's damage flags are
// the TDamageFlagSet bit positions.
inline constexpr std::size_t classify_weapon_damage_flags(
    std::uint32_t damage_flags) noexcept {
  if ((damage_flags & k_damage_flag_missile) != 0) {
    return 2;
  }
  if ((damage_flags & k_damage_flag_splinter) != 0) {
    return 1;
  }
  return 0;
}

// The TEquipmentBonusKind a weapon's damage class feeds.
inline constexpr std::size_t weapon_damage_bonus_kind(
    std::uint32_t damage_flags) noexcept {
  return k_weapon_damage_class_first_bonus + classify_weapon_damage_flags(
      damage_flags);
}

} // namespace srhd::game::config