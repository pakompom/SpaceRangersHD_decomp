#pragma once

#include "srhd/game/config/micro_module.hpp"
#include "srhd/game/config/weapon_info.hpp"
#include "srhd/game/config/equipment_config.hpp"
#include "srhd/game/config/hull_series.hpp"
#include "srhd/game/economy/economy.hpp"
#include "srhd/game/item/fragility.hpp"
#include "srhd/game/script/scr.hpp"
#include "srhd/game/script_fun/scope_constants.hpp"
#include "srhd/script/builtins.hpp"
#include "srhd/script/program.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace srhd::game::script_fun {

// .scr code and localized texts are UTF-16; the script engine works on
// std::string (UTF-8).  Script code fixtures are therefore converted with
// ToUtf8 before being handed to srhd::script::Program, and every string a
// builtin produces is converted back with ToUtf16 before it is recorded.
std::string ToUtf8(const std::u16string& text);
std::u16string ToUtf16(const std::string& text);

// TGoodsIndex = 0..7 (source/game/aGalaxyStruct.pas): every goods table of
// the game is an eight slot array.
inline constexpr std::size_t k_goods_slot_count = 8;

// TStationType = station_ranger_center..station_custom
// (source/game/aGalaxyStruct.pas): the ship kinds BuildRuins accepts.
inline constexpr std::int32_t k_station_type_first = 6;
inline constexpr std::int32_t k_station_type_last = 13;

// Planetary goods slot.  Mirrors models::PlanetGoodsEntry - a copy of the
// fields, not a dependency: this layer links only srhd_script.  TRuins.ShopGoods
// is the same record without the two tick counters, which stay zero there.
struct PlanetGoodsSlot {
  std::int32_t count = 0;
  float price_state = 0.0f;
  std::int32_t purchase_price = 0;
  std::int32_t base_sale_price = 0;
  std::uint8_t scarcity_ticks = 0;
  std::uint8_t surplus_ticks = 0;
};

// Ship hold goods slot.  Mirrors models::CargoGoodsEntry.
struct CargoGoodsSlot {
  std::int32_t count = 0;
  std::int32_t total_cost = 0;
  std::int32_t purchased_count = 0;
  std::int32_t purchased_total_cost = 0;
};

// GoodsMarket[] row: the source/game/aConst.pas TGoodsInfo fields the goods
// builtins read.
struct GoodsMarketRow {
  std::int32_t base_stock = 0;
  std::int32_t min_price = 0;
  std::int32_t average_price = 0;
  std::int32_t max_price = 0;
};

// D22 object model.  The original passes TObject pointers around, so
// SF_Name/SF_ShortName/SF_SetName/Dialog know the kind of their argument by
// its class.  The port has separate vectors, so every object also gets a
// handle: the 1-based index into ScriptFunState::objects.  Handles are the
// only values scripts pass between bindings; the per-collection `id` stays
// kind-local and is what the vectors are indexed with.
enum class ScriptObjectKind {
  kNone = 0,
  kStar,
  kPlanet,
  kShip,
  kItem,          // TScriptItem: the quest-engine binding of an item
  kPhysicalItem,  // TItem: what the Create* bindings of D24 hand back
  kHole,          // THole: the tunneling points of D38
  kConstellation, // TConstellation: the sector graph of D44
};

struct ScriptObject {
  ScriptObjectKind kind = ScriptObjectKind::kNone;
  std::uint32_t id = 0;       // 1-based index inside the kind's vector
  std::u16string name;        // TShip.Name / TPlanet.Name / TStar.Name
  std::u16string short_name;  // TItem.GetShortName source; empty = name
};

// TScriptItem / TUselessItem: an item the mission script created.  The port
// keeps no item table, so an item is a name plus the script item and place
// handles UselessItemCreate was called with; since D24 it can also wrap the
// physical TItem a Create* binding produced (ScriptItemObject).
struct ScriptItemInfo {
  std::uint32_t id = 0;
  std::u16string name;
  std::int32_t script_item = -1;  // handle of the binding item, -1 = none
  std::int32_t place = -1;        // TScriptPlace index, -1 = unplaced
  // D24: TScriptItem.Item, the handle of the physical TItem this binding
  // wraps; 0 = nil, which is what ItemExist/LinkItemToScript test.
  std::uint32_t item = 0;
  // D24: TScriptItem.CanSell, which CanSellItem reads and writes and the shop
  // screens consult; LinkItemToScript's fresh-binding form sets it true
  // (aScriptFun.pas:5308).
  bool can_sell = false;
};

// D24 item model.  TItem is a class hierarchy in source/game/aItem.pas:
//
//   TItem
//     TGoods
//     TEquipment
//       TEquipmentWithActCode -> TArtefact -> TArtefactCustom
//                              TUselessItem
//       TWeapon -> TCustomWeapon
//       TCountableItem -> TProtoplasm
//       THull, TFuelTanks, TEngine, TRadar, TScaner, TRepairRobot, TCargoHook,
//       TDefGenerator, TCistern, TSatellite, TMicroModule, TTreasureMap
//
// Only TGoods descends from TItem without going through TEquipment, so
// `Item is TEquipment` holds for every class the port creates except goods -
// which is why ItemSubrace and ItemIsBroken answer for countable and quest
// items too.  The SF_Item* builtins dispatch on the hierarchy with Delphi `is`,
// and SF_AddItemToShip dispatches on it in declaration order (goods, countable,
// hull, artefact, equipment).  A record therefore keeps the most derived class
// and the predicates below answer the `is` questions, so the dispatch order of
// the original survives without a virtual table.
enum class ScriptItemClass {
  kNone = 0,  // a nil or freed item
  kGoods,
  kCountable,
  kProtoplasm,
  kUselessItem,
  kEquipment,
  kCistern,
  kSatellite,
  kHull,
  kArtefact,
  kArtefactCustom,
  kWeapon,
  kCustomWeapon,
  kMicroModule,
  kTreasureMap,
};

inline constexpr bool item_is_goods(ScriptItemClass cls) {
  return cls == ScriptItemClass::kGoods;
}

// TCountableItem and its TProtoplasm descendant.
inline constexpr bool item_is_countable(ScriptItemClass cls) {
  return cls == ScriptItemClass::kCountable ||
         cls == ScriptItemClass::kProtoplasm;
}

inline constexpr bool item_is_equipment(ScriptItemClass cls) {
  switch (cls) {
  case ScriptItemClass::kCountable:
  case ScriptItemClass::kProtoplasm:
  case ScriptItemClass::kUselessItem:
  case ScriptItemClass::kEquipment:
  case ScriptItemClass::kCistern:
  case ScriptItemClass::kSatellite:
  case ScriptItemClass::kHull:
  case ScriptItemClass::kArtefact:
  case ScriptItemClass::kArtefactCustom:
  case ScriptItemClass::kWeapon:
  case ScriptItemClass::kCustomWeapon:
  case ScriptItemClass::kMicroModule:
  case ScriptItemClass::kTreasureMap:
    return true;
  default:
    return false;
  }
}

inline constexpr bool item_is_artefact(ScriptItemClass cls) {
  return cls == ScriptItemClass::kArtefact ||
         cls == ScriptItemClass::kArtefactCustom;
}

inline constexpr bool item_is_weapon(ScriptItemClass cls) {
  return cls == ScriptItemClass::kWeapon ||
         cls == ScriptItemClass::kCustomWeapon;
}

// TItemType (source/game/aConst.pas), the 76 item kinds.  Only the bounds the
// item builtins dispatch on are named here.
inline constexpr std::int32_t k_item_type_goods_first = 0;  // t_Food
inline constexpr std::int32_t k_item_type_food = 0;        // t_Food
inline constexpr std::int32_t k_item_type_medicine = 1;    // t_Medicine
inline constexpr std::int32_t k_item_type_technics = 2;    // t_Technics
inline constexpr std::int32_t k_item_type_luxury = 3;      // t_Luxury
inline constexpr std::int32_t k_item_type_minerals = 4;    // t_Minerals
inline constexpr std::int32_t k_item_type_alcohol = 5;     // t_Alcohol
inline constexpr std::int32_t k_item_type_arms = 6;        // t_Arms
inline constexpr std::int32_t k_item_type_narcotics = 7;   // t_Narcotics
inline constexpr std::int32_t k_item_type_goods_last = 7;   // t_Narcotics
inline constexpr std::int32_t k_item_type_artefact = 8;     // t_Artefact
inline constexpr std::int32_t k_item_type_artefact2 = 9;    // t_Artefact2
inline constexpr std::int32_t k_item_type_artefact_first = 10;  // t_ArtefactHull
inline constexpr std::int32_t k_item_type_artefact_last = 41;   // t_ArtFastRacks
inline constexpr std::int32_t k_item_type_artefact_hull = 10;
inline constexpr std::int32_t k_item_type_artefact_fuel = 11;
inline constexpr std::int32_t k_item_type_artefact_speed = 12;
inline constexpr std::int32_t k_item_type_artefact_power = 13;
inline constexpr std::int32_t k_item_type_artefact_radar = 14;
inline constexpr std::int32_t k_item_type_artefact_scaner = 15;
inline constexpr std::int32_t k_item_type_artefact_droid = 16;
inline constexpr std::int32_t k_item_type_artefact_nano = 17;
inline constexpr std::int32_t k_item_type_artefact_hook = 18;
inline constexpr std::int32_t k_item_type_artefact_def = 19;
inline constexpr std::int32_t k_item_type_artefact_analyzer = 20;
inline constexpr std::int32_t k_item_type_artefact_mini_expl = 21;
inline constexpr std::int32_t k_item_type_artefact_antigrav = 22;
inline constexpr std::int32_t k_item_type_artefact_transmitter = 23;
inline constexpr std::int32_t k_item_type_artefact_bomb = 24;
inline constexpr std::int32_t k_item_type_artefact_tranclucator = 25;
inline constexpr std::int32_t k_item_type_hull = 42;
inline constexpr std::int32_t k_item_type_equipment_first = 43;  // t_FuelTanks
inline constexpr std::int32_t k_item_type_equipment_last = 49;   // t_DefGenerator
inline constexpr std::int32_t k_item_type_fuel_tanks = 43;
inline constexpr std::int32_t k_item_type_engine = 44;
inline constexpr std::int32_t k_item_type_radar = 45;
inline constexpr std::int32_t k_item_type_scaner = 46;
inline constexpr std::int32_t k_item_type_repair_robot = 47;
inline constexpr std::int32_t k_item_type_cargo_hook = 48;
inline constexpr std::int32_t k_item_type_def_generator = 49;
inline constexpr std::int32_t k_item_type_weapon_first = 50;     // t_Weapon1
inline constexpr std::int32_t k_item_type_weapon_last = 67;      // t_Weapon18
inline constexpr std::int32_t k_item_type_custom_weapon = 68;
inline constexpr std::int32_t k_item_type_protoplasm = 69;
inline constexpr std::int32_t k_item_type_useless_item = 70;
inline constexpr std::int32_t k_item_type_micro_module = 71;
inline constexpr std::int32_t k_item_type_cistern = 72;
inline constexpr std::int32_t k_item_type_satellite = 73;
inline constexpr std::int32_t k_item_type_treasure_map = 74;
inline constexpr std::int32_t k_item_type_useless_countable = 75;

