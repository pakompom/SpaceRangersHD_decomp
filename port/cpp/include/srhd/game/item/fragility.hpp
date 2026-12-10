#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace srhd::game::item {

// TWeaponDamageClass (aConst.pas:117).
enum class DamageClass : std::uint8_t {
  kEnergy = 0,
  kSplinter = 1,
  kMissile = 2,
};

// The three TDamageKind bits ClassifyWeaponDamageFlags reads (aGalaxyStruct.pas:260).
inline constexpr std::uint32_t k_damage_flag_energy = 1u << 0;
inline constexpr std::uint32_t k_damage_flag_splinter = 1u << 1;
inline constexpr std::uint32_t k_damage_flag_missile = 1u << 2;

// TEquipment.ExtraSpecials entry; ModuleIndexPlusOne is already 1-based.
struct ExtraSpecialCount {
  std::int32_t module_index_plus_one = 0;
  std::int32_t count = 0;
};

// The TMicroModuleInfo fragility fields a hull or equipment reads.  `modules`
// tables are in the sorted MicroModuls order.
struct ModuleFragility {
  float factor = 1.0f;                             // FragilityFactor
  std::array<float, 3> by_class{1.0f, 1.0f, 1.0f}; // FragilityFactorByDamageClass
};

struct HullFragilityFields {
  std::int32_t hull_type = 0;             // THull.HullType, 0..10
  std::int32_t tech_level = 0;            // THull.TechLevel, 1..8
  std::int32_t owner = 6;                 // TEquipment.OwnerId, 0..7
  bool pirate_built = false;              // THull.PirateBuilt
  std::int32_t hull_series = -1;          // THull.HullSeries, -1 = none
  std::int32_t micro_module_index = 0;    // 1-based, 0 = none
  std::int32_t special_module_index = 0;  // 1-based, 0 = none
  const ExtraSpecialCount* extra_specials = nullptr;
  std::size_t extra_special_count = 0;
};

struct HullFragilityTables {
  std::array<float, 11> by_hull_type{};             // [HullType]
  std::array<std::array<float, 8>, 3> by_level{};   // [class][level - 1]
  std::array<std::array<float, 8>, 3> by_owner{};   // [class][OwnerId]
  std::vector<std::array<float, 3>> by_series;      // [HullSeries][class]
  std::vector<ModuleFragility> modules;             // sorted MicroModuls
};

// ClassifyWeaponDamageFlags: missile > splinter > energy; zero flags read as
// energy.  hull_fragility handles the empty-set average itself.
DamageClass classify_weapon_damage_flags(std::uint32_t flags) noexcept;

// One THull.GetFragilityFactor pass.  Returns 0 for an out-of-range index.
float hull_fragility_for_class(const HullFragilityFields& hull,
                               DamageClass damage_class,
                               const HullFragilityTables& tables) noexcept;

// THull.GetFragilityFactor: an empty flag set averages the three fully multiplied
// class factors; any other set reads one class.  Computed in float like Single.
double hull_fragility(const HullFragilityFields& hull,
                      std::uint32_t damage_flags,
                      const HullFragilityTables& tables) noexcept;

// TEquipment.GetFragilityFactor (aItem.pas:1680): a different formula that ignores
// the damage flags and uses the scalar module FragilityFactor.
struct EquipmentFragilityFields {
  std::int32_t owner = 6;                // 0..7
  std::int32_t micro_module_index = 0;   // 1-based
  std::int32_t special_module_index = 0; // 1-based
  const ExtraSpecialCount* extra_specials = nullptr;
  std::size_t extra_special_count = 0;
};

// OwnerInfo[OwnerId].EquipmentDurabilityFactor (aConst.pas:801-865).
inline constexpr std::array<float, 8> k_owner_equipment_durability_factor{
    0.7f, 0.9f, 1.0f, 1.15f, 1.3f, 1.0f, 1.0f, 1.0f};

float equipment_fragility(const EquipmentFragilityFields& item,
                          const std::vector<ModuleFragility>& modules,
                          const std::array<float, 8>& owner_durability =
                              k_owner_equipment_durability_factor) noexcept;

} // namespace srhd::game::item