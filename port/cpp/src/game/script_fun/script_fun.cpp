#include "srhd/game/script_fun/script_fun.hpp"
#include "srhd/core/rng.hpp"

#include "srhd/core/text.hpp"
#include "srhd/game/config/micro_module.hpp"
#include "srhd/game/space/position.hpp"
#include "srhd/game/travel/travel.hpp"
#include "srhd/script/builtins.hpp"
#include "srhd/script/error.hpp"
#include "srhd/script/value.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace srhd::game::script_fun {
namespace {

using srhd::script::BuiltinArgumentList;
using srhd::script::BuiltinRegistry;
using srhd::script::ScriptError;
using srhd::script::Value;
using srhd::script::ValueKind;
using srhd::script::make_default_builtins;

// ReplaceAllWideString and WrapTextInColor of source/core/aMyFunction.pas.
using srhd::core::replace_all;
using srhd::core::wrap_text_in_color;

void append_utf8(std::string& output, std::uint32_t code) {
  if (code < 0x80u) {
    output.push_back(static_cast<char>(code));
  } else if (code < 0x800u) {
    output.push_back(static_cast<char>(0xC0u | (code >> 6)));
    output.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
  } else if (code < 0x10000u) {
    output.push_back(static_cast<char>(0xE0u | (code >> 12)));
    output.push_back(static_cast<char>(0x80u | ((code >> 6) & 0x3Fu)));
    output.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
  } else {
    output.push_back(static_cast<char>(0xF0u | (code >> 18)));
    output.push_back(static_cast<char>(0x80u | ((code >> 12) & 0x3Fu)));
    output.push_back(static_cast<char>(0x80u | ((code >> 6) & 0x3Fu)));
    output.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
  }
}

// LocalizedColorText(): expands the two colour shortcuts the mission scripts
// use.  The .scr files carry no language config, so the lookup itself is the
// identity; see the D17 report.
std::string expand_color_shortcuts(const std::string& text) {
  return replace_all(replace_all(text, "<clr>", "<color=255,240,100>"),
                     "<clrEnd>", "</color>");
}

std::size_t argument_count(const BuiltinArgumentList& av) {
  return av.empty() ? 0 : av.size() - 1;
}

std::string argument_error(const std::string& name, std::size_t count,
                           std::size_t expected) {
  return "Error.Script " + name + ": expected " + std::to_string(expected) +
         " arguments, got " + std::to_string(count);
}

void require_argc(std::size_t count, std::size_t expected,
                  const std::string& name) {
  if (count != expected) {
    throw ScriptError(argument_error(name, count, expected));
  }
}

void require_min_argc(std::size_t count, std::size_t minimum,
                      const std::string& name) {
  if (count < minimum) {
    throw ScriptError(argument_error(name, count, minimum));
  }
}

bool is_string(const Value& value) {
  return value.kind() == ValueKind::String;
}

int arg_int(const Value& value) { return value.as_int(); }

std::uint32_t arg_dword(const Value& value) { return value.as_dword(); }

std::string arg_text(const Value& value) { return value.as_string(); }

// A script handle is an index into ScriptFunState::objects.  Handles below the
// registered count go through the object record, so the kind decides which
// vector is indexed; a handle above it is read as the kind-local id of the
// collection the caller expects, which keeps the pre-D22 call sites (and the
// fixtures that build states by hand) working.
std::uint32_t object_ship_id(const ScriptFunState& state,
                             const Value& value) {
  const std::uint32_t handle = arg_dword(value);
  if (handle == 0) {
    return 0;
  }
  const ScriptObject* object = state.ObjectAt(handle);
  if (object != nullptr) {
    return object->kind == ScriptObjectKind::kShip ? object->id : 0;
  }
  return handle <= state.ships.size() ? handle : 0;
}

std::uint32_t object_planet_id(const ScriptFunState& state,
                               const Value& value) {
  const std::uint32_t handle = arg_dword(value);
  if (handle == 0) {
    return 0;
  }
  const ScriptObject* object = state.ObjectAt(handle);
  if (object != nullptr) {
    if (object->kind == ScriptObjectKind::kPlanet) {
      return object->id;
    }
    // A literal planet id in front of a registered object of another kind:
    // read it as the kind-local id, the pre-D22 convention.
    return handle <= state.planets.size() ? handle : 0;
  }
  return handle <= state.planets.size() ? handle : 0;
}

ShipInfo* resolve_ship(ScriptFunState& state, const Value& value) {
  const std::uint32_t id = object_ship_id(state, value);
  return id == 0 ? nullptr : &state.ships[id - 1];
}

PlanetInfo* resolve_planet(ScriptFunState& state, const Value& value) {
  const std::uint32_t id = object_planet_id(state, value);
  return id == 0 ? nullptr : &state.planets[id - 1];
}

StarInfo* resolve_star(ScriptFunState& state, const Value& value) {
  const std::uint32_t handle = arg_dword(value);
  if (handle == 0) {
    return nullptr;
  }
  if (const ScriptObject* object = state.ObjectAt(handle)) {
    if (object->kind == ScriptObjectKind::kStar) {
      return state.FindStar(object->id);
    }
    return handle <= state.stars.size() ? state.FindStar(handle) : nullptr;
  }
  return handle <= state.stars.size() ? state.FindStar(handle) : nullptr;
}

// The relation table shared by SF_RelationToRanger: ships and planets both
// carry per-ranger relations, so the object argument is resolved both ways.
std::vector<std::int32_t>* ranger_relations_of(ScriptFunState& state,
                                               const Value& object) {
  if (ShipInfo* ship = resolve_ship(state, object)) {
    return &ship->ranger_relations;
  }
  if (PlanetInfo* planet = resolve_planet(state, object)) {
    return &planet->ranger_relations;
  }
  return nullptr;
}

// SF_Name: TStar/TPlanet answer with their name, TShip with
// GetFullName(' ') = type name + separator + name, TItem/TScriptItem with
// their display name, anything else with 'NameError'.
std::u16string object_full_name(const ScriptFunState& state,
                                const Value& object) {
  const std::uint32_t handle = arg_dword(object);
  const ScriptObject* info = state.ObjectAt(handle);
  if (info == nullptr) {
    return u"NameError";
  }
  if (info->kind == ScriptObjectKind::kShip) {
    const ShipInfo* ship = state.ShipFor(handle);
    if (ship == nullptr) {
      return u"NameError";
    }
    std::u16string full = ship->type_name.empty() ? info->name
                                                  : ship->type_name + u" " + info->name;
    return full;
  }
  if (info->kind == ScriptObjectKind::kItem) {
    const ScriptItemInfo* item = state.ItemFor(handle);
    return item == nullptr ? u"NameError" : item->name;
  }
  if (info->kind == ScriptObjectKind::kHole) {
    return u"NameError";
  }
  return info->name;
}

// SF_ShortName: TShip.GetName is the bare name, TItem.GetShortName is empty in
// this build, so both fall back to the object name.
std::u16string object_short_name(const ScriptFunState& state,
                                 const Value& object) {
  const std::uint32_t handle = arg_dword(object);
  const ScriptObject* info = state.ObjectAt(handle);
  if (info == nullptr) {
    return u"NameError";
  }
  if (info->kind == ScriptObjectKind::kHole) {
    return u"NameError";
  }
  return info->short_name.empty() ? info->name : info->short_name;
}

ShipInfo& require_ship(ScriptFunState& state,
                                       const Value& value,
                                       const std::string& name) {
  ShipInfo* ship = resolve_ship(state, value);
  if (ship == nullptr) {
    throw ScriptError("Error.Script " + name + ": nil ship");
  }
  return *ship;
}

std::int32_t bound_ship(const ScriptFunState& state, std::int32_t group,
                        const std::string& name) {
  if (group < 0 || static_cast<std::size_t>(group) >= state.group_ships.size()) {
    throw ScriptError("Error.Script " + name + ": unknown group");
  }
  return state.group_ships[static_cast<std::size_t>(group)];
}

void record_call(ScriptFunState& state, const std::string& name) {
  state.calls.push_back(name);
}

// The item builtins take a TItem handle or a TScriptItem handle and unwrap the
// binding the way the original does (`if Obj is TScriptItem then Item :=
// TScriptItem(Obj).Item`).  A freed record reads as nil, which is what the
// dangling pointer of the original behaves like once the item is gone.
ScriptItemObject* resolve_item(ScriptFunState& state, const Value& value) {
  const std::uint32_t handle = arg_dword(value);
  if (handle == 0) {
    return nullptr;
  }
  if (ScriptItemObject* item = state.ItemObjectFor(handle)) {
    return item->freed ? nullptr : item;
  }
  const ScriptItemInfo* binding = state.ItemFor(handle);
  if (binding == nullptr || binding->item == 0) {
    return nullptr;
  }
  ScriptItemObject* item = state.ItemObjectFor(binding->item);
  return item != nullptr && !item->freed ? item : nullptr;
}

// TList.IndexOf over a container of item handles: the position of the item, or
// -1 when the container does not hold it.
int container_index(const std::vector<std::uint32_t>& items,
                    std::uint32_t handle) {
  const auto found = std::find(items.begin(), items.end(), handle);
  return found == items.end() ? -1
                              : static_cast<int>(found - items.begin());
}

// TPlanet.UpdateOwnerFlags (source/game/aPlanet.pas $7775D8): the one flag the
// planet derives from its owner.  TOwnerMask is a Delphi `set of 0..7`, so the
// test is membership, not a bitwise and: PlanetOwnerMasks.Coalition is $1F,
// bits 0..4, i.e. oiMaloc..oiGaal.  oiDominator, oiUninhabited and oiPirate
// therefore leave the planet unowned, and oiMaloc owns it.
void update_planet_owner_flags(PlanetInfo& planet) {
  planet.coalition_owned =
      ((k_planet_owner_mask_coalition >> planet.owner) & 1U) != 0;
}

// SF_StarPlanets: TStar.Planets.  The port stores the link the other way
// round, on PlanetInfo::star, so the list is the planets whose star handle is
// `star.handle`, in creation order - the order the original's galaxy appends
// them in, and one that cannot leave a stale entry behind when a planet moves.
std::vector<std::uint32_t> star_planet_handles(const ScriptFunState& state,
                                               const StarInfo& star) {
  std::vector<std::uint32_t> handles;
  for (const PlanetInfo& planet : state.planets) {
    if (planet.star == static_cast<std::int32_t>(star.handle)) {
      handles.push_back(planet.handle);
    }
  }
  return handles;
}

// The ships whose Star points at `star_handle`, in creation order, the port's
// analogue of TStar.Ships for the roster scans.
std::vector<std::uint32_t> ships_in_star(const ScriptFunState& state,
                                         std::uint32_t star_handle) {
  std::vector<std::uint32_t> handles;
  for (const ShipInfo& ship : state.ships) {
    if (ship.star == static_cast<std::int32_t>(star_handle)) {
      handles.push_back(ship.handle);
    }
  }
  return handles;
}

int faction_control_percent(const ScriptFunState& state,
                             std::int32_t faction) {
  int held = 0;
  for (const StarInfo& star : state.stars) {
    if (star.custom_faction.empty() && star.control_faction == faction) {
      ++held;
    }
  }
  return srhd::game::economy::faction_control_percent(
      held, static_cast<int>(state.stars.size()));
}

// Skeleton ship spawner shared by BuyPirate/BuyWarrior/BuyTransport: identity,
// budget and planet link only.  Equipment, hull series and derived stats wait on
// the Main.dat loaders, a documented divergence.
std::uint32_t create_buy_ship(ScriptFunState& state, const PlanetInfo& planet,
                              std::uint32_t type_id, std::int32_t budget,
                              std::uint32_t owner, std::uint8_t pilot_race,
                              const char16_t* name, int hull_size_index,
                              int hull_type) {
  const std::uint32_t handle = state.AddShip(name);
  ShipInfo& ship = state.ships.back();
  ship.type_id = type_id;
  ship.owner = owner;
  ship.pilot_race = pilot_race;
  ship.money = budget;
  ship.star = planet.star;
  ship.planet = static_cast<std::int32_t>(planet.handle);
  ship.home_planet = planet.handle;
  ship.creation_turn = state.current_turn;

  // C2: a real hull/fuel/engine from the Items.* sizing table.  Hull series,
  // prices and radar are deferred, so the hull is a plain kHull item sized by
  // EquipmentSizeFactors at the requested index.
  const srhd::game::config::EquipmentConfig& equipment = state.equipment;
  const double factor =
      hull_size_index >= 0 && hull_size_index < 5
          ? equipment.k_size_factors[static_cast<std::size_t>(hull_size_index)]
          : 1.0;
  const int hull_size =
      static_cast<int>(std::lround(equipment.hull_base_size * factor));
  if (hull_size > 0) {
    const std::uint32_t hull =
        state.AddItemObject(ScriptItemClass::kHull, 42, u"Hull");
    ScriptItemObject* hull_object = state.ItemObjectFor(hull);
    if (hull_object != nullptr) {
      hull_object->weight = hull_size;
      hull_object->hull_points = hull_size;
    }
    ship.inventory.insert(ship.inventory.begin(), hull);
    ship.equipped_hull = hull;
    ship.hull_weight = hull_size;
    ship.hull_points = hull_size;
    if (!state.hull_series.series.empty()) {
      std::uint32_t series_seed =
          static_cast<std::uint32_t>(state.random_state);
      const int chosen = srhd::game::config::select_hull_series(
          state.hull_series, pilot_race, hull_type, 0, 1000000,
          state.galaxy_tech_level, series_seed);
      state.random_state = static_cast<std::int32_t>(series_seed);
      hull_object->hull_series = chosen;
      if (chosen >= 0 &&
          static_cast<std::size_t>(chosen) < state.hull_series.series.size()) {
        const auto& definition =
            state.hull_series.series[static_cast<std::size_t>(chosen)];
        if (definition.size_percent > 0 && definition.size_percent != 100) {
          const int scaled = static_cast<int>(
              std::lround(hull_size * definition.size_percent / 100.0));
          hull_object->weight = scaled;
          hull_object->hull_points = scaled;
          ship.hull_weight = scaled;
          ship.hull_points = scaled;
        }
      }
    }
    for (std::size_t kind = 0; kind < ship.slot_counts.size(); ++kind) {
      const int base =
          equipment.k_default_hull_slot_counts[kind];
      int value = base;
      if (hull_object->hull_series >= 0 &&
          static_cast<std::size_t>(hull_object->hull_series) <
              state.hull_series.series.size()) {
        value += state.hull_series.series[static_cast<std::size_t>(
                     hull_object->hull_series)]
                     .slot_bonuses[kind];
      }
      const int minimum =
          equipment.k_minimum_hull_slot_counts[kind];
      ship.slot_counts[kind] = std::max(minimum, std::min(value, base));
    }
    const int hull_level =
        std::max(1, std::min(state.galaxy_tech_level, 8));
    hull_object->level = hull_level;
    hull_object->cost =
        srhd::game::economy::hull_generated_cost(hull_object->weight, hull_level,
                                                 ship.slot_counts);
    if (hull_object->hull_series >= 0 &&
        static_cast<std::size_t>(hull_object->hull_series) <
            state.hull_series.series.size()) {
      const auto& definition =
          state.hull_series.series[static_cast<std::size_t>(
              hull_object->hull_series)];
      hull_object->cost = srhd::game::economy::round_and_truncate_to_tens(
          hull_object->cost / 100.0 * definition.cost_percent);
    }
  }
  // C7: fuel/engine/radar/scanner items with their generated costs.
  const int level = std::max(1, std::min(state.galaxy_tech_level, 8));
  const int owner_index = static_cast<int>(owner);
  const auto add_equipment = [&](std::uint32_t item_type, int item_weight,
                                 int slot, std::int32_t item_cost) {
    const std::uint32_t item =
        state.AddItemObject(ScriptItemClass::kEquipment, item_type);
    if (ScriptItemObject* object = state.ItemObjectFor(item)) {
      object->weight = item_weight;
      object->level = level;
      object->owner = owner;
      object->cost = item_cost;
      object->equipped_flag = true;
      object->assigned_slot = slot;
    }
    ship.inventory.push_back(item);
  };
  const int fuel_size = static_cast<int>(
      std::lround(equipment.fuel_tanks_base_size *
                  equipment.k_size_factors[4]));
  if (fuel_size > 0) {
    add_equipment(
        static_cast<std::uint32_t>(k_item_type_fuel_tanks), fuel_size, 0,
        srhd::game::economy::fuel_tanks_generated_cost(
            fuel_size, level, equipment.fuel_tanks_base_size, owner_index));
    ship.fuel = fuel_size;
    ship.fuel_capacity = fuel_size;
  }
  const int engine_size = static_cast<int>(
      std::lround(equipment.engine_base_size * equipment.k_size_factors[0]));
  if (engine_size > 0) {
    add_equipment(
        static_cast<std::uint32_t>(k_item_type_engine), engine_size, 1,
        srhd::game::economy::engine_generated_cost(
            engine_size, level, equipment.engine_base_size, owner_index));
  }
  ship.engine = level;
  if (equipment.engine_jump[level] > 0) {
    ship.jump_range = equipment.engine_jump[level];
  }
  if (equipment.engine_speed[level] > 0) {
    ship.speed = equipment.engine_speed[level];
  }
  const int radar_size = static_cast<int>(
      std::lround(equipment.radar_base_size * equipment.k_size_factors[1]));
  if (radar_size > 0) {
    add_equipment(
        static_cast<std::uint32_t>(k_item_type_radar), radar_size, 2,
        srhd::game::economy::radar_generated_cost(
            radar_size, level, equipment.radar_base_size, owner_index));
  }
  const int scanner_size = static_cast<int>(
      std::lround(equipment.scanner_base_size * equipment.k_size_factors[1]));
  if (scanner_size > 0) {
    add_equipment(
        static_cast<std::uint32_t>(k_item_type_scaner), scanner_size, 3,
        srhd::game::economy::scanner_generated_cost(
            scanner_size, level, equipment.scanner_base_size, owner_index));
  }
  return handle;
}

// CalcValue of SF_FindPlanetByAdvancement (aScriptFun.pas:11587): the weighted
// sum of a planet's invention levels.  Weights fold the three loops into one:
// 1 each, +2 for levels 0..7, +8 for 7, +4 for 0 and +2 for 5.
int planet_advancement_score(const PlanetInfo& planet) {
  int score = 0;
  for (std::size_t level = 0; level < planet.invention_levels.size(); ++level) {
    score += planet.invention_levels[level];
  }
  for (std::size_t level = 0; level < 8; ++level) {
    score += 2 * planet.invention_levels[level];
  }
  score += 8 * planet.invention_levels[7] + 4 * planet.invention_levels[0] +
           2 * planet.invention_levels[5];
  return score;
}

// MicroModuleTemplates[index] behind the range check every SF_Bonus* applies.
// The original indexes the dynamic array unguarded in SF_BonusCustomTag and
// SF_BonusValue, which reads past its end; the port raises instead.
const game::config::MicroModuleTemplate* micro_module_at(
    const ScriptFunState& state, int index, const std::string& name) {
  if (index < 0 ||
      static_cast<std::size_t>(index) >= state.micro_module_templates.size()) {
    throw ScriptError("Error.Script " + name + " - number out of range");
  }
  return &state.micro_module_templates[static_cast<std::size_t>(index)];
}

// TCountableItem.CanMerge (source/game/aItem.pas $745E2C): a stack absorbs
// another only when both are countable, they are not the same record, they
// carry the same ItemType, they carry the same DominatorSeries when they are
// protoplasm, and they carry the same configuration name.
bool countable_can_merge(const ScriptItemObject& first,
                         const ScriptItemObject& second) {
  if (!item_is_countable(first.cls) || !item_is_countable(second.cls)) {
    return false;
  }
  if (first.handle == second.handle) {
    return false;
  }
  if (first.item_type != second.item_type) {
    return false;
  }
  if (first.cls == ScriptItemClass::kProtoplasm &&
      first.subrace != second.subrace) {
    return false;
  }
  return first.config_name == second.config_name;
}

// TCountableItem.Merge (source/game/aItem.pas $745EA8): the other stack is left
// alone, the stack count adds up, the weight is re-derived from the unit size
// and the price simply adds up.  TCountableItem.GetUnitSize reads
// Items.CustomCountables.<Name>.UnitSize from the language configuration and
// falls back to one, which is the value the port models - D27 loads that
// configuration for MicroModuls, but the CustomCountables block stays unread -
// so the merged weight is the merged count.
void countable_merge(ScriptItemObject& destination,
                     const ScriptItemObject& source) {
  destination.quantity += source.quantity;
  destination.weight = destination.quantity;
  destination.cost += source.cost;
}

// The goods merge of SF_AddItemToStorage: two stacks of one ItemType add up
// their quantities, weights and prices.  This is not TCountableItem.CanMerge -
// the configuration name plays no part here, and the merged stack keeps its own
// weight and cost instead of re-deriving them.
void goods_merge(ScriptItemObject& destination,
                 const ScriptItemObject& source) {
  destination.quantity += source.quantity;
  destination.weight += source.weight;
  destination.cost += source.cost;
}

// The shop list of a TPlanet or of a TRuins object, the only two classes
// SF_AddItemToShop/SF_GetItemFromShop/SF_ShopItems accept.  The resolve_* helpers
// read a registered handle of another kind as a kind-local id whenever the
// number is small enough, which is right for the pre-D22 call sites but wrong
// for a class test, so this one reads the object record first and only falls
// back to the id convention when there is no record.
std::vector<std::uint32_t>* shop_items(ScriptFunState& state,
                                       const Value& value) {
  const std::uint32_t handle = arg_dword(value);
  if (handle == 0) {
    return nullptr;
  }
  if (const ScriptObject* object = state.ObjectAt(handle)) {
    if (object->kind == ScriptObjectKind::kPlanet) {
      PlanetInfo* planet = state.PlanetFor(handle);
      return planet != nullptr ? &planet->equipment_shop : nullptr;
    }
    if (object->kind == ScriptObjectKind::kShip) {
      ShipInfo* ship = state.ShipFor(handle);
      return ship != nullptr && ship->is_ruins ? &ship->equipment_shop
                                               : nullptr;
    }
    return nullptr;
  }
  return handle <= state.planets.size()
             ? &state.planets[handle - 1].equipment_shop
             : nullptr;
}

// CreateItemByType (source/game/aItem.pas): the class a TItemType constructs.
// Outside those ranges no class covers the type and the original raises (or,
// natively, allocates without raising), which the port reports as kNone.
ScriptItemClass item_class_of_type(std::uint32_t item_type) {
  if (item_type >= k_item_type_goods_first &&
      item_type <= k_item_type_goods_last) {
    return ScriptItemClass::kGoods;
  }
  if (item_type >= k_item_type_artefact_first &&
      item_type <= k_item_type_artefact_last) {
    return item_type == k_item_type_artefact ||
                   item_type == k_item_type_artefact2
               ? ScriptItemClass::kArtefactCustom
               : ScriptItemClass::kArtefact;
  }
  switch (item_type) {
  case k_item_type_hull:
    return ScriptItemClass::kHull;
  case k_item_type_protoplasm:
    return ScriptItemClass::kProtoplasm;
  case k_item_type_useless_item:
    return ScriptItemClass::kUselessItem;
  case k_item_type_micro_module:
    return ScriptItemClass::kMicroModule;
  case k_item_type_cistern:
    return ScriptItemClass::kCistern;
  case k_item_type_satellite:
    return ScriptItemClass::kSatellite;
  case k_item_type_useless_countable:
    return ScriptItemClass::kCountable;
  case k_item_type_treasure_map:
    return ScriptItemClass::kTreasureMap;
  default:
    break;
  }
  if (item_type >= k_item_type_weapon_first &&
      item_type <= k_item_type_weapon_last) {
    return ScriptItemClass::kWeapon;
  }
  if (item_type == k_item_type_custom_weapon) {
    return ScriptItemClass::kCustomWeapon;
  }
  if (item_type >= k_item_type_equipment_first &&
      item_type <= k_item_type_equipment_last) {
    return ScriptItemClass::kEquipment;
  }
  return ScriptItemClass::kNone;
}

// GetAverageItemSize (source/game/aConst.pas) for the artefact types it names
// inline; the equipment and weapon branches read runtime variables and the
// WeaponInfos table the port has no copy of, so they stay zero.
int average_item_size(std::uint32_t item_type) {
  static constexpr std::int32_t k_sizes[] = {
      12,  // t_ArtefactHull
      4,   // t_ArtefactFuel
      12,  // t_ArtefactSpeed
      7,   // t_ArtefactPower
      10,  // t_ArtefactRadar
      8,   // t_ArtefactScaner
      10,  // t_ArtefactDroid
      3,   // t_ArtefactNano
      3,   // t_ArtefactHook
      12,  // t_ArtefactDef
      5,   // t_ArtefactAnalyzer
      10,  // t_ArtefactMiniExpl
      20,  // t_ArtefactAntigrav
      3,   // t_ArtefactTransmitter
      5,   // t_ArtefactBomb
      50,  // t_ArtefactTranclucator
      5,   // t_ArtDefToEnergy
      8,   // t_ArtEnergyPulse
      5,   // t_ArtEnergyDef
      10,  // t_ArtSplinter
      5,   // t_ArtDecelerate
      6,   // t_ArtMissileDef
      6,   // t_ArtForsage
      7,   // t_ArtWeaponToSpeed
      5,   // t_ArtGiperJump
      3,   // t_ArtBlackHole
      9,   // t_ArtDefToArms1
      7,   // t_ArtDefToArms2
      3,   // t_ArtArtefactor
      2,   // t_ArtBio
      15,  // t_ArtPDTurret
      10,  // t_ArtFastRacks
  };
  if (item_type < k_item_type_artefact_first ||
      item_type > k_item_type_artefact_last) {
    return 0;
  }
  return k_sizes[item_type - k_item_type_artefact_first];
}

// SF_Array*: the array family of aScriptFun.  TVarArrayEC keeps one ordered
// cell list that may also carry names, while the port splits ordered cells
// (ArrayData::items) from named ones (ArrayData::named).  The positional
// operations below therefore walk ArrayData::items and ignore named cells;
// ArrayDim counts both, which is what the shipped scripts observe: across the
// whole .scr corpus ArrayAdd is always called with two arguments, nothing is
// ever deleted by name and no subscript is a string.
std::shared_ptr<srhd::script::ArrayData> array_argument(const Value& value,
                                                        const std::string& name) {
  const std::shared_ptr<srhd::script::ArrayData> data = value.as_array();
  if (value.kind() != ValueKind::Array || data == nullptr) {
    throw ScriptError("Error.Script " + name + " - not array");
  }
  return data;
}

// Positional cells only; the sort and shuffle routines need an ordered list.
std::size_t array_cell_count(const std::shared_ptr<srhd::script::ArrayData>& data) {
  return data->items.size();
}

const srhd::script::Value& array_cell(
    const std::shared_ptr<srhd::script::ArrayData>& data, std::size_t index) {
  static const srhd::script::Value k_empty;
  return index < data->items.size() ? data->items[index] : k_empty;
}

void array_swap_cells(const std::shared_ptr<srhd::script::ArrayData>& data,
                      std::size_t left, std::size_t right) {
  if (left >= data->items.size() || right >= data->items.size()) {
    return;
  }
  std::swap(data->items[left], data->items[right]);
}

std::vector<std::shared_ptr<srhd::script::ArrayData>> array_group(
    const BuiltinArgumentList& av, std::size_t first, std::size_t last,
    const std::string& name) {
  std::vector<std::shared_ptr<srhd::script::ArrayData>> arrays;
  for (std::size_t index = first; index <= last; ++index) {
    arrays.push_back(array_argument(av[index], name));
  }
  const std::size_t cells = array_cell_count(arrays.front());
  for (std::size_t index = 1; index < arrays.size(); ++index) {
    if (array_cell_count(arrays[index]) != cells) {
      throw ScriptError("Error.Script " + name + " - size mismatch");
    }
  }
  return arrays;
}

std::size_t goods_slot(const Value& value, const std::string& name) {
  const int index = arg_int(value);
  if (index < 0 || static_cast<std::size_t>(index) >= k_goods_slot_count) {
    throw ScriptError("Error.Script " + name + ": goods index out of range");
  }
  return static_cast<std::size_t>(index);
}

// Delphi System.Round on a real: round half to even, like std::nearbyint.
int delphi_round(double value) {
  return static_cast<int>(std::nearbyint(value));
}

std::uint8_t event_ticks(double seconds) {
  const int ticks = delphi_round(seconds);
  return static_cast<std::uint8_t>(
      ticks < 0 ? 0 : (ticks > 255 ? 255 : ticks));
}

// AdvanceIntegerRandomSeed (source/core/aMyFunction.pas); Cardinal arithmetic
// wraps, which the uint32_t operations do too.
std::uint32_t advance_integer_seed(std::uint32_t seed) {
  const std::uint32_t old = seed;
  seed = seed * 7981u + 567u + seed / 7981u;
  if (seed == old) {
    seed = seed * 7281u + 517u + seed / 7181u;
  }
  return seed;
}

int seeded_int_range(int low, int high, std::uint32_t seed) {
  const int base = low < high ? low : high;
  const std::uint32_t span =
      static_cast<std::uint32_t>(low < high ? high - low + 1 : low - high + 1);
  return static_cast<int>(seed % span) + base;
}

// NextRandomIntRange on the non-chaotic branch: the seed is advanced first.
int next_random_int_range(int low, int high, std::uint32_t& seed) {
  seed = advance_integer_seed(seed);
  return seeded_int_range(low, high, seed);
}

// NextRandomFloatRange, whose seed stepping differs from the integer one.
double next_random_float_range(double low, double high, std::uint32_t& seed) {
  constexpr double k_resolution = 1000.0;
  const std::uint32_t old = seed;
  seed = seed * 7981u + 567u + seed / 7931u;
  if (seed == old) {
    seed = seed * 6281u + 317u + seed / 7311u;
  }
  const int from = static_cast<int>(std::trunc(low * k_resolution + 1.0));
  const int to = static_cast<int>(std::trunc(high * k_resolution + 1.0));
  return seeded_int_range(from, to, seed) / k_resolution;
}

// SeededRandomUnitFloat of source/core/aMyFunction.pas:162.
double seeded_random_unit_float(std::uint32_t seed) {
  return seeded_int_range(1, 1000, seed) / 1000.0;
}

// NextRandomUnitFloat of aMyFunction.pas:234 on the non-chaotic branch: the seed
// steps by a different recurrence than the integer range.
double next_random_unit_float(std::uint32_t& seed) {
  const std::uint32_t old = seed;
  seed = seed * 7981u + 5671u;
  if (seed == old) {
    seed = seed * 5331u + 3417u;
  }
  return static_cast<double>(seed % 10011001u) / 10011001.0;
}

// SeededRandomFloatRange of aMyFunction.pas:176.  The port models the
// non-chaotic branch of the seeded helpers throughout.
double seeded_random_float_range(std::uint32_t seed, double low, double high) {
  const int from = static_cast<int>(std::trunc(low * 1000.0 + 1.0));
  const int to = static_cast<int>(std::trunc(high * 1000.0 + 1.0));
  return seeded_int_range(from, to, seed) / 1000.0;
}

// RoundAndTruncateToTens of aMyFunction.pas:264: Round, integer-divide by ten,
// multiply back.
int round_and_truncate_to_tens(double value) {
  return (delphi_round(value) / 10) * 10;
}

// RemapClamped of aMyFunction.pas:737: the linear remap, clamped to the output
// range at both ends.
double remap_clamped(double value, double in_min, double in_max, double out_min,
                     double out_max) {
  if (!(value > in_min)) {
    return out_min;
  }
  if (!(value < in_max)) {
    return out_max;
  }
  return ((value - in_min) / (in_max - in_min)) * (out_max - out_min) + out_min;
}

// One entry of TStar.StarDistances (source/game/aGalaxy.pas:652): a star handle
// and its rounded distance.  The list includes Self and is sorted ascending.
struct StarDistanceEntry {
  std::uint32_t handle = 0;
  int distance = 0;
};

// TStar.RebuildStarDistances of aGalaxy.pas:11061: every star, including Self,
// paired with Round(PointDistance), sorted ascending by distance.  The port
// recomputes it on demand from the integer star coordinates; the original
// bubbles equal distances without swapping, so a stable_sort keeps star order
// for ties.
std::vector<StarDistanceEntry> star_distances(const ScriptFunState& state,
                                              const StarInfo& star) {
  std::vector<StarDistanceEntry> entries;
  entries.reserve(state.stars.size());
  for (const StarInfo& other : state.stars) {
    const double dx = static_cast<double>(other.x - star.x);
    const double dy = static_cast<double>(other.y - star.y);
    entries.push_back(StarDistanceEntry{
        other.handle, delphi_round(std::sqrt(dx * dx + dy * dy))});
  }
  std::stable_sort(entries.begin(), entries.end(),
                   [](const StarDistanceEntry& left,
                      const StarDistanceEntry& right) {
                     return left.distance < right.distance;
                   });
  return entries;
}

// The world position SF_Dist/SF_Angle read for a handle, or nullopt when the
// handle is nil or names an object the port has no position for.  Stars and ships
// keep integer coordinates; a planet sits on its orbit (PolarToPoint, no star
// offset); a physical item or the item a TScriptItem wraps reads its own stored
// position.  A place handle is not a TObject in the port, so it answers nullopt,
// which is the 0 answer the mission scripts would see.
// C8f: a stat-aware stand-in for CalculateItemEffectiveness.  It prefers the
// item's primary stat and falls back to Cost / max(1, Weight) when the stat is
// not populated, matching the simple half of the original.
int item_effectiveness(const ScriptItemObject& item) {
  if (item.item_type >= static_cast<std::uint32_t>(
                           srhd::game::config::k_weapon_info_first_item_type) &&
      item.item_type < static_cast<std::uint32_t>(
                           srhd::game::config::k_weapon_info_first_item_type) +
                           srhd::game::config::k_weapon_info_count) {
    if (item.max_damage > 0 || item.weapon_range > 0) {
      return item.max_damage + item.weapon_range;
    }
  } else {
    switch (static_cast<std::int32_t>(item.item_type)) {
      case k_item_type_hull:
        if (item.weight > 0) return item.weight + item.armor * 10;
        break;
      case k_item_type_fuel_tanks:
        if (item.capacity > 0) return item.capacity;
        break;
      case k_item_type_engine:
        if (item.engine_speed > 0 || item.jump_range > 0) {
          return item.engine_speed + item.jump_range;
        }
        break;
      case k_item_type_radar:
        if (item.radar_range > 0) return item.radar_range;
        break;
      case k_item_type_scaner:
        if (item.scan_power > 0) return item.scan_power;
        break;
      case k_item_type_repair_robot:
        if (item.repair_points > 0) return item.repair_points;
        break;
      case k_item_type_cargo_hook:
        if (item.pickup_power > 0 || item.hook_range > 0) {
          return item.pickup_power + item.hook_range;
        }
        break;
      case k_item_type_def_generator:
        if (item.damage_factor != 0.0) {
          return static_cast<int>(std::lround((1.0 - item.damage_factor) * 1000.0));
        }
        break;
      default:
        break;
    }
  }
  return item.cost / std::max(1, item.weight);
}

std::optional<space::PointF> object_position(const ScriptFunState& state,
                                             std::uint32_t handle) {
  if (handle == 0) {
    return std::nullopt;
  }
  const ScriptObject* object = state.ObjectAt(handle);
  if (object == nullptr) {
    return std::nullopt;
  }
  switch (object->kind) {
  case ScriptObjectKind::kShip: {
    const ShipInfo* ship = state.ShipFor(handle);
    if (ship == nullptr) {
      return std::nullopt;
    }
    return space::PointF{static_cast<float>(ship->x),
                         static_cast<float>(ship->y)};
  }
  case ScriptObjectKind::kStar: {
    const StarInfo* star = state.StarFor(handle);
    if (star == nullptr) {
      return std::nullopt;
    }
    return space::PointF{static_cast<float>(star->x),
                         static_cast<float>(star->y)};
  }
  case ScriptObjectKind::kPlanet: {
    const PlanetInfo* planet = state.PlanetFor(handle);
    if (planet == nullptr) {
      return std::nullopt;
    }
    return space::planet_orbit_position(planet->orbit_radius,
                                        planet->orbit_angle_degrees);
  }
  case ScriptObjectKind::kPhysicalItem: {
    const ScriptItemObject* item = state.ItemObjectFor(handle);
    if (item == nullptr || item->freed) {
      return std::nullopt;
    }
    return space::PointF{item->position_x, item->position_y};
  }
  case ScriptObjectKind::kItem: {
    const ScriptItemInfo* binding = state.ItemFor(handle);
    if (binding == nullptr || binding->item == 0) {
      return std::nullopt;
    }
    const ScriptItemObject* item = state.ItemObjectFor(binding->item);
    if (item == nullptr || item->freed) {
      return std::nullopt;
    }
    return space::PointF{item->position_x, item->position_y};
  }
  default:
    return std::nullopt;
  }
}

// TShip.OrderNone(False): clears the order, its target and the absolute flag, and
// leaves OrderDestination and OrderStateData alone.
void order_none(ShipInfo& ship) {
  ship.order = k_order_none;
  ship.order_target = 0;
  ship.order_absolute = false;
}

// TShip.EstimateOrderTravelTurns (aShip.pas:3362), the turn estimate
// ShipTurnBeforeEndOrder answers.  A move/jump measures to OrderDestination, a
// land/follow to the target's current position; any other order is 0.
int estimate_order_travel_turns(const ScriptFunState& state,
                                const ShipInfo& ship) {
  const double divisor =
      static_cast<double>(ship.speed) + 1.0 <= 0.0
          ? 1.0
          : static_cast<double>(ship.speed) + 1.0;
  const space::PointF position{static_cast<float>(ship.x),
                               static_cast<float>(ship.y)};
  switch (ship.order) {
  case k_order_move:
  case k_order_jump:
  case k_order_jump_hole: {
    const space::PointF destination{ship.order_destination_x,
                                    ship.order_destination_y};
    return delphi_round(space::point_distance(destination, position) / divisor) +
           1;
  }
  case k_order_land:
  case k_order_follow_ship: {
    const std::optional<space::PointF> target =
        object_position(state, ship.order_target);
    if (!target) {
      return 0;
    }
    return delphi_round(space::point_distance(*target, position) / divisor) + 1;
  }
  default:
    return 0;
  }
}

// TShip.TruceWithShip, reduced to the modelable part: clear the pending follow
// target, clear the mutual EnemyShip link, set the caller's TruceShip (and the
// player's reverse when the other ship is the player).  Weapon/missile targets,
// orders, the star roster recursion and the ranger relation bump need the combat
// engine and are left out.
void truce_with_ship(ScriptFunState& state, std::uint32_t self_handle,
                     std::uint32_t other_handle) {
  ShipInfo* self = state.ShipFor(self_handle);
  ShipInfo* other = state.ShipFor(other_handle);
  if (self == nullptr || other == nullptr) {
    return;
  }
  if (state.pending_player_follow_target == self_handle ||
      state.pending_player_follow_target == other_handle) {
    state.pending_player_follow_target = 0;
  }
  if (self->enemy_ship == other_handle) {
    self->enemy_ship = 0;
  }
  if (other->enemy_ship == self_handle) {
    other->enemy_ship = 0;
  }
  self->truce_ship = other_handle;
  if (other_handle == state.player_ship) {
    other->truce_ship = self_handle;
  }
}

// The Delphi TDateTime serial of 1970-01-01 (the epoch civil_from_days expects).
constexpr long k_unix_epoch_serial = 25569;

// Howard Hinnant's civil_from_days: days since 1970-01-01 to a calendar date.
void civil_from_days(long z, long& year, int& month, int& day) noexcept {
  z += 719468;
  const long era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe =
      (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  year = static_cast<long>(yoe) + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  if (month <= 2) {
    ++year;
  }
}

// FormatGameTurnDate (aGalaxy.pas:5873): the day, the Month.NN name and the year
// of GameTurnToDateTime(Turn - 300) = Turn + 511041.5.
std::string format_game_turn_date(const ScriptFunState& state, int turn) {
  const long serial = static_cast<long>(turn) + 511041;
  long year = 0;
  int month = 0;
  int day = 0;
  civil_from_days(serial - k_unix_epoch_serial, year, month, day);
  std::string result = std::to_string(day);
  result += ' ';
  result += ToUtf8(state.month_names[static_cast<std::size_t>(month - 1)]);
  result += ' ';
  result += std::to_string(year);
  return result;
}

void refresh_goods_prices(PlanetGoodsSlot& goods, float price_state) {
  goods.price_state = price_state;
  goods.purchase_price = delphi_round(price_state);
  const int sale =
      delphi_round(static_cast<double>(price_state) * 0.98 - 1.0);
  goods.base_sale_price = sale < 1 ? 1 : sale;
}

// TPlanet.ForceGoodsScarcity(True, [Kind]) (source/game/aPlanet.pas).
void force_goods_scarcity(ScriptFunState& state, PlanetInfo& planet,
                          std::size_t slot) {
  const GoodsMarketRow& market = state.goods_market[slot];
  PlanetGoodsSlot& goods = planet.goods[slot];
  refresh_goods_prices(goods, static_cast<float>(market.max_price));
  goods.count = std::min(goods.count, market.base_stock / 10);
  goods.scarcity_ticks =
      event_ticks(30.0 * static_cast<double>(state.goods_event_duration_factor));
  goods.surplus_ticks = 0;
}

// TPlanet.ForceGoodsSurplus(True, [Kind]).
void force_goods_surplus(ScriptFunState& state, PlanetInfo& planet,
                         std::size_t slot) {
  const GoodsMarketRow& market = state.goods_market[slot];
  PlanetGoodsSlot& goods = planet.goods[slot];
  refresh_goods_prices(goods, static_cast<float>(market.min_price));
  const int raised =
      std::min(goods.count + market.base_stock / 5, market.base_stock * 3);
  goods.count = std::max(goods.count, raised);
  goods.surplus_ticks =
      event_ticks(30.0 * static_cast<double>(state.goods_event_duration_factor));
  goods.scarcity_ticks = 0;
}

// ItemExist / ItemIn read the ship's item list; a goods slot counts as cargo
// too once its count is positive.
bool ship_holds(const ScriptFunState& state, const ShipInfo& ship,
                const std::u16string& item) {
  if (std::find(ship.cargo.begin(), ship.cargo.end(), item) !=
      ship.cargo.end()) {
    return true;
  }
  for (std::size_t slot = 0; slot < k_goods_slot_count; ++slot) {
    if (ship.cargo_goods[slot].count > 0 && state.goods_names[slot] == item) {
      return true;
    }
  }
  return false;
}

bool star_ruins_match(const ScriptFunState& state, const ShipInfo& ship,
                      const std::u16string& name) {
  if (!ship.type_name.empty()) {
    return ship.type_name == name;
  }
  if (ship.type_id >= state.ship_type_names.size()) {
    return false;
  }
  return state.ship_type_names[ship.type_id] == name;
}

// The star argument of SF_BuildRuins/SF_StarRuins.  A registered star handle
// wins; a bare integer is kept as the star tag it is, which is what the
// pre-D22 callers (and the fixtures that never add stars) pass.
std::uint32_t star_tag(ScriptFunState& state, const Value& value) {
  const std::uint32_t handle = arg_dword(value);
  if (handle == 0) {
    return 0;
  }
  if (const StarInfo* star = resolve_star(state, value)) {
    return star->handle;
  }
  return handle;
}

bool in_star(const ShipInfo& ship, std::uint32_t star_handle) {
  return ship.is_ruins &&
         static_cast<std::uint32_t>(ship.star) == star_handle;
}

std::string run_format(const ScriptFunState& state,
                       const BuiltinArgumentList& av) {
  std::string text = av[1].as_string();
  const std::size_t total = av.size();
  if (total == 2) {
    text = replace_all(text, "<br>", "\r\n");
    text = replace_all(text, "<ll>", "\r\n \r\n");
    const ShipInfo* player =
        state.ShipFor(state.player_ship);
    if (player != nullptr) {
      text = replace_all(
          text, "<Player>",
          wrap_text_in_color(ToUtf8(player->name), "<color=255,240,100>"));
    }
    return text;
  }
  const std::size_t argc = total - 1;
  const std::size_t count = (argc - 1) / 2;
  std::string color = "<color=255,240,100>";
  if (count * 2 + 1 < argc) {
    const std::string native = av[total - 1].as_string();
    if (!native.empty()) {
      color = "<color=" + native + ">";
    }
  }
  for (std::size_t i = 0; i < count; ++i) {
    text = replace_all(text, av[2 + i * 2].as_string(),
                       wrap_text_in_color(av[3 + i * 2].as_string(), color));
  }
  return text;
}

// ---------------------------------------------------------------------------
// D30 equipment model.  These helpers port the TEquipment/TWeapon/THull side of
// source/game/aItem.pas and aShip.pas that SF_ShipSpecialBonuses,
// SF_CreateEquipmentWithSpecial, SF_SpecialToEquipment, SF_ModuleToEquipment and
// SF_ItemImprovement drive.  The per-class stats live on ScriptItemObject and
// the weapon rows on ScriptFunState::weapon_templates.
// ---------------------------------------------------------------------------

using game::config::EquipmentBonusKind;

constexpr std::size_t bonus_index(EquipmentBonusKind kind) noexcept {
  return static_cast<std::size_t>(kind);
}

// TItemType in [t_Weapon1..t_CustomWeapon].
bool item_is_weapon_type(const ScriptItemObject& item) {
  return item.item_type >= static_cast<std::uint32_t>(k_item_type_weapon_first) &&
         item.item_type <= static_cast<std::uint32_t>(k_item_type_custom_weapon);
}

const game::config::WeaponInfoTemplate* weapon_info_at(
    const ScriptFunState& state, std::uint32_t item_type) {
  if (item_type < game::config::k_weapon_info_first_item_type) {
    return nullptr;
  }
  const std::size_t slot =
      item_type - game::config::k_weapon_info_first_item_type;
  if (slot >= state.weapon_templates.size()) {
    return nullptr;
  }
  return &state.weapon_templates[slot];
}

// TWeapon.GetWeaponInfo.DamageFlags and .ShotType.  A custom weapon would look
// its row up by ConfigName, which the port does not index, so it reads back as
// an energy weapon with a normal single shot.
std::uint32_t weapon_damage_flags(const ScriptFunState& state,
                                  const ScriptItemObject& item) {
  const auto* info = weapon_info_at(state, item.item_type);
  return info != nullptr ? info->damage_flags : 0;
}

std::uint8_t weapon_shot_type(const ScriptFunState& state,
                              const ScriptItemObject& item) {
  const auto* info = weapon_info_at(state, item.item_type);
  return info != nullptr ? info->shot_type : game::config::k_shot_type_normal;
}

// TWeaponInfo.ShotType in [wstTorpedo..wstRocket], the band an ammo bonus grows.
bool weapon_shot_uses_ammo(std::uint8_t shot_type) {
  return shot_type >= game::config::k_shot_type_torpedo &&
         shot_type <= game::config::k_shot_type_rocket;
}

// The TEquipmentBonusKind a weapon feeds: bonWEnergy, bonWSplinter or
// bonWMissile through ClassifyWeaponDamageFlags.
std::size_t weapon_damage_bonus(const ScriptFunState& state,
                                const ScriptItemObject& item) {
  return game::config::weapon_damage_bonus_kind(
      weapon_damage_flags(state, item));
}

// TWeapon.GetShotCount.
int weapon_shot_count(const ScriptFunState& state,
                      const ScriptItemObject& item) {
  const auto* info = weapon_info_at(state, item.item_type);
  int result = info != nullptr ? info->shot_count : 1;
  const std::uint8_t shot = weapon_shot_type(state, item);
  // Only the chain, missile and rocket kinds add module shots.
  if (shot != 1 && shot != 6 && shot != 7) {
    return result;
  }
  if (item.special_module_index != 0) {
    result += micro_module_at(state, item.special_module_index - 1,
                              "ShipSpecialBonuses")
                  ->stat_bonus[bonus_index(EquipmentBonusKind::kShots)];
  }
  if (item.micro_module_index != 0) {
    result += micro_module_at(state, item.micro_module_index - 1,
                              "ShipSpecialBonuses")
                  ->stat_bonus[bonus_index(EquipmentBonusKind::kShots)];
  }
  for (const ScriptItemObject::ExtraSpecial& entry : item.extra_specials) {
    if (entry.module_index_plus_one > 0) {
      result += micro_module_at(state, entry.module_index_plus_one - 1,
                                "ShipSpecialBonuses")
                    ->stat_bonus[bonus_index(EquipmentBonusKind::kShots)] *
                entry.count;
    }
  }
  return std::max(result, 1);
}

// TShip.IsEquipmentUsable.  Galaxy.IsEquipmentKnowledgeUnrestricted reads
// false (the port has no CustomRules), but CanUseEquipmentTech then answers
// true for every non-Dominator item, and the port models no tech knowledge, so
// the test reduces to the broken-flag check on the equipment types.
bool equipment_usable(const ScriptItemObject& item) {
  const bool damageable =
      (item.item_type >= static_cast<std::uint32_t>(k_item_type_equipment_first) &&
       item.item_type <= static_cast<std::uint32_t>(k_item_type_custom_weapon)) ||
      item.item_type == static_cast<std::uint32_t>(k_item_type_satellite);
  return !damageable || !item.broken;
}

// TShip.GetOwnStatBonus.
int ship_own_stat_bonus(const ShipInfo& ship, int kind) {
  if (kind < 0 ||
      static_cast<std::size_t>(kind) >= game::config::kEquipmentBonusKindCount) {
    return 0;
  }
  return ship.stat_bonus[static_cast<std::size_t>(kind)];
}

// TShip.SetStatBonus: the dense array drops the entry a zero would remove, which
// storing zero reproduces for every reader.
void ship_set_stat_bonus(ShipInfo& ship, int kind, int value) {
  if (kind < 0 ||
      static_cast<std::size_t>(kind) >= game::config::kEquipmentBonusKindCount) {
    return;
  }
  ship.stat_bonus[static_cast<std::size_t>(kind)] = value;
}

// TEquipment.GetStatBonus.  TEquipment.HasStandardStats is always true in the
// port, so the caller-side special handling of a non-standard item never fires.
int equipment_stat_bonus(const ScriptFunState& state,
                         const ScriptItemObject& item, std::size_t kind) {
  const game::config::MicroModuleTemplate* module =
      item.micro_module_index != 0
          ? micro_module_at(state, item.micro_module_index - 1,
                            "ShipSpecialBonuses")
          : nullptr;
  int result = 0;
  const bool skill_kind =
      (kind >= bonus_index(EquipmentBonusKind::kSkill1) &&
       kind <= bonus_index(EquipmentBonusKind::kSkill6)) ||
      kind == bonus_index(EquipmentBonusKind::kStimCapacity);
  if (skill_kind && module != nullptr) {
    result = module->stat_bonus[kind];
  }
  const bool weapon_kind =
      kind >= bonus_index(EquipmentBonusKind::kWeaponEnergy) &&
      kind <= bonus_index(EquipmentBonusKind::kWeaponRadius);
  if (item_is_weapon_type(item) &&
      (weapon_kind ||
       kind == bonus_index(EquipmentBonusKind::kMissileSpeed))) {
    return result;
  }
  int special = 0;
  if (item.special_module_index != 0) {
    special = micro_module_at(state, item.special_module_index - 1,
                              "ShipSpecialBonuses")
                  ->stat_bonus[kind];
  }
  for (const ScriptItemObject::ExtraSpecial& entry : item.extra_specials) {
    if (entry.module_index_plus_one > 0) {
      special += micro_module_at(state, entry.module_index_plus_one - 1,
                                 "ShipSpecialBonuses")
                     ->stat_bonus[kind] *
                 entry.count;
    }
  }
  if (special != 0 && module != nullptr &&
      kind != bonus_index(EquipmentBonusKind::kExtraAkrinEff) &&
      kind != bonus_index(EquipmentBonusKind::kExtraAkrinPenalty)) {
    const int effect =
        module->stat_bonus[bonus_index(EquipmentBonusKind::kExtraAkrinEff)];
    const int penalty =
        module->stat_bonus[bonus_index(EquipmentBonusKind::kExtraAkrinPenalty)];
    if ((kind == bonus_index(EquipmentBonusKind::kMass)) == (special > 0)) {
      special += delphi_round(penalty * special * 0.0001);
    } else {
      special += delphi_round(effect * special * 0.0001);
    }
  }
  return result + special;
}

// The three IsBonusCompatibleWith* of aItem.pas:5552..5607.  They only feed the
// random branches of SF_SpecialToEquipment/SF_ModuleToEquipment, but they read
// the same template masks the loader fills, so they are ported in full.
bool bonus_compatible_with_equipment(const ScriptFunState& state, int index,
                                     const ScriptItemObject& item) {
  const auto* tpl = micro_module_at(state, index, "SpecialToEquipment");
  if (!game::config::item_type_in_selection(tpl->allowed_item_types,
                                            item.item_type)) {
    return false;
  }
  if (!item.custom_faction.empty()) {
    if (tpl->allowed_custom_hull_factions.find("<" + item.custom_faction + ">") !=
        std::string::npos) {
      return true;
    }
    const bool dominator_unrestricted =
        tpl->allowed_dominator_series_mask == 0x07u;
    if (item.owner == k_owner_uninhabited ||
        (item.owner == k_owner_dominator && !dominator_unrestricted)) {
      return false;
    }
  }
  bool result =
      game::config::owner_in_mask(tpl->allowed_hull_owner_mask, item.owner);
  if (item.owner == k_owner_dominator &&
      !game::config::owner_in_mask(tpl->allowed_dominator_series_mask,
                                   item.subrace)) {
    result = false;
  }
  return result;
}

bool bonus_compatible_with_hull(const ScriptFunState& state, int index,
                                const ScriptItemObject& hull) {
  const auto* tpl = micro_module_at(state, index, "SpecialToEquipment");
  if (!game::config::item_type_in_selection(
          tpl->allowed_item_types,
          static_cast<std::size_t>(k_item_type_hull))) {
    return false;
  }
  if (!hull.custom_faction.empty()) {
    if (tpl->allowed_custom_hull_factions.find("<" + hull.custom_faction + ">") !=
        std::string::npos) {
      return true;
    }
    const bool dominator_unrestricted =
        tpl->allowed_dominator_series_mask == 0x07u;
    if (hull.owner == k_owner_uninhabited ||
        (hull.owner == k_owner_dominator && !dominator_unrestricted)) {
      return false;
    }
  }
  const bool owner_ok =
      game::config::owner_in_mask(tpl->allowed_hull_owner_mask, hull.owner) ||
      (hull.pirate_built &&
       game::config::owner_in_mask(tpl->allowed_hull_owner_mask,
                                   k_owner_pirate));
  const bool series_ok =
      hull.owner != k_owner_dominator ||
      game::config::owner_in_mask(tpl->allowed_dominator_series_mask,
                                  hull.subrace);
  return owner_ok && series_ok;
}

bool bonus_compatible_with_weapon(const ScriptFunState& state, int index,
                                  const ScriptItemObject& weapon) {
  const auto* tpl = micro_module_at(state, index, "SpecialToEquipment");
  const bool custom_match =
      !weapon.custom_faction.empty() &&
      tpl->allowed_custom_hull_factions.find("<" + weapon.custom_faction +
                                             ">") != std::string::npos;
  const bool owner_ok =
      game::config::owner_in_mask(tpl->allowed_hull_owner_mask, weapon.owner) &&
      (weapon.owner != k_owner_dominator ||
       game::config::owner_in_mask(tpl->allowed_dominator_series_mask,
                                   weapon.subrace)) &&
      (weapon.custom_faction.empty() ||
       (weapon.owner != k_owner_uninhabited &&
        (weapon.owner != k_owner_dominator ||
         tpl->allowed_dominator_series_mask == 0x07u)));
  if (!custom_match && !owner_ok) {
    return false;
  }
  if (weapon.item_type >= static_cast<std::uint32_t>(k_item_type_weapon_first) &&
      weapon.item_type <= static_cast<std::uint32_t>(k_item_type_weapon_last)) {
    return game::config::item_type_in_selection(tpl->allowed_item_types,
                                                weapon.item_type);
  }
  if (weapon.item_type ==
      static_cast<std::uint32_t>(k_item_type_custom_weapon)) {
    const std::string& allowed = tpl->allowed_custom_weapon_types;
    if (allowed == "Any") {
      return true;
    }
    const std::uint32_t flags = weapon_damage_flags(state, weapon);
    if ((flags & game::config::k_damage_flag_missile) != 0 &&
        allowed.find("<WMissile>") != std::string::npos) {
      return true;
    }
    if ((flags & game::config::k_damage_flag_splinter) != 0 &&
        allowed.find("<WSplinter>") != std::string::npos) {
      return true;
    }
    if ((flags & game::config::k_damage_flag_energy) != 0 &&
        allowed.find("<WEnergy>") != std::string::npos) {
      return true;
    }
    // Info.ConfigName would match a '<Name>' entry; the port keeps no custom
    // weapon rows, so it cannot.
    return false;
  }
  return true;
}

// CanInstallMicroModule of aItem.pas:5532.
bool can_install_micro_module(const ScriptFunState& state, int index,
                              const ScriptItemObject& item) {
  if (index < 0) {
    return false;
  }
  const auto* tpl = micro_module_at(state, index, "ModuleToEquipment");
  if (item.micro_module_index != 0) {
    return false;
  }
  if (item.special_module_index != 0 &&
      micro_module_at(state, item.special_module_index - 1, "ModuleToEquipment")
          ->blocks_micro_module_slot) {
    return false;
  }
  if (tpl->stat_bonus[bonus_index(EquipmentBonusKind::kExtraAkrinEff)] != 0 &&
      item.special_module_index == 0) {
    return false;
  }
  if (tpl->stat_bonus[bonus_index(EquipmentBonusKind::kExtraAkrinPenalty)] != 0 &&
      item.special_module_index == 0) {
    return false;
  }
  if (tpl->special_only) {
    return false;
  }
  if (item_is_weapon_type(item)) {
    return bonus_compatible_with_weapon(state, index, item);
  }
  if (item.item_type == static_cast<std::uint32_t>(k_item_type_hull)) {
    return bonus_compatible_with_hull(state, index, item);
  }
  return bonus_compatible_with_equipment(state, index, item);
}

// The stat half of ApplyMicroModule/RemoveMicroModule/ApplySpecialMicroModule/
// RemoveSpecialMicroModule, sign +1 to add the module's bonuses and -1 to take
// them back.  The port keeps DamageFactor a double instead of the native Single.
// The weapon half of a module shift: the damage-class bonus, the radius bonus
// and, in the torpedo..rocket band, the ammo bonus.
void shift_weapon_stats(const ScriptFunState& state, ScriptItemObject& item,
                        const game::config::MicroModuleTemplate& tpl, int sign) {
  item.max_damage += sign * tpl.stat_bonus[weapon_damage_bonus(state, item)];
  item.weapon_range +=
      sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kWeaponRadius)];
  if (weapon_shot_uses_ammo(weapon_shot_type(state, item))) {
    item.ammo_capacity +=
        sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kAmmo)];
  }
}

void shift_item_stats(const ScriptFunState& state, ScriptItemObject& item,
                      const game::config::MicroModuleTemplate& tpl, int sign) {
  const std::int32_t type = static_cast<std::int32_t>(item.item_type);
  if (type == k_item_type_hull) {
    item.armor += sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kHull)];
    item.hull_points = std::min(item.weight, item.hull_points);
  } else if (type == k_item_type_fuel_tanks) {
    item.capacity += sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kFuel)];
  } else if (type == k_item_type_engine) {
    item.engine_speed +=
        sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kSpeed)];
    item.jump_range += sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kJump)];
  } else if (type == k_item_type_radar) {
    item.radar_range += sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kRadar)];
  } else if (type == k_item_type_scaner) {
    item.scan_power += sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kScan)];
  } else if (type == k_item_type_repair_robot) {
    item.repair_points +=
        sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kDroid)];
  } else if (type == k_item_type_cargo_hook) {
    item.pickup_power += sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kHook)];
    item.hook_range +=
        sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kHookRadius)];
    item.min_pull_speed +=
        sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kHookMinSpeed)];
    item.max_pull_speed +=
        sign * tpl.stat_bonus[bonus_index(EquipmentBonusKind::kHookMaxSpeed)];
  } else if (type == k_item_type_def_generator) {
    const int def = tpl.stat_bonus[bonus_index(EquipmentBonusKind::kDef)];
    if (def != 0) {
      // DamageFactor -/+ (1 - DefensePercentToDamageFactor(def)), which is
      // DamageFactor -/+ def * 0.01.
      item.damage_factor -= sign * (def * 0.01);
    }
  } else if (item_is_weapon_type(item)) {
    shift_weapon_stats(state, item, tpl, sign);
  }
}

// ApplyMicroModule of aItem.pas:5334.
void apply_micro_module(ScriptFunState& state, int index, ScriptItemObject& item) {
  if (index < 0) {
    return;
  }
  const auto* tpl = micro_module_at(state, index, "ModuleToEquipment");
  item.micro_module_index = index + 1;
  item.weight =
      delphi_round(std::max(1.0, item.weight / 100.0 * tpl->size_percent));
  item.cost = std::min(
      100000000,
      delphi_round(std::max(1.0, item.cost / 100.0 * tpl->cost_percent)));
  shift_item_stats(state, item, *tpl, +1);
}

// RemoveMicroModule of aItem.pas:5387.
void remove_micro_module(ScriptFunState& state, ScriptItemObject& item) {
  if (item.micro_module_index == 0) {
    return;
  }
  const auto* tpl =
      micro_module_at(state, item.micro_module_index - 1, "ModuleToEquipment");
  item.weight =
      delphi_round(std::max(1.0, item.weight * 100.0 / tpl->size_percent));
  item.cost =
      delphi_round(std::max(1.0, item.cost * 100.0 / tpl->cost_percent));
  shift_item_stats(state, item, *tpl, -1);
  item.micro_module_index = 0;
}

// ApplySpecialMicroModule of aItem.pas:5434.  Unlike ApplyMicroModule it never
// touches Armor or the non-hull equipment stats; a special module only turns a
// hull special and shifts a weapon.
void apply_special_micro_module(ScriptFunState& state, int index,
                                ScriptItemObject& item) {
  if (index < 0 || item.special_module_index != 0) {
    // RaiseWideMessage('SpecialToEquipment') in the original; the port has no
    // message box, so it simply leaves the item unchanged.
    return;
  }
  const auto* tpl = micro_module_at(state, index, "CreateEquipmentWithSpecial");
  item.special_module_index = index + 1;
  item.weight =
      delphi_round(std::max(1.0, item.weight / 100.0 * tpl->size_percent));
  item.cost = std::min(
      100000000,
      round_and_truncate_to_tens(
          std::max(10.0, item.cost / 100.0 * tpl->cost_percent)));
  if (static_cast<std::int32_t>(item.item_type) == k_item_type_hull) {
    item.hull_type = k_hull_type_special;
    item.hull_points = item.weight;
    if (item.cost < 0 || item.cost > 100000000) {
      item.cost = 100000000;
    }
  }
  if (item_is_weapon_type(item)) {
    shift_weapon_stats(state, item, *tpl, +1);
  }
  if (!tpl->custom_faction.empty()) {
    item.custom_faction = tpl->custom_faction;
  }
}

// RemoveSpecialMicroModule of aItem.pas:5464.
void remove_special_micro_module(ScriptFunState& state, ScriptItemObject& item) {
  if (item.special_module_index == 0) {
    return;
  }
  const auto* tpl = micro_module_at(state, item.special_module_index - 1,
                                    "CreateEquipmentWithSpecial");
  item.weight =
      delphi_round(std::max(1.0, item.weight * 100.0 / tpl->size_percent));
  item.cost =
      delphi_round(std::max(1.0, item.cost * 100.0 / tpl->cost_percent));
  if (static_cast<std::int32_t>(item.item_type) == k_item_type_hull) {
    item.hull_points = std::min(item.weight, item.hull_points);
    if (item.cost < 0 || item.cost > 100000000) {
      item.cost = 100000000;
    }
  }
  if (item_is_weapon_type(item)) {
    shift_weapon_stats(state, item, *tpl, -1);
  }
  if (!item.custom_faction.empty() &&
      tpl->custom_faction == item.custom_faction) {
    item.custom_faction.clear();
  }
  item.special_module_index = 0;
}

// TShip.GetTotalStatBonus.  IsMicroModuleRaciallyRestricted reads ship fields
// the port keeps no copy of (ScriptShip.StateText, HasIndependentScriptFaction,
// TKling/TTranclucator, PilotRace, DominatorSeries), so it answers false and
// GetEquipmentStatBonus reduces to TEquipment.GetStatBonus.  The magnetic
// combat-status adjustment has nothing to subtract because
// GetCombatStatusStrength(cseMagnetic) is zero in the port.
int ship_total_stat_bonus(const ScriptFunState& state, const ShipInfo& ship,
                          int kind) {
  int result = ship_own_stat_bonus(ship, kind);
  if (kind < 0 ||
      static_cast<std::size_t>(kind) >= game::config::kEquipmentBonusKindCount) {
    return result;
  }
  const std::size_t slot = static_cast<std::size_t>(kind);
  for (std::size_t i = 0; i < ship.inventory.size(); ++i) {
    const ScriptItemObject* item = state.ItemObjectFor(ship.inventory[i]);
    if (item == nullptr || item->freed) {
      continue;
    }
    if ((i == 0 || item->equipped_flag) && equipment_usable(*item)) {
      result += equipment_stat_bonus(state, *item, slot);
    }
  }
  for (const std::uint32_t handle : ship.artefacts) {
    const ScriptItemObject* item = state.ItemObjectFor(handle);
    if (item == nullptr || item->freed) {
      continue;
    }
    if (item->equipped_flag && !item->broken) {
      result += equipment_stat_bonus(state, *item, slot);
    }
  }
  return result;
}

// TEquipment.CalculateImprovementCost of aItem.pas:1638.
int improvement_cost(const ScriptItemObject& item, int kind) {
  if (kind == 0) {  // ikMinor
    return round_and_truncate_to_tens(item.cost * 0.3);
  }
  if (kind == 1) {  // ikMedium
    return round_and_truncate_to_tens(item.cost * 0.6);
  }
  if (kind == 2) {  // ikMajor
    return round_and_truncate_to_tens(item.cost * 1.2);
  }
  return 0;
}

// ikAny resolves to SeededRandomIntRange(0, 2, Galaxy.CurrentTurn * Id).
int resolve_improvement_kind(const ScriptFunState& state,
                             const ScriptItemObject& item, int kind) {
  if (kind != 3) {  // not ikAny
    return kind;
  }
  return seeded_int_range(
      0, 2, static_cast<std::uint32_t>(state.current_turn) * item.id);
}

// The nine per-class Improve overrides of aItem.pas.  Each grows the class
// stats and then adds half the improvement cost; engines, cargo hooks and
// weapons also run the DetailImprovement branch and reset it to zero.
void improve_equipment(const ScriptFunState& state, ScriptItemObject& item,
                       int kind) {
  const std::int32_t type = static_cast<std::int32_t>(item.item_type);
  const std::uint32_t id = item.id;
  const std::uint32_t turn = static_cast<std::uint32_t>(state.current_turn);
  if (type == k_item_type_hull) {
    if (kind == 0) {
      item.armor += seeded_int_range(1, 2, id * 254571u);
    } else if (kind == 1) {
      item.armor += seeded_int_range(2, 3, id * 254571u);
    } else if (kind == 2) {
      item.armor += seeded_int_range(3, 4, id * 254571u);
    }
    if (item.hull_type == k_hull_type_tranclucator) {
      const int base = std::max(item.weight, 500);
      int extra = 0;
      if (kind == 0) {
        extra = delphi_round(seeded_int_range(3, 7, id * 214571u) * base * 0.01);
      } else if (kind == 1) {
        extra =
            delphi_round(seeded_int_range(8, 12, id * 214571u) * base * 0.01);
      } else if (kind == 2) {
        extra =
            delphi_round(seeded_int_range(13, 17, id * 214571u) * base * 0.01);
      }
      item.weight += extra;
      item.hull_points += extra;
    }
    item.cost += improvement_cost(item, kind) / 2;
  } else if (type == k_item_type_fuel_tanks) {
    if (kind == 0) {
      item.capacity = delphi_round(item.capacity *
                                   seeded_random_float_range(id * 254571u, 0.05, 0.1)) +
                      item.capacity + 1;
    } else if (kind == 1) {
      item.capacity = delphi_round(item.capacity *
                                   seeded_random_float_range(id * 254571u, 0.1, 0.15)) +
                      item.capacity + 3;
    } else if (kind == 2) {
      item.capacity = delphi_round(item.capacity *
                                   seeded_random_float_range(id * 254571u, 0.15, 0.2)) +
                      item.capacity + 5;
    }
    item.cost += improvement_cost(item, kind) / 2;
  } else if (type == k_item_type_engine) {
    if (item.detail_improvement == 0) {
      item.detail_improvement =
          seeded_random_unit_float(turn * static_cast<std::uint32_t>(kind + 1) *
                                   id) < 0.5
              ? 1
              : 2;
    }
    if (item.detail_improvement == 1) {
      if (kind == 0) {
        item.engine_speed += round_and_truncate_to_tens(
            item.engine_speed * seeded_random_float_range(id * 374571u, 0.01, 0.05) +
            seeded_int_range(10, 30, id * 254571u));
        item.jump_range += seeded_int_range(1, 2, id * 354571u);
      } else if (kind == 1) {
        item.engine_speed += round_and_truncate_to_tens(
            item.engine_speed * seeded_random_float_range(id * 374571u, 0.02, 0.06) +
            seeded_int_range(30, 60, id * 254571u));
        item.jump_range += seeded_int_range(2, 4, id * 354571u);
      } else if (kind == 2) {
        item.engine_speed += round_and_truncate_to_tens(
            item.engine_speed * seeded_random_float_range(id * 374571u, 0.03, 0.07) +
            seeded_int_range(50, 80, id * 254571u));
        item.jump_range += seeded_int_range(3, 7, id * 354571u);
      }
    } else if (item.detail_improvement == 2) {
      if (kind == 0) {
        item.jump_range += seeded_int_range(2, 5, id * 354571u);
        item.engine_speed += round_and_truncate_to_tens(
            item.engine_speed * seeded_random_float_range(id * 374571u, 0.01, 0.03) +
            seeded_int_range(10, 20, id * 254571u));
      } else if (kind == 1) {
        item.jump_range += seeded_int_range(5, 7, id * 354571u);
        item.engine_speed += round_and_truncate_to_tens(
            item.engine_speed * seeded_random_float_range(id * 374571u, 0.01, 0.04) +
            seeded_int_range(20, 40, id * 254571u));
      } else if (kind == 2) {
        item.jump_range += seeded_int_range(7, 12, id * 354571u);
        item.engine_speed += round_and_truncate_to_tens(
            item.engine_speed * seeded_random_float_range(id * 374571u, 0.01, 0.05) +
            seeded_int_range(30, 50, id * 254571u));
      }
    }
    item.cost += improvement_cost(item, kind) / 2;
    item.detail_improvement = 0;
  } else if (type == k_item_type_radar) {
    if (kind == 0) {
      item.radar_range += round_and_truncate_to_tens(
          item.radar_range * seeded_random_float_range(id * 354571u, 0.05, 0.1) +
          seeded_int_range(100, 200, id * 254571u));
    } else if (kind == 1) {
      item.radar_range += round_and_truncate_to_tens(
          item.radar_range * seeded_random_float_range(id * 354571u, 0.05, 0.1) +
          seeded_int_range(300, 400, id * 254571u));
    } else if (kind == 2) {
      item.radar_range += round_and_truncate_to_tens(
          item.radar_range * seeded_random_float_range(id * 354571u, 0.05, 0.1) +
          seeded_int_range(400, 500, id * 254571u));
    }
    item.cost += improvement_cost(item, kind) / 2;
  } else if (type == k_item_type_scaner) {
    if (kind == 0) {
      item.scan_power +=
          delphi_round(item.scan_power *
                       seeded_random_float_range(id * 254571u, 0.05, 0.1)) +
          seeded_int_range(1, 3, id * 354571u);
    } else if (kind == 1) {
      item.scan_power +=
          delphi_round(item.scan_power *
                       seeded_random_float_range(id * 254571u, 0.05, 0.1)) +
          seeded_int_range(3, 5, id * 354571u);
    } else if (kind == 2) {
      item.scan_power +=
          delphi_round(item.scan_power *
                       seeded_random_float_range(id * 254571u, 0.05, 0.1)) +
          seeded_int_range(5, 7, id * 354571u);
    }
    item.cost += improvement_cost(item, kind) / 2;
  } else if (type == k_item_type_repair_robot) {
    if (kind == 0) {
      item.repair_points +=
          delphi_round(item.repair_points *
                       seeded_random_float_range(id * 254571u, 0.07, 0.12)) +
          seeded_int_range(1, 4, id * 354571u);
    } else if (kind == 1) {
      item.repair_points +=
          delphi_round(item.repair_points *
                       seeded_random_float_range(id * 254571u, 0.07, 0.12)) +
          seeded_int_range(4, 7, id * 354571u);
    } else if (kind == 2) {
      item.repair_points +=
          delphi_round(item.repair_points *
                       seeded_random_float_range(id * 254571u, 0.07, 0.12)) +
          seeded_int_range(7, 10, id * 354571u);
    }
    item.cost += improvement_cost(item, kind) / 2;
  } else if (type == k_item_type_cargo_hook) {
    if (item.detail_improvement == 0) {
      item.detail_improvement =
          seeded_random_unit_float(turn * static_cast<std::uint32_t>(kind + 1) *
                                   id) < 0.5
              ? 1
              : 2;
    }
    if (item.detail_improvement == 1) {
      if (kind == 0) {
        item.pickup_power +=
            delphi_round(item.pickup_power *
                         seeded_random_float_range(id * 374571u, 0.07, 0.12)) +
            seeded_int_range(5, 10, id * 254571u);
        item.hook_range += seeded_int_range(2, 4, id * 354571u);
      } else if (kind == 1) {
        item.pickup_power +=
            delphi_round(item.pickup_power *
                         seeded_random_float_range(id * 374571u, 0.07, 0.12)) +
            seeded_int_range(10, 15, id * 254571u);
        item.hook_range += seeded_int_range(5, 7, id * 354571u);
      } else if (kind == 2) {
        item.pickup_power +=
            delphi_round(item.pickup_power *
                         seeded_random_float_range(id * 374571u, 0.07, 0.12)) +
            seeded_int_range(15, 20, id * 254571u);
        item.hook_range += seeded_int_range(8, 10, id * 354571u);
      }
    } else if (item.detail_improvement == 2) {
      if (kind == 0) {
        item.hook_range += seeded_int_range(10, 15, id * 354571u);
        item.pickup_power +=
            delphi_round(item.pickup_power *
                         seeded_random_float_range(id * 374571u, 0.01, 0.05)) +
            seeded_int_range(2, 3, id * 254571u);
      } else if (kind == 1) {
        item.hook_range += seeded_int_range(15, 20, id * 354571u);
        item.pickup_power +=
            delphi_round(item.pickup_power *
                         seeded_random_float_range(id * 374571u, 0.01, 0.05)) +
            seeded_int_range(3, 4, id * 254571u);
      } else if (kind == 2) {
        item.hook_range += seeded_int_range(20, 25, id * 354571u);
        item.pickup_power +=
            delphi_round(item.pickup_power *
                         seeded_random_float_range(id * 374571u, 0.01, 0.05)) +
            seeded_int_range(4, 5, id * 254571u);
      }
    }
    item.cost += improvement_cost(item, kind) / 2;
    item.detail_improvement = 0;
  } else if (type == k_item_type_def_generator) {
    if (kind == 0) {
      item.damage_factor -= seeded_random_float_range(id * 254573u, 0.01, 0.03);
    } else if (kind == 1) {
      item.damage_factor -= seeded_random_float_range(id * 254572u, 0.02, 0.04);
    } else if (kind == 2) {
      item.damage_factor -= seeded_random_float_range(id * 254571u, 0.03, 0.05);
    }
    item.cost += improvement_cost(item, kind) / 2;
  } else if (item_is_weapon_type(item)) {
    const game::config::WeaponInfoTemplate* info =
        weapon_info_at(state, item.item_type);
    const int base_damage = info != nullptr ? info->max_damage : 0;
    const int average_range = info != nullptr ? info->average_range : 0;
    const std::uint8_t shot = weapon_shot_type(state, item);
    if (item.detail_improvement == 0) {
      if (weapon_shot_uses_ammo(shot)) {
        item.detail_improvement = 1;
      } else {
        item.detail_improvement =
            seeded_random_unit_float(turn * static_cast<std::uint32_t>(kind + 1) *
                                     id) < 0.5
                ? 1
                : 2;
      }
    }
    int current_damage = item.max_damage;
    if (shot >= 6 && shot <= 7 && item.micro_module_index != 0) {
      // Galaxy.AreOldMissileBonusesEnabled reads false (no CustomRules), so the
      // old-missile correction runs: take off the share of the module damage
      // the shot count multiplies.
      const int module_damage =
          micro_module_at(state, item.micro_module_index - 1, "ItemImprovement")
              ->stat_bonus[weapon_damage_bonus(state, item)];
      current_damage = static_cast<int>(std::ceil(
          current_damage -
          (1.0 - 1.0 / weapon_shot_count(state, item)) * module_damage));
    }
    const int detail = item.detail_improvement;
    if (detail == 1) {
      if (kind == 0) {
        item.max_damage +=
            delphi_round(current_damage *
                             seeded_random_float_range(id * 276247u, 0.07, 0.12) +
                         base_damage *
                             seeded_random_float_range(id * 976247u, 0.1, 0.2)) +
            1;
        item.weapon_range += round_and_truncate_to_tens(
            item.weapon_range *
                seeded_random_float_range(id * 354571u, 0.02, 0.05) +
            average_range * seeded_random_float_range(id * 976247u, 0.02, 0.04));
      } else if (kind == 1) {
        item.max_damage +=
            delphi_round(current_damage *
                             seeded_random_float_range(id * 276247u, 0.07, 0.12) +
                         base_damage *
                             seeded_random_float_range(id * 976247u, 0.2, 0.3)) +
            2;
        item.weapon_range += round_and_truncate_to_tens(
            item.weapon_range *
                seeded_random_float_range(id * 354571u, 0.02, 0.05) +
            average_range * seeded_random_float_range(id * 976247u, 0.03, 0.04));
      } else if (kind == 2) {
        item.max_damage +=
            delphi_round(current_damage *
                             seeded_random_float_range(id * 276247u, 0.07, 0.12) +
                         base_damage *
                             seeded_random_float_range(id * 976247u, 0.3, 0.4)) +
            3;
        item.weapon_range += round_and_truncate_to_tens(
            item.weapon_range *
                seeded_random_float_range(id * 354571u, 0.02, 0.05) +
            average_range * seeded_random_float_range(id * 976247u, 0.04, 0.06));
      }
    } else if (detail == 2) {
      if (kind == 0) {
        item.weapon_range += round_and_truncate_to_tens(
            item.weapon_range *
                seeded_random_float_range(id * 354571u, 0.04, 0.07) +
            average_range * seeded_random_float_range(id * 976247u, 0.03, 0.06));
        item.max_damage +=
            delphi_round(current_damage *
                             seeded_random_float_range(id * 276247u, 0.03, 0.06) +
                         base_damage *
                             seeded_random_float_range(id * 976247u, 0.05, 0.1)) +
            1;
      } else if (kind == 1) {
        item.weapon_range += round_and_truncate_to_tens(
            item.weapon_range *
                seeded_random_float_range(id * 354571u, 0.04, 0.07) +
            average_range * seeded_random_float_range(id * 976247u, 0.06, 0.08));
        item.max_damage +=
            delphi_round(current_damage *
                             seeded_random_float_range(id * 276247u, 0.03, 0.06) +
                         base_damage *
                             seeded_random_float_range(id * 976247u, 0.1, 0.15)) +
            2;
      } else if (kind == 2) {
        item.weapon_range += round_and_truncate_to_tens(
            item.weapon_range *
                seeded_random_float_range(id * 354571u, 0.04, 0.07) +
            average_range * seeded_random_float_range(id * 976247u, 0.08, 0.11));
        item.max_damage +=
            delphi_round(current_damage *
                             seeded_random_float_range(id * 276247u, 0.03, 0.06) +
                         base_damage *
                             seeded_random_float_range(id * 976247u, 0.15, 0.2)) +
            3;
      }
    } else if (detail == 3) {
      item.weapon_range += round_and_truncate_to_tens(
          item.weapon_range *
              seeded_random_float_range(id * 976247u, 0.12, 0.18) +
          (std::sqrt(static_cast<double>(average_range) * average_range +
                     90000.0) -
           average_range));
    }
    item.cost += improvement_cost(item, kind) / 2;
    item.detail_improvement = 0;
  }
}

// CreateGeneratedEquipment of aItem.pas:6540 for the equipment types, the
// shared body of CreateEquipment and CreateEquipmentWithSpecial.  A custom
// weapon goes through CreateItemByType but its Init case raises only a message,
// so the instance keeps its constructor defaults.
std::uint32_t create_generated_equipment(ScriptFunState& state,
                                         std::uint32_t item_type, int weight,
                                         int level, std::uint32_t owner) {
  if (item_type < static_cast<std::uint32_t>(k_item_type_hull) ||
      item_type > static_cast<std::uint32_t>(k_item_type_custom_weapon)) {
    return 0;
  }
  const ScriptItemClass cls = item_class_of_type(item_type);
  const std::uint32_t handle = state.AddItemObject(cls, item_type);
  ScriptItemObject& item = *state.ItemObjectFor(handle);
  if (cls == ScriptItemClass::kCustomWeapon) {
    return handle;
  }
  const int actual_level = level < 1 ? 1 : (level > 8 ? 8 : level);
  item.weight = weight;
  item.level = actual_level;
  item.owner = owner;
  if (cls == ScriptItemClass::kHull) {
    item.hull_points = weight;
  }
  return handle;
}

// CreateDefaultItemByType of aItem.pas:6497 for the types a module mask can
// select: a hull starts at 250 capacity in the player's race, every other
// equipment type at weight 20, level 1, owner oiUninhabited.  A custom weapon
// answers nil.
std::uint32_t create_default_item_by_type(ScriptFunState& state,
                                          std::uint32_t item_type) {
  if (item_type == static_cast<std::uint32_t>(k_item_type_hull)) {
    const std::uint32_t handle =
        state.AddItemObject(ScriptItemClass::kHull, item_type);
    ScriptItemObject& item = *state.ItemObjectFor(handle);
    item.weight = 250;
    item.hull_points = 250;
    item.level = 1;
    item.owner = state.player_race;
    return handle;
  }
  if (item_type == static_cast<std::uint32_t>(k_item_type_custom_weapon)) {
    return 0;
  }
  if (item_type >= static_cast<std::uint32_t>(k_item_type_hull) &&
      item_type <= static_cast<std::uint32_t>(k_item_type_custom_weapon)) {
    return create_generated_equipment(state, item_type, 20, 1, 6);
  }
  return 0;
}

// PickRandomItemTypeFromSeed of aConst.pas:3261.  An empty mask runs the loop
// to its end and answers 76.
std::uint32_t pick_random_item_type_from_seed(
    const game::config::ItemTypeSelection& mask, std::uint32_t& seed) {
  int count = game::config::count_item_types_in_mask(mask);
  count = next_random_int_range(1, count, seed);
  for (std::uint32_t type = 0; type < game::config::k_item_type_none; ++type) {
    if (!game::config::item_type_in_selection(mask, type)) {
      continue;
    }
    --count;
    if (count == 0) {
      return type;
    }
  }
  return static_cast<std::uint32_t>(game::config::k_item_type_none);
}

// TGalaxy.SelectMicroModuleForEquipment of aGalaxy.pas:8547, reduced to the
// shape the scripts reach: the priority window, CanInstallMicroModule and the
// attempt-limit ladder.  The Context gates (planet/ruins/Kling racial owners)
// read ship and station state the port keeps no copy of, so they are left out.
// A nil context is the only case that skips racially restricted modules.
//
// `seed` is by value: the original takes Seed: Cardinal, so the internal
// NextRandomIntRange advances only the local copy and the caller's ship
// RandomState keeps the single AdvanceRandomSeed step ModuleToEquipment makes.
int select_micro_module_for_equipment(const ScriptFunState& state,
                                      int minimum_priority, int maximum_priority,
                                      std::uint32_t seed,
                                      const ScriptItemObject* item,
                                      bool context_nil) {
  const int count = static_cast<int>(state.micro_module_templates.size());
  if (count == 0) {
    return -1;
  }
  int best_index = -1;
  int best_priority = 100;
  for (int attempts = 1;; ++attempts) {
    const int index = next_random_int_range(0, count - 1, seed);
    const game::config::MicroModuleTemplate& tpl =
        state.micro_module_templates[static_cast<std::size_t>(index)];
    if (tpl.special_only) {
      continue;
    }
    if (context_nil && tpl.racial_restriction) {
      continue;
    }
    if (tpl.priority >= minimum_priority && tpl.priority <= maximum_priority &&
        (item == nullptr || can_install_micro_module(state, index, *item))) {
      return index;
    }
    if (attempts > 1000 && best_index >= 0 &&
        (item == nullptr || can_install_micro_module(state, best_index, *item))) {
      return best_index;
    }
    if (attempts > 2000) {
      return index;
    }
    if (tpl.priority > maximum_priority &&
        (best_index < 0 || tpl.priority < best_priority) &&
        (item == nullptr || can_install_micro_module(state, index, *item))) {
      best_index = index;
      best_priority = tpl.priority;
    }
    if (attempts % 99 == 0) {
      minimum_priority = std::max(0, minimum_priority - 10);
      maximum_priority = std::min(100, maximum_priority + 10);
      if (best_index >= 0 && maximum_priority >= best_priority) {
        return best_index;
      }
    }
  }
}

// The item unwrap SF_SpecialToEquipment/SF_ModuleToEquipment share: the
// argument must resolve to a TEquipment, or the original raises.
ScriptItemObject& require_equipment(ScriptFunState& state, const Value& value,
                                    const std::string& name) {
  ScriptItemObject* item = resolve_item(state, value);
  if (item == nullptr || !item_is_equipment(item->cls)) {
    throw ScriptError("Error.Script " + name + " - not eq");
  }
  return *item;
}

// ---------------------------------------------------------------------------
// D31 ship equipment improvement.  These port TShip.ImproveRandomEquipment and
// its GenerateAndApplyMicroModule helper of source/game/aShip.pas.  The item
// evaluation (EvaluateItem/CalculateItemEffectiveness), the AutoEquipInventory
// slot table and GetDesiredCargoFreeSpace are not modelled; see
// docs/d31-ship-improve-status.md for the reductions.
// ---------------------------------------------------------------------------

// TShip.GetCarriedItemWeight: the inventory past the hull plus the artefacts.
int ship_carried_item_weight(const ScriptFunState& state, const ShipInfo& ship) {
  int weight = 0;
  for (std::size_t i = 1; i < ship.inventory.size(); ++i) {
    const ScriptItemObject* item = state.ItemObjectFor(ship.inventory[i]);
    if (item != nullptr && !item->freed) {
      weight += item->weight;
    }
  }
  for (const std::uint32_t handle : ship.artefacts) {
    const ScriptItemObject* item = state.ItemObjectFor(handle);
    if (item != nullptr && !item->freed) {
      weight += item->weight;
    }
  }
  return weight;
}

// TShip.GetCargoGoodsWeight: the eight CargoGoods counts.
int ship_cargo_goods_weight(const ShipInfo& ship) {
  int weight = 0;
  for (const CargoGoodsSlot& slot : ship.cargo_goods) {
    weight += slot.count;
  }
  return weight;
}

// TShip.GetCargoFreeSpace: hull weight minus carried items and cargo goods.
int ship_cargo_free_space(const ScriptFunState& state, const ShipInfo& ship) {
  const ScriptItemObject* hull = state.ItemObjectFor(ship.equipped_hull);
  const int hull_weight = hull != nullptr && !hull->freed ? hull->weight : 0;
  return hull_weight - ship_carried_item_weight(state, ship) -
         ship_cargo_goods_weight(ship);
}

// TEquipment.CanImprove: HasStandardStats (always true in the port) and the
// special slot not blocking improvement.
bool item_can_improve(const ScriptFunState& state, const ScriptItemObject& item) {
  if (item.special_module_index == 0) {
    return true;
  }
  return !micro_module_at(state, item.special_module_index - 1,
                          "ShipImproveItems")
              ->blocks_special_slot;
}

// TWeapon.GetWeaponInfo.Availability; waFree for a type without a weapon row.
int item_weapon_availability(const ScriptFunState& state,
                             const ScriptItemObject& item) {
  const auto* info = weapon_info_at(state, item.item_type);
  return info != nullptr ? info->availability
                         : game::config::k_availability_free;
}

// GenerateAndApplyMicroModule's FitsGeneratedModuleCapacity: the module's size
// delta, in percent of the item weight, must fit the free cargo space.
bool fits_generated_module_capacity(
    const game::config::MicroModuleTemplate& template_info,
    const ScriptItemObject& item, int cargo_free) {
  const double delta = static_cast<double>(template_info.size_percent - 100);
  if (static_cast<std::int32_t>(item.item_type) != k_item_type_hull) {
    return delta * item.weight * 0.01 < cargo_free;
  }
  return delta * (-item.weight) * 0.01 < cargo_free;
}

// GenerateAndApplyMicroModule's AcceptDuplicate: an equipped item that already
// carries this module rejects it on a random roll above 65.
bool accept_duplicate(const ScriptFunState& state, const ShipInfo& ship,
                      int module_index, std::uint32_t& seed) {
  for (const std::uint32_t handle : ship.inventory) {
    const ScriptItemObject* entry = state.ItemObjectFor(handle);
    if (entry == nullptr || entry->freed) {
      continue;
    }
    if (entry->equipped_flag && module_index + 1 == entry->micro_module_index &&
        next_random_int_range(0, 100, seed) > 65) {
      return false;
    }
  }
  return true;
}

// TShip.GenerateAndApplyMicroModule.  EvaluateMicroModuleGain needs EvaluateItem,
// which the port does not model, so the template Priority stands in for the gain
// and the highest-priority installable candidate is applied.  AutoEquipInventory
// is a slot-table routine the port has none of, and DropCargoUntilNotOverloaded
// only runs when ResolveOverload, which ImproveRandomEquipment always passes
// False, so neither is called.
void generate_and_apply_micro_module(ScriptFunState& state, ShipInfo& ship,
                                     ScriptItemObject& item) {
  if (item.freed) {
    return;
  }
  const int cargo_free = ship_cargo_free_space(state, ship);
  std::uint32_t seed = ship.random_state;
  int attempts = 0;
  int accepted = 0;
  int best_module = -1;
  int best_gain = 0;
  do {
    const int priority =
        delphi_round(remap_clamped(state.galaxy_tech_level, 3, 7, 70, 0));
    seed = advance_integer_seed(seed);
    const int index = select_micro_module_for_equipment(
        state, priority + accepted * 5,
        std::min(priority + 40 + accepted * 20, 100), seed, &item, false);
    if (can_install_micro_module(state, index, item) &&
        fits_generated_module_capacity(
            *micro_module_at(state, index, "ShipImproveItems"), item,
            cargo_free) &&
        accept_duplicate(state, ship, index, seed)) {
      const int gain =
          micro_module_at(state, index, "ShipImproveItems")->priority;
      if (gain > best_gain) {
        best_gain = gain;
        best_module = index;
      }
      ++accepted;
    }
    ++attempts;
  } while (attempts <= 50 && accepted < 3);
  ship.random_state = seed;
  if (best_module >= 0) {
    apply_micro_module(state, best_module, item);
  }
}

// TShip.ImproveRandomEquipment(False).  The first phase improves the dearest
// usable, improvable, owned item; a random pass then may attach a module.  The
// original promotes the improvement to ikMajor when the tech level and the
// player's and the ship's StrengthInBestRanger all clear their thresholds; the
// port keeps no ranger-strength model, so the phase always takes ikAny.
void improve_random_equipment(ScriptFunState& state, ShipInfo& ship) {
  ScriptItemObject* best = nullptr;
  int best_cost = 0;
  for (std::size_t i = 0; i < ship.inventory.size(); ++i) {
    ScriptItemObject* item = state.ItemObjectFor(ship.inventory[i]);
    if (item == nullptr || item->freed) {
      continue;
    }
    // NextRandomUnitFloat runs for every entry before the other tests.
    const double roll = next_random_unit_float(ship.random_state);
    if (!(roll < 0.5) || !equipment_usable(*item)) {
      continue;
    }
    const std::int32_t type = static_cast<std::int32_t>(item->item_type);
    if (type < k_item_type_hull || type > k_item_type_custom_weapon) {
      continue;
    }
    if (!(item->equipped_flag || type == k_item_type_hull)) {
      continue;
    }
    if (!item_can_improve(state, *item)) {
      continue;
    }
    if (!(item->owner <= k_owner_gaal || item->owner == k_owner_pirate)) {
      continue;
    }
    if (item_is_weapon_type(*item) &&
        item_weapon_availability(state, *item) ==
            game::config::k_availability_not_sold_and_node_repair) {
      continue;
    }
    if (best_cost < item->cost) {
      best_cost = item->cost;
      best = item;
    }
  }
  if (best != nullptr) {
    improve_equipment(state, *best, resolve_improvement_kind(state, *best, 3));
  }
  if (best != nullptr && next_random_unit_float(ship.random_state) < 0.3 &&
      best->micro_module_index == 0) {
    generate_and_apply_micro_module(state, ship, *best);
    return;
  }
  best = nullptr;
  best_cost = 0;
  for (std::size_t i = 0; i < ship.inventory.size(); ++i) {
    ScriptItemObject* item = state.ItemObjectFor(ship.inventory[i]);
    if (item == nullptr || item->freed) {
      continue;
    }
    const double roll = next_random_unit_float(ship.random_state);
    if (!(roll < 0.3) || !equipment_usable(*item)) {
      continue;
    }
    const std::int32_t type = static_cast<std::int32_t>(item->item_type);
    if (!(item->equipped_flag || type == k_item_type_hull)) {
      continue;
    }
    if (item->micro_module_index != 0) {
      continue;
    }
    if (best_cost < item->cost) {
      best_cost = item->cost;
      best = item;
    }
  }
  if (best != nullptr && next_random_unit_float(ship.random_state) < 0.9) {
    generate_and_apply_micro_module(state, ship, *best);
  }
}

} // namespace

// D58: the scope constants of source/script/aScriptFun.pas:15934-16015.  The
// original registers them in the shared Scope next to the host functions, so
// the mission scripts read them as plain integers; the port keeps the same
// names and values.
void register_scope_constants(srhd::script::BuiltinRegistry& registry) {
  // Owners.
  registry.add_constant("Maloc", k_scope_owner_maloc);
  registry.add_constant("Peleng", k_scope_owner_peleng);
  registry.add_constant("People", k_scope_owner_human);
  registry.add_constant("Fei", k_scope_owner_feyan);
  registry.add_constant("Gaal", k_scope_owner_gaal);
  registry.add_constant("Kling", k_scope_owner_dominator);
  registry.add_constant("None", k_scope_owner_uninhabited);
  registry.add_constant("PirateClan", k_scope_owner_pirate);
  // Relations.
  registry.add_constant("ReWar", k_scope_relation_hostile);
  registry.add_constant("ReBad", k_scope_relation_bad);
  registry.add_constant("ReNormal", k_scope_relation_normal);
  registry.add_constant("ReGood", k_scope_relation_good);
  registry.add_constant("ReBest", k_scope_relation_excellent);
  // Careers.
  registry.add_constant("Trader", k_scope_career_trader);
  registry.add_constant("Pirate", k_scope_career_pirate);
  registry.add_constant("Warrior", k_scope_career_warrior);
  // Programs.
  registry.add_constant("progKellerCall", k_scope_program_keller_call);
  registry.add_constant("progLogicalNegation", k_scope_program_logical_negation);
  registry.add_constant("progDematerial", k_scope_program_dematerial);
  registry.add_constant("progEnergotron", k_scope_program_energotron);
  registry.add_constant("progSabCrack", k_scope_program_sab_crack);
  registry.add_constant("progIntercom", k_scope_program_intercom);
  // Awards.
  registry.add_constant("ForLiberationSystem", k_scope_award_liberation);
  registry.add_constant("ForAccomplishment", k_scope_award_accomplishment);
  registry.add_constant("ForSecretMission", k_scope_award_secret_mission);
  registry.add_constant("ForCowardice", k_scope_award_cowardice);
  registry.add_constant("ForPerfidy", k_scope_award_perfidy);
  registry.add_constant("ForPlanetBattle", k_scope_award_planet_battle);
  // Misc.
  registry.add_constant("UselessItem", k_scope_item_misc);
  // Item types (TItemType, source/game/aConst.pas:448-524).
  registry.add_constant("t_Food", k_item_type_food);
  registry.add_constant("t_Medicine", k_item_type_medicine);
  registry.add_constant("t_Technics", k_item_type_technics);
  registry.add_constant("t_Luxury", k_item_type_luxury);
  registry.add_constant("t_Minerals", k_item_type_minerals);
  registry.add_constant("t_Alcohol", k_item_type_alcohol);
  registry.add_constant("t_Arms", k_item_type_arms);
  registry.add_constant("t_Narcotics", k_item_type_narcotics);
  registry.add_constant("t_Artefact", k_item_type_artefact);
  registry.add_constant("t_Artefact2", k_item_type_artefact2);
  registry.add_constant("t_ArtefactHull", k_item_type_artefact_hull);
  registry.add_constant("t_ArtefactFuel", k_item_type_artefact_fuel);
  registry.add_constant("t_ArtefactSpeed", k_item_type_artefact_speed);
  registry.add_constant("t_ArtefactPower", k_item_type_artefact_power);
  registry.add_constant("t_ArtefactRadar", k_item_type_artefact_radar);
  registry.add_constant("t_ArtefactScaner", k_item_type_artefact_scaner);
  registry.add_constant("t_ArtefactDroid", k_item_type_artefact_droid);
  registry.add_constant("t_ArtefactNano", k_item_type_artefact_nano);
  registry.add_constant("t_ArtefactHook", k_item_type_artefact_hook);
  registry.add_constant("t_ArtefactDef", k_item_type_artefact_def);
  registry.add_constant("t_ArtefactAnalyzer", k_item_type_artefact_analyzer);
  registry.add_constant("t_ArtefactMiniExpl", k_item_type_artefact_mini_expl);
  registry.add_constant("t_ArtefactAntigrav", k_item_type_artefact_antigrav);
  registry.add_constant("t_ArtefactTransmitter", k_item_type_artefact_transmitter);
  registry.add_constant("t_ArtefactBomb", k_item_type_artefact_bomb);
  registry.add_constant("t_ArtefactTranclucator", k_item_type_artefact_tranclucator);
  registry.add_constant("t_Hull", k_item_type_hull);
  registry.add_constant("t_FuelTanks", k_item_type_fuel_tanks);
  registry.add_constant("t_Engine", k_item_type_engine);
  registry.add_constant("t_Radar", k_item_type_radar);
  registry.add_constant("t_Scaner", k_item_type_scaner);
  registry.add_constant("t_RepairRobot", k_item_type_repair_robot);
  registry.add_constant("t_CargoHook", k_item_type_cargo_hook);
  registry.add_constant("t_DefGenerator", k_item_type_def_generator);
  registry.add_constant("t_CustomWeapon", k_item_type_custom_weapon);
  registry.add_constant("t_Protoplasm", k_item_type_protoplasm);
  registry.add_constant("t_UselessItem", k_item_type_useless_item);
  // The weapon types run from t_Weapon1 to t_Weapon18 over the industrial laser
  // to the lirecron block (aScriptFun.pas:15980).
  for (std::int32_t index = 1; index <= 18; ++index) {
    registry.add_constant("t_Weapon" + std::to_string(index),
                          k_item_type_weapon_first + index - 1);
  }
  // Ship and station types (TShipType, source/game/aGalaxyStruct.pas:76-92).
  registry.add_constant("t_Kling", k_ship_type_kling);
  registry.add_constant("t_Ranger", k_ship_type_ranger);
  registry.add_constant("t_Transport", k_ship_type_transport);
  registry.add_constant("t_Pirate", static_cast<std::int32_t>(k_ship_type_pirate));
  registry.add_constant("t_Warrior", k_ship_type_warrior);
  registry.add_constant("t_Tranclucator", k_ship_type_tranclucator);
  registry.add_constant("t_RC", 6);   // station_ranger_center
  registry.add_constant("t_PB", 7);   // station_pirate_base
  registry.add_constant("t_WB", 8);   // station_military_base
  registry.add_constant("t_SB", 9);   // station_science_base
  registry.add_constant("t_BK", 10);  // station_business_center
  registry.add_constant("t_MC", 11);  // station_medical_base
  registry.add_constant("t_CB", 12);  // station_dominion
  registry.add_constant("t_UB", 13);  // station_custom
  // The artefact kinds (aScriptFun.pas:16460-16476).
  registry.add_constant("t_ArtDefToEnergy", k_scope_artefact_def_to_energy);
  registry.add_constant("t_ArtEnergyPulse", k_scope_artefact_energy_pulse);
  registry.add_constant("t_ArtEnergyDef", k_scope_artefact_energy_defense);
  registry.add_constant("t_ArtSplinter", k_scope_artefact_splinter);
  registry.add_constant("t_ArtDecelerate", k_scope_artefact_decelerate);
  registry.add_constant("t_ArtMissileDef", k_scope_artefact_missile_defense);
  registry.add_constant("t_ArtForsage", k_scope_artefact_afterburner);
  registry.add_constant("t_ArtWeaponToSpeed", k_scope_artefact_weapon_to_speed);
  registry.add_constant("t_ArtGiperJump", k_scope_artefact_hyperjump);
  registry.add_constant("t_ArtBlackHole", k_scope_artefact_black_hole);
  registry.add_constant("t_ArtDefToArms1", k_scope_artefact_def_to_weapon_slot);
  registry.add_constant("t_ArtDefToArms2",
                       k_scope_artefact_defense_slot_to_weapons);
  registry.add_constant("t_ArtArtefactor", k_scope_artefact_artefactor);
  registry.add_constant("t_ArtBio", k_scope_artefact_health_protection);
  registry.add_constant("t_ArtPDTurret", k_scope_artefact_point_defense);
  registry.add_constant("t_ArtFastRacks", k_scope_artefact_extra_missiles);
  // The remaining item types (aScriptFun.pas:16477-16480).
  registry.add_constant("t_Cistern", k_item_type_cistern);
  registry.add_constant("t_Satellite", k_item_type_satellite);
  registry.add_constant("t_MicroModule", k_item_type_micro_module);
  registry.add_constant("t_UselessCountableItem", k_item_type_useless_countable);
  // Talk events (aScriptFun.pas:16481-16486).
  registry.add_constant("TalkMoney", k_scope_talk_demand_money);
  registry.add_constant("TalkGoods", k_scope_talk_demand_goods);
  registry.add_constant("TalkTruce", k_scope_talk_offer_truce);
  registry.add_constant("TalkAttack", k_scope_talk_attack);
  registry.add_constant("TalkBreakPartner", k_scope_talk_partnership_broken);
  registry.add_constant("TalkPartnerTheEnd", k_scope_talk_partnership_expired);
  registry.add_constant("TalkPartnerRiot", k_scope_talk_partner_rebellion);
  // The equipment bonus names (aConst.pas:1287-1302) carry their index as
  // value (aScriptFun.pas:16488).
  static constexpr const char* k_bonus_names[] = {
      "bonHull",     "bonFuel",         "bonSpeed",      "bonJump",
      "bonRadar",    "bonScan",         "bonDroid",      "bonHook",
      "bonDef",      "bonWEnergy",      "bonWSplinter",  "bonWMissile",
      "bonWRadius",  "bonSlotRadar",    "bonSlotScaner", "bonSlotDroid",
      "bonSlotHook", "bonSlotDef",      "bonSlotWeapon", "bonSlotArt",
      "bonSlotForsage", "bonHookRadius", "bonSkill1",    "bonSkill2",
      "bonSkill3",   "bonSkill4",       "bonSkill5",     "bonSkill6",
      "bonMass",     "bonExtraAkrinEff", "bonExtraAkrinPenalty", "bonAmmo",
      "bonShots",    "bonMissileSpeed", "bonShotSpeed",  "bonHookMaxSpeed",
      "bonHookMinSpeed", "bonStimCapacity", "bonZonds",   "bonAttacks",
      "bonResistAsteroid", "bonAIValue", "bonNull"};
  for (std::size_t index = 0; index < sizeof(k_bonus_names) / sizeof(*k_bonus_names);
       ++index) {
    registry.add_constant(k_bonus_names[index], static_cast<std::int32_t>(index));
  }
  // The script action type names (aConst.pas:425-445) carry their index as
  // value (aScriptFun.pas:16490).
  static constexpr const char* k_action_names[] = {
      "t_OnStep",         "t_OnWeaponShot",     "t_OnMissileShot",
      "t_OnDealingDamage", "t_OnDealingFatalDamage",
      "t_OnDealingKamikazeDamage", "t_OnTakingDamage", "t_OnTakingDamageEn",
      "t_OnTakingDamageSp", "t_OnTakingDamageMi", "t_OnWeaponShot2",
      "t_OnMissileShot2", "t_OnGettingWeaponHit", "t_OnGettingMissileHit",
      "t_OnDroidRepair",  "t_OnItemPickUp",    "t_OnScan",
      "t_OnChameleonConfusion", "t_OnScanPossibility", "t_OnAnotherItem",
      "t_OnAnotherItem2", "t_OnAnotherGoods",  "t_OnItemHit",
      "t_OnMissileHittingObject", "t_OnEnteringForm", "t_OnLeavingForm",
      "t_OnReEnteringForm", "t_OnEnteringOtherShip", "t_OnLeavingOtherShip",
      "t_OnReEnteringOtherShip", "t_OnPlayerSkillIncrease",
      "t_OnPlayerTalkedWithShip", "t_OnShipTalkedWithPlayer", "t_OnDropItem",
      "t_OnDropItemFixed", "t_OnMovingItemToStorage", "t_OnReduceEqBattle",
      "t_OnReduceEqUse",  "t_OnReduceEqForce", "t_OnReduceEqForsage",
      "t_OnItemDestroy",  "t_OnPlayerChangeHull", "t_OnPlayerUseMM",
      "t_OnPlayerBuyEq",  "t_OnItemEquip",    "t_OnItemDeEquip",
      "t_OnTrancPacking", "t_OnShipBuysGoods", "t_OnShipSellsGoods",
      "t_OnShowingItemInfo", "t_OnShowingShipInfo", "t_OnShowingStarInfo",
      "t_OnNonStandartEqChange", "t_OnCustomTargetting",
      "t_OnCustomTargettingCheck", "t_OnStartAB", "t_OnABItemDrop",
      "t_OnGovItemReward", "t_OnCheckingUsability", "t_OnCheckingUsability2",
      "t_OnCheckingUsabilityGoods", "t_OnDeath"};
  for (std::size_t index = 0;
       index < sizeof(k_action_names) / sizeof(*k_action_names); ++index) {
    registry.add_constant(k_action_names[index],
                          static_cast<std::int32_t>(index));
  }
}

std::string ToUtf8(const std::u16string& text) {
  std::string output;
  output.reserve(text.size());
  std::size_t index = 0;
  while (index < text.size()) {
    std::uint32_t code = text[index];
    if (code >= 0xD800u && code <= 0xDBFFu && index + 1 < text.size()) {
      const std::uint32_t low = text[index + 1];
      if (low >= 0xDC00u && low <= 0xDFFFu) {
        code = 0x10000u + ((code - 0xD800u) << 10) + (low - 0xDC00u);
        ++index;
      }
    }
    append_utf8(output, code);
    ++index;
  }
  return output;
}

std::u16string ToUtf16(const std::string& text) {
  std::u16string output;
  output.reserve(text.size());
  std::size_t index = 0;
  while (index < text.size()) {
    const auto first = static_cast<std::uint8_t>(text[index]);
    std::uint32_t code = 0;
    std::size_t length = 1;
    if (first < 0x80u) {
      code = first;
    } else if ((first & 0xE0u) == 0xC0u && index + 1 < text.size()) {
      code = (static_cast<std::uint32_t>(first & 0x1Fu) << 6) |
             (static_cast<std::uint8_t>(text[index + 1]) & 0x3Fu);
      length = 2;
    } else if ((first & 0xF0u) == 0xE0u && index + 2 < text.size()) {
      code = (static_cast<std::uint32_t>(first & 0x0Fu) << 12) |
             (static_cast<std::uint32_t>(
                  static_cast<std::uint8_t>(text[index + 1]) & 0x3Fu) << 6) |
             (static_cast<std::uint8_t>(text[index + 2]) & 0x3Fu);
      length = 3;
    } else if ((first & 0xF8u) == 0xF0u && index + 3 < text.size()) {
      code = (static_cast<std::uint32_t>(first & 0x07u) << 18) |
             (static_cast<std::uint32_t>(
                  static_cast<std::uint8_t>(text[index + 1]) & 0x3Fu) << 12) |
             (static_cast<std::uint32_t>(
                  static_cast<std::uint8_t>(text[index + 2]) & 0x3Fu) << 6) |
             (static_cast<std::uint8_t>(text[index + 3]) & 0x3Fu);
      length = 4;
    } else {
      code = 0xFFFDu;
    }
    if (code >= 0x10000u) {
      code -= 0x10000u;
      output.push_back(static_cast<char16_t>(0xD800u + (code >> 10)));
      output.push_back(static_cast<char16_t>(0xDC00u + (code & 0x3FFu)));
    } else {
      output.push_back(static_cast<char16_t>(code));
    }
    index += length;
  }
  return output;
}

std::uint32_t ScriptFunState::AddShip(const std::u16string& name,
                                      std::int32_t group) {
  ShipInfo ship;
  ship.id = static_cast<std::uint32_t>(ships.size()) + 1;
  ship.name = name;
  ship.group = group;
  ship.galaxy_id = next_ship_id;
  ++next_ship_id;
  ships.push_back(ship);
  ships.back().handle = RegisterObject(ScriptObjectKind::kShip, ships.back().id,
                                       name);
  if (group >= 0) {
    SetGroupShip(group, ships.back().handle);
  }
  return ships.back().handle;
}

const ShipInfo* ScriptFunState::FindShip(
    std::uint32_t id) const {
  if (id == 0 || id > ships.size()) {
    return nullptr;
  }
  return &ships[id - 1];
}

ShipInfo* ScriptFunState::FindShip(std::uint32_t id) {
  if (id == 0 || id > ships.size()) {
    return nullptr;
  }
  return &ships[id - 1];
}

std::uint32_t ScriptFunState::AddPlanet(const std::u16string& name) {
  PlanetInfo planet;
  planet.id = static_cast<std::uint32_t>(planets.size()) + 1;
  planet.name = name;
  planet.galaxy_id = next_planet_id;
  ++next_planet_id;
  // TPlanet runs UpdateOwnerFlags once its generator has settled OwnerId
  // (source/game/aPlanet.pas:980), so a fresh planet carries the flag its
  // default owner implies: oiUninhabited is 6, outside the $1F Coalition
  // membership test, and a fresh planet is therefore not coalition owned.
  update_planet_owner_flags(planet);
  planets.push_back(planet);
  planets.back().handle =
      RegisterObject(ScriptObjectKind::kPlanet, planets.back().id, name);
  return planets.back().handle;
}

const PlanetInfo* ScriptFunState::FindPlanet(std::uint32_t id) const {
  if (id == 0 || id > planets.size()) {
    return nullptr;
  }
  return &planets[id - 1];
}

PlanetInfo* ScriptFunState::FindPlanet(std::uint32_t id) {
  if (id == 0 || id > planets.size()) {
    return nullptr;
  }
  return &planets[id - 1];
}

std::uint32_t ScriptFunState::AddStar(const std::u16string& name,
                                      std::int32_t x, std::int32_t y) {
  StarInfo star;
  star.id = static_cast<std::uint32_t>(stars.size()) + 1;
  star.name = name;
  star.x = x;
  star.y = y;
  stars.push_back(star);
  stars.back().handle = RegisterObject(ScriptObjectKind::kStar,
                                       stars.back().id, name);
  return stars.back().handle;
}

std::uint32_t ScriptFunState::AddItem(const std::u16string& name) {
  ScriptItemInfo item;
  item.id = static_cast<std::uint32_t>(items.size()) + 1;
  item.name = name;
  items.push_back(item);
  return RegisterObject(ScriptObjectKind::kItem, item.id, name);
}

std::uint32_t ScriptFunState::stage_arcade_ship(StagedArcadeShip staged) {
  staged_arcade_ships.push_back(std::move(staged));
  return static_cast<std::uint32_t>(staged_arcade_ships.size());
}

std::vector<std::uint32_t> ScriptFunState::take_staged_arcade_ships() {
  std::vector<std::uint32_t> handles;
  handles.reserve(staged_arcade_ships.size());
  for (std::uint32_t i = 1; i <= staged_arcade_ships.size(); ++i) {
    handles.push_back(i);
  }
  staged_arcade_ships.clear();
  return handles;
}

std::uint32_t ScriptFunState::AddPlace(const std::u16string& name,
                                       std::int32_t star,
                                       std::int32_t radius) {
  ScriptPlaceInfo place;
  place.id = static_cast<std::uint32_t>(places.size()) + 1;
  place.name = name;
  place.star = star;
  place.radius = radius;
  places.push_back(place);
  return place.id;
}

std::uint32_t ScriptFunState::RegisterObject(ScriptObjectKind kind,
                                             std::uint32_t id,
                                             const std::u16string& name) {
  ScriptObject object;
  object.kind = kind;
  object.id = id;
  object.name = name;
  objects.push_back(object);
  return static_cast<std::uint32_t>(objects.size());
}

const ScriptObject* ScriptFunState::ObjectAt(std::uint32_t handle) const {
  if (handle == 0 || handle > objects.size()) {
    return nullptr;
  }
  return &objects[handle - 1];
}

ScriptObject* ScriptFunState::ObjectAt(std::uint32_t handle) {
  if (handle == 0 || handle > objects.size()) {
    return nullptr;
  }
  return &objects[handle - 1];
}

const StarInfo* ScriptFunState::FindStar(std::uint32_t id) const {
  if (id == 0 || id > stars.size()) {
    return nullptr;
  }
  return &stars[id - 1];
}

StarInfo* ScriptFunState::FindStar(std::uint32_t id) {
  if (id == 0 || id > stars.size()) {
    return nullptr;
  }
  return &stars[id - 1];
}

ShipInfo* ScriptFunState::ShipFor(std::uint32_t handle) {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kShip
             ? FindShip(object->id)
             : nullptr;
}

const ShipInfo* ScriptFunState::ShipFor(std::uint32_t handle) const {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kShip
             ? FindShip(object->id)
             : nullptr;
}

PlanetInfo* ScriptFunState::PlanetFor(std::uint32_t handle) {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kPlanet
             ? FindPlanet(object->id)
             : nullptr;
}

const PlanetInfo* ScriptFunState::PlanetFor(std::uint32_t handle) const {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kPlanet
             ? FindPlanet(object->id)
             : nullptr;
}

StarInfo* ScriptFunState::StarFor(std::uint32_t handle) {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kStar
             ? FindStar(object->id)
             : nullptr;
}

const StarInfo* ScriptFunState::StarFor(std::uint32_t handle) const {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kStar
             ? FindStar(object->id)
             : nullptr;
}

std::uint32_t ScriptFunState::AddHole(std::uint32_t star1, std::uint32_t star2) {
  HoleInfo hole;
  hole.id = static_cast<std::uint32_t>(holes.size()) + 1;
  hole.star1 = star1;
  hole.star2 = star2;
  holes.push_back(hole);
  holes.back().handle = RegisterObject(ScriptObjectKind::kHole,
                                       holes.back().id, std::u16string{});
  return holes.back().handle;
}

HoleInfo* ScriptFunState::FindHole(std::uint32_t id) {
  if (id == 0 || id > holes.size()) {
    return nullptr;
  }
  return &holes[id - 1];
}

const HoleInfo* ScriptFunState::FindHole(std::uint32_t id) const {
  if (id == 0 || id > holes.size()) {
    return nullptr;
  }
  return &holes[id - 1];
}

HoleInfo* ScriptFunState::HoleFor(std::uint32_t handle) {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kHole
             ? FindHole(object->id)
             : nullptr;
}

const HoleInfo* ScriptFunState::HoleFor(std::uint32_t handle) const {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kHole
             ? FindHole(object->id)
             : nullptr;
}

std::uint32_t ScriptFunState::AddConstellation(const std::u16string& name) {
  ConstellationInfo constellation;
  constellation.id = static_cast<std::uint32_t>(constellations.size()) + 1;
  constellation.name = name;
  constellations.push_back(constellation);
  constellations.back().handle = RegisterObject(
      ScriptObjectKind::kConstellation, constellations.back().id, name);
  return constellations.back().handle;
}

void ScriptFunState::AssignStarToConstellation(
    std::uint32_t constellation_handle, std::uint32_t star_handle) {
  ConstellationInfo* constellation = ConstellationFor(constellation_handle);
  StarInfo* star = StarFor(star_handle);
  if (constellation == nullptr || star == nullptr) {
    return;
  }
  constellation->stars.push_back(star_handle);
  star->constellation = constellation_handle;
}

ConstellationInfo* ScriptFunState::FindConstellation(std::uint32_t id) {
  if (id == 0 || id > constellations.size()) {
    return nullptr;
  }
  return &constellations[id - 1];
}

const ConstellationInfo* ScriptFunState::FindConstellation(
    std::uint32_t id) const {
  if (id == 0 || id > constellations.size()) {
    return nullptr;
  }
  return &constellations[id - 1];
}

ConstellationInfo* ScriptFunState::ConstellationFor(std::uint32_t handle) {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kConstellation
             ? FindConstellation(object->id)
             : nullptr;
}

const ConstellationInfo* ScriptFunState::ConstellationFor(
    std::uint32_t handle) const {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kConstellation
             ? FindConstellation(object->id)
             : nullptr;
}

void ScriptFunState::advance_ship_orders() {
  for (ShipInfo& ship : ships) {
    const int order = ship.order;
    // Jump, hole and teleport wait for the engine's star/transit model.
    if (order == k_order_none || order == k_order_jump ||
        order == k_order_jump_hole || order == k_order_teleport) {
      continue;
    }
    travel::ShipTravelState travel_ship;
    travel_ship.position = {static_cast<float>(ship.x),
                            static_cast<float>(ship.y)};
    travel_ship.speed = ship.speed;
    travel_ship.order = static_cast<travel::ShipOrder>(order);
    travel_ship.order_data = ship.order_data;
    travel_ship.order_destination = {ship.order_destination_x,
                                     ship.order_destination_y};
    travel_ship.current_star = ship.star;
    travel_ship.fuel = ship.fuel;
    travel::TravelTarget target;
    if (const std::optional<space::PointF> point =
            object_position(*this, ship.order_target)) {
      target.point = *point;
    }
    travel::TravelStepContext context;
    context.landing_radius = 1.0; // dock once the point is reached
    travel::advance_ship_order(travel_ship, target, context);

    ship.x = delphi_round(travel_ship.position.x);
    ship.y = delphi_round(travel_ship.position.y);
    if (travel_ship.order == travel::ShipOrder::kNone) {
      ship.order = k_order_none;
      ship.order_target = 0;
      ship.order_absolute = false;
    }
    if (travel_ship.docked) {
      ship.in_space = false;
    }
  }
}

void ScriptFunState::generate_equipment_shop(PlanetInfo& planet) {
  if (planet.owner == k_owner_uninhabited ||
      equipment.hull_base_size <= 0) {
    return;
  }
  struct KindSpec {
    std::int32_t item_type;
    int invention_slot;
    int count_low;
    int count_high;
    int base_size;
    bool hull;
  };
  const KindSpec kinds[] = {
      {k_item_type_hull, 0, 1, 5, equipment.hull_base_size, true},
      {k_item_type_fuel_tanks, 1, 1, 2, equipment.fuel_tanks_base_size, false},
      {k_item_type_engine, 2, 1, 3, equipment.engine_base_size, false},
      {k_item_type_radar, 3, 1, 2, equipment.radar_base_size, false},
      {k_item_type_scaner, 4, 1, 2, equipment.scanner_base_size, false},
      {k_item_type_repair_robot, 5, 1, 2, equipment.repair_robot_base_size,
       false},
      {k_item_type_cargo_hook, 6, 1, 2, equipment.cargo_hook_base_size, false},
      {k_item_type_def_generator, 7, 1, 2, equipment.def_generator_base_size,
       false},
  };
  for (const KindSpec& kind : kinds) {
    if (kind.base_size <= 0) {
      continue;
    }
    const int count = next_random_int_range(kind.count_low, kind.count_high,
                                            planet.random_state);
    for (int i = 0; i < count; ++i) {
      int weight = next_random_int_range(
          static_cast<int>(std::lround(kind.base_size *
                                       equipment.k_size_factors[4])),
          static_cast<int>(std::lround(kind.base_size *
                                       equipment.k_size_factors[0])),
          planet.random_state);
      if (weight < 1) {
        weight = 1;
      }
      int invention = planet.invention_levels[static_cast<std::size_t>(
          kind.invention_slot)];
      if (invention < 1) {
        invention = 1;
      }
      const int level =
          next_random_int_range(1, invention, planet.random_state);
      const ScriptItemClass cls =
          kind.hull ? ScriptItemClass::kHull : ScriptItemClass::kEquipment;
      const std::uint32_t handle = AddItemObject(
          cls, static_cast<std::uint32_t>(kind.item_type));
      if (ScriptItemObject* item = ItemObjectFor(handle)) {
        item->weight = weight;
        item->level = level;
        item->owner = planet.owner;
        if (kind.hull) {
          item->hull_points = weight;
          item->cost = srhd::game::economy::hull_generated_cost(
              weight, level, equipment.k_default_hull_slot_counts);
        } else {
          if (kind.item_type == k_item_type_fuel_tanks) {
            item->capacity = equipment.fuel_capacity[static_cast<std::size_t>(level)];
          } else if (kind.item_type == k_item_type_engine) {
            item->engine_speed =
                equipment.engine_speed[static_cast<std::size_t>(level)];
            item->jump_range =
                equipment.engine_jump[static_cast<std::size_t>(level)];
          }
          const int owner_index = static_cast<int>(planet.owner);
          if (kind.item_type == k_item_type_fuel_tanks) {
            item->cost = srhd::game::economy::fuel_tanks_generated_cost(
                weight, level, kind.base_size, owner_index);
          } else if (kind.item_type == k_item_type_engine) {
            item->cost = srhd::game::economy::engine_generated_cost(
                weight, level, kind.base_size, owner_index);
          } else if (kind.item_type == k_item_type_radar) {
            item->cost = srhd::game::economy::radar_generated_cost(
                weight, level, kind.base_size, owner_index);
          } else if (kind.item_type == k_item_type_scaner) {
            item->cost = srhd::game::economy::scanner_generated_cost(
                weight, level, kind.base_size, owner_index);
          } else if (kind.item_type == k_item_type_repair_robot) {
            item->cost = srhd::game::economy::repair_robot_generated_cost(
                weight, level, kind.base_size, owner_index);
          } else if (kind.item_type == k_item_type_cargo_hook) {
            item->cost = srhd::game::economy::cargo_hook_generated_cost(
                weight, level, kind.base_size, owner_index);
          } else {
            item->cost = srhd::game::economy::def_generator_generated_cost(
                weight, level, kind.base_size, owner_index);
          }
        }
      }
      planet.equipment_shop.push_back(handle);
    }
  }
  // C8d: weapons from the free templates, sized/levelled/priced like the source.
  const int weapon_count = static_cast<int>(weapon_templates.size());
  if (weapon_count > 0) {
    int invention = planet.invention_levels[7];
    if (invention < 1) {
      invention = 1;
    }
    const int count = next_random_int_range(2, std::max(2, invention + 2),
                                            planet.random_state);
    for (int i = 0; i < count; ++i) {
      const int slot = next_random_int_range(0, weapon_count - 1,
                                             planet.random_state);
      const srhd::game::config::WeaponInfoTemplate& info =
          weapon_templates[static_cast<std::size_t>(slot)];
      if (info.availability != srhd::game::config::k_availability_free ||
          info.average_size <= 0) {
        continue;
      }
      int weight = next_random_int_range(
          static_cast<int>(std::lround(info.average_size * 0.5)),
          static_cast<int>(std::lround(info.average_size * 2.0)),
          planet.random_state);
      if (weight < 1) {
        weight = 1;
      }
      const int level = next_random_int_range(1, invention, planet.random_state);
      const std::uint32_t handle = AddItemObject(
          ScriptItemClass::kWeapon,
          static_cast<std::uint32_t>(
              srhd::game::config::k_weapon_info_first_item_type + slot));
      if (ScriptItemObject* item = ItemObjectFor(handle)) {
        item->weight = weight;
        item->level = level;
        item->owner = planet.owner;
        item->cost = srhd::game::economy::weapon_generated_cost(
            weight, level, info.average_size, info.cost_factor,
            static_cast<int>(planet.owner));
      }
      planet.equipment_shop.push_back(handle);
    }
  }
}

int equipment_slot_for(const ScriptItemObject& item) {
  if (item.item_type >= static_cast<std::uint32_t>(
                           srhd::game::config::k_weapon_info_first_item_type) &&
      item.item_type < static_cast<std::uint32_t>(
                           srhd::game::config::k_weapon_info_first_item_type) +
                           srhd::game::config::k_weapon_info_count) {
    return 7;
  }
  switch (static_cast<std::int32_t>(item.item_type)) {
    case k_item_type_fuel_tanks: return 0;
    case k_item_type_engine: return 1;
    case k_item_type_radar: return 2;
    case k_item_type_scaner: return 3;
    case k_item_type_repair_robot: return 4;
    case k_item_type_cargo_hook: return 5;
    case k_item_type_def_generator: return 6;
    default: return -1;
  }
}

int ScriptFunState::buy_equipment_at_planet(ShipInfo& ship,
                                             PlanetInfo& planet) {
  const auto take_offer = [&](std::size_t index, int slot) {
    const std::uint32_t handle = planet.equipment_shop[index];
    if (ScriptItemObject* item = ItemObjectFor(handle)) {
      item->equipped_flag = true;
      item->assigned_slot = slot;
      ship.inventory.push_back(handle);
    }
    planet.equipment_shop.erase(
        planet.equipment_shop.begin() + static_cast<std::ptrdiff_t>(index));
  };

  int bought = 0;
  // Non-weapon slots: take the best (highest-cost) offer, replacing the current
  // item when the offer is dearer and resale (50%) plus money covers it.
  for (int slot = 0; slot <= 6; ++slot) {
    std::size_t best_index = planet.equipment_shop.size();
    int best_cost = -1;
    int best_effectiveness = -1;
    for (std::size_t i = 0; i < planet.equipment_shop.size(); ++i) {
      const ScriptItemObject* item = ItemObjectFor(planet.equipment_shop[i]);
      if (item == nullptr || equipment_slot_for(*item) != slot) {
        continue;
      }
      const int effectiveness = item_effectiveness(*item);
      if (effectiveness > best_effectiveness ||
          (effectiveness == best_effectiveness && item->cost > best_cost)) {
        best_effectiveness = effectiveness;
        best_cost = item->cost;
        best_index = i;
      }
    }
    if (best_index >= planet.equipment_shop.size()) {
      continue;
    }
    std::uint32_t current_handle = 0;
    for (const std::uint32_t owned : ship.inventory) {
      const ScriptItemObject* equipped = ItemObjectFor(owned);
      if (equipped != nullptr && equipped->equipped_flag &&
          equipped->assigned_slot == slot) {
        current_handle = owned;
        break;
      }
    }
    if (current_handle == 0) {
      if (ship.money < best_cost) {
        continue;
      }
      ship.money -= best_cost;
      take_offer(best_index, slot);
      ++bought;
      continue;
    }
    ScriptItemObject* current = ItemObjectFor(current_handle);
    if (current == nullptr) {
      continue;
    }
    const int resale = std::max(1, current->cost / 2);
    const int current_effectiveness = item_effectiveness(*current);
    if (best_effectiveness <= current_effectiveness ||
        ship.money + resale < best_cost) {
      continue;
    }
    ship.money += resale - best_cost;
    current->freed = true;
    for (std::size_t k = 0; k < ship.inventory.size(); ++k) {
      if (ship.inventory[k] == current_handle) {
        ship.inventory.erase(
            ship.inventory.begin() + static_cast<std::ptrdiff_t>(k));
        break;
      }
    }
    take_offer(best_index, slot);
    ++bought;
  }

  // Weapons fill up to the hull's weapon slot count.
  const int weapon_capacity = ship.slot_counts[7];
  int equipped_weapons = 0;
  for (const std::uint32_t owned : ship.inventory) {
    const ScriptItemObject* equipped = ItemObjectFor(owned);
    if (equipped != nullptr && equipped->equipped_flag &&
        equipped->assigned_slot == 7) {
      ++equipped_weapons;
    }
  }
  for (std::size_t i = 0;
       i < planet.equipment_shop.size() && equipped_weapons < weapon_capacity;) {
    const ScriptItemObject* item = ItemObjectFor(planet.equipment_shop[i]);
    if (item == nullptr) {
      planet.equipment_shop.erase(
          planet.equipment_shop.begin() + static_cast<std::ptrdiff_t>(i));
      continue;
    }
    if (equipment_slot_for(*item) != 7 || ship.money < item->cost) {
      ++i;
      continue;
    }
    ship.money -= item->cost;
    take_offer(i, 7);
    ++equipped_weapons;
    ++bought;
  }
  return bought;
}

bool ScriptFunState::buy_one_offer(ShipInfo& ship, PlanetInfo& planet,
                                   std::uint32_t offer_handle) {
  std::size_t index = planet.equipment_shop.size();
  for (std::size_t i = 0; i < planet.equipment_shop.size(); ++i) {
    if (planet.equipment_shop[i] == offer_handle) {
      index = i;
      break;
    }
  }
  if (index >= planet.equipment_shop.size()) {
    return false;
  }
  ScriptItemObject* item = ItemObjectFor(offer_handle);
  if (item == nullptr) {
    return false;
  }
  const int slot = equipment_slot_for(*item);
  if (slot < 0) {
    return false;
  }
  const int capacity = slot == 7 ? ship.slot_counts[7] : 1;
  int equipped = 0;
  for (const std::uint32_t owned : ship.inventory) {
    const ScriptItemObject* other = ItemObjectFor(owned);
    if (other != nullptr && other->equipped_flag &&
        other->assigned_slot == slot) {
      ++equipped;
    }
  }
  if (equipped >= capacity || ship.money < item->cost) {
    return false;
  }
  item->equipped_flag = true;
  item->assigned_slot = slot;
  ship.money -= item->cost;
  ship.inventory.push_back(offer_handle);
  planet.equipment_shop.erase(
      planet.equipment_shop.begin() + static_cast<std::ptrdiff_t>(index));
  return true;
}

void ScriptFunState::advance_world_step() {
  advance_ship_orders();
  for (PlanetInfo& planet : planets) {
    if (planet.orbital_velocity == 0.0) {
      continue;
    }
    double angle = std::fmod(planet.orbit_angle_degrees + planet.orbital_velocity,
                             360.0);
    if (angle < 0.0) {
      angle += 360.0;
    }
    planet.orbit_angle_degrees = angle;
  }
}

void ScriptFunState::advance_turn() {
  // The runtime owns the clock: it sets the turn before the script phase and
  // after the increment, so the counter must not move here.  A standalone
  // state has no owner and keeps counting on its own.
  if (!turn_writer) {
    ++turn;
    ++current_turn;
    economy.current_turn = current_turn;
  }
  advance_world_step();
}

ScriptItemInfo* ScriptFunState::ItemFor(std::uint32_t handle) {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kItem
             ? (object->id > items.size()
                    ? nullptr
                    : &items[object->id - 1])
             : nullptr;
}

const ScriptItemInfo* ScriptFunState::ItemFor(std::uint32_t handle) const {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kItem
             ? (object->id > items.size()
                    ? nullptr
                    : &items[object->id - 1])
             : nullptr;
}

std::uint32_t ScriptFunState::AddItemObject(ScriptItemClass cls,
                                            std::uint32_t item_type,
                                            const std::u16string& name) {
  ScriptItemObject item;
  item.id = static_cast<std::uint32_t>(item_objects.size()) + 1;
  item.cls = cls;
  item.item_type = item_type;
  item.config_name = name;
  item_objects.push_back(item);
  item_objects.back().handle = RegisterObject(ScriptObjectKind::kPhysicalItem,
                                              item_objects.back().id, name);
  return item_objects.back().handle;
}

ScriptItemObject* ScriptFunState::ItemObjectFor(std::uint32_t handle) {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kPhysicalItem
             ? (object->id > item_objects.size()
                    ? nullptr
                    : &item_objects[object->id - 1])
             : nullptr;
}

const ScriptItemObject* ScriptFunState::ItemObjectFor(
    std::uint32_t handle) const {
  const ScriptObject* object = ObjectAt(handle);
  return object != nullptr && object->kind == ScriptObjectKind::kPhysicalItem
             ? (object->id > item_objects.size()
                    ? nullptr
                    : &item_objects[object->id - 1])
             : nullptr;
}

void ScriptFunState::SetGroupShip(std::int32_t group, std::uint32_t ship) {
  if (group < 0) {
    return;
  }
  const std::size_t index = static_cast<std::size_t>(group);
  if (group_ships.size() <= index) {
    group_ships.resize(index + 1, 0);
  }
  group_ships[index] = static_cast<std::int32_t>(ship);
  ShipInfo* target = ShipFor(ship);
  if (target != nullptr) {
    target->group = group;
  }
}

void ScriptFunState::Tip(std::size_t index, bool shown) {
  if (tips.size() <= index) {
    tips.resize(index + 1, 0);
  }
  tips[index] = shown ? 1 : 0;
}

// D10b: TShip.RebuildEquipmentCache (source/game/aShip.pas:6462).  An equipped
// item whose item type has no slot on this hull - except the fuel/engine pair,
// which the original never unequips - loses its equipped flag.  Goods and
// unsupported types are ignored.
void ScriptFunState::rebuild_equipment_cache(ShipInfo& ship) {
  for (const std::uint32_t owned : ship.inventory) {
    ScriptItemObject* item = ItemObjectFor(owned);
    if (item == nullptr || item->freed || !item->equipped_flag) {
      continue;
    }
    const std::int32_t kind = item_type_to_slot_kind(item->item_type);
    if (kind == k_slot_unsupported) {
      continue;
    }
    if (kind == k_slot_fuel_tanks || kind == k_slot_engine) {
      continue;
    }
    if (ship.slot_counts[static_cast<std::size_t>(kind)] <= 0) {
      item->equipped_flag = 0;
    }
  }
}

bool ScriptFunState::TipState(std::size_t index) const {
  return index < tips.size() && tips[index] != 0;
}

std::size_t ScriptFunState::CallCount(std::string_view name) const {
  std::size_t total = 0;
  for (const std::string& call : calls) {
    if (call == name) {
      ++total;
    }
  }
  return total;
}

srhd::script::BuiltinRegistry make_script_fun_builtins(ScriptFunState& state) {
  srhd::script::BuiltinRegistry registry = make_default_builtins();

  // D58: the scope constants of source/script/aScriptFun.pas:15934-16015.  The
  // original registers them next to the host functions in the shared Scope, so
  // the mission scripts read them as plain integers.
  register_scope_constants(registry);

  registry.add("Player", [&state](BuiltinArgumentList& av) {
    // D8b: the ship of the running script (TScript.CurrentShip); the global
    // player is the fallback when no script is running.
    av[0] = Value::from_dword(state.current_ship != 0
                                   ? state.current_ship
                                   : state.player_ship);
  });

  registry.add("GroupToShip", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "GroupToShip");
    av[0] = Value::from_dword(
        static_cast<std::uint32_t>(bound_ship(state, arg_int(av[1]),
                                              "GroupToShip")));
  });

  registry.add("GroupCount", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "GroupCount");
    const std::int32_t group = arg_int(av[1]);
    std::int32_t count = 0;
    for (const ShipInfo& ship : state.ships) {
      if (ship.group == group) {
        ++count;
      }
    }
    av[0] = Value::from_int(count);
  });

  // SF_GroupShip: the ship a group holds at the given position.  The original
  // walks CurrentScript.Ships and counts the bindings whose GroupIndex matches;
  // the port keeps one group per ship (ShipInfo::group, written by AddShip and
  // SetGroupShip), which is how GroupCount and CountIn already read it.  The
  // position is 1-based, like the index GroupSetBad uses on the same list.
  registry.add("GroupShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GroupShip");
    const std::int32_t group = arg_int(av[1]);
    const std::int32_t wanted = arg_int(av[2]) + 1;
    std::int32_t found = 0;
    av[0] = Value::from_dword(0);
    for (const ShipInfo& ship : state.ships) {
      if (ship.group != group) {
        continue;
      }
      ++found;
      if (found == wanted) {
        av[0] = Value::from_dword(ship.handle);
      }
    }
  });

  // SF_GroupSetBad: points every ship of the group at the same enemy, the way
  // the original assigns Binding.Ship.EnemyShip for each matching binding.
  registry.add("GroupSetBad", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "GroupSetBad");
    const std::int32_t group = arg_int(av[1]);
    for (ShipInfo& ship : state.ships) {
      if (ship.group == group) {
        ship.enemy_ship = arg_dword(av[2]);
      }
    }
  });

  registry.add("CountIn", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CountIn");
    const std::int32_t group = arg_int(av[1]);
    std::int32_t found = 0;
    const std::uint32_t location =
        argument_count(av) > 1 ? arg_dword(av[2]) : 0;
    for (const ShipInfo& ship : state.ships) {
      if (ship.group != group) {
        continue;
      }
      if (argument_count(av) > 1 &&
          static_cast<std::uint32_t>(ship.star) != location) {
        continue;
      }
      ++found;
    }
    av[0] = Value::from_int(found);
  });

  registry.add("ShipName", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipName");
    av[0] = Value::from_string(ToUtf8(require_ship(state, av[1], "ShipName").name));
  });

  registry.add("ShipMoney", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipMoney");
    ShipInfo& ship = require_ship(state, av[1], "ShipMoney");
    av[0] = Value::from_int(ship.money);
    if (argument_count(av) >= 2) {
      ship.money = std::max(0, arg_int(av[2]));
    }
  });

  // SF_ShipRefit (aScriptFun.pas:12669): raises the ship's money to the third
  // argument (clamped to 0..100000000), raises the equipped hull's weight and
  // hull points to the second argument, and answers 1.  BuyEquipmentAtLocation
  // and RefreshDerivedStats have no shop/derived-stats model in the port, so they
  // are explicit no-ops here.
  registry.add("ShipRefit", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipRefit");
    record_call(state, "ShipRefit");
    av[0] = Value::from_int(0);
    ShipInfo& ship = require_ship(state, av[1], "ShipRefit");
    if (argument_count(av) > 2) {
      const int money_argument = arg_int(av[3]);
      if (money_argument > ship.money) {
        ship.money = std::max(0, std::min(money_argument, 100000000));
      }
    }
    if (argument_count(av) > 1) {
      const int target = arg_int(av[2]);
      ScriptItemObject* hull = state.ItemObjectFor(ship.equipped_hull);
      if (hull != nullptr && !hull->freed && hull->weight < target) {
        hull->weight = target;
        hull->hull_points = target;
      }
    }
    av[0] = Value::from_int(1);
  });

  // B3: the three Buy* creators, ported skeleton-first: identity, budget from
  // the economy module and planet link.  Equipment, hull series and derived
  // stats need the Main.dat loaders and the shop model, so they are left out and
  // documented as a divergence; BuyEquipmentAtLocation is then a no-op.
  registry.add("BuyPirate", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "BuyPirate");
    record_call(state, "BuyPirate");
    av[0] = Value::from_dword(0);
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    const std::int32_t money_percent =
        argument_count(av) > 1 ? arg_int(av[2]) : 100;
    const bool was_main = planet->is_main_pirate_planet;
    planet->is_main_pirate_planet = false;
    const std::int32_t budget = srhd::game::economy::pirate_budget(
        state.economy, planet->random_state, money_percent);
    planet->is_main_pirate_planet = was_main;
    const std::uint8_t pilot_race = static_cast<std::uint8_t>(planet->race);
    const std::uint32_t owner =
        planet->owner == k_owner_pirate ? k_owner_pirate : pilot_race;
    const std::uint32_t handle = create_buy_ship(
        state, *planet, k_ship_type_pirate, budget, owner, pilot_race,
        u"Pirate", 4, srhd::game::config::ht_pirate);
    ShipInfo& ship = state.ships.back();
    ship.pirate_type = 0;
    if (const ShipInfo* player = state.ShipFor(state.player_ship)) {
      ship.rank = std::min(3, player->rank);
      ship.pirate_rank = std::min(3, player->pirate_rank);
    }
    if (planet->owner == k_owner_pirate) {
      ++state.pirate_clan_count;
    } else {
      ++state.pirate_count;
    }
    av[0] = Value::from_dword(handle);
  });

  registry.add("BuyTransport", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "BuyTransport");
    record_call(state, "BuyTransport");
    av[0] = Value::from_dword(0);
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    int transport_type = k_transport_type_transport;
    if (argument_count(av) > 1) {
      switch (arg_int(av[2])) {
        case 1:
          transport_type = k_transport_type_liner;
          break;
        case 2:
          transport_type = k_transport_type_diplomat;
          break;
        default:
          transport_type = k_transport_type_transport;
          break;
      }
    }
    const std::int32_t money_percent =
        argument_count(av) > 2 ? arg_int(av[3]) : 100;
    const std::int32_t budget = srhd::game::economy::transport_budget(
        state.economy, planet->random_state, money_percent);
    const std::uint8_t pilot_race = static_cast<std::uint8_t>(planet->race);
    const std::uint32_t handle = create_buy_ship(
        state, *planet, k_ship_type_transport, budget, pilot_race, pilot_race,
        u"Transport", 2 + transport_type,
        3 + transport_type);  // ht_transport/liner/diplomat
    state.ships.back().transport_type = transport_type;
    ++state.transport_count;
    ++planet->home_transport_count;
    av[0] = Value::from_dword(handle);
  });

  registry.add("BuyWarrior", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "BuyWarrior");
    record_call(state, "BuyWarrior");
    av[0] = Value::from_dword(0);
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    const std::int32_t money_percent =
        argument_count(av) > 1 ? arg_int(av[2]) : 100;
    const bool pirate = planet->owner == k_owner_pirate;
    const srhd::game::economy::WarriorBudget budget =
        srhd::game::economy::warrior_budget(
            state.economy, pirate, faction_control_percent(state, 0),
            faction_control_percent(state, 1), planet->random_state,
            money_percent);
    const std::uint8_t pilot_race = static_cast<std::uint8_t>(planet->race);
    if (pirate) {
      const std::uint32_t handle = create_buy_ship(
          state, *planet, k_ship_type_pirate, budget.budget, k_owner_pirate,
          pilot_race, u"PirateWarrior", 4, srhd::game::config::ht_pirate);
      ShipInfo& ship = state.ships.back();
      ship.pirate_type = budget.pirate_kind;
      ++state.pirate_clan_count;
      av[0] = Value::from_dword(handle);
      return;
    }
    const std::uint32_t handle = create_buy_ship(
        state, *planet, k_ship_type_warrior, budget.budget, pilot_race,
        pilot_race, u"Warrior", 4, srhd::game::config::ht_warrior);
    state.ships.back().warrior_type = k_warrior_type_regular;
    av[0] = Value::from_dword(handle);
  });

  // B4: BuyRanger (aScriptFun.pas:7890) skeleton: career, skills, budget and
  // planet link.  Name uniqueness, equipment, derived stats and the roster
  // relations need models the port does not have yet, documented as divergence.
  registry.add("BuyRanger", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "BuyRanger");
    record_call(state, "BuyRanger");
    av[0] = Value::from_dword(0);
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    const std::int32_t money_percent =
        argument_count(av) > 1 ? arg_int(av[2]) : 100;
    ++planet->home_ranger_count;
    ++state.ranger_count;
    const std::int32_t budget = srhd::game::economy::ranger_budget(
        state.economy, planet->random_state, money_percent);
    const std::uint8_t pilot_race = static_cast<std::uint8_t>(planet->race);
    const std::uint32_t handle = create_buy_ship(
        state, *planet, static_cast<std::uint32_t>(k_ship_type_ranger), budget,
        pilot_race, pilot_race, u"Ranger", 4, srhd::game::config::ht_ranger);
    ShipInfo& ship = state.ships.back();
    const int career_roll =
        next_random_int_range(0, 100, planet->random_state);
    const int career =
        career_roll < 40 ? 0 : (career_roll < 50 ? 1 : 2);
    ship.career_status[static_cast<std::size_t>(career)] = 1;
    for (std::size_t skill = 0; skill < ship.base_skills.size(); ++skill) {
      if (next_random_unit_float(planet->random_state) < 0.5 &&
          ship.base_skills[skill] < 255) {
        ++ship.base_skills[skill];
      }
    }
    av[0] = Value::from_dword(handle);
  });

  // T3: SF_OrderTakeOff (aScriptFun.pas:8219).  The conflict loop and the
  // GenerationSeed*Seed*Turn roll are simplified to one deterministic roll from
  // the planet's random state and the ship seed; documented as a divergence.
  registry.add("OrderTakeOff", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "OrderTakeOff");
    record_call(state, "OrderTakeOff");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    if (ship->speed <= 0) {
      order_none(*ship);
      return;
    }
    order_none(*ship);
    if (ship->planet < 0) {
      return;
    }
    PlanetInfo* planet =
        state.PlanetFor(static_cast<std::uint32_t>(ship->planet));
    if (planet == nullptr) {
      return;
    }
    ship->order = k_order_takeoff;
    ship->last_docked_planet = static_cast<std::uint32_t>(ship->planet);
    const space::PointF planet_position = space::planet_orbit_position(
        planet->orbit_radius, planet->orbit_angle_degrees);
    ship->x = delphi_round(planet_position.x);
    ship->y = delphi_round(planet_position.y);
    const std::uint32_t key =
        planet->random_state * ship->seed *
        static_cast<std::uint32_t>(state.current_turn + 1);
    const int angle_degrees = seeded_int_range(0, 360, key);
    const space::PointF offset =
        space::polar_to_point(static_cast<double>(angle_degrees), 400.0);
    ship->order_destination_x = std::trunc(planet_position.x + offset.x);
    ship->order_destination_y = std::trunc(planet_position.y + offset.y);
    ship->movement_direction = space::point_bearing_degrees(
        planet_position,
        space::PointF{ship->order_destination_x, ship->order_destination_y});
  });

  // T3: SF_MakeShipEnterStar (aScriptFun.pas:10117).  Puts the ship in transit to
  // `star` from `origin`: jump order, hyperspace flag, origin star, bearing and
  // the jump state word; the ship leaves its planet/dock.
  registry.add("MakeShipEnterStar", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "MakeShipEnterStar");
    record_call(state, "MakeShipEnterStar");
    ShipInfo& ship = require_ship(state, av[1], "MakeShipEnterStar");
    const std::uint32_t star = arg_dword(av[2]);
    const std::uint32_t origin = arg_dword(av[3]);
    const std::uint32_t jump_state = arg_dword(av[4]);
    order_none(ship);
    ship.star = static_cast<std::int32_t>(star);
    ship.order = k_order_jump;
    ship.order_data = jump_state;
    ship.in_hyperspace = true;
    ship.transit_origin_star = static_cast<std::int32_t>(origin);
    const StarInfo* origin_star = state.StarFor(origin);
    const StarInfo* target_star = state.StarFor(star);
    if (origin_star != nullptr && target_star != nullptr) {
      ship.movement_direction = space::point_bearing_degrees(
          space::PointF{static_cast<float>(origin_star->x),
                        static_cast<float>(origin_star->y)},
          space::PointF{static_cast<float>(target_star->x),
                        static_cast<float>(target_star->y)});
    }
    ship.planet = -1;
    ship.docked_to = 0;
    ship.in_space = true;
    if (ship.last_docked_planet == 0) {
      ship.last_docked_planet = ship.home_planet;
    }
    av[0] = Value::from_int(1);
  });

  // T4: SF_ShipCanJump (aScriptFun.pas:1841).  The optional trailing 1 turns on
  // the fuel check; every consecutive star pair must fit the jump range.  The
  // range comes from the cached ShipInfo::jump_range (engine model deferred).
  registry.add("ShipCanJump", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ShipCanJump");
    record_call(state, "ShipCanJump");
    av[0] = Value::from_int(0);
    ShipInfo& ship = require_ship(state, av[1], "ShipCanJump");
    int high = static_cast<int>(argument_count(av));
    int count = high - 1;
    bool check_fuel = false;
    int fuel = 0;
    if (high >= 4 && arg_int(av[high]) == 1) {
      check_fuel = true;
      fuel = ship.fuel;
      --count;
    }
    int jump_range = ship.jump_range;
    if (check_fuel) {
      jump_range = std::min(jump_range, fuel);
    }
    for (int i = 2; i <= count; ++i) {
      const StarInfo* from = state.StarFor(arg_dword(av[i]));
      const StarInfo* to = state.StarFor(arg_dword(av[i + 1]));
      if (from == nullptr || to == nullptr) {
        return;
      }
      const double dx = static_cast<double>(to->x) - from->x;
      const double dy = static_cast<double>(to->y) - from->y;
      const int distance = delphi_round(std::sqrt(dx * dx + dy * dy));
      if (distance > jump_range) {
        return;
      }
    }
    av[0] = Value::from_int(1);
  });

  // T4: SF_ShipFreeFlight (aScriptFun.pas:12743).  NextDayLogic and the six
  // AI helpers it dispatches to are not modelled; the call is recorded and left
  // as a no-op, documented as a divergence.
  registry.add("ShipFreeFlight", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipFreeFlight");
    record_call(state, "ShipFreeFlight");
    require_ship(state, av[1], "ShipFreeFlight");
  });

  registry.add("ShipStar", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipStar");
    av[0] = Value::from_dword(static_cast<std::uint32_t>(
        require_ship(state, av[1], "ShipStar").star));
  });

  // SF_ShipGetBad: Ship.EnemyShip.  A nil ship leaves the result untouched,
  // which is what the original's `if av[1].GetDword <> 0` guard does.
  registry.add("ShipGetBad", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipGetBad");
    if (arg_dword(av[1]) == 0) {
      return;
    }
    av[0] = Value::from_dword(resolve_ship(state, av[1])->enemy_ship);
  });

  // SF_ShipSetBad: the setter.  It needs both arguments and checks the first
  // one for nil but not the second, so ShipSetBad(ship, 0) clears the enemy.
  registry.add("ShipSetBad", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "ShipSetBad");
    if (arg_dword(av[1]) == 0) {
      return;
    }
    resolve_ship(state, av[1])->enemy_ship = arg_dword(av[2]);
  });

  // SF_ShipSpeed: Ship.Speed, the derived value RefreshDerivedStats computes
  // from the engine.  The original dereferences its argument without a nil
  // check, so the port raises "nil ship" instead of reading through a nil
  // pointer.
  registry.add("ShipSpeed", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipSpeed");
    av[0] = Value::from_int(require_ship(state, av[1], "ShipSpeed").speed);
  });

  // SF_ShipOwner: Ship.OwnerId, plus the pirate-clan bookkeeping a write
  // carries.  WasPirateClan and IsPirateClan can only differ for a ship of
  // type stPirate, so the counters move when such a ship crosses between
  // oiPirate and another owner; a ship of any other type never touches them.
  // The original answers -1 for a nil ship instead of raising.
  registry.add("ShipOwner", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipOwner");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      av[0] = Value::from_int(-1);
      return;
    }
    av[0] = Value::from_int(static_cast<std::int32_t>(ship->owner));
    if (argument_count(av) <= 1) {
      return;
    }
    const bool was_pirate_clan =
        ship->type_id == k_ship_type_pirate && ship->owner == k_owner_pirate;
    ship->owner = static_cast<std::uint32_t>(arg_int(av[2]));
    const bool is_pirate_clan =
        ship->type_id == k_ship_type_pirate && ship->owner == k_owner_pirate;
    if (was_pirate_clan && !is_pirate_clan) {
      --state.pirate_clan_count;
      ++state.pirate_count;
    } else if (is_pirate_clan && !was_pirate_clan) {
      ++state.pirate_clan_count;
      --state.pirate_count;
    }
  });

  // SF_GetOwner: the same field without the bookkeeping and without a setter.
  // It has no nil check in the original either; the port raises "nil ship".
  registry.add("GetOwner", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "GetOwner");
    av[0] = Value::from_int(static_cast<std::int32_t>(
        require_ship(state, av[1], "GetOwner").owner));
  });

  registry.add("GetShipPlanet", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "GetShipPlanet");
    av[0] = Value::from_dword(static_cast<std::uint32_t>(
        require_ship(state, av[1], "GetShipPlanet").planet));
  });

  // SF_Id: the object's own Id, which is kind-local here (ShipInfo::id and
  // friends) while the handle the scripts pass around is not.  The original
  // raises SF_Id 2 for an object it does not know; the port answers 0 for a
  // nil argument instead, because its NearCivilPlanet/ShipStar stubs answer
  // nil for objects the real galaxy would have (MS_Blazer feeds the result of
  // NearCivilPlanet straight into Id).  An unknown non-zero handle still
  // raises.
  registry.add("Id", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "Id");
    record_call(state, "Id");
    const std::uint32_t handle = arg_dword(av[1]);
    if (handle == 0) {
      av[0] = Value::from_dword(0);
      return;
    }
    const ScriptObject* object = state.ObjectAt(handle);
    if (object != nullptr) {
      av[0] = Value::from_dword(object->id);
      return;
    }
    av[0] = Value::from_dword(require_ship(state, av[1], "Id").id);
  });

  registry.add("ShipOut", [&state](BuiltinArgumentList& av) {
    ShipInfo* ship = argument_count(av) >= 1
                                        ? resolve_ship(state, av[1])
                                        : state.ShipFor(state.player_ship);
    if (ship != nullptr) {
      ship->in_space = false;
    }
  });

  registry.add("ShipDestroy", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipDestroy");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      av[0] = Value::from_int(0);
      return;
    }
    av[0] = Value::from_int(ship->destroyed ? 1 : 0);
    const std::size_t count = argument_count(av);
    if (count <= 1) {
      ship->destroyed = true;
    } else if (arg_int(av[2]) >= 0) {
      ship->destroyed = arg_int(av[2]) != 0;
    }
  });

  registry.add("ShipInStar", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "ShipInStar");
    const ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_int(ship != nullptr &&
                                    static_cast<std::uint32_t>(ship->star) ==
                                        arg_dword(av[2])
                                ? 1
                                : 0);
  });

  registry.add("ShipInNormalSpace", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipInNormalSpace");
    const ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_int(ship != nullptr && ship->in_space ? 1 : 0);
  });

  registry.add("TransferShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "TransferShip");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const std::uint32_t destination = arg_dword(av[2]);
    if (destination == 0) {
      return;
    }
    ship->star = static_cast<std::int32_t>(destination);
    ship->planet = -1;
    ship->in_space = false;
  });

  registry.add("ShipJoin", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipJoin");
    ShipInfo* ship = resolve_ship(state, av[2]);
    if (ship == nullptr) {
      return;
    }
    const std::int32_t group = arg_int(av[1]);
    if (group >= 0) {
      state.SetGroupShip(group, ship->handle);
    }
  });

  registry.add("Tips", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "Tips");
    const int index = arg_int(av[1]);
    if (index >= 0) {
      state.Tip(static_cast<std::size_t>(index), true);
    }
  });

  registry.add("TipsState", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "TipsState");
    const int index = arg_int(av[1]);
    av[0] = Value::from_int(
        index >= 0 && state.TipState(static_cast<std::size_t>(index)) ? 1 : 0);
  });

  // SF_CurTurn (aScriptFun.pas:1516): the answer is the turn of the galaxy,
  // and a script that writes it moves the turn of the galaxy.  The runtime
  // owns the counter, so the write goes to its owner instead of a second
  // clock next to it.
  registry.add("CurTurn", [&state](BuiltinArgumentList& av) {
    av[0] = Value::from_int(state.turn);
    if (argument_count(av) >= 1) {
      const int turn = arg_int(av[1]);
      if (state.turn_writer) {
        state.turn_writer(turn);
      } else {
        state.turn = turn;
      }
    }
  });

  registry.add("Sound", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "Sound");
    state.sounds.push_back(ToUtf16(arg_text(av[1])));
  });

  registry.add("CT", [](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CT");
    if (argument_count(av) <= 1) {
      av[0] = Value::from_string(expand_color_shortcuts(arg_text(av[1])));
      return;
    }
    std::shared_ptr<srhd::script::ArrayData> data;
    if (av[1].kind() == ValueKind::Array) {
      data = av[1].as_array();
    }
    if (!data) {
      data = std::make_shared<srhd::script::ArrayData>();
    }
    data->clear();
    data->items.push_back(Value::empty());
    av[1] = Value::from_array(data);
    av[0] = Value::from_int(static_cast<int>(data->size()));
  });

  registry.add("Format", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "Format");
    av[0] = Value::from_string(run_format(state, av));
  });

  registry.add("DText", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "DText");
    state.dialog_log.push_back(
        ToUtf16("DText:" + expand_color_shortcuts(arg_text(av[1]))));
  });

  registry.add("DAdd", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "DAdd");
    state.dialog_log.push_back(
        ToUtf16("DAdd:" + std::to_string(arg_int(av[1]))));
  });

  registry.add("DChange", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "DChange");
    const int index = arg_int(av[1]);
    state.dialog_index = index;
    state.dialog_log.push_back(ToUtf16("DChange:" + std::to_string(index)));
  });

  registry.add("DAnswer", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "DAnswer");
    state.dialog_log.push_back(ToUtf16("DAnswer:" + arg_text(av[1])));
  });

  registry.add("ChangeState", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ChangeState");
    if (is_string(av[1])) {
      throw ScriptError("Error.Script ChangeState " + av[1].as_string());
    }
    state.current_state = arg_int(av[1]);
  });

  registry.add("SkipGreeting", [&state](BuiltinArgumentList& av) {
    (void)av;
    state.skip_greeting = true;
  });

  registry.add("Ether", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "Ether");
    if (argument_count(av) >= 4 && arg_dword(av[4]) == 0) {
      av[0] = Value::from_int(0);
      return;
    }
    const std::u16string key = ToUtf16(arg_text(av[2]));
    EtherEntry entry;
    entry.key = key;
    entry.kind = arg_int(av[1]);
    entry.text = ToUtf16(expand_color_shortcuts(arg_text(av[3])));
    std::size_t slot = state.ethers.size();
    for (std::size_t i = 0; i < state.ethers.size(); ++i) {
      if (state.ethers[i].key == key) {
        slot = i;
        break;
      }
    }
    if (slot < state.ethers.size()) {
      state.ethers[slot] = entry;
    } else {
      state.ethers.push_back(entry);
    }
    av[0] = Value::from_int(1);
  });

  registry.add("EtherState", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "EtherState");
    const std::u16string key = ToUtf16(arg_text(av[1]));
    av[0] = Value::from_int(-1);
    for (const EtherEntry& entry : state.ethers) {
      if (entry.key == key) {
        av[0] = Value::from_int(entry.kind);
        break;
      }
    }
  });

  registry.add("EtherIdDelete", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "EtherIdDelete");
    const std::u16string key = ToUtf16(arg_text(av[1]));
    state.ethers.erase(
        std::remove_if(state.ethers.begin(), state.ethers.end(),
                       [&key](const EtherEntry& entry) {
                         return entry.key == key;
                       }),
        state.ethers.end());
  });

  registry.add("GalaxyEvents", [&state](BuiltinArgumentList& av) {
    av[0] = Value::from_int(static_cast<int>(state.galaxy_events.size()));
  });

  registry.add("GalaxyEventType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "GalaxyEventType");
    av[0] = Value::from_string(std::string{});
    const int index = arg_int(av[1]);
    if (index >= 0 &&
        static_cast<std::size_t>(index) < state.galaxy_events.size()) {
      av[0] = Value::from_string(ToUtf8(state.galaxy_events[index].type));
    }
  });

  registry.add("GalaxyEventDate", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "GalaxyEventDate");
    av[0] = Value::from_int(0);
    const int index = arg_int(av[1]);
    if (index >= 0 &&
        static_cast<std::size_t>(index) < state.galaxy_events.size()) {
      av[0] = Value::from_int(state.galaxy_events[index].turn);
    }
  });

  registry.add("GalaxyEventData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "GalaxyEventData");
    av[0] = Value::from_int(0);
    const int index = arg_int(av[1]);
    if (index < 0 ||
        static_cast<std::size_t>(index) >= state.galaxy_events.size()) {
      return;
    }
    const GalaxyEventEntry& event = state.galaxy_events[index];
    if (argument_count(av) > 1) {
      const int slot = arg_int(av[2]);
      if (slot >= 0 && static_cast<std::size_t>(slot) < event.data.size()) {
        av[0] = Value::from_int(event.data[slot]);
      }
    } else {
      av[0] = Value::from_int(static_cast<int>(event.data.size()));
    }
  });

  registry.add("AddPlanetNews", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "AddPlanetNews");
    state.planet_news.push_back(ToUtf16(arg_text(av[1])));
  });

  registry.add("AddDialogOverride", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "AddDialogOverride");
    DialogOverride entry;
    entry.name = ToUtf16(arg_text(av[1]));
    entry.priority = arg_int(av[2]);
    entry.data = argument_count(av) > 2 ? arg_dword(av[3]) : 0;
    state.dialog_overrides.push_back(entry);
  });

  registry.add("DomiksDefeated", [&state](BuiltinArgumentList& av) {
    av[0] = Value::from_int(state.domiks_defeated);
  });

  // SF_ShipType: Ship.TypeNameOverrideKey.  A nil ship stays tolerant (the
  // mission scripts pass GetShipRuins(Player()) which may be nil); the set
  // form clears the override when the key matches the current type name,
  // exactly like the Pascal original.
  registry.add("ShipType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipType");
    record_call(state, "ShipType");
    ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_string(
        ship != nullptr ? ToUtf8(ship->type_name) : std::string{});
    if (argument_count(av) >= 2 && ship != nullptr) {
      const std::u16string key = ToUtf16(arg_text(av[2]));
      if (key == ship->type_name) {
        ship->type_name.clear();
      } else {
        ship->type_name = key;
      }
    }
  });

  // SF_ItemExist: the port has no TScriptItem table, so an item counts as
  // existing when its name is in the player ship's cargo - either the cargo
  // name list or a goods slot whose count is positive.
  registry.add("ItemExist", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ItemExist");
    record_call(state, "ItemExist");
    const std::u16string item = ToUtf16(arg_text(av[1]));
    const ShipInfo* player = state.ShipFor(state.player_ship);
    av[0] = Value::from_int(
        player != nullptr && ship_holds(state, *player, item) ? 1 : 0);
  });

  // SF_GoodsCount: Ship.CargoGoods[Kind].Count.
  registry.add("GoodsCount", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "GoodsCount");
    record_call(state, "GoodsCount");
    ShipInfo& ship = require_ship(state, av[1], "GoodsCount");
    av[0] = Value::from_int(
        ship.cargo_goods[goods_slot(av[2], "GoodsCount")].count);
  });

  // SF_PlanetSetGoods: TPlanet.Goods[Kind].Count := Value.  The original
  // writes through the object even when it is nil; the port no-ops instead,
  // which keeps the MS_Begin turn code (otherPlanet starts at 0) running.
  registry.add("PlanetSetGoods", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 3, "PlanetSetGoods");
    record_call(state, "PlanetSetGoods");
    const std::size_t slot = goods_slot(av[2], "PlanetSetGoods");
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet != nullptr) {
      planet->goods[slot].count = arg_int(av[3]);
    }
  });

  // SF_BuildRuins: TRuins.Create + Init(StationType, Star, '') - a station
  // ship in the star whose type id 13 (station_custom) inherits the
  // ranger-center type id 6, exactly like TRuins.Init.  A nil star or an
  // out-of-range kind yields the nil ship id 0.
  registry.add("BuildRuins", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "BuildRuins");
    record_call(state, "BuildRuins");
    const std::uint32_t star = star_tag(state, av[1]);
    const int kind = arg_int(av[2]);
    av[0] = Value::from_dword(0);
    if (star == 0 || kind < k_station_type_first ||
        kind > k_station_type_last) {
      return;
    }
    ShipInfo station;
    station.id = static_cast<std::uint32_t>(state.ships.size()) + 1;
    station.is_ruins = true;
    station.type_id = kind == k_station_type_last
                          ? static_cast<std::uint32_t>(k_station_type_first)
                          : static_cast<std::uint32_t>(kind);
    station.star = static_cast<std::int32_t>(star);
    state.ships.push_back(station);
    state.ships.back().handle = state.RegisterObject(
        ScriptObjectKind::kShip, state.ships.back().id, station.name);
    av[0] = Value::from_dword(state.ships.back().handle);
  });

  // SF_StarRuins: the one-argument form counts the star's ruin ships; the
  // string form finds one by its type name override or its ship type name,
  // the integer form by its zero-based index among the star's ruins.  A nil
  // star exits without touching the result, like the original.
  registry.add("StarRuins", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "StarRuins");
    record_call(state, "StarRuins");
    const std::uint32_t star = star_tag(state, av[1]);
    if (star == 0) {
      return;
    }
    if (argument_count(av) == 1) {
      int count = 0;
      for (const ShipInfo& ship : state.ships) {
        if (in_star(ship, star)) {
          ++count;
        }
      }
      av[0] = Value::from_int(count);
      return;
    }
    if (is_string(av[2])) {
      const std::u16string name = ToUtf16(arg_text(av[2]));
      for (const ShipInfo& ship : state.ships) {
        if (in_star(ship, star) && star_ruins_match(state, ship, name)) {
          av[0] = Value::from_dword(ship.handle);
          return;
        }
      }
      av[0] = Value::from_dword(0);
      return;
    }
    const int wanted = arg_int(av[2]);
    int found = -1;
    for (const ShipInfo& ship : state.ships) {
      if (!in_star(ship, star)) {
        continue;
      }
      ++found;
      if (found == wanted) {
        av[0] = Value::from_dword(ship.handle);
        return;
      }
    }
    av[0] = Value::from_dword(0);
  });

  // SF_GetShipRuins: Ship.DockedTo, except for the player's RuinsProxy which
  // answers with the docking saved before the proxy took over.  A nil ship
  // reads as the nil ship id 0.
  registry.add("GetShipRuins", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "GetShipRuins");
    record_call(state, "GetShipRuins");
    const ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_dword(
        ship == nullptr
            ? 0
            : (state.ruins_proxy == ship->handle
                   ? state.ruins_saved_docked_to
                   : ship->docked_to));
  });

  // SF_RuinsAllowModernization(ruins[, flag]): TRuins.ModernizationSponsor,
  // a query with one argument and a write with two
  // (source/script/aScriptFun.pas:62C0FC).
  registry.add("RuinsAllowModernization", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "RuinsAllowModernization");
    record_call(state, "RuinsAllowModernization");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_int(ship->modernization_sponsor ? 1 : 0);
    if (argument_count(av) > 1) {
      ship->modernization_sponsor = arg_int(av[2]) != 0;
    }
  });

  // SF_GoodsRuinsForBuy: TRuins.ForceGoodsForSale([Kind]) - restocks the
  // station's shop slot around the market minimum price, stepping the
  // station's own random state (float first, then the integer roll).
  registry.add("GoodsRuinsForBuy", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "GoodsRuinsForBuy");
    record_call(state, "GoodsRuinsForBuy");
    ShipInfo& ship = require_ship(state, av[1], "GoodsRuinsForBuy");
    const std::size_t slot = goods_slot(av[2], "GoodsRuinsForBuy");
    const GoodsMarketRow& market = state.goods_market[slot];
    PlanetGoodsSlot& goods = ship.shop_goods[slot];
    const double factor = next_random_float_range(0.9, 1.1, ship.random_state);
    refresh_goods_prices(goods,
                         static_cast<float>(market.min_price * factor));
    const int restock =
        next_random_int_range(1, market.base_stock / 10 + 1, ship.random_state);
    goods.count = std::max(goods.count + restock, market.base_stock / 10 + 1);
  });

  // SF_DecayGoods / SF_UpsurgeGoods: ForceGoodsScarcity / ForceGoodsSurplus
  // on the object, which the original runs only `if Obj is TPlanet`; the
  // port resolves the object through the planet table and no-ops anything
  // else.  UpsurgeGoods keeps the original's copy-pasted 'Error.Script
  // DecayGoods' arity message.
  registry.add("DecayGoods", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "DecayGoods");
    record_call(state, "DecayGoods");
    const std::size_t slot = goods_slot(av[2], "DecayGoods");
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet != nullptr) {
      force_goods_scarcity(state, *planet, slot);
    }
  });

  registry.add("UpsurgeGoods", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "DecayGoods");
    record_call(state, "UpsurgeGoods");
    const std::size_t slot = goods_slot(av[2], "DecayGoods");
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet != nullptr) {
      force_goods_surplus(state, *planet, slot);
    }
  });

  // SF_NoTargetToShip: Ship.TargetingRestriction; the two-argument form sets
  // it.  A nil ship exits without touching the result, like the original.
  registry.add("NoTargetToShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "NoTargetToShip");
    record_call(state, "NoTargetToShip");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_int(ship->targeting_restriction);
    if (argument_count(av) > 1) {
      ship->targeting_restriction = arg_int(av[2]);
    }
  });

  // SF_OrderLanding: Ship.OrderLanding(target, absolute).  A nil ship is a
  // no-op, like the `if Ship <> nil` guard of the Pascal original.
  registry.add("OrderLanding", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "OrderLanding");
    record_call(state, "OrderLanding");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    ship->landing_target = static_cast<std::int32_t>(arg_dword(av[2]));
    ship->landing_absolute = argument_count(av) >= 3 && arg_int(av[3]) != 0;
    ship->order = k_order_land;
    ship->order_target = arg_dword(av[2]);
    ship->order_absolute = ship->landing_absolute;
  });

  // SF_OrderNone: Ship.OrderNone(False) cancels a queued landing order.
  registry.add("OrderNone", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "OrderNone");
    record_call(state, "OrderNone");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    ship->landing_target = -1;
    ship->landing_absolute = false;
    order_none(*ship);
  });

  // SF_ShipFuelLow: the fuel tank is low while Fuel < Capacity.  The port has
  // no nil-tank case; the defaults (0/0) read as "full tank".
  registry.add("ShipFuelLow", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipFuelLow");
    record_call(state, "ShipFuelLow");
    ShipInfo& ship = require_ship(state, av[1], "ShipFuelLow");
    av[0] = Value::from_int(ship.fuel < ship.fuel_capacity ? 1 : 0);
  });

  // D33 ship service.  ShipFreeSpace answers GetCargoFreeSpace (hull weight minus
  // carried items and cargo goods); ShipFuel reads and writes the same fuel level
  // ShipFuelLow reads; ShipRefuel fills the tanks to capacity; ShipRepairEq
  // repairs the equipped inventory items and artefacts, clearing BrokenFlag and
  // raising ConditionPercent to 100 (TEquipment.Repair).

  // SF_ShipFreeSpace: High(av) = 1, and a nil ship leaves the answer as it was.
  registry.add("ShipFreeSpace", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipFreeSpace");
    record_call(state, "ShipFreeSpace");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship != nullptr) {
      av[0] = Value::from_int(ship_cargo_free_space(state, *ship));
    }
  });

  registry.add("ShipFuel", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipFuel");
    record_call(state, "ShipFuel");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_int(ship->fuel);
    if (argument_count(av) > 1) {
      ship->fuel = arg_int(av[2]);
      if (ship->fuel < 0) {
        ship->fuel = 0;
      }
    }
  });

  registry.add("ShipRefuel", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipRefuel");
    record_call(state, "ShipRefuel");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship != nullptr) {
      ship->fuel = ship->fuel_capacity;
    }
  });

  registry.add("ShipRepairEq", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipRepairEq");
    record_call(state, "ShipRepairEq");
    ShipInfo& ship = require_ship(state, av[1], "ShipRepairEq");
    for (std::size_t i = 1; i < ship.inventory.size(); ++i) {
      ScriptItemObject* item = state.ItemObjectFor(ship.inventory[i]);
      if (item != nullptr && !item->freed && item->equipped_flag) {
        item->condition_percent = 100;
        item->broken = false;
      }
    }
    for (const std::uint32_t handle : ship.artefacts) {
      ScriptItemObject* item = state.ItemObjectFor(handle);
      if (item != nullptr && !item->freed && item->equipped_flag) {
        item->condition_percent = 100;
        item->broken = false;
      }
    }
  });

  // D34 ship/pirate status and text.  RaisePirateRank moves TNormalShip.
  // PirateRank; ShipInPirateClan reads the player's clan or the pirate owner;
  // ShipInFear reads TNormalShip.InFear; DeleteTags strips text markup.

  // SF_RaisePirateRank(ship[, rank]): writes the rank, or raises it by one until
  // seven.  GetPlayer.AchievementStats.CheckBaronAchievement has no ported
  // achievement model, so it is left out.
  registry.add("RaisePirateRank", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "RaisePirateRank");
    record_call(state, "RaisePirateRank");
    ShipInfo& ship = require_ship(state, av[1], "RaisePirateRank");
    if (argument_count(av) > 1) {
      ship.pirate_rank = arg_int(av[2]);
    } else if (ship.pirate_rank < 7) {
      ++ship.pirate_rank;
    }
  });

  // SF_ShipInPirateClan(ship): the player's clan id, or 1/0 for whether another
  // ship is owned by the pirate clan.
  registry.add("ShipInPirateClan", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipInPirateClan");
    record_call(state, "ShipInPirateClan");
    const std::uint32_t handle = arg_dword(av[1]);
    if (handle == state.player_ship) {
      av[0] = Value::from_dword(state.pirate_clan_real ? 1u : 0u);
      return;
    }
    const ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_dword(
        ship != nullptr && ship->owner == k_owner_pirate ? 1u : 0u);
  });

  // SF_ShipInFear(ship): TNormalShip.InFear, 0 for a nil ship.
  registry.add("ShipInFear", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipInFear");
    record_call(state, "ShipInFear");
    const ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_int(ship != nullptr && ship->in_fear ? 1 : 0);
  });

  // SF_DeleteTags(text): RemoveTextTagsW, dropping complete <...> tokens.
  registry.add("DeleteTags", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "DeleteTags");
    record_call(state, "DeleteTags");
    av[0] = Value::from_string(core::remove_text_tags(arg_text(av[1])));
  });

  // D35 galaxy/planet queries and simple flags.  FindPlanet filters a star's
  // planets by owner and picks one by fraction; ControlledSystems counts the
  // stars a faction holds; NoLanding and NoJump read and write landing/jump
  // blocks; HullType and ShipPilotRace read and write the hull type and race.

  // SF_FindPlanet(star, filters[, min%, max%]): the planets whose owner no
  // "NotX" token excludes, then one picked by the fraction window through
  // TStar.RandomState.
  registry.add("FindPlanet", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "FindPlanet");
    record_call(state, "FindPlanet");
    av[0] = Value::from_dword(0);
    StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    const std::string filters = arg_text(av[2]);
    const double min_fraction =
        argument_count(av) > 2 ? av[3].as_float() / 100.0 : 0.0;
    const double max_fraction =
        argument_count(av) > 3 ? av[4].as_float() / 100.0 : 1.0;
    const int filter_count = core::count_delimited_parts(filters, ",");
    std::vector<std::uint32_t> matches;
    for (const std::uint32_t handle : star_planet_handles(state, *star)) {
      const PlanetInfo* planet = state.PlanetFor(handle);
      if (planet == nullptr) {
        continue;
      }
      bool excluded = false;
      for (int j = 0; j < filter_count; ++j) {
        const std::string filter =
            core::extract_delimited_part(filters, j, ",");
        const std::uint32_t owner = planet->owner;
        if ((filter == "NotMaloc" && owner == k_owner_maloc) ||
            (filter == "NotPeleng" && owner == k_owner_peleng) ||
            (filter == "NotPeople" && owner == k_owner_human) ||
            (filter == "NotFei" && owner == k_owner_feyan) ||
            (filter == "NotGaal" && owner == k_owner_gaal) ||
            (filter == "NotKling" && owner == k_owner_dominator) ||
            (filter == "NotPirateClan" && owner == k_owner_pirate) ||
            (filter == "NotNone" && owner == k_owner_uninhabited)) {
          excluded = true;
          break;
        }
      }
      if (!excluded) {
        matches.push_back(handle);
      }
    }
    if (matches.empty()) {
      return;
    }
    const double span = static_cast<double>(matches.size()) - 1.0;
    int index = delphi_round(span * min_fraction);
    const int last = delphi_round(span * max_fraction);
    index += next_random_int_range(0, last - index, star->random_state);
    if (index < 0) {
      index = 0;
    }
    if (index >= static_cast<int>(matches.size())) {
      index = static_cast<int>(matches.size()) - 1;
    }
    av[0] = Value::from_dword(matches[static_cast<std::size_t>(index)]);
  });

  // SF_ControlledSystems(faction): the stars a faction holds, skipping any with a
  // custom faction.
  registry.add("ControlledSystems", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ControlledSystems");
    record_call(state, "ControlledSystems");
    const int faction = arg_int(av[1]);
    int count = 0;
    for (const StarInfo& star : state.stars) {
      if (star.custom_faction.empty() && star.control_faction == faction) {
        ++count;
      }
    }
    av[0] = Value::from_int(count);
  });

  // SF_NoLanding(planet|ruins[, flag]): the NoLanding block on a planet or ruins.
  registry.add("NoLanding", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "NoLanding");
    record_call(state, "NoLanding");
    av[0] = Value::from_int(0);
    const std::uint32_t handle = arg_dword(av[1]);
    bool* flag = nullptr;
    if (PlanetInfo* planet = state.PlanetFor(handle)) {
      flag = &planet->no_landing;
    } else if (ShipInfo* ship = state.ShipFor(handle);
               ship != nullptr && ship->is_ruins) {
      flag = &ship->no_landing;
    }
    if (flag == nullptr) {
      return;
    }
    av[0] = Value::from_int(*flag ? 1 : 0);
    if (argument_count(av) > 1) {
      *flag = arg_int(av[2]) != 0;
    }
  });

  // SF_NoJump([flag]): GetPlayer.NoJump.
  registry.add("NoJump", [&state](BuiltinArgumentList& av) {
    record_call(state, "NoJump");
    av[0] = Value::from_int(state.no_jump ? 1 : 0);
    if (argument_count(av) > 0) {
      state.no_jump = arg_int(av[1]) != 0;
    }
  });

  // SF_HullType(ship|hull[, type]): THull.HullType, through the ship's hull when
  // given a ship.
  registry.add("HullType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "HullType");
    record_call(state, "HullType");
    av[0] = Value::from_int(0);
    const std::uint32_t handle = arg_dword(av[1]);
    ScriptItemObject* hull = nullptr;
    if (const ShipInfo* ship = state.ShipFor(handle)) {
      hull = state.ItemObjectFor(ship->equipped_hull);
    } else if (ScriptItemObject* item = resolve_item(state, av[1]);
               item != nullptr &&
               static_cast<std::int32_t>(item->item_type) == k_item_type_hull) {
      hull = item;
    }
    if (hull == nullptr || hull->freed) {
      return;
    }
    av[0] = Value::from_int(hull->hull_type);
    if (argument_count(av) > 1) {
      hull->hull_type = arg_int(av[2]);
    }
  });

  // SF_CapitalShipStats(hull[, value[, energy_max]]): reads THull.CapitalShip
  // and the setter of the second form, which also flips InterceptorsEnabled and
  // sizes EnergyMax (1000 when the caller passes none), clamping Energy to it;
  // capital ship 0 clears interceptors and zeroes both energy fields
  // (source/script/aScriptFun.pas:12811).
  registry.add("CapitalShipStats", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CapitalShipStats");
    record_call(state, "CapitalShipStats");
    av[0] = Value::from_int(0);
    const std::uint32_t handle = arg_dword(av[1]);
    ScriptItemObject* hull = nullptr;
    if (const ShipInfo* ship = state.ShipFor(handle)) {
      hull = state.ItemObjectFor(ship->equipped_hull);
    } else if (ScriptItemObject* item = resolve_item(state, av[1])) {
      hull = item;
    }
    if (hull == nullptr || hull->freed) {
      return;
    }
    av[0] = Value::from_int(hull->capital_ship);
    if (argument_count(av) <= 1) {
      return;
    }
    hull->capital_ship = arg_int(av[2]);
    if (hull->capital_ship == 1) {
      hull->interceptors_enabled = true;
      hull->energy_max = argument_count(av) > 2 ? arg_int(av[3]) : 1000;
      hull->energy = std::min(hull->energy, hull->energy_max);
    } else {
      hull->interceptors_enabled = false;
      hull->energy_max = 0;
      hull->energy = 0;
    }
  });

  // SF_ShipPilotRace(ship[, race]): TShip.PilotRace, -1 for a nil ship.
  // D59: the ship stat getters of aScriptFun.pas.  The port models the same
  // values the original reads off the hull and the equipment.
  registry.add("ShipArmor", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipArmor");
    record_call(state, "ShipArmor");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    int armor = 0;
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* item = state.ItemObjectFor(owned);
      if (item == nullptr || item->freed ||
          item->item_type != static_cast<std::uint32_t>(k_item_type_hull)) {
        continue;
      }
      armor = item->armor;
    }
    av[0] = Value::from_int(armor);
  });

  registry.add("ShipProtectability", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipProtectability");
    record_call(state, "ShipProtectability");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_int(
        delphi_round((1.0 - ship->defense_damage_factor) * 100.0));
  });

  registry.add("ShipSlots", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipSlots");
    record_call(state, "ShipSlots");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    // The original counts the slots of the five kinds the scripts ask for:
    // 1 weapon, 2 artefact, 3 radar, 4 scaner, 5 repair robot
    // (source/script/aScriptFun.pas:SF_ShipSlots).
    static constexpr std::size_t k_slot_kinds[] = {7, 8, 2, 3, 4};
    const int kind = arg_int(av[2]);
    if (kind >= 1 && kind <= 5) {
      av[0] = Value::from_int(
          ship->slot_counts[k_slot_kinds[kind - 1]]);
    }
  });

  registry.add("ShipTechLevelKnowledge", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipTechLevelKnowledge");
    record_call(state, "ShipTechLevelKnowledge");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_int(ship->tech_knowledge);
    if (argument_count(av) > 1) {
      ship->tech_knowledge = arg_int(av[2]);
    }
  });

  registry.add("ShipRadarRange", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipRadarRange");
    record_call(state, "ShipRadarRange");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    int range = 0;
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* item = state.ItemObjectFor(owned);
      if (item == nullptr || item->freed || !item->equipped_flag ||
          item->item_type != static_cast<std::uint32_t>(k_item_type_radar)) {
        continue;
      }
      range = item->radar_range;
    }
    av[0] = Value::from_int(range);
  });

  registry.add("ShipScanerPower", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipScanerPower");
    record_call(state, "ShipScanerPower");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    int power = 0;
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* item = state.ItemObjectFor(owned);
      if (item == nullptr || item->freed || !item->equipped_flag ||
          item->item_type != static_cast<std::uint32_t>(k_item_type_scaner)) {
        continue;
      }
      power = item->scan_power;
    }
    av[0] = Value::from_int(power);
  });

  registry.add("ShipHookPower", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipHookPower");
    record_call(state, "ShipHookPower");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* item = state.ItemObjectFor(owned);
      if (item == nullptr || item->freed || !item->equipped_flag ||
          item->item_type != static_cast<std::uint32_t>(k_item_type_cargo_hook) ||
          !equipment_usable(*item)) {
        continue;
      }
      av[0] = Value::from_int(item->pickup_power);
      return;
    }
  });

  registry.add("ShipHookRange", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipHookRange");
    record_call(state, "ShipHookRange");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* item = state.ItemObjectFor(owned);
      if (item == nullptr || item->freed || !item->equipped_flag ||
          item->item_type != static_cast<std::uint32_t>(k_item_type_cargo_hook) ||
          !equipment_usable(*item)) {
        continue;
      }
      av[0] = Value::from_int(item->hook_range);
      return;
    }
  });

  registry.add("ShipSubType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipSubType");
    record_call(state, "ShipSubType");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    switch (ship->type_id) {
      case static_cast<std::uint32_t>(k_ship_type_kling):
        av[0] = Value::from_int(ship->kling_kind);
        break;
      case static_cast<std::uint32_t>(k_ship_type_transport):
        av[0] = Value::from_int(ship->transport_type);
        break;
      case static_cast<std::uint32_t>(k_ship_type_warrior):
        av[0] = Value::from_int(ship->warrior_type);
        break;
      case static_cast<std::uint32_t>(k_ship_type_pirate):
        av[0] = Value::from_int(ship->pirate_type);
        break;
      case static_cast<std::uint32_t>(k_ship_type_ranger):
        av[0] = Value::from_int(ship->preferred_career);
        break;
      default:
        break;
    }
  });

  registry.add("IsPlayer", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "IsPlayer");
    record_call(state, "IsPlayer");
    const ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_int(
        ship != nullptr && ship->handle == state.player_ship ? 1 : 0);
  });

  // D59: the star and planet getters of aScriptFun.pas.  The port models the
  // same values the original reads off the star system.
  registry.add("StarName", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "StarName");
    record_call(state, "StarName");
    av[0] = Value::from_string("");
    const StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    av[0] = Value::from_string(ToUtf8(star->name));
  });

  registry.add("StarItems", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "StarItems");
    record_call(state, "StarItems");
    av[0] = Value::from_dword(0);
    const StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    if (argument_count(av) == 1) {
      av[0] = Value::from_int(static_cast<int>(star->items.size()));
      return;
    }
    const int index = arg_int(av[2]);
    if (index >= 0 && static_cast<std::size_t>(index) < star->items.size()) {
      av[0] = Value::from_dword(star->items[static_cast<std::size_t>(index)]);
    }
  });

  registry.add("StarAsteroids", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "StarAsteroids");
    record_call(state, "StarAsteroids");
    av[0] = Value::from_int(0);
    const StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    av[0] = Value::from_int(static_cast<int>(star->asteroids.size()));
  });

  registry.add("StarSeries", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "StarSeries");
    record_call(state, "StarSeries");
    av[0] = Value::from_int(0);
    const StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    av[0] = Value::from_int(star->dominator_series);
  });

  registry.add("PlanetName", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "PlanetName");
    record_call(state, "PlanetName");
    av[0] = Value::from_string("");
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_string(ToUtf8(planet->name));
  });

  registry.add("PlanetPopulation", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetPopulation");
    record_call(state, "PlanetPopulation");
    av[0] = Value::from_int(0);
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_int(planet->population);
    if (argument_count(av) > 1) {
      planet->population = arg_int(av[2]);
    }
  });

  registry.add("PlanetSize", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetSize");
    record_call(state, "PlanetSize");
    av[0] = Value::from_int(0);
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_int(planet->radius);
  });

  registry.add("PlanetOrbitRadius", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetOrbitRadius");
    record_call(state, "PlanetOrbitRadius");
    av[0] = Value::from_float(0.0);
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_float(planet->orbit_radius);
  });

  registry.add("PlanetOrbitalVelocity", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetOrbitalVelocity");
    record_call(state, "PlanetOrbitalVelocity");
    av[0] = Value::from_float(0.0);
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_float(planet->orbital_velocity);
  });

  registry.add("PlanetGov", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetGov");
    record_call(state, "PlanetGov");
    av[0] = Value::from_dword(0);
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_dword(planet->government);
  });

  // D59: the hull series of a ship (THull.Series) and the ship that carries a
  // given hull (aScriptFun.pas:SF_HullSeries, SF_ShipFind).
  registry.add("HullSeries", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "HullSeries");
    record_call(state, "HullSeries");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* item = state.ItemObjectFor(owned);
      if (item == nullptr || item->freed ||
          item->item_type != static_cast<std::uint32_t>(k_item_type_hull)) {
        continue;
      }
      av[0] = Value::from_int(item->hull_series);
    }
  });

  // D59: the item getters and the award counters of aScriptFun.pas.
  registry.add("ItemName", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemName");
    record_call(state, "ItemName");
    av[0] = Value::from_string("");
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    av[0] = Value::from_string(ToUtf8(item->name));
  });

  registry.add("ItemType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemType");
    record_call(state, "ItemType");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    av[0] = Value::from_int(static_cast<int>(item->item_type));
  });

  registry.add("ItemCount", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "ItemCount");
    record_call(state, "ItemCount");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const std::int32_t kind = arg_int(av[2]);
    int count = 0;
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* item = state.ItemObjectFor(owned);
      if (item == nullptr || item->freed ||
          static_cast<std::int32_t>(item->item_type) != kind) {
        continue;
      }
      count += item->quantity > 0 ? item->quantity : 1;
    }
    av[0] = Value::from_int(count);
  });

  registry.add("ItemDurability", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemDurability");
    record_call(state, "ItemDurability");
    av[0] = Value::from_int(100);
    ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    av[0] = Value::from_int(item->durability);
    if (argument_count(av) > 1) {
      item->durability = arg_int(av[2]);
    }
  });

  registry.add("ItemLevel", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemLevel");
    record_call(state, "ItemLevel");
    av[0] = Value::from_int(0);
    ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    av[0] = Value::from_int(item->level);
    if (argument_count(av) > 1) {
      item->level = arg_int(av[2]);
    }
  });

  registry.add("GiveReward", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "GiveReward");
    record_call(state, "GiveReward");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const int kind = arg_int(av[3]);
    if (kind < 0 || kind > 5) {
      return;
    }
    const int award = arg_int(av[4]);
    ship->reward_counts[static_cast<std::size_t>(kind)] += award;
    av[0] = Value::from_int(award);
  });

  registry.add("CountReward", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CountReward");
    record_call(state, "CountReward");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    if (argument_count(av) == 1) {
      int total = 0;
      for (const std::int32_t count : ship->reward_counts) {
        total += count;
      }
      av[0] = Value::from_int(total);
      return;
    }
    const int kind = arg_int(av[2]);
    if (kind >= 0 && kind <= 5) {
      av[0] = Value::from_int(ship->reward_counts[static_cast<std::size_t>(kind)]);
    }
  });

  // D59: the ship placement and state getters of aScriptFun.pas.
  registry.add("ShipJump", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipJump");
    record_call(state, "ShipJump");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_int(ship->jump_range);
  });

  registry.add("ShipFreeExp", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipFreeExp");
    record_call(state, "ShipFreeExp");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_int(ship->free_experience);
    if (argument_count(av) > 1) {
      ship->free_experience = arg_int(av[2]);
    }
  });

  registry.add("ShipAngle", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipAngle");
    record_call(state, "ShipAngle");
    av[0] = Value::from_float(0.0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_float(ship->movement_direction);
    if (argument_count(av) > 1) {
      ship->movement_direction = av[2].as_float();
    }
  });

  registry.add("ShipInPlanet", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "ShipInPlanet");
    record_call(state, "ShipInPlanet");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    const PlanetInfo* planet = resolve_planet(state, av[2]);
    if (ship == nullptr || planet == nullptr) {
      return;
    }
    av[0] = Value::from_int(
        ship->planet == static_cast<std::int32_t>(planet->handle) ? 1 : 0);
  });

  registry.add("ShipInSpace", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipInSpace");
    record_call(state, "ShipInSpace");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_int(ship->in_space ? 1 : 0);
  });

  registry.add("ShipDestination", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipDestination");
    record_call(state, "ShipDestination");
    av[0] = Value::from_dword(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    if (ship->planet >= 0) {
      av[0] = Value::from_dword(
          static_cast<std::uint32_t>(ship->planet));
      return;
    }
    if (ship->star >= 0) {
      av[0] = Value::from_dword(
          static_cast<std::uint32_t>(ship->star));
    }
  });

  registry.add("ShipWeapon", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "ShipWeapon");
    record_call(state, "ShipWeapon");
    av[0] = Value::from_dword(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const int index = arg_int(av[2]);
    if (index <= 0) {
      return;
    }
    int found = 0;
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* item = state.ItemObjectFor(owned);
      if (item == nullptr || item->freed || !item->equipped_flag) {
        continue;
      }
      if (item->item_type < static_cast<std::uint32_t>(k_item_type_weapon_first) ||
          item->item_type > static_cast<std::uint32_t>(k_item_type_custom_weapon)) {
        continue;
      }
      if (++found == index) {
        av[0] = Value::from_dword(item->handle);
        return;
      }
    }
  });

  registry.add("ShipFind", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipFind");
    record_call(state, "ShipFind");
    av[0] = Value::from_dword(0);
    const std::uint32_t kind = arg_dword(av[1]);
    for (const ShipInfo& ship : state.ships) {
      if (ship.type_id == kind) {
        av[0] = Value::from_dword(ship.handle);
        return;
      }
    }
  });

  // D59: the planet research and loot getters of aScriptFun.pas.
  registry.add("PlanetInventionLevel", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlanetInventionLevel");
    record_call(state, "PlanetInventionLevel");
    av[0] = Value::from_int(0);
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    const int track = arg_int(av[2]);
    if (track >= 0 && track < 20) {
      av[0] = Value::from_int(
          planet->invention_levels[static_cast<std::size_t>(track)]);
    }
  });

  registry.add("PlanetCurInvention", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetCurInvention");
    record_call(state, "PlanetCurInvention");
    av[0] = Value::from_int(0);
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_int(planet->current_invention);
    if (argument_count(av) > 1) {
      planet->current_invention = arg_int(av[2]);
    }
  });

  registry.add("PlanetItems", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetItems");
    record_call(state, "PlanetItems");
    av[0] = Value::from_dword(0);
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    if (argument_count(av) == 1) {
      av[0] = Value::from_int(static_cast<int>(planet->surface_items.size()));
      return;
    }
    const int index = arg_int(av[2]);
    if (index >= 0 &&
        static_cast<std::size_t>(index) < planet->surface_items.size()) {
      av[0] = Value::from_dword(
          planet->surface_items[static_cast<std::size_t>(index)]);
    }
  });

  registry.add("PlanetNews", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlanetNews");
    // The galaxy news list is not modelled yet, so the count stays zero.
    av[0] = Value::from_int(0);
  });

  // D59: the galaxy level getters of aScriptFun.pas.
  registry.add("ConName", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ConName");
    record_call(state, "ConName");
    av[0] = Value::from_string("");
    const std::uint32_t handle = arg_dword(av[1]);
    for (const ConstellationInfo& constellation : state.constellations) {
      if (constellation.handle == handle) {
        av[0] = Value::from_string(ToUtf8(constellation.name));
        return;
      }
    }
  });

  registry.add("GalaxyRangers", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GalaxyRangers");
    // The ranger roster is the list of the player's ships of type stRanger;
    // the port keeps the player ship only.
    int rangers = 0;
    for (const ShipInfo& ship : state.ships) {
      if (ship.type_id == static_cast<std::uint32_t>(k_ship_type_ranger)) {
        ++rangers;
      }
    }
    av[0] = Value::from_int(rangers);
  });

  registry.add("GalaxyDominatorResearchPercent", [&state](BuiltinArgumentList& av) {
    record_call(state, "GalaxyDominatorResearchPercent");
    av[0] = Value::from_float(0.0);
    if (argument_count(av) == 0) {
      // The original averages the progress of the three dominator series.
      double total = 0.0;
      for (const auto& research : state.dominator_research) {
        total += research.progress;
      }
      av[0] = Value::from_float(total / 3.0);
      return;
    }
    const int series = arg_int(av[1]);
    if (series < 0 || series > 2) {
      return;
    }
    auto& research = state.dominator_research[static_cast<std::size_t>(series)];
    av[0] = Value::from_float(research.progress);
    if (argument_count(av) > 1) {
      research.progress = av[2].as_float();
    }
  });

  registry.add("GalaxyDominatorResearchMaterial", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "GalaxyDominatorResearchMaterial");
    record_call(state, "GalaxyDominatorResearchMaterial");
    av[0] = Value::from_int(0);
    const int series = arg_int(av[1]);
    if (series < 0 || series > 2) {
      return;
    }
    auto& research = state.dominator_research[static_cast<std::size_t>(series)];
    av[0] = Value::from_int(research.material);
    if (argument_count(av) > 1) {
      research.material = arg_int(av[2]);
    }
  });

  // D59: the weapon and extra-special getters of aScriptFun.pas.
  registry.add("WeaponAmmunition", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "WeaponAmmunition");
    record_call(state, "WeaponAmmunition");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    av[0] = Value::from_int(item->ammo);
  });

  registry.add("WeaponMaxAmmunition", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "WeaponMaxAmmunition");
    record_call(state, "WeaponMaxAmmunition");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    av[0] = Value::from_int(item->ammo_capacity);
  });

  registry.add("WeaponTarget", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "WeaponTarget");
    record_call(state, "WeaponTarget");
    av[0] = Value::from_dword(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    av[0] = Value::from_dword(item->weapon_target);
  });

  registry.add("ItemExtraSpecials", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemExtraSpecials");
    record_call(state, "ItemExtraSpecials");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    if (argument_count(av) == 1) {
      av[0] = Value::from_int(static_cast<int>(item->extra_specials.size()));
      return;
    }
    const int index = arg_int(av[2]);
    if (index >= 0 &&
        static_cast<std::size_t>(index) < item->extra_specials.size()) {
      av[0] = Value::from_int(
          item->extra_specials[static_cast<std::size_t>(index)].count);
    }
  });

  registry.add("ItemExtraSpecialsCountByType",
               [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ItemExtraSpecialsCountByType");
    record_call(state, "ItemExtraSpecialsCountByType");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    const std::int32_t module = arg_int(av[2]) + 1;
    int count = 0;
    for (const auto& special : item->extra_specials) {
      if (special.module_index_plus_one == module) {
        count += special.count;
      }
    }
    av[0] = Value::from_int(count);
  });

  registry.add("ItemExtraSpecialsAddByType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ItemExtraSpecialsAddByType");
    record_call(state, "ItemExtraSpecialsAddByType");
    av[0] = Value::from_int(0);
    ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    const std::int32_t module = arg_int(av[2]) + 1;
    const int count = argument_count(av) > 2 ? arg_int(av[3]) : 1;
    for (auto& special : item->extra_specials) {
      if (special.module_index_plus_one == module) {
        special.count += count;
        av[0] = Value::from_int(special.count);
        return;
      }
    }
    item->extra_specials.push_back({module, count});
    av[0] = Value::from_int(count);
  });

  registry.add("ItemExtraSpecialsDeleteByType",
               [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ItemExtraSpecialsDeleteByType");
    record_call(state, "ItemExtraSpecialsDeleteByType");
    av[0] = Value::from_int(0);
    ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    const std::int32_t module = arg_int(av[2]) + 1;
    const int count = argument_count(av) > 2 ? arg_int(av[3]) : 1;
    int removed = 0;
    for (auto& special : item->extra_specials) {
      if (special.module_index_plus_one != module) {
        continue;
      }
      const int take = std::min(special.count, count);
      special.count -= take;
      removed += take;
      break;
    }
    item->extra_specials.erase(
        std::remove_if(item->extra_specials.begin(), item->extra_specials.end(),
                       [](const ScriptItemObject::ExtraSpecial& special) {
                         return special.count <= 0;
                       }),
        item->extra_specials.end());
    av[0] = Value::from_int(removed);
  });

  // D59: the combat and equipment getters of aScriptFun.pas.
  registry.add("Hitpoints", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "Hitpoints");
    record_call(state, "Hitpoints");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    int points = 0;
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* item = state.ItemObjectFor(owned);
      if (item == nullptr || item->freed ||
          item->item_type != static_cast<std::uint32_t>(k_item_type_hull)) {
        continue;
      }
      points = item->hull_points;
    }
    av[0] = Value::from_int(points);
  });

  registry.add("ShipDroidRepair", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipDroidRepair");
    record_call(state, "ShipDroidRepair");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* item = state.ItemObjectFor(owned);
      if (item == nullptr || item->freed || !item->equipped_flag ||
          item->item_type != static_cast<std::uint32_t>(k_item_type_repair_robot) ||
          !equipment_usable(*item)) {
        continue;
      }
      av[0] = Value::from_int(item->repair_points);
      return;
    }
  });

  registry.add("ShipCanUseEq", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "ShipCanUseEq");
    record_call(state, "ShipCanUseEq");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[2]);
    if (item == nullptr || item->freed) {
      return;
    }
    av[0] = Value::from_int(equipment_usable(*item) ? 1 : 0);
  });

  registry.add("ShipCanRepairEq", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "ShipCanRepairEq");
    record_call(state, "ShipCanRepairEq");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    const ScriptItemObject* item = resolve_item(state, av[2]);
    if (ship == nullptr || item == nullptr || item->freed) {
      return;
    }
    // The original asks the repair robot whether it can fix the item; the
    // port answers true when the ship carries a working repair robot.
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* robot = state.ItemObjectFor(owned);
      if (robot == nullptr || robot->freed || !robot->equipped_flag ||
          robot->item_type !=
              static_cast<std::uint32_t>(k_item_type_repair_robot) ||
          !equipment_usable(*robot)) {
        continue;
      }
      av[0] = Value::from_int(1);
      return;
    }
  });

  registry.add("ShipEqInSlot", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "ShipEqInSlot");
    record_call(state, "ShipEqInSlot");
    av[0] = Value::from_dword(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const std::int32_t type = arg_int(av[2]);
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* item = state.ItemObjectFor(owned);
      if (item == nullptr || item->freed || !item->equipped_flag) {
        continue;
      }
      if (static_cast<std::int32_t>(item->item_type) != type) {
        continue;
      }
      av[0] = Value::from_dword(item->handle);
      return;
    }
  });

  registry.add("ShipCntWeapon", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipCntWeapon");
    record_call(state, "ShipCntWeapon");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    int count = 0;
    for (const std::uint32_t owned : ship->inventory) {
      const ScriptItemObject* item = state.ItemObjectFor(owned);
      if (item == nullptr || item->freed || !item->equipped_flag) {
        continue;
      }
      if (item->item_type < static_cast<std::uint32_t>(k_item_type_weapon_first) ||
          item->item_type > static_cast<std::uint32_t>(k_item_type_custom_weapon)) {
        continue;
      }
      ++count;
    }
    av[0] = Value::from_int(count);
  });

  // D59: the trade and relation getters of aScriptFun.pas.
  registry.add("GoodsBuyPrice", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GoodsBuyPrice");
    record_call(state, "GoodsBuyPrice");
    av[0] = Value::from_int(0);
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    const int kind = arg_int(av[2]);
    if (kind >= 0 && static_cast<std::size_t>(kind) < planet->goods.size()) {
      av[0] = Value::from_int(
          planet->goods[static_cast<std::size_t>(kind)].purchase_price);
    }
  });

  registry.add("GoodsSellPrice", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GoodsSellPrice");
    record_call(state, "GoodsSellPrice");
    av[0] = Value::from_int(0);
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    const int kind = arg_int(av[2]);
    if (kind >= 0 && static_cast<std::size_t>(kind) < planet->goods.size()) {
      av[0] = Value::from_int(
          planet->goods[static_cast<std::size_t>(kind)].base_sale_price);
    }
  });

  registry.add("RelationToShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "RelationToShip");
    record_call(state, "RelationToShip");
    av[0] = Value::from_int(0);
    PlanetInfo* planet = resolve_planet(state, av[1]);
    const ShipInfo* ship = resolve_ship(state, av[2]);
    if (planet == nullptr || ship == nullptr) {
      return;
    }
    if (planet->owner == k_owner_uninhabited) {
      av[0] = Value::from_int(100);
      return;
    }
    if (ship->type_id != static_cast<std::uint32_t>(k_ship_type_ranger)) {
      return;
    }
    if (planet->ranger_relations.size() <= ship->handle) {
      planet->ranger_relations.resize(static_cast<std::size_t>(ship->handle) + 1,
                                      0);
    }
    av[0] = Value::from_int(planet->ranger_relations[ship->handle]);
  });

  registry.add("SetRelationPlanet", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 3, "SetRelationPlanet");
    record_call(state, "SetRelationPlanet");
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    const std::uint32_t ranger = arg_dword(av[2]);
    const int relation = arg_int(av[3]);
    if (planet->ranger_relations.size() <= ranger) {
      planet->ranger_relations.resize(static_cast<std::size_t>(ranger) + 1, 0);
    }
    planet->ranger_relations[ranger] = relation;
  });

  // D59: the player state builtins of aScriptFun.pas.
  registry.add("PlayerDebt", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerDebt");
    av[0] = Value::from_int(state.debt_amount);
    if (argument_count(av) > 0) {
      state.debt_amount = arg_int(av[1]);
    }
  });

  registry.add("PlayerDebtCnt", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerDebtCnt");
    av[0] = Value::from_int(state.debt_default_count);
    if (argument_count(av) > 0) {
      state.debt_default_count = arg_int(av[1]);
    }
  });

  registry.add("PlayerDeposit", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerDeposit");
    av[0] = Value::from_int(state.deposit_amount);
    if (argument_count(av) > 0) {
      state.deposit_amount = arg_int(av[1]);
    }
  });

  registry.add("PlayerDepositDay", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerDepositDay");
    av[0] = Value::from_int(state.deposit_day_count);
    if (argument_count(av) > 0) {
      state.deposit_day_count = arg_int(av[1]);
    }
  });

  registry.add("PlayerDepositPercent", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerDepositPercent");
    av[0] = Value::from_int(delphi_round(state.deposit_interest_rate * 100.0));
    if (argument_count(av) > 0) {
      state.deposit_interest_rate = arg_int(av[1]) * 0.01;
    }
  });

  registry.add("PlayerImmunity", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerImmunity");
    av[0] = Value::from_int(state.disease_immunity);
    if (argument_count(av) > 0) {
      state.disease_immunity = arg_int(av[1]);
    }
  });

  registry.add("PlayerPlanetaryBattlesCompleted",
               [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerPlanetaryBattlesCompleted");
    av[0] = Value::from_int(state.planet_battles);
  });

  registry.add("PlayerChameleonCharges", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlayerChameleonCharges");
    record_call(state, "PlayerChameleonCharges");
    av[0] = Value::from_int(0);
    const int series = arg_int(av[1]);
    if (series < 0 || series > 2) {
      return;
    }
    av[0] = Value::from_int(state.chameleon_charges[static_cast<std::size_t>(series)]);
    if (argument_count(av) > 1) {
      state.chameleon_charges[static_cast<std::size_t>(series)] = arg_int(av[2]);
    }
  });

  // D59: the storage and script data builtins of aScriptFun.pas.
  registry.add("StorageItems", [&state](BuiltinArgumentList& av) {
    record_call(state, "StorageItems");
    if (argument_count(av) == 0) {
      av[0] = Value::from_int(static_cast<int>(state.storage.size()));
      return;
    }
    av[0] = Value::from_dword(0);
    const int index = arg_int(av[1]);
    if (index >= 0 &&
        static_cast<std::size_t>(index) < state.storage.size()) {
      av[0] = Value::from_dword(
          state.storage[static_cast<std::size_t>(index)].item);
    }
  });

  registry.add("StorageItemLocation", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "StorageItemLocation");
    record_call(state, "StorageItemLocation");
    av[0] = Value::from_dword(0);
    const int index = arg_int(av[1]);
    if (index >= 0 &&
        static_cast<std::size_t>(index) < state.storage.size()) {
      av[0] = Value::from_dword(
          state.storage[static_cast<std::size_t>(index)].location);
    }
  });

  registry.add("GetData", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GetData");
    av[0] = Value::from_int(0);
    // The original reads the data slot of the current script ship; the port
    // keeps the slots on the player ship.
    const int index = argument_count(av) >= 2 ? arg_int(av[2]) : 0;
    if (index >= 0 && index < 4) {
      av[0] = Value::from_int(state.ship_data[static_cast<std::size_t>(index)]);
    }
  });

  registry.add("SetData", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "SetData");
    av[0] = Value::from_int(0);
    // The original reads SetData(value, index, ship): the value comes first
    // (source/script/aScriptFun.pas:60CB30).
    const int index = argument_count(av) >= 2 ? arg_int(av[2]) : 0;
    if (index >= 0 && index < 4 && argument_count(av) >= 1) {
      state.ship_data[static_cast<std::size_t>(index)] = arg_int(av[1]);
    }
  });

  // D59: the equipment getters of aScriptFun.pas.
  registry.add("EqCustomFaction", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "EqCustomFaction");
    record_call(state, "EqCustomFaction");
    av[0] = Value::from_string("");
    ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    av[0] = Value::from_string(item->custom_faction);
    if (argument_count(av) > 1) {
      item->custom_faction = arg_text(av[2]);
    }
  });

  registry.add("EqModule", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "EqModule");
    record_call(state, "EqModule");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    av[0] = Value::from_int(item->special_module_index);
  });

  registry.add("EqSpecial", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "EqSpecial");
    record_call(state, "EqSpecial");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    av[0] = Value::from_int(item->micro_module_index);
  });

  registry.add("EnginePower", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "EnginePower");
    record_call(state, "EnginePower");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed ||
        item->item_type != static_cast<std::uint32_t>(k_item_type_engine)) {
      return;
    }
    av[0] = Value::from_int(item->engine_speed);
  });

  registry.add("ContainerFuel", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ContainerFuel");
    record_call(state, "ContainerFuel");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed ||
        item->item_type != static_cast<std::uint32_t>(k_item_type_fuel_tanks)) {
      return;
    }
    av[0] = Value::from_int(item->capacity);
  });

  registry.add("ItemCanBeBroken", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemCanBeBroken");
    record_call(state, "ItemCanBeBroken");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    // The original asks the item kind; only the equipment kinds break.
    const bool equipment =
        item->item_type >= static_cast<std::uint32_t>(k_item_type_equipment_first) &&
        item->item_type <= static_cast<std::uint32_t>(k_item_type_custom_weapon);
    av[0] = Value::from_int(equipment ? 1 : 0);
  });

  registry.add("ItemCharge", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemCharge");
    record_call(state, "ItemCharge");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || item->freed) {
      return;
    }
    av[0] = Value::from_int(item->quantity);
  });

  // D59: the journal, news and run-counter builtins of aScriptFun.pas.
  registry.add("AddJournalRecord", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "AddJournalRecord");
    record_call(state, "AddJournalRecord");
    state.journal_records.push_back(ToUtf16(arg_text(av[1])));
  });

  registry.add("NewsAdd", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "NewsAdd");
    record_call(state, "NewsAdd");
    state.planet_news.push_back(ToUtf16(arg_text(av[1])));
  });

  registry.add("GRun", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GRun");
    ++state.script_run_count;
  });

  registry.add("GCntRun", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GCntRun");
    av[0] = Value::from_int(state.script_run_count);
  });

  registry.add("GAllCntRun", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GAllCntRun");
    av[0] = Value::from_int(state.script_run_all_count);
  });

  registry.add("GLastTurnRun", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GLastTurnRun");
    av[0] = Value::from_int(state.script_last_turn_run);
  });

  registry.add("IsScriptActive", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "IsScriptActive");
    record_call(state, "IsScriptActive");
    // The port has no script template registry, so no template is active.
    av[0] = Value::from_int(0);
  });

  // D59: the named awards, the program counters and the satellite count.
  registry.add("GiveRewardByNom", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GiveRewardByNom");
    record_call(state, "GiveRewardByNom");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    ship->award_ids.push_back(arg_int(av[2]));
  });

  registry.add("CountRewardByNom", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CountRewardByNom");
    record_call(state, "CountRewardByNom");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const int award = arg_int(av[2]);
    int count = 0;
    for (const std::int32_t id : ship->award_ids) {
      if (id == award) {
        ++count;
      }
    }
    av[0] = Value::from_int(count);
  });

  registry.add("DeleteRewardByNom", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "DeleteRewardByNom");
    record_call(state, "DeleteRewardByNom");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const int award = arg_int(av[2]);
    const int count = argument_count(av) > 2 ? arg_int(av[3]) : 1;
    int removed = 0;
    for (auto entry = ship->award_ids.begin(); entry != ship->award_ids.end() &&
                                                removed < count;) {
      if (*entry == award) {
        entry = ship->award_ids.erase(entry);
        ++removed;
      } else {
        ++entry;
      }
    }
    av[0] = Value::from_int(removed);
  });

  registry.add("GetProgramm", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "GetProgramm");
    record_call(state, "GetProgramm");
    av[0] = Value::from_int(0);
    const int program = arg_int(av[1]);
    if (program >= 0 && program < 6) {
      av[0] = Value::from_int(state.program_counts[static_cast<std::size_t>(program)]);
    }
  });

  registry.add("ExistingZonds", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ExistingZonds");
    av[0] = Value::from_int(state.existing_satellites);
  });

  // D59: the star geometry and object helpers of aScriptFun.pas.
  registry.add("StarAngleBetween", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 5, "StarAngleBetween");
    record_call(state, "StarAngleBetween");
    av[0] = Value::from_float(0.0);
    const StarInfo* first = resolve_star(state, av[1]);
    const StarInfo* center = resolve_star(state, av[2]);
    const StarInfo* second = resolve_star(state, av[3]);
    if (first == nullptr || center == nullptr || second == nullptr) {
      return;
    }
    const double ax = static_cast<double>(first->x) - center->x;
    const double ay = static_cast<double>(first->y) - center->y;
    const double bx = static_cast<double>(second->x) - center->x;
    const double by = static_cast<double>(second->y) - center->y;
    const double len_a = std::sqrt(ax * ax + ay * ay);
    const double len_b = std::sqrt(bx * bx + by * by);
    if (len_a == 0.0 || len_b == 0.0) {
      return;
    }
    const double cosine = (ax * bx + ay * by) / (len_a * len_b);
    av[0] = Value::from_float(
        std::acos(std::max(-1.0, std::min(1.0, cosine))) * 180.0 / 3.14159265358979323846);
  });

  registry.add("StarCustomStarInfosCount", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "StarCustomStarInfosCount");
    record_call(state, "StarCustomStarInfosCount");
    av[0] = Value::from_int(0);
    const StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    av[0] = Value::from_int(static_cast<int>(star->custom_infos.size()));
  });

  registry.add("AllShipOut", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "AllShipOut");
    // The original drops the script ship bindings; the port keeps no
    // per-script bindings, so nothing changes.
  });

  // D59: the planet graph, flags and faction getters of aScriptFun.pas.
  registry.add("PlanetGetGraph", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetGetGraph");
    record_call(state, "PlanetGetGraph");
    av[0] = Value::from_string("");
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_string(ToUtf8(planet->graph_name));
  });

  registry.add("PlanetSetGraph", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlanetSetGraph");
    record_call(state, "PlanetSetGraph");
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    planet->graph_name = ToUtf16(arg_text(av[2]));
  });

  registry.add("PlanetExtraFlags", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetExtraFlags");
    record_call(state, "PlanetExtraFlags");
    av[0] = Value::from_int(0);
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_int((planet->no_automatic_ship_spawning ? 1 : 0) +
                            (planet->no_random_events ? 2 : 0));
  });

  registry.add("PlanetCustomFaction", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetCustomFaction");
    record_call(state, "PlanetCustomFaction");
    av[0] = Value::from_string("");
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_string(ToUtf8(planet->custom_faction));
    if (argument_count(av) > 1) {
      planet->custom_faction = ToUtf16(arg_text(av[2]));
    }
  });

  registry.add("PlanetTerrain", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlanetTerrain");
    record_call(state, "PlanetTerrain");
    av[0] = Value::from_int(0);
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    const int kind = arg_int(av[2]);
    if (kind >= 0 && static_cast<std::size_t>(kind) < planet->terrain.size()) {
      av[0] = Value::from_int(planet->terrain[static_cast<std::size_t>(kind)]);
    }
  });

  // D59: the custom ship info builtins of aScriptFun.pas.
  registry.add("ShipCustomShipInfosCount", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipCustomShipInfosCount");
    record_call(state, "ShipCustomShipInfosCount");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_int(static_cast<int>(ship->custom_ship_infos.size()));
  });

  registry.add("ShipAddCustomShipInfo", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipAddCustomShipInfo");
    record_call(state, "ShipAddCustomShipInfo");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    ShipInfo::CustomShipInfo info;
    info.type = arg_int(av[2]);
    ship->custom_ship_infos.push_back(info);
    av[0] = Value::from_int(
        static_cast<int>(ship->custom_ship_infos.size()) - 1);
  });

  registry.add("ShipDeleteCustomShipInfo", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipDeleteCustomShipInfo");
    record_call(state, "ShipDeleteCustomShipInfo");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const int index = arg_int(av[2]);
    if (index >= 0 &&
        static_cast<std::size_t>(index) < ship->custom_ship_infos.size()) {
      ship->custom_ship_infos.erase(
          ship->custom_ship_infos.begin() + index);
      av[0] = Value::from_int(1);
    }
  });

  registry.add("ShipCustomShipInfoData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ShipCustomShipInfoData");
    record_call(state, "ShipCustomShipInfoData");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const int index = arg_int(av[2]);
    if (index < 0 ||
        static_cast<std::size_t>(index) >= ship->custom_ship_infos.size()) {
      return;
    }
    const int data_index = arg_int(av[3]);
    auto& info = ship->custom_ship_infos[static_cast<std::size_t>(index)];
    if (data_index >= 0 && static_cast<std::size_t>(data_index) < info.data.size()) {
      av[0] = Value::from_int(info.data[static_cast<std::size_t>(data_index)]);
      return;
    }
    if (argument_count(av) > 3) {
      info.data.resize(static_cast<std::size_t>(data_index) + 1, 0);
      info.data[static_cast<std::size_t>(data_index)] = arg_int(av[4]);
    }
  });

  // D59: the remaining scope functions of the original, registered with
  // their result type and their minimum argument count.  The subsystems
  // behind them - the forms, the star map, the arcade runtime, the
  // missile model - are not reachable from the port yet, so the
  // bindings answer the neutral value and keep the call visible to
  // the script.
  // D59: ABShipModifiers, registered with the original result type (Integer).
  registry.add("ABShipModifiers", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ABShipModifiers");
    record_call(state, "ABShipModifiers");
    av[0] = Value::from_int(0);
  });
  // D59: AddDialogBlock, registered with the original result type (void).
  registry.add("AddDialogBlock", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "AddDialogBlock");
    record_call(state, "AddDialogBlock");
  });
  // D59: AddDialogInject, registered with the original result type (void).
  registry.add("AddDialogInject", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 5, "AddDialogInject");
    record_call(state, "AddDialogInject");
  });
  // D59: ArrangeItems, registered with the original result type (void).
  registry.add("ArrangeItems", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ArrangeItems");
    record_call(state, "ArrangeItems");
  });
  // D59: ArtTranclucatorToShip, registered with the original result type (Dword).
  registry.add("ArtTranclucatorToShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ArtTranclucatorToShip");
    record_call(state, "ArtTranclucatorToShip");
    av[0] = Value::from_dword(0);
  });
  // D59: ArtefactTypeBoosted, registered with the original result type (Integer).
  registry.add("ArtefactTypeBoosted", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ArtefactTypeBoosted");
    record_call(state, "ArtefactTypeBoosted");
    av[0] = Value::from_int(0);
  });
  // D59: ArtefactTypeInUse, registered with the original result type (Integer).
  registry.add("ArtefactTypeInUse", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ArtefactTypeInUse");
    record_call(state, "ArtefactTypeInUse");
    av[0] = Value::from_int(0);
  });
  // D59: AsteroidGraph, registered with the original result type (String).
  registry.add("AsteroidGraph", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "AsteroidGraph");
    record_call(state, "AsteroidGraph");
    av[0] = Value::from_string("");
  });
  // D59: AsteroidMinerals, registered with the original result type (Integer).
  registry.add("AsteroidMinerals", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "AsteroidMinerals");
    record_call(state, "AsteroidMinerals");
    av[0] = Value::from_int(0);
  });
  // D59: AsteroidRespawn, registered with the original result type (void).
  registry.add("AsteroidRespawn", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "AsteroidRespawn");
    record_call(state, "AsteroidRespawn");
  });
  // D59: BlinkingWarning, registered with the original result type (void).
  registry.add("BlinkingWarning", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "BlinkingWarning");
  });
  // D59: BlockExist, registered with the original result type (Integer).
  registry.add("BlockExist", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "BlockExist");
    record_call(state, "BlockExist");
    av[0] = Value::from_int(0);
  });
  // D59: BuildCustomRuins, registered with the original result type (Dword).
  registry.add("BuildCustomRuins", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "BuildCustomRuins");
    record_call(state, "BuildCustomRuins");
    av[0] = Value::from_dword(0);
  });
  // D59: BuildListOfNewShips, registered with the original result type (Integer).
  registry.add("BuildListOfNewShips", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "BuildListOfNewShips");
    record_call(state, "BuildListOfNewShips");
    av[0] = Value::from_int(0);
  });
  // D59: ButtonClick, registered with the original result type (void).
  registry.add("ButtonClick", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "ButtonClick");
    record_call(state, "ButtonClick");
  });
  // D59: BuyBigWarrior, registered with the original result type (Dword).
  registry.add("BuyBigWarrior", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "BuyBigWarrior");
    record_call(state, "BuyBigWarrior");
    av[0] = Value::from_dword(0);
  });
  // D59: BuyDomik, registered with the original result type (Dword).
  registry.add("BuyDomik", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "BuyDomik");
    record_call(state, "BuyDomik");
    av[0] = Value::from_dword(0);
  });
  // D59: ChanceToWin, registered with the original result type (Float).
  registry.add("ChanceToWin", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ChanceToWin");
    record_call(state, "ChanceToWin");
    av[0] = Value::from_float(0.0);
  });
  // D59: ChangeGlobalRelationsPlanets, registered with the original result type (void).
  registry.add("ChangeGlobalRelationsPlanets", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ChangeGlobalRelationsPlanets");
  });
  // D59: ChangeGlobalRelationsShips, registered with the original result type (void).
  registry.add("ChangeGlobalRelationsShips", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ChangeGlobalRelationsShips");
  });
  // D59: CloseCustomForm, registered with the original result type (void).
  registry.add("CloseCustomForm", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "CloseCustomForm");
  });
  // D59: ConChangeRelationToRanger, registered with the original result type (void).
  registry.add("ConChangeRelationToRanger", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ConChangeRelationToRanger");
  });
  // D59: CountBox, registered with the original result type (Integer).
  registry.add("CountBox", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 5, "CountBox");
    record_call(state, "CountBox");
    av[0] = Value::from_int(0);
  });
  // D59: CountTurn, registered with the original result type (Integer).
  registry.add("CountTurn", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "CountTurn");
    av[0] = Value::from_int(0);
  });
  // D59: CreateActCodeEvent, registered with the original result type (Integer).
  registry.add("CreateActCodeEvent", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "CreateActCodeEvent");
    record_call(state, "CreateActCodeEvent");
    av[0] = Value::from_int(0);
  });
  // D59: CreatePlanet, registered with the original result type (Dword).
  registry.add("CreatePlanet", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "CreatePlanet");
    record_call(state, "CreatePlanet");
    av[0] = Value::from_dword(0);
  });
  // D59: CurInfo, registered with the original result type (Dword).
  registry.add("CurInfo", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "CurInfo");
    av[0] = Value::from_dword(0);
  });
  // D59: CurItem, registered with the original result type (Dword).
  registry.add("CurItem", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "CurItem");
    av[0] = Value::from_dword(0);
  });
  // D59: CurrentForm, registered with the original result type (String).
  registry.add("CurrentForm", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "CurrentForm");
    av[0] = Value::from_string("");
  });
  // D59: CurrentMods, registered with the original result type (Integer).
  registry.add("CurrentMods", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CurrentMods");
    record_call(state, "CurrentMods");
    av[0] = Value::from_int(0);
  });
  // D59: CustomArtData, registered with the original result type (Integer).
  registry.add("CustomArtData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "CustomArtData");
    record_call(state, "CustomArtData");
    av[0] = Value::from_int(0);
  });
  // D59: CustomArtTextData, registered with the original result type (String).
  registry.add("CustomArtTextData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "CustomArtTextData");
    record_call(state, "CustomArtTextData");
    av[0] = Value::from_string("");
  });
  // D59: CustomEther, registered with the original result type (Integer).
  registry.add("CustomEther", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 5, "CustomEther");
    record_call(state, "CustomEther");
    av[0] = Value::from_int(0);
  });
  // D59: CustomInterfaceImage, registered with the original result type (String).
  registry.add("CustomInterfaceImage", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CustomInterfaceImage");
    record_call(state, "CustomInterfaceImage");
    av[0] = Value::from_string("");
  });
  // D59: CustomInterfacePos, registered with the original result type (void).
  registry.add("CustomInterfacePos", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "CustomInterfacePos");
    record_call(state, "CustomInterfacePos");
  });
  // D59: CustomInterfacePosZ, registered with the original result type (void).
  registry.add("CustomInterfacePosZ", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "CustomInterfacePosZ");
    record_call(state, "CustomInterfacePosZ");
  });
  // D59: CustomInterfaceSize, registered with the original result type (void).
  registry.add("CustomInterfaceSize", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "CustomInterfaceSize");
    record_call(state, "CustomInterfaceSize");
  });
  // D59: CustomInterfaceState, registered with the original result type (Integer).
  registry.add("CustomInterfaceState", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CustomInterfaceState");
    record_call(state, "CustomInterfaceState");
    av[0] = Value::from_int(0);
  });
  // D59: CustomInterfaceText, registered with the original result type (String).
  registry.add("CustomInterfaceText", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CustomInterfaceText");
    record_call(state, "CustomInterfaceText");
    av[0] = Value::from_string("");
  });
  // D59: CustomLose, registered with the original result type (void).
  registry.add("CustomLose", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CustomLose");
    record_call(state, "CustomLose");
  });
  // D59: CustomMissileType, registered with the original result type (String).
  registry.add("CustomMissileType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CustomMissileType");
    record_call(state, "CustomMissileType");
    av[0] = Value::from_string("");
  });
  // D59: CustomWeaponType, registered with the original result type (String).
  registry.add("CustomWeaponType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CustomWeaponType");
    record_call(state, "CustomWeaponType");
    av[0] = Value::from_string("");
  });
  // D59: CustomWeaponTypes, registered with the original result type (Integer).
  registry.add("CustomWeaponTypes", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CustomWeaponTypes");
    record_call(state, "CustomWeaponTypes");
    av[0] = Value::from_int(0);
  });
  // D59: CustomWin, registered with the original result type (void).
  registry.add("CustomWin", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CustomWin");
    record_call(state, "CustomWin");
  });
  // D59: DealDamageToShip, registered with the original result type (Integer).
  registry.add("DealDamageToShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "DealDamageToShip");
    record_call(state, "DealDamageToShip");
    av[0] = Value::from_int(0);
  });
  // D59: DeleteEquipment, registered with the original result type (void).
  registry.add("DeleteEquipment", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "DeleteEquipment");
  });
  // D59: DeltaWin, registered with the original result type (Integer).
  registry.add("DeltaWin", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "DeltaWin");
    record_call(state, "DeltaWin");
    av[0] = Value::from_int(0);
  });
  // D59: DomikKilledInCurSystem, registered with the original result type (Integer).
  registry.add("DomikKilledInCurSystem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "DomikKilledInCurSystem");
    record_call(state, "DomikKilledInCurSystem");
    av[0] = Value::from_int(0);
  });
  // D59: DomikProgramm, registered with the original result type (Integer).
  registry.add("DomikProgramm", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "DomikProgramm");
    record_call(state, "DomikProgramm");
    av[0] = Value::from_int(0);
  });
  // D59: DomikProgrammDate, registered with the original result type (Integer).
  registry.add("DomikProgrammDate", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "DomikProgrammDate");
    record_call(state, "DomikProgrammDate");
    av[0] = Value::from_int(0);
  });
  // D59: DropItem, registered with the original result type (void).
  registry.add("DropItem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "DropItem");
    record_call(state, "DropItem");
  });
  // D59: DropScriptItem, registered with the original result type (void).
  registry.add("DropScriptItem", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "DropScriptItem");
  });
  // D59: EquipmentImageName, registered with the original result type (String).
  registry.add("EquipmentImageName", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "EquipmentImageName");
    record_call(state, "EquipmentImageName");
    av[0] = Value::from_string("");
  });
  // D59: EtherDelete, registered with the original result type (void).
  registry.add("EtherDelete", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "EtherDelete");
  });
  // D59: ExecuteCodeFromString, registered with the original result type (void).
  registry.add("ExecuteCodeFromString", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ExecuteCodeFromString");
    record_call(state, "ExecuteCodeFromString");
  });
  // D59: FilmFlags, registered with the original result type (Integer).
  registry.add("FilmFlags", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "FilmFlags");
    record_call(state, "FilmFlags");
    av[0] = Value::from_int(0);
  });
  // D59: FilmSound, registered with the original result type (void).
  registry.add("FilmSound", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "FilmSound");
    record_call(state, "FilmSound");
  });
  // D59: FindSeriesByName, registered with the original result type (Integer).
  registry.add("FindSeriesByName", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "FindSeriesByName");
    record_call(state, "FindSeriesByName");
    av[0] = Value::from_int(0);
  });
  // D59: FireWeapon, registered with the original result type (void).
  registry.add("FireWeapon", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "FireWeapon");
    record_call(state, "FireWeapon");
  });
  // D59: FirstGiveMoney, registered with the original result type (Integer).
  registry.add("FirstGiveMoney", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "FirstGiveMoney");
    av[0] = Value::from_int(0);
  });
  // D59: ForceNextDay, registered with the original result type (void).
  registry.add("ForceNextDay", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ForceNextDay");
  });
  // D59: FormChange, registered with the original result type (String).
  registry.add("FormChange", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "FormChange");
    record_call(state, "FormChange");
    av[0] = Value::from_string("");
  });
  // D59: FormCurShip, registered with the original result type (Dword).
  registry.add("FormCurShip", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "FormCurShip");
    av[0] = Value::from_dword(0);
  });
  // D59: FormShipCurItem, registered with the original result type (Dword).
  registry.add("FormShipCurItem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "FormShipCurItem");
    record_call(state, "FormShipCurItem");
    av[0] = Value::from_dword(0);
  });
  // D59: GalaxyEventsTextData, registered with the original result type (String).
  registry.add("GalaxyEventsTextData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GalaxyEventsTextData");
    record_call(state, "GalaxyEventsTextData");
    av[0] = Value::from_string("");
  });
  // D59: GalaxyPtr, registered with the original result type (Dword).
  registry.add("GalaxyPtr", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GalaxyPtr");
    record_call(state, "GalaxyPtr");
    av[0] = Value::from_dword(0);
  });
  // D59: GenerateCodeStringFromBlock, registered with the original result type (String).
  registry.add("GenerateCodeStringFromBlock", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GenerateCodeStringFromBlock");
    record_call(state, "GenerateCodeStringFromBlock");
    av[0] = Value::from_string("");
  });
  // D59: GetCustomWeaponData, registered with the original result type (Integer).
  registry.add("GetCustomWeaponData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "GetCustomWeaponData");
    record_call(state, "GetCustomWeaponData");
    av[0] = Value::from_int(0);
  });
  // D59: GetCustomWeaponInfo, registered with the original result type (Dword).
  registry.add("GetCustomWeaponInfo", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GetCustomWeaponInfo");
    record_call(state, "GetCustomWeaponInfo");
    av[0] = Value::from_dword(0);
  });
  // D59: GetCustomWeaponPrimaryDamageType, registered with the original result type (Integer).
  registry.add("GetCustomWeaponPrimaryDamageType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GetCustomWeaponPrimaryDamageType");
    record_call(state, "GetCustomWeaponPrimaryDamageType");
    av[0] = Value::from_int(0);
  });
  // D59: GetEquipmentStats, registered with the original result type (String).
  registry.add("GetEquipmentStats", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GetEquipmentStats");
    record_call(state, "GetEquipmentStats");
    av[0] = Value::from_string("");
  });
  // D59: GetGameOptions, registered with the original result type (Integer).
  registry.add("GetGameOptions", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GetGameOptions");
    av[0] = Value::from_int(0);
  });
  // D59: GetItemFromStar, registered with the original result type (Dword).
  registry.add("GetItemFromStar", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "GetItemFromStar");
    record_call(state, "GetItemFromStar");
    av[0] = Value::from_dword(0);
  });
  // D59: GetItemFromVault, registered with the original result type (Dword).
  registry.add("GetItemFromVault", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "GetItemFromVault");
    record_call(state, "GetItemFromVault");
    av[0] = Value::from_dword(0);
  });
  // D59: GetMainData, registered with the original result type (Integer).
  registry.add("GetMainData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GetMainData");
    record_call(state, "GetMainData");
    av[0] = Value::from_int(0);
  });
  // D59: GetNodesFromStorage, registered with the original result type (Integer).
  registry.add("GetNodesFromStorage", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GetNodesFromStorage");
    av[0] = Value::from_int(0);
  });
  // D59: GetShipExpByType, registered with the original result type (Integer).
  registry.add("GetShipExpByType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GetShipExpByType");
    record_call(state, "GetShipExpByType");
    av[0] = Value::from_int(0);
  });
  // D59: GetValueFromScript, registered with the original result type (Integer).
  registry.add("GetValueFromScript", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GetValueFromScript");
    av[0] = Value::from_int(0);
  });
  // D59: GetVariableName, registered with the original result type (String).
  registry.add("GetVariableName", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GetVariableName");
    record_call(state, "GetVariableName");
    av[0] = Value::from_string("");
  });
  // D59: GetVariableType, registered with the original result type (Integer).
  registry.add("GetVariableType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GetVariableType");
    record_call(state, "GetVariableType");
    av[0] = Value::from_int(0);
  });
  // D59: GlobalRelationsPlanets, registered with the original result type (Integer).
  registry.add("GlobalRelationsPlanets", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GlobalRelationsPlanets");
    av[0] = Value::from_int(0);
  });
  // D59: GlobalRelationsShips, registered with the original result type (Integer).
  registry.add("GlobalRelationsShips", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GlobalRelationsShips");
    av[0] = Value::from_int(0);
  });
  // D59: GoodsCost, registered with the original result type (Integer).
  registry.add("GoodsCost", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GoodsCost");
    av[0] = Value::from_int(0);
  });
  // D59: GoodsDrop, registered with the original result type (Integer).
  registry.add("GoodsDrop", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "GoodsDrop");
    record_call(state, "GoodsDrop");
    av[0] = Value::from_int(0);
  });
  // D59: GroupIn, registered with the original result type (Integer).
  registry.add("GroupIn", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "GroupIn");
    av[0] = Value::from_int(0);
  });
  // D59: GroupIs, registered with the original result type (Integer).
  registry.add("GroupIs", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "GroupIs");
    record_call(state, "GroupIs");
    av[0] = Value::from_int(0);
  });
  // D59: Hit, registered with the original result type (Integer).
  registry.add("Hit", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "Hit");
    record_call(state, "Hit");
    av[0] = Value::from_int(0);
  });
  // D59: HoleCreate, registered with the original result type (void).
  registry.add("HoleCreate", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "HoleCreate");
  });
  // D59: HoleGraph, registered with the original result type (String).
  registry.add("HoleGraph", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "HoleGraph");
    record_call(state, "HoleGraph");
    av[0] = Value::from_string("");
  });
  // D59: HoleMamaCreate, registered with the original result type (void).
  registry.add("HoleMamaCreate", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "HoleMamaCreate");
  });
  // D59: HullSpecial, registered with the original result type (Integer).
  registry.add("HullSpecial", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "HullSpecial");
    record_call(state, "HullSpecial");
    av[0] = Value::from_int(0);
  });
  // D59: IdToItem, registered with the original result type (Dword).
  registry.add("IdToItem", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "IdToItem");
    av[0] = Value::from_dword(0);
  });
  // D59: ImportAll, registered with the original result type (void).
  registry.add("ImportAll", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ImportAll");
    record_call(state, "ImportAll");
  });
  // D59: ImportedFunction, registered with the original result type (String).
  registry.add("ImportedFunction", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ImportedFunction");
    record_call(state, "ImportedFunction");
    av[0] = Value::from_string("");
  });
  // D59: InjectAnswer, registered with the original result type (void).
  registry.add("InjectAnswer", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "InjectAnswer");
    record_call(state, "InjectAnswer");
  });
  // D59: InterfaceImage, registered with the original result type (String).
  registry.add("InterfaceImage", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "InterfaceImage");
    record_call(state, "InterfaceImage");
    av[0] = Value::from_string("");
  });
  // D59: InterfacePos, registered with the original result type (void).
  registry.add("InterfacePos", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 6, "InterfacePos");
    record_call(state, "InterfacePos");
  });
  // D59: InterfaceSize, registered with the original result type (void).
  registry.add("InterfaceSize", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 5, "InterfaceSize");
    record_call(state, "InterfaceSize");
  });
  // D59: InterfaceState, registered with the original result type (Integer).
  registry.add("InterfaceState", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "InterfaceState");
    record_call(state, "InterfaceState");
    av[0] = Value::from_int(0);
  });
  // D59: InterfaceText, registered with the original result type (String).
  registry.add("InterfaceText", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "InterfaceText");
    record_call(state, "InterfaceText");
    av[0] = Value::from_string("");
  });
  // D59: InventNewCustomWeapon, registered with the original result type (Dword).
  registry.add("InventNewCustomWeapon", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "InventNewCustomWeapon");
    record_call(state, "InventNewCustomWeapon");
    av[0] = Value::from_dword(0);
  });
  // D59: IsChameleon, registered with the original result type (Integer).
  registry.add("IsChameleon", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "IsChameleon");
    record_call(state, "IsChameleon");
    av[0] = Value::from_int(0);
  });
  // D59: ItemFragility, registered with the original result type (Float).
  registry.add("ItemFragility", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ItemFragility");
    record_call(state, "ItemFragility");
    av[0] = Value::from_float(0.0);
  });
  // D59: ItemIsInSet, registered with the original result type (Integer).
  registry.add("ItemIsInSet", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ItemIsInSet");
    record_call(state, "ItemIsInSet");
    av[0] = Value::from_int(0);
  });
  // D59: ItemOnActCode, registered with the original result type (String).
  registry.add("ItemOnActCode", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ItemOnActCode");
    record_call(state, "ItemOnActCode");
    av[0] = Value::from_string("");
  });
  // D59: ItemOnUseCode, registered with the original result type (String).
  registry.add("ItemOnUseCode", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ItemOnUseCode");
    record_call(state, "ItemOnUseCode");
    av[0] = Value::from_string("");
  });
  // D59: LaunchMissile, registered with the original result type (Dword).
  registry.add("LaunchMissile", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "LaunchMissile");
    record_call(state, "LaunchMissile");
    av[0] = Value::from_dword(0);
  });
  // D59: ListBox, registered with the original result type (Integer).
  registry.add("ListBox", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 5, "ListBox");
    record_call(state, "ListBox");
    av[0] = Value::from_int(0);
  });
  // D10c: MarkRobotsMapAsUsed (aScriptFun.pas:7444).  Every map whose `map`
  // field matches appends a fresh PlanetBattleHistory entry with result code 1;
  // a nonzero third argument stamps LastPlanetBattleTurn.  The original raises
  // when no map matches; the port only records the miss.
  registry.add("MarkRobotsMapAsUsed", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "MarkRobotsMapAsUsed");
    record_call(state, "MarkRobotsMapAsUsed");
    const std::u16string name = ToUtf16(arg_text(av[1]));
    bool matched = false;
    for (const ScriptFunState::RobotMap& map : state.robot_maps) {
      if (map.map != name) {
        continue;
      }
      matched = true;
      ScriptFunState::PlanetBattleHistoryEntry entry;
      entry.map_id = map.id;
      entry.result_code = 1;
      entry.completion_mode = 0;
      entry.date_turn = state.current_turn;
      state.planet_battle_history.push_back(entry);
      if (argument_count(av) > 1 && arg_int(av[2]) != 0) {
        state.last_planet_battle_turn = state.current_turn;
      }
    }
    if (!matched) {
      throw ScriptError("Error.Script MarkRobotsMapAsUsed map not found " +
                        arg_text(av[1]));
    }
  });
  // D59: MayAddBonusToEq, registered with the original result type (Integer).
  registry.add("MayAddBonusToEq", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "MayAddBonusToEq");
    record_call(state, "MayAddBonusToEq");
    av[0] = Value::from_int(0);
  });
  // D59: MessageBox, registered with the original result type (void).
  registry.add("MessageBox", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 5, "MessageBox");
    record_call(state, "MessageBox");
  });
  // D59: MessageBoxYesNo, registered with the original result type (Integer).
  registry.add("MessageBoxYesNo", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 5, "MessageBoxYesNo");
    record_call(state, "MessageBoxYesNo");
    av[0] = Value::from_int(0);
  });
  // D59: MissileAngle, registered with the original result type (Integer).
  registry.add("MissileAngle", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "MissileAngle");
    record_call(state, "MissileAngle");
    av[0] = Value::from_int(0);
  });
  // D59: MissileLive, registered with the original result type (Integer).
  registry.add("MissileLive", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "MissileLive");
    record_call(state, "MissileLive");
    av[0] = Value::from_int(0);
  });
  // D59: MissileMaxDamage, registered with the original result type (Integer).
  registry.add("MissileMaxDamage", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "MissileMaxDamage");
    record_call(state, "MissileMaxDamage");
    av[0] = Value::from_int(0);
  });
  // D59: MissileMinDamage, registered with the original result type (Integer).
  registry.add("MissileMinDamage", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "MissileMinDamage");
    record_call(state, "MissileMinDamage");
    av[0] = Value::from_int(0);
  });
  // D59: MissileOwner, registered with the original result type (Dword).
  registry.add("MissileOwner", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "MissileOwner");
    record_call(state, "MissileOwner");
    av[0] = Value::from_dword(0);
  });
  // D59: MissileSpeed, registered with the original result type (Integer).
  registry.add("MissileSpeed", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "MissileSpeed");
    record_call(state, "MissileSpeed");
    av[0] = Value::from_int(0);
  });
  // D59: MissileStar, registered with the original result type (Dword).
  registry.add("MissileStar", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "MissileStar");
    record_call(state, "MissileStar");
    av[0] = Value::from_dword(0);
  });
  // D59: MissileTarget, registered with the original result type (Dword).
  registry.add("MissileTarget", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "MissileTarget");
    record_call(state, "MissileTarget");
    av[0] = Value::from_dword(0);
  });
  // D59: MissileType, registered with the original result type (Integer).
  registry.add("MissileType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "MissileType");
    record_call(state, "MissileType");
    av[0] = Value::from_int(0);
  });
  // D59: MissileWeaponID, registered with the original result type (Dword).
  registry.add("MissileWeaponID", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "MissileWeaponID");
    record_call(state, "MissileWeaponID");
    av[0] = Value::from_dword(0);
  });
  // D59: MissilesToRearm, registered with the original result type (Integer).
  registry.add("MissilesToRearm", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "MissilesToRearm");
    record_call(state, "MissilesToRearm");
    av[0] = Value::from_int(0);
  });
  // D59: MsgAdd, registered with the original result type (Integer).
  registry.add("MsgAdd", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "MsgAdd");
    av[0] = Value::from_int(0);
  });
  // D59: MusicControls, registered with the original result type (String).
  registry.add("MusicControls", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "MusicControls");
    record_call(state, "MusicControls");
    av[0] = Value::from_string("");
  });
  // D59: NearestGroup, registered with the original result type (Integer).
  registry.add("NearestGroup", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "NearestGroup");
    record_call(state, "NearestGroup");
    av[0] = Value::from_int(0);
  });
  // D59: NoShopUpdate, registered with the original result type (Integer).
  registry.add("NoShopUpdate", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "NoShopUpdate");
    record_call(state, "NoShopUpdate");
    av[0] = Value::from_int(0);
  });
  // D59: NumberBox, registered with the original result type (Integer).
  registry.add("NumberBox", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 5, "NumberBox");
    record_call(state, "NumberBox");
    av[0] = Value::from_int(0);
  });
  // D59: ObjectType, registered with the original result type (Integer).
  registry.add("ObjectType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ObjectType");
    record_call(state, "ObjectType");
    av[0] = Value::from_int(0);
  });
  // D59: OnUseCodeBlackHole, registered with the original result type (Dword).
  registry.add("OnUseCodeBlackHole", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "OnUseCodeBlackHole");
    record_call(state, "OnUseCodeBlackHole");
    av[0] = Value::from_dword(0);
  });
  // D59: OnUseCodeMissileDef, registered with the original result type (void).
  registry.add("OnUseCodeMissileDef", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "OnUseCodeMissileDef");
  });
  // D59: OnUseCodeTranclucator, registered with the original result type (Dword).
  registry.add("OnUseCodeTranclucator", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "OnUseCodeTranclucator");
    record_call(state, "OnUseCodeTranclucator");
    av[0] = Value::from_dword(0);
  });
  // D59: OnUseCodeTransmitter, registered with the original result type (void).
  registry.add("OnUseCodeTransmitter", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "OnUseCodeTransmitter");
    record_call(state, "OnUseCodeTransmitter");
  });
  // D59: OpenCustomForm, registered with the original result type (Integer).
  registry.add("OpenCustomForm", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "OpenCustomForm");
    record_call(state, "OpenCustomForm");
    av[0] = Value::from_int(0);
  });
  // D59: OrderTeleport, registered with the original result type (void).
  registry.add("OrderTeleport", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 5, "OrderTeleport");
    record_call(state, "OrderTeleport");
  });
  // D59: PlanetBoostInventions, registered with the original result type (void).
  registry.add("PlanetBoostInventions", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlanetBoostInventions");
    record_call(state, "PlanetBoostInventions");
  });
  // D59: PlanetCurInventionPoints, registered with the original result type (Float).
  registry.add("PlanetCurInventionPoints", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlanetCurInventionPoints");
    record_call(state, "PlanetCurInventionPoints");
    av[0] = Value::from_float(0.0);
  });
  // D59: PlanetNewsDate, registered with the original result type (Integer).
  registry.add("PlanetNewsDate", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlanetNewsDate");
    record_call(state, "PlanetNewsDate");
    av[0] = Value::from_int(0);
  });
  // D59: PlanetNewsText, registered with the original result type (String).
  registry.add("PlanetNewsText", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlanetNewsText");
    record_call(state, "PlanetNewsText");
    av[0] = Value::from_string("");
  });
  // D59: PlanetNewsType, registered with the original result type (Integer).
  registry.add("PlanetNewsType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlanetNewsType");
    record_call(state, "PlanetNewsType");
    av[0] = Value::from_int(0);
  });
  // D59: PlanetTerrainExplored, registered with the original result type (Integer).
  registry.add("PlanetTerrainExplored", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "PlanetTerrainExplored");
    record_call(state, "PlanetTerrainExplored");
    av[0] = Value::from_int(0);
  });
  // D59: PlanetWarriors, registered with the original result type (Integer).
  registry.add("PlanetWarriors", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlanetWarriors");
    record_call(state, "PlanetWarriors");
    av[0] = Value::from_int(0);
  });
  // D59: PlayerBridge, registered with the original result type (Integer).
  registry.add("PlayerBridge", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerBridge");
    av[0] = Value::from_int(0);
  });
  // D59: PlayerChameleonCurType, registered with the original result type (Integer).
  registry.add("PlayerChameleonCurType", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerChameleonCurType");
    av[0] = Value::from_int(0);
  });
  // D59: PlayerChameleonDetected, registered with the original result type (Integer).
  registry.add("PlayerChameleonDetected", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlayerChameleonDetected");
    record_call(state, "PlayerChameleonDetected");
    av[0] = Value::from_int(0);
  });
  // D59: PlayerDebtDate, registered with the original result type (Integer).
  registry.add("PlayerDebtDate", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerDebtDate");
    av[0] = Value::from_int(0);
  });
  // D59: PlayerDepositDate, registered with the original result type (Integer).
  registry.add("PlayerDepositDate", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerDepositDate");
    av[0] = Value::from_int(0);
  });
  // D59: PlayerDominatorStatistic, registered with the original result type (Integer).
  registry.add("PlayerDominatorStatistic", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlayerDominatorStatistic");
    record_call(state, "PlayerDominatorStatistic");
    av[0] = Value::from_int(0);
  });
  // D59: PlayerEqSet, registered with the original result type (Integer).
  registry.add("PlayerEqSet", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlayerEqSet");
    record_call(state, "PlayerEqSet");
    av[0] = Value::from_int(0);
  });
  // D59: PlayerLogicChameleon, registered with the original result type (Integer).
  registry.add("PlayerLogicChameleon", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlayerLogicChameleon");
    record_call(state, "PlayerLogicChameleon");
    av[0] = Value::from_int(0);
  });
  // D59: PlayerMayTakeSubCrack, registered with the original result type (Integer).
  registry.add("PlayerMayTakeSubCrack", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerMayTakeSubCrack");
    av[0] = Value::from_int(0);
  });
  // D59: PlayerMedPolicy, registered with the original result type (Integer).
  registry.add("PlayerMedPolicy", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerMedPolicy");
    av[0] = Value::from_int(0);
  });
  // D59: PlayerQuestsCompleted, registered with the original result type (Integer).
  registry.add("PlayerQuestsCompleted", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "PlayerQuestsCompleted");
    record_call(state, "PlayerQuestsCompleted");
    av[0] = Value::from_int(0);
  });
  // D59: PlayerTranclucators, registered with the original result type (Dword).
  registry.add("PlayerTranclucators", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerTranclucators");
    av[0] = Value::from_dword(0);
  });
  // D59: PutItemInVault, registered with the original result type (void).
  registry.add("PutItemInVault", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "PutItemInVault");
    record_call(state, "PutItemInVault");
  });
  // D59: QuestsStatusByNom, registered with the original result type (Integer).
  registry.add("QuestsStatusByNom", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "QuestsStatusByNom");
    record_call(state, "QuestsStatusByNom");
    av[0] = Value::from_int(0);
  });
  // D59: RangerExcludedFromRating, registered with the original result type (Integer).
  registry.add("RangerExcludedFromRating", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "RangerExcludedFromRating");
    record_call(state, "RangerExcludedFromRating");
    av[0] = Value::from_int(0);
  });
  // D59: RangerPlaceInRating, registered with the original result type (Integer).
  registry.add("RangerPlaceInRating", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "RangerPlaceInRating");
    av[0] = Value::from_int(0);
  });
  // D59: RangerStatus, registered with the original result type (Integer).
  registry.add("RangerStatus", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "RangerStatus");
    record_call(state, "RangerStatus");
    av[0] = Value::from_int(0);
  });
  // D59: RangersCapital, registered with the original result type (Integer).
  registry.add("RangersCapital", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "RangersCapital");
    av[0] = Value::from_int(0);
  });
  // D59: ResourceExist, registered with the original result type (Integer).
  registry.add("ResourceExist", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ResourceExist");
    av[0] = Value::from_int(0);
  });
  // D59: RuinsChangeType, registered with the original result type (void).
  registry.add("RuinsChangeType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "RuinsChangeType");
    record_call(state, "RuinsChangeType");
  });
  // D59: RuinsMicromoduleChain, registered with the original result type (Integer).
  registry.add("RuinsMicromoduleChain", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "RuinsMicromoduleChain");
    record_call(state, "RuinsMicromoduleChain");
    av[0] = Value::from_int(0);
  });
  // D59: RunChildForm, registered with the original result type (Integer).
  registry.add("RunChildForm", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "RunChildForm");
    record_call(state, "RunChildForm");
    av[0] = Value::from_int(0);
  });
  // D59: RunFunctionFromScript, registered with the original result type (void).
  registry.add("RunFunctionFromScript", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "RunFunctionFromScript");
  });
  // D59: SFT, registered with the original result type (void).
  registry.add("SFT", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "SFT");
    record_call(state, "SFT");
  });
  // D59: ScriptActionsRun, registered with the original result type (void).
  registry.add("ScriptActionsRun", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ScriptActionsRun");
  });
  // D59: ScriptItemActObject1, registered with the original result type (Dword).
  registry.add("ScriptItemActObject1", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ScriptItemActObject1");
    av[0] = Value::from_dword(0);
  });
  // D59: ScriptItemActObject2, registered with the original result type (Dword).
  registry.add("ScriptItemActObject2", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ScriptItemActObject2");
    av[0] = Value::from_dword(0);
  });
  // D59: ScriptItemActParam, registered with the original result type (Integer).
  registry.add("ScriptItemActParam", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ScriptItemActParam");
    av[0] = Value::from_int(0);
  });
  // D59: ScriptItemActShip, registered with the original result type (Dword).
  registry.add("ScriptItemActShip", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ScriptItemActShip");
    av[0] = Value::from_dword(0);
  });
  // D59: ScriptItemActionType, registered with the original result type (Dword).
  registry.add("ScriptItemActionType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ScriptItemActionType");
    record_call(state, "ScriptItemActionType");
    av[0] = Value::from_dword(0);
  });
  // D59: ScriptItemData, registered with the original result type (Integer).
  registry.add("ScriptItemData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ScriptItemData");
    record_call(state, "ScriptItemData");
    av[0] = Value::from_int(0);
  });
  // D59: ScriptItemTextData, registered with the original result type (String).
  registry.add("ScriptItemTextData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ScriptItemTextData");
    record_call(state, "ScriptItemTextData");
    av[0] = Value::from_string("");
  });
  // D59: ScriptItemToItem, registered with the original result type (Dword).
  registry.add("ScriptItemToItem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ScriptItemToItem");
    record_call(state, "ScriptItemToItem");
    av[0] = Value::from_dword(0);
  });
  // D59: SeriesCount, registered with the original result type (Integer).
  registry.add("SeriesCount", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "SeriesCount");
    av[0] = Value::from_int(0);
  });
  // D59: SeriesNumInCfg, registered with the original result type (String).
  registry.add("SeriesNumInCfg", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "SeriesNumInCfg");
    record_call(state, "SeriesNumInCfg");
    av[0] = Value::from_string("");
  });
  // D59: SetCustomMissileWeaponStats, registered with the original result type (Dword).
  registry.add("SetCustomMissileWeaponStats", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 6, "SetCustomMissileWeaponStats");
    record_call(state, "SetCustomMissileWeaponStats");
    av[0] = Value::from_dword(0);
  });
  // D59: SetCustomWeaponAvailability, registered with the original result type (Dword).
  registry.add("SetCustomWeaponAvailability", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "SetCustomWeaponAvailability");
    record_call(state, "SetCustomWeaponAvailability");
    av[0] = Value::from_dword(0);
  });
  // D59: SetCustomWeaponDamageData, registered with the original result type (Dword).
  registry.add("SetCustomWeaponDamageData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 5, "SetCustomWeaponDamageData");
    record_call(state, "SetCustomWeaponDamageData");
    av[0] = Value::from_dword(0);
  });
  // D59: SetCustomWeaponPrimaryData, registered with the original result type (Dword).
  registry.add("SetCustomWeaponPrimaryData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 5, "SetCustomWeaponPrimaryData");
    record_call(state, "SetCustomWeaponPrimaryData");
    av[0] = Value::from_dword(0);
  });
  // D59: SetCustomWeaponSE, registered with the original result type (Dword).
  registry.add("SetCustomWeaponSE", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 6, "SetCustomWeaponSE");
    record_call(state, "SetCustomWeaponSE");
    av[0] = Value::from_dword(0);
  });
  // D59: SetCustomWeaponShotData, registered with the original result type (Dword).
  registry.add("SetCustomWeaponShotData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "SetCustomWeaponShotData");
    record_call(state, "SetCustomWeaponShotData");
    av[0] = Value::from_dword(0);
  });
  // D59: SetCustomWeaponSizeAndCost, registered with the original result type (Dword).
  registry.add("SetCustomWeaponSizeAndCost", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "SetCustomWeaponSizeAndCost");
    record_call(state, "SetCustomWeaponSizeAndCost");
    av[0] = Value::from_dword(0);
  });
  // D59: SetEquipmentStats, registered with the original result type (void).
  registry.add("SetEquipmentStats", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "SetEquipmentStats");
    record_call(state, "SetEquipmentStats");
  });
  // D59: SetFocus, registered with the original result type (void).
  registry.add("SetFocus", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "SetFocus");
    record_call(state, "SetFocus");
  });
  // D59: SetRelationGroup, registered with the original result type (void).
  registry.add("SetRelationGroup", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "SetRelationGroup");
  });
  // D59: ShipAddDropItem, registered with the original result type (Integer).
  registry.add("ShipAddDropItem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ShipAddDropItem");
    record_call(state, "ShipAddDropItem");
    av[0] = Value::from_int(0);
  });
  // D59: ShipAverageDamage, registered with the original result type (Integer).
  registry.add("ShipAverageDamage", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipAverageDamage");
    record_call(state, "ShipAverageDamage");
    av[0] = Value::from_int(0);
  });
  // D59: ShipConnect, registered with the original result type (void).
  registry.add("ShipConnect", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipConnect");
    record_call(state, "ShipConnect");
  });
  // D59: ShipCustomFaction, registered with the original result type (String).
  registry.add("ShipCustomFaction", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipCustomFaction");
    record_call(state, "ShipCustomFaction");
    av[0] = Value::from_string("");
  });
  // D59: ShipCustomShipInfoDescription, registered with the original result type (String).
  registry.add("ShipCustomShipInfoDescription", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipCustomShipInfoDescription");
    record_call(state, "ShipCustomShipInfoDescription");
    av[0] = Value::from_string("");
  });
  // D59: ShipCustomShipInfoTextData, registered with the original result type (String).
  registry.add("ShipCustomShipInfoTextData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "ShipCustomShipInfoTextData");
    record_call(state, "ShipCustomShipInfoTextData");
    av[0] = Value::from_string("");
  });
  // D59: ShipData, registered with the original result type (Dword).
  registry.add("ShipData", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ShipData");
    av[0] = Value::from_dword(0);
  });
  // D59: ShipFindCustomShipInfoByType, registered with the original result type (Integer).
  registry.add("ShipFindCustomShipInfoByType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ShipFindCustomShipInfoByType");
    record_call(state, "ShipFindCustomShipInfoByType");
    av[0] = Value::from_int(0);
  });
  // D59: ShipGoodsIllegalOnPlanet, registered with the original result type (Integer).
  registry.add("ShipGoodsIllegalOnPlanet", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "ShipGoodsIllegalOnPlanet");
    record_call(state, "ShipGoodsIllegalOnPlanet");
    av[0] = Value::from_int(0);
  });
  // D59: ShipHealthFactor, registered with the original result type (Integer).
  registry.add("ShipHealthFactor", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ShipHealthFactor");
    record_call(state, "ShipHealthFactor");
    av[0] = Value::from_int(0);
  });
  // D59: ShipHealthFactorStatus, registered with the original result type (Float).
  registry.add("ShipHealthFactorStatus", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ShipHealthFactorStatus");
    record_call(state, "ShipHealthFactorStatus");
    av[0] = Value::from_float(0.0);
  });
  // D59: ShipInGameEvent, registered with the original result type (Integer).
  registry.add("ShipInGameEvent", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ShipInGameEvent");
    av[0] = Value::from_int(0);
  });
  // D59: ShipInHole, registered with the original result type (Integer).
  registry.add("ShipInHole", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipInHole");
    record_call(state, "ShipInHole");
    av[0] = Value::from_int(0);
  });
  // D59: ShipPicksItem, registered with the original result type (Integer).
  registry.add("ShipPicksItem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ShipPicksItem");
    record_call(state, "ShipPicksItem");
    av[0] = Value::from_int(0);
  });
  // D59: ShipRaiseRank, registered with the original result type (void).
  registry.add("ShipRaiseRank", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipRaiseRank");
    record_call(state, "ShipRaiseRank");
  });
  // D59: ShipStanding, registered with the original result type (Integer).
  registry.add("ShipStanding", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipStanding");
    record_call(state, "ShipStanding");
    av[0] = Value::from_int(0);
  });
  // D59: ShipStatusEffect, registered with the original result type (Float).
  registry.add("ShipStatusEffect", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ShipStatusEffect");
    record_call(state, "ShipStatusEffect");
    av[0] = Value::from_float(0.0);
  });
  // D59: ShipStrengthInAverageRanger, registered with the original result type (Float).
  registry.add("ShipStrengthInAverageRanger", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ShipStrengthInAverageRanger");
    av[0] = Value::from_float(0.0);
  });
  // D59: ShipStrengthInBestRanger, registered with the original result type (Float).
  registry.add("ShipStrengthInBestRanger", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ShipStrengthInBestRanger");
    av[0] = Value::from_float(0.0);
  });
  // D59: ShowEffect, registered with the original result type (void).
  registry.add("ShowEffect", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "ShowEffect");
    record_call(state, "ShowEffect");
  });
  // D59: ShowStaticEffect, registered with the original result type (void).
  registry.add("ShowStaticEffect", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "ShowStaticEffect");
    record_call(state, "ShowStaticEffect");
  });
  // D59: SpawnMissile, registered with the original result type (Dword).
  registry.add("SpawnMissile", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 10, "SpawnMissile");
    record_call(state, "SpawnMissile");
    av[0] = Value::from_dword(0);
  });
  // D59: StarAddCustomStarInfo, registered with the original result type (void).
  registry.add("StarAddCustomStarInfo", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "StarAddCustomStarInfo");
    record_call(state, "StarAddCustomStarInfo");
  });
  // D59: StarAngle, registered with the original result type (Float).
  registry.add("StarAngle", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "StarAngle");
    av[0] = Value::from_float(0.0);
  });
  // D59: StarCustomStarInfoData, registered with the original result type (String).
  registry.add("StarCustomStarInfoData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "StarCustomStarInfoData");
    record_call(state, "StarCustomStarInfoData");
    av[0] = Value::from_string("");
  });
  // D59: StarDeleteCustomStarInfo, registered with the original result type (void).
  registry.add("StarDeleteCustomStarInfo", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "StarDeleteCustomStarInfo");
    record_call(state, "StarDeleteCustomStarInfo");
  });
  // D59: StarEnemyThreatLevel, registered with the original result type (Integer).
  registry.add("StarEnemyThreatLevel", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "StarEnemyThreatLevel");
    record_call(state, "StarEnemyThreatLevel");
    av[0] = Value::from_int(0);
  });
  // D59: StarFindCustomStarInfoByType, registered with the original result type (Integer).
  registry.add("StarFindCustomStarInfoByType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "StarFindCustomStarInfoByType");
    record_call(state, "StarFindCustomStarInfoByType");
    av[0] = Value::from_int(0);
  });
  // D59: StarFonImage, registered with the original result type (Integer).
  registry.add("StarFonImage", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "StarFonImage");
    record_call(state, "StarFonImage");
    av[0] = Value::from_int(0);
  });
  // D59: StarListToPlanetList, registered with the original result type (Integer).
  registry.add("StarListToPlanetList", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 7, "StarListToPlanetList");
    record_call(state, "StarListToPlanetList");
    av[0] = Value::from_int(0);
  });
  // D59: StarMapBlinkingMessage, registered with the original result type (void).
  registry.add("StarMapBlinkingMessage", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "StarMapBlinkingMessage");
  });
  // D59: StarMapCenterView, registered with the original result type (void).
  registry.add("StarMapCenterView", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "StarMapCenterView");
    record_call(state, "StarMapCenterView");
  });
  // D59: StarMapCurPosX, registered with the original result type (Integer).
  registry.add("StarMapCurPosX", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "StarMapCurPosX");
    av[0] = Value::from_int(0);
  });
  // D59: StarMapCurPosY, registered with the original result type (Integer).
  registry.add("StarMapCurPosY", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "StarMapCurPosY");
    av[0] = Value::from_int(0);
  });
  // D59: StarMapCustomSelectionMode, registered with the original result type (void).
  registry.add("StarMapCustomSelectionMode", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 11, "StarMapCustomSelectionMode");
    record_call(state, "StarMapCustomSelectionMode");
  });
  // D59: StarMapLabel, registered with the original result type (String).
  registry.add("StarMapLabel", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "StarMapLabel");
    record_call(state, "StarMapLabel");
    av[0] = Value::from_string("");
  });
  // D59: StarMissiles, registered with the original result type (Integer).
  registry.add("StarMissiles", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "StarMissiles");
    record_call(state, "StarMissiles");
    av[0] = Value::from_int(0);
  });
  // D59: StarSetGraph, registered with the original result type (void).
  registry.add("StarSetGraph", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "StarSetGraph");
    record_call(state, "StarSetGraph");
  });
  // D59: StartMusic, registered with the original result type (void).
  registry.add("StartMusic", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "StartMusic");
    record_call(state, "StartMusic");
  });
  // D59: StatusPlayer, registered with the original result type (Integer).
  registry.add("StatusPlayer", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "StatusPlayer");
    av[0] = Value::from_int(0);
  });
  // D59: StopMovingItem, registered with the original result type (Integer).
  registry.add("StopMovingItem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "StopMovingItem");
    record_call(state, "StopMovingItem");
    av[0] = Value::from_int(0);
  });
  // D59: SubCrackCost, registered with the original result type (Integer).
  registry.add("SubCrackCost", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "SubCrackCost");
    av[0] = Value::from_int(0);
  });
  // D59: SwitchToMirrorImage, registered with the original result type (void).
  registry.add("SwitchToMirrorImage", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "SwitchToMirrorImage");
    record_call(state, "SwitchToMirrorImage");
  });
  // D59: TextBox, registered with the original result type (String).
  registry.add("TextBox", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 6, "TextBox");
    record_call(state, "TextBox");
    av[0] = Value::from_string("");
  });
  // D59: TranclucatorData, registered with the original result type (Dword).
  registry.add("TranclucatorData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "TranclucatorData");
    record_call(state, "TranclucatorData");
    av[0] = Value::from_dword(0);
  });
  // D59: UICheckElement, registered with the original result type (Integer).
  registry.add("UICheckElement", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 5, "UICheckElement");
    record_call(state, "UICheckElement");
    av[0] = Value::from_int(0);
  });
  // D59: UpdateFormShip, registered with the original result type (void).
  registry.add("UpdateFormShip", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "UpdateFormShip");
  });
  // D59: UseTranclucator, registered with the original result type (Dword).
  registry.add("UseTranclucator", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "UseTranclucator");
    record_call(state, "UseTranclucator");
    av[0] = Value::from_dword(0);
  });
  // D59: UselessItemData, registered with the original result type (Integer).
  registry.add("UselessItemData", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "UselessItemData");
    record_call(state, "UselessItemData");
    av[0] = Value::from_int(0);
  });
  // D59: UselessItemText, registered with the original result type (String).
  registry.add("UselessItemText", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "UselessItemText");
    record_call(state, "UselessItemText");
    av[0] = Value::from_string("");
  });
  // D59: WeaponHit, registered with the original result type (Integer).
  registry.add("WeaponHit", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "WeaponHit");
    record_call(state, "WeaponHit");
    av[0] = Value::from_int(0);
  });

  registry.add("ShipPilotRace", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipPilotRace");
    record_call(state, "ShipPilotRace");
    av[0] = Value::from_int(-1);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_int(ship->pilot_race);
    if (argument_count(av) > 1) {
      ship->pilot_race = static_cast<std::uint8_t>(arg_int(av[2]));
    }
  });

  // SF_ShipFace(ship[, face]): TShip.PortraitFaceId.  The keyword form keeps
  // the original's three words: 'Init' rolls the portrait once (-1 stays until
  // resolved), 'New' forces a reroll, 'Path' answers the resource base; the
  // port has no portrait resources, so 'Path' answers the empty string and
  // Init/New only see and reset the stored id
  // (source/script/aScriptFun.pas:61DB5C).
  registry.add("ShipFace", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipFace");
    record_call(state, "ShipFace");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    if (argument_count(av) <= 1) {
      av[0] = Value::from_int(ship->portrait_face_id);
      return;
    }
    if (is_string(av[2])) {
      const std::string keyword = arg_text(av[2]);
      if (keyword == "Init") {
        av[0] = Value::from_int(ship->portrait_face_id);
      } else if (keyword == "New") {
        ship->portrait_face_id = -1;
        av[0] = Value::from_int(-1);
      } else if (keyword == "Path") {
        av[0] = Value::from_string("");
      } else {
        throw ScriptError("Error.Script ShipFace unknown keyword - " +
                          keyword);
      }
      return;
    }
    av[0] = Value::from_int(ship->portrait_face_id);
    ship->portrait_face_id = arg_int(av[2]);
  });

  // SF_IsFilm(): 1 while the star map plays back a film
  // (source/script/aScriptFun.pas:62C680).  The port has no playback screen,
  // so the mode is the stored flag.
  registry.add("IsFilm", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "IsFilm");
    av[0] = Value::from_int(state.map_mode_playback ? 1 : 0);
  });

  // SF_OrderForsage(ship[, on]): TShip.AfterburnerActive; the write needs the
  // ship to have an afterburner slot, and the original also refreshes derived
  // stats and rebuilds the map path overlay (source/script/aScriptFun.pas:61F550).
  registry.add("OrderForsage", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "OrderForsage");
    record_call(state, "OrderForsage");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    if (ship->afterburner_active) {
      av[0] = Value::from_int(1);
    }
    if (argument_count(av) <= 1) {
      return;
    }
    ship->afterburner_active =
        arg_int(av[2]) != 0 &&
        ship->slot_counts[static_cast<std::size_t>(k_slot_afterburner)] > 0;
  });

  // SF_ShipChangeStar(ship, star): TShip.TransferToStar; the port models no
  // shop stock or player-star refresh, so it moves the ship's star link and
  // clears its planet (source/script/aScriptFun.pas:62C5B4).
  registry.add("ShipChangeStar", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipChangeStar");
    record_call(state, "ShipChangeStar");
    ShipInfo* ship = resolve_ship(state, av[1]);
    const StarInfo* star = resolve_star(state, av[2]);
    if (ship == nullptr || star == nullptr) {
      return;
    }
    ship->star = static_cast<std::int32_t>(star->handle);
    ship->planet = -1;
  });

  // SF_GetRelationPlanet(planet, ship): TPlanet.RelationToShip, the percent
  // relation (source/script/aScriptFun.pas:6087A0).  The port keeps the
  // per-ranger table; the uninhabited/100 and dominator-clan branches have no
  // modelled standing behind them, so the answer is the stored ranger
  // relation (0 by default) or 100 for an uninhabited planet.
  registry.add("GetRelationPlanet", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "GetRelationPlanet");
    record_call(state, "GetRelationPlanet");
    av[0] = Value::from_int(0);
    PlanetInfo* planet = resolve_planet(state, av[1]);
    const ShipInfo* ship = resolve_ship(state, av[2]);
    if (planet == nullptr || ship == nullptr) {
      return;
    }
    if (planet->owner == k_owner_uninhabited) {
      av[0] = Value::from_int(100);
      return;
    }
    if (ship->type_id != static_cast<std::uint32_t>(k_ship_type_ranger)) {
      return;
    }
    // RangerRelations is indexed by the ranger roster order; the port uses the
    // ship handles the state hands out, defaulting new entries to 0.
    if (planet->ranger_relations.size() <= ship->handle) {
      planet->ranger_relations.resize(
          static_cast<std::size_t>(ship->handle) + 1, 0);
    }
    av[0] = Value::from_int(planet->ranger_relations[ship->handle]);
  });

  // SF_ShipCalcParam(ship): TShip.RefreshDerivedStats(True); the port derives
  // nothing at call time, so the binding only records the request
  // (source/script/aScriptFun.pas:62E59C).
  registry.add("ShipCalcParam", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipCalcParam");
    record_call(state, "ShipCalcParam");
    (void)av;
  });

  // D36 space geometry.  Dist, Angle and Dist2Star read object positions through
  // the srhd_game_space helpers.  Ships and stars keep integer coordinates; a
  // planet sits on its orbit in the star system's local frame; an object the port
  // has no position for (or a nil handle) leaves the answer at 0.

  // SF_Dist(a, b): Round(PointDistance), 0 when either object is nil.
  registry.add("Dist", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "Dist");
    record_call(state, "Dist");
    av[0] = Value::from_int(0);
    const std::optional<space::PointF> first =
        object_position(state, arg_dword(av[1]));
    const std::optional<space::PointF> second =
        object_position(state, arg_dword(av[2]));
    if (first && second) {
      av[0] =
          Value::from_int(delphi_round(space::point_distance(*first, *second)));
    }
  });

  // SF_Angle(a, b): Round(PointBearingDegrees(b, a)), the bearing from b to a.
  registry.add("Angle", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "Angle");
    record_call(state, "Angle");
    av[0] = Value::from_int(0);
    const std::optional<space::PointF> first =
        object_position(state, arg_dword(av[1]));
    const std::optional<space::PointF> second =
        object_position(state, arg_dword(av[2]));
    if (first && second) {
      av[0] = Value::from_int(
          delphi_round(space::point_bearing_degrees(*second, *first)));
    }
  });

  // SF_Dist2Star(a, b): the float squared distance between two stars.
  registry.add("Dist2Star", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "Dist2Star");
    record_call(state, "Dist2Star");
    av[0] = Value::from_float(0.0);
    const StarInfo* first = resolve_star(state, av[1]);
    const StarInfo* second = resolve_star(state, av[2]);
    if (first != nullptr && second != nullptr) {
      av[0] = Value::from_float(space::point_distance_squared(
          space::PointF{static_cast<float>(first->x),
                        static_cast<float>(first->y)},
          space::PointF{static_cast<float>(second->x),
                        static_cast<float>(second->y)}));
    }
  });

  // D37 pirate and rank bindings.  These read and write the TNormalShip rank and
  // pirate-rank fields, TPirate.PirateType, the pirate owner flag, the prison
  // term and the galaxy PirateWinType.  ShipJoinsClan is the one that moves the
  // pirate/clan counters and sets the player's PirateClanReal flag.

  // SF_PirateType(ship): TPirate.PirateType, or 0 for a ship that is not a pirate.
  registry.add("PirateType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PirateType");
    record_call(state, "PirateType");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship != nullptr && ship->type_id == k_ship_type_pirate) {
      av[0] = Value::from_int(ship->pirate_type);
    }
  });

  // SF_ShipPirateRankPoints(ship[, points]): TNormalShip.PirateRankPoints.
  registry.add("ShipPirateRankPoints", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipPirateRankPoints");
    record_call(state, "ShipPirateRankPoints");
    ShipInfo& ship = require_ship(state, av[1], "ShipPirateRankPoints");
    av[0] = Value::from_dword(ship.pirate_rank_points);
    if (argument_count(av) > 1) {
      ship.pirate_rank_points = arg_dword(av[2]);
    }
  });

  // SF_ShipNextPirateRankPoints(ship): PirateRankPointThresholds[PirateRank].
  registry.add("ShipNextPirateRankPoints", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipNextPirateRankPoints");
    record_call(state, "ShipNextPirateRankPoints");
    ShipInfo& ship = require_ship(state, av[1], "ShipNextPirateRankPoints");
    int rank = ship.pirate_rank;
    if (rank < 0 || rank > 7) {
      rank = 7;
    }
    av[0] = Value::from_int(
        k_pirate_rank_thresholds[static_cast<std::size_t>(rank)]);
  });

  // SF_ShipRank(ship): TNormalShip.Rank, exactly one argument.
  registry.add("ShipRank", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipRank");
    record_call(state, "ShipRank");
    ShipInfo& ship = require_ship(state, av[1], "ShipRank");
    av[0] = Value::from_int(ship.rank);
  });

  // SF_ShipRankPoints(ship[, points]): TNormalShip.RankPoints.
  registry.add("ShipRankPoints", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipRankPoints");
    record_call(state, "ShipRankPoints");
    ShipInfo& ship = require_ship(state, av[1], "ShipRankPoints");
    av[0] = Value::from_int(ship.rank_points);
    if (argument_count(av) > 1) {
      ship.rank_points = arg_int(av[2]);
    }
  });

  // SF_ShipNextRankPoints(ship): CoalitionRankPointThresholds[Rank].
  registry.add("ShipNextRankPoints", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipNextRankPoints");
    record_call(state, "ShipNextRankPoints");
    ShipInfo& ship = require_ship(state, av[1], "ShipNextRankPoints");
    int rank = ship.rank;
    if (rank < 0 || rank > 7) {
      rank = 7;
    }
    av[0] = Value::from_int(
        k_coalition_rank_thresholds[static_cast<std::size_t>(rank)]);
  });

  // SF_ShipOnSidePirateClan(ship): OwnerId = oiPirate.
  registry.add("ShipOnSidePirateClan", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipOnSidePirateClan");
    record_call(state, "ShipOnSidePirateClan");
    const ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_dword(
        ship != nullptr && ship->owner == k_owner_pirate ? 1u : 0u);
  });

  // SF_ShipJoinsClan(ship): a pirate ship that is not owned by the clan moves
  // from the pirate count to the clan count; the ship turns pirate-owned, and the
  // player also sets PirateClanReal.
  registry.add("ShipJoinsClan", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipJoinsClan");
    record_call(state, "ShipJoinsClan");
    const std::uint32_t handle = arg_dword(av[1]);
    ShipInfo& ship = require_ship(state, av[1], "ShipJoinsClan");
    if (ship.type_id == k_ship_type_pirate && ship.owner != k_owner_pirate) {
      ++state.pirate_clan_count;
      --state.pirate_count;
    }
    ship.owner = k_owner_pirate;
    if (handle == state.player_ship) {
      state.pirate_clan_real = true;
    }
  });

  // SF_ShipInPrison(ship[, term]): the player's InPrison flag, or a Ranger/Pirate
  // ship's PrisonTermRemaining while it sits on a planet.
  registry.add("ShipInPrison", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipInPrison");
    record_call(state, "ShipInPrison");
    av[0] = Value::from_int(0);
    const std::uint32_t handle = arg_dword(av[1]);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr || ship->planet < 0) {
      return;
    }
    if (handle == state.player_ship) {
      if (state.in_prison) {
        av[0] = Value::from_int(1);
      }
      return;
    }
    if (ship->type_id == static_cast<std::uint32_t>(k_ship_type_ranger) ||
        ship->type_id == k_ship_type_pirate) {
      av[0] = Value::from_int(ship->prison_term_remaining);
      if (argument_count(av) > 1) {
        ship->prison_term_remaining = arg_int(av[2]);
      }
    }
  });

  // SF_PirateWin([type]): Galaxy.PirateWinType; writing a type in 1..5 also
  // stamps PirateWinTurn with the current turn.
  registry.add("PirateWin", [&state](BuiltinArgumentList& av) {
    record_call(state, "PirateWin");
    av[0] = Value::from_int(state.pirate_win_type);
    if (argument_count(av) > 0) {
      const int kind = arg_int(av[1]);
      if (kind >= 1 && kind <= 5) {
        state.pirate_win_turn = state.current_turn;
        state.pirate_win_type = kind;
      }
    }
  });

  // D38 holes.  TGalaxy.Holes is a creation-order list; each hole keeps two star
  // handles (0 = nil) and two in-system positions.  HoleCreate2 seeds both
  // positions from the unchanged Galaxy.RandomState, so the four draws reuse one
  // value and both positions come out equal, exactly like the original.

  // SF_GalaxyHoles([index]): the hole count, or the handle at the index.
  registry.add("GalaxyHoles", [&state](BuiltinArgumentList& av) {
    record_call(state, "GalaxyHoles");
    if (argument_count(av) == 0) {
      av[0] = Value::from_int(static_cast<int>(state.holes.size()));
      return;
    }
    av[0] = Value::from_dword(0);
    const int index = arg_int(av[1]);
    if (index >= 0 && static_cast<std::size_t>(index) < state.holes.size()) {
      av[0] =
          Value::from_dword(state.holes[static_cast<std::size_t>(index)].handle);
    }
  });

  // SF_HoleCreate2(star1, star2[, arcade_map]): a normal hole at CreatedTurn.
  registry.add("HoleCreate2", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "HoleCreate2");
    record_call(state, "HoleCreate2");
    const std::uint32_t handle = state.AddHole(arg_dword(av[1]), arg_dword(av[2]));
    HoleInfo* hole = state.HoleFor(handle);
    const std::uint32_t seed = static_cast<std::uint32_t>(state.random_state);
    const float angle1 = static_cast<float>(space::heading_degrees_to_radians(
        seeded_int_range(0, 359, seed)));
    const float radius1 = static_cast<float>(seeded_int_range(1000, 2000, seed));
    hole->position1_x =
        static_cast<float>(std::sin(static_cast<double>(angle1)) * radius1);
    hole->position1_y =
        static_cast<float>(std::cos(static_cast<double>(angle1)) * -radius1);
    const float angle2 = static_cast<float>(space::heading_degrees_to_radians(
        seeded_int_range(0, 359, seed)));
    const float radius2 = static_cast<float>(seeded_int_range(1000, 2000, seed));
    hole->position2_x =
        static_cast<float>(std::sin(static_cast<double>(angle2)) * radius2);
    hole->position2_y =
        static_cast<float>(std::cos(static_cast<double>(angle2)) * -radius2);
    hole->created_turn = state.turn;
    hole->hole_type = 1;
    if (argument_count(av) > 2) {
      hole->arcade_map_name = ToUtf16(arg_text(av[3]));
    }
    av[0] = Value::from_dword(handle);
  });

  // SF_StarHoles(star[, index]): the count of holes touching a star, or the hole
  // handle at the zero-based index.
  registry.add("StarHoles", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "StarHoles");
    record_call(state, "StarHoles");
    av[0] = Value::from_dword(0);
    const std::uint32_t star = arg_dword(av[1]);
    const bool want_index = argument_count(av) > 1;
    const int wanted = want_index ? arg_int(av[2]) : -1;
    int found = -1;
    for (const HoleInfo& hole : state.holes) {
      if (hole.star1 == star || hole.star2 == star) {
        ++found;
        if (found == wanted) {
          av[0] = Value::from_dword(hole.handle);
          return;
        }
      }
    }
    if (!want_index) {
      av[0] = Value::from_int(found + 1);
    }
  });

  // SF_HoleStar1/HoleStar2(hole[, star]): the endpoint star handles.
  registry.add("HoleStar1", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "HoleStar1");
    record_call(state, "HoleStar1");
    av[0] = Value::from_dword(0);
    HoleInfo* hole = state.HoleFor(arg_dword(av[1]));
    if (hole == nullptr) {
      return;
    }
    av[0] = Value::from_dword(hole->star1);
    if (argument_count(av) > 1) {
      hole->star1 = arg_dword(av[2]);
    }
  });

  registry.add("HoleStar2", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "HoleStar2");
    record_call(state, "HoleStar2");
    av[0] = Value::from_dword(0);
    HoleInfo* hole = state.HoleFor(arg_dword(av[1]));
    if (hole == nullptr) {
      return;
    }
    av[0] = Value::from_dword(hole->star2);
    if (argument_count(av) > 1) {
      hole->star2 = arg_dword(av[2]);
    }
  });

  // SF_HoleX1/HoleY1/HoleX2/HoleY2(hole[, value]): the rounded in-system point.
  const auto hole_coordinate = [&state](BuiltinArgumentList& av,
                                        const std::string& name, float HoleInfo::*x) {
    require_min_argc(argument_count(av), 1, name.c_str());
    record_call(state, name);
    av[0] = Value::from_int(0);
    HoleInfo* hole = state.HoleFor(arg_dword(av[1]));
    if (hole == nullptr) {
      return;
    }
    av[0] = Value::from_int(delphi_round(hole->*x));
    if (argument_count(av) > 1) {
      hole->*x = static_cast<float>(arg_int(av[2]));
    }
  };
  registry.add("HoleX1", [hole_coordinate](BuiltinArgumentList& av) {
    hole_coordinate(av, "HoleX1", &HoleInfo::position1_x);
  });
  registry.add("HoleY1", [hole_coordinate](BuiltinArgumentList& av) {
    hole_coordinate(av, "HoleY1", &HoleInfo::position1_y);
  });
  registry.add("HoleX2", [hole_coordinate](BuiltinArgumentList& av) {
    hole_coordinate(av, "HoleX2", &HoleInfo::position2_x);
  });
  registry.add("HoleY2", [hole_coordinate](BuiltinArgumentList& av) {
    hole_coordinate(av, "HoleY2", &HoleInfo::position2_y);
  });

  // SF_HoleTurnCreate(hole[, turn]): the creation turn.
  registry.add("HoleTurnCreate", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "HoleTurnCreate");
    record_call(state, "HoleTurnCreate");
    av[0] = Value::from_int(0);
    HoleInfo* hole = state.HoleFor(arg_dword(av[1]));
    if (hole == nullptr) {
      return;
    }
    av[0] = Value::from_int(hole->created_turn);
    if (argument_count(av) > 1) {
      hole->created_turn = arg_int(av[2]);
    }
  });

  // SF_HoleMap(hole[, name]): the arcade map name, empty for a nil hole.
  registry.add("HoleMap", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "HoleMap");
    record_call(state, "HoleMap");
    av[0] = Value::from_string(std::string{});
    HoleInfo* hole = state.HoleFor(arg_dword(av[1]));
    if (hole == nullptr) {
      return;
    }
    av[0] = Value::from_string(ToUtf8(hole->arcade_map_name));
    if (argument_count(av) > 1) {
      hole->arcade_map_name = ToUtf16(arg_text(av[2]));
    }
  });

  // D39 order builtins.  The order setters write the TShip order fields; the
  // getters read them.  None of this runs the turn engine, so an order stays put
  // until a script changes it.

  // SF_ShipIsTakeoff(ship): Order = soTakeoff.
  registry.add("ShipIsTakeoff", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipIsTakeoff");
    record_call(state, "ShipIsTakeoff");
    ShipInfo& ship = require_ship(state, av[1], "ShipIsTakeoff");
    av[0] = Value::from_int(ship.order == k_order_takeoff ? 1 : 0);
  });

  // SF_OrderFollowShip(ship, target[, mode, absolute]): OrderNone then follow.
  registry.add("OrderFollowShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "OrderFollowShip");
    record_call(state, "OrderFollowShip");
    if (arg_dword(av[1]) == 0 || arg_dword(av[2]) == 0) {
      return;
    }
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const int mode = argument_count(av) > 2 ? arg_int(av[3]) : 0;
    const bool absolute = argument_count(av) > 3 && arg_int(av[4]) != 0;
    order_none(*ship);
    ship->order = k_order_follow_ship;
    ship->order_target = arg_dword(av[2]);
    ship->order_data = static_cast<std::uint32_t>(mode) & 0xFFFFu;
    ship->order_absolute = absolute;
  });

  // SF_ShipOrder(ship[, value | 'X'/'Y'[, v]]): the order, or the destination
  // coordinate when the key is 'X' or 'Y'.
  registry.add("ShipOrder", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipOrder");
    record_call(state, "ShipOrder");
    ShipInfo& ship = require_ship(state, av[1], "ShipOrder");
    if (argument_count(av) > 1 && av[2].kind() == ValueKind::String) {
      const std::string key = av[2].as_string();
      if (key == "X") {
        av[0] = Value::from_float(ship.order_destination_x);
        if (argument_count(av) > 2) {
          ship.order_destination_x = static_cast<float>(av[3].as_float());
        }
        return;
      }
      if (key == "Y") {
        av[0] = Value::from_float(ship.order_destination_y);
        if (argument_count(av) > 2) {
          ship.order_destination_y = static_cast<float>(av[3].as_float());
        }
        return;
      }
      throw ScriptError("Error.Script ShipOrder - unknown key " + key);
    }
    av[0] = Value::from_int(ship.order);
    if (argument_count(av) > 1) {
      ship.order = arg_int(av[2]);
    }
  });

  // SF_ShipOrderData1/ShipOrderData2(ship[, v]): the low/high word of
  // OrderStateData, preserving the other half on write.
  registry.add("ShipOrderData1", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipOrderData1");
    record_call(state, "ShipOrderData1");
    ShipInfo& ship = require_ship(state, av[1], "ShipOrderData1");
    const std::uint32_t data = ship.order_data;
    av[0] = Value::from_int(static_cast<std::int32_t>(data & 0xFFFFu));
    if (argument_count(av) > 1) {
      ship.order_data = (data & 0xFFFF0000u) |
                        (static_cast<std::uint32_t>(arg_int(av[2])) & 0xFFFFu);
    }
  });

  registry.add("ShipOrderData2", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipOrderData2");
    record_call(state, "ShipOrderData2");
    ShipInfo& ship = require_ship(state, av[1], "ShipOrderData2");
    const std::uint32_t data = ship.order_data;
    av[0] = Value::from_int(static_cast<std::int32_t>(data >> 16));
    if (argument_count(av) > 1) {
      ship.order_data = (data & 0xFFFFu) |
                        ((static_cast<std::uint32_t>(arg_int(av[2])) & 0xFFFFu)
                         << 16);
    }
  });

  // SF_ShipOrderObj(ship[, obj]): OrderTarget.
  registry.add("ShipOrderObj", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipOrderObj");
    record_call(state, "ShipOrderObj");
    av[0] = Value::from_dword(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_dword(ship->order_target);
    if (argument_count(av) > 1) {
      ship->order_target = arg_dword(av[2]);
    }
  });

  // SF_OrderMove(ship, x, y[, absolute]): a move to the coordinate, or OrderNone
  // when the ship has no positive speed.  The place form needs TScriptPlace
  // geometry the port does not model, and no corpus call uses it.
  registry.add("OrderMove", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "OrderMove");
    record_call(state, "OrderMove");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    if (argument_count(av) > 2) {
      if (ship->speed <= 0) {
        order_none(*ship);
        return;
      }
      const bool absolute = argument_count(av) > 3 && arg_int(av[4]) != 0;
      ship->order = k_order_move;
      ship->order_destination_x = static_cast<float>(arg_int(av[2]));
      ship->order_destination_y = static_cast<float>(arg_int(av[3]));
      ship->order_absolute = absolute;
      ship->order_target = 0;
      return;
    }
    throw ScriptError("Error.Script OrderMove invalid place");
  });

  // SF_ShipTurnBeforeEndOrder(ship): EstimateOrderTravelTurns.
  registry.add("ShipTurnBeforeEndOrder", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipTurnBeforeEndOrder");
    record_call(state, "ShipTurnBeforeEndOrder");
    ShipInfo& ship = require_ship(state, av[1], "ShipTurnBeforeEndOrder");
    av[0] = Value::from_int(estimate_order_travel_turns(state, ship));
  });

  // D40 skill, status, statistic and end-game builtins.  These read and write
  // stored fields; the port has no skill effects, career simulation or screen
  // engine, so *Cur and EndGame/AutoBattle are state only.

  // SF_ShipSkill(ship, skill[, value]): the base skill, or the reduced effective
  // level for a 'Cur' key.
  registry.add("ShipSkill", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipSkill");
    record_call(state, "ShipSkill");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    int index = 0;
    bool current = false;
    if (av[2].kind() == ValueKind::String) {
      const std::string key = av[2].as_string();
      if (key == "Accuracy") {
        index = 0;
      } else if (key == "AccuracyCur") {
        index = 0;
        current = true;
      } else if (key == "Mobility") {
        index = 1;
      } else if (key == "MobilityCur") {
        index = 1;
        current = true;
      } else if (key == "Technical") {
        index = 2;
      } else if (key == "TechnicalCur") {
        index = 2;
        current = true;
      } else if (key == "Trader") {
        index = 3;
      } else if (key == "TraderCur") {
        index = 3;
        current = true;
      } else if (key == "Charm") {
        index = 4;
      } else if (key == "CharmCur") {
        index = 4;
        current = true;
      } else if (key == "Leadership") {
        index = 5;
      } else if (key == "LeadershipCur") {
        index = 5;
        current = true;
      } else {
        throw ScriptError("Error.Script ShipSkill unknown query " + key);
      }
    } else {
      index = arg_int(av[2]);
      if (index < 0 || index > 5) {
        throw ScriptError("Error.Script ShipSkill - invalid skill index");
      }
    }
    if (current) {
      // GetEffectiveSkillLevel also folds in health and the magnetic status the
      // port does not model, so the reduced form is base + total stat bonus.
      int value = ship->base_skills[static_cast<std::size_t>(index)] +
                  ship_total_stat_bonus(
                      state, *ship,
                      static_cast<int>(bonus_index(EquipmentBonusKind::kSkill1)) +
                          index);
      if (value < 0) {
        value = 0;
      } else if (value > 6) {
        value = 6;
      }
      av[0] = Value::from_int(value);
    } else {
      av[0] = Value::from_int(ship->base_skills[static_cast<std::size_t>(index)]);
    }
    if (argument_count(av) > 2) {
      int value = arg_int(av[3]);
      if (value < 0) {
        value = 0;
      } else if (value > 6) {
        value = 6;
      }
      ship->base_skills[static_cast<std::size_t>(index)] =
          static_cast<std::uint8_t>(value);
    }
  });

  // SF_ShipStatus(ship, index[, value]): TRanger.CareerStatus.
  registry.add("ShipStatus", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipStatus");
    record_call(state, "ShipStatus");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const int index = arg_int(av[2]);
    if (index < 0 || index > 2) {
      return;
    }
    av[0] = Value::from_int(ship->career_status[static_cast<std::size_t>(index)]);
    if (argument_count(av) > 2) {
      ship->career_status[static_cast<std::size_t>(index)] =
          static_cast<std::uint8_t>(arg_int(av[3]));
    }
  });

  // SF_RangerBaseNodes(ranger[, value]): TRanger.BaseNodes, the base-node stock
  // an improvement spends; the original casts the argument to TRanger, so the
  // port answers it for any ship record it can resolve
  // (source/script/aScriptFun.pas:62C060).
  registry.add("RangerBaseNodes", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "RangerBaseNodes");
    record_call(state, "RangerBaseNodes");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_int(ship->base_nodes);
    if (argument_count(av) > 1) {
      ship->base_nodes = arg_int(av[2]);
    }
  });

  // SF_ShipStatistic(ship, kind[, value]): the TNormalShip kill/trade counters,
  // HomePlanet (10), CreationTurn (11) and ContrabandProfit (13); 7/8 are the
  // player's black-hole/hyperspace kills.  CalculateMass (12) is not modelled.
  registry.add("ShipStatistic", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipStatistic");
    record_call(state, "ShipStatistic");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const int kind = arg_int(av[2]);
    const bool is_player = arg_dword(av[1]) == state.player_ship;
    std::int32_t* field = nullptr;
    switch (kind) {
    case 0: field = &ship->total_ship_kill_count; break;
    case 1: field = &ship->pirate_kill_count; break;
    case 2: field = &ship->dominator_kill_count; break;
    case 3: field = &ship->liberated_system_count; break;
    case 4: field = &ship->civilian_kill_count; break;
    case 5: field = &ship->military_kill_count; break;
    case 6: field = &ship->ranger_kill_count; break;
    case 7:
      if (is_player) {
        field = &state.black_hole_kill_count;
      }
      break;
    case 8:
      if (is_player) {
        field = &state.hyperspace_kill_count;
      }
      break;
    case 9: field = &ship->trade_loss_balance; break;
    case 10:
      av[0] = Value::from_dword(ship->home_planet);
      if (argument_count(av) > 2) {
        ship->home_planet = arg_dword(av[3]);
      }
      return;
    case 11: field = &ship->creation_turn; break;
    case 12: return;  // CalculateMass is not modelled
    case 13: field = &ship->contraband_profit; break;
    default: throw ScriptError("Error.Script ShipStatistic");
    }
    if (field != nullptr) {
      av[0] = Value::from_int(*field);
      if (argument_count(av) > 2) {
        *field = arg_int(av[3]);
      }
    }
  });

  // SF_StarBattle(star): TStar.Status.Battle, 0 for a nil star.
  registry.add("StarBattle", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "StarBattle");
    record_call(state, "StarBattle");
    av[0] = Value::from_int(0);
    const StarInfo* star = resolve_star(state, av[1]);
    if (star != nullptr) {
      av[0] = Value::from_int(star->battle);
    }
  });

  // SF_AutoBattle(ship): stores PendingPlayerFollowTarget; the engine's follow
  // targeting is not modelled.
  registry.add("AutoBattle", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "AutoBattle");
    record_call(state, "AutoBattle");
    state.pending_player_follow_target = arg_dword(av[1]);
  });

  // SF_EndGame([reason]): records the end reason and the screen to open.  The
  // score/about screens and RequestClose are not modelled.
  registry.add("EndGame", [&state](BuiltinArgumentList& av) {
    record_call(state, "EndGame");
    if (argument_count(av) > 0) {
      state.game_end_reason = arg_int(av[1]);
      state.requested_screen = k_screen_game_end;
    } else {
      state.about_return_to_scores = true;
      state.requested_screen = k_screen_about;
    }
  });

  // D42 planet science.  FindPlanetByAdvancement scores every owned planet of a
  // faction and returns the one closest to the requested advancement percentile.

  registry.add("FindPlanetByAdvancement", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "FindPlanetByAdvancement");
    record_call(state, "FindPlanetByAdvancement");
    av[0] = Value::from_dword(0);
    const int percent = std::max(0, std::min(arg_int(av[1]), 100));
    const int faction = argument_count(av) > 1 ? arg_int(av[2]) : 0;
    const auto in_faction = [faction](const StarInfo& star) {
      return faction < 0 ||
             (star.control_faction == faction && star.custom_faction.empty());
    };
    int min_score = 1000;
    int max_score = 0;
    for (const StarInfo& star : state.stars) {
      if (!in_faction(star)) {
        continue;
      }
      for (const std::uint32_t handle : star_planet_handles(state, star)) {
        const PlanetInfo* planet = state.PlanetFor(handle);
        if (planet == nullptr || planet->owner == k_owner_uninhabited) {
          continue;
        }
        const int score = planet_advancement_score(*planet);
        min_score = std::min(min_score, score);
        max_score = std::max(max_score, score);
      }
    }
    const int target =
        min_score + delphi_round(static_cast<double>(percent) *
                                 (max_score - min_score) / 100.0);
    std::uint32_t best_handle = 0;
    int best_distance = 0;
    for (const StarInfo& star : state.stars) {
      if (!in_faction(star)) {
        continue;
      }
      for (const std::uint32_t handle : star_planet_handles(state, star)) {
        const PlanetInfo* planet = state.PlanetFor(handle);
        if (planet == nullptr || planet->owner == k_owner_uninhabited) {
          continue;
        }
        int distance = planet_advancement_score(*planet) - target;
        if (distance < 0) {
          distance = -distance;
        }
        if (best_handle == 0 || distance < best_distance) {
          best_handle = handle;
          best_distance = distance;
        }
      }
    }
    av[0] = Value::from_dword(best_handle);
  });

  // SF_PlanetEco(planet[, eco]): TPlanet.Economy.
  registry.add("PlanetEco", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetEco");
    record_call(state, "PlanetEco");
    av[0] = Value::from_int(0);
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_int(planet->economy);
    if (argument_count(av) > 1) {
      planet->economy = arg_int(av[2]);
    }
  });

  // D43 StarListToTransitPlanetList(list, origin, destination, limit[, w0..w4
  // [, penaltyList, penalty]]): rewrites the star list in place to the best
  // owned planet of each star, deduces the score, sorts by it and answers the
  // count.
  registry.add("StarListToTransitPlanetList", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "StarListToTransitPlanetList");
    record_call(state, "StarListToTransitPlanetList");
    const int argc = argument_count(av);
    av[0] = Value::from_int(0);
    const StarInfo* origin = resolve_star(state, av[2]);
    const StarInfo* destination = resolve_star(state, av[3]);
    const auto list = array_argument(av[1], "StarListToTransitPlanetList");
    if (origin == nullptr || destination == nullptr) {
      return;
    }
    const int limit = 10 + arg_int(av[4]);
    const space::PointF origin_point{static_cast<float>(origin->x),
                                     static_cast<float>(origin->y)};
    const space::PointF destination_point{static_cast<float>(destination->x),
                                          static_cast<float>(destination->y)};
    const int direct =
        delphi_round(space::point_distance(origin_point, destination_point));
    std::array<int, 5> weights{100, 100, 100, 100, 100};
    if (argc > 8) {
      for (int i = 0; i < 5; ++i) {
        weights[static_cast<std::size_t>(i)] = arg_int(av[5 + i]);
      }
    }
    const bool has_penalty = argc > 10;
    std::vector<std::uint32_t> penalty_planets;
    double penalty = 0.0;
    if (has_penalty) {
      const auto penalty_list = array_argument(av[10], "StarListToTransitPlanetList");
      for (const Value& cell : penalty_list->items) {
        penalty_planets.push_back(arg_dword(cell));
      }
      penalty = static_cast<double>(arg_int(av[11])) / 100.0;
    }

    const std::vector<Value> original = list->items;
    std::vector<std::pair<double, std::uint32_t>> survivors;
    for (const Value& cell : original) {
      const StarInfo* star = resolve_star(state, cell);
      if (star == nullptr) {
        continue;
      }
      const space::PointF star_point{static_cast<float>(star->x),
                                     static_cast<float>(star->y)};
      const int detour =
          delphi_round(space::point_distance(star_point, destination_point)) +
          delphi_round(space::point_distance(star_point, origin_point)) -
          direct + 10;
      bool has_best = false;
      double best_score = 0.0;
      std::uint32_t best_handle = 0;
      for (const std::uint32_t handle : star_planet_handles(state, *star)) {
        const PlanetInfo* planet = state.PlanetFor(handle);
        if (planet == nullptr || planet->owner >= 5) {
          continue;  // only the five Coalition owners
        }
        double score =
            static_cast<double>(detour * weights[planet->owner]) / 100.0;
        if (has_penalty) {
          for (const std::uint32_t penalty_target : penalty_planets) {
            if (penalty_target == planet->handle || penalty_target == planet->id) {
              score *= penalty;
              break;
            }
          }
        }
        if (((!has_best) && static_cast<double>(limit) >= score && score > 0.0) ||
            (score < best_score && score > 0.0)) {
          has_best = true;
          best_handle = planet->handle;
          best_score = score;
        }
      }
      if (star->handle == origin->handle || star->handle == destination->handle ||
          !has_best) {
        continue;  // dropped from the list
      }
      survivors.emplace_back(best_score, best_handle);
    }
    std::stable_sort(survivors.begin(), survivors.end(),
                     [](const auto& left, const auto& right) {
                       return left.first < right.first;
                     });
    list->items.clear();
    for (const auto& survivor : survivors) {
      list->items.push_back(Value::from_dword(survivor.second));
    }
    if (list->items.empty()) {
      list->items.push_back(Value());
    }
    av[0] = Value::from_int(static_cast<int>(survivors.size()));
  });

  // D44 constellation/sector bindings.  The records are host-seeded (the port has
  // no galaxy generation), so these read and write the ConstellationInfo graph.

  // SF_GalaxySectors([index]): the constellation count, or the handle at index.
  registry.add("GalaxySectors", [&state](BuiltinArgumentList& av) {
    record_call(state, "GalaxySectors");
    if (argument_count(av) == 0) {
      av[0] = Value::from_int(static_cast<int>(state.constellations.size()));
      return;
    }
    av[0] = Value::from_dword(0);
    const int index = arg_int(av[1]);
    if (index >= 0 && static_cast<std::size_t>(index) < state.constellations.size()) {
      av[0] =
          Value::from_dword(state.constellations[static_cast<std::size_t>(index)].handle);
    }
  });

  // SF_StarToCon(star): TStar.Constellation, read only.
  registry.add("StarToCon", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "StarToCon");
    record_call(state, "StarToCon");
    av[0] = Value::from_dword(0);
    const StarInfo* star = resolve_star(state, av[1]);
    if (star != nullptr) {
      av[0] = Value::from_dword(star->constellation);
    }
  });

  // SF_ConStars(con): the star count.
  registry.add("ConStars", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ConStars");
    record_call(state, "ConStars");
    av[0] = Value::from_int(0);
    const ConstellationInfo* constellation =
        state.ConstellationFor(arg_dword(av[1]));
    if (constellation != nullptr) {
      av[0] = Value::from_int(static_cast<int>(constellation->stars.size()));
    }
  });

  // SF_ConStar(con, index): the star handle at the index, 0 when out of range.
  registry.add("ConStar", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "ConStar");
    record_call(state, "ConStar");
    av[0] = Value::from_dword(0);
    const ConstellationInfo* constellation =
        state.ConstellationFor(arg_dword(av[1]));
    if (constellation == nullptr) {
      return;
    }
    const int index = arg_int(av[2]);
    if (index >= 0 &&
        static_cast<std::size_t>(index) < constellation->stars.size()) {
      av[0] = Value::from_dword(
          constellation->stars[static_cast<std::size_t>(index)]);
    }
  });

  // SF_SectorVisible(con[, flag]): TConstellation.Visible.  RestoreHiddenForm is
  // geometry only and has no script-visible effect, so it is not modelled.
  registry.add("SectorVisible", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "SectorVisible");
    record_call(state, "SectorVisible");
    av[0] = Value::from_int(0);
    ConstellationInfo* constellation = state.ConstellationFor(arg_dword(av[1]));
    if (constellation == nullptr) {
      return;
    }
    av[0] = Value::from_int(constellation->visible ? 1 : 0);
    if (argument_count(av) > 1) {
      constellation->visible = arg_int(av[2]) != 0;
    }
  });

  // SF_ConNear(con, candidate...): 1 when any candidate is adjacent to con.
  registry.add("ConNear", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ConNear");
    record_call(state, "ConNear");
    av[0] = Value::from_int(0);
    const ConstellationInfo* constellation =
        state.ConstellationFor(arg_dword(av[1]));
    if (constellation == nullptr) {
      return;
    }
    const int argc = static_cast<int>(argument_count(av));
    for (int i = 2; i <= argc; ++i) {
      const std::uint32_t candidate = arg_dword(av[i]);
      for (const std::uint32_t adjacent : constellation->adjacent) {
        if (adjacent == candidate) {
          av[0] = Value::from_int(1);
          return;
        }
      }
    }
  });

  // D45 SF_TruceBetweenShips(ship1, ship2): truces the pair plus the partner
  // pairs that were fighting, using the reduced truce.
  registry.add("TruceBetweenShips", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "TruceBetweenShips");
    record_call(state, "TruceBetweenShips");
    const std::uint32_t h1 = arg_dword(av[1]);
    const std::uint32_t h2 = arg_dword(av[2]);
    ShipInfo* ship1 = state.ShipFor(h1);
    ShipInfo* ship2 = state.ShipFor(h2);
    if (h1 == 0 || h2 == 0 || ship1 == nullptr || ship2 == nullptr) {
      return;
    }
    const std::uint32_t p1 = ship1->partner;
    const std::uint32_t p2 = ship2->partner;
    const ShipInfo* ps1 = state.ShipFor(p1);
    const ShipInfo* ps2 = state.ShipFor(p2);
    if (ps1 != nullptr && ps2 != nullptr &&
        (ps1->enemy_ship == p2 || ps2->enemy_ship == p1)) {
      truce_with_ship(state, p1, p2);
    }
    if (ps1 != nullptr && (ps1->enemy_ship == h2 || ship2->enemy_ship == p1)) {
      truce_with_ship(state, p1, h2);
    }
    if (ps2 != nullptr && (ship1->enemy_ship == p2 || ps2->enemy_ship == h1)) {
      truce_with_ship(state, h1, p2);
    }
    truce_with_ship(state, h1, h2);
  });

  // D46 talk, wealth and partner accessors.  The talk globals and Wealth are
  // plain stored values; partners come from ShipInfo::partner.

  registry.add("GetTalkShip", [&state](BuiltinArgumentList& av) {
    record_call(state, "GetTalkShip");
    av[0] = Value::from_dword(state.talk_ship);
  });

  registry.add("GetTalkType", [&state](BuiltinArgumentList& av) {
    record_call(state, "GetTalkType");
    av[0] = Value::from_int(state.talk_type);
  });

  registry.add("ShipWealth", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipWealth");
    record_call(state, "ShipWealth");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship != nullptr) {
      av[0] = Value::from_int(ship->wealth);
    }
  });

  registry.add("ShipPartners", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipPartners");
    record_call(state, "ShipPartners");
    av[0] = Value::from_dword(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const bool want_index = argument_count(av) > 1;
    const int wanted = want_index ? arg_int(av[2]) : -1;
    int found = -1;
    for (const ShipInfo& other : state.ships) {
      if (other.partner == ship->handle) {
        ++found;
        if (found == wanted) {
          av[0] = Value::from_dword(other.handle);
          return;
        }
      }
    }
    if (!want_index) {
      av[0] = Value::from_int(found + 1);
    }
  });

  // SF_PlayerPirates([index]): the count of TPlayer.PiratePartners, or the
  // handle of the index-th one (0 past the end); the list only ever holds
  // pirate ships whose partner is the player
  // (source/script/aScriptFun.pas:62A5E4).
  registry.add("PlayerPirates", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "PlayerPirates");
    if (argument_count(av) == 0) {
      av[0] = Value::from_int(static_cast<std::int32_t>(
          state.player_pirate_partners.size()));
      return;
    }
    av[0] = Value::from_dword(0);
    const int index = arg_int(av[1]);
    if (index >= 0 &&
        static_cast<std::size_t>(index) < state.player_pirate_partners.size()) {
      av[0] = Value::from_dword(
          state.player_pirate_partners[static_cast<std::size_t>(index)]);
    }
  });

  // D47 SF_GameDateTxtByTurn(turn): FormatGameTurnDate, exactly one argument.
  registry.add("GameDateTxtByTurn", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "GameDateTxtByTurn");
    record_call(state, "GameDateTxtByTurn");
    av[0] = Value::from_string(format_game_turn_date(state, arg_int(av[1])));
  });

  // D48 text quests and script states.  StartTextQuest enqueues a text quest and
  // flags the current script's status; StateIs compares a ship's active script
  // state name.

  // SF_StartTextQuest([name, successCaption, failureCaption]): no arguments
  // returns the queue size; otherwise it appends one entry, sets GQuestStatus = 1
  // and returns 1.
  registry.add("StartTextQuest", [&state](BuiltinArgumentList& av) {
    record_call(state, "StartTextQuest");
    if (argument_count(av) == 0) {
      av[0] = Value::from_int(static_cast<int>(state.queued_text_quests.size()));
      return;
    }
    QueuedTextQuest quest;
    quest.name = ToUtf16(arg_text(av[1]));
    if (argument_count(av) > 1) {
      quest.success_caption = ToUtf16(arg_text(av[2]));
    }
    if (argument_count(av) > 2) {
      quest.failure_caption = ToUtf16(arg_text(av[3]));
    }
    state.queued_text_quests.push_back(std::move(quest));
    state.gquest_status = 1;
    av[0] = Value::from_int(1);
  });

  // SF_StartVideo(video, soundtrack) / StartVideo(): queues the video (the
  // port has no player, so the entry just accumulates) and raises
  // GVideoStatus; the argumentless form answers the queue length
  // (source/script/aScriptFun.pas:629330).
  registry.add("StartVideo", [&state](BuiltinArgumentList& av) {
    record_call(state, "StartVideo");
    if (argument_count(av) == 0) {
      av[0] = Value::from_int(static_cast<int>(state.queued_videos.size()));
      return;
    }
    require_min_argc(argument_count(av), 2, "StartVideo");
    QueuedVideo video;
    video.video = ToUtf16(arg_text(av[1]));
    video.soundtrack = ToUtf16(arg_text(av[2]));
    state.queued_videos.push_back(std::move(video));
    state.gvideo_status = 1;
    av[0] = Value::from_int(1);
  });

  // SF_StartAB(map[, background]): stages the arcade ships the script built
  // with CreateABShip/ConvertToABShip into a queued battle, raises GABStatus
  // and answers 1; the argumentless form answers the queue length
  // (source/script/aScriptFun.pas:61CEC0).  The background argument keeps its
  // int/string duality: an int is the background id, a string the map name.
  registry.add("StartAB", [&state](BuiltinArgumentList& av) {
    record_call(state, "StartAB");
    if (argument_count(av) == 0) {
      av[0] = Value::from_int(
          static_cast<int>(state.queued_arcade_battles.size()));
      return;
    }
    require_min_argc(argument_count(av), 1, "StartAB");
    QueuedArcadeBattle battle;
    battle.map_name = ToUtf16(arg_text(av[1]));
    if (argument_count(av) > 1) {
      if (av[2].kind() == ValueKind::Int) {
        battle.background_id = arg_int(av[2]);
      } else {
        battle.background_map_name = ToUtf16(arg_text(av[2]));
      }
    }
    battle.ships = state.take_staged_arcade_ships();
    state.queued_arcade_battles.push_back(std::move(battle));
    state.gab_status = 1;
    av[0] = Value::from_int(1);
  });

  // SF_CreateABShip(graph[, team[, health[, damage[, label[, reward]]]]]):
  // stages one arcade AI ship for the next StartAB and answers its handle;
  // reward -1 re-enables random rewards, any other value is the reward object
  // handle (source/script/aScriptFun.pas:61C740).  The port has no arcade
  // runtime here, so the record keeps the staged fields only.
  registry.add("CreateABShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CreateABShip");
    record_call(state, "CreateABShip");
    StagedArcadeShip staged;
    staged.spawn_graph_key = ToUtf16(arg_text(av[1]));
    staged.team = argument_count(av) > 1 ? arg_int(av[2]) : 0;
    staged.health_scale_percent =
        argument_count(av) > 2 ? arg_int(av[3]) : 100;
    staged.damage_scale_percent =
        argument_count(av) > 3 ? arg_int(av[4]) : 100;
    staged.script_label =
        argument_count(av) > 4 ? ToUtf16(arg_text(av[5])) : std::u16string{};
    staged.random_rewards_disabled = true;
    if (argument_count(av) > 5) {
      const std::uint32_t reward = arg_dword(av[6]);
      if (arg_int(av[6]) == -1) {
        staged.random_rewards_disabled = false;
      } else if (reward != 0) {
        staged.reward_object = reward;
      }
    }
    av[0] = Value::from_dword(state.stage_arcade_ship(std::move(staged)));
  });

  // SF_ConvertToABShip(ship[, team[, health[, damage[, label[, reward]]]]]):
  // stages an existing galaxy ship as an arcade AI copy for the next StartAB
  // and answers the staged handle (source/script/aScriptFun.pas:61C920).  The
  // original also hands the ship's weapons over; the port records the source
  // handle instead, since the arcade battle runtime is not reachable here.
  registry.add("ConvertToABShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ConvertToABShip");
    record_call(state, "ConvertToABShip");
    ShipInfo* ship = resolve_ship(state, av[1]);
    StagedArcadeShip staged;
    if (ship != nullptr) {
      staged.source_ship = ship->handle;
      staged.spawn_graph_key = ship->type_name;
    }
    staged.team = argument_count(av) > 1 ? arg_int(av[2]) : 0;
    staged.health_scale_percent =
        argument_count(av) > 2 ? arg_int(av[3]) : 100;
    staged.damage_scale_percent =
        argument_count(av) > 3 ? arg_int(av[4]) : 100;
    staged.script_label =
        argument_count(av) > 4 ? ToUtf16(arg_text(av[5])) : std::u16string{};
    staged.random_rewards_disabled = true;
    if (argument_count(av) > 5) {
      const std::uint32_t reward = arg_dword(av[6]);
      if (arg_int(av[6]) == -1) {
        staged.random_rewards_disabled = false;
      } else if (reward != 0) {
        staged.reward_object = reward;
      }
    }
    av[0] = Value::from_dword(state.stage_arcade_ship(std::move(staged)));
  });

  // SF_StartRobots(map, start, success, failure, place[, prefix]): queues a
  // planetary battle, prefixing the start text (621 by default) and raising
  // GRobotStatus; the argumentless form answers the queue length
  // (source/script/aScriptFun.pas:61D078).
  registry.add("StartRobots", [&state](BuiltinArgumentList& av) {
    record_call(state, "StartRobots");
    if (argument_count(av) == 0) {
      av[0] = Value::from_int(
          static_cast<int>(state.queued_planetary_battles.size()));
      return;
    }
    require_min_argc(argument_count(av), 5, "StartRobots");
    QueuedPlanetaryBattle battle;
    battle.map_name = ToUtf16(arg_text(av[1]));
    battle.start_text = ToUtf16(arg_text(av[2]));
    battle.success_text = ToUtf16(arg_text(av[3]));
    battle.failure_text = ToUtf16(arg_text(av[4]));
    battle.place_text = ToUtf16(arg_text(av[5]));
    battle.start_text = (argument_count(av) > 5 ? ToUtf16(arg_text(av[6]))
                                                : std::u16string{u"621"}) +
                        battle.start_text;
    state.queued_planetary_battles.push_back(std::move(battle));
    state.grobot_status = 1;
    av[0] = Value::from_int(0);
  });

  // SF_PlayerQuestInProgress([planet]): 1 while the player carries a quest,
  // optionally bound to the given planet, that has not succeeded
  // (source/script/aScriptFun.pas:62E224).
  registry.add("PlayerQuestInProgress", [&state](BuiltinArgumentList& av) {
    record_call(state, "PlayerQuestInProgress");
    av[0] = Value::from_int(0);
    const std::uint32_t planet =
        argument_count(av) > 0 ? arg_dword(av[1]) : 0;
    for (const PlayerQuest& quest : state.player_quests) {
      if (quest.successful) {
        continue;
      }
      if (planet != 0 && quest.planet != planet) {
        continue;
      }
      av[0] = Value::from_int(1);
      return;
    }
  });

  // SF_ScriptRun(star, planet, name): restarts or starts the named script; 1
  // when it is running afterwards (source/script/aScriptFun.pas:61C268).  The
  // port has no script-host registry keyed by file name, so it only records
  // the request and answers 0, the original's "not running" answer.
  registry.add("ScriptRun", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ScriptRun");
    record_call(state, "ScriptRun");
    (void)av;
    av[0] = Value::from_int(0);
  });

  // SF_DAddText(text): appends to the docked/planet dialog text the script is
  // building (source/script/aScriptFun.pas:60D5A4).  The port keeps one
  // buffer: the docked/planet distinction belongs to the talk screens it does
  // not model, and the original also folds <clr>/<clrEnd> into color tags.
  registry.add("DAddText", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "DAddText");
    record_call(state, "DAddText");
    state.dialog_text += ToUtf16(expand_color_shortcuts(arg_text(av[1])));
  });

  // SF_StateIs(ship, state...): 1 when the ship's script state name matches any
  // argument.
  registry.add("StateIs", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "StateIs");
    record_call(state, "StateIs");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr || ship->script_state_name.empty()) {
      return;
    }
    const int argc = static_cast<int>(argument_count(av));
    for (int i = 2; i <= argc; ++i) {
      if (ship->script_state_name == ToUtf16(arg_text(av[i]))) {
        av[0] = Value::from_int(1);
        return;
      }
    }
  });

  // D49 SF_BuildListOfQuestPossibleLocations(list, star, min, max[, exclude...]):
  // rewrites the array to the coalition stars in the distance band that are not
  // in battle, not the Keller target, constellation-visible, not excluded, host no
  // Kling and are not the order target of a Kling in a Dominator star.
  registry.add("BuildListOfQuestPossibleLocations",
               [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4,
                     "BuildListOfQuestPossibleLocations");
    record_call(state, "BuildListOfQuestPossibleLocations");
    std::shared_ptr<srhd::script::ArrayData> list;
    if (av[1].kind() == ValueKind::Empty) {
      list = std::make_shared<srhd::script::ArrayData>();
    } else {
      list = array_argument(av[1], "BuildListOfQuestPossibleLocations");
    }
    list->clear();
    av[0] = Value::from_int(0);
    const StarInfo* star = resolve_star(state, av[2]);
    if (star == nullptr) {
      return;
    }
    const int min_distance = arg_int(av[3]);
    const int max_distance = arg_int(av[4]);
    const int argc = static_cast<int>(argument_count(av));
    const std::vector<StarDistanceEntry> distances =
        star_distances(state, *star);
    for (std::size_t i = 1; i < distances.size(); ++i) {
      if (distances[i].distance > max_distance) {
        break;
      }
      if (distances[i].distance < min_distance) {
        continue;
      }
      const StarInfo* candidate = state.StarFor(distances[i].handle);
      if (candidate == nullptr ||
          candidate->control_faction != k_star_faction_coalition ||
          !candidate->custom_faction.empty() || candidate->battle != 0 ||
          state.keller_target_star == distances[i].handle) {
        continue;
      }
      const ConstellationInfo* constellation =
          state.ConstellationFor(candidate->constellation);
      if (constellation == nullptr || !constellation->visible) {
        continue;
      }
      bool allowed = true;
      for (int j = 5; j <= argc; ++j) {
        if (arg_dword(av[j]) == distances[i].handle) {
          allowed = false;
          break;
        }
      }
      if (allowed) {
        list->items.push_back(Value::from_dword(distances[i].handle));
      }
    }
    // Drop stars that host any Kling.
    for (std::size_t i = list->items.size(); i-- > 0;) {
      const std::uint32_t handle = arg_dword(list->items[i]);
      for (const std::uint32_t ship_handle : ships_in_star(state, handle)) {
        const ShipInfo* ship = state.ShipFor(ship_handle);
        if (ship != nullptr &&
            ship->type_id == static_cast<std::uint32_t>(k_ship_type_kling)) {
          list->items.erase(list->items.begin() +
                            static_cast<std::ptrdiff_t>(i));
          break;
        }
      }
    }
    // Drop stars targeted by a Kling sitting in a Dominator star.
    for (const StarInfo& source : state.stars) {
      if (source.control_faction != k_star_faction_dominators) {
        continue;
      }
      for (const std::uint32_t ship_handle : ships_in_star(state, source.handle)) {
        const ShipInfo* ship = state.ShipFor(ship_handle);
        if (ship == nullptr ||
            ship->type_id != static_cast<std::uint32_t>(k_ship_type_kling)) {
          continue;
        }
        const StarInfo* target = state.StarFor(ship->order_target);
        if (target == nullptr) {
          continue;
        }
        for (std::size_t k = list->items.size(); k-- > 0;) {
          if (arg_dword(list->items[k]) == target->handle) {
            list->items.erase(list->items.begin() +
                              static_cast<std::ptrdiff_t>(k));
          }
        }
      }
    }
    const int count = static_cast<int>(list->items.size());
    av[0] = Value::from_int(count);
    if (count == 0) {
      list->items.push_back(Value());
    }
  });

  // D51 SF_HullDamageSuspectibility(ship|hull, damageKind): Round(GetFragilityFactor
  // of one damage kind * 100), 0 when the tables are not loaded or the hull is nil.
  registry.add("HullDamageSuspectibility", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "HullDamageSuspectibility");
    record_call(state, "HullDamageSuspectibility");
    av[0] = Value::from_int(0);
    if (!state.hull_fragility_tables.has_value()) {
      return;
    }
    const std::uint32_t handle = arg_dword(av[1]);
    ScriptItemObject* hull = nullptr;
    if (const ShipInfo* ship = state.ShipFor(handle)) {
      hull = state.ItemObjectFor(ship->equipped_hull);
    } else if (ScriptItemObject* item = resolve_item(state, av[1]);
               item != nullptr &&
               static_cast<std::int32_t>(item->item_type) == k_item_type_hull) {
      hull = item;
    }
    if (hull == nullptr || hull->freed) {
      return;
    }
    const int kind = arg_int(av[2]);
    if (kind < 0 || kind > 31) {
      return;
    }
    item::HullFragilityFields fields;
    fields.hull_type = hull->hull_type;
    fields.tech_level = hull->level;
    fields.owner = static_cast<std::int32_t>(hull->owner);
    fields.pirate_built = hull->pirate_built;
    fields.hull_series = hull->hull_series;
    fields.micro_module_index = hull->micro_module_index;
    fields.special_module_index = hull->special_module_index;
    std::vector<item::ExtraSpecialCount> extras;
    extras.reserve(hull->extra_specials.size());
    for (const ScriptItemObject::ExtraSpecial& entry : hull->extra_specials) {
      extras.push_back(
          item::ExtraSpecialCount{entry.module_index_plus_one, entry.count});
    }
    fields.extra_specials = extras.empty() ? nullptr : extras.data();
    fields.extra_special_count = extras.size();
    const double factor = item::hull_fragility(
        fields, 1u << kind, *state.hull_fragility_tables);
    av[0] = Value::from_int(delphi_round(factor * 100.0));
  });

  // D52 achievements (inert: the port has no achievement system), TalkByAI and
  // the small ship accessors.
  for (const char* achievement :
       {"GetAchievementCOALLITION", "GetAchievementGIRLSHIRE",
        "GetAchievementGIRLSQUEST", "GetAchievementHULL",
        "GetAchievementPIRATEWIN", "GetAchievementSHU"}) {
    const std::string name = achievement;
    registry.add(name, [&state, name](BuiltinArgumentList& av) {
      record_call(state, name);
      (void)av;
    });
  }

  // SF_TalkByAI: TalkScripted.
  registry.add("TalkByAI", [&state](BuiltinArgumentList& av) {
    record_call(state, "TalkByAI");
    av[0] = Value::from_int(state.talk_scripted ? 1 : 0);
  });

  // SF_GetShipHomePlanet(ship): TShip.HomePlanet.
  registry.add("GetShipHomePlanet", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "GetShipHomePlanet");
    record_call(state, "GetShipHomePlanet");
    av[0] = Value::from_dword(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship != nullptr) {
      av[0] = Value::from_dword(ship->home_planet);
    }
  });

  // SF_ShipGroup(ship): the ship's group index, -1 when it has no binding.
  registry.add("ShipGroup", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipGroup");
    record_call(state, "ShipGroup");
    av[0] = Value::from_int(-1);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship != nullptr) {
      av[0] = Value::from_int(ship->group);
    }
  });

  // SF_ShipInCurScript(ship): HasScriptBindings.
  registry.add("ShipInCurScript", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipInCurScript");
    record_call(state, "ShipInCurScript");
    av[0] = Value::from_int(0);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship != nullptr) {
      av[0] = Value::from_int(ship->in_script ? 1 : 0);
    }
  });

  // D53 SF_OrderJumpHole(ship, hole[, absolute]): OrderJumpHole; the destination
  // is the hole end that matches the ship's current star.
  registry.add("OrderJumpHole", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "OrderJumpHole");
    record_call(state, "OrderJumpHole");
    ShipInfo* ship = resolve_ship(state, av[1]);
    const HoleInfo* hole = state.HoleFor(arg_dword(av[2]));
    if (ship == nullptr || hole == nullptr) {
      return;
    }
    const bool absolute = argument_count(av) > 2 && arg_int(av[3]) != 0;
    if (ship->speed <= 0) {
      order_none(*ship);
      return;
    }
    ship->order = k_order_jump_hole;
    ship->order_target = hole->handle;
    ship->order_absolute = absolute;
    if (static_cast<std::uint32_t>(ship->star) == hole->star1) {
      ship->order_destination_x = hole->position1_x;
      ship->order_destination_y = hole->position1_y;
      ship->order_data = 2;
    } else {
      ship->order_destination_x = hole->position2_x;
      ship->order_destination_y = hole->position2_y;
      ship->order_data = 0x10002u;
    }
  });

  // SF_HullDamage: 100 - Round(HullPoints / Weight * 100); Delphi Round is
  // round-half-to-even, so std::nearbyint matches it.  A hull without weight
  // data reports no damage.
  registry.add("HullDamage", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "HullDamage");
    record_call(state, "HullDamage");
    ShipInfo& ship = require_ship(state, av[1], "HullDamage");
    av[0] = Value::from_int(
        ship.hull_weight <= 0
            ? 0
            : 100 - static_cast<int>(
                        std::nearbyint(static_cast<double>(ship.hull_points) *
                                       100.0 / ship.hull_weight)));
  });

  // ---------------------------------------------------------------------
  // D21: the ship/galaxy builtins the mission scripts call.  The seven MS_*
  // containers of scripts.pkg reach for these before anything else, and each
  // one aborts its code with "Not fun:<name>" when it is missing.
  // ---------------------------------------------------------------------

  // SF_HaveProgramm: GetPlayer.HasProgram(index) reads ProgramCounts, which
  // SetProgramm writes.  The program index is a script variable holding an
  // integer, so the argument is taken as an int, not as a ship id.
  registry.add("HaveProgramm", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "HaveProgramm");
    record_call(state, "HaveProgramm");
    ShipInfo& player = require_ship(state, Value::from_dword(state.player_ship),
                                    "HaveProgramm");
    const int index = arg_int(av[1]);
    av[0] = Value::from_int(index >= 0 &&
                                    static_cast<std::size_t>(index) <
                                        player.program_counts.size() &&
                                    player.program_counts[index] > 0
                                ? 1
                                : 0);
  });

  // SF_SetProgramm: writes ProgramCounts[index] and reports the previous
  // "has program" answer, exactly like the Pascal original.
  registry.add("SetProgramm", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "SetProgramm");
    record_call(state, "SetProgramm");
    ShipInfo& player = require_ship(state, Value::from_dword(state.player_ship),
                                    "SetProgramm");
    const int index = arg_int(av[1]);
    if (index < 0) {
      av[0] = Value::from_int(0);
      return;
    }
    const std::size_t slot = static_cast<std::size_t>(index);
    if (player.program_counts.size() <= slot) {
      player.program_counts.resize(slot + 1, 0);
    }
    av[0] = Value::from_int(player.program_counts[slot] > 0 ? 1 : 0);
    player.program_counts[slot] = arg_int(av[2]);
  });

  // SF_ShipInHyperSpace: Ship.InHyperspace; with the second argument set the
  // check walks Ship.DockedTo up to the ship that actually flies.
  registry.add("ShipInHyperSpace", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipInHyperSpace");
    record_call(state, "ShipInHyperSpace");
    ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_int(0);
    if (ship == nullptr) {
      return;
    }
    if (argument_count(av) > 1 && arg_int(av[2]) != 0) {
      while (ship->docked_to != 0) {
        ShipInfo* parent = state.FindShip(ship->docked_to);
        if (parent == nullptr) {
          break;
        }
        ship = parent;
      }
    }
    av[0] = Value::from_int(ship->in_hyperspace ? 1 : 0);
  });

  // SF_EtherIdAdd: CurrentScript.EtherIds.Add(key).
  registry.add("EtherIdAdd", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "EtherIdAdd");
    record_call(state, "EtherIdAdd");
    EtherEntry entry;
    entry.key = ToUtf16(arg_text(av[1]));
    state.ethers.push_back(entry);
  });

  // SF_ShipInScript: HasScriptBindings or a queued AbsoluteScriptOrder.
  registry.add("ShipInScript", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipInScript");
    record_call(state, "ShipInScript");
    ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_int(ship != nullptr &&
                                    (ship->in_script ||
                                     ship->absolute_script_order > 0)
                                ? 1
                                : 0);
  });

  // SF_OrderLock: reads/writes Ship.AbsoluteScriptOrder.
  registry.add("OrderLock", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "OrderLock");
    record_call(state, "OrderLock");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      av[0] = Value::from_int(0);
      return;
    }
    av[0] = Value::from_int(ship->absolute_script_order);
    if (argument_count(av) > 1) {
      ship->absolute_script_order = arg_int(av[2]);
    }
  });

  // SF_OrderJump: queues a jump to a star.  The port has no path overlay, so
  // the observable part is the destination: the ship leaves its planet and
  // its star becomes the target.
  registry.add("OrderJump", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "OrderJump");
    record_call(state, "OrderJump");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const std::int32_t target = static_cast<std::int32_t>(arg_dword(av[2]));
    ship->star = target;
    ship->planet = -1;
    ship->in_space = false;
  });

  // SF_ShipIsPartner: Ship.PartnerShip, or the remaining partnership days
  // when the second argument is non-zero.
  registry.add("ShipIsPartner", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipIsPartner");
    record_call(state, "ShipIsPartner");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    av[0] = argument_count(av) > 1 && arg_int(av[2]) != 0
                ? Value::from_int(ship->partnership_days)
                : Value::from_dword(ship->partner);
  });

  // SF_ShipSetPartner: Ship.PartnerShip := partner.  The Pascal original also
  // moves the ship between the player's pirate-partner lists; the port keeps
  // only the link itself.
  // SF_ShipSetPartner(ship, partner, days): Ship.PartnerShip and
  // Ship.PartnershipDaysRemaining.  The TPirate.PiratePartners bookkeeping of
  // the original needs the player's partner list, which the port has no copy
  // of, so only the two ship fields are written.
  registry.add("ShipSetPartner", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 3, "ShipSetPartner");
    record_call(state, "ShipSetPartner");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    ship->partner = arg_dword(av[2]);
    ship->partnership_days = arg_int(av[3]);
  });

  // SF_RelationToRanger: TPlanet/TShip.RangerRelations[ranger]; the optional
  // third argument clamps the value into 0..100.  Ships and planets share the
  // per-ranger table, so the first argument is resolved both ways.
  registry.add("RelationToRanger",
               [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "RelationToRanger");
    record_call(state, "RelationToRanger");
    const int ranger = arg_int(av[2]);
    std::vector<std::int32_t>* relations =
        ranger < 0 ? nullptr : ranger_relations_of(state, av[1]);
    if (relations == nullptr) {
      av[0] = Value::from_int(0);
      return;
    }
    if (relations->size() <= static_cast<std::size_t>(ranger)) {
      relations->resize(static_cast<std::size_t>(ranger) + 1, 0);
    }
    av[0] = Value::from_int((*relations)[ranger]);
    if (argument_count(av) > 2) {
      int value = arg_int(av[3]);
      value = value < 0 ? 0 : (value > 100 ? 100 : value);
      (*relations)[ranger] = value;
    }
  });

  // SF_GetShipPirateRank: TNormalShip.PirateRank.
  registry.add("GetShipPirateRank", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "GetShipPirateRank");
    record_call(state, "GetShipPirateRank");
    ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_dword(
        ship == nullptr ? 0 : static_cast<std::uint32_t>(ship->pirate_rank));
  });

  // SF_PlanetPirateClan: the MainPiratePlanet of the galaxy.
  registry.add("PlanetPirateClan", [&state](BuiltinArgumentList& av) {
    record_call(state, "PlanetPirateClan");
    av[0] = Value::from_dword(state.main_pirate_planet);
  });

  // SF_CoalitionDefeated: Galaxy.CoalitionDefeatedTurn; passing 1 stamps the
  // current turn, passing 0 clears it.
  registry.add("CoalitionDefeated", [&state](BuiltinArgumentList& av) {
    record_call(state, "CoalitionDefeated");
    av[0] = Value::from_int(state.coalition_defeated_turn != 0 ? 1 : 0);
    if (argument_count(av) > 0) {
      state.coalition_defeated_turn =
          arg_int(av[1]) != 0 ? state.turn : 0;
    }
  });

  // SF_Rnd: NextRandomIntRange(low, high[, seed]).  The port has no copy of
  // Galaxy.RandomState, so the state carries its own LCG; an explicit seed
  // argument replaces it for that single call, like the Pascal original.
  registry.add("Rnd", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "Rnd");
    record_call(state, "Rnd");
    const int low = arg_int(av[1]);
    const int high = arg_int(av[2]);
    // D10b: NextRandomIntRange (aMyFunction.pas:238).  The chaotic custom rule
    // leaves the seed unchanged and draws from the Delphi Random() stream,
    // which the port models with its own random_state.
    if (state.chaotic_random) {
      const int span = high >= low ? high - low + 1 : low - high + 1;
      const int base = high >= low ? low : high;
      std::uint32_t seed = static_cast<std::uint32_t>(state.random_state);
      seed = seed * 1103515245u + 12345u;
      state.random_state = static_cast<std::int32_t>(seed);
      av[0] = Value::from_int(
          base + static_cast<int>((seed >> 5) % static_cast<std::uint32_t>(span)));
      return;
    }
    if (argument_count(av) > 2) {
      std::uint32_t seed = arg_dword(av[3]);
      av[0] = Value::from_int(
          srhd::core::random_int_range(low, high, seed));
      return;
    }
    std::uint32_t seed = static_cast<std::uint32_t>(state.random_state);
    // AdvanceIntegerRandomSeed (aMyFunction.pas:221).
    const std::uint32_t old_seed = seed;
    seed = seed * 7981u + 567u + seed / 7981u;
    if (seed == old_seed) {
      seed = seed * 7281u + 517u + seed / 7181u;
    }
    state.random_state = static_cast<std::int32_t>(seed);
    const int span = high > low ? high - low + 1 : low - high + 1;
    const int base = high > low ? low : high;
    av[0] = Value::from_int(base + static_cast<int>(seed % static_cast<std::uint32_t>(span)));
  });

  // SF_RobotSupport: RobotInterface.Support() == 0.
  registry.add("RobotSupport", [&state](BuiltinArgumentList& av) {
    record_call(state, "RobotSupport");
    av[0] = Value::from_int(state.robot_support ? 1 : 0);
  });

  // SF_NoDropToShip: Ship.NoDrop.
  registry.add("NoDropToShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "NoDropToShip");
    record_call(state, "NoDropToShip");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      av[0] = Value::from_int(0);
      return;
    }
    av[0] = Value::from_int(ship->no_drop ? 1 : 0);
    if (argument_count(av) > 1) {
      ship->no_drop = arg_int(av[2]) != 0;
    }
  });

  // SF_NoScanToShip/SF_NoTalkToShip: with no ship argument (or a small
  // integer) they read/write GetPlayer.ScanLocked/TalkLocked, otherwise the
  // per-ship flag.
  auto lock_flag = [&state](BuiltinArgumentList& av, const char* name,
                            bool ShipInfo::*flag, bool* player_flag) {
    record_call(state, name);
    if (argument_count(av) == 0) {
      av[0] = Value::from_int(*player_flag ? 1 : 0);
      return;
    }
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      av[0] = Value::from_int(*player_flag ? 1 : 0);
      *player_flag = arg_int(av[1]) != 0;
      return;
    }
    av[0] = Value::from_int(ship->*flag ? 1 : 0);
    if (argument_count(av) > 1) {
      ship->*flag = arg_int(av[2]) != 0;
    }
  };

  registry.add("NoScanToShip",
               [lock_flag, &state](BuiltinArgumentList& av) {
                 lock_flag(av, "NoScanToShip", &ShipInfo::no_scan,
                           &state.scan_locked);
               });
  registry.add("NoTalkToShip",
               [lock_flag, &state](BuiltinArgumentList& av) {
                 lock_flag(av, "NoTalkToShip", &ShipInfo::no_talk,
                           &state.talk_locked);
               });

  // SF_CoordX/SF_CoordY/ShipSetCoords: Ship.Position.  The Pascal originals
  // dispatch over ships, items, script places, planets, stars and asteroids;
  // the port only has ship positions, so the other objects report 0.
  registry.add("CoordX", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CoordX");
    record_call(state, "CoordX");
    ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_int(ship == nullptr ? 0 : ship->x);
    if (ship != nullptr && argument_count(av) > 1) {
      ship->x = arg_int(av[2]);
    }
  });
  registry.add("CoordY", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CoordY");
    record_call(state, "CoordY");
    ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_int(ship == nullptr ? 0 : ship->y);
    if (ship != nullptr && argument_count(av) > 1) {
      ship->y = arg_int(av[2]);
    }
  });
  registry.add("ShipSetCoords", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ShipSetCoords");
    record_call(state, "ShipSetCoords");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    ship->x = arg_int(av[2]);
    ship->y = arg_int(av[3]);
  });

  // SF_ShipTypeN: Ship.TypeId, the numeric half of SF_ShipType.
  registry.add("ShipTypeN", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipTypeN");
    record_call(state, "ShipTypeN");
    ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_dword(ship == nullptr ? 0 : ship->type_id);
  });

  // SF_ShipDestroyType(kind): queues DestroyQueued for the ships of that
  // type.  The port ships no ShipTypeNames table, so the kind is compared
  // against ShipInfo::type_id directly.
  registry.add("ShipDestroyType", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShipDestroyType");
    record_call(state, "ShipDestroyType");
    const std::uint32_t kind = arg_dword(av[1]);
    for (auto& ship : state.ships) {
      if (ship.type_id == kind) {
        ship.destroy_queued = true;
      }
    }
  });

  // SF_GalaxyStar(index): Galaxy.Stars[index] as a handle, 0 when out of
  // range.
  registry.add("GalaxyStar", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "GalaxyStar");
    record_call(state, "GalaxyStar");
    const int index = arg_int(av[1]);
    av[0] = Value::from_dword(
        index < 0 || static_cast<std::size_t>(index) >= state.stars.size()
            ? 0
            : state.stars[static_cast<std::size_t>(index)].handle);
  });

  // SF_GalaxyShipId: Galaxy.NextShipId, the id the next ship gets.
  registry.add("GalaxyShipId", [&state](BuiltinArgumentList& av) {
    record_call(state, "GalaxyShipId");
    av[0] = Value::from_int(static_cast<int>(state.next_ship_id));
  });

  // SF_GalaxyTechLevel: TGalaxy.TechLevel, the galaxy-wide technology level the
  // equipment generators clamp their results against.  Read-only: the original
  // recomputes it in RefreshTechLevel (source/game/aGalaxy.pas:8273) during the
  // turn, and the port has no turn simulation to drive that, so a script reads
  // back what the save state or an earlier turn left there.
  registry.add("GalaxyTechLevel", [&state](BuiltinArgumentList& av) {
    av[0] = Value::from_int(state.galaxy_tech_level);
  });

  // SF_GalaxyDiffLevels([index]): one difficulty entry as (level + 1) * 50, or
  // the mean over all eight (Round(total * 0.125)) without an index
  // (source/script/aScriptFun.pas:8758).  TGalaxyDifficultyIndex masks the
  // argument to 0..7.
  registry.add("GalaxyDiffLevels", [&state](BuiltinArgumentList& av) {
    if (argument_count(av) > 0) {
      const int index = arg_int(av[1]) & 7;
      av[0] = Value::from_int((state.difficulty_levels[static_cast<std::size_t>(index)] + 1) * 50);
      return;
    }
    int total = 0;
    for (const std::uint8_t level : state.difficulty_levels) {
      total += (level + 1) * 50;
    }
    av[0] = Value::from_int(delphi_round(total * 0.125));
  });

  // SF_GalaxyMoney(kind[, owner]): the five ComputeScaled*Money formulas of
  // aGalaxy.pas:8744-8783 over AverageRangerCapital and the owner's fuel price
  // factor, each soft-capped with the (x - cap) * 0.3 + cap tail.  Kinds:
  // 0 Mini, 1 Small, 2 Average, 3 Big, 4 Huge; anything else raises.
  registry.add("GalaxyMoney", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "GalaxyMoney");
    record_call(state, "GalaxyMoney");
    const int kind = arg_int(av[1]);
    int owner = static_cast<int>(k_owner_human);
    if (argument_count(av) >= 2) {
      owner = arg_int(av[2]);
    }
    static constexpr double k_kinds[5] = {0.01, 1.0 / 65.0, 0.025, 0.04,
                                          1.0 / 15.0};
    static constexpr std::int32_t k_caps[5] = {250, 1000, 5000, 10000, 25000};
    if (kind < 0 || kind > 4) {
      throw ScriptError("Error.Script SF_GalaxyMoney");
    }
    double money = static_cast<double>(state.economy.average_ranger_capital) *
                   k_kinds[kind] *
                   srhd::game::economy::owner_fuel_price_factor(owner);
    std::int32_t result = delphi_round(money);
    if (result > k_caps[kind]) {
      result = delphi_round((result - k_caps[kind]) * 0.3) + k_caps[kind];
    }
    av[0] = Value::from_int(result);
  });

  // SF_GotoGov: GetPlayer.PendingDockDialogue, the ruins/government dialogue the
  // game opens for the current docking target after a turn.  The original checks
  // no argument at all, so GotoGov() with none still answers.
  registry.add("GotoGov", [&state](BuiltinArgumentList& av) {
    av[0] = Value::from_int(state.pending_dock_dialogue);
    if (argument_count(av) >= 1) {
      state.pending_dock_dialogue = arg_int(av[1]);
    }
  });

  // SF_StarShips(star[, index]): the ship count of a star, or the handle of
  // its index-th ship.
  registry.add("StarShips", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "StarShips");
    record_call(state, "StarShips");
    const StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      av[0] = Value::from_int(0);
      return;
    }
    std::vector<const ShipInfo*> ships;
    for (const auto& ship : state.ships) {
      if (ship.star == static_cast<std::int32_t>(star->handle)) {
        ships.push_back(&ship);
      }
    }
    if (argument_count(av) == 1) {
      av[0] = Value::from_int(static_cast<int>(ships.size()));
      return;
    }
    const int index = arg_int(av[2]);
    av[0] = Value::from_dword(
        index >= 0 && static_cast<std::size_t>(index) < ships.size()
            ? ships[static_cast<std::size_t>(index)]->handle
            : 0);
  });

  // SF_PlanetToStar: TPlanet.CurrentStar.
  registry.add("PlanetToStar", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "PlanetToStar");
    record_call(state, "PlanetToStar");
    const PlanetInfo* planet = resolve_planet(state, av[1]);
    av[0] = Value::from_dword(planet == nullptr
                                  ? 0
                                  : static_cast<std::uint32_t>(planet->star));
    // planet->star already stores the star handle (D22).
  });

  // SF_NearCivilPlanet(ship): the closest owned planet of the ship's star.
  // The port stores no planet coordinates, so the first owned planet of that
  // star wins, which matches the original for single-planet systems.
  registry.add("NearCivilPlanet", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "NearCivilPlanet");
    record_call(state, "NearCivilPlanet");
    const ShipInfo* ship = resolve_ship(state, av[1]);
    av[0] = Value::from_dword(0);
    if (ship == nullptr) {
      return;
    }
    for (const auto& planet : state.planets) {
      if (planet.owner != 6 && planet.star == ship->star) {
        av[0] = Value::from_dword(planet.handle);
        return;
      }
    }
  });

  // SF_PlanetOwner: TPlanet.OwnerId.  A write also runs TPlanet.UpdateOwnerFlags,
  // the one flag the planet derives from its owner, so the port keeps
  // coalition_owned in step with owner.
  registry.add("PlanetOwner", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetOwner");
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_int(static_cast<std::int32_t>(planet->owner));
    if (argument_count(av) > 1) {
      planet->owner = static_cast<std::uint32_t>(arg_int(av[2]));
      update_planet_owner_flags(*planet);
    }
  });

  // SF_PlanetRace: TPlanet.RaceId, which the scripts read to pick race-specific
  // dialogue.  Nothing in the port recomputes it, so it answers whatever a
  // creator or a script wrote.
  registry.add("PlanetRace", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "PlanetRace");
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    av[0] = Value::from_int(planet->race);
    if (argument_count(av) > 1) {
      planet->race = arg_int(av[2]);
    }
  });

  // SF_StarOwner: TStar.ControlFaction (TStarFaction: sfCoalition 0,
  // sfDominators 1, sfPirates 2).  The original resets the result to 0 before
  // resolving the star, so a nil argument answers 0 rather than raising.
  registry.add("StarOwner", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "StarOwner");
    av[0] = Value::from_int(0);
    StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    av[0] = Value::from_int(star->control_faction);
    if (argument_count(av) > 1) {
      star->control_faction = arg_int(av[2]);
    }
  });

  // SF_NoComeKlingToStar: TStar.NoComeKling, the flag that keeps a star out of
  // the Kling travel network.
  registry.add("NoComeKlingToStar", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "NoComeKlingToStar");
    StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    av[0] = Value::from_int(star->no_come_kling ? 1 : 0);
    if (argument_count(av) > 1) {
      star->no_come_kling = arg_int(av[2]) != 0;
    }
  });

  // SF_StarPlanets: the planets of a star.  One argument gives the count, two
  // give the handle of the planet at the index and answer nil when it is out of
  // range.  A nil star leaves the result untouched, like the original.
  registry.add("StarPlanets", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "StarPlanets");
    const StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    const std::vector<std::uint32_t> planets = star_planet_handles(state, *star);
    if (argument_count(av) == 1) {
      av[0] =
          Value::from_int(static_cast<std::int32_t>(planets.size()));
      return;
    }
    const std::int32_t index = arg_int(av[2]);
    if (index >= 0 && static_cast<std::size_t>(index) < planets.size()) {
      av[0] = Value::from_dword(planets[static_cast<std::size_t>(index)]);
    } else {
      av[0] = Value::from_dword(0);
    }
  });

  // D32 star roster and neighbourhood.  GalaxyStars answers the star count; the
  // StarNearbyStars pair reads TStar.StarDistances, the all-stars list sorted by
  // rounded distance with Self first at distance zero; DistToNearestEnemySystem
  // walks that list to the first Dominator or custom-faction star; and
  // StarCustomFaction reads and writes TStar.Status.CustomFaction.

  // SF_GalaxyStars: Galaxy.Stars.Count, declared without an argument check.
  registry.add("GalaxyStars", [&state](BuiltinArgumentList& av) {
    record_call(state, "GalaxyStars");
    av[0] = Value::from_int(static_cast<int>(state.stars.size()));
  });

  // SF_StarNearbyStars(star, index): StarDistances[index].Star, or 0 for a nil
  // star or an index past the star count.
  registry.add("StarNearbyStars", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "StarNearbyStars");
    record_call(state, "StarNearbyStars");
    av[0] = Value::from_dword(0);
    StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    const int index = arg_int(av[2]);
    if (index < 0 || static_cast<std::size_t>(index) >= state.stars.size()) {
      return;
    }
    av[0] = Value::from_dword(
        star_distances(state, *star)[static_cast<std::size_t>(index)].handle);
  });

  // SF_StarNearbyStarsDist(star, index): StarDistances[index].Distance.
  registry.add("StarNearbyStarsDist", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "StarNearbyStarsDist");
    record_call(state, "StarNearbyStarsDist");
    av[0] = Value::from_int(0);
    StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    const int index = arg_int(av[2]);
    if (index < 0 || static_cast<std::size_t>(index) >= state.stars.size()) {
      return;
    }
    av[0] = Value::from_int(
        star_distances(state, *star)[static_cast<std::size_t>(index)].distance);
  });

  // SF_DistToNearestEnemySystem(star): the distance to the first Dominator or
  // custom-faction star in the neighbour list, or -1.  A nil star answers -1
  // where the original dereferences nil.
  registry.add("DistToNearestEnemySystem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "DistToNearestEnemySystem");
    record_call(state, "DistToNearestEnemySystem");
    av[0] = Value::from_int(-1);
    StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    for (const StarDistanceEntry& entry : star_distances(state, *star)) {
      const StarInfo* other = state.StarFor(entry.handle);
      if (other == nullptr) {
        continue;
      }
      if (other->control_faction == k_star_faction_dominators ||
          !other->custom_faction.empty()) {
        av[0] = Value::from_int(entry.distance);
        return;
      }
    }
  });

  // SF_StarCustomFaction(star[, faction]): TStar.Status.CustomFaction.  Writing
  // an empty string clears it; clearing leaves control_faction unchanged because
  // ResetControlFaction is not modelled.
  registry.add("StarCustomFaction", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "StarCustomFaction");
    record_call(state, "StarCustomFaction");
    av[0] = Value::from_string(std::string{});
    StarInfo* star = resolve_star(state, av[1]);
    if (star == nullptr) {
      return;
    }
    av[0] = Value::from_string(ToUtf8(star->custom_faction));
    if (argument_count(av) > 1) {
      star->custom_faction = ToUtf16(arg_text(av[2]));
    }
  });

  registry.add("IdToShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "IdToShip");
    record_call(state, "IdToShip");
    const std::uint32_t id = arg_dword(av[1]);
    for (const auto& ship : state.ships) {
      if (ship.galaxy_id == id &&
          (!ship.destroyed || (argument_count(av) > 1 && arg_int(av[2]) != 0))) {
        av[0] = Value::from_dword(ship.handle);
        return;
      }
    }
    av[0] = Value::from_dword(0);
  });

  registry.add("IdToPlanet", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "IdToPlanet");
    record_call(state, "IdToPlanet");
    const std::uint32_t id = arg_dword(av[1]);
    for (const auto& planet : state.planets) {
      if (planet.galaxy_id == id) {
        av[0] = Value::from_dword(planet.handle);
        return;
      }
    }
    av[0] = Value::from_dword(0);
  });

  // SF_BlazerLanding: Galaxy.BlazerLandingPlanetId.  The original also drops
  // the Blazer's weapon targets; the port keeps no weapons, so only the id
  // sticks.
  registry.add("BlazerLanding", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "BlazerLanding");
    record_call(state, "BlazerLanding");
    state.blazer_landing_planet = arg_dword(av[1]);
  });

  // SF_BlazerSelfDestruction/SF_KellerLeave/SF_Terron*: each stamps the
  // current turn on the matching Galaxy field; 0 means "never happened".
  registry.add("BlazerSelfDestruction", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "BlazerSelfDestruction");
    state.blazer_self_destruct_turn = state.turn;
  });

  registry.add("KellerKill", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "KellerKill");
    state.keller_finish_requested = true;
  });

  registry.add("KellerLeave", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "KellerLeave");
    state.keller_leave_turn = state.turn;
  });

  // SF_KellerNewResearch: Galaxy.KellerResearchTargetStarId.
  registry.add("KellerNewResearch", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "KellerNewResearch");
    record_call(state, "KellerNewResearch");
    state.keller_research_star = arg_dword(av[1]);
  });

  registry.add("TerronWeaponLock", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "TerronWeaponLock");
    state.terron_weapon_lock_turn = state.turn;
  });

  registry.add("TerronGrowLock", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "TerronGrowLock");
    state.terron_grow_lock_turn = state.turn;
  });

  registry.add("TerronLandingLock", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "TerronLandingLock");
    state.terron_landing_lock_turn = state.turn;
  });

  registry.add("TerronToStar", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "TerronToStar");
    state.terron_to_star_turn = state.turn;
  });

  // SF_Terron/SF_Keller/SF_Blazer: the matching special dominator ship handle
  // (source/script/aScriptFun.pas:12553,62E134,62E104).  The port keeps the id
  // on the state; a script sets it by assigning the binding's result store.
  registry.add("Terron", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "Terron");
    av[0] = Value::from_dword(state.terron_ship_id);
  });

  registry.add("Keller", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "Keller");
    av[0] = Value::from_dword(state.keller_ship_id);
  });

  registry.add("Blazer", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "Blazer");
    av[0] = Value::from_dword(state.blazer_ship_id);
  });

  // SF_ExtremalTakeOff: ScriptTakeoffRequested := True; the turn dispatcher
  // orders the player's ship to take off and clears the flag
  // (source/script/aScript.pas:646B10).
  registry.add("ExtremalTakeOff", [&state](BuiltinArgumentList& av) {
    (void)av;
    record_call(state, "ExtremalTakeOff");
    state.script_takeoff_requested = true;
  });

  // SF_ShipKillFactionInCurSystem(ship, kind[, value]): one
  // TNormalShip.CurrentSystemKills entry; kind -1 is Custom, 0..3 index
  // Normal/Dominator/Pirate/Custom, and a value writes it
  // (source/script/aScriptFun.pas:62EA50).  RefreshCurrentStanding is a no-op
  // in the port, so the write only moves the slot.  A non-ship handle (or a
  // ruins record) answers 0 without touching anything.
  registry.add("ShipKillFactionInCurSystem",
               [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipKillFactionInCurSystem");
    record_call(state, "ShipKillFactionInCurSystem");
    av[0] = Value::from_int(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    const int kind = arg_int(av[2]);
    std::int32_t* slot = nullptr;
    if (kind == -1) {
      slot = &ship->current_system_kills[3];
    } else if (kind >= 0 && kind <= 3) {
      slot = &ship->current_system_kills[static_cast<std::size_t>(kind)];
    } else {
      return;
    }
    av[0] = Value::from_int(*slot);
    if (argument_count(av) > 2) {
      *slot = arg_int(av[3]);
    }
  });

  // SF_BuyTranclucator: Planet.SpawnTranclucator returns the new ship.  The
  // port has no equipment table, so the spawned ship carries the planet's
  // star and nothing else.
  registry.add("BuyTranclucator", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "BuyTranclucator");
    record_call(state, "BuyTranclucator");
    PlanetInfo* planet = resolve_planet(state, av[1]);
    av[0] = Value::from_dword(0);
    if (planet == nullptr) {
      return;
    }
    const std::uint32_t ship = state.AddShip(u"Tranclucator", -1);
    ShipInfo& spawned = *state.ShipFor(ship);
    spawned.star = planet->star;
    spawned.planet = static_cast<std::int32_t>(planet->handle);
    av[0] = Value::from_dword(ship);
  });

  // SF_BuyDomikExtremal(planet[, kind[, series]]): spawns a dominator ship
  // for the script (source/script/aScriptFun.pas:61F0E0).  Without a kind the
  // planet picks one; with a kind the third argument temporarily sets the
  // star's dominator series.  The port has no dominator ship generator, so the
  // spawned record carries the kind and the series.
  registry.add("BuyDomikExtremal", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "BuyDomikExtremal");
    record_call(state, "BuyDomikExtremal");
    PlanetInfo* planet = resolve_planet(state, av[1]);
    av[0] = Value::from_dword(0);
    if (planet == nullptr) {
      return;
    }
    const std::uint32_t ship = state.AddShip(u"Dominator", -1);
    ShipInfo& spawned = *state.ShipFor(ship);
    spawned.type_id = static_cast<std::uint32_t>(k_ship_type_kling);
    spawned.owner = k_owner_dominator;
    spawned.star = planet->star;
    spawned.planet = static_cast<std::int32_t>(planet->handle);
    if (argument_count(av) >= 2) {
      spawned.kling_kind = arg_int(av[2]);
    }
    if (argument_count(av) >= 3) {
      spawned.dominator_series = arg_int(av[3]);
    }
    av[0] = Value::from_dword(ship);
  });

  // SF_Chameleon: the ship's graph swap.  Chameleon(ship, 'GraphName') reads
  // the current graph, any other name installs it, and the empty name clears
  // the chameleon.  A nil ship means the player.
  registry.add("Chameleon", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "Chameleon");
    record_call(state, "Chameleon");
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      ship = state.ShipFor(state.player_ship);
    }
    if (ship == nullptr) {
      return;
    }
    if (argument_count(av) < 2) {
      ship->script_chameleon = false;
      return;
    }
    const std::u16string graph = ToUtf16(arg_text(av[2]));
    if (graph.empty()) {
      ship->script_chameleon = false;
      return;
    }
    if (graph == u"GraphName") {
      av[0] = Value::from_string(ToUtf8(ship->graph_name));
      return;
    }
    ship->graph_name = graph;
    ship->script_chameleon = true;
  });

  // --- D22: object names and the dialog/item entry points -------------
  //
  // SF_Name/SF_ShortName read the object's name through the handle, which is
  // what makes the kind dispatch of the original work without a class
  // hierarchy: TShip.GetFullName prefixes the localized type name, every other
  // object answers with its own name, and an unknown handle answers
  // 'NameError' exactly like the original's fall-through.
  registry.add("Name", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "Name");
    record_call(state, "Name");
    av[0] = Value::from_string(ToUtf8(object_full_name(state, av[1])));
  });

  registry.add("ShortName", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 1, "ShortName");
    record_call(state, "ShortName");
    av[0] = Value::from_string(ToUtf8(object_short_name(state, av[1])));
  });

  // SF_SetName: TShip/TPlanet/TStar take .Name, TItem takes .NameOverride.
  // The port keeps one name per object record, so both forms write it and the
  // short name falls back to it.
  registry.add("SetName", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "SetName");
    record_call(state, "SetName");
    ScriptObject* object = state.ObjectAt(arg_dword(av[1]));
    if (object == nullptr) {
      throw ScriptError("Error.Script SetName: nil object");
    }
    object->name = ToUtf16(arg_text(av[2]));
    object->short_name.clear();
    if (object->kind == ScriptObjectKind::kShip) {
      if (ShipInfo* ship = state.ShipFor(arg_dword(av[1]))) {
        ship->name = object->name;
      }
    } else if (object->kind == ScriptObjectKind::kPlanet) {
      if (PlanetInfo* planet = state.PlanetFor(arg_dword(av[1]))) {
        planet->name = object->name;
      }
    } else if (object->kind == ScriptObjectKind::kStar) {
      if (StarInfo* star = state.StarFor(arg_dword(av[1]))) {
        star->name = object->name;
      }
    } else if (object->kind == ScriptObjectKind::kItem) {
      if (ScriptItemInfo* item = state.ItemFor(arg_dword(av[1]))) {
        item->name = object->name;
      }
    }
  });

  // SF_Dialog(id, objects...): the partial form of the original.  The port has
  // no star map screen and no talk dialog runner, so the builtin records the
  // dialog id and the call instead of running the dialog; it answers 1 when the
  // id is non-zero (or at least one object argument is present) and every
  // object resolves, 0 otherwise.  Dialog(0) is the no-op of the original.
  registry.add("Dialog", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "Dialog");
    record_call(state, "Dialog");
    av[0] = Value::from_int(0);
    // argument_count excludes the result slot, so the object arguments are
    // av[2..count]; Count := Length(av) - 2 of the original is count - 1.
    const std::size_t count = argument_count(av);
    const std::int32_t id = arg_int(av[1]);
    if (count < 2) {
      return;
    }
    if (count == 2 && id == 0) {
      return;
    }
    for (std::size_t index = 2; index <= count; ++index) {
      if (state.ObjectAt(arg_dword(av[index])) == nullptr) {
        return;
      }
    }
    av[0] = Value::from_int(1);
    state.current_dialog = id;
  });

  // SF_UselessItemCreate(name, script_item, place): TUselessItem.Create bound
  // to a script item and a place.  The port keeps no positions, so the item is
  // registered under its name and the two handles are recorded; the place
  // argument is a plain 1-based index into ScriptFunState::places.
  registry.add("UselessItemCreate", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 3, "UselessItemCreate");
    record_call(state, "UselessItemCreate");
    const std::u16string name = ToUtf16(arg_text(av[1]));
    const std::int32_t script_item = static_cast<std::int32_t>(arg_dword(av[2]));
    const std::int32_t place = arg_int(av[3]);
    if (place < 1 || static_cast<std::size_t>(place) > state.places.size()) {
      throw ScriptError("Error.Script UselessItemCreate place");
    }
    const std::uint32_t handle = state.AddItem(name);
    ScriptItemInfo& item = *state.ItemFor(handle);
    item.script_item = script_item;
    item.place = place;
    av[0] = Value::from_dword(handle);
  });

  // SF_ArrayDim(array): the cell count.  Named cells count too, since the
  // original keeps them in the same list.
  registry.add("ArrayDim", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ArrayDim");
    record_call(state, "ArrayDim");
    const std::shared_ptr<srhd::script::ArrayData> data =
        array_argument(av[1], "ArrayDim");
    av[0] = Value::from_int(static_cast<int>(data->size()));
  });

  // SF_ArrayAdd(array, value[, name]): appends one cell and returns the new
  // count.  A named cell lands in ArrayData::named and is only reachable by
  // name, unlike the original's single ordered list.
  registry.add("ArrayAdd", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ArrayAdd");
    record_call(state, "ArrayAdd");
    const std::shared_ptr<srhd::script::ArrayData> data =
        array_argument(av[1], "ArrayAdd");
    const Value value = av[2];
    if (argument_count(av) > 2) {
      data->named[arg_text(av[3])] = value;
    } else {
      data->items.push_back(value);
    }
    av[0] = Value::from_int(static_cast<int>(data->size()));
  });

  // SF_ArrayDelete(array, index|string): drops one cell by position or by name
  // and returns the new count; an out-of-range index is ignored.
  registry.add("ArrayDelete", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ArrayDelete");
    record_call(state, "ArrayDelete");
    const std::shared_ptr<srhd::script::ArrayData> data =
        array_argument(av[1], "ArrayDelete");
    if (is_string(av[2])) {
      data->named.erase(arg_text(av[2]));
    } else {
      const int index = arg_int(av[2]);
      if (index >= 0 && static_cast<std::size_t>(index) < data->items.size()) {
        data->items.erase(data->items.begin() + index);
      }
    }
    av[0] = Value::from_int(static_cast<int>(data->size()));
  });

  // SF_ArrayClear(array): empties the array.  The original leaves one empty
  // placeholder cell behind, so the port does the same to keep ArrayDim at one
  // after a clear.
  registry.add("ArrayClear", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ArrayClear");
    record_call(state, "ArrayClear");
    const std::shared_ptr<srhd::script::ArrayData> data =
        array_argument(av[1], "ArrayClear");
    data->clear();
    data->items.push_back(Value());
  });

  // SF_ArrayFind(array, value): the position of the first cell of the same
  // kind that compares equal, or -1.  Cells of another kind never match.
  registry.add("ArrayFind", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ArrayFind");
    record_call(state, "ArrayFind");
    const std::shared_ptr<srhd::script::ArrayData> data =
        array_argument(av[1], "ArrayFind");
    av[0] = Value::from_int(-1);
    const Value target = av[2];
    for (std::size_t index = 0; index < data->items.size(); ++index) {
      const Value& cell = data->items[index];
      bool found = false;
      switch (target.kind()) {
      case ValueKind::Int:
        found = cell.kind() == ValueKind::Int &&
                cell.as_int() == target.as_int();
        break;
      case ValueKind::Dword:
        found = cell.kind() == ValueKind::Dword &&
                cell.as_dword() == target.as_dword();
        break;
      case ValueKind::String:
        found = cell.kind() == ValueKind::String &&
                cell.as_string() == target.as_string();
        break;
      case ValueKind::Float:
        found = cell.kind() == ValueKind::Float &&
                cell.as_float() == target.as_float();
        break;
      default:
        break;
      }
      if (found) {
        av[0] = Value::from_int(static_cast<int>(index));
        return;
      }
    }
  });

  // SF_ArrayFindInSorted(array, value): the interpolation search of the
  // original, three interpolation passes followed by a linear scan.  The
  // original reads both endpoints without an empty-array check; the port
  // reports -1 for an empty array instead of reading past its end.
  registry.add("ArrayFindInSorted", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ArrayFindInSorted");
    record_call(state, "ArrayFindInSorted");
    const std::shared_ptr<srhd::script::ArrayData> data =
        array_argument(av[1], "ArrayFindInSorted");
    av[0] = Value::from_int(-1);
    const std::size_t count = array_cell_count(data);
    if (count == 0) {
      return;
    }
    const int target = arg_int(av[2]);
    const auto cell_value = [&data](std::size_t index) {
      return array_cell(data, index).as_int();
    };
    std::size_t low_index = 0;
    std::size_t high_index = count - 1;
    int low_value = cell_value(low_index);
    int high_value = cell_value(high_index);
    if (target > high_value || target < low_value) {
      return;
    }
    if (target == high_value) {
      av[0] = Value::from_int(static_cast<int>(high_index));
      return;
    }
    if (target == low_value) {
      av[0] = Value::from_int(static_cast<int>(low_index));
      return;
    }
    if (high_value == low_value) {
      return;
    }
    std::size_t probe_index = low_index;
    for (int pass = 0; pass < 3; ++pass) {
      const double position = static_cast<double>(target - low_value) *
                                  static_cast<double>(high_index - low_index) /
                              static_cast<double>(high_value - low_value);
      probe_index = static_cast<std::size_t>(
          delphi_round(position) + static_cast<double>(low_index));
      if (probe_index >= count) {
        probe_index = count - 1;
      }
      const int probe_value = cell_value(probe_index);
      if (probe_value > target) {
        high_index = probe_index;
        high_value = probe_value;
      } else {
        low_index = probe_index;
        low_value = probe_value;
      }
      if (target == high_value) {
        av[0] = Value::from_int(static_cast<int>(high_index));
        return;
      }
      if (target == low_value) {
        av[0] = Value::from_int(static_cast<int>(low_index));
        return;
      }
      if (high_value == low_value) {
        return;
      }
    }
    int direction = probe_index == high_index ? -1 : 1;
    std::size_t step = probe_index + static_cast<std::size_t>(direction);
    while (step < count) {
      const int probe_value = cell_value(step);
      if (probe_value == target) {
        av[0] = Value::from_int(static_cast<int>(step));
        return;
      }
      const bool in_range = step < high_index && step > low_index;
      const bool towards =
          (target - probe_value) * direction > 0;
      if (!in_range || !towards) {
        break;
      }
      step += static_cast<std::size_t>(direction);
    }
  });

  // SF_ArraySort(array[, array…]): one bubble sort over every array at once so
  // parallel columns stay aligned.  The original compares cells as integers and
  // swaps with adjacent backward passes.
  registry.add("ArraySort", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ArraySort");
    record_call(state, "ArraySort");
    const std::size_t count = argument_count(av);
    const std::vector<std::shared_ptr<srhd::script::ArrayData>> arrays =
        array_group(av, 1, count, "ArraySort");
    const std::size_t cells = array_cell_count(arrays.front());
    if (cells < 2) {
      return;
    }
    for (std::size_t step = 1; step < cells; ++step) {
      for (std::size_t index = cells - 1; index >= step; --index) {
        if (array_cell(arrays.front(), index).as_int() >=
            array_cell(arrays.front(), index - 1).as_int()) {
          continue;
        }
        for (const auto& data : arrays) {
          array_swap_cells(data, index, index - 1);
        }
      }
    }
  });

  // SF_ArraySortPartial(minimum, array[, array…]): one backward adjacent-swap
  // pass down to the given index, over every array at once.  The original does
  // not validate the minimum, so the port clamps it to the array.
  registry.add("ArraySortPartial", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ArraySortPartial");
    record_call(state, "ArraySortPartial");
    const std::size_t count = argument_count(av);
    const int minimum = arg_int(av[1]);
    const std::vector<std::shared_ptr<srhd::script::ArrayData>> arrays =
        array_group(av, 2, count, "ArraySortPartial");
    const std::size_t cells = array_cell_count(arrays.front());
    if (cells < 2) {
      return;
    }
    std::size_t first = minimum < 0 ? 0 : static_cast<std::size_t>(minimum);
    if (first > cells - 1) {
      first = cells - 1;
    }
    for (std::size_t index = cells - 1; index >= first && index >= 1; --index) {
      if (array_cell(arrays.front(), index).as_int() >=
          array_cell(arrays.front(), index - 1).as_int()) {
        continue;
      }
      for (const auto& data : arrays) {
        array_swap_cells(data, index, index - 1);
      }
    }
  });

  // SF_ArrayRandomize(swaps, array[, array…][, seed]): shuffles several
  // arrays in parallel with SwapCount independent swaps.  A trailing non-array
  // argument is the seed and stays local to the call, like the original;
  // without one the state's own random stream is advanced instead.
  registry.add("ArrayRandomize", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ArrayRandomize");
    record_call(state, "ArrayRandomize");
    const std::size_t total = argument_count(av);
    array_argument(av[2], "ArrayRandomize");
    std::size_t last = total;
    bool has_seed = false;
    if (av[total].kind() != ValueKind::Array) {
      has_seed = true;
      last = total - 1;
    }
    const std::vector<std::shared_ptr<srhd::script::ArrayData>> arrays =
        array_group(av, 2, last, "ArrayRandomize");
    const std::size_t cells = array_cell_count(arrays.front());
    if (cells < 2) {
      return;
    }
    std::uint32_t seed = has_seed ? arg_dword(av[total])
                                  : static_cast<std::uint32_t>(state.random_state);
    const int swaps = arg_int(av[1]);
    for (int pass = 0; pass < swaps; ++pass) {
      const int first = next_random_int_range(0, static_cast<int>(cells) - 1,
                                              seed);
      const int second = next_random_int_range(0, static_cast<int>(cells) - 1,
                                               seed);
      if (first == second) {
        continue;
      }
      for (const auto& data : arrays) {
        array_swap_cells(data, static_cast<std::size_t>(first),
                         static_cast<std::size_t>(second));
      }
    }
    if (!has_seed) {
      state.random_state = static_cast<std::int32_t>(seed);
    }
  });

  // D24 item creators.  Every one of them appends a ScriptItemObject and
  // hands back its handle, which is what the scripts store in quest_item and
  // later pass to AddItemToShip/AddItemToStorage/ItemIn.

  // SF_CreateGoods(kind, quantity[, natural]): TGoods.Init sets Quantity and
  // Weight := Quantity and prices the stack through GoodsMarket[Kind].
  // AveragePrice, which the port carries verbatim in ScriptFunState::
  // goods_market.  The third argument is TGoods.NaturalFlag.
  registry.add("CreateGoods", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CreateGoods");
    record_call(state, "CreateGoods");
    const std::int32_t kind = arg_int(av[1]);
    const int quantity = arg_int(av[2]);
    const std::uint32_t handle =
        state.AddItemObject(ScriptItemClass::kGoods,
                            static_cast<std::uint32_t>(kind));
    av[0] = Value::from_dword(handle);
    ScriptItemObject& item = *state.ItemObjectFor(handle);
    item.quantity = quantity;
    item.weight = quantity;
    if (argument_count(av) > 2) {
      item.natural = arg_int(av[3]) != 0;
    }
    if (kind >= 0 && kind < static_cast<std::int32_t>(k_goods_slot_count)) {
      item.cost = state.goods_market[static_cast<std::size_t>(kind)]
                      .average_price * quantity;
    }
  });

  // SF_CreateHull(hull_type, capacity, level, owner[, series, pirate_built]):
  // THull.Init with Weight := Capacity and HullPoints := Weight.  Armor and
  // Cost come from CalculateGeneratedArmor/CalculateGeneratedCost, which read
  // the hull series and equipment tables the port has no copy of, so both stay
  // zero; a series argument is stored but ApplySeriesSizeAndCost needs
  // HullSeriesDefinitions and does not rescale anything here.
  registry.add("CreateHull", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "CreateHull");
    record_call(state, "CreateHull");
    const std::int32_t hull_type = arg_int(av[1]);
    const int capacity = arg_int(av[2]);
    const int level = arg_int(av[3]);
    const std::uint32_t owner = arg_dword(av[4]);
    const std::uint32_t handle =
        state.AddItemObject(ScriptItemClass::kHull, k_item_type_hull);
    av[0] = Value::from_dword(handle);
    ScriptItemObject& item = *state.ItemObjectFor(handle);
    item.weight = capacity;
    item.hull_points = capacity;
    item.hull_type = hull_type;
    item.level = level;
    item.owner = owner;
    item.hull_series = -1;
    if (argument_count(av) > 4) {
      item.hull_series = arg_int(av[5]);
    }
    if (argument_count(av) > 5) {
      item.pirate_built = arg_int(av[6]) != 0;
    }
  });

  // SF_CreateEquipment(kind, weight, level, owner): t_Cistern gets its own
  // branch (TCistern.Init(Level, Weight, Owner), i.e. Fuel := Level and
  // Capacity := Weight); every other kind goes through CreateGeneratedEquipment,
  // which clamps the level to 1..8 and only builds types t_Hull..t_CustomWeapon.
  // A custom weapon reaches CreateItemByType but never its Init - the case of
  // CreateGeneratedEquipment only calls Exception.Create, which does not raise -
  // so the port hands back a record whose weight, level and owner stay at their
  // constructor defaults, exactly like the leaked instance of the original.
  registry.add("CreateEquipment", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "CreateEquipment");
    record_call(state, "CreateEquipment");
    const std::int32_t kind = arg_int(av[1]);
    const int weight = arg_int(av[2]);
    const int level = arg_int(av[3]);
    const std::uint32_t owner = arg_dword(av[4]);
    av[0] = Value::from_dword(0);
    if (kind == k_item_type_cistern) {
      const std::uint32_t handle =
          state.AddItemObject(ScriptItemClass::kCistern, k_item_type_cistern);
      av[0] = Value::from_dword(handle);
      ScriptItemObject& cistern = *state.ItemObjectFor(handle);
      cistern.weight = weight;
      cistern.cost = 10 * weight;
      cistern.level = level;
      cistern.owner = owner;
      return;
    }
    if (kind < k_item_type_hull || kind > k_item_type_custom_weapon) {
      return;
    }
    const ScriptItemClass cls =
        item_class_of_type(static_cast<std::uint32_t>(kind));
    const std::uint32_t handle =
        state.AddItemObject(cls, static_cast<std::uint32_t>(kind));
    av[0] = Value::from_dword(handle);
    ScriptItemObject& item = *state.ItemObjectFor(handle);
    if (cls == ScriptItemClass::kCustomWeapon) {
      return;
    }
    const int actual_level = level < 1 ? 1 : (level > 8 ? 8 : level);
    item.weight = weight;
    item.level = actual_level;
    item.owner = owner;
    if (cls == ScriptItemClass::kHull) {
      item.hull_points = weight;
    }
  });

  // SF_CreateCustomWeapon(name, weight, level, owner): the config name picks
  // the WeaponInfos row, which the port has no copy of, so the item keeps the
  // custom weapon type and the passed weight/level/owner.  InitCustom does not
  // clamp the level, unlike CreateGeneratedEquipment.
  registry.add("CreateCustomWeapon", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "CreateCustomWeapon");
    record_call(state, "CreateCustomWeapon");
    const std::u16string name = ToUtf16(arg_text(av[1]));
    const int weight = arg_int(av[2]);
    const int level = arg_int(av[3]);
    const std::uint32_t owner = arg_dword(av[4]);
    const std::uint32_t handle =
        state.AddItemObject(ScriptItemClass::kCustomWeapon,
                            k_item_type_custom_weapon, name);
    av[0] = Value::from_dword(handle);
    ScriptItemObject& item = *state.ItemObjectFor(handle);
    item.weight = weight;
    item.level = level;
    item.owner = owner;
  });

  // SF_CreateCustomArt(name, weight, cost, owner): TArtefactCustom with the
  // three Data slots cleared and the name/weight/cost/owner taken verbatim.
  registry.add("CreateCustomArt", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "CreateCustomArt");
    record_call(state, "CreateCustomArt");
    const std::u16string name = ToUtf16(arg_text(av[1]));
    const int weight = arg_int(av[2]);
    const int cost = arg_int(av[3]);
    const std::uint32_t owner = arg_dword(av[4]);
    const std::uint32_t handle =
        state.AddItemObject(ScriptItemClass::kArtefactCustom,
                            k_item_type_artefact, name);
    av[0] = Value::from_dword(handle);
    ScriptItemObject& item = *state.ItemObjectFor(handle);
    item.weight = weight;
    item.cost = cost;
    item.owner = owner;
  });

  // SF_CreateArt(kind, owner): CreateConfiguredArtefactByItemType, which only
  // answers for types t_ArtefactHull..t_ArtFastRacks and weighs the artefact at
  // GetAverageItemSize.  TArtefact.Init then rolls extra weight and cost from
  // per-type scales and the galaxy random stream; the port keeps the base size
  // and leaves the roll out, so the cost stays zero.
  registry.add("CreateArt", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CreateArt");
    record_call(state, "CreateArt");
    const std::int32_t kind = arg_int(av[1]);
    const std::uint32_t owner = arg_dword(av[2]);
    av[0] = Value::from_dword(0);
    if (kind < k_item_type_artefact_first || kind > k_item_type_artefact_last) {
      return;
    }
    const std::uint32_t handle = state.AddItemObject(
        item_class_of_type(static_cast<std::uint32_t>(kind)),
        static_cast<std::uint32_t>(kind));
    av[0] = Value::from_dword(handle);
    ScriptItemObject& item = *state.ItemObjectFor(handle);
    item.weight = average_item_size(static_cast<std::uint32_t>(kind));
    item.owner = owner;
  });

  // SF_CreateMM(index): TMicroModule.Init stores the zero-based template index
  // one-based, fixes Weight at 1 and prices the module from
  // MicroModuleTemplates[].Priority plus the tech level.  Without that table
  // the cost stays zero; the index and the uninhabited owner are real.
  registry.add("CreateMM", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CreateMM");
    record_call(state, "CreateMM");
    const int index = arg_int(av[1]);
    const std::uint32_t handle =
        state.AddItemObject(ScriptItemClass::kMicroModule,
                            k_item_type_micro_module);
    av[0] = Value::from_dword(handle);
    ScriptItemObject& item = *state.ItemObjectFor(handle);
    item.micro_module_index = index + 1;
    item.weight = 1;
    item.owner = k_owner_uninhabited;
  });

  // SF_CreateNodes(count[, series, drop]): TProtoplasm.Init - a countable stack
  // whose unit size is one, priced at ten per node and owned by the Dominators,
  // and broken from the start like every countable item.
  registry.add("CreateNodes", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CreateNodes");
    record_call(state, "CreateNodes");
    const int count = arg_int(av[1]);
    const std::uint32_t handle =
        state.AddItemObject(ScriptItemClass::kProtoplasm,
                            k_item_type_protoplasm);
    av[0] = Value::from_dword(handle);
    ScriptItemObject& item = *state.ItemObjectFor(handle);
    item.quantity = count;
    item.weight = count;
    item.cost = count * 10;
    item.owner = k_owner_dominator;
    item.broken = true;
    if (argument_count(av) > 1) {
      item.subrace = static_cast<std::uint32_t>(arg_int(av[2]));
    }
  });

  // SF_CreateCustomCountableItem(name[, count, drop]): TCountableItem.Init with
  // a unit size of one, so Weight and Cost both default to the stack count.
  registry.add("CreateCustomCountableItem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CreateCustomCountableItem");
    record_call(state, "CreateCustomCountableItem");
    const std::u16string name = ToUtf16(arg_text(av[1]));
    int count = 1;
    if (argument_count(av) > 1) {
      count = arg_int(av[2]);
    }
    const std::uint32_t handle =
        state.AddItemObject(ScriptItemClass::kCountable,
                            k_item_type_useless_countable, name);
    av[0] = Value::from_dword(handle);
    ScriptItemObject& item = *state.ItemObjectFor(handle);
    item.quantity = count;
    item.weight = count;
    item.cost = count;
    item.owner = k_owner_uninhabited;
    item.broken = true;
  });

  // SF_CreateZond(kind, owner[, water, land, hill]): TSatellite.InitGenerated
  // rolls the exploration rates from the satellite type table and the galaxy
  // random stream; the port keeps the five arguments as they come, which is
  // what every shipped call site passes anyway (CreateZond(4, 4, 3, 3, 3)).
  // The kind is TSatellite.SatelliteTypeId, not a DominatorSeries.
  registry.add("CreateZond", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "CreateZond");
    record_call(state, "CreateZond");
    const std::int32_t kind = arg_int(av[1]);
    const std::uint32_t owner = arg_dword(av[2]);
    const std::uint32_t handle =
        state.AddItemObject(ScriptItemClass::kSatellite,
                            k_item_type_satellite);
    av[0] = Value::from_dword(handle);
    ScriptItemObject& item = *state.ItemObjectFor(handle);
    item.owner = owner;
    item.satellite_type = kind;
    if (argument_count(av) > 4) {
      item.water_exploration = arg_int(av[3]);
      item.land_exploration = arg_int(av[4]);
      item.hill_exploration = arg_int(av[5]);
    }
  });

  // SF_CreateQuestItem(name[, owner]): TUselessItem.Init, whose weight and cost
  // come from the UselessItems config block the port has no copy of.  The
  // owner defaults to oiUninhabited and a negative second argument leaves it
  // there, exactly like the original.
  registry.add("CreateQuestItem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CreateQuestItem");
    record_call(state, "CreateQuestItem");
    const std::u16string name = ToUtf16(arg_text(av[1]));
    const std::uint32_t handle =
        state.AddItemObject(ScriptItemClass::kUselessItem,
                            k_item_type_useless_item, name);
    av[0] = Value::from_dword(handle);
    ScriptItemObject& item = *state.ItemObjectFor(handle);
    if (argument_count(av) > 1) {
      const int owner = arg_int(av[2]);
      if (owner >= 0) {
        item.owner = static_cast<std::uint32_t>(owner);
      }
    }
  });

  // SF_FreeItem(item): Item.Free, which also clears the TScriptItem link.  The
  // record stays so the handle keeps resolving, but resolve_item reports a
  // freed item as nil.
  registry.add("FreeItem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "FreeItem");
    record_call(state, "FreeItem");
    const std::uint32_t handle = arg_dword(av[1]);
    if (ScriptItemObject* item = state.ItemObjectFor(handle)) {
      if (item->script_item != 0) {
        if (ScriptItemInfo* binding = state.ItemFor(item->script_item)) {
          binding->item = 0;
        }
        item->script_item = 0;
      }
      item->freed = true;
      return;
    }
    if (ScriptItemInfo* binding = state.ItemFor(handle)) {
      ScriptItemObject* item = state.ItemObjectFor(binding->item);
      if (item != nullptr) {
        item->freed = true;
      }
      binding->item = 0;
    }
  });

  // SF_ItemDestroy(item[, flag]): TItem.DestroyFlag, the flag the galaxy reads
  // when it decides whether to drop the item on destruction.
  registry.add("ItemDestroy", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemDestroy");
    record_call(state, "ItemDestroy");
    ScriptItemObject* item = resolve_item(state, av[1]);
    av[0] = Value::from_int(item != nullptr ? item->destroy_flag : 0);
    if (item != nullptr && argument_count(av) > 1) {
      item->destroy_flag = arg_int(av[2]);
    }
  });

  // SF_ItemType(item): Ord(Item.ItemType), 0 for a nil item.
  registry.add("ItemType", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemType");
    record_call(state, "ItemType");
    const ScriptItemObject* item = resolve_item(state, av[1]);
    av[0] = Value::from_dword(
        item != nullptr ? item->item_type : 0u);
  });

  // SF_ItemOwner(item[, owner]): Item.OwnerId.
  registry.add("ItemOwner", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemOwner");
    record_call(state, "ItemOwner");
    ScriptItemObject* item = resolve_item(state, av[1]);
    av[0] = Value::from_dword(item != nullptr ? item->owner : 0u);
    if (item != nullptr && argument_count(av) > 1) {
      item->owner = arg_dword(av[2]);
    }
  });

  // SF_ItemSubrace(item[, series]): TEquipment.DominatorSeries.  The original
  // casts the argument to TEquipment, so only a TGoods reads past the object
  // it was handed; the port stores the field on every record and reports zero
  // for goods.
  registry.add("ItemSubrace", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemSubrace");
    record_call(state, "ItemSubrace");
    ScriptItemObject* item = resolve_item(state, av[1]);
    const bool equipment = item != nullptr && item_is_equipment(item->cls);
    av[0] = Value::from_dword(equipment ? item->subrace : 0u);
    if (equipment && argument_count(av) > 1) {
      item->subrace = arg_dword(av[2]);
    }
  });

  // SF_ItemCost(item[, cost]): Item.Cost.
  registry.add("ItemCost", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemCost");
    record_call(state, "ItemCost");
    ScriptItemObject* item = resolve_item(state, av[1]);
    av[0] = Value::from_dword(
        item != nullptr ? static_cast<std::uint32_t>(item->cost) : 0u);
    if (item != nullptr && argument_count(av) > 1) {
      item->cost = arg_int(av[2]);
    }
  });

  // SF_ItemSize(item[, 'Count'|size]): Item.Weight, or the stack count of a
  // goods/countable item when the second argument is the string 'Count'.  The
  // setter rescales Cost with the same ratio and, for goods, applies the
  // duplicated native rescale the comment in SF_ItemSize documents.  The unit
  // size of a countable item is one, since the port reads no config block.
  registry.add("ItemSize", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemSize");
    record_call(state, "ItemSize");
    ScriptItemObject* item = resolve_item(state, av[1]);
    av[0] = Value::from_dword(0);
    if (item == nullptr) {
      return;
    }
    const bool is_goods = item_is_goods(item->cls);
    const bool is_countable = !is_goods && item_is_countable(item->cls);
    const std::size_t count = argument_count(av);
    if ((is_countable || is_goods) && count > 1 && is_string(av[2]) &&
        arg_text(av[2]) == "Count") {
      av[0] = Value::from_dword(
          static_cast<std::uint32_t>(item->quantity));
      return;
    }
    av[0] = Value::from_dword(static_cast<std::uint32_t>(item->weight));
    if (count > 1 && !is_string(av[2])) {
      const int value = arg_int(av[2]);
      const bool by_count = count > 2 && is_string(av[3]) &&
                            arg_text(av[3]) == "Count";
      if (is_countable) {
        item->cost = delphi_round(static_cast<double>(item->cost) * value /
                                  (by_count ? std::max(1, item->quantity)
                                            : std::max(1, item->weight)));
        item->weight = value;
        item->quantity = by_count
                             ? value
                             : std::max(1, value);  // value div unit size 1
      } else if (is_goods) {
        item->cost = delphi_round(static_cast<double>(item->cost) * value /
                                  (by_count ? std::max(1, item->quantity)
                                            : std::max(1, item->weight)));
        item->cost = delphi_round(static_cast<double>(item->cost) * value /
                                  std::max(1, item->weight));
        item->quantity = value;
        item->weight = value;
      } else {
        item->weight = value;
      }
    }
  });

  // SF_ItemFullName(item): TItem.GetDisplayName.  Every override of it reads a
  // localized text key, so without the language tables the configured name of
  // a quest or custom item is the only name the port can answer with.
  registry.add("ItemFullName", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemFullName");
    record_call(state, "ItemFullName");
    const ScriptItemObject* item = resolve_item(state, av[1]);
    av[0] = Value::from_string(
        item != nullptr ? ToUtf8(item->config_name) : std::string{});
  });

  // SF_ItemIsBroken(item): TEquipment.BrokenFlag, which covers TArtefact too
  // since TArtefact descends from TEquipmentWithActCode.
  registry.add("ItemIsBroken", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemIsBroken");
    record_call(state, "ItemIsBroken");
    const ScriptItemObject* item = resolve_item(state, av[1]);
    const bool broken = item != nullptr && item_is_equipment(item->cls) &&
                        item->broken;
    av[0] = Value::from_int(broken ? 1 : 0);
  });

  // D25 ship containers and the script binding of an item.  TShip keeps three
  // lists - Inventory, Artefacts and the equipped slots - and the builtins
  // below move items between them the way source/script/aScriptFun.pas does.
  // The slot list itself is not modelled: nothing ported reads it yet, and
  // removing an item from the inventory already undoes what UnequipSlot would.

  // SF_AddItemToShip(ship, item): goods merge into CargoGoods and are freed, a
  // countable item merges into an identical stack of the inventory, a hull goes
  // to slot 0 and equips while the ship has no hull, an artefact goes to
  // Artefacts and any other equipment to the inventory.  A nil item matches no
  // branch, so the call is a no-op; a nil ship raises, like the write through
  // the nil pointer of the original.
  registry.add("AddItemToShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "AddItemToShip");
    record_call(state, "AddItemToShip");
    ShipInfo& ship = require_ship(state, av[1], "AddItemToShip");
    ScriptItemObject* item = resolve_item(state, av[2]);
    if (item == nullptr) {
      return;
    }
    if (item_is_goods(item->cls)) {
      if (item->item_type >= k_goods_slot_count) {
        throw ScriptError(
            "Error.Script AddItemToShip: goods index out of range");
      }
      CargoGoodsSlot& slot = ship.cargo_goods[item->item_type];
      slot.count += item->weight;
      slot.total_cost += item->cost;
      item->freed = true;
      return;
    }
    if (item_is_countable(item->cls)) {
      // The original loops from 1, so the hull at slot 0 never absorbs a stack.
      for (std::size_t index = 1; index < ship.inventory.size(); ++index) {
        ScriptItemObject* other = state.ItemObjectFor(ship.inventory[index]);
        if (other != nullptr && !other->freed &&
            countable_can_merge(*other, *item)) {
          countable_merge(*other, *item);
          item->freed = true;
          return;
        }
      }
      ship.inventory.push_back(item->handle);
      return;
    }
    if (item->cls == ScriptItemClass::kHull && ship.equipped_hull == 0) {
      ship.inventory.insert(ship.inventory.begin(), item->handle);
      ship.equipped_hull = item->handle;
      // Ship.EquipItem raises the equip flag ItemIsInUse reads.
      item->equipped_flag = true;
      return;
    }
    if (item_is_artefact(item->cls)) {
      ship.artefacts.push_back(item->handle);
      return;
    }
    if (item_is_equipment(item->cls)) {
      ship.inventory.push_back(item->handle);
    }
  });

  // SF_GetItemFromShip(ship, index|item): answers the handle removed from the
  // inventory and 0 when the ship holds neither the index nor the item.  The
  // original tells an object from an index by comparing the value against
  // $10000; the port resolves the handle instead, so a value that names no item
  // is read as an index.  Unequipping the hull and the weapons is left to the
  // removal itself, since no ported binding reads the slots.
  registry.add("GetItemFromShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GetItemFromShip");
    record_call(state, "GetItemFromShip");
    av[0] = Value::from_dword(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    int index = -1;
    const ScriptItemObject* by_handle =
        av[2].kind() == ValueKind::Dword && av[2].as_dword() != 0
            ? resolve_item(state, av[2])
            : nullptr;
    if (by_handle != nullptr) {
      index = container_index(ship->inventory, by_handle->handle);
    } else {
      index = arg_int(av[2]);
    }
    if (index < 0 || static_cast<std::size_t>(index) >= ship->inventory.size()) {
      return;
    }
    const std::uint32_t handle =
        ship->inventory[static_cast<std::size_t>(index)];
    av[0] = Value::from_dword(handle);
    if (handle == ship->equipped_hull) {
      ship->equipped_hull = 0;
      if (ScriptItemObject* equipped = state.ItemObjectFor(handle)) {
        equipped->equipped_flag = false;
      }
    }
    ship->inventory.erase(ship->inventory.begin() + index);
  });

  // SF_ShipItems(ship[, index]): the inventory count, or the handle at the
  // index and 0 outside it.  A nil ship leaves the result empty, which reads as
  // 0.
  registry.add("ShipItems", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipItems");
    record_call(state, "ShipItems");
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    if (argument_count(av) < 2) {
      av[0] = Value::from_int(static_cast<int>(ship->inventory.size()));
      return;
    }
    const int index = arg_int(av[2]);
    av[0] = Value::from_dword(
        index >= 0 && static_cast<std::size_t>(index) < ship->inventory.size()
            ? ship->inventory[static_cast<std::size_t>(index)]
            : 0u);
  });

  // SF_ShipArts(ship[, index]) and SF_GetArtFromShip(ship, index|item): the
  // same pair over TShip.Artefacts.  GetArtFromShip calls Item.Unequip, which
  // the port has nothing to undo.
  registry.add("ShipArts", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipArts");
    record_call(state, "ShipArts");
    const ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    if (argument_count(av) < 2) {
      av[0] = Value::from_int(static_cast<int>(ship->artefacts.size()));
      return;
    }
    const int index = arg_int(av[2]);
    av[0] = Value::from_dword(
        index >= 0 && static_cast<std::size_t>(index) < ship->artefacts.size()
            ? ship->artefacts[static_cast<std::size_t>(index)]
            : 0u);
  });

  registry.add("GetArtFromShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GetArtFromShip");
    record_call(state, "GetArtFromShip");
    av[0] = Value::from_dword(0);
    ShipInfo* ship = resolve_ship(state, av[1]);
    if (ship == nullptr) {
      return;
    }
    int index = -1;
    const ScriptItemObject* by_handle =
        av[2].kind() == ValueKind::Dword && av[2].as_dword() != 0
            ? resolve_item(state, av[2])
            : nullptr;
    if (by_handle != nullptr) {
      index = container_index(ship->artefacts, by_handle->handle);
    } else {
      index = arg_int(av[2]);
    }
    if (index < 0 || static_cast<std::size_t>(index) >= ship->artefacts.size()) {
      return;
    }
    av[0] = Value::from_dword(ship->artefacts[static_cast<std::size_t>(index)]);
    ship->artefacts.erase(ship->artefacts.begin() + index);
  });

  // SF_FindItemInShip(ship, item): the position in the inventory, or the
  // position in Artefacts when the inventory does not hold it, and -1 when
  // neither does.  A TScriptItem argument is unwrapped like every other item
  // builtin.
  registry.add("FindItemInShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "FindItemInShip");
    record_call(state, "FindItemInShip");
    av[0] = Value::from_int(-1);
    const ShipInfo* ship = resolve_ship(state, av[1]);
    const ScriptItemObject* item = resolve_item(state, av[2]);
    if (ship == nullptr || item == nullptr) {
      return;
    }
    int index = container_index(ship->inventory, item->handle);
    av[0] = Value::from_int(
        index >= 0 ? index
                   : container_index(ship->artefacts, item->handle));
  });

  // SF_ItemIn(item, ship|star|group): whether the item lies in a ship, in a
  // star system, in a planet's shop or in one of the script's groups.  The
  // original tests the value against $10000 to tell a group index from an
  // object; the port resolves the object and reads anything else as a group.  A
  // group lookup excludes slot 0 of the inventory, exactly like the
  // `IndexOf(Item) > 0` of the original, so an equipped hull never counts.  The
  // temporary shop slots the planet branch of the original prefers while the
  // player stands on the planet are nil in the port, so the permanent shop list
  // answers here.
  registry.add("ItemIn", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 2, "ItemIn");
    record_call(state, "ItemIn");
    av[0] = Value::from_int(0);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr) {
      return;
    }
    const auto in_ship = [&handle = item->handle](const ShipInfo& ship) {
      return container_index(ship.inventory, handle) >= 0 ||
             container_index(ship.artefacts, handle) >= 0;
    };
    const ScriptObject* object = state.ObjectAt(arg_dword(av[2]));
    if (object != nullptr) {
      if (object->kind == ScriptObjectKind::kShip) {
        const ShipInfo* ship = state.ShipFor(arg_dword(av[2]));
        av[0] = Value::from_int(
            ship != nullptr && in_ship(*ship) ? 1 : 0);
      } else if (object->kind == ScriptObjectKind::kPlanet) {
        const PlanetInfo* planet = state.PlanetFor(arg_dword(av[2]));
        av[0] = Value::from_int(
            planet != nullptr &&
                    container_index(planet->equipment_shop, item->handle) >= 0
                ? 1
                : 0);
      } else if (object->kind == ScriptObjectKind::kStar) {
        const StarInfo* star = state.StarFor(arg_dword(av[2]));
        av[0] = Value::from_int(
            star != nullptr && container_index(star->items, item->handle) >= 0
                ? 1
                : 0);
      }
      return;
    }
    const int group = arg_int(av[2]);
    if (group < 0 || static_cast<std::size_t>(group) >= state.group_ships.size()) {
      return;
    }
    const ShipInfo* ship = state.ShipFor(state.group_ships[static_cast<std::size_t>(group)]);
    if (ship == nullptr) {
      return;
    }
    av[0] = Value::from_int(
        container_index(ship->inventory, item->handle) > 0 ||
                container_index(ship->artefacts, item->handle) > 0
            ? 1
            : 0);
  });

  // SF_LinkItemToScript(item[, binding]): TScriptItem.Item := Item and back.
  // Both directions are cleared first, so an item moves between bindings the
  // way the original moves it.  The one-argument form searches the script's own
  // items for a free binding, which the port has no pool for; without the
  // binding argument it only detaches the item.
  registry.add("LinkItemToScript", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "LinkItemToScript");
    record_call(state, "LinkItemToScript");
    ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr) {
      return;
    }
    if (item->script_item != 0) {
      if (ScriptItemInfo* previous = state.ItemFor(item->script_item)) {
        previous->item = 0;
      }
      item->script_item = 0;
    }
    std::uint32_t binding = 0;
    if (argument_count(av) > 1) {
      binding = arg_dword(av[2]);
      ScriptItemInfo* info = state.ItemFor(binding);
      if (info == nullptr) {
        throw ScriptError("Error.Script LinkItemToScript: nil binding");
      }
      if (info->item != 0) {
        if (ScriptItemObject* previous = state.ItemObjectFor(info->item)) {
          previous->script_item = 0;
        }
      }
      info->item = item->handle;
    } else {
      // The fresh-binding form of the original creates the record with
      // CanSell = True (aScriptFun.pas:5308); a named binding keeps its flag.
      binding = state.AddItem(u"");
      state.ItemFor(binding)->can_sell = true;
    }
    item->script_item = binding;
  });

  // SF_CanSellItem(item|binding[, flag]): TScriptItem.CanSell through the
  // physical item's backlink or the binding handle itself
  // (source/script/aScriptFun.pas:62A1C8).  An unbound item answers 1, like
  // the original when Binding = nil.
  registry.add("CanSellItem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CanSellItem");
    record_call(state, "CanSellItem");
    av[0] = Value::from_int(1);
    ScriptItemInfo* binding = nullptr;
    ScriptItemObject* item = resolve_item(state, av[1]);
    if (item != nullptr) {
      binding = state.ItemFor(item->script_item);
    } else {
      binding = state.ItemFor(arg_dword(av[1]));
    }
    if (binding == nullptr) {
      return;
    }
    av[0] = Value::from_int(binding->can_sell ? 1 : 0);
    if (argument_count(av) > 1) {
      binding->can_sell = arg_int(av[2]) != 0;
    }
  });

  // SF_ReleaseItemFromScript(item|binding): clears both directions of the link.
  // A binding whose item is already nil is a no-op, like the original.
  registry.add("ReleaseItemFromScript", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ReleaseItemFromScript");
    record_call(state, "ReleaseItemFromScript");
    const std::uint32_t handle = arg_dword(av[1]);
    ScriptItemInfo* binding = state.ItemFor(handle);
    ScriptItemObject* item =
        binding != nullptr
            ? state.ItemObjectFor(binding->item)
            : state.ItemObjectFor(handle);
    if (item != nullptr && item->script_item != 0) {
      if (ScriptItemInfo* owner = state.ItemFor(item->script_item)) {
        owner->item = 0;
      }
      item->script_item = 0;
    }
    if (binding != nullptr) {
      binding->item = 0;
    }
  });

  // SF_ItemInScript(item): 2 when the item belongs to a named script item, 1
  // when it belongs to an unnamed one and 0 when it belongs to none.
  registry.add("ItemInScript", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemInScript");
    record_call(state, "ItemInScript");
    const ScriptItemObject* item = resolve_item(state, av[1]);
    const ScriptItemInfo* binding =
        item != nullptr ? state.ItemFor(item->script_item) : nullptr;
    av[0] = Value::from_int(binding == nullptr
                                ? 0
                                : (binding->name.empty() ? 1 : 2));
  });

  // D26 planet, shop and storage containers, plus the item state the mission
  // scripts read and write.  TPlanet keeps its surface loot in
  // SurfaceLootEntries and its equipment shop in EquipmentShop, TRuins keeps the
  // shop of a station ship, and the player keeps everything he is not carrying
  // in StorageEntries, every entry owned by the location it was left at.  The
  // tile grid of the surface, the shop screen refresh and the storage bubbles of
  // the original have no ported counterpart, so the containers below move item
  // handles and nothing else.

  // SF_AddItemToPlanet(planet, item): AddSurfaceLootEntry appends an entry and
  // always answers True, so the call reports 1 for a planet and an item and 0
  // for either of them nil.
  registry.add("AddItemToPlanet", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "AddItemToPlanet");
    record_call(state, "AddItemToPlanet");
    av[0] = Value::from_int(0);
    PlanetInfo* planet = resolve_planet(state, av[1]);
    const ScriptItemObject* item = resolve_item(state, av[2]);
    if (planet == nullptr || item == nullptr) {
      return;
    }
    planet->surface_items.push_back(item->handle);
    av[0] = Value::from_int(1);
  });

  // SF_GetItemFromPlanet(planet, index): hands back the item of the entry and
  // drops the entry, which is what Dispose(Entry) does.  An index outside the
  // list leaves the result at 0.
  registry.add("GetItemFromPlanet", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GetItemFromPlanet");
    record_call(state, "GetItemFromPlanet");
    av[0] = Value::from_dword(0);
    PlanetInfo* planet = resolve_planet(state, av[1]);
    if (planet == nullptr) {
      return;
    }
    const int index = arg_int(av[2]);
    if (index < 0 || static_cast<std::size_t>(index) >= planet->surface_items.size()) {
      return;
    }
    av[0] = Value::from_dword(planet->surface_items[static_cast<std::size_t>(index)]);
    planet->surface_items.erase(planet->surface_items.begin() + index);
  });

  // SF_AddItemToShop(shop, item): EquipmentShop.Add for a planet or a station
  // ship, and 1 once the item is in.  The temporary shop slots and the screen
  // rebuild of the original have no ported counterpart.
  registry.add("AddItemToShop", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "AddItemToShop");
    record_call(state, "AddItemToShop");
    av[0] = Value::from_int(0);
    std::vector<std::uint32_t>* items = shop_items(state, av[1]);
    const ScriptItemObject* item = resolve_item(state, av[2]);
    if (items == nullptr || item == nullptr) {
      return;
    }
    items->push_back(item->handle);
    av[0] = Value::from_int(1);
  });

  // SF_GetItemFromShop(shop, index|item): the shop entry the second argument
  // names, removed from the list.  The object/index discrimination is the one
  // SF_GetItemFromShip uses.
  registry.add("GetItemFromShop", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "GetItemFromShop");
    record_call(state, "GetItemFromShop");
    av[0] = Value::from_dword(0);
    std::vector<std::uint32_t>* items = shop_items(state, av[1]);
    if (items == nullptr) {
      return;
    }
    int index = -1;
    const ScriptItemObject* by_handle =
        av[2].kind() == ValueKind::Dword && av[2].as_dword() != 0
            ? resolve_item(state, av[2])
            : nullptr;
    if (by_handle != nullptr) {
      index = container_index(*items, by_handle->handle);
    } else {
      index = arg_int(av[2]);
    }
    if (index < 0 || static_cast<std::size_t>(index) >= items->size()) {
      return;
    }
    av[0] = Value::from_dword((*items)[static_cast<std::size_t>(index)]);
    items->erase(items->begin() + index);
  });

  // SF_ShopItems(shop[, index]): the shop count, or the handle at the index and
  // 0 outside it.  A nil shop and an object that is neither a planet nor a
  // station raise, like the two Exception.Create calls of the original.
  registry.add("ShopItems", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShopItems");
    record_call(state, "ShopItems");
    if (arg_dword(av[1]) == 0) {
      throw ScriptError("Error.Script ShopItems shop=nil");
    }
    std::vector<std::uint32_t>* items = shop_items(state, av[1]);
    if (items == nullptr) {
      throw ScriptError("Error.Script ShopItems obj not a shop");
    }
    if (argument_count(av) < 2) {
      av[0] = Value::from_int(static_cast<int>(items->size()));
      return;
    }
    const int index = arg_int(av[2]);
    av[0] = Value::from_dword(
        index >= 0 && static_cast<std::size_t>(index) < items->size()
            ? (*items)[static_cast<std::size_t>(index)]
            : 0u);
  });

  // SF_AddItemToStorage(location, item): the player storage merges a stack of
  // one ItemType and a stack that CanMerge with one already left at the same
  // location, and stores anything else as a new entry owned by that location.
  // A nil item matches no branch and a nil location stores nothing, which is
  // what the trailing `Location <> nil` test of the original does.
  registry.add("AddItemToStorage", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "AddItemToStorage");
    record_call(state, "AddItemToStorage");
    const std::uint32_t location = arg_dword(av[1]);
    ScriptItemObject* item = resolve_item(state, av[2]);
    if (item == nullptr) {
      return;
    }
    if (item_is_goods(item->cls)) {
      for (StorageEntry& entry : state.storage) {
        if (entry.location != location) {
          continue;
        }
        ScriptItemObject* other = state.ItemObjectFor(entry.item);
        if (other == nullptr || other->freed || !item_is_goods(other->cls) ||
            other->item_type != item->item_type) {
          continue;
        }
        goods_merge(*other, *item);
        item->freed = true;
        return;
      }
    }
    if (item_is_countable(item->cls)) {
      for (StorageEntry& entry : state.storage) {
        if (entry.location != location) {
          continue;
        }
        ScriptItemObject* other = state.ItemObjectFor(entry.item);
        if (other == nullptr || other->freed ||
            !item_is_countable(other->cls) ||
            !countable_can_merge(*other, *item)) {
          continue;
        }
        countable_merge(*other, *item);
        item->freed = true;
        return;
      }
    }
    if (location != 0) {
      state.storage.push_back(StorageEntry{item->handle, location});
    }
  });

  // SF_GetItemFromStorage(index): the item of the entry and the entry removed,
  // so the storage keeps no hole - the TList.Delete of the original.
  registry.add("GetItemFromStorage", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "GetItemFromStorage");
    record_call(state, "GetItemFromStorage");
    av[0] = Value::from_dword(0);
    const int index = arg_int(av[1]);
    if (index < 0 || static_cast<std::size_t>(index) >= state.storage.size()) {
      return;
    }
    av[0] =
        Value::from_dword(state.storage[static_cast<std::size_t>(index)].item);
    state.storage.erase(state.storage.begin() + index);
  });

  // SF_FindItemInStorage(item): the position of the item in the storage and -1
  // when the storage holds none.
  registry.add("FindItemInStorage", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "FindItemInStorage");
    record_call(state, "FindItemInStorage");
    av[0] = Value::from_int(-1);
    const ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr) {
      return;
    }
    for (std::size_t index = 0; index < state.storage.size(); ++index) {
      if (state.storage[index].item == item->handle) {
        av[0] = Value::from_int(static_cast<int>(index));
        return;
      }
    }
  });

  // SF_HullHP(obj[, value]): the HullPoints of the hull of a ship or of a hull
  // item, and the setter of the second form.  The setter also takes the text
  // keys of the original - UpTo, DownTo, To, Plus and Minus, each followed by a
  // percentage of the hull weight - and raises on any other text.  The death
  // reaction the original runs once the hull is destroyed has no ported
  // counterpart, so only the points move.
  registry.add("HullHP", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "HullHP");
    record_call(state, "HullHP");
    av[0] = Value::from_int(0);
    ScriptItemObject* hull = nullptr;
    const std::uint32_t handle = arg_dword(av[1]);
    if (handle != 0) {
      if (const ScriptObject* object = state.ObjectAt(handle)) {
        if (object->kind == ScriptObjectKind::kShip) {
          const ShipInfo* ship = state.ShipFor(handle);
          hull = ship == nullptr ? nullptr
                                 : state.ItemObjectFor(ship->equipped_hull);
        }
      }
      if (hull == nullptr) {
        ScriptItemObject* item = resolve_item(state, av[1]);
        hull = item != nullptr && item->cls == ScriptItemClass::kHull
                   ? item
                   : nullptr;
      }
    }
    if (hull == nullptr || hull->freed) {
      return;
    }
    av[0] = Value::from_int(hull->hull_points);
    if (argument_count(av) < 2) {
      return;
    }
    if (!is_string(av[2])) {
      hull->hull_points = arg_int(av[2]);
      return;
    }
    const std::string key = arg_text(av[2]);
    const int amount = delphi_round(arg_int(av[2]) * 0.01 * hull->weight);
    const auto starts_with = [&key](const char* prefix) {
      return key.rfind(prefix, 0) == 0;
    };
    if (starts_with("UpTo")) {
      hull->hull_points = std::max(hull->hull_points, amount);
    } else if (starts_with("DownTo")) {
      hull->hull_points = std::min(hull->hull_points, amount);
    } else if (starts_with("To")) {
      hull->hull_points = amount;
    } else if (starts_with("Plus")) {
      hull->hull_points =
          std::max(hull->hull_points,
                   std::min(hull->weight, hull->hull_points + amount));
    } else if (starts_with("Minus")) {
      hull->hull_points -= amount;
    } else {
      throw ScriptError("Error.Script HullHP - unknown key " + key);
    }
  });

  // SF_NoDropItem(item[, flag]): reads TItem.NoDropFlag and then writes it, so
  // the one-argument form is a query and the two-argument one a set.
  registry.add("NoDropItem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "NoDropItem");
    record_call(state, "NoDropItem");
    av[0] = Value::from_int(0);
    ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr) {
      return;
    }
    av[0] = Value::from_int(item->no_drop_flag ? 1 : 0);
    if (argument_count(av) > 1) {
      item->no_drop_flag = arg_int(av[2]) != 0;
    }
  });

  // SF_ItemIsInUse(item[, ship[, flag[, slot]]]): AssignedSlotData + 1 while
  // TEquipment.EquippedFlag is set.  The four-argument form also equips or
  // unequips on a ship, which for the port means raising or lowering that flag
  // and remembering the slot data - Ship.EquipItem, UnequipSlot and the two
  // Refresh calls move nothing the port models.
  registry.add("ItemIsInUse", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemIsInUse");
    record_call(state, "ItemIsInUse");
    av[0] = Value::from_int(0);
    ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr || !item_is_equipment(item->cls)) {
      return;
    }
    if (item->equipped_flag) {
      av[0] = Value::from_int(item->assigned_slot + 1);
    }
    // The original tests `High(av) > 2`, i.e. three arguments at least, so the
    // three-argument form equips without naming a slot.
    if (argument_count(av) < 3) {
      return;
    }
    if (resolve_ship(state, av[2]) == nullptr) {
      return;
    }
    item->equipped_flag = arg_int(av[3]) != 0;
    if (argument_count(av) > 3) {
      item->assigned_slot = arg_int(av[4]) - 1;
    }
  });

  // SF_ShipGoods(ship, kind, quantity[, cost]): adjusts a cargo slot, clamping
  // the quantity so the slot never goes below empty.  The cost defaults to the
  // market average price of a purchase and to the slot's own average price of a
  // removal.  The original never writes its result slot, so ShipGoods leaves it
  // empty like every other builtin that only sets state.
  registry.add("ShipGoods", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "ShipGoods");
    record_call(state, "ShipGoods");
    ShipInfo& ship = require_ship(state, av[1], "ShipGoods");
    const std::size_t slot = goods_slot(av[2], "ShipGoods");
    CargoGoodsSlot& goods = ship.cargo_goods[slot];
    int quantity = arg_int(av[3]);
    quantity = std::max(quantity, -goods.count);
    int cost = 0;
    if (argument_count(av) > 3) {
      cost = arg_int(av[4]);
    } else if (quantity > 0) {
      cost = quantity * state.goods_market[slot].average_price;
    } else {
      cost = goods.count == 0
                 ? 0
                 : delphi_round(static_cast<double>(quantity) *
                                goods.total_cost / goods.count);
    }
    goods.count += quantity;
    goods.total_cost += cost;
  });

  // SF_GoodsAdd(obj, kind, delta): Inc(Count, delta) on the goods slot of a
  // planet, of a station ship or of a ship's hold, and the new count is the
  // result.  Any other object leaves the result untouched, like the original.
  registry.add("GoodsAdd", [&state](BuiltinArgumentList& av) {
    require_argc(argument_count(av), 3, "GoodsAdd");
    record_call(state, "GoodsAdd");
    const std::size_t slot = goods_slot(av[2], "GoodsAdd");
    const int delta = arg_int(av[3]);
    const std::uint32_t handle = arg_dword(av[1]);
    if (handle != 0) {
      if (const ScriptObject* object = state.ObjectAt(handle)) {
        if (object->kind == ScriptObjectKind::kPlanet) {
          if (PlanetInfo* planet = state.PlanetFor(handle)) {
            planet->goods[slot].count += delta;
            av[0] = Value::from_int(planet->goods[slot].count);
          }
          return;
        }
        if (object->kind == ScriptObjectKind::kShip) {
          if (ShipInfo* ship = state.ShipFor(handle)) {
            if (ship->is_ruins) {
              ship->shop_goods[slot].count += delta;
              av[0] = Value::from_int(ship->shop_goods[slot].count);
            } else {
              ship->cargo_goods[slot].count += delta;
              av[0] = Value::from_int(ship->cargo_goods[slot].count);
            }
          }
          return;
        }
        return;
      }
      // The pre-D22 convention: a bare number is a kind-local id, and a planet
      // id is what the mission scripts hand to PlanetSetGoods.
      if (handle <= state.planets.size()) {
        PlanetInfo& planet = state.planets[handle - 1];
        planet.goods[slot].count += delta;
        av[0] = Value::from_int(planet.goods[slot].count);
      }
    }
  });

  // SF_GetNodesFromShip(ship[, remaining[, series]]): counts the protoplasm
  // stacks of the hold and, when a remaining count is asked for, takes nodes out
  // of them until that count is spent, splitting the stack that runs out.  A
  // series argument restricts the count and the removal to one dominator series.
  // The result is the nodes left over once a positive remaining count was asked
  // for, and the total otherwise.
  registry.add("GetNodesFromShip", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "GetNodesFromShip");
    record_call(state, "GetNodesFromShip");
    ShipInfo& ship = require_ship(state, av[1], "GetNodesFromShip");
    const int wanted = argument_count(av) > 1 ? arg_int(av[2]) : 0;
    const int series = argument_count(av) > 2 ? arg_int(av[3]) : -1;
    int remaining = wanted;
    int total = 0;
    // The original walks the inventory downwards, which is what makes removing a
    // stack while counting safe.
    for (std::size_t index = ship.inventory.size(); index-- > 0;) {
      ScriptItemObject* item = state.ItemObjectFor(ship.inventory[index]);
      if (item == nullptr || item->freed ||
          item->cls != ScriptItemClass::kProtoplasm) {
        continue;
      }
      if (series >= 0 && static_cast<int>(item->subrace) != series) {
        continue;
      }
      total += item->quantity;
      if (remaining >= item->quantity) {
        remaining -= item->quantity;
        ship.inventory.erase(ship.inventory.begin() + index);
      } else {
        item->quantity -= remaining;
        item->weight = item->quantity;
        item->cost = 10 * item->quantity;
        remaining = 0;
      }
    }
    av[0] = Value::from_int(wanted > 0 ? remaining : total);
  });

  // SF_DropItemInSystem(star, item, x, y[, dx, dy]): four arguments drop the
  // item into Star.Items where nothing moves it, and the six of them that name a
  // destination start a moving entry towards that point and answer its index.
  // The film objects and the position the original stamps on the item have no
  // ported counterpart.
  registry.add("DropItemInSystem", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 4, "DropItemInSystem");
    record_call(state, "DropItemInSystem");
    StarInfo* star = resolve_star(state, av[1]);
    ScriptItemObject* item = resolve_item(state, av[2]);
    if (argument_count(av) <= 5) {
      if (star != nullptr && item != nullptr) {
        star->items.push_back(item->handle);
      }
      return;
    }
    av[0] = Value::from_int(0);
    if (star == nullptr || item == nullptr) {
      return;
    }
    const int index = static_cast<int>(star->moving_items.size());
    star->moving_items.push_back(MovingDropItem{
        item->handle, static_cast<float>(av[5].as_float()),
        static_cast<float>(av[6].as_float())});
    av[0] = Value::from_int(index);
  });

  // D27 micro module configuration.  MicroModuleTemplates is the MicroModuls
  // table of CFG/<Lang>/Lang.dat, loaded by
  // game::config::load_micro_module_templates; the ten builtins below are the
  // read-only accessors SF_BonusCount..SF_BonusCustomTag of
  // source/script/aScriptFun.pas, and the two D28 builtins at the end of the
  // block are SF_BuildListOfMMByPriority and SF_BonusText, the pair the
  // mission scripts use to fill a rewards array and render it.
  // CreateEquipmentWithSpecial, SpecialToEquipment, ModuleToEquipment,
  // ShipImproveItems and ItemImprovement need TEquipment and land with the
  // next group.

  // SF_BonusCount: MicroModuleTemplateCount, and the only member of the family
  // the original declares without an argument check.
  registry.add("BonusCount", [&state](BuiltinArgumentList& av) {
    record_call(state, "BonusCount");
    av[0] = Value::from_int(
        static_cast<int>(state.micro_module_templates.size()));
  });

  // SF_BonusPriority: the Priority of a template, 100 when the configuration
  // leaves it out.
  registry.add("BonusPriority", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "BonusPriority");
    record_call(state, "BonusPriority");
    const auto* template_info =
        micro_module_at(state, arg_int(av[1]), "BonusPriority");
    av[0] = Value::from_int(template_info->priority);
  });

  // SF_BonusIsSpecial: Ord(MicroModuleTemplates[i].SpecialOnly), the Special
  // parameter of the block.
  registry.add("BonusIsSpecial", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "BonusIsSpecial");
    record_call(state, "BonusIsSpecial");
    const auto* template_info =
        micro_module_at(state, arg_int(av[1]), "BonusIsSpecial");
    av[0] = Value::from_int(template_info->special_only ? 1 : 0);
  });

  // SF_BonusName: the Name of a template.
  registry.add("BonusName", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "BonusName");
    record_call(state, "BonusName");
    const auto* template_info =
        micro_module_at(state, arg_int(av[1]), "BonusName");
    av[0] = Value::from_string(template_info->name);
  });

  // SF_BonusNumInCfg: the configuration block name, which is the numeric key
  // the templates sort by.  A -1 answers the empty string, which is how the
  // scripts ask for "no module".
  registry.add("BonusNumInCfg", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "BonusNumInCfg");
    record_call(state, "BonusNumInCfg");
    av[0] = Value::from_string(std::string{});
    const int index = arg_int(av[1]);
    if (index == -1) {
      return;
    }
    const auto* template_info =
        micro_module_at(state, index, "BonusNumInCfg");
    av[0] = Value::from_string(template_info->config_name);
  });

  // SF_BonusValue: StatBonuses[TEquipmentBonusKind(bonus)].  The two Akrin
  // kinds are stored scaled by 100, so the configuration value 200 reads back
  // as 20000; the loader keeps that scaling.
  registry.add("BonusValue", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "BonusValue");
    record_call(state, "BonusValue");
    const auto* template_info =
        micro_module_at(state, arg_int(av[1]), "BonusValue");
    const int kind = arg_int(av[2]);
    if (kind < 0 ||
        static_cast<std::size_t>(kind) >=
            game::config::kEquipmentBonusKindCount) {
      throw ScriptError("Error.Script BonusValue - bonus out of range");
    }
    av[0] = Value::from_int(
        template_info->stat_bonus[static_cast<std::size_t>(kind)]);
  });

  // SF_FindBonusByName: the index of the first template whose Name matches, or
  // -1.  The comparison is over UTF-8 on both sides, which is what the WideString
  // comparison of the original decides.
  registry.add("FindBonusByName", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "FindBonusByName");
    record_call(state, "FindBonusByName");
    av[0] = Value::from_int(-1);
    const std::string name = arg_text(av[1]);
    for (std::size_t index = 0;
         index < state.micro_module_templates.size(); ++index) {
      if (state.micro_module_templates[index].name == name) {
        av[0] = Value::from_int(static_cast<int>(index));
        return;
      }
    }
  });

  // SF_FindBonusByCustomTag: the Occurrence-th template carrying the tag, 0-based,
  // or -1 when there is none.  The counter only decrements, so an occurrence past
  // the end of the list answers -1 like a missing tag does.
  registry.add("FindBonusByCustomTag", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "FindBonusByCustomTag");
    record_call(state, "FindBonusByCustomTag");
    av[0] = Value::from_int(-1);
    const std::string tag = arg_text(av[1]);
    int occurrence = argument_count(av) > 1 ? arg_int(av[2]) : 0;
    for (std::size_t index = 0;
         index < state.micro_module_templates.size(); ++index) {
      if (state.micro_module_templates[index].custom_tag != tag) {
        continue;
      }
      if (occurrence == 0) {
        av[0] = Value::from_int(static_cast<int>(index));
        return;
      }
      --occurrence;
    }
  });

  // SF_FindBonusByNameInCfg: the index of the first template whose configuration
  // block name matches, or -1.
  registry.add("FindBonusByNameInCfg", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "FindBonusByNameInCfg");
    record_call(state, "FindBonusByNameInCfg");
    av[0] = Value::from_int(-1);
    const std::string config_name = arg_text(av[1]);
    for (std::size_t index = 0;
         index < state.micro_module_templates.size(); ++index) {
      if (state.micro_module_templates[index].config_name == config_name) {
        av[0] = Value::from_int(static_cast<int>(index));
        return;
      }
    }
  });

  // SF_BonusCustomTag: the CustomTag parameter of the template's block.  The
  // original re-reads LanguageDataConfig here; the loader already joined every
  // occurrence the same way, so the record answers it.
  registry.add("BonusCustomTag", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "BonusCustomTag");
    record_call(state, "BonusCustomTag");
    const auto* template_info =
        micro_module_at(state, arg_int(av[1]), "BonusCustomTag");
    av[0] = Value::from_string(template_info->custom_tag);
  });

  // SF_BuildListOfMMByPriority: the indices of the non-special templates whose
  // Priority falls inside [min, max], in table order.  The second and third
  // arguments may arrive in either order; the original swaps them.  The fourth
  // argument is the ExcludeRacial flag and defaults to True, which drops the
  // templates carrying a RacialRestriction.  An empty result gets one empty
  // element, so the caller can read rewards[0] unconditionally.
  registry.add("BuildListOfMMByPriority", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 3, "BuildListOfMMByPriority");
    record_call(state, "BuildListOfMMByPriority");
    const bool exclude_racial =
        argument_count(av) > 3 ? arg_int(av[4]) != 0 : true;
    int low_priority = arg_int(av[2]);
    int high_priority = arg_int(av[3]);
    if (low_priority > high_priority) {
      std::swap(low_priority, high_priority);
    }
    std::shared_ptr<srhd::script::ArrayData> data = av[1].as_array();
    if (!data) {
      data = std::make_shared<srhd::script::ArrayData>();
    }
    data->clear();
    for (std::size_t index = 0; index < state.micro_module_templates.size();
         ++index) {
      const game::config::MicroModuleTemplate& template_info =
          state.micro_module_templates[index];
      if (template_info.special_only) {
        continue;
      }
      if (template_info.priority > high_priority ||
          template_info.priority < low_priority) {
        continue;
      }
      if (exclude_racial && template_info.racial_restriction) {
        continue;
      }
      data->items.push_back(Value::from_int(static_cast<int>(index)));
    }
    av[1] = Value::from_array(data);
    av[0] = Value::from_int(static_cast<int>(data->size()));
    if (data->items.empty()) {
      data->items.push_back(Value::empty());
    }
  });

  // SF_BonusText: the localized description of a template.  With one argument
  // it is GetMicroModuleInfoText, which expands every <bonXxx> token of the
  // block's Text; with a stack count it reads ExText instead and scales the
  // bonuses by that count when the block sets SeparatedNumbers.  An index
  // outside the table answers the empty string rather than raising.
  registry.add("BonusText", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "BonusText");
    record_call(state, "BonusText");
    const int index = arg_int(av[1]);
    if (index < 0 ||
        static_cast<std::size_t>(index) >= state.micro_module_templates.size()) {
      av[0] = Value::from_string(std::string{});
      return;
    }
    const game::config::MicroModuleTemplate& template_info =
        state.micro_module_templates[static_cast<std::size_t>(index)];
    // GetPlayer.Name has no TPlayer counterpart here; run_format already
    // settles on the player ship's name, so BonusText does the same.
    std::string player_name;
    if (const ShipInfo* player = state.ShipFor(state.player_ship);
        player != nullptr) {
      player_name = ToUtf8(player->name);
    }
    if (argument_count(av) <= 1) {
      av[0] = Value::from_string(game::config::micro_module_info_text(
          template_info, "<color=255,240,100>", player_name));
      return;
    }
    av[0] = Value::from_string(wrap_text_in_color(
        game::config::micro_module_bonus_text(template_info, arg_int(av[2]),
                                              player_name),
        game::config::micro_module_text_color_tag(template_info)));
  });

  // D30 equipment/special bindings.  These port SF_ShipSpecialBonuses,
  // SF_CreateEquipmentWithSpecial, SF_SpecialToEquipment, SF_ModuleToEquipment
  // and SF_ItemImprovement of source/script/aScriptFun.pas.  SF_ShipImproveItems
  // belongs to the next group: its improvement path needs
  // GenerateAndApplyMicroModule, which needs EvaluateItem and
  // SelectMicroModuleForEquipment.

  // SF_ShipSpecialBonuses(ship, kind[, value | 'Total']).  A third argument that
  // is the string 'Total' reads the total across the ship's equipment; any other
  // third argument writes the ship's own bonus after answering the old value.
  registry.add("ShipSpecialBonuses", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 2, "ShipSpecialBonuses");
    record_call(state, "ShipSpecialBonuses");
    ShipInfo& ship = require_ship(state, av[1], "ShipSpecialBonuses");
    const int kind = arg_int(av[2]);
    if (argument_count(av) > 2 && av[3].kind() == ValueKind::String &&
        av[3].as_string() == "Total") {
      av[0] = Value::from_int(ship_total_stat_bonus(state, ship, kind));
      return;
    }
    av[0] = Value::from_int(ship_own_stat_bonus(ship, kind));
    if (argument_count(av) > 2) {
      ship_set_stat_bonus(ship, kind, arg_int(av[3]));
    }
  });

  // SF_CreateEquipmentWithSpecial(index[, weight, level, owner]).  The first
  // argument is a SpecialOnly template; the item type comes from its Equipments
  // mask, the item is default-built (short form) or generated (long form), and
  // the template becomes its special module.
  registry.add("CreateEquipmentWithSpecial", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "CreateEquipmentWithSpecial");
    record_call(state, "CreateEquipmentWithSpecial");
    const int index = arg_int(av[1]);
    const auto* template_info =
        micro_module_at(state, index, "CreateEquipmentWithSpecial");
    if (!template_info->special_only) {
      throw ScriptError("Error.Script CreateEquipmentWithSpecial - not special");
    }
    std::uint32_t seed = static_cast<std::uint32_t>(state.random_state);
    const std::uint32_t kind =
        pick_random_item_type_from_seed(template_info->allowed_item_types, seed);
    state.random_state = static_cast<std::int32_t>(seed);
    std::uint32_t handle = 0;
    if (argument_count(av) > 3) {
      handle = create_generated_equipment(state, kind, arg_int(av[2]),
                                          arg_int(av[3]), arg_dword(av[4]));
    } else {
      handle = create_default_item_by_type(state, kind);
    }
    ScriptItemObject* item = state.ItemObjectFor(handle);
    if (item == nullptr || item->freed) {
      av[0] = Value::from_dword(0);
      return;
    }
    apply_special_micro_module(state, index, *item);
    av[0] = Value::from_dword(handle);
  });

  // SF_SpecialToEquipment(special[, item[, level]]).  The corpus calls the
  // deterministic form with an explicit index; a negative index removes the
  // current special module.  The random form (a bare item argument) picks a
  // compatible special module whose priority fits the tech level.
  registry.add("SpecialToEquipment", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "SpecialToEquipment");
    record_call(state, "SpecialToEquipment");
    const bool random_mode =
        argument_count(av) == 1 ||
        (av[1].kind() == ValueKind::Dword && av[1].as_dword() > 0xFFFFu);
    ScriptItemObject* item = &require_equipment(
        state, random_mode ? av[1] : av[2], "SpecialToEquipment");
    if (!random_mode) {
      const int special = arg_int(av[1]);
      if (special >= 0) {
        item->special_module_index = 0;
        apply_special_micro_module(state, special, *item);
      } else {
        remove_special_micro_module(state, *item);
      }
      return;
    }
    const ScriptItemObject& equipment = *item;
    const bool is_weapon = item_is_weapon_type(equipment);
    const bool is_hull =
        !is_weapon &&
        static_cast<std::int32_t>(equipment.item_type) == k_item_type_hull;
    const bool is_other = !is_hull && !is_weapon;
    const int level = argument_count(av) > 1 ? arg_int(av[2])
                                             : state.galaxy_tech_level;
    const int priority_limit =
        delphi_round(100.0 * level / 8.0);
    std::vector<int> candidates;
    int best_priority = -1;
    for (std::size_t i = 0; i < state.micro_module_templates.size(); ++i) {
      const auto& tpl = state.micro_module_templates[i];
      if (!tpl.special_only) {
        continue;
      }
      if (!(tpl.offer_station_types != 0 || tpl.offer_station_names != "<>" ||
            tpl.on_planets)) {
        continue;
      }
      const int candidate = static_cast<int>(i);
      if (is_weapon && !bonus_compatible_with_weapon(state, candidate, equipment)) {
        continue;
      }
      if (is_hull && !bonus_compatible_with_hull(state, candidate, equipment)) {
        continue;
      }
      if (is_other &&
          !bonus_compatible_with_equipment(state, candidate, equipment)) {
        continue;
      }
      if (tpl.priority > priority_limit) {
        continue;
      }
      best_priority =
          best_priority < 0 ? tpl.priority : std::max(best_priority, tpl.priority);
      candidates.push_back(candidate);
    }
    if (candidates.empty()) {
      av[0] = Value::from_int(-1);
      return;
    }
    const int minimum_priority = std::max(0, best_priority - 40);
    std::uint32_t seed = static_cast<std::uint32_t>(state.random_state);
    int chosen = candidates.front();
    for (int attempt = 0; attempt <= 100; ++attempt) {
      chosen = candidates[static_cast<std::size_t>(next_random_int_range(
          0, static_cast<int>(candidates.size()) - 1, seed))];
      if (state.micro_module_templates[static_cast<std::size_t>(chosen)]
              .priority >= minimum_priority) {
        break;
      }
    }
    state.random_state = static_cast<std::int32_t>(seed);
    item->special_module_index = 0;
    apply_special_micro_module(state, chosen, *item);
    av[0] = Value::from_int(chosen);
  });

  // SF_ModuleToEquipment(module[, item[, level]]).  The deterministic form puts
  // the indexed micro module on the item, or removes it when the index is
  // negative.  The random form walks SelectMicroModuleForEquipment.
  registry.add("ModuleToEquipment", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ModuleToEquipment");
    record_call(state, "ModuleToEquipment");
    const bool random_mode =
        argument_count(av) == 1 ||
        (av[1].kind() == ValueKind::Dword && av[1].as_dword() > 0xFFFFu);
    ScriptItemObject* item =
        &require_equipment(state, random_mode ? av[1] : av[2], "ModuleToEquipment");
    if (!random_mode) {
      const int module = arg_int(av[1]);
      if (module >= 0) {
        item->micro_module_index = 0;
        apply_micro_module(state, module, *item);
      } else {
        remove_micro_module(state, *item);
      }
      return;
    }
    const bool context_nil =
        argument_count(av) <= 1 || arg_dword(av[2]) == 0;
    const int level = argument_count(av) > 2 ? arg_int(av[3])
                                             : state.galaxy_tech_level;
    const int base_priority = delphi_round(remap_clamped(level, 3, 7, 70, 0));
    int attempts = 0;
    int step = 0;
    std::uint32_t seed = static_cast<std::uint32_t>(state.random_state);
    int result = -1;
    do {
      seed = advance_integer_seed(seed);
      const int index = select_micro_module_for_equipment(
          state, base_priority + 5 * step,
          std::min(base_priority + 40 + 20 * step, 100), seed, item, context_nil);
      if (can_install_micro_module(state, index, *item)) {
        item->micro_module_index = 0;
        apply_micro_module(state, index, *item);
        result = index;
        break;
      }
      ++attempts;
      if (attempts % 10 == 0) {
        ++step;
      }
    } while (attempts <= 50);
    state.random_state = static_cast<std::int32_t>(seed);
    av[0] = Value::from_int(result);
  });

  // SF_ItemImprovement(item[, kind[, detail[, id]]]).  Improves the item's class
  // stats and answers 0 or, when the item has no standard stats, 1.  The port
  // always reports standard stats, so the answer is 0.
  registry.add("ItemImprovement", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ItemImprovement");
    record_call(state, "ItemImprovement");
    av[0] = Value::from_int(0);
    ScriptItemObject* item = resolve_item(state, av[1]);
    if (item == nullptr) {
      return;
    }
    const std::int32_t type = static_cast<std::int32_t>(item->item_type);
    if (type < k_item_type_hull || type > k_item_type_custom_weapon) {
      return;
    }
    // TEquipment.HasStandardStats is always true in the port, so the second
    // value never leaves 0.
    if (argument_count(av) > 1) {
      int kind = arg_int(av[2]);
      if (kind < 0 || kind > 3) {
        kind = 3;  // ikAny
      }
      item->detail_improvement = argument_count(av) > 2 ? arg_int(av[3]) : 0;
      const std::uint32_t saved_id = item->id;
      if (argument_count(av) > 3) {
        item->id = arg_dword(av[4]);
      }
      improve_equipment(state, *item, resolve_improvement_kind(state, *item, kind));
      item->id = saved_id;
    }
  });

  // SF_ShipImproveItems(ship[, count]): runs ImproveRandomEquipment count times.
  // RefreshDerivedStats has no port counterpart, and GetDesiredCargoFreeSpace
  // answers 0 for every ship, so the desired-cargo weight adjustment after the
  // loop never fires and the answer stays 0.
  registry.add("ShipImproveItems", [&state](BuiltinArgumentList& av) {
    require_min_argc(argument_count(av), 1, "ShipImproveItems");
    record_call(state, "ShipImproveItems");
    av[0] = Value::from_int(0);
    ShipInfo& ship = require_ship(state, av[1], "ShipImproveItems");
    const int count = argument_count(av) > 1 ? arg_int(av[2]) : 1;
    for (int i = 1; i <= count; ++i) {
      improve_random_equipment(state, ship);
    }
  });

  return registry;
}

// D58: prepares a mission script for execution.  The local block fills the
// program's own variables, and the shared block fills the scope every script
// of the series links against (source/script/aScript.pas:1207,2807).
srhd::script::Program make_script_program(
    const std::u16string& source, ScriptFunState& state,
    const std::vector<srhd::game::script::ScriptVariable>& locals,
    const std::vector<srhd::game::script::ScriptVariable>& shared) {
  srhd::script::Program program(ToUtf8(source),
                                 make_script_fun_builtins(state));
  const auto seed = [&program](
                         const std::vector<srhd::game::script::ScriptVariable>&
                             variables,
                         std::map<std::string, srhd::script::Value>& target) {
    for (const srhd::game::script::ScriptVariable& variable : variables) {
      srhd::script::Value value;
      switch (variable.kind) {
      case srhd::game::script::ScriptVariableKind::kDword:
        value = srhd::script::Value::from_dword(variable.dword_value);
        break;
      case srhd::game::script::ScriptVariableKind::kFloat:
        value = srhd::script::Value::from_float(variable.float_value);
        break;
      case srhd::game::script::ScriptVariableKind::kString:
        value = srhd::script::Value::from_string(ToUtf8(variable.string_value));
        break;
      default:
        value = srhd::script::Value::from_int(variable.int_value);
        break;
      }
      target[ToUtf8(variable.name)] = value;
    }
  };
  seed(locals, program.variables());
  seed(shared, state.shared_variables);
  program.set_shared_variables(&state.shared_variables);
  return program;
}

} // namespace srhd::game::script_fun