// THullType (source/game/aConst.pas), the two values the improvement and
// special-module code tests.
inline constexpr std::int32_t k_hull_type_tranclucator = 7;  // htTranclucator
inline constexpr std::int32_t k_hull_type_special = 9;       // htSpecial

// OwnerInfo (source/game/aGalaxyStruct.pas); the two owners the creators
// default to.  PlanetInfo::owner starts at oiUninhabited for the same reason.
inline constexpr std::uint32_t k_owner_uninhabited = 6;  // oiUninhabited
inline constexpr std::uint32_t k_owner_dominator = 5;    // oiDominator
// The two owners the D29 ship accessors compare against.  oiMaloc is also the
// value a freshly created ship carries: TShip.Create (source/game/aShip.pas:747)
// never assigns OwnerId, so the Delphi field default survives until a subclass
// creator or LoadFromBuffer overwrites it.
inline constexpr std::uint32_t k_owner_maloc = 0;   // oiMaloc
inline constexpr std::uint32_t k_owner_pirate = 7;  // oiPirate

// The other Coalition owners TOwnerMask and the Owner parameter of a
// MicroModuls block name, filled in for the D30 equipment bindings.
inline constexpr std::uint32_t k_owner_peleng = 1;  // oiPeleng
inline constexpr std::uint32_t k_owner_human = 2;   // oiHuman
inline constexpr std::uint32_t k_owner_feyan = 3;   // oiFeyan
inline constexpr std::uint32_t k_owner_gaal = 4;    // oiGaal

// TStarFaction (source/game/aGalaxyStruct.pas), the values StarInfo::
// control_faction carries.  DistToNearestEnemySystem treats a Dominator star as
// an enemy system.
inline constexpr std::int32_t k_star_faction_coalition = 0;  // sfCoalition
inline constexpr std::int32_t k_star_faction_dominators = 1;  // sfDominators
inline constexpr std::int32_t k_star_faction_pirates = 2;     // sfPirates

// TShip.TypeId constants (source/game/aGalaxyStruct.pas:11), which name the
// ShipTypeNames table of source/game/aConst.pas:396.
inline constexpr std::uint32_t k_ship_type_pirate = 3;  // stPirate
// D-B1: the remaining TShip.TypeId values the Buy* creators set (aConst.pas:396)
// and the transport/warrior subtypes (aTransport.pas:9, aWarrior.pas:10-11).
inline constexpr std::int32_t k_ship_type_transport = 2;     // stTransport
inline constexpr std::int32_t k_ship_type_warrior = 4;       // stWarrior
inline constexpr std::int32_t k_ship_type_tranclucator = 5;  // stTranclucator
inline constexpr std::int32_t k_transport_type_transport = 0;  // ttTransport
inline constexpr std::int32_t k_transport_type_liner = 1;      // ttLiner
inline constexpr std::int32_t k_transport_type_diplomat = 2;   // ttDiplomat
inline constexpr std::int32_t k_warrior_type_regular = 0;      // wtRegular
inline constexpr std::int32_t k_warrior_type_flagship = 1;     // wtFlagship

// D37: the ship types ShipInPrison branches on.
inline constexpr std::int32_t k_ship_type_ranger = 1;  // stRanger
inline constexpr std::int32_t k_ship_type_kling = 0;   // stKling (D49)

// D39: TShipOrder, matching simulation::ShipOrder.  ShipInfo::order stores the
// raw value so ShipOrder can write any byte, as the original does.
inline constexpr std::int32_t k_order_none = 0;
inline constexpr std::int32_t k_order_move = 1;
inline constexpr std::int32_t k_order_land = 2;
inline constexpr std::int32_t k_order_jump = 3;
inline constexpr std::int32_t k_order_jump_hole = 4;
inline constexpr std::int32_t k_order_takeoff = 5;
inline constexpr std::int32_t k_order_follow_ship = 6;
inline constexpr std::int32_t k_order_teleport = 7;

// TShipSlotKind.slot_afterburner (aConst.pas:76), the slot OrderForsage
// requires before the afterburner flag sticks.
inline constexpr std::size_t k_slot_afterburner = 9;
// D10b: the full TShipSlotKind, zero-based (aConst.pas:66-77).  ItemTypeToSlotKind
// and RebuildEquipmentCache index ShipInfo::slot_counts with these.
inline constexpr std::int32_t k_slot_fuel_tanks = 0;
inline constexpr std::int32_t k_slot_engine = 1;
inline constexpr std::int32_t k_slot_radar = 2;
inline constexpr std::int32_t k_slot_scanner = 3;
inline constexpr std::int32_t k_slot_repair_robot = 4;
inline constexpr std::int32_t k_slot_cargo_hook = 5;
inline constexpr std::int32_t k_slot_defense_generator = 6;
inline constexpr std::int32_t k_slot_weapon = 7;
inline constexpr std::int32_t k_slot_artefact = 8;
inline constexpr std::int32_t k_slot_unsupported = 10;

// TShipSlotKind of a TItemType (source/game/aConst.pas:2019).  Goods answer
// slot_unsupported, which is what keeps RebuildEquipmentCache from touching
// them.
inline constexpr std::int32_t item_type_to_slot_kind(std::uint32_t type) {
  switch (type) {
    case 43:  // item_fuel_tanks
      return k_slot_fuel_tanks;
    case 44:  // item_engine
      return k_slot_engine;
    case 45:  // item_radar
      return k_slot_radar;
    case 46:  // item_scanner
      return k_slot_scanner;
    case 47:  // item_repair_robot
      return k_slot_repair_robot;
    case 48:  // item_cargo_hook
      return k_slot_cargo_hook;
    case 49:  // item_defense_generator
      return k_slot_defense_generator;
    default:
      break;
  }
  if (type >= static_cast<std::uint32_t>(k_item_type_weapon_first) &&
      type <= static_cast<std::uint32_t>(k_item_type_custom_weapon)) {
    return k_slot_weapon;
  }
  if (type >= static_cast<std::uint32_t>(k_item_type_artefact_first) &&
      type <= static_cast<std::uint32_t>(k_item_type_artefact_last)) {
    return k_slot_artefact;
  }
  return k_slot_unsupported;
}

// D40: screen ids EndGame requests (GlobalsV.pas); 0 means no request.
inline constexpr std::int32_t k_screen_game_end = 27;
inline constexpr std::int32_t k_screen_about = 31;
// CoalitionRankPointThresholds and PirateRankPointThresholds of
// source/game/aConst.pas:1076, the point totals ShipNextRankPoints and
// ShipNextPirateRankPoints look up by rank; index 7 is the maximum rank's zero.
inline constexpr std::array<std::int32_t, 8> k_coalition_rank_thresholds = {
    100, 250, 450, 700, 1000, 1500, 2000, 0};
inline constexpr std::array<std::int32_t, 8> k_pirate_rank_thresholds = {
    100, 250, 450, 700, 1000, 1500, 3000, 0};

// PlanetOwnerMasks of source/game/aConst.pas:867.  TOwnerMask is a Delphi
// `set of 0..7`, so the test TPlanet.UpdateOwnerFlags applies is membership
// rather than a bitwise and: the Coalition mask $1F covers bits 0..4, i.e.
// oiMaloc..oiGaal.  PlanetInfo::coalition_owned is that flag, and the other
// two masks belong to bindings that are not ported yet.
inline constexpr std::uint32_t k_planet_owner_mask_coalition = 0x1F;

