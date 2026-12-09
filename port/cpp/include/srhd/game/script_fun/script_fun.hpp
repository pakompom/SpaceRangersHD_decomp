#pragma once

#include "srhd/script/builtins.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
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
// its class.  The port has four separate vectors, so every object also gets a
// handle: the 1-based index into ScriptFunState::objects.  Handles are the
// only values scripts pass between bindings; the per-collection `id` stays
// kind-local and is what the vectors are indexed with.
enum class ScriptObjectKind {
  kNone = 0,
  kStar,
  kPlanet,
  kShip,
  kItem,
};

struct ScriptObject {
  ScriptObjectKind kind = ScriptObjectKind::kNone;
  std::uint32_t id = 0;       // 1-based index inside the kind's vector
  std::u16string name;        // TShip.Name / TPlanet.Name / TStar.Name
  std::u16string short_name;  // TItem.GetShortName source; empty = name
};

// TScriptItem / TUselessItem: an item the mission script created.  The port
// keeps no item table, so an item is a name plus the script item and place
// handles UselessItemCreate was called with.
struct ScriptItemInfo {
  std::uint32_t id = 0;
  std::u16string name;
  std::int32_t script_item = -1;  // handle of the binding item, -1 = none
  std::int32_t place = -1;        // TScriptPlace index, -1 = unplaced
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
  std::int32_t landing_target = -1;   // OrderLanding/OrderNone(ship[, ...])
  bool landing_absolute = false;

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
  std::int32_t partnership_days = 0;  // Ship.PartnershipDaysRemaining
  std::int32_t pirate_rank = 0;     // TNormalShip.PirateRank
  std::vector<std::int32_t> ranger_relations;  // per ranger, 0 = neutral
  bool no_drop = false;             // Ship.NoDrop
  bool no_scan = false;             // Ship.NoScan
  bool no_talk = false;             // Ship.NoTalk
  std::int32_t x = 0;               // Ship.Position.X
  std::int32_t y = 0;               // Ship.Position.Y
  std::uint32_t galaxy_id = 0;      // Galaxy.IdToShip
  bool destroy_queued = false;      // Ship.DestroyQueued
  std::u16string graph_name;        // Ship.GraphName, Chameleon
  bool script_chameleon = false;    // Ship.ScriptChameleon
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

// Everything the script_fun builtins read and write.  Builtin bindings are
// generated from a reference to a live instance, so the instance must outlive
// the registry returned by make_script_fun_builtins().
class ScriptFunState {
 public:
  std::int32_t turn = 0;
  std::vector<ShipInfo> ships;          // id = index + 1, 0 = nil
  std::vector<PlanetInfo> planets;      // id = index + 1, 0 = nil
  std::vector<StarInfo> stars;          // id = index + 1, 0 = nil (D21)
  // D22 object model: one record per star/planet/ship/item, in creation
  // order.  Script handles are indices into this vector (handle = index + 1),
  // which is what makes SF_Name/SF_ShortName/SF_SetName/Dialog able to tell a
  // star from a planet the way TObject's class does in the original.
  std::vector<ScriptObject> objects;
  std::vector<ScriptItemInfo> items;    // id = index + 1 (D22)
  std::vector<ScriptPlaceInfo> places;  // id = index + 1 (D22)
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
  bool robot_support = false;   // RobotInterface.Support() == 0
  bool scan_locked = false;     // GetPlayer.ScanLocked
  bool talk_locked = false;     // GetPlayer.TalkLocked

  // D21 mission flags.  The Blazer/Keller/Terron sequences are driven by the
  // turn each SF_* stamps, exactly like the Galaxy fields of the original;
  // the port keeps them on the state because it has no Galaxy object.
  std::uint32_t blazer_landing_planet = 0;
  std::int32_t blazer_self_destruct_turn = 0;
  bool keller_finish_requested = false;
  std::int32_t keller_leave_turn = 0;
  std::uint32_t keller_research_star = 0;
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
  const ShipInfo* FindShip(std::uint32_t id) const;
  ShipInfo* FindShip(std::uint32_t id);
  const PlanetInfo* FindPlanet(std::uint32_t id) const;
  PlanetInfo* FindPlanet(std::uint32_t id);
  const StarInfo* FindStar(std::uint32_t id) const;
  StarInfo* FindStar(std::uint32_t id);
  // `ship` is a script handle; group_ships stores handles too.
  void SetGroupShip(std::int32_t group, std::uint32_t ship);
  void Tip(std::size_t index, bool shown);
  bool TipState(std::size_t index) const;
  std::size_t CallCount(std::string_view name) const;
};

// Builds the D17 `script fun` layer: the default expression builtins plus the
// SF_* bindings of source/script/aScriptFun.pas that the mission scripts use.
srhd::script::BuiltinRegistry make_script_fun_builtins(ScriptFunState& state);

} // namespace srhd::game::script_fun