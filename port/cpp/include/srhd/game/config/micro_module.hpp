#pragma once

#include "srhd/resources/config_tree.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace srhd::game::config {

// TEquipmentBonusKind of source/game/aConst.pas:14 and TEquipmentBonuses at
// aConst.pas:59, in declaration order.
inline constexpr std::size_t kEquipmentBonusKindCount = 43;

enum class EquipmentBonusKind : std::uint8_t {
  kHull = 0,
  kFuel = 1,
  kSpeed = 2,
  kJump = 3,
  kRadar = 4,
  kScan = 5,
  kDroid = 6,
  kHook = 7,
  kDef = 8,
  kWeaponEnergy = 9,
  kWeaponSplinter = 10,
  kWeaponMissile = 11,
  kWeaponRadius = 12,
  kSlotRadar = 13,
  kSlotScanner = 14,
  kSlotDroid = 15,
  kSlotHook = 16,
  kSlotDef = 17,
  kSlotWeapon = 18,
  kSlotArt = 19,
  kSlotForsage = 20,
  kHookRadius = 21,
  kSkill1 = 22,
  kSkill2 = 23,
  kSkill3 = 24,
  kSkill4 = 25,
  kSkill5 = 26,
  kSkill6 = 27,
  kMass = 28,
  kExtraAkrinEff = 29,
  kExtraAkrinPenalty = 30,
  kAmmo = 31,
  kShots = 32,
  kMissileSpeed = 33,
  kShotSpeed = 34,
  kHookMaxSpeed = 35,
  kHookMinSpeed = 36,
  kStimCapacity = 37,
  kZonds = 38,
  kAttacks = 39,
  kResistAsteroid = 40,
  kAiValue = 41,
  kNull = 42
};

// EquipmentBonusNames[0..42] of source/game/aConst.pas:1270.  LoadMicroModule-
// Configuration reads StatBonuses through these parameter names, and
// SF_BonusText expands them as <bonXxx> tokens in the configured description.
extern const std::array<std::string_view, kEquipmentBonusKindCount>
    kEquipmentBonusNames;

// One entry of MicroModuleTemplates, the dynamic array of TMicroModuleInfo
// declared at source/game/aConst.pas:1216.  The native record is 0x124 bytes
// and also carries the graphics, fragility, ownership and offer-station fields;
// this is the script-visible subset the D27 builtins read, and the remaining
// fields land with equipment creation.
//
// Text is UTF-8.  The native record is WideString, so ConfigNameHash would
// need the UTF-16LE form of config_name; nothing in the D27 subset reads it,
// and the port adds it when a save has to resolve a stored template index.
struct MicroModuleTemplate {
  std::int32_t config_number = 0; // ExtractDigitsToIntW of the block name.
  std::string config_name;        // MicroModuls block name, e.g. "350".
  std::int32_t priority = 100;    // Priority parameter, 100 when absent.
  bool special_only = false;      // Special parameter, non-zero when set.
  std::string name;               // Name parameter.
  std::string custom_tag;         // CustomTag parameter, empty when absent.
  std::array<std::int32_t, kEquipmentBonusKindCount> stat_bonus{};
};

// LoadMicroModuleConfiguration of source/game/aConst.pas:2582, restricted to
// the subset above.  `language` is the decoded CFG/<Lang>/Lang.dat tree; a tree
// without a MicroModuls block yields an empty table, which is what a run
// without the localization data gets.
//
// Templates come back in the order the original sorts them into: ascending
// ConfigNumber, and the original's bubble sort is stable, so blocks sharing a
// ConfigNumber keep their block order.
std::vector<MicroModuleTemplate> load_micro_module_templates(
    const resources::ConfigTree& language);

} // namespace srhd::game::config