// TItem: the physical object the Create* bindings return and the SF_Item*
// builtins read.  Handles live in ScriptFunState::objects like every other
// object; `id` is the 1-based index into ScriptFunState::item_objects.
struct ScriptItemObject {
  std::uint32_t id = 0;
  std::uint32_t handle = 0;      // ScriptFunState::objects index + 1
  ScriptItemClass cls = ScriptItemClass::kNone;
  std::uint32_t item_type = 0;   // TItemType
  std::u16string config_name;    // ConfigBlockName of the quest/custom items
  // D59: the short name the scripts read through ItemName (TItem.GetShortName).
  // The port keeps the name a creator or config gave the item.
  std::u16string name;
  std::uint32_t script_item = 0;  // TItem.ScriptItem, 0 = nil (D25 LinkItemToScript)
  std::uint32_t owner = k_owner_uninhabited;  // OwnerId
  std::uint32_t subrace = 0;     // TEquipment.DominatorSeries (TDominatorSeries)
  std::int32_t weight = 0;
  std::int32_t cost = 0;
  std::int32_t level = 0;        // TEquipment.TechLevel
  std::int32_t quantity = 0;     // TGoods.Quantity / TCountableItem.StackCount
  bool natural = false;          // TGoods.NaturalFlag (CreateGoods)
  std::int32_t hull_points = 0;  // THull.HullPoints, which equals Weight
  std::int32_t hull_type = 0;    // THull.HullType
  std::int32_t hull_series = -1;  // THull.HullSeries, -1 = none
  std::int32_t micro_module_index = 0;  // TMicroModule.MicroModuleIndex, 1-based
  std::int32_t satellite_type = 0;  // TSatellite.SatelliteTypeId (CreateZond)
  std::int32_t destroy_flag = 0;  // TItem.DestroyFlag (ItemDestroy)
  // D59: TItem.Durability, which ItemDurability reads and writes; the original
  // answers 100 for a plain goods item.
  std::int32_t durability = 100;
  // TSatellite exploration rates (CreateZond); the port reads no satellite
  // screen yet, so nothing consumes them.
  std::int32_t water_exploration = 0;
  std::int32_t land_exploration = 0;
  std::int32_t hill_exploration = 0;
  bool pirate_built = false;      // THull.PirateBuilt
  // D-A9: THull.CapitalShip/InterceptorsEnabled/Energy/EnergyMax, the
  // CapitalShipStats quartet; 0 capital ship means no interceptors and no
  // energy, exactly like the original setter.
  std::int32_t capital_ship = 0;  // THull.CapitalShip
  bool interceptors_enabled = false;  // THull.InterceptorsEnabled
  std::int32_t energy = 0;        // THull.Energy
  std::int32_t energy_max = 0;    // THull.EnergyMax
  bool broken = false;            // TEquipment/TArtefact.BrokenFlag <> 0
  // D33: TEquipment.ConditionPercent, which TEquipment.Repair raises to 100.
  // Nothing in the port lowers it yet (NeedsRepair is not ported), so it stays at
  // its 100 default until ShipRepairEq repairs an item.
  std::int32_t condition_percent = 100;
  // D26: TItem.NoDropFlag, which NoDropItem reads and writes.
  bool no_drop_flag = false;
  // D26: TEquipment.EquippedFlag and AssignedSlotData, which ItemIsInUse reads
  // and its fourth argument writes.  The port models no ship slot table, so an
  // equipped item carries only its flag: AddItemToShip raises it for the hull
  // it installs and GetItemFromShip lowers it again.
  bool equipped_flag = false;
  std::int32_t assigned_slot = 0;
  // D30: the TEquipment stat model the special/micro-module bindings read and
  // write.  Each class keeps its own generated stats; ApplyMicroModule and
  // RemoveMicroModule move them, and the Improve overrides grow them.  A field
  // belongs to the class its comment names and stays zero elsewhere.
  std::int32_t special_module_index = 0;  // TEquipment.SpecialModuleIndex, 1-based
  std::int32_t detail_improvement = 0;    // TEquipment.DetailImprovement
  std::int32_t armor = 0;                 // THull.Armor
  std::int32_t capacity = 0;              // TFuelTanks.Capacity
  std::int32_t engine_speed = 0;          // TEngine.Speed
  std::int32_t jump_range = 0;            // TEngine.JumpRange
  std::int32_t radar_range = 0;           // TRadar.Range
  std::int32_t scan_power = 0;            // TScaner.ScanPower
  std::int32_t repair_points = 0;         // TRepairRobot.RepairPoints
  std::int32_t pickup_power = 0;          // TCargoHook.PickupPower
  std::int32_t hook_range = 0;            // TCargoHook.Range
  std::int32_t min_pull_speed = 0;        // TCargoHook.MinPullSpeed
  std::int32_t max_pull_speed = 0;        // TCargoHook.MaxPullSpeed
  double damage_factor = 0.0;             // TDefGenerator.DamageFactor
  std::int32_t max_damage = 0;            // TWeapon.MaxDamage
  std::int32_t weapon_range = 0;          // TWeapon.Range
  std::int32_t ammo_capacity = 0;         // TWeapon.AmmoCapacity
  // D59: the weapon's remaining rounds and its target, which
  // WeaponAmmunition and WeaponTarget report.
  std::int32_t ammo = 0;
  std::uint32_t weapon_target = 0;  // handle, 0 = nil
  // TEquipment.CustomFaction.  Unlike config_name this is UTF-8 because the
  // only reader, IsBonusCompatibleWith*, compares it against the UTF-8
  // AllowedCustomHullFactions string of a template.
  std::string custom_faction;
  // TEquipment.ExtraSpecials, the extra special modules a stack carries.
  struct ExtraSpecial {
    std::int32_t module_index_plus_one = 0;
    std::int32_t count = 0;
  };
  std::vector<ExtraSpecial> extra_specials;
  // D36: TItem.Position, which SF_Dist/SF_Angle read for a dropped item.
  float position_x = 0.0f;  // TItem.Position.X
  float position_y = 0.0f;  // TItem.Position.Y
  // TItem.Free: the record stays so its handle keeps resolving, but every
  // reader treats it as nil, which is what the dangling pointer of the
  // original behaves like in practice.
  bool freed = false;
};

// TScriptPlace: the position an item is created at.  Places are not TObjects,
// so their handles are plain 1-based indices into ScriptFunState::places.
struct ScriptPlaceInfo {
  std::uint32_t id = 0;
  std::u16string name;
  std::int32_t star = 0;
  std::int32_t radius = 0;
};

// A ship bound to the running mission script.  Ship ids are 1-based
// (ships[id - 1].id == id); id 0 means "nil ship", exactly like the
// TShip(nil) pointer of source/script/aScriptFun.pas.
struct ShipInfo {
  std::uint32_t id = 0;
  std::uint32_t handle = 0;  // ScriptFunState::objects index + 1 (D22)
  std::u16string name;
  std::int32_t group = -1;
  std::int32_t money = 0;
  std::int32_t wealth = 0;          // TShip.Wealth (D46)
  // D59: the award counters of a ship, one slot per TAwardKind
  // (source/game/aGalaxyStruct.pas:192), that GiveReward and CountReward use.
  std::array<std::int32_t, 6> reward_counts{};
  // D59: the named awards of a ship (TShip.AwardIds), which the ByNom
  // builtins read and write.
  std::vector<std::int32_t> award_ids;
  // D59: the custom ship infos of a ship (TShip.CustomShipInfos), the script
  // records the Ship*CustomShipInfo builtins read and write.
  struct CustomShipInfo {
    std::int32_t type = 0;
    std::vector<std::int32_t> data;
  };
  std::vector<CustomShipInfo> custom_ship_infos;
  std::int32_t star = -1;
  std::int32_t planet = -1;
  bool in_space = true;
  bool destroyed = false;

  // D18: backing fields for the six ship/order builtins that were stubs in
  // D17 (SF_ShipType/SF_ItemExist/SF_ShipFuelLow/SF_HullDamage/
  // SF_OrderLanding/SF_OrderNone in source/script/aScriptFun.pas).  The
  // defaults describe the "wanted" state: no type name override, empty
  // cargo, a full fuel tank (fuel == fuel_capacity), a hull without damage
  // data (hull_weight 0), and no landing order queued.
  std::u16string type_name;           // ShipType(ship[, key])
  std::vector<std::u16string> cargo;  // ItemExist(item)
  std::int32_t fuel = 0;
  std::int32_t fuel_capacity = 0;     // ShipFuelLow(ship)
  std::int32_t hull_points = 0;
  std::int32_t hull_weight = 0;       // HullDamage(ship)
  // C5: TEquipment.GetSlotCount per TShipSlotKind, from DefaultHullSlotCounts plus
  // the hull series SlotBonuses (clamped).  Hull-type/owner bases and micro
  // modules are not modelled yet.
  std::array<int, 11> slot_counts{};  // ssk fuel..unsupported
  std::int32_t landing_target = -1;   // OrderLanding/OrderNone(ship[, ...])
  bool landing_absolute = false;
  // D39: the general TShip order fields the Order*/ShipOrder* bindings read and
  // write.  `order` mirrors the simulation::ShipOrder enum; order_target is a
  // script handle (0 = nil); order_data is OrderStateData (two words).
  std::int32_t order = 0;             // TShip.Order (ShipOrder)
  std::uint32_t order_target = 0;     // TShip.OrderTarget, handle, 0 = nil
  std::uint32_t order_data = 0;       // TShip.OrderStateData
  float order_destination_x = 0.0f;   // TShip.OrderDestination.X (Single)
  float order_destination_y = 0.0f;   // TShip.OrderDestination.Y
  bool order_absolute = false;        // TShip.OrderAbsolute

