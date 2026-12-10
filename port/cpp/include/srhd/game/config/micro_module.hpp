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

// TItemTypeSelection of source/game/aConst.pas:292, a Delphi `set of 0..79`:
// ten bytes whose bits 76..79 are storage only and carry no TItemType.
inline constexpr std::size_t k_item_type_selection_bytes = 10;
inline constexpr std::size_t k_item_type_selection_last = 79;

using ItemTypeSelection = std::array<std::uint8_t, k_item_type_selection_bytes>;

// `ItemType in Mask` for the set above.
inline constexpr bool item_type_in_selection(const ItemTypeSelection& mask,
                                             std::size_t item_type) noexcept {
  if (item_type > k_item_type_selection_last) {
    return false;
  }
  return (mask[item_type / 8] & (1u << (item_type % 8))) != 0;
}

// `Owner in TOwnerMask`, a `set of 0..7`.
inline constexpr bool owner_in_mask(std::uint8_t mask, std::size_t owner) noexcept {
  return owner < 8 && (mask & (1u << owner)) != 0;
}

// CountItemTypesInMask of aConst.pas:3281: bits 0..75 only.
std::int32_t count_item_types_in_mask(const ItemTypeSelection& mask);

// GetItemTypeFromMask of aConst.pas:3294: a one-based selected-bit index among
// types 0..75, or k_item_type_none when the index is past the end.
inline constexpr std::size_t k_item_type_none = 76;
std::size_t item_type_at_mask_index(const ItemTypeSelection& mask,
                                    std::int32_t index);

// One entry of MicroModuleTemplates, the dynamic array of TMicroModuleInfo
// declared at source/game/aConst.pas:1216.  The native record is 0x124 bytes
// and also carries the graphics and fragility fields; this is the script-visible
// subset the D27 builtins and the D30 equipment bindings read.
//
// Text is UTF-8.  The native record is WideString, so ConfigNameHash would
// need the UTF-16LE form of config_name; nothing in the ported subset reads it,
// and the port adds it when a save has to resolve a stored template index.
struct MicroModuleTemplate {
  std::int32_t config_number = 0; // ExtractDigitsToIntW of the block name.
  std::string config_name;        // MicroModuls block name, e.g. "350".
  std::int32_t priority = 100;    // Priority parameter, 100 when absent.
  bool special_only = false;      // Special parameter, non-zero when set.
  std::string name;               // Name parameter.
  std::string custom_tag;         // CustomTag parameter, empty when absent.
  std::array<std::int32_t, kEquipmentBonusKindCount> stat_bonus{};
  // Text and ExText hold the joined occurrences of those parameters, exactly
  // what ReadMicroModuleParam returns and LocalizedColorText of aConst.pas:2031
  // would read back.  The <br>/<ll>/<clr>/<clrEnd>/<Player> expansion is not
  // applied here; localized_color_text does it, so the record stays the raw
  // configuration string.
  std::string text;
  std::string ex_text;
  bool separated_numbers = false; // SeparatedNumbers parameter.
  bool racial_restriction = false; // RacialRestriction parameter.
  std::string color;              // Color parameter, empty when absent.
  // D51: the fragility fields THull.GetFragilityFactor reads.  Fragility is the
  // configured percent over 100; Fragility<Class> falls back to it when absent.
  float fragility_factor = 1.0f;
  std::array<float, 3> fragility_by_damage_class{1.0f, 1.0f, 1.0f};

  // D30: the configuration half of the TMicroModuleInfo fields the equipment
  // bindings read.  The native record also carries the graphic and fragility
  // fields (KindGraph, MissileGraph, ShotVisual, HullGraphSizePercent,
  // FragilityFactor...), which stay out of this subset.
  ItemTypeSelection allowed_item_types{}; // Equipments, the item types a module fits.
  std::uint16_t offer_station_types = 0;  // Ruins, a TShipTypeMask (`set of 0..15`).
  // OfferStationNames, the Ruins tokens wrapped as the original stores them:
  // '<' + join(tokens, '>,<') + '>', which is '<>' when the block names none.
  // The SpecialToEquipment filter tests it against '<>' to mean "offered
  // somewhere at all".
  std::string offer_station_names;
  std::uint8_t allowed_hull_owner_mask = 0;      // Owner, a TOwnerMask (`set of 0..7`).
  std::uint8_t allowed_dominator_series_mask = 0; // Blazer/Keller/Terron mask.
  std::string allowed_custom_hull_factions;       // Owner leftovers, comma-joined.
  std::string allowed_custom_weapon_types;        // Equipments leftovers, or "Any".
  std::string custom_faction;                     // CustomFaction parameter.
  bool on_planets = false;                        // OnPlanets parameter.
  bool blocks_micro_module_slot = false;          // BlockMM parameter.
  bool blocks_special_slot = false;               // BlockImp parameter.
  std::int32_t cost_percent = 100;                // Cost parameter.
  std::int32_t size_percent = 100;                // Size parameter.
  std::uint32_t weapon_damage_flags = 0;          // WeaponMods, a TDamageFlagSet.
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

// LocalizedColorText of source/game/aConst.pas:2031, the half that works on an
// already-joined string: it expands <br>, <ll>, <Player>, <clr> and <clrEnd>,
// and does nothing at all when the text carries no '<'.  The count-and-join
// half belongs to the loader, which fills MicroModuleTemplate::text.
//
// `player_name` stands in for GetPlayer.Name; an empty name skips the <Player>
// replacement, which is what GetPlayer = nil does.  The port has no TPlayer, so
// callers pass the player ship's name.
std::string localized_color_text(std::string_view text,
                                 std::string_view player_name);

// GetMicroModuleInfoText of source/game/aItem.pas:5247.  Expands every <bonXxx>
// token of the template's Text with its configured value; the two Akrin kinds
// are stored scaled by 100 and print as a decimal fraction, which is why the
// loader keeps that scaling.  `color_tag` wraps each replacement.
std::string micro_module_info_text(const MicroModuleTemplate& template_info,
                                   std::string_view color_tag,
                                   std::string_view player_name);

// GetMicroModuleTextColorTag of source/game/aItem.pas:5316: the block's Color
// parameter when it sets one, <color=255,167,84> otherwise.
std::string micro_module_text_color_tag(const MicroModuleTemplate& template_info);

// The description SF_BonusText builds for a stack of `count` modules: the
// ExText block with <ExCount> and, when the block sets SeparatedNumbers, every
// scaled bonus token.  Both blocks are absent from the shipped Eng
// configuration, so this answers the empty string there.
std::string micro_module_bonus_text(const MicroModuleTemplate& template_info,
                                    int count, std::string_view player_name);

} // namespace srhd::game::config