  // D19: backing fields for the nine goods/ruins builtins that were stubs in
  // D18 (SF_GoodsCount/SF_PlanetSetGoods/SF_BuildRuins/SF_StarRuins/
  // SF_GetShipRuins/SF_GoodsRuinsForBuy/SF_DecayGoods/SF_UpsurgeGoods/
  // SF_NoTargetToShip in source/script/aScriptFun.pas).
  //
  // cargo_goods is the structured half of the hold and cargo is the name list
  // of it; a slot only "holds" an item once its count is positive, which is
  // how ItemExist ties the two together.
  std::array<CargoGoodsSlot, k_goods_slot_count> cargo_goods{};  // GoodsCount
  // TRuins.ShopGoods; only meaningful while is_ruins is set.
  std::array<PlanetGoodsSlot, k_goods_slot_count> shop_goods{};  // GoodsRuinsForBuy
  std::uint32_t type_id = 0;              // ShipTypeNames[TypeId], StarRuins
  std::uint32_t docked_to = 0;            // Ship.DockedTo, GetShipRuins
  std::uint32_t random_state = 0;         // TRuins.RandomState
  std::int32_t targeting_restriction = 0;  // Ship.TargetingRestriction
  bool is_ruins = false;                   // TRuins membership, StarRuins
  // TRuins.ModernizationSponsor, read and written by RuinsAllowModernization.
  bool modernization_sponsor = false;

  // D21: backing fields for the ship/galaxy builtins of source/script/
  // aScriptFun.pas that the mission scripts call (SF_HaveProgramm,
  // SF_ShipInHyperSpace, SF_ShipInScript, SF_OrderLock, SF_OrderJump,
  // SF_ShipIsPartner, SF_ShipSetPartner, SF_RelationToRanger,
  // SF_GetShipPirateRank, SF_NoDropToShip, SF_NoScanToShip,
  // SF_NoTalkToShip, SF_CoordX, SF_CoordY, SF_ShipSetCoords,
  // SF_ShipTypeN, SF_ShipDestroyType, SF_IdToShip).
  //
  // program_counts mirrors GetPlayer.ProgramCounts: HaveProgramm(i) is
  // "counts[i] > 0", SetProgramm(i, n) writes the slot.
  std::vector<std::int32_t> program_counts;
  bool in_hyperspace = false;       // Ship.InHyperspace
  bool in_script = false;           // Ship.HasScriptBindings
  std::int32_t absolute_script_order = 0;  // Ship.AbsoluteScriptOrder
  std::uint32_t partner = 0;        // Ship.PartnerShip, 0 = nil
  std::uint32_t truce_ship = 0;     // Ship.TruceShip, 0 = nil (D45)
  std::int32_t partnership_days = 0;  // Ship.PartnershipDaysRemaining
  std::int32_t pirate_rank = 0;     // TNormalShip.PirateRank
  std::vector<std::int32_t> ranger_relations;  // per ranger, 0 = neutral
  // D37: the rank, pirate-rank and prisoner fields the pirate/rank bindings read.
  std::int32_t rank = 0;                 // TNormalShip.Rank
  std::int32_t rank_points = 0;          // TNormalShip.RankPoints
  std::uint32_t pirate_rank_points = 0;  // TNormalShip.PirateRankPoints
  std::int32_t pirate_type = 0;          // TPirate.PirateType
  std::int32_t transport_type = -1;      // TTransport.TransportType (D-B3)
  std::int32_t warrior_type = -1;        // TWarrior.WarriorType (D-B3)
  std::int32_t prison_term_remaining = 0; // TRanger/TPirate.PrisonTermRemaining
  // D40: TShip.BaseSkills (six pilot skills) and TRanger.CareerStatus (three
  // careers), plus the TNormalShip kill/trade counters and TShip.CreationTurn/
  // HomePlanet the ShipSkill/ShipStatus/ShipStatistic bindings read.
  std::array<std::uint8_t, 6> base_skills{};    // TShip.BaseSkills
  std::array<std::uint8_t, 3> career_status{};  // TRanger.CareerStatus
  std::int32_t total_ship_kill_count = 0;
  std::int32_t pirate_kill_count = 0;
  std::int32_t dominator_kill_count = 0;
  std::int32_t liberated_system_count = 0;
  std::int32_t civilian_kill_count = 0;
  std::int32_t military_kill_count = 0;
  std::int32_t ranger_kill_count = 0;
  std::int32_t trade_loss_balance = 0;
  std::int32_t contraband_profit = 0;
  std::int32_t creation_turn = 0;         // TShip.CreationTurn
  std::uint32_t home_planet = 0;          // TShip.HomePlanet, handle, 0 = nil
  // TRanger.BaseNodes, the base-node stock a ranger spends on improvement;
  // meaningful for ships of type stRanger.
  std::int32_t base_nodes = 0;
  // TShip.PortraitFaceId, the captain portrait index; -1 means "roll next
  // time", which ShipFace 'Init'/'New' resolve.  The port renders no portrait,
  // so the id just round-trips.
  std::int32_t portrait_face_id = -1;
  // TShip.AfterburnerActive (OrderForsage); the port has no engine usability
  // model, so the write only needs a nonzero slot count to stick.
  bool afterburner_active = false;
  // TKling.KlingKind (TDominatorKind 0..7) and the star's dominator series
  // (TDominatorSeries 0..2), which BuyDomikExtremal records on its spawn.
  std::int32_t kling_kind = 0;
  std::int32_t dominator_series = 0;
  // D59: TShip.TechKnowledge, the tech level the ship knows; and the ranger
  // career kind ShipSubType reports.
  std::int32_t tech_knowledge = 0;
  std::int32_t preferred_career = 0;  // TRanger.PreferredCareer
  // D59: the free experience pool the scripts read through ShipFreeExp.
  std::int32_t free_experience = 0;
  // D59: the defence generator's damage factor, which ShipProtectability turns
  // into a percent.
  double defense_damage_factor = 0.0;
  // TNormalShip.CurrentSystemKills: Normal/Dominator/Pirate/Custom, the four
  // indexed kinds ShipKillFactionInCurSystem reads and writes (0..3), -1 = Custom.
  std::array<std::int32_t, 4> current_system_kills{};
  bool no_drop = false;             // Ship.NoDrop
  bool no_scan = false;             // Ship.NoScan
  bool no_talk = false;             // Ship.NoTalk
  // D48: the ship's active script state name, which StateIs compares against.
  std::u16string script_state_name; // TScriptShip.State.Name
  bool in_fear = false;             // Ship.InFear, read by ShipInFear (D34)
  // D35: TShip.PilotRace and TRuins.NoLanding.
  std::uint8_t pilot_race = 0;      // TShip.PilotRace
  bool no_landing = false;          // TRuins.NoLanding
  std::int32_t x = 0;               // Ship.Position.X
  std::int32_t y = 0;               // Ship.Position.Y
  std::uint32_t galaxy_id = 0;      // Galaxy.IdToShip
  bool destroy_queued = false;      // Ship.DestroyQueued
  std::u16string graph_name;        // Ship.GraphName, Chameleon
  bool script_chameleon = false;    // Ship.ScriptChameleon

  // D29: the three TShip fields the ship accessors read and write
  // (ShipGetBad/ShipSetBad/GroupSetBad, ShipOwner/GetOwner, ShipSpeed).
  //
  // enemy_ship is a ship handle, so 0 is the nil pointer of Ship.EnemyShip.
  // owner is OwnerId and stays at oiMaloc for a ship nobody assigned a race
  // to, which is what TShip.Create leaves it at.  speed is the derived value
  // TShip.RefreshDerivedStats computes from the engine; nothing in the port
  // recomputes it, so it stays whatever a script wrote.
  std::uint32_t enemy_ship = 0;      // Ship.EnemyShip, 0 = nil
  std::uint32_t owner = k_owner_maloc;  // Ship.OwnerId
  std::int32_t speed = 0;            // Ship.Speed
  std::uint32_t seed = 0;            // TNormalShip.Seed (T2)
  std::int32_t engine = 0;           // TShip.GetEngine tech (T2)
  std::int32_t jump_range = 0;       // TShip.JumpRange cache (T2)
  // T3: TShip.LastDockedPlanet, TransitOriginStar and MovementDirection, read by
  // OrderTakeoff/MakeShipEnterStar.
  std::uint32_t last_docked_planet = 0;  // TNormalShip.LastDockedPlanet
  std::int32_t transit_origin_star = -1; // TShip.TransitOriginStar
  double movement_direction = 0.0;       // TShip.MovementDirection (degrees)

  // D30: TShip.StatBonuses, the flat per-kind bonuses SetStatBonus stores.
  // TEquipmentBonusKind is 0..42; SetStatBonus keeps at most one entry per
  // kind, removes it when the value reaches zero and GetOwnStatBonus reads the
  // last one written, so a dense array matches the entry list exactly.
  std::array<std::int32_t, config::kEquipmentBonusKindCount> stat_bonus{};

  // D25: the ship's item containers, which AddItemToShip/GetItemFromShip/
  // ShipItems/FindItemInShip/ItemIn read and write.  TShip keeps three lists
  // (source/ship/aShip.pas): Inventory, Artefacts and the equipped slots.  The
  // port stores handles of ScriptItemObject, so an item that leaves a container
  // stays resolvable through its own handle.
  //
  // inventory holds the equipped hull at index 0 once AddItemToShip installed
  // one, exactly like Ship.Inventory.Insert(0, Item) does; artefacts is
  // TShip.Artefacts, the list ItemIn and ShipArts read.  The weapon and
  // equipment slots of TShip.Weapons are not modelled: no ported binding reads
  // them yet, and GetItemFromShip only needs them to unequip, which removing
  // the item from the inventory already undoes.
  std::vector<std::uint32_t> inventory;  // TShip.Inventory
  std::vector<std::uint32_t> artefacts;  // TShip.Artefacts
  std::uint32_t equipped_hull = 0;       // TShip.GetHull, 0 = nil

  // D26: TRuins.EquipmentShop, the item list AddItemToShop/GetItemFromShop/
  // ShopItems read and write for a station ship.  A planet keeps its own list
  // in PlanetInfo::equipment_shop; those two classes are the only ones the
  // original accepts as a shop.
  std::vector<std::uint32_t> equipment_shop;
};

// Planet record.  Mirrors the TPlanet subset the goods builtins touch; planet
// ids are 1-based (planets[id - 1].id == id) and 0 means "nil planet", exactly
// like the TPlanet(nil) pointer of the Pascal original.
struct PlanetInfo {
  std::uint32_t id = 0;
  std::uint32_t handle = 0;  // ScriptFunState::objects index + 1 (D22)
  std::u16string name;
  std::array<PlanetGoodsSlot, k_goods_slot_count> goods{};

  // D21: the star the planet orbits and its owner.  OwnerId uses the
  // OwnerInfo numbering of source/game/aGalaxyStruct.pas, where
  // oiUninhabited = 6 is the value NearCivilPlanet skips.
  std::int32_t star = -1;
  std::uint32_t owner = 6;
  std::uint32_t galaxy_id = 0;  // Galaxy.IdToPlanet
  std::vector<std::int32_t> ranger_relations;  // per ranger, 0 = neutral

  // D29: TPlanet.RaceId and TPlanet.IsCoalitionOwned.  RaceId is the race the
  // planet belongs to, which the scripts read to pick race-specific dialogue;
  // it is a Byte in the original and stays 0 (Maloc) until a creator assigns
  // one.  coalition_owned is the single flag TPlanet.UpdateOwnerFlags derives
  // from OwnerId, so PlanetOwner keeps it in step with owner.
  std::int32_t race = 0;               // TPlanet.RaceId
  bool coalition_owned = false;        // TPlanet.IsCoalitionOwned
  bool no_landing = false;             // TPlanet.NoLanding (D35)
  // D42: TPlanet.InventionLevels[0..19] and Economy, which FindPlanetByAdvancement
  // scores and PlanetEco reads.  A planet without generation data keeps zeros.
  std::array<std::int32_t, 20> invention_levels{};  // TPlanet.InventionLevels
  std::int32_t economy = 0;            // TPlanet.Economy (TPlanetEconomy)
  // D-B1: TPlanet counters the spawners keep (aPlanet.pas) and the main pirate
  // planet flag BuyPirate reads.
  std::int32_t home_ranger_count = 0;      // TPlanet.HomeRangerCount
  std::int32_t home_transport_count = 0;   // TPlanet.HomeTransportCount
  bool is_main_pirate_planet = false;      // TPlanet.IsMainPiratePlanet
  std::uint32_t random_state = 0;          // TPlanet.RandomState (spawn budget)
  std::int32_t radius = 0;                 // TPlanet.Radius (T2)
  // D59: TPlanet.Population and TPlanet.Government, which PlanetPopulation
  // and PlanetGov report.
  std::int32_t population = 0;
  std::uint32_t government = 0;
  // D59: TPlanet.CurrentInvention, the research track the planet works on.
  std::int32_t current_invention = 0;
  // D59: the planet's surface loot and its terrain kinds (TPlanetTerrainKind).
  std::array<std::int32_t, 8> terrain{};
  // D59: the extra flags PlanetExtraFlags packs - no automatic ship spawning
  // and no random events.
  bool no_automatic_ship_spawning = false;
  bool no_random_events = false;
  // D59: the graph name of the planet and its custom faction.
  std::u16string graph_name;
  std::u16string custom_faction;
  // D36: TPlanet.Orbit and OrbitalVelocity.  GetPosition is PolarToPoint(Orbit)
  // in the star system's local frame (star at the origin); the port has no turn
  // simulation, so the angle stays where a save or creator left it.
  double orbit_radius = 0.0;           // TPlanet.Orbit.Radius
  double orbit_angle_degrees = 0.0;    // TPlanet.Orbit.AngleDegrees
  double orbital_velocity = 0.0;       // TPlanet.OrbitalVelocity, degrees per turn

  // D26: TPlanet.SurfaceLootEntries and TPlanet.EquipmentShop.  A surface loot
  // entry also carries the tile the item was dropped on: AddSurfaceLootEntry
  // draws one from the planet's random state and NormalizeSurfaceLootEntries
  // re-sorts the entries and re-spaces the ones that collide over the 14-by-7
  // grid.  The port models neither, so the list keeps the item handles in
  // insertion order and only GetItemFromPlanet reads it back.
  std::vector<std::uint32_t> surface_items;
  std::vector<std::uint32_t> equipment_shop;
};

// TMovingDropItemEntry: an item walking from a ship to a point of the star
// system.  DropItemInSystem appends one and StopMovingItem - which no mission
// script calls - is the only reader, so an entry stays here once dropped.
struct MovingDropItem {
  std::uint32_t item = 0;          // Payload
  float destination_x = 0.0f;      // Destination.X
  float destination_y = 0.0f;      // Destination.Y
};

// Star record.  TStar subset for the D21 galaxy builtins (GalaxyStar,
// StarShips, PlanetToStar, NearCivilPlanet); ids are 1-based like the other
// collections and 0 means "nil star".
struct StarInfo {
  std::uint32_t id = 0;
  std::uint32_t handle = 0;  // ScriptFunState::objects index + 1 (D22)
  std::u16string name;
  std::int32_t x = 0;
  std::int32_t y = 0;
  // D25: TStar.Items, the loose items lying in the star system.  DropItemInSystem
  // of D26 puts them there and ItemIn reads them back; the galaxy itself puts
  // nothing in a star, so the list stays empty unless a script drops an item.
  std::vector<std::uint32_t> items;
  // D59: the star's asteroids and its dominator series (TDominatorSeries), the
  // two values StarAsteroids and StarSeries report.
  std::vector<std::uint32_t> asteroids;
  std::int32_t dominator_series = 0;
  // D59: the custom system infos of a star (TStar.CustomSystemInfos).
  std::vector<std::int32_t> custom_infos;
  // D26: TStar.MovingDropItems, see MovingDropItem above.
  std::vector<MovingDropItem> moving_items;
  // D29: TStar.ControlFaction and TStar.NoComeKling.  ControlFaction is
  // TStarFaction (sfCoalition 0, sfDominators 1, sfPirates 2) and stays at
  // sfCoalition until a creator assigns one.  NoComeKling is the flag
  // NoComeKlingToStar reads and writes.
  //
  // TStar.Planets is deliberately not a field: the port keeps the link the
  // other way round, on PlanetInfo::star, so StarPlanets walks
  // ScriptFunState::planets and collects the planets of this star in creation
  // order.  That is the order the original's galaxy appends them in, and it
  // keeps a planet that changes star from leaving a stale entry behind.
  std::int32_t control_faction = 0;  // TStar.ControlFaction
  bool no_come_kling = false;        // TStar.NoComeKling
  std::int32_t battle = 0;            // TStar.Status.Battle (D40)
  // D32: TStar.Status.CustomFaction.  StarCustomFaction reads and writes it, and
  // DistToNearestEnemySystem treats a star with one as an enemy system.  Clearing
  // it does not recompute ControlFaction, whose ResetControlFaction reads ship
  // standings and planet ownership the port does not simulate.
  std::u16string custom_faction;     // TStar.Status.CustomFaction
  // D35: TStar.RandomState, advanced by FindPlanet's neighbour pick.
  std::uint32_t random_state = 0;    // TStar.RandomState
  std::uint32_t generation_seed = 0; // TStar.GenerationSeed (T2)
  std::int32_t map_diameter = 0;     // TStar.MapDiameter (T2)
  std::uint32_t constellation = 0;   // TStar.Constellation handle (D44), 0 = none
};

// THole (source/game/aGalaxy.pas:576), the tunneling points of D38.  The two
// stars are script handles (0 = nil), matching the TStar pointers the original
// compares.  Positions are in-system points (Single in the original), and
// HoleCreate2 seeds both from the same Galaxy.RandomState value.
struct HoleInfo {
  std::uint32_t id = 0;        // 1-based
  std::uint32_t handle = 0;    // ScriptFunState::objects index + 1 (kHole)
  std::uint32_t star1 = 0;     // TStar handle, 0 = nil
  std::uint32_t star2 = 0;
  float position1_x = 0.0f;    // TPointF Position1
  float position1_y = 0.0f;
  float position2_x = 0.0f;    // TPointF Position2
  float position2_y = 0.0f;
  std::int32_t created_turn = 0;  // TGalaxy.CurrentTurn when created
  std::int32_t hole_type = 1;     // 1 normal, 2 Blazer, 4 Keller
  std::u16string arcade_map_name; // THole.ArcadeMapName
};

// TConstellation (source/game/aGalaxy.pas:512), the sector graph of D44: star
// membership, adjacency, visibility and a display name.  The port has no
// generation pass, so the membership and adjacency are host-seeded.
struct ConstellationInfo {
  std::uint32_t id = 0;        // 1-based, 1..20 in the original
  std::uint32_t handle = 0;    // ScriptFunState::objects index + 1 (kConstellation)
  std::u16string name;         // GetName fallback
  bool visible = false;        // TConstellation.Visible
  std::vector<std::uint32_t> stars;     // star handles, AddStar order
  std::vector<std::uint32_t> adjacent;  // constellation handles
  std::uint8_t home_distance_tier = 3;  // TConstellation.HomeDistanceTier
};

// A queued text quest from StartTextQuest: the player-facing name, the success
// and failure captions, and (in the original) the owning script.  The port has no
// text-quest runtime, so entries accumulate without being run.
struct QueuedTextQuest {
  std::u16string name;
  std::u16string success_caption;
  std::u16string failure_caption;
};

// One CreateABShip/ConvertToABShip record the script stages for the next
// StartAB.  The original turns these into TabShipAI instances; the port keeps
// the staged fields and, for ConvertToABShip, the source ship handle.
struct StagedArcadeShip {
  std::u16string spawn_graph_key;
  std::int32_t team = 0;
  std::int32_t health_scale_percent = 100;
  std::int32_t damage_scale_percent = 100;
  std::u16string script_label;
  bool random_rewards_disabled = true;
  std::uint32_t reward_object = 0;  // handle, 0 = nil
  std::uint32_t source_ship = 0;    // ConvertToABShip source, 0 = created
};

// A queued StartVideo entry: the video resource and its soundtrack.  The port
// has no video player, so entries accumulate.
struct QueuedVideo {
  std::u16string video;
  std::u16string soundtrack;
};

// A queued StartAB battle: the map, optional background id or map name, and
// the staged arcade ship handles in staging order.
struct QueuedArcadeBattle {
  std::u16string map_name;
  std::int32_t background_id = 0;
  std::u16string background_map_name;
  std::vector<std::uint32_t> ships;  // staged arcade ship handles
};

// A queued StartRobots battle: the robot-combat map and its four captions.
struct QueuedPlanetaryBattle {
  std::u16string map_name;
  std::u16string start_text;
  std::u16string success_text;
  std::u16string failure_text;
  std::u16string place_text;
};

// One TPlayer.Quests entry: the planet handle the quest is bound to (0 = no
// planet filter) and whether it succeeded.
struct PlayerQuest {
  std::uint32_t planet = 0;
  bool successful = false;
};

// Ether (player bubble) record.  Mirrors the TMessagePlayer subset that
// SF_Ether/SF_EtherState/SF_EtherIdDelete read and write.
struct EtherEntry {
  std::u16string key;
  std::int32_t kind = 0;
  std::u16string text;
};

// GalaxyEvents()/GalaxyEvent*() record.
struct GalaxyEventEntry {
  std::int32_t turn = 0;
  std::u16string type;
  std::vector<std::int32_t> data;
};

// AddDialogOverride(name, priority[, data]) record.
struct DialogOverride {
  std::u16string name;
  std::int32_t priority = 0;
  std::uint32_t data = 0;
};

// PStorageEntry: an item the player keeps at a location instead of carrying.
// The third argument of AddItemToPlayerStorage is the storage slot the item
// goes into; nothing ported reads a slot, so the record keeps the item and its
// owner only.
struct StorageEntry {
  std::uint32_t item = 0;      // handle of the stored TItem
  std::uint32_t location = 0;  // LocationOwner handle, 0 = nil
};

// Everything the script_fun builtins read and write.  Builtin bindings are
// generated from a reference to a live instance, so the instance must outlive
// the registry returned by make_script_fun_builtins().
class ScriptFunState {
 public:
  // The turn the scripts see.  The runtime owns the canonical counter
  // (GalaxyState::current_turn) and mirrors it here before every turn; a
  // script that writes the turn (CurTurn(x)) goes through turn_writer, so
  // there is no second clock next to the canonical one.  A standalone state
  // without an owner keeps the counter itself, the way the script layer did
  // before the runtime took the clock.
  std::int32_t turn = 0;
  // The owner of the clock.  It receives the turn a script writes and keeps
  // the canonical counter; it is empty for a standalone script state.
  std::function<void(std::int32_t)> turn_writer;
  // D8b: TScript.CurrentShip - the ship the running script works with.  The
  // Player() binding answers it, so a script sees its own ship and not the
  // global player (source/script/aScript.pas:2126,2134).
  std::uint32_t current_ship = 0;  // 0 = the player ship
  std::vector<ShipInfo> ships;          // id = index + 1, 0 = nil
  std::vector<PlanetInfo> planets;      // id = index + 1, 0 = nil
  std::vector<StarInfo> stars;          // id = index + 1, 0 = nil (D21)
  // D38: TGalaxy.Holes, in creation order; id = index + 1, handle = objects + 1.
  std::vector<HoleInfo> holes;
  // D44: TGalaxy.Constellations, in creation order; id = index + 1.
  std::vector<ConstellationInfo> constellations;
  // D59: the dominator research of the three series (TDominatorSeries), the
  // progress and material GalaxyDominatorResearchPercent and
  // GalaxyDominatorResearchMaterial report.
  struct DominatorResearch {
    float progress = 0.0f;
    std::int32_t material = 0;
  };
  std::array<DominatorResearch, 3> dominator_research{};
  // D59: the player state the scripts read through the Player* builtins: the
  // deposit and debt counters, the immunity and the chameleon charges.
  std::int32_t debt_amount = 0;
  std::int32_t debt_default_count = 0;
  std::int32_t deposit_amount = 0;
  std::int32_t deposit_day_count = 0;
  double deposit_interest_rate = 0.0;
  std::int32_t disease_immunity = 0;
  std::int32_t planet_battles = 0;
  std::array<std::int32_t, 3> chameleon_charges{};
  // D59: the per-ship script data slots GetData and SetData use.
  std::array<std::int32_t, 4> ship_data{};
  // D10c: TPlanetBattleHistoryEntry (aPlayer.pas:8), the record
  // MarkRobotsMapAsUsed appends and the planetary battle screens save into
  // robotcomplate.dat.
  struct PlanetBattleHistoryEntry {
    std::int32_t map_id = 0;
    std::int32_t signed_time_ms = 0;
    std::int32_t robots_built = 0;
    std::int32_t robots_destroyed = 0;
    std::int32_t turrets_built = 0;
    std::int32_t turrets_destroyed = 0;
    std::int32_t buildings_destroyed = 0;
    std::int32_t result_code = 0;
    std::int32_t completion_mode = 0;
    std::int32_t date_turn = 0;
  };
  std::vector<PlanetBattleHistoryEntry> planet_battle_history;
  std::int32_t last_planet_battle_turn = 0;
  // D10c: TRobotMap records (source/Globals.pas:312), loaded by
  // game::planet_battles::load_robot_maps.  MarkRobotsMapAsUsed searches this
  // list by the map field.
  struct RobotMap {
    std::int32_t id = 0;
    std::u16string name;
    std::int32_t group = -1;
    std::int32_t access = 0;
    std::int32_t side = 0;
    std::int32_t length = 0;
    std::u16string map;
    std::uint32_t planet_race = 0;
    std::uint32_t player_race = 0;
    std::uint32_t player_status = 0;
    std::int32_t min_wins = 0;
    std::int32_t max_wins = 0;
    std::int32_t reiteration = 0;
    bool reinforcements_disabled = false;
    bool terron = false;
    bool demo = false;
    bool after_liberation = false;
    std::u16string gov_text_start;
    std::u16string gov_text_win;
    std::u16string gov_text_loss;
    std::u16string robots_start;
    std::u16string robots_win;
    std::u16string robots_loss;
  };
  std::vector<RobotMap> robot_maps;
  // D59: the journal records AddJournalRecord appends and the script run
  // counters the G* builtins report.
  std::vector<std::u16string> journal_records;
  std::int32_t script_run_count = 0;
  std::int32_t script_run_all_count = 0;
  std::int32_t script_last_turn_run = 0;
  // D59: the program counters of the player and the satellite count of the
  // galaxy.
  std::array<std::int32_t, 6> program_counts{};
  std::int32_t existing_satellites = 0;
  // D22 object model: one record per star/planet/ship/item, in creation
  // order.  Script handles are indices into this vector (handle = index + 1),
  // which is what makes SF_Name/SF_ShortName/SF_SetName/Dialog able to tell a
  // star from a planet the way TObject's class does in the original.
  std::vector<ScriptObject> objects;
  std::vector<ScriptItemInfo> items;    // id = index + 1 (D22)
  // D24: the physical TItem records the Create* bindings hand back, in
  // creation order; id = index + 1, handle = ScriptFunState::objects index + 1.
  std::vector<ScriptItemObject> item_objects;
  std::vector<ScriptPlaceInfo> places;  // id = index + 1 (D22)
  // D26: GetPlayer.StorageEntries, the items the player stores at a location.
  // AddItemToStorage, GetItemFromStorage and FindItemInStorage read and write
  // it; RefreshStorageBubbles has no ported counterpart.
  std::vector<StorageEntry> storage;
  std::vector<std::int32_t> group_ships;  // group index -> ship id, 0 = empty
  std::vector<std::uint8_t> tips;       // Tips(i) / TipsState(i)
  std::vector<std::u16string> sounds;   // Sound(name)
  std::vector<std::u16string> dialog_log;  // DText/DAdd/DChange/DAnswer
  std::uint32_t player_ship = 0;

  std::vector<EtherEntry> ethers;
  std::vector<GalaxyEventEntry> galaxy_events;
  std::vector<std::u16string> planet_news;
  std::vector<DialogOverride> dialog_overrides;

  // Names of the builtins whose semantics read or write game state (the D17
  // stubs, the six ship/order builtins implemented in D18 and the nine
  // goods/ruins builtins implemented in D19), in call order.  See the D17
  // report for the stubbed/computed split.
  std::vector<std::string> calls;

  std::int32_t domiks_defeated = 0;
  std::int32_t dialog_index = 0;   // last DChange(i)
  std::int32_t current_dialog = -1;  // last Dialog(id, ...) (D22)
  std::int32_t current_state = -1; // last ChangeState(state[, ship])
  bool skip_greeting = false;      // last SkipGreeting()
  // D46: the talk-session globals GetTalkShip/GetTalkType read.  The port has no
  // talk engine, so they stay 0 unless a host sets them.
  std::uint32_t talk_ship = 0;     // TalkShip, handle, 0 = nil
  std::int32_t talk_type = 0;      // TalkType
  bool talk_scripted = false;      // TalkScripted (D52)
  // D47: Month.NN localization for GameDateTxtByTurn, English by default (the
  // shipped CFG/Eng data).  A host may override it from the Lang.dat Month block.
  std::array<std::u16string, 12> month_names{
      u"January", u"February", u"March",     u"April",   u"May",      u"June",
      u"July",    u"August",   u"September", u"October", u"November", u"December"};
  // D48: the StartTextQuest queue and the current script's GQuestStatus.
  std::vector<QueuedTextQuest> queued_text_quests;
  std::int32_t gquest_status = 0;

  // D57 quest/battle/video queues and their status satellites, the counters
  // and GABStatus/GRobotStatus/GVideoStatus pairs the Start* bindings of
  // source/script/aScriptFun.pas maintain.
  std::vector<StagedArcadeShip> staged_arcade_ships;
  std::uint32_t stage_arcade_ship(StagedArcadeShip staged);
  std::vector<std::uint32_t> take_staged_arcade_ships();

  std::vector<QueuedVideo> queued_videos;
  std::int32_t gvideo_status = 0;

  std::vector<QueuedArcadeBattle> queued_arcade_battles;
  std::int32_t gab_status = 0;

  std::vector<QueuedPlanetaryBattle> queued_planetary_battles;
  std::int32_t grobot_status = 0;

  std::vector<PlayerQuest> player_quests;

  // D58 screen/media stand-ins.  The port renders no map playback and no
  // portraits, so IsFilm answers the stored mode and ShipFace round-trips the
  // PortraitFaceId integer.
  bool map_mode_playback = false;  // StarMapScreen.Mode = map_mode_playback
  std::u16string dialog_text;      // the DAddText buffer

  // D58: SharedScriptVariables, the scope every mission script links against
  // (source/script/aScript.pas:2807,3183).  The scripts of one series share
  // their state through it, so a variable the first script creates is visible
  // to the next one.
  std::map<std::string, srhd::script::Value> shared_variables;

  // D19 tabular tables.  The port ships no localization or difficulty data, so
  // goods_market carries the eight GoodsMarket rows of source/game/aConst.pas
  // verbatim and goods_names the matching InternalName rows (the identifiers
  // the scripts' goods names resolve through, and the bridge between the
  // name-based ShipInfo::cargo list and the indexed cargo_goods slots).
  // ship_type_names is the ShipTypeNames[].Name table StarRuins falls back to
  // when a ship has no type_name override; it stays empty until a caller
  // fills it.  goods_event_duration_factor stands in for
  // GalaxyDifficultyTuning[...].GoodsEventDurationFactor, which the port has
  // no copy of; 1.0 reproduces the 30 tick goods events of the easy setting.
  std::array<GoodsMarketRow, k_goods_slot_count> goods_market{
      GoodsMarketRow{300, 17, 30, 43},   GoodsMarketRow{160, 27, 40, 53},
      GoodsMarketRow{100, 62, 80, 98},   GoodsMarketRow{60, 160, 200, 240},
      GoodsMarketRow{250, 8, 12, 16},    GoodsMarketRow{120, 25, 40, 55},
      GoodsMarketRow{70, 75, 100, 125},  GoodsMarketRow{30, 250, 400, 550}};
  std::array<std::u16string, k_goods_slot_count> goods_names{
      u"Food", u"Medicine", u"Technics", u"Luxury", u"Minerals", u"Alcohol",
      u"Arms", u"Narcotics"};
  std::vector<std::u16string> ship_type_names;

  // D27 configuration.  MicroModuleTemplates of source/game/aConst.pas:1510,
  // the MicroModuls blocks of CFG/<Lang>/Lang.dat that
  // LoadMicroModuleConfiguration (aConst.pas:2582) turns into TMicroModuleInfo
  // records.  It stays empty until a caller loads the localization data, which
  // is what a run without CFG gives: BonusCount answers 0 and every FindBonus*
  // answers -1.  game::config::load_micro_module_templates fills it.
  std::vector<game::config::MicroModuleTemplate> micro_module_templates;

  // D30: WeaponInfos of source/game/aConst.pas, the Items.Weapon.Stats rows
  // load_weapon_templates reads.  Empty until a caller loads them, which is
  // what a run without CFG gives; ApplyMicroModule and the weapon improvement
  // then read a zero damage class and a normal shot type.
  std::vector<game::config::WeaponInfoTemplate> weapon_templates;

  // D51: the hull-fragility tables HullDamageSuspectibility reads, from
  // game::config::load_hull_fragility.  Empty until a caller loads them.
  std::optional<game::item::HullFragilityTables> hull_fragility_tables;

  // GetPlayer.RuinsProxy / GetPlayer.RuinsSavedDockedTo; both ship ids,
  // 0 = nil.  GetShipRuins answers with the saved docking for the proxy.
  std::uint32_t ruins_proxy = 0;
  std::uint32_t ruins_saved_docked_to = 0;

  float goods_event_duration_factor = 1.0f;

  // D21 galaxy/ship state.  next_ship_id feeds GalaxyShipId and the
  // galaxy_id of every ship added afterwards; main_pirate_planet is what
  // PlanetPirateClan reports; random_state stands in for
  // Galaxy.RandomState that Rnd draws from.
  std::uint32_t next_ship_id = 1;
  std::uint32_t next_planet_id = 1;
  std::uint32_t main_pirate_planet = 0;
  std::int32_t coalition_defeated_turn = 0;
  std::int32_t random_state = 1234567;
  // D10b: TGalaxy.IsChaoticRandomEnabled (aGalaxy.pas:9829) - the custom-rules
  // chaotic flag the seeded helpers honor by ignoring the seed.  A runtime
  // host sets it from GalaxyState::custom_rules; scripts alone leave it false.
  bool chaotic_random = false;
  // D30: TGalaxy.CurrentTurn, which the improvement paths seed their stat
  // rolls from, and GetPlayer.PilotRace, the owner id CreateDefaultItemByType
  // hands a fresh hull.  A new Ranger starts as oiHuman.
  std::int32_t current_turn = 0;
  std::uint32_t player_race = k_owner_human;
  bool robot_support = false;   // RobotInterface.Support() == 0
  bool scan_locked = false;     // GetPlayer.ScanLocked
  bool talk_locked = false;     // GetPlayer.TalkLocked
  bool no_jump = false;         // GetPlayer.NoJump (D35)

  // D29 galaxy/player state for the accessors of source/script/aScriptFun.pas
  // that the corpus calls most often.  The port has no TGalaxy object, so the
  // fields live here the way the D21 mission flags do.
  std::int32_t galaxy_tech_level = 0;    // TGalaxy.TechLevel, 0..8
  // D-B1: the economy fields and spawn counters the Buy* creators use.
  economy::EconomyConfig economy;        // TGalaxy economy fields
  config::EquipmentConfig equipment;     // C2: Items.* sizes for ship spawns
  config::HullSeriesTable hull_series;   // C3: HullType table for spawns
  std::uint32_t transport_count = 0;     // TGalaxy.TransportCount
  std::uint32_t ranger_count = 0;        // TGalaxy.RangerCount
  std::uint32_t days_since_last_npc_ship_spawn = 0;  // per-star spawn counter
  // TPlayer.PendingDockDialogue: the ruins/government dialogue the game opens
  // after a turn.  GotoGov reads and writes it.
  std::int32_t pending_dock_dialogue = 0;
  // TGalaxy.PirateClanCount and TGalaxy.PirateCount.  ShipOwner keeps the pair
  // in step when a ship crosses between the pirate clan and another owner; no
  // ported binding reads them yet, so the counters are the observable part of
  // that bookkeeping and stay here for the clan bindings to come.
  std::int32_t pirate_clan_count = 0;
  std::int32_t pirate_count = 0;
  // TPlayer.PiratePartners, the pirate ships whose partner is the player; the
  // PlayerPirates binding counts and indexes it.
  std::vector<std::uint32_t> player_pirate_partners;
  // TGalaxy.DifficultyLevels, the eight dominator-difficulty entries the
  // GalaxyDiffLevels binding remaps to percents; a new galaxy starts them at 1.
  std::array<std::uint8_t, 8> difficulty_levels{1, 1, 1, 1, 1, 1, 1, 1};

  // D34/D37: TPlayer.PirateClanReal, a Boolean that says whether the player
  // belongs to a pirate clan.  ShipInPirateClan reads it for the player ship and
  // ShipJoinsClan sets it; it starts false.
  bool pirate_clan_real = false;
  // D37: TPlayer.InPrison and TGalaxy.PirateWinType/PirateWinTurn, which
  // ShipInPrison and PirateWin read and write.
  bool in_prison = false;
  std::int32_t pirate_win_type = 0;
  std::int32_t pirate_win_turn = 0;
  // D40: end-game and auto-battle state.  EndGame sets the reason and the
  // requested screen; AutoBattle stores the pending follow target.  The screen is
  // 27 (gameEnd) or 31 (about); 0 means none.
  std::int32_t game_end_reason = 0;
  std::int32_t requested_screen = 0;
  bool about_return_to_scores = false;
  std::uint32_t pending_player_follow_target = 0;
  // The special dominator ships Blazer/Keller/Terron report; ship ids, 0 = nil.
  std::uint32_t blazer_ship_id = 0;
  std::uint32_t keller_ship_id = 0;
  std::uint32_t terron_ship_id = 0;
  // aScript.pas ScriptTakeoffRequested, set by ExtremalTakeOff and consumed by
  // the turn dispatcher; the port has no dispatcher yet, so the flag just sits.
  bool script_takeoff_requested = false;
  // TPlayer.BlackHoleKillCount/HyperspaceKillCount, kinds 7 and 8 of ShipStatistic.
  std::int32_t black_hole_kill_count = 0;
  std::int32_t hyperspace_kill_count = 0;

  // D21 mission flags.  The Blazer/Keller/Terron sequences are driven by the
  // turn each SF_* stamps, exactly like the Galaxy fields of the original;
  // the port keeps them on the state because it has no Galaxy object.
  std::uint32_t blazer_landing_planet = 0;
  std::int32_t blazer_self_destruct_turn = 0;
  bool keller_finish_requested = false;
  std::int32_t keller_leave_turn = 0;
  std::uint32_t keller_research_star = 0;
  // D49: TGalaxy.KellerTargetStar, the star the Keller dominators head for;
  // BuildListOfQuestPossibleLocations excludes it.
  std::uint32_t keller_target_star = 0;
  std::int32_t terron_weapon_lock_turn = 0;
  std::int32_t terron_grow_lock_turn = 0;
  std::int32_t terron_landing_lock_turn = 0;
  std::int32_t terron_to_star_turn = 0;

  // Adds a ship and binds it to `group`; returns its script handle.
  std::uint32_t AddShip(const std::u16string& name, std::int32_t group = -1);
  // Adds a planet; returns its script handle.
  std::uint32_t AddPlanet(const std::u16string& name);
  // Adds a star; returns its script handle.
  std::uint32_t AddStar(const std::u16string& name, std::int32_t x = 0,
                        std::int32_t y = 0);
  // Adds a script item; returns its script handle (D22).
  std::uint32_t AddItem(const std::u16string& name);
  // Adds a physical item of the given class and TItemType; `name` is its
  // ConfigBlockName and doubles as the object name SF_Name reads (D24).
  std::uint32_t AddItemObject(ScriptItemClass cls, std::uint32_t item_type,
                              const std::u16string& name = std::u16string{});
  // Adds a script place; returns its 1-based index (D22).
  std::uint32_t AddPlace(const std::u16string& name, std::int32_t star = 0,
                         std::int32_t radius = 0);
  // Appends an object record; returns its handle.  Used by AddShip,
  // AddPlanet, AddStar and AddItem.
  std::uint32_t RegisterObject(ScriptObjectKind kind, std::uint32_t id,
                               const std::u16string& name);
  // Handle lookups; nullptr for handle 0 or an unknown handle.
  const ScriptObject* ObjectAt(std::uint32_t handle) const;
  ScriptObject* ObjectAt(std::uint32_t handle);
  // Resolves a handle to the record of its kind; nullptr on a kind mismatch.
  ShipInfo* ShipFor(std::uint32_t handle);
  const ShipInfo* ShipFor(std::uint32_t handle) const;
  PlanetInfo* PlanetFor(std::uint32_t handle);
  const PlanetInfo* PlanetFor(std::uint32_t handle) const;
  StarInfo* StarFor(std::uint32_t handle);
  const StarInfo* StarFor(std::uint32_t handle) const;
  ScriptItemInfo* ItemFor(std::uint32_t handle);
  const ScriptItemInfo* ItemFor(std::uint32_t handle) const;
  // Resolves a handle to the physical item record; nullptr on a kind mismatch.
  // A freed record still resolves, so FreeItem can mark it (D24).
  ScriptItemObject* ItemObjectFor(std::uint32_t handle);
  const ScriptItemObject* ItemObjectFor(std::uint32_t handle) const;
  const ShipInfo* FindShip(std::uint32_t id) const;
  ShipInfo* FindShip(std::uint32_t id);
  const PlanetInfo* FindPlanet(std::uint32_t id) const;
  PlanetInfo* FindPlanet(std::uint32_t id);
  const StarInfo* FindStar(std::uint32_t id) const;
  StarInfo* FindStar(std::uint32_t id);
  // D38: adds a hole (star1/star2 are star handles, 0 = nil); returns its handle.
  std::uint32_t AddHole(std::uint32_t star1, std::uint32_t star2);
  HoleInfo* HoleFor(std::uint32_t handle);
  const HoleInfo* HoleFor(std::uint32_t handle) const;
  HoleInfo* FindHole(std::uint32_t id);
  const HoleInfo* FindHole(std::uint32_t id) const;
  // D44: adds a constellation and returns its handle; AssignStarToConstellation
  // links a star to it both ways, matching TConstellation.AddStar.
  std::uint32_t AddConstellation(const std::u16string& name);
  void AssignStarToConstellation(std::uint32_t constellation_handle,
                                 std::uint32_t star_handle);
  ConstellationInfo* ConstellationFor(std::uint32_t handle);
  const ConstellationInfo* ConstellationFor(std::uint32_t handle) const;
  ConstellationInfo* FindConstellation(std::uint32_t id);
  const ConstellationInfo* FindConstellation(std::uint32_t id) const;
  // D53: advances every ship's order one turn through srhd_game_travel (move,
  // takeoff, land, follow); jump/hole/teleport stay put until the engine model.
  void advance_ship_orders();
  // The world step of a turn over the script galaxy: advance the ship orders
  // and rotate the planet orbits.  The turn counters are not touched - the
  // runtime owns the clock - so the world step can run between the script
  // phase and the increment without counting the day twice.
  void advance_world_step();
  // D-T1: one turn tick over the script galaxy: bump the turn counters, advance
  // ship orders and rotate the planet orbits.  The counters only move for a
  // state without a clock owner; a state owned by the runtime leaves the
  // counter to its owner.
  void advance_turn();
  // C8a: fills a planet's equipment shop (hull/fuel/engine/radar/scanner) from
  // the Items.* sizing table and the planet's invention levels, seeded by its
  // random state.  Buying/equipping (BuyEquipmentAtLocation) is later.
  void generate_equipment_shop(PlanetInfo& planet);
  // C8b: simplified BuyEquipmentAtLocation.  Buys the first affordable offer for
  // each empty equipment slot (fuel/engine/radar/scanner only; no evaluation,
  // resale or weapon replacement), moving it from the planet shop into the ship.
  // Returns the number of items bought.
  int buy_equipment_at_planet(ShipInfo& ship, PlanetInfo& planet);
  // C8/U6: buys one specific shop offer into a free slot if affordable.
  bool buy_one_offer(ShipInfo& ship, PlanetInfo& planet,
                     std::uint32_t offer_handle);
  // `ship` is a script handle; group_ships stores handles too.
  void SetGroupShip(std::int32_t group, std::uint32_t ship);
  // D10b: TShip.RebuildEquipmentCache (aShip.pas:6462).  An equipped item whose
  // item type has no slot on this hull - except the fuel/engine pair, which the
  // original never unequips - loses its equipped flag.  Goods and other
  // unsupported types are ignored.
  void rebuild_equipment_cache(ShipInfo& ship);
  void Tip(std::size_t index, bool shown);
  bool TipState(std::size_t index) const;
  std::size_t CallCount(std::string_view name) const;
};

// Builds the D17 `script fun` layer: the default expression builtins plus the
// SF_* bindings of source/script/aScriptFun.pas that the mission scripts use.
srhd::script::BuiltinRegistry make_script_fun_builtins(ScriptFunState& state);

// D58: registers the scope constants of source/script/aScriptFun.pas:15934-16015
// (owners, relations, careers, programs, awards, item and ship types) in the
// given registry.
void register_scope_constants(srhd::script::BuiltinRegistry& registry);

// D58: prepares a mission script for execution.  The program's variables come
// from the container's local block, and the shared scope - the one every
// script of the series links against (source/script/aScript.pas:1207,2807) -
// comes from the container's shared block.
srhd::script::Program make_script_program(
    const std::u16string& source, ScriptFunState& state,
    const std::vector<srhd::game::script::ScriptVariable>& locals,
    const std::vector<srhd::game::script::ScriptVariable>& shared);

} // namespace srhd::game::script_fun